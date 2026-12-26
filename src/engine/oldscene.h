#pragma once

#include "engine/scene.h"

typedef struct {
    SceneType type;
    char *name;
    HotspotCursor *cursors;
    Rect viewport;
    void (*begin)(intptr_t data);
    void (*end)(void);
    void (*hotspotEnter)(int hotspot);
    void (*hotspotLeave)(int hotspot);
    void (*mouseDown)(int hotspot, int x, int y);
    void (*rightMouseUp)(int hotspot, int x, int y);
    void (*mouseMove)(int hotspot, int x, int y);
    void (*mouseUp)(int hotspot, int x, int y);
    void (*drag)(int hotspot, int x, int y, Anim *anim, intptr_t data);
    void (*drop)(int hotspot, int x, int y, Anim *anim, intptr_t data);
    void (*keyPress)(int key);
    void (*enterChar)(int c);
    void (*animFinished)(Anim *anim);
    void (*timer)(int time, intptr_t data);
    void (*tick)(void);
    void (*rightMouseDown)(int hotspot, int x, int y);
    void (*animStarted)(Anim *anim);
    void (*keyRelease)(int key);
} OldScene;

int OLDSCENE_HandleEvent(Event *event, OldScene *scene);
