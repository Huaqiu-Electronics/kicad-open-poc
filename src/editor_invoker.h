#pragma once

#include "editor.h"

#include <windows.h>
#include <string>

struct EditorCommand
{
    bool found = false;
    bool enabled = true;
    UINT commandId = 0;
    std::wstring label;       // Friendly menu label without the accelerator.
    std::wstring accelerator; // e.g. "Ctrl+E" or "Ctrl+P"
    std::wstring menuText;    // Full menu item text.
    std::wstring error;
};

// Reads the Project Manager's native HMENU and locates the requested editor
// item by its preferred accelerator (Ctrl+E / Ctrl+P) or localized label
// fallback. The command id is discovered at runtime, never hard-coded.
EditorCommand findEditorCommand(HWND projectManager, EditorType type);

// Posts WM_COMMAND with the discovered menu id to the verified Project Manager
// window. The message goes to that specific window, not the foreground window.
bool postMenuCommand(HWND projectManager, UINT commandId, std::wstring& error);