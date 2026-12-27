#pragma once

#include <SDL3/SDL.h>

/* Lets the player choose what the buttons of a gamepad do. The canvas must be open. Returns 0 if the user quits. */
int CONTROLS_Show(SDL_Renderer *renderer);
