#pragma once

#include "editor.h"

#include <string>

struct ResolvedProject
{
    std::wstring projectPath;   // Canonical absolute path to the .kicad_pro file.
    std::wstring designPath;    // Canonical absolute path to the requested editor's design file.
    std::wstring projectStem;   // File name without extension, for example 测试板.
    std::wstring projectDir;
    EditorType editor = EditorType::Schematic;
};

struct ResolveResult
{
    bool ok = false;
    ResolvedProject project;
    std::wstring error;
};

// Resolves the input path to an existing .kicad_pro file and the same-stem
// design file required by the requested editor (.kicad_sch for schematic,
// .kicad_pcb for PCB). Never creates or modifies anything, and does not
// require the other editor's design file to exist.
ResolveResult resolveProject(const std::wstring& inputPath, EditorType editor);