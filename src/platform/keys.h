#pragma once

#include <SDL3/SDL.h>

/* The Windows number of a key, or 0. */
int KEYS_GetCode(SDL_Scancode scancode, SDL_Keycode key, SDL_Keymod modifiers);
