# kicad-open-poc v0.2.0 Release Notes

Release date: 2026-12-17
Repository: https://github.com/Huaqiu-Electronics/kicad-open-poc

## Highlights

- Extended the Windows one-click KiCad launcher from Schematic Editor only to both
  **Schematic Editor** and **PCB Editor**.
- Both editors share the same project resolution, KiCad launch, Project Manager detection
  and reuse, status-bar project verification, native menu invocation, and editor-window
  detection workflow.
- Added `--editor schematic|pcb`; omitted `--editor` remains backward compatible and opens
  Schematic Editor.
- Release executable is a standalone Windows x64 build with statically linked MSVC runtime
  (`/MT`) and no Qt, Electron, Node.js, or extra runtime service dependency.

## Release assets

- `kicad-open-poc-0.2.0-windows-x64.exe`
- `kicad-open-poc-0.2.0-windows-x64.exe.sha256` (SHA-256 of the exact release executable)

Manual upload target:
https://github.com/Huaqiu-Electronics/kicad-open-poc/releases

Do not package KiCad itself.

## Supported platform and tested environment

- Architecture: Windows x64.
- Tested OS: Windows 11 x64 (`Microsoft Windows NT 10.0.26300.0`).
- Tested KiCad: 10.0.7 (`FileVersion 10.0.7.52205`), Simplified Chinese UI.
- Build toolchain: MSVC 19.51.36252.0, C++17, CMake 3.31.5, Ninja, Release configuration.

## Supported editor operations

| Operation | Required project files | Project Manager action |
|---|---|---|
| Open schematic | `.kicad_pro` + same-stem `.kicad_sch` | Schematic Editor (`Ctrl+E`) |
| Open PCB | `.kicad_pro` + same-stem `.kicad_pcb` | PCB Editor (`Ctrl+P`) |

The other editor's design file is not required. A missing requested design file fails before
KiCad is launched.

## Command-line usage

```powershell
# Open Schematic Editor
kicad-open-poc-0.2.0-windows-x64.exe --editor schematic "C:\Projects\Test\Test.kicad_pro"

# Open PCB Editor
kicad-open-poc-0.2.0-windows-x64.exe --editor pcb "C:\Projects\Test\Test.kicad_pro"

# Backward-compatible default: opens Schematic Editor
kicad-open-poc-0.2.0-windows-x64.exe "C:\Projects\Test\Test.kicad_pro"
```

Options:

- `--editor <type>`: `schematic` (default) or `pcb` (case-insensitive).
- `--kicad <path>`: `kicad.exe` to use. Defaults to `KICAD_OPEN_POC_KICAD`, then
  `%LOCALAPPDATA%\Programs\KiCad\10.0\bin\kicad.exe`, then
  `%ProgramFiles%\KiCad\10.0\bin\kicad.exe`.
- `--timeout-ms <ms>`: wait budget per stage (default `30000`, max `600000`).
- `-h`, `--help`: print usage.

## Exit-code contract

| Exit code | Meaning |
|---|---|
| 0 | Requested editor is ready and Project Manager remains open |
| 2 | Invalid command-line usage |
| 3 | Project or requested design file resolution failed |
| 4 | COM/UI Automation initialization or KiCad launch failed |
| 5 | Project Manager was not detected or a blocking dialog prevented opening |
| 6 | Requested editor command was not found, disabled, or invocation failed |
| 7 | Requested editor window was not detected |

Runtime error messages identify the requested operation (`schematic` or `pcb`).

## Verification summary

- Fresh startup verified for both Schematic Editor and PCB Editor; Project Manager and
  requested editor remained open in the same `kicad.exe` process.
- Existing KiCad instance interaction verified: POC selected the correct Project Manager
  by status-bar project path, not foreground focus or window order.
- Cross-editor operation verified: Schematic Editor and PCB Editor remained open
  simultaneously for the same project in the same KiCad process.
- Reuse verified: repeated invocation reused the existing Project Manager and editor window
  without duplicate editor windows or new KiCad processes.
- Path compatibility verified for spaces and Chinese characters in both operations.
- Negative cases verified: missing `.kicad_pro`, missing `.kicad_sch` for schematic,
  missing `.kicad_pcb` for PCB, invalid `--editor`, startup timeout, and unavailable/disabled
  editor command paths.
- Release binary verified outside the build tree with a restricted system PATH; PE
  dependencies are limited to Windows system DLLs (`USER32.dll`, `ole32.dll`,
  `OLEAUT32.dll`, `KERNEL32.dll`).

## Known limitations

- KiCad 10 multi-process behavior (one `kicad.exe` per project) is assumed and relied upon;
  older single-instance KiCad forwarding is not covered.
- Project identity requires the Project Manager status bar to contain the canonical
  `.kicad_pro` path.
- Native menu command discovery prefers `Ctrl+E` / `Ctrl+P` and falls back to English and
  Simplified Chinese labels; other locales or changed shortcuts may require updates.
- Editor title matching depends on the `<stem> — <localized editor label>` format.
- A pre-existing file lock owned by another user/machine produces KiCad's "file opening
  warning" dialog, which is reported with exit 5 rather than auto-confirmed.
- Only KiCad 10.0.7 with Simplified Chinese UI was tested live; English UI and other
  versions/locales are not tested in this release.