#pragma once

#include "engine/draw.h"
#include "engine/scene.h"

#define PROGRESS_VERTICAL 0x10
#define PROGRESS_HORIZONTAL 0x100

typedef struct {
    Anim anim;
    Surface *bar;
    int width;
    int height;
    int direction;
} Progress;

Progress *PROGRESS_Create(int x, int y, int z, char *image, float value, int flags);
void PROGRESS_Destroy(Progress *progress);
void PROGRESS_SetValue(Progress *progress, float value);
