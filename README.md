# kicad-open-poc

Minimal C++17 / Win32 proof of concept for a one-click KiCad launch on Windows:

1. Open a `.kicad_pro` in the KiCad Project Manager (reusing its window when that project is already open).
2. Verify the Project Manager belongs to the requested project.
3. Invoke the Project Manager's native Schematic Editor command (`Ctrl+E` action).
4. Wait for the Schematic Editor window to appear in the same KiCad process.
5. Leave both Project Manager and Schematic Editor open.

The POC never launches `eeschema.exe` directly and does not integrate with DSH.

## Requirements

- Windows 10/11 x64.
- KiCad 10.0 installed (tested with 10.0.7 at
  `C:\Users\yihuo\AppData\Local\Programs\KiCad\10.0\bin\kicad.exe`).
- CMake >= 3.20 and an MSVC C++17 toolchain (or another Windows C++17 compiler).
- A project with matching `<stem>.kicad_pro` and `<stem>.kicad_sch` files.

## Build

With a Visual Studio x64 developer environment and Ninja:

```powershell
cd C:\code\dsh-pcb-eda\poc\kicad-open-poc
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

In this environment the build was verified with:

```powershell
cmd /c 'call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul && "C:\Program Files (x86)\CMake\bin\cmake.exe" --build build'
```

The executable is `build\kicad-open-poc.exe`.

## Usage

```powershell
.\build\kicad-open-poc.exe "C:\Projects\Test\Test.kicad_pro"
```

Options:

- `--kicad <path>`: `kicad.exe` to launch. Defaults to `KICAD_OPEN_POC_KICAD`, then
  `%LOCALAPPDATA%\Programs\KiCad\10.0\bin\kicad.exe`, then
  `%ProgramFiles%\KiCad\10.0\bin\kicad.exe`.
- `--timeout-ms <ms>`: wait budget for each stage (default `30000`, max `600000`).
- `-h`, `--help`: print usage.

Exit codes:

| Code | Meaning |
|---|---|
| 0 | Schematic Editor is ready and Project Manager remains open |
| 2 | Invalid command-line usage |
| 3 | Project/schematic resolution failed |
| 4 | COM/UI Automation initialization or `kicad.exe` launch failed |
| 5 | Project Manager was not detected (timeout, process exit, or blocking dialog) |
| 6 | Schematic Editor command was not found, disabled, or `WM_COMMAND` failed |
| 7 | Schematic Editor window was not detected (timeout, closed Project Manager, or blocking dialog) |

## How it works

- **Project resolution**: resolves the absolute long path, validates `.kicad_pro` and same-stem
  `.kicad_sch`, preserves spaces and Unicode, rejects quoted/invalid paths.
- **Existing project reuse**: enumerates visible top-level windows, filters to processes whose
  image name is `kicad.exe`, locates a direct `msctls_statusbar32` child, and reads its text with
  `SB_GETTEXTLENGTHW` / `SB_GETTEXTW` using a buffer allocated in the KiCad process
  (`VirtualAllocEx` + `ReadProcessMemory`). A Project Manager matches only when its status bar
  contains the canonical `.kicad_pro` path. This avoids the duplicate-launch "file opening
  warning" dialog and does not rely on foreground focus or the first `kicad.exe` window.
- **Launch**: uses `CreateProcessW` with separately quoted arguments and a restricted handle
  inheritance list (`PROC_THREAD_ATTRIBUTE_HANDLE_LIST`) redirecting child stdio to `NUL`, so
  KiCad's background logging does not leak into the caller's stdout pipe and cannot keep a
  pipeline open after the POC exits.
- **Native Schematic Editor action**: the Project Manager's wxWidgets UI Automation tree exposes
  only `Pane` elements (36 descendants, zero `InvokePattern`s) and no menu/button items. The POC
  walks the Project Manager's native `HMENU` instead, looks for the `Ctrl+E` accelerator first
  (falling back to the English/Chinese label `Schematic Editor` / `原理图编辑器`), checks that
  the item is enabled, and posts `WM_COMMAND` with the discovered command ID. It does not send
  keyboard input to a foreground window.
- **Completion detection**: polls every 100 ms for a visible `wxWindowNR` window in the same
  PID whose title is `<project stem> — <localized editor label>` (the label is taken from the
  discovered menu item). Transient dialogs shorter than 1.5 s are ignored; persistent dialogs
  or timeouts produce diagnostics including the dialog text (read with UI Automation) and a
  summary of the process's visible windows. Re-invoking an already-open schematic raises the
  existing window rather than creating a duplicate.

## Known limitations

- KiCad 10 allows multiple `kicad.exe` processes (one per project) and this POC relies on that
  behavior. Older single-instance KiCad forwarding behavior is not covered.
- Project identity requires the Project Manager status bar to show the project path. If a future
  KiCad version removes or reformats the status bar text, the POC fails with a timeout diagnostic
  instead of guessing by title alone.
- Command discovery depends on the `Ctrl+E` accelerator or the English/Chinese label. Other UI
  locales or changed shortcuts require updating the label fallback.
- Schematic window detection depends on the ` — ` title format and localized editor label.
- The POC does not dismiss KiCad's "file opening warning" dialog when another user/machine holds
  the project lock; it reports the dialog (exit 5) instead of forcing the project open.
- Only KiCad 10.0.7 on a Simplified Chinese Windows install and synthetic minimal projects were
  tested. English UI, other KiCad 10.x patch releases, and older KiCad are not tested.

See `docs/reports/one-click-kicad-open-poc.md` for the full experiment results and technical
conclusion.