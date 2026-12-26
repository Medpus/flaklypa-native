#pragma once

#include "engine/draw.h"
#include "engine/scene.h"

typedef struct {
    char *scene;
    intptr_t data;
    Surface *picture;
} ActivityArgs;

extern Scene ACTIVITY_scene;
