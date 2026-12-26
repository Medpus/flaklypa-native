#pragma once

#include "engine/draw.h"
#include "engine/platform.h"

int WINLOAD_SetSmooth(int smooth);
HBITMAP WINLOAD_GetBitmap(Surface *surface, Rect *rect, int depth);
int WINLOAD_LoadBitmap(char *path, int memory, Surface **surface);
