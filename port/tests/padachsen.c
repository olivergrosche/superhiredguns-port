#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
int main(void)
{
    SDL_SetMainReady(); SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); SDL_Init(SDL_INIT_JOYSTICK);
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_JoystickGetDeviceProduct(i) == 0x0b4f) {
        SDL_Joystick *j = SDL_JoystickOpen(i); if (!j) { printf("%s\n", SDL_GetError()); return 1; }
        int lo[8], hi[8]; for (int k = 0; k < 8; k++) { lo[k] = 99999; hi[k] = -99999; }
        for (int t = 0; t < 60; t++) { SDL_PumpEvents(); SDL_JoystickUpdate(); for (int k = 0; k < SDL_JoystickNumAxes(j); k++) { int v = SDL_JoystickGetAxis(j, k); if (v < lo[k]) lo[k] = v; if (v > hi[k]) hi[k] = v; } SDL_Delay(50); }
        for (int k = 0; k < SDL_JoystickNumAxes(j); k++) { Sint16 s = 0; SDL_bool ok = SDL_JoystickGetAxisInitialState(j, k, &s); printf("Achse %d: %6d bis %6d, Anfang %d %d\n", k, lo[k], hi[k], ok, s); }
        SDL_JoystickClose(j);
    }
    SDL_Quit(); return 0;
}
