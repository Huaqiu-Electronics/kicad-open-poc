#include "project_resolver.h"

#include "console.h"

#include <windows.h>

#include <algorithm>
#include <vector>

namespace
{
std::wstring getFullPath(const std::wstring& path)
{
    DWORD needed = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if( needed == 0 )
        return {};

    std::wstring buffer(needed, L'\0');
    DWORD written = GetFullPathNameW(path.c_str(), needed, buffer.data(), nullptr);
    if( written == 0 || written >= needed )
        return {};

    buffer.resize(written);
    return buffer;
}

std::wstring canonicalize(const std::wstring& fullPath)
{
    // Prefer the long form (no 8.3 components) to match what KiCad displays.
    DWORD needed = GetLongPathNameW(fullPath.c_str(), nullptr, 0);
    if( needed > 0 )
    {
        std::wstring buffer(needed, L'\0');
        DWORD written = GetLongPathNameW(fullPath.c_str(), buffer.data(), needed);
        if( written > 0 && written < needed )
        {
            buffer.resize(written);
            return buffer;
        }
    }
    return fullPath;
}

bool fileExists(const std::wstring& path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && ( attributes & FILE_ATTRIBUTE_DIRECTORY ) == 0;
}

std::wstring replaceExtension(const std::wstring& path, const std::wstring& newExtension)
{
    const size_t slash = path.find_last_of(L"\\/");
    const size_t dot = path.find_last_of(L'.');
    if( dot == std::wstring::npos || ( slash != std::wstring::npos && dot < slash ) )
        return path + newExtension;
    return path.substr(0, dot) + newExtension;
}

std::wstring fileNameOf(const std::wstring& path)
{
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}
} // namespace

ResolveResult resolveProject(const std::wstring& inputPath, EditorType editor)
{
    ResolveResult result;

    if( inputPath.empty() )
    {
        result.error = L"no project path was supplied";
        return result;
    }

    if( inputPath.find(L'"') != std::wstring::npos )
    {
        result.error = L"project path contains a quote character and cannot be passed to kicad.exe";
        return result;
    }

    std::wstring full = getFullPath(inputPath);
    if( full.empty() )
    {
        result.error = L"cannot resolve an absolute path for '" + inputPath + L"': "
                       + formatWin32Error(GetLastError());
        return result;
    }

    std::replace(full.begin(), full.end(), L'/', L'\\');
    full = canonicalize(full);

    const std::wstring fileName = fileNameOf(full);
    if( !endsWith(toLowerAscii(fileName), L".kicad_pro") )
    {
        result.error = L"expected a .kicad_pro project file, got '" + full + L"'";
        return result;
    }

    if( !fileExists(full) )
    {
        result.error = L"project file does not exist: " + full;
        return result;
    }

    const std::wstring designExtension = editorDesignExtension(editor);
    const std::wstring designPath = canonicalize(replaceExtension(full, designExtension));
    if( !fileExists(designPath) )
    {
        result.error = editor == EditorType::Pcb
                               ? L"PCB file does not exist (expected same-stem .kicad_pcb): "
                                         + designPath
                               : L"root schematic does not exist (expected same-stem .kicad_sch): "
                                         + designPath;
        return result;
    }

    result.project.projectPath = full;
    result.project.designPath = designPath;
    result.project.projectStem = fileName.substr(0, fileName.size() - 10); // strip ".kicad_pro"
    result.project.projectDir = full.substr(0, full.find_last_of(L'\\'));
    result.project.editor = editor;
    result.ok = true;
    return result;
}