/* Windows only: the two windows of the first start, in which the player shows where the files of the game are. Texts and paths are UTF-8, see win/app.manifest. */
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>
#include <string.h>

void pick_say(const char *title, const char *text) { MessageBoxA(NULL, text, title, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND); }
/* explains, then asks for one or several files; the number of them, 0 = given up. The names stand in buf */
int pick_files(const char *title, const char *text, const char *ask, char *buf, size_t size, const char **file, int max)
{
    static char names[64][MAX_PATH * 4];
    OPENFILENAMEA o; int n = 0;
    if (MessageBoxA(NULL, text, title, MB_OKCANCEL | MB_ICONINFORMATION | MB_SETFOREGROUND) != IDOK) return 0;
    memset(&o, 0, sizeof o); memset(buf, 0, size);
    o.lStructSize = sizeof o; o.lpstrFile = buf; o.nMaxFile = (DWORD)size; o.lpstrTitle = ask; o.lpstrFilter = "ADF, ZIP, Hired Guns\0*.adf;*.zip;Hired Guns\0*.*\0*.*\0";
    o.Flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameA(&o)) return 0;
    const char *p = buf + strlen(buf) + 1;
    if (!*p) { file[0] = buf; return 1; }                                    /* one file: its whole path */
    for (; *p && n < max && n < 64; p += strlen(p) + 1) { snprintf(names[n], sizeof names[n], "%s\\%s", buf, p); file[n] = names[n]; n++; }       /* several: the folder, then their names */
    return n;
}
