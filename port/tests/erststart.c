/* The first start under Windows on a desktop nobody sees: erststart <program> <files, as the player would type them into the dialog: "a" "b" ...> [second try]
 * presses OK in the explanation, fills in the file dialog and waits until the folder "daten" is there or the program complains. Nothing appears on the real screen. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static DWORD s_pid; static HWND s_w; static wchar_t s_all[8000];
static BOOL CALLBACK top(HWND h, LPARAM l) { DWORD p; wchar_t c[80]; GetWindowThreadProcessId(h, &p); GetClassNameW(h, c, 80); if (p == s_pid && IsWindowVisible(h) && !wcscmp(c, (const wchar_t *)l)) s_w = h; return TRUE; }
static BOOL CALLBACK text(HWND h, LPARAM l) { wchar_t t[2000]; (void)l; GetWindowTextW(h, t, 2000); if (*t) { wcscat(s_all, L" | "); wcscat(s_all, t); } return TRUE; }
static HWND wait(HDESK d, const wchar_t *cls, int ms) { for (s_w = NULL; ms > 0 && !s_w; ms -= 50) { Sleep(50); EnumDesktopWindows(d, top, (LPARAM)cls); } return s_w; }
static void show(const char *n, HWND h) { wchar_t t[300]; char u[9000]; *s_all = 0; GetWindowTextW(h, t, 300); EnumChildWindows(h, text, 0); WideCharToMultiByte(CP_UTF8, 0, t, -1, u, 300, 0, 0); printf("%s: [%s]", n, u); WideCharToMultiByte(CP_UTF8, 0, s_all, -1, u, sizeof u, 0, 0); for (char *p = u; *p; p++) if (*p == '\n' || *p == '\r') *p = ' '; printf("%.900s\n", u); }
int wmain(int ac, wchar_t **av)
{
    HDESK d = CreateDesktopW(L"hgerststart", NULL, NULL, 0, GENERIC_ALL, NULL); if (!d || !SetThreadDesktop(d)) return 2;
    STARTUPINFOW s = { .cb = sizeof s, .lpDesktop = L"hgerststart" }; PROCESS_INFORMATION p; wchar_t cmd[2000], dir[1000]; _snwprintf(cmd, 2000, L"\"%ls\"", av[1]); wcscpy(dir, av[1]); *wcsrchr(dir, L'\\') = 0;
    SetEnvironmentVariableW(L"SDL_AUDIODRIVER", L"dummy");
    if (!CreateProcessW(av[1], cmd, NULL, NULL, FALSE, 0, NULL, dir, &s, &p)) return 3;
    s_pid = p.dwProcessId; int rc = 0;
    for (int i = 2; i < ac; i++) {
        HWND m = wait(d, L"#32770", 15000); if (!m) { puts("keine Erklaerung"); rc = 1; break; }
        show("Erklaerung", m); PostMessageW(m, WM_COMMAND, IDOK, 0); Sleep(700);
        HWND f = NULL; for (int k = 0; k < 100 && !(f = wait(d, L"#32770", 100)); k++) {} if (!f) { puts("kein Dialog"); rc = 1; break; }
        HWND e = GetDlgItem(f, 1148); if (e) { HWND c = FindWindowExW(e, NULL, L"ComboBox", NULL); if (c) e = FindWindowExW(c, NULL, L"Edit", NULL); } wchar_t t[300]; char u[900]; GetWindowTextW(f, t, 300); WideCharToMultiByte(CP_UTF8, 0, t, -1, u, 900, 0, 0);
        printf("Dialog: [%s] Eingabefeld %d\n", u, e != NULL); if (!e) { rc = 1; break; }
        SendMessageW(e, WM_SETTEXT, 0, (LPARAM)av[i]); PostMessageW(f, WM_COMMAND, IDOK, 0); Sleep(2500);
        if (i + 1 < ac) { HWND x = wait(d, L"#32770", 10000); if (x) { show("Absage", x); PostMessageW(x, WM_CLOSE, 0, 0); for (int k = 0; k < 100 && IsWindow(x); k++) Sleep(50); } }
    }
    HWND g = rc ? NULL : wait(d, L"SDL_app", 12000); show("Spielfenster", g); printf("Spiel laeuft: %d\n", g != NULL && WaitForSingleObject(p.hProcess, 1500) == WAIT_TIMEOUT);
    TerminateProcess(p.hProcess, 0); WaitForSingleObject(p.hProcess, 3000); CloseDesktop(d); return rc;
}
