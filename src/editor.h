#pragma once

enum class EditorType
{
    Schematic,
    Pcb
};

inline const wchar_t* editorCliName(EditorType type)
{
    return type == EditorType::Pcb ? L"pcb" : L"schematic";
}

inline const wchar_t* editorDisplayName(EditorType type)
{
    return type == EditorType::Pcb ? L"PCB Editor" : L"Schematic Editor";
}

inline const wchar_t* editorDesignExtension(EditorType type)
{
    return type == EditorType::Pcb ? L".kicad_pcb" : L".kicad_sch";
}

inline const wchar_t* editorPreferredAccelerator(EditorType type)
{
    return type == EditorType::Pcb ? L"Ctrl+P" : L"Ctrl+E";
}