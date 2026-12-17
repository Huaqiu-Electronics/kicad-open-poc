#pragma once

#include <string>

struct ResolvedProject
{
    std::wstring projectPath;   // Canonical absolute path to the .kicad_pro file.
    std::wstring schematicPath; // Canonical absolute path to the same-stem .kicad_sch file.
    std::wstring projectStem;   // File name without extension, for example 测试板.
    std::wstring projectDir;
};

struct ResolveResult
{
    bool ok = false;
    ResolvedProject project;
    std::wstring error;
};

// Resolves the input path to an existing .kicad_pro file and its same-stem
// .kicad_sch root schematic. Never creates or modifies anything.
ResolveResult resolveProject(const std::wstring& inputPath);