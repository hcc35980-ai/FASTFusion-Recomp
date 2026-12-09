// "FAST Fusion.exe", the one program beside the "FAST Fusion" folder (tools/release_fast.sh and tools/package_fast.sh build
// it): the title screen with PLAY, SETTINGS and QUIT, the game files and the one-time game code build.
//   --direct    straight into the game with the saved settings (RecompLauncher's Play; the title screen still comes up
//               while no game files are chosen or the game code isn't built)
//   a file "update_restart" left in the "FAST Fusion" folder: an update was installed from the title screen, this
//               program starts again (the new one)
//   --prepare   the setup without a window; its progress lines go to this program's own standard output
// It starts lasrecomp.exe in the "FAST Fusion" folder with no console window and waits for it, so whoever started it
// (RecompLauncher, Steam, a script) sees the game's run time and exit code. Only one runs at a time.
// Arguments pass through. An "extracted" folder beside the program is passed as the default game files folder.
// RecompLauncher: RECOMPLAUNCHER_DATA (its recompdata folder) becomes the data folder - settings, saves, the cache and
// the unpacked game go there instead of the "FAST Fusion" folder.
#include <windows.h>
#include <stdbool.h>
#include <wchar.h>

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR args, int show) {
    (void)inst, (void)prev, (void)show;
    static wchar_t dir[2048], app[2400], exe[2600], game[2400], logp[2600], cmd[8192], data[2048];
    DWORD n = GetModuleFileNameW(NULL, dir, 2048);
    if (!n || n >= 2048) return 1;
    wchar_t *slash = wcsrchr(dir, L'\\');
    if (!slash) return 1;
    *slash = 0;
    swprintf(app, 2400, L"%ls\\FAST Fusion", dir);
    swprintf(exe, 2600, L"%ls\\lasrecomp.exe", app);
    swprintf(game, 2400, L"%ls\\extracted", dir);
    bool prepare = args && wcsstr(args, L"--prepare");
    if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) {
        if (!prepare) MessageBoxW(NULL, L"The \"FAST Fusion\" folder with lasrecomp.exe must be beside this program.", L"FAST Fusion Recomp", MB_ICONERROR);
        return 1;
    }
    // one at a time: the game (or the start screen) inherits this handle and so keeps the name taken until it exits
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE one = CreateMutexW(&sa, FALSE, L"Local\\FASTFusionRecompRunning");
    if (one && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (!prepare) MessageBoxW(NULL, L"FAST Fusion is already running. Close it first.", L"FAST Fusion Recomp", MB_ICONINFORMATION);
        return prepare ? 1 : 0;
    }
    DWORD dn = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", data, 2048);
    if (dn && dn < 2048) {
        CreateDirectoryW(data, NULL);
        SetEnvironmentVariableW(L"LARECOMP_DATA_ROOT", data);
        swprintf(logp, 2600, L"%ls\\log.txt", data);
    } else swprintf(logp, 2600, L"%ls\\log.txt", app);
    for (wchar_t *p = game; *p; p++) if (*p == L'\\') *p = L'/';
    swprintf(cmd, 8192, L"\"%ls\" \"%ls\" %ls", exe, game, args ? args : L"");
    STARTUPINFOW si = {.cb = sizeof si};
    HANDLE log = CreateFileW(logp, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (log != INVALID_HANDLE_VALUE) {
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = si.hStdError = log;
        if (prepare && out && out != INVALID_HANDLE_VALUE) {  // (the progress lines: to whoever reads ours)
            SetHandleInformation(out, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
            si.hStdOutput = out;
        }
    }
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, app, &si, &pi)) {
        if (!prepare) MessageBoxW(NULL, L"Could not start lasrecomp.exe.", L"FAST Fusion Recomp", MB_ICONERROR);
        return 1;
    }
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    static wchar_t mark[2600];
    swprintf(mark, 2600, L"%ls\\update_restart", app);
    if (!prepare && DeleteFileW(mark)) {  // an update was installed from the title screen: the new program takes over
        static wchar_t self[2048], again[2200];
        if (one) CloseHandle(one);
        if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
        DWORD sn = GetModuleFileNameW(NULL, self, 2048);
        if (sn && sn < 2048) {
            swprintf(again, 2200, L"\"%ls\"", self);
            STARTUPINFOW s2 = {.cb = sizeof s2};
            PROCESS_INFORMATION p2;
            if (CreateProcessW(self, again, NULL, NULL, FALSE, 0, NULL, dir, &s2, &p2)) CloseHandle(p2.hThread), CloseHandle(p2.hProcess);
        }
        return 0;
    }
    return (int)code;
}
