#include "window_detector.h"

#include "console.h"

#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <UIAutomation.h>

#include <algorithm>
#include <map>
#include <set>

namespace
{
IUIAutomation* g_uia = nullptr;

std::wstring fileNameOf(const std::wstring& path)
{
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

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

void collectElementNames(IUIAutomationTreeWalker* walker, IUIAutomationElement* element,
                         int depth, std::vector<std::wstring>& names)
{
    if( walker == nullptr || element == nullptr || depth > 4 || names.size() >= 12 )
        return;

    BSTR name = nullptr;
    if( SUCCEEDED(element->get_CurrentName(&name)) && name != nullptr )
    {
        const std::wstring text(name, SysStringLen(name));
        if( !trim(text).empty()
            && std::find(names.begin(), names.end(), text) == names.end() )
        {
            names.push_back(text);
        }
        SysFreeString(name);
    }

    IUIAutomationElement* child = nullptr;
    if( FAILED(walker->GetFirstChildElement(element, &child)) || child == nullptr )
        return;

    while( child != nullptr && names.size() < 12 )
    {
        collectElementNames(walker, child, depth + 1, names);
        IUIAutomationElement* next = nullptr;
        if( FAILED(walker->GetNextSiblingElement(child, &next)) )
            next = nullptr;
        child->Release();
        child = next;
    }
}

std::wstring collectWindowTexts(HWND hwnd)
{
    if( g_uia == nullptr || hwnd == nullptr || !IsWindow(hwnd) )
        return {};

    IUIAutomationElement* root = nullptr;
    if( FAILED(g_uia->ElementFromHandle(hwnd, &root)) || root == nullptr )
        return {};

    IUIAutomationTreeWalker* walker = nullptr;
    std::vector<std::wstring> names;
    if( SUCCEEDED(g_uia->get_ControlViewWalker(&walker)) && walker != nullptr )
    {
        collectElementNames(walker, root, 0, names);
        walker->Release();
    }
    root->Release();

    std::wstring joined;
    for( const std::wstring& name : names )
    {
        if( !joined.empty() )
            joined += L" | ";
        joined += trim(name);
    }
    return joined;
}
} // namespace

bool initializeUia(std::wstring& error)
{
    if( g_uia != nullptr )
        return true;

    const HRESULT hr = CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                                        IID_PPV_ARGS(&g_uia));
    if( FAILED(hr) || g_uia == nullptr )
    {
        error = L"cannot create UI Automation client (HRESULT 0x"
                + std::to_wstring(static_cast<unsigned long>(hr)) + L")";
        g_uia = nullptr;
        return false;
    }
    return true;
}

void shutdownUia()
{
    if( g_uia != nullptr )
    {
        g_uia->Release();
        g_uia = nullptr;
    }
}

std::wstring getWindowClassName(HWND hwnd)
{
    wchar_t buffer[256] = {};
    const int length = GetClassNameW(hwnd, buffer, static_cast<int>(std::size(buffer)));
    return length > 0 ? std::wstring(buffer, static_cast<size_t>(length)) : std::wstring();
}

std::wstring getWindowTitle(HWND hwnd)
{
    const int length = GetWindowTextLengthW(hwnd);
    if( length <= 0 )
        return {};

    std::wstring buffer(static_cast<size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(hwnd, buffer.data(), length + 1);
    buffer.resize(copied > 0 ? static_cast<size_t>(copied) : 0);
    return buffer;
}

std::vector<WindowInfo> enumerateVisibleTopLevelWindows()
{
    std::vector<WindowInfo> windows;

    EnumWindows(
            [](HWND hwnd, LPARAM lparam) -> BOOL {
                auto* out = reinterpret_cast<std::vector<WindowInfo>*>(lparam);
                if( !IsWindowVisible(hwnd) )
                    return TRUE;

                DWORD pid = 0;
                GetWindowThreadProcessId(hwnd, &pid);

                WindowInfo info;
                info.hwnd = hwnd;
                info.pid = pid;
                info.className = getWindowClassName(hwnd);
                info.title = getWindowTitle(hwnd);
                out->push_back(std::move(info));
                return TRUE;
            },
            reinterpret_cast<LPARAM>(&windows));

    return windows;
}

std::vector<WindowInfo> visibleWindowsOfProcess(DWORD pid)
{
    std::vector<WindowInfo> result;
    for( WindowInfo& info : enumerateVisibleTopLevelWindows() )
    {
        if( info.pid == pid )
            result.push_back(std::move(info));
    }
    return result;
}

bool isKiCadProcess(DWORD pid)
{
    static std::map<DWORD, bool> cache;
    if( auto it = cache.find(pid); it != cache.end() )
        return it->second;

    bool isKiCad = false;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if( process != nullptr )
    {
        wchar_t path[32768] = {};
        DWORD size = static_cast<DWORD>(std::size(path));
        if( QueryFullProcessImageNameW(process, 0, path, &size) )
            isKiCad = equalsIgnoreCase(fileNameOf(path), L"kicad.exe");
        if( GetEnvironmentVariableW(L"KICAD_OPEN_POC_DEBUG", nullptr, 0) > 0 )
            writeErrLine(L"[debug] isKiCadProcess pid=" + std::to_wstring(pid) + L" path='"
                         + path + L"' result=" + ( isKiCad ? L"true" : L"false" ));
        CloseHandle(process);
    }
    else if( GetEnvironmentVariableW(L"KICAD_OPEN_POC_DEBUG", nullptr, 0) > 0 )
    {
        writeErrLine(L"[debug] OpenProcess failed pid=" + std::to_wstring(pid) + L" error="
                     + formatWin32Error(GetLastError()));
    }

    cache[pid] = isKiCad;
    return isKiCad;
}

HWND findDirectChildByClass(HWND parent, const wchar_t* className)
{
    for( HWND child = GetWindow(parent, GW_CHILD); child != nullptr;
         child = GetWindow(child, GW_HWNDNEXT) )
    {
        const std::wstring childClass = getWindowClassName(child);
        if( equalsIgnoreCase(childClass, className) )
            return child;
    }
    return nullptr;
}

// Reads a standard status bar control's text from another process.
//
// SB_GETTEXTW carries an LPWSTR and Windows does not marshal WM_USER+xxx
// messages across processes, so the usual in-process SendMessage call cannot
// be used here. Instead the buffer is allocated inside the KiCad process and
// the status bar writes its text into that remote buffer.
std::wstring readRemoteStatusBarText(HWND statusBar, DWORD pid)
{
    if( statusBar == nullptr || !IsWindow(statusBar) )
        return {};

    HANDLE process = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE
                                         | PROCESS_QUERY_LIMITED_INFORMATION,
                                 FALSE, pid);
    if( process == nullptr )
        return {};

    constexpr UINT kSendTimeout = SMTO_ABORTIFHUNG | SMTO_BLOCK;
    constexpr DWORD kMessageTimeoutMs = 1000;

    DWORD_PTR partsResult = 0;
    if( !SendMessageTimeoutW(statusBar, SB_GETPARTS, 0, 0, kSendTimeout, kMessageTimeoutMs,
                             &partsResult)
        || partsResult == 0 )
    {
        CloseHandle(process);
        return {};
    }

    const int partCount = std::min<int>(static_cast<int>(LOWORD(partsResult)), 16);
    std::wstring combined;
    for( int part = 0; part < partCount; ++part )
    {
        DWORD_PTR lengthResult = 0;
        if( !SendMessageTimeoutW(statusBar, SB_GETTEXTLENGTHW, static_cast<WPARAM>(part), 0,
                                 kSendTimeout, kMessageTimeoutMs, &lengthResult) )
            continue;

        const size_t textLength = LOWORD(lengthResult);
        if( textLength == 0 )
            continue;

        const SIZE_T remoteBytes = ( textLength + 2 ) * sizeof(wchar_t);
        void* remoteBuffer = VirtualAllocEx(process, nullptr, remoteBytes, MEM_COMMIT | MEM_RESERVE,
                                            PAGE_READWRITE);
        if( remoteBuffer == nullptr )
            break;

        DWORD_PTR getTextResult = 0;
        const LRESULT delivered
                = SendMessageTimeoutW(statusBar, SB_GETTEXTW, static_cast<WPARAM>(part),
                                      reinterpret_cast<LPARAM>(remoteBuffer), kSendTimeout,
                                      kMessageTimeoutMs, &getTextResult);
        if( delivered != 0 && getTextResult != 0 )
        {
            std::vector<wchar_t> localBuffer(textLength + 2, L'\0');
            SIZE_T bytesRead = 0;
            if( ReadProcessMemory(process, remoteBuffer, localBuffer.data(), remoteBytes, &bytesRead)
                && bytesRead >= sizeof(wchar_t) )
            {
                const size_t available
                        = std::min(textLength, bytesRead / sizeof(wchar_t));
                std::wstring text(localBuffer.data(), available);
                const size_t terminator = text.find(L'\0');
                if( terminator != std::wstring::npos )
                    text.resize(terminator);
                if( !text.empty() )
                {
                    if( !combined.empty() )
                        combined += L"  ";
                    combined += text;
                }
            }
        }

        VirtualFreeEx(process, remoteBuffer, 0, MEM_RELEASE);
    }

    CloseHandle(process);
    return combined;
}

std::wstring statusBarTextOfWindow(HWND topWindow)
{
    if( topWindow == nullptr )
        return {};

    HWND statusBar = findDirectChildByClass(topWindow, L"msctls_statusbar32");
    if( statusBar == nullptr )
        return {};

    DWORD pid = 0;
    GetWindowThreadProcessId(statusBar, &pid);
    if( pid == 0 )
        return {};
    return readRemoteStatusBarText(statusBar, pid);
}

std::wstring describeDialogsOfProcess(DWORD pid)
{
    std::wstring description;
    for( const WindowInfo& window : visibleWindowsOfProcess(pid) )
    {
        if( !equalsIgnoreCase(window.className, L"#32770") )
            continue;

        std::wstring text = collectWindowTexts(window.hwnd);
        if( text.empty() )
            text = window.title;
        if( !description.empty() )
            description += L" ; ";
        description += L"dialog '" + window.title + L"': " + text;
    }
    return description;
}

ProjectManagerMatch findProjectManagerForProject(const std::wstring& canonicalProjectPath,
                                                 DWORD restrictToPid)
{
    ProjectManagerMatch match;

    for( const WindowInfo& window : enumerateVisibleTopLevelWindows() )
    {
        if( restrictToPid != 0 && window.pid != restrictToPid )
            continue;
        if( equalsIgnoreCase(window.className, L"#32770") )
            continue;
        if( !isKiCadProcess(window.pid) )
            continue;

        HWND statusBar = findDirectChildByClass(window.hwnd, L"msctls_statusbar32");
        if( statusBar == nullptr || GetAncestor(statusBar, GA_ROOT) != window.hwnd )
            continue;

        const std::wstring statusText = readRemoteStatusBarText(statusBar, window.pid);

        if( GetEnvironmentVariableW(L"KICAD_OPEN_POC_DEBUG", nullptr, 0) > 0 )
        {
            writeErrLine(L"[debug] candidate pid=" + std::to_wstring(window.pid) + L" title='"
                         + window.title + L"' statusBar=" + formatHwnd(statusBar) + L" status='"
                         + statusText + L"'");
        }

        if( statusText.empty() )
            continue;

        if( !containsPathIgnoreCase(statusText, canonicalProjectPath) )
            continue;

        match.found = true;
        match.hwnd = window.hwnd;
        match.pid = window.pid;
        match.title = window.title;
        match.statusText = statusText;
        return match;
    }

    return match;
}

SchematicWindowMatch findSchematicWindow(DWORD pid, HWND projectManager,
                                         const std::wstring& projectStem,
                                         const std::wstring& editorLabel)
{
    SchematicWindowMatch match;
    if( editorLabel.empty() )
        return match;

    const std::wstring suffix = L" \u2014 " + editorLabel;

    for( const WindowInfo& window : visibleWindowsOfProcess(pid) )
    {
        if( window.hwnd == projectManager )
            continue;
        if( !equalsIgnoreCase(window.className, L"wxWindowNR") )
            continue;
        if( !endsWith(window.title, suffix) )
            continue;

        std::wstring prefix = window.title.substr(0, window.title.size() - suffix.size());
        if( !prefix.empty() && prefix.front() == L'*' )
            prefix.erase(prefix.begin());

        // The root schematic title starts with the root schematic file stem.
        // "[Read Only]" and similar decorations follow the stem and still match.
        if( !startsWith(prefix, projectStem) )
            continue;

        match.found = true;
        match.hwnd = window.hwnd;
        match.title = window.title;
        return match;
    }

    return match;
}