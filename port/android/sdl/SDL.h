/* The few parts of the SDL2 interface this game uses, written for Android (see ../src/android.c). Not SDL itself: own code with the same names, so that
 * the game does not have to know where it runs. Numbers of keys, buttons and axes are those of SDL2. */
#ifndef HG_MINI_SDL_H
#define HG_MINI_SDL_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint8_t Uint8; typedef uint16_t Uint16; typedef uint32_t Uint32; typedef uint64_t Uint64; typedef int16_t Sint16; typedef int32_t SDL_Keycode; typedef int32_t SDL_JoystickID; typedef uint32_t SDL_AudioDeviceID;
typedef enum { SDL_FALSE, SDL_TRUE } SDL_bool;
typedef struct SDL_Window SDL_Window; typedef void *SDL_GLContext; typedef struct SDL_Pad_ SDL_GameController; typedef struct SDL_Pad_ SDL_Joystick;

enum { SDL_INIT_AUDIO = 0x10u, SDL_INIT_VIDEO = 0x20u, SDL_INIT_GAMECONTROLLER = 0x2000u };
typedef struct { const char *language, *country; } SDL_Locale; SDL_Locale *SDL_GetPreferredLocales(void); void SDL_free(void *p);
int SDL_Init(Uint32 what); void SDL_Quit(void); const char *SDL_GetError(void); char *SDL_GetBasePath(void);
#define SDL_SetMainReady() ((void)0)
#define SDL_SetHint(a, b) ((void)0)

/* window */
enum { SDL_WINDOW_OPENGL = 2, SDL_WINDOW_HIDDEN = 8, SDL_WINDOW_BORDERLESS = 16, SDL_WINDOW_RESIZABLE = 32, SDL_WINDOW_INPUT_FOCUS = 0x200, SDL_WINDOW_FULLSCREEN_DESKTOP = 0x1001, SDL_WINDOW_ALLOW_HIGHDPI = 0x2000, SDL_WINDOWPOS_CENTERED = 0 };
enum { SDL_GL_DEPTH_SIZE, SDL_GL_CONTEXT_MAJOR_VERSION, SDL_GL_CONTEXT_MINOR_VERSION, SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE, SDL_GL_CONTEXT_PROFILE_ES, SDL_MESSAGEBOX_ERROR };
SDL_Window *SDL_CreateWindow(const char *t, int x, int y, int w, int h, Uint32 f); Uint32 SDL_GetWindowFlags(SDL_Window *w);
SDL_GLContext SDL_GL_CreateContext(SDL_Window *w); void *SDL_GL_GetProcAddress(const char *n); void SDL_GL_SwapWindow(SDL_Window *w); void SDL_GL_GetDrawableSize(SDL_Window *w, int *a, int *b); int SDL_GL_SetSwapInterval(int n);
int SDL_ShowSimpleMessageBox(Uint32 f, const char *t, const char *m, SDL_Window *w); SDL_Window *SDL_GetKeyboardFocus(void);
#define SDL_GL_SetAttribute(a, b) ((void)0)
#define SDL_GetWindowSize SDL_GL_GetDrawableSize
#define SDL_GL_DeleteContext(c) ((void)(c))
#define SDL_DestroyWindow(w) ((void)(w))
#define SDL_SetWindowFullscreen(w, f) ((void)(w), (void)(f))
#define SDL_SetRelativeMouseMode(b) ((void)0)

/* events */
enum { SDL_QUIT = 0x100, SDL_WINDOWEVENT = 0x200, SDL_KEYDOWN = 0x300, SDL_KEYUP, SDL_MOUSEMOTION = 0x400, SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP, SDL_MOUSEWHEEL, SDL_CONTROLLERDEVICEADDED = 0x653, SDL_CONTROLLERDEVICEREMOVED };
enum { SDL_WINDOWEVENT_FOCUS_GAINED = 12, SDL_WINDOWEVENT_FOCUS_LOST, SDL_BUTTON_LEFT = 1, SDL_BUTTON_MIDDLE, SDL_BUTTON_RIGHT, SDL_BUTTON_LMASK = 1 };
#define SDL_TOUCH_MOUSEID ((Uint32)-1)
enum { SDL_FINGERDOWN = 0x700, SDL_FINGERUP, SDL_FINGERMOTION, SDL_DROPFILE = 0x1000 };
int SDL_ShortSide(void);                        /* not part of SDL: shorter side of the screen in units of 1/160 inch; a phone has about 440, a tablet 600 and more */
void SDL_RawFingers(bool on);                   /* not part of SDL: on = every finger as it is, off = taps and swipes for the menus */
#define SDL_GL_GetCurrentWindow() ((SDL_Window *)0)
typedef union {
    Uint32 type;
    struct { Uint32 type; Uint8 event; } window;
    struct { Uint32 type; Uint8 repeat; struct { int scancode; SDL_Keycode sym; Uint16 mod; } keysym; } key;
    struct { Uint32 type, which; Uint8 button; int x, y; } button;
    struct { Uint32 type; int xrel, yrel; int x, y; Uint32 which; } motion;
    struct { Uint32 type; int x, y; } wheel;
    struct { Uint32 type; int which; } cdevice;
    struct { Uint32 type; int64_t fingerId; float x, y; } tfinger;
    struct { Uint32 type; char *file; } drop;
} SDL_Event;
int SDL_PollEvent(SDL_Event *e); int SDL_PushEvent(SDL_Event *e);
const Uint8 *SDL_GetKeyboardState(int *n);
#define SDL_GetMouseState(a, b) 0
enum { SDL_SCANCODE_A = 4, SDL_SCANCODE_D = 7, SDL_SCANCODE_S = 22, SDL_SCANCODE_W = 26, SDL_SCANCODE_SPACE = 44, SDL_SCANCODE_LSHIFT = 225 };
enum { SDLK_BACKSPACE = 8, SDLK_TAB = 9, SDLK_RETURN = 13, SDLK_ESCAPE = 27, SDLK_SPACE = ' ', SDLK_MINUS = '-', SDLK_1 = '1', SDLK_2, SDLK_3, SDLK_4, SDLK_a = 'a', SDLK_b, SDLK_c, SDLK_d, SDLK_e, SDLK_f, SDLK_g, SDLK_h, SDLK_i, SDLK_j, SDLK_k, SDLK_l, SDLK_m,
       SDLK_n, SDLK_o, SDLK_p, SDLK_q, SDLK_r, SDLK_s, SDLK_t, SDLK_u, SDLK_v, SDLK_w, SDLK_F1 = 0x4000003A, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6, SDLK_F7, SDLK_F8, SDLK_F9, SDLK_F10, SDLK_F11,
       SDLK_PAGEUP = 0x4000004B, SDLK_PAGEDOWN = 0x4000004E, SDLK_RIGHT = 0x4000004F, SDLK_LEFT, SDLK_DOWN, SDLK_UP, SDLK_KP_ENTER = 0x40000058, KMOD_ALT = 0x300 };

/* controllers; virtual ones are for the self tests */
enum { SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY, SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, SDL_CONTROLLER_AXIS_MAX };
enum { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_GUIDE, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_LEFTSTICK,
       SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT,
       SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_MAX, SDL_JOYSTICK_TYPE_GAMECONTROLLER = 1 };
SDL_GameController *SDL_GameControllerOpen(int i); void SDL_GameControllerClose(SDL_GameController *c); SDL_Joystick *SDL_GameControllerGetJoystick(SDL_GameController *c);
Uint8 SDL_GameControllerGetButton(SDL_GameController *c, int b); int16_t SDL_GameControllerGetAxis(SDL_GameController *c, int a);
int SDL_NumJoysticks(void); int SDL_JoystickAttachVirtual(int type, int axes, int buttons, int hats); int SDL_JoystickDetachVirtual(int i); SDL_bool SDL_JoystickIsVirtual(int i);
SDL_Joystick *SDL_JoystickOpen(int i); void SDL_JoystickClose(SDL_Joystick *j); SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *j); SDL_JoystickID SDL_JoystickGetDeviceInstanceID(int i);
int SDL_JoystickSetVirtualAxis(SDL_Joystick *j, int a, int16_t v); int SDL_JoystickSetVirtualButton(SDL_Joystick *j, int b, Uint8 v);

/* time and sound */
Uint64 SDL_GetPerformanceCounter(void); Uint64 SDL_GetPerformanceFrequency(void);
enum { AUDIO_S16SYS = 0x8010 };
typedef struct { int freq; Uint16 format; Uint8 channels; Uint16 samples; void (*callback)(void *, Uint8 *, int); void *userdata; } SDL_AudioSpec;
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *name, int cap, const SDL_AudioSpec *want, SDL_AudioSpec *got, int change);
void SDL_PauseAudioDevice(SDL_AudioDeviceID d, int on); void SDL_LockAudioDevice(SDL_AudioDeviceID d); void SDL_UnlockAudioDevice(SDL_AudioDeviceID d); void SDL_CloseAudioDevice(SDL_AudioDeviceID d);
const char *SDL_GetCurrentAudioDriver(void);
#endif
