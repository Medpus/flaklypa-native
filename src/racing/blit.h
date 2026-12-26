#pragma once

#include "racing/bitmap.h"

#define BLIT_TEXTURE_WIDTH 256

typedef struct {
    float halfWidth;
    float halfHeight;
    float u;
    float v;
    float width;
    float height;
    unsigned short *pixels;
} Texture;

void BLIT_DrawRotated(unsigned short *dest, Texture *texture, float x, float y, float angle, float scale, int pitch,
    ClipRect *clip);
void BLIT_DrawPivoted(unsigned short *dest, Texture *texture, float x, float y, float angle, float scale, int pitch,
    ClipRect *clip);
