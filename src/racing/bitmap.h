#pragma once

#include "engine/draw.h"

typedef struct {
    Surface *surface;
    int width;
    int height;
    int pitch;
} Sprite;

/* Not in the same order as Rect */
typedef struct {
    int top;
    int left;
    int right;
    int bottom;
} ClipRect;

Sprite *BITMAP_LoadSprite(char *path);
void BITMAP_FreeSprite(Sprite *sprite);
void BITMAP_DrawSprite(Surface *dest, int x, int y, Sprite *sprite, Rect *source, ClipRect *clip, int blend);
void BITMAP_DrawWholeSprite(Surface *dest, int x, int y, Sprite *sprite, ClipRect *clip, int blend);
void BITMAP_InitShading(Surface *surface);
void BITMAP_ShadeLine(void *pixels, int x1, int y1, int x2, int y2, int width, int bytesPerPixel, int pitch);
