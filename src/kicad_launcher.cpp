#include "kicad_launcher.h"

#include "console.h"

#include <vector>

namespace
{
std::wstring getEnvironment(const wchar_t* name)
{
    DWORD needed = GetEnvironmentVariableW(name, nullptr, 0);
    if( needed == 0 )
        return {};

    std::wstring value(needed, L'\0');
    DWORD written = GetEnvironmentVariableW(name, value.data(), needed);
    if( written == 0 || written >= needed )
        return {};

    value.resize(written);
    return value;
}

bool fileExists(const std::wstring& path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && ( attributes & FILE_ATTRIBUTE_DIRECTORY ) == 0;
}

HANDLE openNul()
{
    SECURITY_ATTRIBUTES attributes{};
    attributes.nLength = sizeof(attributes);
    attributes.bInheritHandle = TRUE;

    return CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       &attributes, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
}
} // namespace

std::wstring defaultKiCadExecutable()
{
    if( std::wstring configured = getEnvironment(L"KICAD_OPEN_POC_KICAD"); !configured.empty() )
        return configured;

    if( std::wstring localAppData = getEnvironment(L"LOCALAPPDATA"); !localAppData.empty() )
    {
        const std::wstring candidate = localAppData + L"\\Programs\\KiCad\\10.0\\bin\\kicad.exe";
        if( fileExists(candidate) )
            return candidate;
    }

    if( std::wstring programFiles = getEnvironment(L"ProgramFiles"); !programFiles.empty() )
        return programFiles + L"\\KiCad\\10.0\\bin\\kicad.exe";

    return L"C:\\Program Files\\KiCad\\10.0\\bin\\kicad.exe";
}

LaunchResult launchKiCad(const std::wstring& executable, const std::wstring& projectPath)
{
    LaunchResult result;
    result.executable = executable;

    if( !fileExists(executable) )
    {
        result.error = L"KiCad executable not found: " + executable
                       + L" (pass --kicad <path> or set KICAD_OPEN_POC_KICAD)";
        return result;
    }

    // CreateProcessW receives a mutable command line. Each argument is quoted;
    // project paths cannot contain quotes (checked by resolveProject).
    std::wstring commandLine = L"\"" + executable + L"\" \"" + projectPath + L"\"";
    std::vector<wchar_t> mutableCommandLine(commandLine.begin(), commandLine.end());
    mutableCommandLine.push_back(L'\0');

    HANDLE nul = openNul();
    if( nul == INVALID_HANDLE_VALUE )
    {
        result.error = L"cannot open NUL for child stdio: " + formatWin32Error(GetLastError());
        return result;
    }

    // Only the NUL handle may be inherited. Without an explicit handle list,
    // bInheritHandles=TRUE would also leak the caller's stdout pipe into
    // kicad.exe and keep redirected pipelines open until KiCad exits.
    SIZE_T attributeSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
    std::vector<BYTE> attributeBuffer(attributeSize);
    auto* attributes =
            reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeBuffer.data());
    if( !InitializeProcThreadAttributeList(attributes, 1, 0, &attributeSize) )
    {
        const DWORD error = GetLastError();
        CloseHandle(nul);
        result.error = L"InitializeProcThreadAttributeList failed: " + formatWin32Error(error);
        return result;
    }

    HANDLE inheritedHandles[1] = { nul };
    if( !UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                   inheritedHandles, sizeof(inheritedHandles), nullptr, nullptr) )
    {
        const DWORD error = GetLastError();
        DeleteProcThreadAttributeList(attributes);
        CloseHandle(nul);
        result.error = L"UpdateProcThreadAttribute failed: " + formatWin32Error(error);
        return result;
    }

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = nul;
    startup.StartupInfo.hStdOutput = nul;
    startup.StartupInfo.hStdError = nul;
    startup.lpAttributeList = attributes;

    PROCESS_INFORMATION process{};
    const BOOL created = CreateProcessW(
            executable.c_str(), mutableCommandLine.data(), nullptr, nullptr, TRUE,
            CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
            &startup.StartupInfo, &process);
    const DWORD createError = created ? 0 : GetLastError();
    DeleteProcThreadAttributeList(attributes);
    CloseHandle(nul);

    if( !created )
    {
        result.error = L"CreateProcessW failed for '" + executable + L"': "
                       + formatWin32Error(createError);
        return result;
    }

    CloseHandle(process.hThread);
    result.launched = true;
    result.pid = process.dwProcessId;
    result.processHandle = process.hProcess;
    return result;
}