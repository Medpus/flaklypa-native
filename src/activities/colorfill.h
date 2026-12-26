#pragma once

#include "engine/draw.h"
#include "engine/scene.h"

#define COLORFILL_SETTINGS 0xdead
#define COLORFILL_COLORS 0xbabe

extern Scene COLORFILL_scene;

unsigned int COLORFILL_UnpackColor(unsigned short pixel, SurfaceDesc *desc);
int COLORFILL_IsValid(const void *data, int length, const unsigned char *packed, int bytes);
