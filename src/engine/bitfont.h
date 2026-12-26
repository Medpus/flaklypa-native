#pragma once

#include "engine/draw.h"

int BITFONT_Load(Font *font, char *name);
void BITFONT_Unload(Font *font);
int BITFONT_GetTextSize(Font *font, char *text, int length, int *width, int *height);
int BITFONT_Print(Surface *surface, int x, int y, Font *font, char *text, int length);
