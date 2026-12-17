#include "console.h"

#include <algorithm>

namespace
{
void writeToHandle(HANDLE handle, const std::wstring& text, bool newline)
{
    if( handle == nullptr || handle == INVALID_HANDLE_VALUE )
        return;

    std::wstring line = text;
    if( newline )
        line += L"\n";

    DWORD mode = 0;
    if( GetConsoleMode(handle, &mode) )
    {
        DWORD written = 0;
        WriteConsoleW(handle, line.c_str(), static_cast<DWORD>(line.size()), &written, nullptr);
        return;
    }

    int size = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), static_cast<int>(line.size()), nullptr,
                                   0, nullptr, nullptr);
    if( size <= 0 )
        return;

    std::string utf8(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, line.c_str(), static_cast<int>(line.size()), utf8.data(), size,
                        nullptr, nullptr);

    DWORD written = 0;
    WriteFile(handle, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
}
} // namespace

void writeOutLine(const std::wstring& text)
{
    writeToHandle(GetStdHandle(STD_OUTPUT_HANDLE), text, true);
}

void writeErrLine(const std::wstring& text)
{
    writeToHandle(GetStdHandle(STD_ERROR_HANDLE), text, true);
}

std::wstring formatWin32Error(DWORD error)
{
    wchar_t* buffer = nullptr;
    DWORD size = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM
                                        | FORMAT_MESSAGE_IGNORE_INSERTS,
                                nullptr, error, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                                reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);

    std::wstring message;
    if( size > 0 && buffer != nullptr )
        message.assign(buffer, size);
    if( buffer != nullptr )
        LocalFree(buffer);

    while( !message.empty() && ( message.back() == L'\r' || message.back() == L'\n' || message.back() == L' ' ) )
        message.pop_back();

    if( message.empty() )
        message = L"unknown error";

    return message + L" (Win32 error " + std::to_wstring(error) + L")";
}

std::wstring formatHwnd(HWND hwnd)
{
    const uintptr_t value = reinterpret_cast<uintptr_t>(hwnd);
    wchar_t buffer[32] = {};
    swprintf_s(buffer, L"0x%llX", static_cast<unsigned long long>(value));
    return buffer;
}

std::wstring toLowerAscii(std::wstring text)
{
    std::transform(text.begin(), text.end(), text.begin(),
                   [](wchar_t c) { return ( c >= L'A' && c <= L'Z' ) ? static_cast<wchar_t>(c - L'A' + L'a') : c; });
    return text;
}

bool equalsIgnoreCase(const std::wstring& a, const std::wstring& b)
{
    return CompareStringOrdinal(a.c_str(), static_cast<int>(a.size()), b.c_str(),
                                static_cast<int>(b.size()), TRUE)
           == CSTR_EQUAL;
}

bool startsWith(const std::wstring& text, const std::wstring& prefix)
{
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

bool endsWith(const std::wstring& text, const std::wstring& suffix)
{
    return text.size() >= suffix.size()
           && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::wstring normalizeForCompare(const std::wstring& path)
{
    std::wstring normalized = path;
    std::replace(normalized.begin(), normalized.end(), L'/', L'\\');
    CharLowerBuffW(normalized.data(), static_cast<DWORD>(normalized.size()));
    return normalized;
}

bool containsPathIgnoreCase(const std::wstring& haystack, const std::wstring& canonicalPath)
{
    const std::wstring needle = normalizeForCompare(canonicalPath);
    if( needle.empty() )
        return false;

    const std::wstring normalized = normalizeForCompare(haystack);
    return normalized.find(needle) != std::wstring::npos;
}