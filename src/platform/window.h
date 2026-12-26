#pragma once

#include <SDL3/SDL.h>

/* The window of the program. The picture of the game is scaled to fit it. */
int WINDOW_Open(void);
void WINDOW_Close(void);
SDL_Window *WINDOW_Get(void);
SDL_Surface *WINDOW_GetIcon(void);
SDL_Renderer *WINDOW_GetRenderer(void);
void WINDOW_ToggleFullscreen(void);
int WINDOW_IsFullscreen(void);

/* For screens without a keyboard next to them. Does nothing on a computer. */
void WINDOW_ShowKeyboard(int isShown);
void WINDOW_PressTouchKey(int code, int isPressed);

/* Tells the game that it is active, which starts its clock. */
void WINDOW_Activate(void);

/* The picture has 16 bits for each pixel. */
int WINDOW_SetPictureSize(int width, int height);
void WINDOW_Present(const void *pixels, int pitch);
