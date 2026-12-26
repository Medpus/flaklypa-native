#pragma once

#include "engine/draw.h"
#include "engine/platform.h"
#include "engine/types.h"

typedef void(CALLBACK *PrintCallback)(HDC context, void *data);

void PRINT_SaveSurface(char *path, Surface *surface);
void PRINT_SaveScreenshot(void);
void PRINT_Print(PrintCallback draw, void *data, int landscape);
int PRINT_Divide(int64_t value, int divisor);
