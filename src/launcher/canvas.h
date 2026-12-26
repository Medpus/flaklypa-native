#pragma once

#include <SDL3/SDL.h>

#define CANVAS_WIDTH 800
#define CANVAS_HEIGHT 600
#define CANVAS_LINE_HEIGHT 1.4f

typedef enum {
    CANVAS_REGULAR,
    CANVAS_BOLD,
    CANVAS_FONTS
} CanvasFont;

/* Draws the start screen. Positions and sizes are those of a picture of 800 x 600, but it is drawn with all the pixels
   the window has. */
int CANVAS_Open(void);
void CANVAS_Close(void);
int CANVAS_Begin(SDL_Renderer *renderer, SDL_Color color);
void CANVAS_End(SDL_Renderer *renderer);

void CANVAS_Fill(float x, float y, float width, float height, SDL_Color color);
void CANVAS_Frame(float x, float y, float width, float height, float thickness, SDL_Color color);
float CANVAS_GetTextWidth(const char *text, CanvasFont font, float size);
void CANVAS_Write(const char *text, float x, float y, CanvasFont font, float size, SDL_Color color);

/* Breaks the text into lines and returns where the next one would start. */
float CANVAS_WriteLines(const char *text, float x, float y, float width, CanvasFont font, float size, SDL_Color color);

/* Turns a position in the window into one on the canvas. */
SDL_FPoint CANVAS_GetPosition(SDL_Renderer *renderer, float x, float y);
