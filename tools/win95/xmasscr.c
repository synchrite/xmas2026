/* XMAS.SCR: a Windows 95/98 screen saver that is nothing but a doorway.  Windows starts it with /s
 * when the machine has been left alone; it starts "XMAS.EXE /S" (the DOS program's own screen saver,
 * which ends at the first key or movement of the mouse) and waits until that has gone.
 * Where XMAS.EXE lives is read from WIN.INI, [XMAS2026] Dir=..., and is C:\XMAS2026 without it.
 * No C library: only KERNEL32 and USER32, so it loads on the first Windows 95.
 * Built by tools/win95/build.sh with zig cc. */
#include <windows.h>

static char *copy(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }

void WINAPI entry(void)
{
    char dir[200], cmd[260], msg[360], *p = GetCommandLineA(), *e;
    int mode;
    if (*p == '"') { for (p++; *p && *p != '"'; p++) ; if (*p) p++; } else while (*p && *p != ' ') p++;
    while (*p == ' ') p++;
    if (*p == '/' || *p == '-') p++;
    mode = *p | 0x20;                           /* s run, p preview in the little monitor, a password, c or nothing: settings */
    GetProfileStringA("XMAS2026", "Dir", "C:\\XMAS2026", dir, sizeof dir);
    e = dir; while (*e) e++;
    if (e > dir && e[-1] == '\\') *--e = 0;
    if (mode == 's') {
        STARTUPINFOA si; PROCESS_INFORMATION pi;
        HANDLE one = CreateMutexA(NULL, TRUE, "XMAS2026Saver");
        int i;
        if (GetLastError() == ERROR_ALREADY_EXISTS) ExitProcess(0);
        for (i = 0; i < (int)sizeof si; i++) ((char *)&si)[i] = 0;
        si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_SHOWMAXIMIZED;
        copy(copy(copy(cmd, dir), "\\XMAS.EXE"), " /S");
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, INFINITE);
            CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
        } else {
            copy(copy(copy(msg, "XMAS.EXE was not found in "), dir), ".\nRun INSTALL.BAT from the XMAS 2026 disk, or put the folder's name in WIN.INI:\n\n[XMAS2026]\nDir=C:\\XMAS2026");
            MessageBoxA(NULL, msg, "XMAS 2026", MB_OK | MB_ICONEXCLAMATION);
        }
        if (one) CloseHandle(one);
    } else if (mode != 'p' && mode != 'a') {
        copy(copy(copy(msg, "XMAS 2026 screen saver.\n\nIt plays the program in "), dir),
             "\nwith any .MOD tunes it finds in that folder.\nThere is nothing to set here; sound and graphics are set by XMAS /SETUP.");
        MessageBoxA(NULL, msg, "XMAS 2026", MB_OK | MB_ICONINFORMATION);
    }
    ExitProcess(0);
}
