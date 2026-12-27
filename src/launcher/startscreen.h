#pragma once

#include <SDL3/SDL.h>

#include "launcher/replacement.h"

/* Returns 1 when ready to play, 0 if the user quits and -1 if the screen cannot be opened. */
int STARTSCREEN_Show(SDL_Window *window, SDL_Renderer *renderer, const char *directory, const char *record,
    Replacement *files, int hasScene, int *fixes);
