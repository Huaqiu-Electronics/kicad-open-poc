#pragma once

#include <windows.h>
#include <string>

// Writes a Unicode line to stdout/stderr. Console handles use WriteConsoleW;
// redirected handles receive UTF-8 so PowerShell and files decode Chinese paths.
void writeOutLine(const std::wstring& text);
void writeErrLine(const std::wstring& text);

std::wstring formatWin32Error(DWORD error);
std::wstring formatHwnd(HWND hwnd);
std::wstring toLowerAscii(std::wstring text);
bool equalsIgnoreCase(const std::wstring& a, const std::wstring& b);
bool startsWith(const std::wstring& text, const std::wstring& prefix);
bool endsWith(const std::wstring& text, const std::wstring& suffix);

// Case-insensitive, separator-normalized substring search used to compare the
// canonical project path against text supplied by KiCad.
std::wstring normalizeForCompare(const std::wstring& path);
bool containsPathIgnoreCase(const std::wstring& haystack, const std::wstring& canonicalPath);