#pragma once

#include "engine/scene.h"

#define JIGSAW_MAP_SIZE (SCENE_WIDTH * SCENE_WIDTH)
#define JIGSAW_FLAT_HEIGHT 128
#define JIGSAW_GROOVE_HEIGHT 60

enum {
    JIGSAW_LIGHT_RIGHT,
    JIGSAW_LIGHT_UP,
    JIGSAW_LIGHT_LEFT,
    JIGSAW_LIGHT_DOWN,
    JIGSAW_LIGHT_CORNER
};

extern Scene JIGSAW_scene;

void JIGSAW_ShadeSurface(Surface *surface, unsigned char *heights, int direction);
unsigned short JIGSAW_PackColor(unsigned int color, SurfaceDesc *desc);
void JIGSAW_Blur(unsigned char *dest, unsigned char *source);
