# kicad-open-poc

Minimal C++17 / Win32 helper for a one-click KiCad launch on Windows:

1. Open a `.kicad_pro` in the KiCad Project Manager (reusing its window when that project is already open).
2. Verify the Project Manager belongs to the requested project.
3. Invoke the requested native editor command through Project Manager:
   - Schematic Editor (`Ctrl+E`, `--editor schematic`, the default)
   - PCB Editor (`Ctrl+P`, `--editor pcb`)
4. Wait for the requested editor window to appear in the same KiCad process.
5. Leave Project Manager and the editor open.

The helper never launches `eeschema.exe` or `pcbnew.exe` directly, never simulates
keyboard input, and does not integrate with DSH.

## Requirements

- Windows 10/11 x64.
- KiCad 10.0 installed. Tested with KiCad 10.0.7
  (`C:\Users\yihuo\AppData\Local\Programs\KiCad\10.0\bin\kicad.exe`).
- A project with `<stem>.kicad_pro` and the requested editor's same-stem design file:
  - Schematic operation: `<stem>.kicad_sch`
  - PCB operation: `<stem>.kicad_pcb`

The other editor's design file is not required.

Building from source requires CMake >= 3.20 and an MSVC C++17 toolchain (or another
Windows C++17 compiler). The release executable links the MSVC runtime statically
(`/MT`), so it does not require a separately installed VC runtime.

## Build

With a Visual Studio x64 developer environment and Ninja:

```powershell
cd C:\code\kicad-open-poc
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
```

In this environment the build was verified with:

```powershell
cmd /c 'call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul && "C:\Program Files (x86)\CMake\bin\cmake.exe" -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release && "C:\Program Files (x86)\CMake\bin\cmake.exe" --build build-release'
```

The executable is `build-release\kicad-open-poc.exe`.

## Usage

```powershell
# Open Schematic Editor (explicit)
.\build-release\kicad-open-poc.exe --editor schematic "C:\Projects\Test\Test.kicad_pro"

# Open PCB Editor
.\build-release\kicad-open-poc.exe --editor pcb "C:\Projects\Test\Test.kicad_pro"

# Backward-compatible default: no --editor opens Schematic Editor
.\build-release\kicad-open-poc.exe "C:\Projects\Test\Test.kicad_pro"
```

Options:

- `--editor <type>`: `schematic` (default) or `pcb` (case-insensitive). Invalid values exit 2 with a usage error.
- `--kicad <path>`: `kicad.exe` to launch. Defaults to `KICAD_OPEN_POC_KICAD`, then
  `%LOCALAPPDATA%\Programs\KiCad\10.0\bin\kicad.exe`, then
  `%ProgramFiles%\KiCad\10.0\bin\kicad.exe`.
- `--timeout-ms <ms>`: wait budget for each stage (default `30000`, max `600000`).
- `-h`, `--help`: print usage.

Exit codes:

| Code | Meaning |
|---|---|
| 0 | Requested editor is ready and Project Manager remains open |
| 2 | Invalid command-line usage |
| 3 | Project or requested design file resolution failed |
| 4 | COM/UI Automation initialization or `kicad.exe` launch failed |
| 5 | Project Manager was not detected (timeout, process exit, or blocking dialog) |
| 6 | Requested editor command was not found, disabled, or `WM_COMMAND` failed |
| 7 | Requested editor window was not detected (timeout, closed Project Manager, or blocking dialog) |

Runtime error messages identify the requested operation (`schematic` or `pcb`).

## How it works

Both editors share the same launch, Project Manager detection, process reuse, and
completion-detection path:

- **Project resolution**: resolves the absolute long path, validates `.kicad_pro`, and
  validates the requested same-stem `.kicad_sch` or `.kicad_pcb`. Spaces and Unicode are
  preserved. A missing requested design file fails before any KiCad launch.
- **Existing project reuse**: enumerates visible top-level windows, filters to processes whose
  image name is `kicad.exe`, locates a direct `msctls_statusbar32` child, and reads its text with
  `SB_GETTEXTLENGTHW` / `SB_GETTEXTW` using a buffer allocated in the KiCad process
  (`VirtualAllocEx` + `ReadProcessMemory`). A Project Manager matches only when its status bar
  contains the canonical `.kicad_pro` path. This avoids duplicate launches and the resulting
  "file opening warning" dialog, and does not rely on foreground focus or the first `kicad.exe`
  window.
- **Launch**: uses `CreateProcessW` with separately quoted arguments and a restricted handle
  inheritance list (`PROC_THREAD_ATTRIBUTE_HANDLE_LIST`) redirecting child stdio to `NUL`, so
  KiCad's background logging does not leak into the caller's stdout pipe and cannot keep a
  pipeline open after the helper exits.
- **Native editor command**: a Project Manager's wxWidgets UI Automation tree exposes only
  `Pane` elements and no menu/button items, so UIA cannot invoke the editor. The helper walks
  the native `HMENU` and discovers the command at runtime:
  - Schematic: preferred accelerator `Ctrl+E`; fallback labels `Schematic Editor`, `原理图编辑器`.
  - PCB: preferred accelerator `Ctrl+P`; fallback labels `PCB Editor`, `PCB 编辑器` / `PCB编辑器`.
  - Checks the item is enabled and posts `WM_COMMAND` with the discovered command ID (menu IDs
    are never hard-coded). No foreground-window-dependent automation is used.
- **Completion detection**: polls every 100 ms for a visible `wxWindowNR` window in the same
  PID whose title is `<project stem> — <localized editor label>` (the label is taken from the
  discovered menu item). Transient dialogs shorter than 1.5 s are ignored; persistent dialogs
  or timeouts produce diagnostics including dialog text (read with UI Automation) and a summary
  of the process's visible windows. Re-invoking an already-open editor raises the existing
  window rather than creating a duplicate, and schematic and PCB editors can remain open
  simultaneously for the same project.

## Release artifacts (v0.2.0)

Suggested GitHub Release assets:

- `kicad-open-poc-0.2.0-windows-x64.exe`
- `kicad-open-poc-0.2.0-windows-x64.exe.sha256`

Compute/verify the checksum with PowerShell:

```powershell
Get-FileHash .\kicad-open-poc-0.2.0-windows-x64.exe -Algorithm SHA256
Get-Content .\kicad-open-poc-0.2.0-windows-x64.exe.sha256
```

The v0.2.0 release executable was built from the committed source revision after a clean
Release build, is x64, and depends only on Windows system DLLs (`USER32`, `ole32`,
`OLEAUT32`, `KERNEL32`). See `RELEASE_NOTES.md` for the release contract.

## Known limitations

- KiCad 10 allows multiple `kicad.exe` processes (one per project) and this helper relies on
  that behavior. Older single-instance KiCad forwarding behavior is not covered.
- Project identity requires the Project Manager status bar to show the project path. If a future
  KiCad version removes or reformats the status bar text, the helper fails with a timeout
  diagnostic instead of guessing by title alone.
- Command discovery depends on the `Ctrl+E` / `Ctrl+P` accelerators or the English/Chinese
  label fallback. Other UI locales or changed shortcuts require updating the fallback.
- Editor window detection depends on the ` — ` title format and localized editor label.
- The helper does not dismiss KiCad's "file opening warning" dialog when another user/machine
  holds the project lock; it reports the dialog (exit 5) instead of forcing the project open.
- Only KiCad 10.0.7 on a Simplified Chinese Windows 11 x64 install and synthetic minimal
  projects were tested. English UI, other KiCad 10.x patch releases, and other KiCad versions
  are not tested.