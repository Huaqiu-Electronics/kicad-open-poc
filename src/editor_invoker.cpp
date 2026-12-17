#include "editor_invoker.h"

#include "console.h"

#include <vector>

namespace
{
std::wstring trim(const std::wstring& text)
{
    size_t begin = 0;
    size_t end = text.size();
    while( begin < end && ( text[begin] == L' ' || text[begin] == L'\t' ) )
        ++begin;
    while( end > begin && ( text[end - 1] == L' ' || text[end - 1] == L'\t' ) )
        --end;
    return text.substr(begin, end - begin);
}

std::wstring getItemText(HMENU menu, int position)
{
    const int length = GetMenuStringW(menu, static_cast<UINT>(position), nullptr, 0,
                                      MF_BYPOSITION);
    if( length <= 0 )
        return {};

    std::wstring buffer(static_cast<size_t>(length) + 1, L'\0');
    const int copied = GetMenuStringW(menu, static_cast<UINT>(position), buffer.data(),
                                      length + 1, MF_BYPOSITION);
    buffer.resize(copied > 0 ? static_cast<size_t>(copied) : 0);
    return buffer;
}

void searchMenu(HMENU menu, int depth, int& bestPriority, SchematicCommand& best)
{
    if( menu == nullptr || depth > 2 )
        return;

    const int count = GetMenuItemCount(menu);
    for( int position = 0; position < count; ++position )
    {
        const std::wstring fullText = getItemText(menu, position);
        const HMENU submenu = GetSubMenu(menu, position);
        if( submenu != nullptr )
        {
            searchMenu(submenu, depth + 1, bestPriority, best);
            continue;
        }

        if( fullText.empty() )
            continue;

        std::wstring label = fullText;
        std::wstring accelerator;
        const size_t tab = fullText.find(L'\t');
        if( tab != std::wstring::npos )
        {
            label = trim(fullText.substr(0, tab));
            accelerator = trim(fullText.substr(tab + 1));
        }
        else
        {
            label = trim(label);
        }

        int priority = 0;
        if( equalsIgnoreCase(accelerator, L"Ctrl+E") )
            priority = 1;
        else if( equalsIgnoreCase(label, L"Schematic Editor") || label == L"原理图编辑器" )
            priority = 2;
        else
            continue;

        if( priority >= bestPriority && best.found )
            continue;

        const UINT id = GetMenuItemID(menu, position);
        if( id == static_cast<UINT>(-1) )
            continue;

        const UINT state = GetMenuState(menu, static_cast<UINT>(position), MF_BYPOSITION);
        if( state == static_cast<UINT>(-1) )
            continue;

        best.found = true;
        best.commandId = id;
        best.label = label;
        best.accelerator = accelerator;
        best.menuText = fullText;
        best.enabled = ( state & ( MF_DISABLED | MF_GRAYED ) ) == 0;
        bestPriority = priority;

        if( priority == 1 )
            return; // Accelerator match is the strongest signal.
    }
}
} // namespace

SchematicCommand findSchematicEditorCommand(HWND projectManager)
{
    SchematicCommand command;
    const HMENU menu = GetMenu(projectManager);
    if( menu == nullptr )
    {
        command.error = L"Project Manager window has no native menu bar";
        return command;
    }

    int bestPriority = 3;
    searchMenu(menu, 0, bestPriority, command);

    if( !command.found )
    {
        command.error = L"could not find the Schematic Editor menu item (Ctrl+E) in the Project Manager menu bar";
        return command;
    }

    if( !command.enabled )
    {
        command.error = L"Schematic Editor menu item is disabled in the Project Manager (menu text: '"
                        + command.menuText + L"')";
        return command;
    }

    return command;
}

bool postMenuCommand(HWND projectManager, UINT commandId, std::wstring& error)
{
    if( !PostMessageW(projectManager, WM_COMMAND, MAKEWPARAM(commandId, 0), 0) )
    {
        error = L"PostMessageW(WM_COMMAND, " + std::to_wstring(commandId)
                + L") failed: " + formatWin32Error(GetLastError());
        return false;
    }
    return true;
}