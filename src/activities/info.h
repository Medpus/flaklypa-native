#pragma once

#include "engine/scene.h"

typedef struct {
    int unused;
    char *name;
    char *scene;
    intptr_t data;
    int category;
    int index;
} InfoPage;

extern Scene INFO_scene;

int INFO_Wrap(int value, int count, int delta);
