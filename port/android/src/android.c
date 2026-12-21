/* Hired Guns on Android: the part of SDL the game uses (window, controllers, keyboard, sound, clock) on NativeActivity, EGL and AAudio, and the start of the
 * app: taking over the player's own game files. The game itself (../../src) is the same as on Windows; its main() runs here as hg_main().
 *   Controllers: up to four, found by the system or by their first event, told apart by their device number.
 *   Touch: in a mission every finger goes to the game as it is (src/touch.c). In the menus a tap chooses what lies there, swiping moves the choice, two fingers or the back gesture go back.
 *   Tests: only the test build (HG_SILENT, never any sound) takes options for the game from its start command: am start -n <package>/... --es args "--spiel"
 *          (the same self tests as on Windows); --pbuffer WxH draws into memory instead of on the screen. Output goes to "log.txt" and to logcat. */
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <android/window.h>
#include <aaudio/AAudio.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <dlfcn.h>
#include <jni.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "SDL.h"
#include "../../src/import.h"
#include "../../src/font5x7.h"
extern int g_lang; const char *tr(const char *de);                  /* text.c of the game */

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "hiredguns", __VA_ARGS__)
int hg_main(int ac, char **av);

static struct android_app *A;
static char s_dir[600], s_error[200];                            /* folder of the app, with a slash at the end */
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

/* ---------------------------------------------------------------- display */
static EGLDisplay s_dpy = EGL_NO_DISPLAY; static EGLSurface s_surf = EGL_NO_SURFACE; static EGLContext s_ctx = EGL_NO_CONTEXT; static EGLConfig s_cfg;
static int s_w, s_h, s_pbw, s_pbh, s_swap = 1;                   /* s_pbw: drawing into memory, for tests */
static bool s_resumed, s_focus, s_quit;
static bool display_open(void)
{
    if (s_dpy != EGL_NO_DISPLAY) return s_ctx != EGL_NO_CONTEXT;
    s_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(s_dpy, NULL, NULL)) { snprintf(s_error, sizeof s_error, "eglInitialize %x", eglGetError()); s_dpy = EGL_NO_DISPLAY; return false; }
    const EGLint a[] = { EGL_RENDERABLE_TYPE, 0x40 /* ES 3 */, EGL_SURFACE_TYPE, s_pbw ? EGL_PBUFFER_BIT : EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE };
    const EGLint c[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    EGLConfig all[64]; EGLint n = 0; int best = -1;
    eglChooseConfig(s_dpy, a, all, 64, &n);
    for (int i = 0; i < n; i++) {                                  /* plain 8 bits per colour, rather without alpha and depth */
        EGLint r = 0, g = 0, b = 0, al = 0, d = 0, sm = 0;
        eglGetConfigAttrib(s_dpy, all[i], EGL_RED_SIZE, &r); eglGetConfigAttrib(s_dpy, all[i], EGL_GREEN_SIZE, &g); eglGetConfigAttrib(s_dpy, all[i], EGL_BLUE_SIZE, &b);
        eglGetConfigAttrib(s_dpy, all[i], EGL_ALPHA_SIZE, &al); eglGetConfigAttrib(s_dpy, all[i], EGL_DEPTH_SIZE, &d); eglGetConfigAttrib(s_dpy, all[i], EGL_SAMPLES, &sm);
        int bad = (r != 8 || g != 8 || b != 8) * 1000 + (al > 0) * 100 + (sm > 0) * 500 + d;
        if (best < 0 || bad < best) { best = bad; s_cfg = all[i]; }
    }
    if (best < 0) { snprintf(s_error, sizeof s_error, "%s", tr("kein OpenGL ES 3")); return false; }
    s_ctx = eglCreateContext(s_dpy, s_cfg, EGL_NO_CONTEXT, c);
    if (s_ctx == EGL_NO_CONTEXT) { snprintf(s_error, sizeof s_error, "eglCreateContext %x", eglGetError()); return false; }
    return true;
}
static void surface_open(void)
{
    if (s_surf != EGL_NO_SURFACE || !display_open()) return;
    if (s_pbw) { const EGLint p[] = { EGL_WIDTH, s_pbw, EGL_HEIGHT, s_pbh, EGL_NONE }; s_surf = eglCreatePbufferSurface(s_dpy, s_cfg, p); }
    else { if (!A->window) return; ANativeWindow_setBuffersGeometry(A->window, 0, 0, WINDOW_FORMAT_RGBX_8888); s_surf = eglCreateWindowSurface(s_dpy, s_cfg, A->window, NULL); }
    if (s_surf == EGL_NO_SURFACE || !eglMakeCurrent(s_dpy, s_surf, s_surf, s_ctx)) {
        EGLint e = eglGetError(); LOG("surface: %x", e); snprintf(s_error, sizeof s_error, "eglMakeCurrent %x", e);
        if (e == EGL_CONTEXT_LOST) _exit(0);                        /* the pictures are gone; the mission was saved when the app went to the background */
        if (s_surf != EGL_NO_SURFACE) eglDestroySurface(s_dpy, s_surf);
        s_surf = EGL_NO_SURFACE; return;
    }
    eglSwapInterval(s_dpy, s_swap);
    eglQuerySurface(s_dpy, s_surf, EGL_WIDTH, &s_w); eglQuerySurface(s_dpy, s_surf, EGL_HEIGHT, &s_h);
    LOG("surface %dx%d", s_w, s_h);
}
static void surface_close(void)
{
    if (s_surf == EGL_NO_SURFACE || s_pbw) return;
    if (!eglMakeCurrent(s_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, s_ctx)) eglMakeCurrent(s_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(s_dpy, s_surf); s_surf = EGL_NO_SURFACE;      /* the context stays, with everything that has been loaded */
}

/* ---------------------------------------------------------------- events */
static SDL_Event s_q[512]; static int s_qh, s_qt;
int SDL_PushEvent(SDL_Event *e) { int n = (s_qt + 1) & 511; if (n == s_qh) return 0; s_q[s_qt] = *e; s_qt = n; return 1; }
static bool s_raw;
static void push(Uint32 type) { SDL_Event e; memset(&e, 0, sizeof e); e.type = type; SDL_PushEvent(&e); }
static Uint8 s_keys[512];
const Uint8 *SDL_GetKeyboardState(int *n) { if (n) *n = 512; return s_keys; }

struct SDL_Pad_ { bool used, virt; int id, lay; int32_t dev; Uint8 key[SDL_CONTROLLER_BUTTON_MAX]; bool hat[4]; int16_t ax[SDL_CONTROLLER_AXIS_MAX]; };
static struct SDL_Pad_ s_pad[8]; static int s_nextid = 1;
static int pad_add(int32_t dev, bool virt)
{
    for (int i = 0; i < 8; i++) if (!s_pad[i].used) {
        memset(&s_pad[i], 0, sizeof s_pad[i]); s_pad[i].used = true; s_pad[i].virt = virt; s_pad[i].dev = dev; s_pad[i].id = s_nextid++;
        SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERDEVICEADDED; e.cdevice.which = i; SDL_PushEvent(&e);
        return i;
    }
    return -1;
}
static void pad_remove(int i)
{
    if (i < 0 || i > 7 || !s_pad[i].used) return;
    SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERDEVICEREMOVED; e.cdevice.which = s_pad[i].id;
    s_pad[i].used = false; memset(s_pad[i].key, 0, sizeof s_pad[i].key); memset(s_pad[i].hat, 0, sizeof s_pad[i].hat); memset(s_pad[i].ax, 0, sizeof s_pad[i].ax);
    SDL_PushEvent(&e);
}
int SDL_NumJoysticks(void) { return 8; }
SDL_GameController *SDL_GameControllerOpen(int i) { return i >= 0 && i < 8 && s_pad[i].used ? &s_pad[i] : NULL; }
void SDL_GameControllerClose(SDL_GameController *c) { (void)c; }
SDL_Joystick *SDL_GameControllerGetJoystick(SDL_GameController *c) { return c; }
Uint8 SDL_GameControllerGetButton(SDL_GameController *c, int b) { return c->key[b] || (b >= SDL_CONTROLLER_BUTTON_DPAD_UP && b <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT && c->hat[b - SDL_CONTROLLER_BUTTON_DPAD_UP]); }
int16_t SDL_GameControllerGetAxis(SDL_GameController *c, int a) { return a >= SDL_CONTROLLER_AXIS_TRIGGERLEFT && c->ax[a] < 0 ? 0 : c->ax[a]; }
int SDL_JoystickAttachVirtual(int type, int axes, int buttons, int hats) { (void)type; (void)axes; (void)buttons; (void)hats; return pad_add(-1, true); }
int SDL_JoystickDetachVirtual(int i) { pad_remove(i); return 0; }
SDL_bool SDL_JoystickIsVirtual(int i) { return i >= 0 && i < 8 && s_pad[i].virt; }
SDL_Joystick *SDL_JoystickOpen(int i) { return SDL_GameControllerOpen(i); }
void SDL_JoystickClose(SDL_Joystick *j) { (void)j; }
SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *j) { return j->id; }
SDL_JoystickID SDL_JoystickGetDeviceInstanceID(int i) { return i >= 0 && i < 8 && s_pad[i].used ? s_pad[i].id : -1; }
int SDL_JoystickSetVirtualAxis(SDL_Joystick *j, int a, int16_t v) { if (!j || !j->used) return -1; j->ax[a] = v; return 0; }
int SDL_JoystickSetVirtualButton(SDL_Joystick *j, int b, Uint8 v) { if (!j || !j->used) return -1; j->key[b] = v; return 0; }

/* ---------------------------------------------------------------- questions to the system */
static JNIEnv *env(void) { static _Thread_local JNIEnv *e; if (!e) (*A->activity->vm)->AttachCurrentThread(A->activity->vm, &e, NULL); return e; }
static jmethodID method(const char *n, const char *sig) { JNIEnv *e = env(); jclass c = (*e)->GetObjectClass(e, A->activity->clazz); jmethodID m = (*e)->GetMethodID(e, c, n, sig); (*e)->DeleteLocalRef(e, c); if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionClear(e); return NULL; } return m; }
static bool mayread(void) { jmethodID m = method("mayRead", "()Z"); return m && (*env())->CallBooleanMethod(env(), A->activity->clazz, m); }
static void askread(void) { jmethodID m = method("askRead", "()V"); if (m) (*env())->CallVoidMethod(env(), A->activity->clazz, m); }
int hg_https(const char *url, const char *body, char *out, int size)             /* for wan.c, in a thread of its own: the status, 0 = no answer */
{
    JNIEnv *e = env(); jclass c = (*e)->GetObjectClass(e, A->activity->clazz); jmethodID m = (*e)->GetStaticMethodID(e, c, "post", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;"); int st = 0; out[0] = 0;
    if (m) { jstring r = (jstring)(*e)->CallStaticObjectMethod(e, c, m, (*e)->NewStringUTF(e, url), (*e)->NewStringUTF(e, body)); const char *t = r ? (*e)->GetStringUTFChars(e, r, NULL) : NULL; if (t) { const char *q = strchr(t, ' '); st = atoi(t); snprintf(out, (size_t)size, "%s", q ? q + 1 : ""); (*e)->ReleaseStringUTFChars(e, r, t); } }
    if ((*e)->ExceptionCheck(e)) (*e)->ExceptionClear(e);
    (*A->activity->vm)->DetachCurrentThread(A->activity->vm); return st;
}
int SDL_ShortSide(void) { return A && A->config ? AConfiguration_getSmallestScreenWidthDp(A->config) : 0; }
void SDL_RawFingers(bool on)
{
    static int was = -1;
    s_raw = on;
    if (was == on) return;
    was = on;
    jmethodID m = method("edges", "(Z)V"); if (m) (*env())->CallVoidMethod(env(), A->activity->clazz, m, (jboolean)on);
}
static bool s_realpads = true;
static int padlayout(int32_t dev) { jmethodID m = method("layout", "(I)I"); return m ? (*env())->CallIntMethod(env(), A->activity->clazz, m, dev) : 0; }
static void scanpads(void)                                        /* once a second: who has come, who has gone */
{
    static double next; static jmethodID m;
    if (!s_realpads || now() < next) return;
    next = now() + 1;
    JNIEnv *e = env();
    if (!m && !(m = method("pads", "()[I"))) return;
    jintArray a = (jintArray)(*e)->CallObjectMethod(e, A->activity->clazz, m);
    if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionClear(e); return; }
    jint id[32]; int n = a ? (*e)->GetArrayLength(e, a) : 0;
    if (n > 32) n = 32;
    if (n) (*e)->GetIntArrayRegion(e, a, 0, n, id);
    if (a) (*e)->DeleteLocalRef(e, a);
    for (int i = 0; i < 8; i++) if (s_pad[i].used && !s_pad[i].virt) { bool there = false; for (int k = 0; k < n; k++) there |= id[k] == s_pad[i].dev; if (!there) { LOG("controller %d gone", s_pad[i].dev); pad_remove(i); } }
    for (int k = 0; k < n; k++) { bool known = false; for (int i = 0; i < 8; i++) known |= s_pad[i].used && !s_pad[i].virt && s_pad[i].dev == id[k]; if (!known) { int i = pad_add(id[k], false); if (i >= 0) { s_pad[i].lay = padlayout(id[k]); LOG("controller %d, layout %d", id[k], s_pad[i].lay); } } }
}

/* ---------------------------------------------------------------- input of the system */
static struct SDL_Pad_ *padof(int32_t dev)
{
    for (int i = 0; i < 8; i++) if (s_pad[i].used && !s_pad[i].virt && s_pad[i].dev == dev) return &s_pad[i];
    int i = s_realpads ? pad_add(dev, false) : -1;
    if (i < 0) return NULL;
    s_pad[i].lay = padlayout(dev); LOG("controller %d by its first event, layout %d", dev, s_pad[i].lay);
    return &s_pad[i];
}
static int16_t full(float v) { v = v < -1 ? -1 : v > 1 ? 1 : v; return (int16_t)(v * 32767); }
static int padkey(int32_t k)
{
    switch (k) {
    case AKEYCODE_BUTTON_A: return SDL_CONTROLLER_BUTTON_A; case AKEYCODE_BUTTON_B: case AKEYCODE_BACK: return SDL_CONTROLLER_BUTTON_B;
    case AKEYCODE_BUTTON_X: return SDL_CONTROLLER_BUTTON_X; case AKEYCODE_BUTTON_Y: return SDL_CONTROLLER_BUTTON_Y;
    case AKEYCODE_BUTTON_L1: return SDL_CONTROLLER_BUTTON_LEFTSHOULDER; case AKEYCODE_BUTTON_R1: return SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
    case AKEYCODE_BUTTON_START: return SDL_CONTROLLER_BUTTON_START; case AKEYCODE_BUTTON_SELECT: return SDL_CONTROLLER_BUTTON_BACK;
    case AKEYCODE_BUTTON_THUMBL: return SDL_CONTROLLER_BUTTON_LEFTSTICK; case AKEYCODE_BUTTON_THUMBR: return SDL_CONTROLLER_BUTTON_RIGHTSTICK;
    case AKEYCODE_DPAD_UP: return SDL_CONTROLLER_BUTTON_DPAD_UP; case AKEYCODE_DPAD_DOWN: return SDL_CONTROLLER_BUTTON_DPAD_DOWN;
    case AKEYCODE_DPAD_LEFT: return SDL_CONTROLLER_BUTTON_DPAD_LEFT; case AKEYCODE_DPAD_RIGHT: return SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
    }
    return -1;
}
static void keyevent(SDL_Keycode sym, int scan, bool down, bool rep)
{
    SDL_Event e; memset(&e, 0, sizeof e); e.type = down ? SDL_KEYDOWN : SDL_KEYUP; e.key.repeat = rep; e.key.keysym.sym = sym; e.key.keysym.scancode = scan;
    if (scan) s_keys[scan] = down;
    SDL_PushEvent(&e);
}
static void tapkey(SDL_Keycode k) { keyevent(k, 0, true, false); keyevent(k, 0, false, false); }
static int32_t on_input(struct android_app *app, AInputEvent *ev)
{
    (void)app;
    const int32_t type = AInputEvent_getType(ev), src = AInputEvent_getSource(ev), dev = AInputEvent_getDeviceId(ev);
    const bool pad = (src & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD || (src & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK;
    if (type == AINPUT_EVENT_TYPE_KEY) {
        const int32_t k = AKeyEvent_getKeyCode(ev), act = AKeyEvent_getAction(ev); const bool down = act == AKEY_EVENT_ACTION_DOWN, rep = AKeyEvent_getRepeatCount(ev) > 0;
        if (act == AKEY_EVENT_ACTION_MULTIPLE || k == AKEYCODE_VOLUME_UP || k == AKEYCODE_VOLUME_DOWN || k == AKEYCODE_VOLUME_MUTE || k == AKEYCODE_POWER || k == AKEYCODE_HOME) return 0;
        if (pad) {
            struct SDL_Pad_ *p = rep ? NULL : padof(dev); int b = padkey(k);
            if (rep) return 1;
            if (!p) return 1;
            if (b >= 0) p->key[b] = down;
            else if ((p->lay & 2) && k == AKEYCODE_BUTTON_L2) p->ax[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = down ? 32767 : 0;
            else if ((p->lay & 2) && k == AKEYCODE_BUTTON_R2) p->ax[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = down ? 32767 : 0;
            return 1;
        }
        if (k == AKEYCODE_BACK) { if (down && !rep) tapkey(SDLK_ESCAPE); return 1; }
        SDL_Keycode s = 0; int scan = 0;
        if (k >= AKEYCODE_A && k <= AKEYCODE_Z) { s = 'a' + k - AKEYCODE_A; scan = SDL_SCANCODE_A + k - AKEYCODE_A; }
        else if (k >= AKEYCODE_0 && k <= AKEYCODE_9) s = '0' + k - AKEYCODE_0;
        else if (k >= AKEYCODE_F1 && k <= AKEYCODE_F11) s = SDLK_F1 + k - AKEYCODE_F1;
        else switch (k) {
        case AKEYCODE_ENTER: case AKEYCODE_DPAD_CENTER: s = SDLK_RETURN; break; case AKEYCODE_NUMPAD_ENTER: s = SDLK_KP_ENTER; break;
        case AKEYCODE_SPACE: s = SDLK_SPACE; scan = SDL_SCANCODE_SPACE; break; case AKEYCODE_SHIFT_LEFT: scan = SDL_SCANCODE_LSHIFT; s = 0x400000E1; break;
        case AKEYCODE_ESCAPE: s = SDLK_ESCAPE; break; case AKEYCODE_DEL: s = SDLK_BACKSPACE; break; case AKEYCODE_TAB: s = SDLK_TAB; break;
        case AKEYCODE_DPAD_UP: s = SDLK_UP; break; case AKEYCODE_DPAD_DOWN: s = SDLK_DOWN; break; case AKEYCODE_DPAD_LEFT: s = SDLK_LEFT; break; case AKEYCODE_DPAD_RIGHT: s = SDLK_RIGHT; break;
        case AKEYCODE_PAGE_UP: s = SDLK_PAGEUP; break; case AKEYCODE_PAGE_DOWN: s = SDLK_PAGEDOWN; break;
        }
        if (!s) return 0;
        keyevent(s, scan, down, rep);
        return 1;
    }
    if (type != AINPUT_EVENT_TYPE_MOTION) return 0;
    if (pad) {
        struct SDL_Pad_ *p = padof(dev);
        if (!p) return 1;
        #define AXIS(n) AMotionEvent_getAxisValue(ev, AMOTION_EVENT_AXIS_##n, 0)
        p->ax[SDL_CONTROLLER_AXIS_LEFTX] = full(AXIS(X)); p->ax[SDL_CONTROLLER_AXIS_LEFTY] = full(AXIS(Y));
        p->ax[SDL_CONTROLLER_AXIS_RIGHTX] = full(p->lay & 1 ? AXIS(RX) : AXIS(Z)); p->ax[SDL_CONTROLLER_AXIS_RIGHTY] = full(p->lay & 1 ? AXIS(RY) : AXIS(RZ));
        if (!(p->lay & 2)) { p->ax[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = full(fmaxf(AXIS(LTRIGGER), AXIS(BRAKE))); p->ax[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = full(fmaxf(AXIS(RTRIGGER), AXIS(GAS))); }
        float hx = AXIS(HAT_X), hy = AXIS(HAT_Y);
        p->hat[0] = hy < -.5f; p->hat[1] = hy > .5f; p->hat[2] = hx < -.5f; p->hat[3] = hx > .5f;
        return 1;
    }
    static float x0, y0; static int fingers; static bool moved;
    if (s_raw) {                                    /* playing with the fingers */
        const int32_t what = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK; const size_t at = (AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT, n = AMotionEvent_getPointerCount(ev);
        fingers = 0;                                /* the rest of this touch means nothing to a menu that opens now */
        for (size_t i = 0; i < n; i++) {
            const bool all = what == AMOTION_EVENT_ACTION_MOVE || what == AMOTION_EVENT_ACTION_CANCEL || what == AMOTION_EVENT_ACTION_UP || what == AMOTION_EVENT_ACTION_DOWN;
            if (!all && i != at) continue;
            SDL_Event e; memset(&e, 0, sizeof e);
            e.type = what == AMOTION_EVENT_ACTION_DOWN || what == AMOTION_EVENT_ACTION_POINTER_DOWN ? SDL_FINGERDOWN : what == AMOTION_EVENT_ACTION_MOVE ? SDL_FINGERMOTION : SDL_FINGERUP;
            e.tfinger.fingerId = AMotionEvent_getPointerId(ev, i); e.tfinger.x = AMotionEvent_getX(ev, i) / (s_w ? s_w : 1); e.tfinger.y = AMotionEvent_getY(ev, i) / (s_h ? s_h : 1);
            SDL_PushEvent(&e);
        }
        return 1;
    }
    /* the menus, see above */
    const int32_t act = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK; const float x = AMotionEvent_getX(ev, 0), y = AMotionEvent_getY(ev, 0), far_ = (s_h ? s_h : 1080) * .11f;
    if (act == AMOTION_EVENT_ACTION_DOWN) { x0 = x; y0 = y; fingers = 1; moved = false; }
    else if (act == AMOTION_EVENT_ACTION_POINTER_DOWN) fingers++;
    else if (act == AMOTION_EVENT_ACTION_MOVE && fingers == 1) {
        if (y - y0 > far_) { tapkey(SDLK_DOWN); y0 = y; moved = true; } else if (y0 - y > far_) { tapkey(SDLK_UP); y0 = y; moved = true; }
        if (x - x0 > far_) { tapkey(SDLK_RIGHT); x0 = x; moved = true; } else if (x0 - x > far_) { tapkey(SDLK_LEFT); x0 = x; moved = true; }
    }
    else if (act == AMOTION_EVENT_ACTION_UP && !fingers) ;
    else if (act == AMOTION_EVENT_ACTION_UP) { if (fingers > 1) tapkey(SDLK_ESCAPE); else if (!moved) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEBUTTONDOWN; e.button.which = SDL_TOUCH_MOUSEID; e.button.button = SDL_BUTTON_LEFT; e.button.x = (int)x; e.button.y = (int)y; SDL_PushEvent(&e); } fingers = 0; }
    return 1;
}

static void sound_pause(bool on);
static void on_cmd(struct android_app *app, int32_t c)
{
    (void)app;
    bool was = s_resumed && s_focus;
    switch (c) {
    case APP_CMD_INIT_WINDOW: surface_open(); break;
    case APP_CMD_TERM_WINDOW: surface_close(); break;
    case APP_CMD_RESUME: s_resumed = true; break;
    case APP_CMD_PAUSE: s_resumed = false; break;
    case APP_CMD_GAINED_FOCUS: s_focus = true; break;
    case APP_CMD_LOST_FOCUS: s_focus = false; break;
    case APP_CMD_WINDOW_RESIZED: case APP_CMD_CONFIG_CHANGED: if (s_surf != EGL_NO_SURFACE && !s_pbw) { eglQuerySurface(s_dpy, s_surf, EGL_WIDTH, &s_w); eglQuerySurface(s_dpy, s_surf, EGL_HEIGHT, &s_h); } break;
    }
    bool is = s_resumed && s_focus;
    if (was && !is) { memset(s_keys, 0, sizeof s_keys); SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_WINDOWEVENT; e.window.event = SDL_WINDOWEVENT_FOCUS_LOST; SDL_PushEvent(&e); }
    if (was != is) sound_pause(!is);
}
static void sound_care(void);
static void pump(int ms)
{
    int ev; struct android_poll_source *s;
    while (ALooper_pollOnce(ms, NULL, &ev, (void **)&s) >= 0) { if (s) s->process(A, s); if (A->destroyRequested) break; ms = 0; }
    if (A->destroyRequested && !s_quit) { s_quit = true; push(SDL_QUIT); }
}
int SDL_PollEvent(SDL_Event *e)
{
    if (s_qh == s_qt) {
        pump(0); scanpads(); sound_care();
        while (s_qh == s_qt && !s_pbw && !s_quit && !(s_surf != EGL_NO_SURFACE && s_resumed && s_focus)) pump(250);        /* in the background nothing runs */
    }
    if (s_qh == s_qt) return 0;
    *e = s_q[s_qh]; s_qh = (s_qh + 1) & 511;
    return 1;
}

/* ---------------------------------------------------------------- the rest of the interface */
struct SDL_Window { int dummy; };
static SDL_Window s_window;
int SDL_Init(Uint32 w) { (void)w; return 0; }
void SDL_Quit(void) { }
const char *SDL_GetError(void) { return s_error; }
char *SDL_GetBasePath(void) { return strdup(s_dir); }
SDL_Window *SDL_CreateWindow(const char *t, int x, int y, int w, int h, Uint32 f) { (void)t; (void)x; (void)y; (void)w; (void)h; (void)f; while (s_surf == EGL_NO_SURFACE && !A->destroyRequested) { if (!display_open()) return NULL; surface_open(); if (s_pbw) break; pump(50); } return s_surf == EGL_NO_SURFACE ? NULL : &s_window; }
Uint32 SDL_GetWindowFlags(SDL_Window *w) { (void)w; return SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP | ((s_resumed && s_focus) || s_pbw ? SDL_WINDOW_INPUT_FOCUS : 0); }
SDL_Window *SDL_GetKeyboardFocus(void) { return (s_resumed && s_focus) ? &s_window : NULL; }
SDL_GLContext SDL_GL_CreateContext(SDL_Window *w) { (void)w; return s_ctx; }
void *SDL_GL_GetProcAddress(const char *n) { static void *lib; if (!lib) lib = dlopen("libGLESv3.so", RTLD_NOW); void *p = lib ? dlsym(lib, n) : NULL; return p ? p : (void *)eglGetProcAddress(n); }
void SDL_GL_SwapWindow(SDL_Window *w) { (void)w; if (s_surf == EGL_NO_SURFACE) return; eglSwapBuffers(s_dpy, s_surf); eglQuerySurface(s_dpy, s_surf, EGL_WIDTH, &s_w); eglQuerySurface(s_dpy, s_surf, EGL_HEIGHT, &s_h); }
void SDL_GL_GetDrawableSize(SDL_Window *w, int *a, int *b) { (void)w; *a = s_surf == EGL_NO_SURFACE ? 0 : s_w; *b = s_surf == EGL_NO_SURFACE ? 0 : s_h; }
int SDL_GL_SetSwapInterval(int n) { s_swap = n; if (s_surf != EGL_NO_SURFACE) eglSwapInterval(s_dpy, n); return 0; }
Uint64 SDL_GetPerformanceCounter(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (Uint64)t.tv_sec * 1000000000u + t.tv_nsec; }
Uint64 SDL_GetPerformanceFrequency(void) { return 1000000000u; }

/* ---------------------------------------------------------------- sound */
static AAudioStream *s_st; static SDL_AudioSpec s_want; static pthread_mutex_t s_lock; static bool s_open, s_paused = true; static volatile int s_broken, s_dummy;
static aaudio_data_callback_result_t feed(AAudioStream *st, void *u, void *b, int32_t n) { (void)st; (void)u; pthread_mutex_lock(&s_lock); s_want.callback(s_want.userdata, b, n * 4); pthread_mutex_unlock(&s_lock); return AAUDIO_CALLBACK_RESULT_CONTINUE; }
static void broken(AAudioStream *st, void *u, aaudio_result_t e) { (void)st; (void)u; LOG("sound: %s", AAudio_convertResultToText(e)); s_broken = 1; }        /* headphones plugged in or out */
static bool stream_open(void)
{
    AAudioStreamBuilder *b;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16); AAudioStreamBuilder_setChannelCount(b, 2); AAudioStreamBuilder_setSampleRate(b, s_want.freq);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY); AAudioStreamBuilder_setDataCallback(b, feed, NULL); AAudioStreamBuilder_setErrorCallback(b, broken, NULL);
    aaudio_result_t r = AAudioStreamBuilder_openStream(b, &s_st); AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) { LOG("sound: %s", AAudio_convertResultToText(r)); s_st = NULL; return false; }
    AAudioStream_setBufferSizeInFrames(s_st, AAudioStream_getFramesPerBurst(s_st) * 3);
    return true;
}
static void *dummy(void *u) { (void)u; static int16_t b[1024]; while (s_dummy) { if (!s_paused) feed(NULL, NULL, b, 512); usleep(10667); } return NULL; }        /* silent device for tests */
const char *SDL_GetCurrentAudioDriver(void) { const char *d = getenv("SDL_AUDIODRIVER"); return d ? d : "aaudio"; }
static bool silent(void) { return !strcmp(SDL_GetCurrentAudioDriver(), "dummy"); }
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *name, int cap, const SDL_AudioSpec *want, SDL_AudioSpec *got, int change)
{
    (void)name; (void)cap; (void)change;
    pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init(&s_lock, &a);
    s_want = *want; *got = *want;
    if (silent()) { pthread_t t; s_dummy = 1; pthread_create(&t, NULL, dummy, NULL); pthread_detach(t); }
    else stream_open();                                           /* if that fails, sound_care() tries again every second */
    s_open = true;
    return 1;
}
static void sound_pause(bool on) { if (!s_open || s_paused) return; if (s_st) { if (on) AAudioStream_requestPause(s_st); else AAudioStream_requestStart(s_st); } }
void SDL_PauseAudioDevice(SDL_AudioDeviceID d, int on) { (void)d; s_paused = on; if (s_st) { if (on) AAudioStream_requestPause(s_st); else AAudioStream_requestStart(s_st); } }
void SDL_LockAudioDevice(SDL_AudioDeviceID d) { (void)d; pthread_mutex_lock(&s_lock); }
void SDL_UnlockAudioDevice(SDL_AudioDeviceID d) { (void)d; pthread_mutex_unlock(&s_lock); }
void SDL_CloseAudioDevice(SDL_AudioDeviceID d) { (void)d; s_dummy = 0; s_open = false; if (s_st) { AAudioStream_close(s_st); s_st = NULL; } }
static void sound_care(void)
{
    static double next;
    if (!s_open || silent() || (!s_broken && s_st) || now() < next) return;
    next = now() + 1; s_broken = 0;
    if (s_st) { AAudioStream_close(s_st); s_st = NULL; }
    if (stream_open() && !s_paused) AAudioStream_requestStart(s_st);
}

SDL_Locale *SDL_GetPreferredLocales(void)                         /* only the first language of the device */
{
    static char l[3]; SDL_Locale *o = calloc(1, sizeof *o); char two[2] = "";
    if (A && A->config) AConfiguration_getLanguage(A->config, two);
    l[0] = two[0]; l[1] = two[1]; if (o && l[0]) o->language = l;
    return o;
}
void SDL_free(void *p) { free(p); }

/* ---------------------------------------------------------------- a page of plain text, before the game can draw anything */
enum { TW = 640, TH = 360 };
static void page(const char *const *l, int n, int hot)
{
    static uint32_t px[TW * TH]; static GLuint prog, tex; static EGLContext mine;
    for (int i = 0; i < TW * TH; i++) px[i] = 0xFF140C06u + (i / TW % 3 == 0 ? 0x00080402u : 0);
    for (int i = 0; i < n; i++) for (int k = 0, u = 0; tr(l[i])[u]; k++, u++) {                          /* k = place in the line, u = byte */
        const unsigned char *t = (const unsigned char *)tr(l[i]); int c = t[u];
        if (c == 0xC3 && t[u + 1]) {                                  /* umlauts: the letter and two dots above it */
            c = t[++u] & ~0x20; c = c == 0x84 ? 'A' : c == 0x96 ? 'O' : c == 0x9C ? 'U' : '?';
            for (int d = 1; d < 4; d += 2) for (int q = 0; q < 4; q++) { const int x = 30 + k * 12 + d * 2 + (q & 1), y = 24 + i * 22 - 4 + (q >> 1); if (x < TW && y < TH) px[y * TW + x] = i == hot ? 0xFF9BFFC8u : 0xFFE0D8D0u; }
        }
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 32 || c > 127) continue;
        for (int r = 0; r < 7; r++) for (int b = 0; b < 5; b++) if (font5x7[c - 32][r] & (0x10 >> b)) for (int q = 0; q < 4; q++) { int x = 30 + k * 12 + b * 2 + (q & 1), y = 24 + i * 22 + r * 2 + (q >> 1); if (x < TW && y < TH) px[y * TW + x] = i == 0 ? 0xFF66CCFFu : i == hot ? 0xFF9BFFC8u : 0xFFE0D8D0u; }
    }
    if (!prog || mine != s_ctx) {
        static const char *V = "#version 300 es\nout vec2 t; void main(){ vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1); t = vec2(p.x, 1.0 - p.y); gl_Position = vec4(p * 2.0 - 1.0, 0, 1); }";
        static const char *F = "#version 300 es\nprecision mediump float; in vec2 t; out vec4 c; uniform sampler2D s; void main(){ c = vec4(texture(s, t).rgb, 1); }";
        GLuint v = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(v, 1, &V, NULL); glCompileShader(v); glShaderSource(f, 1, &F, NULL); glCompileShader(f);
        prog = glCreateProgram(); glAttachShader(prog, v); glAttachShader(prog, f); glLinkProgram(prog); glGenTextures(1, &tex); mine = s_ctx;
    }
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TW, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    float k = fminf(s_w / (float)TW, s_h / (float)TH);
    glViewport(0, 0, s_w, s_h); glClearColor(.024f, .047f, .078f, 1); glClear(GL_COLOR_BUFFER_BIT); glViewport((int)((s_w - TW * k) / 2), (int)((s_h - TH * k) / 2), (int)(TW * k), (int)(TH * k));
    glUseProgram(prog); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); glUseProgram(0); glBindTexture(GL_TEXTURE_2D, 0);
    eglSwapBuffers(s_dpy, s_surf);
}
int SDL_ShowSimpleMessageBox(Uint32 f, const char *t, const char *m, SDL_Window *w)
{
    (void)f; (void)w; LOG("%s: %s", t, m);
    if (s_pbw) return 0;
    char a[60] = "", b[120] = ""; snprintf(a, sizeof a, "%.49s", m); if (strlen(m) > 49) snprintf(b, sizeof b, "%.49s", m + 49);
    const char *l[] = { "SUPERHIREDGUNS", "", "DAS SPIEL KANN NICHT STARTEN:", a, b, "", "TIPPEN ODER A = SCHLIESSEN" };
    if (!SDL_CreateWindow("", 0, 0, 0, 0, 0)) return 0;
    for (SDL_Event e; !s_quit;) { page(l, 7, 6); pump(100); while (SDL_PollEvent(&e)) if (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN) return 0; for (int i = 0; i < 8; i++) if (s_pad[i].used && s_pad[i].key[SDL_CONTROLLER_BUTTON_A]) return 0; }
    return 0;
}

/* ---------------------------------------------------------------- start */
static bool asset(const char *n, const char *to)                  /* copies a file of the app into its folder, unless it is there already, byte for byte (a mended picture keeps its size) */
{
    AAsset *a = AAssetManager_open(A->activity->assetManager, n, AASSET_MODE_STREAMING); struct stat st; static char b[65536], c[65536]; int k; bool ok;
    if (!a) return false;
    if (stat(to, &st) == 0 && st.st_size == AAsset_getLength64(a)) {
        FILE *g = fopen(to, "rb"); bool same = g != NULL;
        while (same && (k = AAsset_read(a, b, sizeof b)) > 0) same = fread(c, 1, (size_t)k, g) == (size_t)k && !memcmp(b, c, (size_t)k);
        if (g) fclose(g);
        if (same) { AAsset_close(a); return true; }
        AAsset_seek64(a, 0, SEEK_SET);
    }
    FILE *f = fopen(to, "wb"); ok = f != NULL;
    while (ok && (k = AAsset_read(a, b, sizeof b)) > 0) ok = fwrite(b, 1, k, f) == (size_t)k;
    if (f) ok = !fclose(f) && ok;
    AAsset_close(a);
    return ok;
}
static bool found(const char *fresh, const char *data)            /* looks where players put files */
{
    static const char *R[] = { "/storage/emulated/0/Download", "/storage/emulated/0/Documents", "/storage/emulated/0" }; static const int D[] = { 4, 4, 2 };
    for (int i = 0; i < 3; i++) if (import_search(R[i], fresh, D[i]) && import_settle(fresh, data)) { LOG("game files from %s", R[i]); return true; }
    return false;
}
static bool takeover(void)                                        /* the game files: already here, inside the app (private build), or somewhere on the device */
{
    char data[700], fresh[700], zip[700], msg[60] = "";
    snprintf(data, sizeof data, "%sdaten", s_dir); snprintf(fresh, sizeof fresh, "%sdaten.neu", s_dir);
    if (import_ok(data)) return true;
    snprintf(zip, sizeof zip, "%s/daten.zip", A->activity->internalDataPath);
    if (asset("daten.zip", zip)) { bool ok = import_zip(zip, fresh) && import_settle(fresh, data); remove(zip); LOG("game files of the app: %d", ok); if (ok) return true; }
    if (s_pbw) return mayread() && found(fresh, data);                  /* a test without a window cannot ask */
    if (!SDL_CreateWindow("", 0, 0, 0, 0, 0)) return false;
    bool had = false, tried = false, go = false;
    while (!s_quit) {
        const bool may = mayread();
        if (may && (go || !tried || !had)) {
            const char *w[] = { "SUPERHIREDGUNS", "", "SUCHE DIE SPIELDATEN ..." }; page(w, 3, 2);
            if (found(fresh, data)) return true;
            snprintf(msg, sizeof msg, "NICHTS GEFUNDEN. KOPIEREN, DANN NOCHMAL TIPPEN."); tried = true;
        } else if (go) askread();
        had = may; go = false;
        const char *l[] = { "SUPERHIREDGUNS", "", "DIE APP BRAUCHT DEINE EIGENEN SPIELDATEIEN:", "DIE FÜNF DISKETTEN DES AMIGA-SPIELS (ADF)", "ODER DEN ORDNER DER INSTALLIERTEN FASSUNG,", "AUCH ALS ZIP-DATEI.", "",
            "1. NACH DOWNLOAD ODER DOCUMENTS KOPIEREN.", may ? "2. TIPPEN ODER A: SUCHEN." : "2. TIPPEN ODER A: ZUGRIFF AUF ALLE DATEIEN", may ? "" : "   ERLAUBEN, DANN ZURÜCK ZUR APP.", "", "SIE WERDEN EINMAL IN DIE APP KOPIERT.", "", msg };
        page(l, 14, 13); pump(100);
        for (SDL_Event e; SDL_PollEvent(&e);) if (e.type == SDL_MOUSEBUTTONDOWN || (e.type == SDL_KEYDOWN && (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_SPACE))) go = true; else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) return false;
        static bool was; bool a = false; for (int i = 0; i < 8; i++) a |= s_pad[i].used && s_pad[i].key[SDL_CONTROLLER_BUTTON_A]; if (a && !was) go = true; was = a;
    }
    return false;
}
static void *logger(void *u)                                      /* what the game prints goes to logcat and to log.txt */
{
    int fd = (int)(intptr_t)u; char b[1024], p[700], l[1100]; ssize_t n; size_t k = 0;
    snprintf(p, sizeof p, "%slog.txt", s_dir); FILE *f = fopen(p, "w");
    while ((n = read(fd, b, sizeof b)) > 0) { if (f) { fwrite(b, 1, n, f); fflush(f); } for (ssize_t i = 0; i < n; i++) if (b[i] == '\n' || k > 1000) { l[k] = 0; LOG("%s", l); k = 0; } else l[k++] = b[i]; }
    return NULL;
}
void android_main(struct android_app *app)
{
    A = app; app->onAppCmd = on_cmd; app->onInputEvent = on_input;
    ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_FULLSCREEN | AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
    snprintf(s_dir, sizeof s_dir, "%s/", app->activity->externalDataPath ? app->activity->externalDataPath : app->activity->internalDataPath);
    int fd[2]; if (pipe(fd) == 0) { dup2(fd[1], 1); dup2(fd[1], 2); setvbuf(stdout, NULL, _IOLBF, 0); setvbuf(stderr, NULL, _IONBF, 0); pthread_t t; pthread_create(&t, NULL, logger, (void *)(intptr_t)fd[0]); }

    static char *av[64]; int ac = 1; char p[700];
    av[0] = "hiredguns";
#ifdef HG_SILENT
    static char line[2000]; jmethodID m = method("args", "()Ljava/lang/String;"); jstring js = m ? (jstring)(*env())->CallObjectMethod(env(), app->activity->clazz, m) : NULL;
    if (js) { const char *u = (*env())->GetStringUTFChars(env(), js, NULL); snprintf(line, sizeof line, "%s", u); (*env())->ReleaseStringUTFChars(env(), js, u); }
    for (char *t = strtok(line, " \r\n"); t && ac < 63; t = strtok(NULL, " \r\n")) { if (!strcmp(t, "--pbuffer") && (t = strtok(NULL, " \r\n"))) sscanf(t, "%dx%d", &s_pbw, &s_pbh); else if (!strncmp(t, "HG_", 3) && strchr(t, '=')) putenv(t); else av[ac++] = t; }
    s_realpads = ac == 1; setenv("SDL_AUDIODRIVER", "dummy", 1);
#endif
    { SDL_Locale *l = SDL_GetPreferredLocales(); g_lang = l && l->language && !strncmp(l->language, "de", 2); SDL_free(l); }
    snprintf(p, sizeof p, "%swaffen_rechts.dat", s_dir); asset("waffen_rechts.dat", p);
    if (chdir(s_dir)) LOG("chdir");
    LOG("folder %s", s_dir);
    const bool ready = takeover(); g_lang = 1;                     /* from here on the game decides, as under Windows */
    if (ready) { int r = hg_main(ac, av); printf("ENDE %d\n", r); }
    fflush(stdout); usleep(200000);
    ANativeActivity_finish(app->activity);
    for (double t = now(); !app->destroyRequested && now() < t + 2;) pump(50);
    _exit(0);                                                     /* the next start begins afresh */
}
