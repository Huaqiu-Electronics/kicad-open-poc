#include "console.h"
#include "editor.h"
#include "editor_invoker.h"
#include "kicad_launcher.h"
#include "project_resolver.h"
#include "window_detector.h"

#include <windows.h>
#include <objbase.h>

#include <string>
#include <vector>

namespace
{
constexpr DWORD kDefaultTimeoutMs = 30000;
constexpr DWORD kPollIntervalMs = 100;
// A transient progress dialog (for example while an editor loads its files)
// must not be mistaken for a failure; only a dialog that stays up is treated
// as blocking.
constexpr ULONGLONG kDialogGraceMs = 1500;

void printUsage()
{
    writeOutLine(L"Usage: kicad-open-poc.exe [options] <path-to-project.kicad_pro>");
    writeOutLine(L"");
    writeOutLine(L"Opens a KiCad 10 project in Project Manager and invokes the requested");
    writeOutLine(L"native editor command, leaving Project Manager and the editor open.");
    writeOutLine(L"");
    writeOutLine(L"Options:");
    writeOutLine(L"  --editor <type>      editor to open: schematic (default) or pcb");
    writeOutLine(L"  --kicad <path>       kicad.exe to use (default: KICAD_OPEN_POC_KICAD,");
    writeOutLine(L"                       then %LOCALAPPDATA%\\Programs\\KiCad\\10.0\\bin\\kicad.exe)");
    writeOutLine(L"  --timeout-ms <ms>    wait budget per stage (default: 30000)");
    writeOutLine(L"  -h, --help           show this help");
}

std::wstring visibleWindowSummary(DWORD pid)
{
    std::wstring summary;
    for( const WindowInfo& window : visibleWindowsOfProcess(pid) )
    {
        if( !summary.empty() )
            summary += L"; ";
        summary += L"class=" + window.className + L" title='" + window.title + L"'";
    }
    return summary.empty() ? L"<no visible top-level windows>" : summary;
}

struct ParsedArgs
{
    std::wstring projectPath;
    std::wstring kicadPath;
    EditorType editor = EditorType::Schematic;
    DWORD timeoutMs = kDefaultTimeoutMs;
    bool showHelp = false;
    std::wstring error;
};

ParsedArgs parseArgs(int argc, wchar_t** argv)
{
    ParsedArgs parsed;

    for( int i = 1; i < argc; ++i )
    {
        const std::wstring arg = argv[i];
        if( arg == L"-h" || arg == L"--help" )
        {
            parsed.showHelp = true;
        }
        else if( arg == L"--editor" )
        {
            if( i + 1 >= argc )
            {
                parsed.error = L"--editor requires a value (schematic or pcb)";
                return parsed;
            }
            const std::wstring value = argv[++i];
            if( equalsIgnoreCase(value, L"schematic") )
                parsed.editor = EditorType::Schematic;
            else if( equalsIgnoreCase(value, L"pcb") )
                parsed.editor = EditorType::Pcb;
            else
            {
                parsed.error = L"invalid editor value '" + value
                               + L"'; expected 'schematic' or 'pcb'";
                return parsed;
            }
        }
        else if( arg == L"--kicad" )
        {
            if( i + 1 >= argc )
            {
                parsed.error = L"--kicad requires a path";
                return parsed;
            }
            parsed.kicadPath = argv[++i];
        }
        else if( arg == L"--timeout-ms" )
        {
            if( i + 1 >= argc )
            {
                parsed.error = L"--timeout-ms requires a number";
                return parsed;
            }

            wchar_t* end = nullptr;
            const unsigned long value = wcstoul(argv[++i], &end, 10);
            if( end == nullptr || *end != L'\0' || value == 0 || value > 600000 )
            {
                parsed.error = L"--timeout-ms must be between 1 and 600000";
                return parsed;
            }
            parsed.timeoutMs = static_cast<DWORD>(value);
        }
        else if( !arg.empty() && arg[0] == L'-' )
        {
            parsed.error = L"unknown option: " + arg;
            return parsed;
        }
        else if( parsed.projectPath.empty() )
        {
            parsed.projectPath = arg;
        }
        else
        {
            parsed.error = L"more than one project path was supplied";
            return parsed;
        }
    }

    return parsed;
}

bool waitForProjectManager(DWORD pid, HANDLE processHandle,
                           const std::wstring& projectPath, DWORD timeoutMs,
                           ProjectManagerMatch& match, std::wstring& error)
{
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    std::wstring pendingDialog;
    ULONGLONG pendingDialogSince = 0;

    for( ;; )
    {
        match = findProjectManagerForProject(projectPath, pid);
        if( match.found )
            return true;

        const std::wstring dialogs = describeDialogsOfProcess(pid);
        if( !dialogs.empty() )
        {
            const ULONGLONG now = GetTickCount64();
            if( dialogs != pendingDialog )
            {
                pendingDialog = dialogs;
                pendingDialogSince = now;
            }
            if( now - pendingDialogSince >= kDialogGraceMs )
            {
                error = L"KiCad opened a dialog instead of a Project Manager for this project: "
                        + dialogs;
                return false;
            }
        }
        else
        {
            pendingDialog.clear();
            pendingDialogSince = 0;
        }

        if( processHandle != nullptr && WaitForSingleObject(processHandle, 0) == WAIT_OBJECT_0 )
        {
            DWORD exitCode = 0;
            GetExitCodeProcess(processHandle, &exitCode);
            error = L"kicad.exe exited with code " + std::to_wstring(exitCode)
                    + L" before its Project Manager window appeared";
            return false;
        }

        if( GetTickCount64() >= deadline )
        {
            error = L"timed out after " + std::to_wstring(timeoutMs)
                    + L" ms waiting for a Project Manager whose status bar shows '"
                    + projectPath + L"'. Visible windows of pid " + std::to_wstring(pid) + L": "
                    + visibleWindowSummary(pid);
            return false;
        }

        Sleep(kPollIntervalMs);
    }
}

bool waitForEditorWindow(EditorType editor, DWORD pid, HWND projectManager,
                         const std::wstring& projectStem, const std::wstring& editorLabel,
                         DWORD timeoutMs, EditorWindowMatch& match, std::wstring& error)
{
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    const std::wstring displayName = editorDisplayName(editor);
    std::wstring pendingDialog;
    ULONGLONG pendingDialogSince = 0;

    for( ;; )
    {
        match = findEditorWindow(pid, projectManager, projectStem, editorLabel);
        if( match.found )
            return true;

        if( !IsWindow(projectManager) )
        {
            error = L"Project Manager window was closed before the " + displayName
                    + L" window appeared";
            return false;
        }

        const std::wstring dialogs = describeDialogsOfProcess(pid);
        if( !dialogs.empty() )
        {
            const ULONGLONG now = GetTickCount64();
            if( dialogs != pendingDialog )
            {
                pendingDialog = dialogs;
                pendingDialogSince = now;
            }
            if( now - pendingDialogSince >= kDialogGraceMs )
            {
                error = L"KiCad opened a dialog while launching the " + displayName + L": "
                        + dialogs;
                return false;
            }
        }
        else
        {
            pendingDialog.clear();
            pendingDialogSince = 0;
        }

        if( GetTickCount64() >= deadline )
        {
            error = L"timed out after " + std::to_wstring(timeoutMs)
                    + L" ms waiting for the " + displayName + L" window titled '"
                    + projectStem + L" \u2014 " + editorLabel + L"' in process "
                    + std::to_wstring(pid) + L". Visible windows: "
                    + visibleWindowSummary(pid);
            return false;
        }

        Sleep(kPollIntervalMs);
    }
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8);

    const ParsedArgs args = parseArgs(argc, argv);
    if( args.showHelp )
    {
        printUsage();
        return 0;
    }
    if( !args.error.empty() )
    {
        writeErrLine(L"[error] " + args.error);
        printUsage();
        return 2;
    }
    if( args.projectPath.empty() )
    {
        writeErrLine(L"[error] missing project path");
        printUsage();
        return 2;
    }

    const std::wstring operation = editorCliName(args.editor);
    const std::wstring displayName = editorDisplayName(args.editor);

    // --- 1. Project resolution ------------------------------------------------
    const ResolveResult resolved = resolveProject(args.projectPath, args.editor);
    if( !resolved.ok )
    {
        writeErrLine(L"[error] " + operation + L" project resolution: " + resolved.error);
        return 3;
    }

    const ResolvedProject& project = resolved.project;
    writeOutLine(L"[resolve] editor:    " + operation);
    writeOutLine(L"[resolve] project:   " + project.projectPath);
    writeOutLine(L"[resolve] " + operation + L": " + project.designPath);

    // --- 2. UI Automation client (text observation only) -----------------------
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if( FAILED(com) && com != RPC_E_CHANGED_MODE )
    {
        writeErrLine(L"[error] " + operation + L" COM initialization failed (HRESULT 0x"
                     + std::to_wstring(static_cast<unsigned long>(com)) + L")");
        return 4;
    }

    std::wstring uiaError;
    if( !initializeUia(uiaError) )
    {
        writeErrLine(L"[error] " + operation + L" UI Automation initialization: " + uiaError);
        CoUninitialize();
        return 4;
    }

    int exitCode = 0;
    HANDLE launchedProcess = nullptr;

    // --- 3. Reuse an existing Project Manager for this project or launch one ----
    ProjectManagerMatch pm = findProjectManagerForProject(project.projectPath);
    if( pm.found )
    {
        writeOutLine(L"[pm] reusing existing Project Manager: hwnd=" + formatHwnd(pm.hwnd)
                     + L" pid=" + std::to_wstring(pm.pid) + L" title='" + pm.title + L"'");
    }
    else
    {
        const std::wstring executable =
                args.kicadPath.empty() ? defaultKiCadExecutable() : args.kicadPath;
        writeOutLine(L"[launch] kicad.exe: " + executable);

        LaunchResult launch = launchKiCad(executable, project.projectPath);
        if( !launch.launched )
        {
            writeErrLine(L"[error] " + operation + L" KiCad launch: " + launch.error);
            shutdownUia();
            if( SUCCEEDED(com) )
                CoUninitialize();
            return 4;
        }

        launchedProcess = launch.processHandle;
        writeOutLine(L"[launch] started kicad.exe pid=" + std::to_wstring(launch.pid));

        std::wstring waitError;
        if( !waitForProjectManager(launch.pid, launch.processHandle, project.projectPath,
                                   args.timeoutMs, pm, waitError) )
        {
            writeErrLine(L"[error] " + operation + L" Project Manager: " + waitError);
            CloseHandle(launchedProcess);
            shutdownUia();
            if( SUCCEEDED(com) )
                CoUninitialize();
            return 5;
        }

        writeOutLine(L"[pm] Project Manager opened: hwnd=" + formatHwnd(pm.hwnd)
                     + L" pid=" + std::to_wstring(pm.pid) + L" title='" + pm.title + L"'");
    }

    writeOutLine(L"[identity] status bar: " + pm.statusText);
    writeOutLine(L"[identity] verified project path in Project Manager status bar");

    // --- 4. Locate and invoke the requested native editor command ---------------
    const EditorCommand command = findEditorCommand(pm.hwnd, args.editor);
    if( !command.found )
    {
        writeErrLine(L"[error] " + operation + L" editor invocation: " + command.error);
        exitCode = 6;
    }
    else if( !command.enabled )
    {
        writeErrLine(L"[error] " + operation + L" editor invocation: " + command.error);
        exitCode = 6;
    }
    else
    {
        const EditorWindowMatch before = findEditorWindow(pm.pid, pm.hwnd, project.projectStem,
                                                          command.label);

        writeOutLine(L"[invoke] " + operation
                     + L": UIA exposes no menu/button patterns on the wxWidgets Project Manager;"
                       L" using native HMENU id "
                     + std::to_wstring(command.commandId) + L" ('" + command.menuText
                     + L"') via WM_COMMAND");
        if( before.found )
            writeOutLine(L"[window] " + operation + L": " + displayName + L" already open: hwnd="
                         + formatHwnd(before.hwnd) + L" title='" + before.title
                         + L"'; asking Project Manager to raise it");

        std::wstring invokeError;
        if( !postMenuCommand(pm.hwnd, command.commandId, invokeError) )
        {
            writeErrLine(L"[error] " + operation + L" editor invocation: " + invokeError);
            exitCode = 6;
        }
        else
        {
            EditorWindowMatch editorWindow;
            std::wstring waitError;
            if( !waitForEditorWindow(args.editor, pm.pid, pm.hwnd, project.projectStem,
                                     command.label, args.timeoutMs, editorWindow, waitError) )
            {
                writeErrLine(L"[error] " + operation + L" editor window: " + waitError);
                exitCode = 7;
            }
            else
            {
                writeOutLine(L"[window] " + operation + L": " + displayName + L" "
                             + std::wstring(before.found ? L"already present" : L"window appeared")
                             + L": hwnd=" + formatHwnd(editorWindow.hwnd) + L" title='"
                             + editorWindow.title + L"' pid=" + std::to_wstring(pm.pid));
                writeOutLine(L"[done] Project Manager remains open and " + displayName
                             + L" is ready for '" + project.projectStem + L"'");
            }
        }
    }

    if( launchedProcess != nullptr )
        CloseHandle(launchedProcess);
    shutdownUia();
    if( SUCCEEDED(com) )
        CoUninitialize();
    return exitCode;
}