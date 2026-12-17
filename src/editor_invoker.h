#pragma once

#include <windows.h>
#include <string>

struct SchematicCommand
{
    bool found = false;
    bool enabled = true;
    UINT commandId = 0;
    std::wstring label;       // Friendly name without the accelerator, e.g. "Schematic Editor"
    std::wstring accelerator; // e.g. "Ctrl+E"
    std::wstring menuText;    // Full menu item text
    std::wstring error;
};

// Reads the Project Manager's native HMENU and locates the Schematic Editor
// item by its accelerator (Ctrl+E) or localized/language-neutral label.
// The command id is discovered at runtime, never hard-coded.
SchematicCommand findSchematicEditorCommand(HWND projectManager);

// Posts WM_COMMAND with the discovered menu id to the verified Project Manager
// window. The message goes to that specific window, not the foreground window.
bool postMenuCommand(HWND projectManager, UINT commandId, std::wstring& error);