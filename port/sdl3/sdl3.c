/* The SDL2 functions the game uses, done with SDL3 (linked in, so the app needs nothing else). sdl3/SDL.h gives them their names; the types below are those of android/sdl/SDL.h.
 * A controller "index" is always its instance id here. */
#include <SDL3/SDL.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { QUIT = 0x100, WINDOWEVENT = 0x200, KEYDOWN = 0x300, KEYUP, MOUSEMOTION = 0x400, MOUSEBUTTONDOWN, MOUSEBUTTONUP, MOUSEWHEEL, PADADDED = 0x653, PADREMOVED, DROPFILE = 0x1000 };
typedef union {                                                          /* the same as SDL_Event in android/sdl/SDL.h */
    Uint32 type;
    struct { Uint32 type; Uint8 event; } window;
    struct { Uint32 type; Uint8 repeat; struct { int scancode; int32_t sym; Uint16 mod; } keysym; } key;
    struct { Uint32 type, which; Uint8 button; int x, y; } button;
    struct { Uint32 type; int xrel, yrel; int x, y; Uint32 which; } motion;
    struct { Uint32 type; int x, y; } wheel;
    struct { Uint32 type; int which; } cdevice;
    struct { Uint32 type; int64_t fingerId; float x, y; } tfinger;
    struct { Uint32 type; char *file; } drop;
} Event;
static SDL_Window *s_win;

/* ---------------------------------------------------------------- start */
void hg_SetHint(const char *n, const char *v) { SDL_SetHint(n, v); }
int hg_Init(Uint32 what) { return SDL_Init(((what & 0x20) ? SDL_INIT_VIDEO : 0) | ((what & 0x10) ? SDL_INIT_AUDIO : 0) | ((what & 0x2000) ? SDL_INIT_GAMEPAD : 0)) ? 0 : -1; }
void hg_free(void *p) { SDL_free(p); }
SDL_Locale *hg_GetPreferredLocales(void)                                 /* only the first one; the list of SDL3 is one block of memory */
{
    int n = 0; SDL_Locale **l = SDL_GetPreferredLocales(&n), *o = SDL_calloc(1, sizeof *o + 16);
    if (o && l && n > 0 && l[0]->language) { char *t = (char *)(o + 1); SDL_strlcpy(t, l[0]->language, 16); o->language = t; }
    SDL_free(l); return o;
}
static bool copy(const char *a, const char *b)
{
    struct stat s, t; char buf[65536]; size_t n; bool ok;
    if (stat(a, &s)) return false;
    if (!stat(b, &t) && t.st_size == s.st_size && t.st_mtime >= s.st_mtime) return true;
    FILE *f = fopen(a, "rb"), *g = f ? fopen(b, "wb") : NULL; ok = g != NULL;
    while (ok && (n = fread(buf, 1, sizeof buf, f)) > 0) ok = fwrite(buf, 1, n, g) == n;
    if (f) fclose(f);
    if (g) ok = !fclose(g) && ok;
    return ok;
}
/* The folder of the game: game files, saved games and settings lie beside the program, as under Windows. A Mac app must not write into itself, and somebody may have put the Linux program
 * into a folder of the system: then they are in the place for such things in the home folder */
#ifndef HG_FOLDER
#define HG_FOLDER "SuperHiredGuns"            /* a test build gets one of its own */
#endif
char *hg_GetBasePath(void)
{
    const char *b = SDL_GetBasePath(), *home = getenv("HOME"); static char p[1200]; char a[1300], c[1300];
#ifdef __APPLE__
    if (!b || !strstr(b, ".app/Contents/")) return b ? SDL_strdup(b) : NULL;
    snprintf(p, sizeof p, "%s/Library/Application Support/" HG_FOLDER "/", home ? home : ""); mkdir(p, 0755);
#else
    if (!b || !home || (!getenv("APPIMAGE") && access(b, W_OK) == 0)) return b ? SDL_strdup(b) : NULL;          /* the folder of an AppImage is gone when the program ends, even where it could be written to */
    snprintf(p, sizeof p, "%s/.local", home); mkdir(p, 0755); snprintf(p, sizeof p, "%s/.local/share", home); mkdir(p, 0755); snprintf(p, sizeof p, "%s/.local/share/SuperHiredGuns/", home); mkdir(p, 0755);
#endif
    snprintf(a, sizeof a, "%swaffen_rechts.dat", b); snprintf(c, sizeof c, "%swaffen_rechts.dat", p); copy(a, c);
    return SDL_strdup(p);
}

const char *hg_Bundled(const char *name)                                 /* a file inside the app, NULL if there is none */
{
    const char *b = SDL_GetBasePath(); static char p[1300]; struct stat s;
    if (!b || !strstr(b, ".app/Contents/")) return NULL;
    snprintf(p, sizeof p, "%s%s", b, name); return stat(p, &s) ? NULL : p;
}

/* ---------------------------------------------------------------- window */
void hg_GL_SetAttribute(int a, int v)                                    /* always 3.3 core: the Mac has nothing in between and no ES */
{
    (void)v;
    if (a == 1) { SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE); SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG); }
    if (a == 0) SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
}
SDL_Window *hg_CreateWindow(const char *t, int x, int y, int w, int h, Uint32 f)
{
    SDL_WindowFlags g = SDL_WINDOW_OPENGL | ((f & 8) ? SDL_WINDOW_HIDDEN : 0) | ((f & 16) ? SDL_WINDOW_BORDERLESS : 0) | ((f & 32) ? SDL_WINDOW_RESIZABLE : 0) | ((f & 0x2000) ? SDL_WINDOW_HIGH_PIXEL_DENSITY : 0) | ((f & 1) ? SDL_WINDOW_FULLSCREEN : 0);
    s_win = SDL_CreateWindow(t, w, h, g);
    if (s_win) SDL_SetWindowPosition(s_win, x ? x : (int)SDL_WINDOWPOS_CENTERED, y ? y : (int)SDL_WINDOWPOS_CENTERED);
    return s_win;
}
void hg_DestroyWindow(SDL_Window *w) { SDL_DestroyWindow(w); s_win = NULL; }
Uint32 hg_GetWindowFlags(SDL_Window *w) { return (Uint32)SDL_GetWindowFlags(w); }
void *hg_GL_CreateContext(SDL_Window *w) { return SDL_GL_CreateContext(w); }
void hg_GL_DeleteContext(void *c) { SDL_GL_DestroyContext(c); }
void *hg_GL_GetProcAddress(const char *n) { return (void *)SDL_GL_GetProcAddress(n); }
void hg_GL_SwapWindow(SDL_Window *w) { SDL_GL_SwapWindow(w); }
int hg_GL_SetSwapInterval(int i) { return SDL_GL_SetSwapInterval(i) ? 0 : -1; }
void hg_GL_GetDrawableSize(SDL_Window *w, int *a, int *b) { SDL_GetWindowSizeInPixels(w, a, b); }
void hg_GetWindowSize(SDL_Window *w, int *a, int *b) { SDL_GetWindowSize(w, a, b); }
void hg_SetWindowSize(SDL_Window *w, int a, int b) { SDL_SetWindowSize(w, a, b); }
void hg_SetWindowMinimumSize(SDL_Window *w, int a, int b) { SDL_SetWindowMinimumSize(w, a, b); }
int hg_GetDisplayUsableBounds(int i, SDL_Rect *r) { (void)i; return SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), r) ? 0 : -1; }
void hg_SetWindowFullscreen(SDL_Window *w, Uint32 f) { SDL_SetWindowFullscreen(w, f != 0); }
SDL_Window *hg_GL_GetCurrentWindow(void) { return s_win; }
SDL_Window *hg_GetKeyboardFocus(void) { return SDL_GetKeyboardFocus(); }
void hg_SetRelativeMouseMode(int on) { if (s_win) SDL_SetWindowRelativeMouseMode(s_win, on != 0); }
int hg_ShowSimpleMessageBox(Uint32 f, const char *t, const char *m, SDL_Window *w) { (void)f; return SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, t, m, w) ? 0 : -1; }

/* ---------------------------------------------------------------- events */
static Event s_q[256]; static unsigned s_in, s_out;                      /* what the self tests push */
int hg_PushEvent(const Event *e) { if (s_in - s_out >= 256) return -1; s_q[s_in++ & 255] = *e; return 1; }
int hg_PollEvent(Event *o)
{
    static float wheel; SDL_Event e;
    while (SDL_PollEvent(&e)) {
        memset(o, 0, sizeof *o);
        switch (e.type) {
        case SDL_EVENT_QUIT: o->type = QUIT; return 1;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: case SDL_EVENT_WINDOW_FOCUS_LOST: o->type = WINDOWEVENT; o->window.event = e.type == SDL_EVENT_WINDOW_FOCUS_LOST ? 13 : 12; return 1;
        case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: o->type = e.type == SDL_EVENT_KEY_DOWN ? KEYDOWN : KEYUP; o->key.repeat = e.key.repeat; o->key.keysym.scancode = e.key.scancode; o->key.keysym.sym = (int32_t)e.key.key; o->key.keysym.mod = e.key.mod; return 1;
        case SDL_EVENT_MOUSE_MOTION: {                                   /* parts of a point are kept for the next time */
            static float rx, ry; rx += e.motion.xrel; ry += e.motion.yrel; o->type = MOUSEMOTION; o->motion.xrel = (int)rx; o->motion.yrel = (int)ry; rx -= o->motion.xrel; ry -= o->motion.yrel;
            o->motion.x = (int)e.motion.x; o->motion.y = (int)e.motion.y; o->motion.which = e.motion.which; return 1; }
        case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: o->type = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? MOUSEBUTTONDOWN : MOUSEBUTTONUP; o->button.which = e.button.which; o->button.button = e.button.button; o->button.x = (int)e.button.x; o->button.y = (int)e.button.y; return 1;
        case SDL_EVENT_MOUSE_WHEEL: {                                    /* a trackpad sends many small steps */
            if (wheel * e.wheel.y < 0) wheel = 0;
            wheel += e.wheel.y; const int n = (int)wheel; wheel -= n;
            if (!n) break;
            o->type = MOUSEWHEEL; o->wheel.y = n; return 1; }
        case SDL_EVENT_GAMEPAD_ADDED: case SDL_EVENT_GAMEPAD_REMOVED: o->type = e.type == SDL_EVENT_GAMEPAD_ADDED ? PADADDED : PADREMOVED; o->cdevice.which = (int)e.gdevice.which; return 1;
        case SDL_EVENT_DROP_FILE: if (!e.drop.data) break; o->type = DROPFILE; o->drop.file = SDL_strdup(e.drop.data); return 1;
        default: break;                                                  /* fingers too: here they are those on the trackpad, which moves the mouse */
        }
    }
    if (s_out == s_in) return 0;
    *o = s_q[s_out++ & 255]; return 1;
}
const Uint8 *hg_GetKeyboardState(int *n) { return (const Uint8 *)SDL_GetKeyboardState(n); }
Uint32 hg_GetMouseState(int *x, int *y) { float a, b; const Uint32 m = SDL_GetMouseState(&a, &b); if (x) *x = (int)a; if (y) *y = (int)b; return m; }

/* ---------------------------------------------------------------- controllers */
SDL_Gamepad *hg_GameControllerOpen(int id) { return SDL_OpenGamepad((SDL_JoystickID)id); }
void hg_GameControllerClose(SDL_Gamepad *c) { SDL_CloseGamepad(c); }
SDL_Joystick *hg_GameControllerGetJoystick(SDL_Gamepad *c) { return SDL_GetGamepadJoystick(c); }
SDL_Gamepad *hg_GameControllerFromInstanceID(int id) { return SDL_GetGamepadFromID((SDL_JoystickID)id); }
Uint8 hg_GameControllerGetButton(SDL_Gamepad *c, int b) { return SDL_GetGamepadButton(c, (SDL_GamepadButton)b); }
Sint16 hg_GameControllerGetAxis(SDL_Gamepad *c, int a) { return SDL_GetGamepadAxis(c, (SDL_GamepadAxis)a); }
int hg_NumJoysticks(void) { int n = 0; SDL_free(SDL_GetJoysticks(&n)); return n; }
int hg_JoystickGetDeviceInstanceID(int i) { int n = 0, id = -1; SDL_JoystickID *l = SDL_GetJoysticks(&n); if (l && i >= 0 && i < n) id = (int)l[i]; SDL_free(l); return id; }
int hg_JoystickAttachVirtual(int type, int axes, int buttons, int hats)
{
    SDL_VirtualJoystickDesc d; (void)type; SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD; d.naxes = (Uint16)axes; d.nbuttons = (Uint16)buttons; d.nhats = (Uint16)hats;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&d); return id ? (int)id : -1;
}
int hg_JoystickDetachVirtual(int i) { const int id = hg_JoystickGetDeviceInstanceID(i); return id >= 0 && SDL_DetachVirtualJoystick((SDL_JoystickID)id) ? 0 : -1; }
int hg_JoystickIsVirtual(int id) { return SDL_IsJoystickVirtual((SDL_JoystickID)id); }
SDL_Joystick *hg_JoystickOpen(int id) { return SDL_OpenJoystick((SDL_JoystickID)id); }
void hg_JoystickClose(SDL_Joystick *j) { SDL_CloseJoystick(j); }
int hg_JoystickInstanceID(SDL_Joystick *j) { return (int)SDL_GetJoystickID(j); }
int hg_JoystickSetVirtualAxis(SDL_Joystick *j, int a, Sint16 v) { return SDL_SetJoystickVirtualAxis(j, a, v) ? 0 : -1; }
int hg_JoystickSetVirtualButton(SDL_Joystick *j, int b, Uint8 v) { return SDL_SetJoystickVirtualButton(j, b, v != 0) ? 0 : -1; }

/* ---------------------------------------------------------------- sound */
typedef struct { int freq; Uint16 format; Uint8 channels; Uint16 samples; void (*callback)(void *, Uint8 *, int); void *userdata; } Spec;
static SDL_AudioStream *s_st; static Spec s_spec;
static void SDLCALL feed(void *u, SDL_AudioStream *st, int more, int total)
{
    Uint8 b[512 * 4]; (void)u; (void)total;
    for (; more > 0; more -= (int)sizeof b) { s_spec.callback(s_spec.userdata, b, sizeof b); SDL_PutAudioStreamData(st, b, sizeof b); }
}
Uint32 hg_OpenAudioDevice(const char *n, int cap, const Spec *want, Spec *got, int change)
{
    (void)n; (void)cap; (void)change;
    const SDL_AudioSpec a = { SDL_AUDIO_S16, want->channels, want->freq };
    s_spec = *want; *got = *want; SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
    s_st = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &a, feed, NULL); return s_st != NULL;
}
void hg_PauseAudioDevice(Uint32 d, int on) { (void)d; if (on) SDL_PauseAudioStreamDevice(s_st); else SDL_ResumeAudioStreamDevice(s_st); }
void hg_LockAudioDevice(Uint32 d) { (void)d; SDL_LockAudioStream(s_st); }
void hg_UnlockAudioDevice(Uint32 d) { (void)d; SDL_UnlockAudioStream(s_st); }
void hg_CloseAudioDevice(Uint32 d) { (void)d; SDL_DestroyAudioStream(s_st); s_st = NULL; }
