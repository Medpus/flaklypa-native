#pragma once

#include <stdio.h>

#include "engine/platform.h"
#include "engine/types.h"

typedef struct Bitmap {
    int width;
    int height;
    int bytesPerPixel;
    unsigned char *pixels;
} Bitmap;

Bitmap *UTILS_ReadBitmapRLE(FILE *file, Bitmap *bitmap);
Bitmap *UTILS_ReadBitmapData(FILE *file, Bitmap *bitmap);
Bitmap *UTILS_LoadBitmap(char *path);
void UTILS_FreeBitmap(Bitmap *bitmap);
int UTILS_GetPixel(Bitmap *bitmap, int x, int y);
int UTILS_SaveBitmapJPG(HBITMAP bitmap, char *path);
int UTILS_Divide(int64_t dividend, int divisor);
