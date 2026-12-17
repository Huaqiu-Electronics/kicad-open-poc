#pragma once

#include <windows.h>
#include <string>
#include <vector>

struct WindowInfo
{
    HWND hwnd = nullptr;
    DWORD pid = 0;
    std::wstring className;
    std::wstring title;
};

// Initializes the UI Automation client used to read dialog text and provide
// diagnostics. KiCad's wxWidgets Project Manager exposes no UIA menu or button
// patterns, so UIA cannot invoke its editor command.
bool initializeUia(std::wstring& error);
void shutdownUia();

std::vector<WindowInfo> enumerateVisibleTopLevelWindows();
std::vector<WindowInfo> visibleWindowsOfProcess(DWORD pid);

std::wstring getWindowTitle(HWND hwnd);
std::wstring getWindowClassName(HWND hwnd);
bool isKiCadProcess(DWORD pid);
HWND findDirectChildByClass(HWND parent, const wchar_t* className);
std::wstring statusBarTextOfWindow(HWND topWindow);
std::wstring describeDialogsOfProcess(DWORD pid);

struct ProjectManagerMatch
{
    bool found = false;
    HWND hwnd = nullptr;
    DWORD pid = 0;
    std::wstring title;
    std::wstring statusText;
};

// Finds a visible Project Manager window whose status bar contains the
// canonical project path. With restrictToPid != 0 only that process is
// considered.
ProjectManagerMatch findProjectManagerForProject(const std::wstring& canonicalProjectPath,
                                                 DWORD restrictToPid = 0);

struct EditorWindowMatch
{
    bool found = false;
    HWND hwnd = nullptr;
    std::wstring title;
};

// Finds a visible top-level window of `pid`, other than the Project Manager,
// whose title is "<project stem> — <localized editor label>".
// `editorLabel` is the localized label read from the Project Manager's own
// editor menu item, so the suffix is editor-specific and no locale strings are
// hard-coded here.
EditorWindowMatch findEditorWindow(DWORD pid, HWND projectManager,
                                   const std::wstring& projectStem,
                                   const std::wstring& editorLabel);