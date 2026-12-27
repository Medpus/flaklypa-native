#include "gui/progress.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/macros.h"
#include "engine/windraw.h"

#define COLOR_KEY 0xff00

Progress *PROGRESS_Create(int x, int y, int z, char *image, float value, int flags)
{
    SurfaceDesc desc;
    Progress *progress = malloc(sizeof(*progress));

    if (!progress) {
        DEBUG_Warning("PROGRESS_Create:\n Failed to allocate progress bar structure");
        return NULL;
    }
    memset(progress, 0, sizeof(*progress));
    progress->bar = SCENE_LoadSurface(image);
    if (!progress->bar) {
        DEBUG_Warning("PROGRESS_Create:\n Failed to load bitmap");
        free(progress);
        return NULL;
    }
    strcpy(progress->anim.name, "");
    progress->anim.visible = 1;
    progress->anim.transparent = 1;
    progress->anim.defaultX = x - 1;
    progress->anim.defaultY = y;
    progress->anim.defaultZ = z;
    DRAW_GetSurfaceDesc(progress->bar, &desc);
    progress->width = desc.width + 1;
    progress->height = desc.height;
    progress->anim.surface = DRAW_CreateSurface(progress->width, progress->height);
    if (!progress->anim.surface) {
        DEBUG_Warning("PROGRESS_Create:\n Failed to create surface");
        PROGRESS_Destroy(progress);
        return NULL;
    }
    if (flags & PROGRESS_VERTICAL)
        progress->direction = PROGRESS_VERTICAL;
    else
        progress->direction = PROGRESS_HORIZONTAL;
    PROGRESS_SetValue(progress, value);
    return progress;
}

void PROGRESS_Destroy(Progress *progress)
{
    if (progress) {
        if (SCENE_IsAdded(&progress->anim))
            SCENE_RemoveAnim(&progress->anim);
        if (progress->bar)
            WINDRAW_DestroySurface(progress->bar);
        WINDRAW_DestroySurface(progress->anim.surface);
        free(progress);
    }
}

void PROGRESS_SetValue(Progress *progress, float value)
{
    Anim *anim;
    int size;

    if (!progress)
        return;
    anim = &progress->anim;
    value = CLAMP(value, 0.0f, 1.0f);
    WINDRAW_FillRect(anim->surface, NULL, WINDRAW_GetCompatibleColor(progress->bar, COLOR_KEY));
    if (progress->direction == PROGRESS_HORIZONTAL) {
        size = ROUNDF((progress->width - 1) * value);
        if (size > 0)
            DRAW_BltRect(anim->surface, progress->bar, 0, 0, 1, 0, size, progress->height, 0);
    } else {
        size = ROUNDF(progress->height * value);
        if (size > 0)
            DRAW_BltRect(anim->surface, progress->bar, 0, progress->height - size, 1, progress->height - size,
                progress->width - 1, size, 0);
    }
    if (!SCENE_IsAdded(anim))
        SCENE_AddAnim(anim, -1, -1, anim->defaultZ);
    else
        SCENE_InvalidateAnim(anim, NULL);
}
