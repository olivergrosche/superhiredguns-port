#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
int main(void)
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_GAMECONTROLLER)) { printf("%s\n", SDL_GetError()); return 1; }
    SDL_version v; SDL_GetVersion(&v); printf("SDL %d.%d.%d\n", v.major, v.minor, v.patch);
    for (int t = 0; t < 12; t++) { SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_JOYDEVICEADDED) printf("%4d ms: %s, Nr. %d\n", t * 100, e.type == SDL_CONTROLLERDEVICEADDED ? "Controller" : "Joystick", e.type == SDL_CONTROLLERDEVICEADDED ? e.cdevice.which : e.jdevice.which); SDL_Delay(100); }
    for (int i = 0; i < SDL_NumJoysticks(); i++) { char g[64]; SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), g, sizeof g); printf("Nr. %d: \"%s\" als Controller nutzbar: %s, Kennung %04x:%04x, %s\n   %s\n", i, SDL_JoystickNameForIndex(i), SDL_IsGameController(i) ? "ja" : "NEIN", SDL_JoystickGetDeviceVendor(i), SDL_JoystickGetDeviceProduct(i), g, SDL_JoystickPathForIndex(i) ? SDL_JoystickPathForIndex(i) : "-"); }
    for (int i = 0; i < SDL_NumJoysticks(); i++) { SDL_Joystick *j = SDL_JoystickOpen(i); if (j) { printf("Nr. %d: %d Achsen, %d Tasten, %d Kreuze\n", i, SDL_JoystickNumAxes(j), SDL_JoystickNumButtons(j), SDL_JoystickNumHats(j)); SDL_JoystickClose(j); } }
    SDL_Quit(); return 0;
}
