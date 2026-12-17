#pragma once

#include <windows.h>
#include <string>

struct LaunchResult
{
    bool launched = false;
    DWORD pid = 0;
    HANDLE processHandle = nullptr; // Owned by the caller; close with CloseHandle.
    std::wstring executable;
    std::wstring error;
};

// Returns the KiCad executable used by default:
//   1. KICAD_OPEN_POC_KICAD, when set;
//   2. %LOCALAPPDATA%\Programs\KiCad\10.0\bin\kicad.exe;
//   3. %ProgramFiles%\KiCad\10.0\bin\kicad.exe.
// The returned path may not exist; callers validate it before launching.
std::wstring defaultKiCadExecutable();

// Starts kicad.exe with the project path as one argv entry using CreateProcessW.
// No shell command string is interpreted. Child stdio is redirected to NUL so
// the process stays independent of the caller's console or pipes.
LaunchResult launchKiCad(const std::wstring& executable, const std::wstring& projectPath);