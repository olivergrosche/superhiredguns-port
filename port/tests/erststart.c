/* The first start under Windows on a desktop nobody sees: erststart <program> <files, as the player would type them into the dialog: "a" "b" ...> [second try] ...
 * waits for the page, presses Enter ("choose files"), fills in the file dialog, and after the last try Enter again ("play"). HG_STARTBILD=<prefix> keeps the pages as pictures. Nothing appears on the real screen.
 * erststart <program> -zieh <file> ... drops the files on the window instead, as the Explorer does. */
#include <windows.h>
#include <shlobj.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
static DWORD s_pid; static HWND s_w; static wchar_t s_all[8000];
static BOOL CALLBACK top(HWND h, LPARAM l) { DWORD p; wchar_t c[80]; GetWindowThreadProcessId(h, &p); GetClassNameW(h, c, 80); if (p == s_pid && IsWindowVisible(h) && !wcscmp(c, (const wchar_t *)l)) s_w = h; return TRUE; }
static BOOL CALLBACK text(HWND h, LPARAM l) { wchar_t t[2000]; (void)l; GetWindowTextW(h, t, 2000); if (*t) { wcscat(s_all, L" | "); wcscat(s_all, t); } return TRUE; }
static HWND wait(HDESK d, const wchar_t *cls, int ms) { for (s_w = NULL; ms > 0 && !s_w; ms -= 50) { Sleep(50); EnumDesktopWindows(d, top, (LPARAM)cls); } return s_w; }
static void show(const char *n, HWND h) { wchar_t t[300]; char u[9000]; *s_all = 0; GetWindowTextW(h, t, 300); EnumChildWindows(h, text, 0); WideCharToMultiByte(CP_UTF8, 0, t, -1, u, 300, 0, 0); printf("%s: [%s]", n, u); WideCharToMultiByte(CP_UTF8, 0, s_all, -1, u, sizeof u, 0, 0); for (char *p = u; *p; p++) if (*p == '\n' || *p == '\r') *p = ' '; printf("%.900s\n", u); }
static void key(HWND h, int k) { const LPARAM l = 1 | (LPARAM)MapVirtualKeyW(k, MAPVK_VK_TO_VSC) << 16; PostMessageW(h, WM_KEYDOWN, k, l); Sleep(60); PostMessageW(h, WM_KEYUP, k, l | 0xC0000000); }
int wmain(int ac, wchar_t **av)
{
    HDESK d = CreateDesktopW(L"hgerststart", NULL, NULL, 0, GENERIC_ALL, NULL); if (!d || !SetThreadDesktop(d)) return 2;
    STARTUPINFOW s = { .cb = sizeof s, .lpDesktop = L"hgerststart", .dwFlags = STARTF_USESTDHANDLES, .hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE), .hStdError = GetStdHandle(STD_ERROR_HANDLE) }; PROCESS_INFORMATION p; wchar_t cmd[2000], dir[1000]; _snwprintf(cmd, 2000, L"\"%ls\"", av[1]); wcscpy(dir, av[1]); *wcsrchr(dir, L'\\') = 0;
    SetEnvironmentVariableW(L"SDL_AUDIODRIVER", L"dummy");
    if (!CreateProcessW(av[1], cmd, NULL, NULL, TRUE, 0, NULL, dir, &s, &p)) return 3;
    s_pid = p.dwProcessId; int rc = 0;
    HWND g = wait(d, L"SDL_app", 15000); if (!g) { puts("kein Fenster"); rc = 1; }
    Sleep(1500);
    if (!rc && ac > 3 && !wcscmp(av[2], L"-zieh")) {
        size_t n = sizeof(DROPFILES) + 2; for (int i = 3; i < ac; i++) n += (wcslen(av[i]) + 1) * 2;
        HGLOBAL m = GlobalAlloc(GHND, n); DROPFILES *q = GlobalLock(m); q->pFiles = sizeof *q; q->fWide = TRUE; wchar_t *z = (wchar_t *)(q + 1); for (int i = 3; i < ac; i++) { wcscpy(z, av[i]); z += wcslen(z) + 1; }
        GlobalUnlock(m); printf("hineingezogen: %d\n", PostMessageW(g, WM_DROPFILES, (WPARAM)m, 0)); Sleep(4000);
    } else for (int i = 2; i < ac && !rc; i++) {
        key(g, VK_RETURN); HWND f = NULL; for (int k = 0; k < 100 && !(f = wait(d, L"#32770", 100)); k++) {}
        if (!f) { puts("kein Dialog"); rc = 1; break; }
        for (int k = 0; k < 60 && !GetDlgItem(f, 1148); k++) Sleep(50);
        HWND e = GetDlgItem(f, 1148); if (e) { HWND c = FindWindowExW(e, NULL, L"ComboBox", NULL); if (c) e = FindWindowExW(c, NULL, L"Edit", NULL); } wchar_t t[300]; char u[900]; GetWindowTextW(f, t, 300); WideCharToMultiByte(CP_UTF8, 0, t, -1, u, 900, 0, 0);
        printf("Dialog: [%s] Eingabefeld %d, gehoert dem Fenster %d\n", u, e != NULL, GetWindow(f, GW_OWNER) == g); if (!e) { rc = 1; break; }
        Sleep(400); SendMessageW(e, WM_SETTEXT, 0, (LPARAM)av[i]); PostMessageW(f, WM_COMMAND, IDOK, 0); for (int k = 0; k < 100 && IsWindow(f); k++) Sleep(50);
        Sleep(2500);
    }
    if (!rc) { key(g, VK_RETURN); Sleep(4000); show("Spielfenster", g); const bool on = WaitForSingleObject(p.hProcess, 0) == WAIT_TIMEOUT && IsWindow(g); printf("Spiel laeuft im selben Fenster: %d\n", on); rc = !on; }
    TerminateProcess(p.hProcess, 0); WaitForSingleObject(p.hProcess, 3000); CloseDesktop(d); return rc;
}
