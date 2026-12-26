#pragma once

#include "engine/draw.h"

#define FONTSTYLE_BOLD 1
#define FONTSTYLE_ITALIC 2
#define FONTSTYLE_UNDERLINE 4
#define FONTSTYLE_STRIKEOUT 8

int WINFONT_Create(Font *font, char *name, int size, int style);
void WINFONT_Destroy(Font *font);
int WINFONT_GetTextSize(Font *font, char *text, int length, int *width, int *height);
int WINFONT_Print(Surface *surface, int x, int y, Font *font, int color, char *text, int length);
