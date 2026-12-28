#pragma once

#include <SDL3/SDL.h>

/* Lets the user choose where the game files are. The callback can be called on another thread. It receives the chosen
   paths, an empty list if cancelled, or NULL if no picker could be opened. */
void PICKER_ChooseFiles(SDL_Window *window, SDL_DialogFileCallback callback);
void PICKER_ChooseDirectory(SDL_Window *window, SDL_DialogFileCallback callback);

/* Opens a chosen file, or a file inside a chosen directory, for reading. */
SDL_IOStream *PICKER_Open(const char *path);
