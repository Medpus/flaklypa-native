#pragma once

#include <SDL3/SDL.h>

/* Lets the user choose where the files of the game are. The callback can be called on another thread. It gets the
   chosen paths, an empty list if the user regrets, or NULL if there is nothing to choose with. */
void PICKER_ChooseFiles(SDL_Window *window, SDL_DialogFileCallback callback);
void PICKER_ChooseDirectory(SDL_Window *window, SDL_DialogFileCallback callback);

/* Opens a chosen file, or one in a chosen directory, for reading. */
SDL_IOStream *PICKER_Open(const char *path);
