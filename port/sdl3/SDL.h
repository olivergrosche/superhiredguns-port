/* The SDL2 names this game uses, for Mac and Linux. The real work is done by SDL3 (see sdl3.c), whose functions partly have the same names with other arguments; therefore the ones of
 * the game get names of their own here. Types, numbers and most declarations are shared with Android. */
#ifndef HG_SDL3_SDL_H
#define HG_SDL3_SDL_H
#define SDL_Init hg_Init
#define SDL_GetBasePath hg_GetBasePath
#define SDL_GetPreferredLocales hg_GetPreferredLocales
#define SDL_free hg_free
#define SDL_CreateWindow hg_CreateWindow
#define SDL_GetWindowFlags hg_GetWindowFlags
#define SDL_GL_CreateContext hg_GL_CreateContext
#define SDL_GL_GetProcAddress hg_GL_GetProcAddress
#define SDL_GL_SwapWindow hg_GL_SwapWindow
#define SDL_GL_GetDrawableSize hg_GL_GetDrawableSize
#define SDL_GL_SetSwapInterval hg_GL_SetSwapInterval
#define SDL_ShowSimpleMessageBox hg_ShowSimpleMessageBox
#define SDL_GetKeyboardFocus hg_GetKeyboardFocus
#define SDL_PollEvent hg_PollEvent
#define SDL_PushEvent hg_PushEvent
#define SDL_GetKeyboardState hg_GetKeyboardState
#define SDL_GameControllerOpen hg_GameControllerOpen
#define SDL_GameControllerClose hg_GameControllerClose
#define SDL_GameControllerGetJoystick hg_GameControllerGetJoystick
#define SDL_GameControllerFromInstanceID hg_GameControllerFromInstanceID
#define SDL_GameControllerGetButton hg_GameControllerGetButton
#define SDL_GameControllerGetAxis hg_GameControllerGetAxis
#define SDL_NumJoysticks hg_NumJoysticks
#define SDL_JoystickAttachVirtual hg_JoystickAttachVirtual
#define SDL_JoystickDetachVirtual hg_JoystickDetachVirtual
#define SDL_JoystickIsVirtual hg_JoystickIsVirtual
#define SDL_JoystickOpen hg_JoystickOpen
#define SDL_JoystickClose hg_JoystickClose
#define SDL_JoystickInstanceID hg_JoystickInstanceID
#define SDL_JoystickGetDeviceInstanceID hg_JoystickGetDeviceInstanceID
#define SDL_JoystickSetVirtualAxis hg_JoystickSetVirtualAxis
#define SDL_JoystickSetVirtualButton hg_JoystickSetVirtualButton
#define SDL_OpenAudioDevice hg_OpenAudioDevice
#define SDL_PauseAudioDevice hg_PauseAudioDevice
#define SDL_LockAudioDevice hg_LockAudioDevice
#define SDL_UnlockAudioDevice hg_UnlockAudioDevice
#define SDL_CloseAudioDevice hg_CloseAudioDevice
#include "../android/sdl/SDL.h"
/* what Android does not need */
#undef SDL_SetHint
#undef SDL_GL_SetAttribute
#undef SDL_GetWindowSize
#undef SDL_GL_DeleteContext
#undef SDL_DestroyWindow
#undef SDL_SetWindowFullscreen
#undef SDL_SetRelativeMouseMode
#undef SDL_GL_GetCurrentWindow
#undef SDL_GetMouseState
#define SDL_SetHint hg_SetHint
#define SDL_GetDisplayUsableBounds hg_GetDisplayUsableBounds
typedef struct { int x, y, w, h; } SDL_Rect; int hg_GetDisplayUsableBounds(int i, SDL_Rect *r);
#define SDL_GL_SetAttribute hg_GL_SetAttribute
#define SDL_GetWindowSize hg_GetWindowSize
#define SDL_GL_DeleteContext hg_GL_DeleteContext
#define SDL_DestroyWindow hg_DestroyWindow
#define SDL_SetWindowFullscreen hg_SetWindowFullscreen
#define SDL_SetRelativeMouseMode hg_SetRelativeMouseMode
#define SDL_GL_GetCurrentWindow hg_GL_GetCurrentWindow
#define SDL_GetMouseState hg_GetMouseState
#define SDL_SetWindowMinimumSize hg_SetWindowMinimumSize
#define SDL_SetWindowSize hg_SetWindowSize
enum { SDLK_x = 'x', SDLK_PLUS = '+', SDLK_HOME = 0x4000004A };
#define SDL_HINT_WINDOWS_DPI_AWARENESS "SDL_WINDOWS_DPI_AWARENESS"
#define SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS "SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS"
void SDL_SetHint(const char *name, const char *value); void SDL_GL_SetAttribute(int a, int v); void SDL_GetWindowSize(SDL_Window *w, int *a, int *b); void SDL_GL_DeleteContext(SDL_GLContext c);
void SDL_DestroyWindow(SDL_Window *w); void SDL_SetWindowFullscreen(SDL_Window *w, Uint32 f); void SDL_SetRelativeMouseMode(SDL_bool on); SDL_Window *SDL_GL_GetCurrentWindow(void);
Uint32 SDL_GetMouseState(int *x, int *y); void SDL_SetWindowMinimumSize(SDL_Window *w, int a, int b); void SDL_SetWindowSize(SDL_Window *w, int a, int b);
#endif
