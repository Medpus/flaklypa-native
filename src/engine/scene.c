#include "engine/scene.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/event.h"
#include "engine/imgupdt.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/oldscene.h"
#include "engine/path.h"
#include "engine/windraw.h"
#include "gui/subtitle.h"

#define MAX_ANIMS 500
#define MAX_CLONES 100
#define TEXT_ROWS 24
#define TEXT_COLUMNS 80

static const int rowHeight = 20;

static char *sceneName = "unknown";
static char textRows[TEXT_ROWS][TEXT_COLUMNS];
static int textEnabled;
static Rect viewport;
static int animCount;
static Rect defaultViewport;
static Anim clones[MAX_CLONES];
static char backdropPath[1024];
static int textColors[TEXT_ROWS];
static Anim cursor;
static Bitmap *hotspots;
static char scenePath[1024];
static Surface *backdrop;
static Anim *anims[MAX_ANIMS];

static void scene_SortAnims(void);
static Anim *scene_AllocClone(Anim *anim);
static void scene_DrawBackdrop(int all);
static void scene_DrawAnim(Anim *anim, int all, int index);
static void scene_DrawText(void);
static void scene_FreeClone(Anim *anim);
static void scene_UpdateCursor(void);
static void scene_RemoveCursor(void);
static void scene_AddCursor(const char *name);
static int scene_HitTest(Anim *anim, int x, int y, int *hotspot);

Surface *SCENE_GetBackdrop(void)
{
    return backdrop;
}

void SCENE_SetBackdrop(char *name)
{
    if (backdrop) {
        WINDRAW_DestroySurface(backdrop);
        backdrop = NULL;
    }
    if (name) {
        SurfaceDesc desc;

        if (!*name)
            sprintf(backdropPath, "%s/%s/backdrop.bmp", PATH_resources, sceneName);
        else
            sprintf(backdropPath, "%s/%s/bitmap/%s.bmp", PATH_resources, sceneName, name);
        backdrop = DRAW_LoadBitmap(backdropPath, 0);
        DRAW_GetSurfaceDesc(backdrop, &desc);
        DRAW_Invalidate(0, 0, desc.width, desc.height);
    }
}

void SCENE_SetHotspots(char *name)
{
    char path[1024];

    if (hotspots) {
        UTILS_FreeBitmap(hotspots);
        hotspots = NULL;
    }
    if (name) {
        if (!*name)
            sprintf(path, "%s/%s/hotspots.bmp", PATH_resources, sceneName);
        else
            sprintf(path, "%s/%s/bitmap/%s.bmp", PATH_resources, sceneName, name);
        hotspots = UTILS_LoadBitmap(path);
    }
}

void SCENE_AddAnim(Anim *anim, int x, int y, int z)
{
    if (anim->playing)
        return;
    if (animCount >= MAX_ANIMS) {
        DEBUG_Warning("SCENE_AddAnim: too many animations");
        return;
    }
    if (x == -1 && y == -1) {
        x = anim->defaultX;
        y = anim->defaultY;
    }
    anim->width = -1;
    anim->height = -1;
    anim->colorKey = -1;
    anim->x = x;
    anim->y = y;
    anim->z = z;
    anim->added = 1;
    anim->player = NULL;
    anim->overlay = NULL;
    if (*anim->name) {
        if (anim->animated) {
            anim->player = PLAYER_Create(PATH_Format("%s/%s/animation/%s.smk", PATH_resources, sceneName, anim->name),
                anim->flags);
            if (anim->hasOverlay)
                anim->overlay =
                    PLAYER_Create(PATH_Format("%s/%s/animation/%s-o.smk", PATH_resources, sceneName, anim->name),
                        anim->flags);
            anim->surface = anim->visible ? PLAYER_GetSurface(anim->player) : NULL;
        } else {
            anim->surface = SCENE_LoadSurface(anim->name);
        }
    }
    if (anim->surface && anim->hotspot)
        SCENE_SetAnimHotspot(anim, anim->transparent ? HOTSPOT_PIXEL : HOTSPOT_RECT, 0, NULL);
    else
        SCENE_SetAnimHotspot(anim, HOTSPOT_NONE, 0, NULL);
    anims[animCount++] = anim;
    scene_SortAnims();
    SCENE_InvalidateAnim(anim, NULL);
}

static int scene_CompareAnims(const void *a, const void *b)
{
    return (*(Anim **)a)->z - (*(Anim **)b)->z;
}

static void scene_SortAnims(void)
{
    qsort(anims, animCount, sizeof(anims[0]), scene_CompareAnims);
}

void SCENE_StartAnim(Anim *anim)
{
    if (anim->animated && anim->player) {
        PLAYER_Start(anim->player);
        if (anim->overlay)
            PLAYER_Start(anim->overlay);
        anim->playing = 1;
        EVENT_AnimStarted(anim);
    }
}

void SCENE_LoopAnim(Anim *anim)
{
    if (anim->animated && anim->player) {
        PLAYER_Loop(anim->player);
        if (anim->overlay)
            PLAYER_Loop(anim->overlay);
        anim->playing = 1;
    }
}

void SCENE_StopAnim(Anim *anim)
{
    if (anim->animated) {
        if (anim->player)
            PLAYER_Stop(anim->player);
        if (anim->overlay)
            PLAYER_Stop(anim->overlay);
        anim->playing = 0;
    }
}

void SCENE_RemoveAnim(Anim *anim)
{
    int index = -1;
    int i;

    for (i = 0; i < animCount; i++) {
        if (anims[i] == anim)
            index = i;
    }
    if (index < 0) {
        DEBUG_Warning("SCENE_RemoveAnim: Animation '%s' not found", anim->name);
        return;
    }
    SCENE_StopAnim(anim);
    SCENE_InvalidateAnim(anim, NULL);
    if (*anim->name) {
        if (anim->player) {
            PLAYER_Destroy(anim->player);
            anim->player = NULL;
            anim->surface = NULL;
        }
        if (anim->overlay) {
            PLAYER_Destroy(anim->overlay);
            anim->overlay = NULL;
            anim->surface = NULL;
        }
        if (anim->surface) {
            WINDRAW_DestroySurface(anim->surface);
            anim->surface = NULL;
        }
    }
    if (anim->hotspotBitmap) {
        UTILS_FreeBitmap(anim->hotspotBitmap);
        anim->hotspotBitmap = NULL;
    }
    anim->added = 0;
    anims[index] = anims[--animCount];
    scene_SortAnims();
}

void SCENE_PlayAnim(Anim *anim)
{
    int i;

    if (!SCENE_IsAdded(anim))
        SCENE_AddAnim(anim, anim->defaultX, anim->defaultY, anim->defaultZ);
    if (!anim->animated)
        return;
    for (i = 0; i < animCount; i++) {
        Anim *other = anims[i];

        if (other->animated && other->playing && (anim->conflicts & other->conflicts)) {
            DEBUG_Warning("SCENE_PlayAnim: Anim %s (%04x) conflicts with %s (%04x)", anim->name, anim->conflicts,
                other->name, other->conflicts);
            return;
        }
    }
    SCENE_StartAnim(anim);
}

void SCENE_PlayAnimClone(Anim *anim)
{
    Anim *clone = scene_AllocClone(anim);

    if (!clone) {
        DEBUG_Warning("SCENE_PlayAnimClone(%s): scene_AllocClone failed", anim->name);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    SCENE_PlayAnim(clone);
}

static Anim *scene_AllocClone(Anim *anim)
{
    int i;

    for (i = 0; i < MAX_CLONES; i++) {
        Anim *clone = &clones[i];

        if (!clone->cloned) {
            *clone = *anim;
            clone->cloned = 1;
            return clone;
        }
    }
    DEBUG_Warning("scene_AllocClone: unable to allocate clone");
    DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    return NULL;
}

void SCENE_MoveAnim(Anim *anim, int x, int y)
{
    SCENE_InvalidateAnim(anim, NULL);
    anim->x = x;
    anim->y = y;
    SCENE_InvalidateAnim(anim, NULL);
}

void SCENE_CenterAnim(Anim *anim, int x, int y)
{
    Rect rect;
    Point size;

    SCENE_GetAnimRect(anim, &rect);
    RECT_GetSize(&rect, &size.x, &size.y);
    SCENE_MoveAnim(anim, x - size.x / 2, y - size.y / 2);
}

void SCENE_SetAnimZ(Anim *anim, int z)
{
    anim->z = z;
    scene_SortAnims();
    SCENE_InvalidateAnim(anim, NULL);
}

void SCENE_SetText(int row, int color, char *format, ...)
{
    SurfaceDesc desc;
    va_list args;

    if (!textEnabled)
        return;
    if (row >= 0 && row < TEXT_ROWS) {
        textColors[row] = color;
        va_start(args, format);
        _vsnprintf(textRows[row], TEXT_COLUMNS, format, args);
        va_end(args);
        DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
        DRAW_Invalidate(0, row * rowHeight, desc.width, (row + 1) * rowHeight);
    } else {
        DEBUG_Warning("SCENE_SetText: Invalid row: %d", row);
    }
}

void SCENE_Init(void)
{
    cursor.animated = 1;
    cursor.visible = 1;
    cursor.transparent = 1;
    cursor.flags = 1;
    cursor.hotspot = 0;
    cursor.defaultX = 0;
    cursor.defaultY = 0;
    cursor.unused = 1;
    cursor.conflicts = 0;
    cursor.defaultZ = 0;
    cursor.hasOverlay = 0;
}

void SCENE_Begin(Scene *scene)
{
    if (scene->type) {
        sceneName = scene->name;
        defaultViewport = scene->viewport;
    } else {
        sceneName = ((OldScene *)scene)->name;
        defaultViewport = ((OldScene *)scene)->viewport;
    }
    SCENE_SetBackdrop("");
    SCENE_SetHotspots("");
    SCENE_SetViewport(NULL);
}

void SCENE_RemoveAllAnims(void)
{
    while (animCount)
        SCENE_RemoveAnim(anims[0]);
}

void SCENE_End(void)
{
    SCENE_RemoveAllAnims();
    SUBTITLE_EndScene();
}

void SCENE_Draw(void)
{
    int i;

    SCENE_InvalidateAnim(&cursor, NULL);
    DRAW_Invalidate(0, 0, SCENE_WIDTH, 1);
    if (DRAW_IsLost(WINDRAW_GetBackBuffer()))
        WINDRAW_RestoreSurface(WINDRAW_GetBackBuffer());
    IMGUPDT_Begin();
    scene_DrawBackdrop(0);
    for (i = 0; i < animCount; i++) {
        IMGUPDT_Rewind();
        scene_DrawAnim(anims[i], 0, i);
    }
    IMGUPDT_Rewind();
    IMGUPDT_Rewind();
    scene_DrawText();
    IMGUPDT_Rewind();
    scene_DrawAnim(&cursor, 0, 0x7fffffff);
    IMGUPDT_End();
}

static void scene_DrawBackdrop(int all)
{
    Rect rect;
    Point size;

    if (!backdrop)
        return;
    if (DRAW_IsLost(backdrop)) {
        WINDRAW_DestroySurface(backdrop);
        backdrop = DRAW_LoadBitmap(backdropPath, 0);
    }
    while (IMGUPDT_GetNextRect(&rect)) {
        RECT_GetSize(&rect, &size.x, &size.y);
        DRAW_BltRect(WINDRAW_GetBackBuffer(), backdrop, rect.left, rect.top, rect.left, rect.top, size.x, size.y, 0);
    }
}

static void scene_DrawAnim(Anim *anim, int all, int index)
{
    Rect animRect;
    Rect rect;

    if (!anim->surface)
        return;
    SCENE_GetAnimRect(anim, &animRect);
    if (anim->transparent && anim->colorKey == -1) {
        anim->colorKey = WINDRAW_GetPixel(anim->surface, 0, 0);
        WINDRAW_SetColorKey(anim->surface, anim->colorKey);
    }
    while (IMGUPDT_GetNextRect(&rect)) {
        if (RECT_Intersect(&rect, &rect, &animRect)
            && !DRAW_BltRect(WINDRAW_GetBackBuffer(), anim->surface, rect.left - animRect.left, rect.top - animRect.top,
                rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, anim->transparent))
            DEBUG_Warning("scene_DrawAnim: DRAW_BltRect() failed (%s, %d)", anim->name, anim->colorKey);
    }
}

static void scene_DrawText(void)
{
    int i;

    if (!textEnabled)
        return;
    for (i = 0; i < TEXT_ROWS; i++) {
        if (*textRows[i])
            DRAW_Print(WINDRAW_GetBackBuffer(), 0, i * rowHeight, DRAW_GetDebugFont(), textColors[i], "%s",
                textRows[i]);
    }
}

void SCENE_SetVolume(int track, float volume)
{
    int i;

    for (i = 0; i < animCount; i++) {
        if (anims[i]->animated && anims[i]->player)
            PLAYER_SetVolume(anims[i]->player, volume, track);
    }
}

void SCENE_Update(void)
{
    int i;

    for (i = 0; i < animCount; i++) {
        Anim *anim = anims[i];
        Rect rect;

        if (!anim->animated || !anim->playing)
            continue;
        if (PLAYER_IsFinished(anim->player)) {
            SCENE_StopAnim(anim);
            if (anim->cloned) {
                SCENE_RemoveAnim(anim);
                scene_FreeClone(anim);
            } else {
                EVENT_AnimFinished(anim);
            }
        } else if ((!anim->player || PLAYER_Update(anim->player)) && (!anim->overlay || PLAYER_Update(anim->overlay))) {
            while (PLAYER_GetUpdateRect(anim->player, &rect))
                SCENE_InvalidateAnim(anim, &rect);
        }
    }
    scene_UpdateCursor();
}

static void scene_FreeClone(Anim *anim)
{
    anim->cloned = 0;
}

static void scene_UpdateCursor(void)
{
    if (!cursor.animated || !cursor.playing)
        return;
    if (PLAYER_IsFinished(cursor.player))
        SCENE_StopAnim(&cursor);
    else if (!cursor.player || PLAYER_Update(cursor.player))
        SCENE_InvalidateAnim(&cursor, NULL);
}

void SCENE_InvalidateAnim(Anim *anim, Rect *rect)
{
    Rect changed;

    if (!anim->surface)
        return;
    if (!rect) {
        SCENE_GetAnimRect(anim, &changed);
    } else {
        changed = *rect;
        RECT_MoveTo(&changed, anim->x + changed.left, anim->y + changed.top, &changed);
    }
    IMGUPDT_AddRect(&changed);
}

int SCENE_GetAnimRect(Anim *anim, Rect *rect)
{
    if (!anim->surface)
        return 0;
    if (anim->width <= 0 || anim->height <= 0) {
        SurfaceDesc desc;

        DRAW_GetSurfaceDesc(anim->surface, &desc);
        anim->width = desc.width;
        anim->height = desc.height;
    }
    RECT_Make(rect, anim->x, anim->y, anim->width, anim->height);
    return 1;
}

void SCENE_SetCursor(const char *name)
{
    int shown = name && *name;

    if (cursor.surface)
        scene_RemoveCursor();
    if (shown)
        scene_AddCursor(name);
    else
        *cursor.name = 0;
}

static void scene_RemoveCursor(void)
{
    SCENE_StopAnim(&cursor);
    SCENE_InvalidateAnim(&cursor, NULL);
    if (cursor.player) {
        PLAYER_Destroy(cursor.player);
        cursor.player = NULL;
        cursor.surface = NULL;
    } else if (cursor.surface) {
        WINDRAW_DestroySurface(cursor.surface);
        cursor.surface = NULL;
    }
    cursor.added = 0;
}

static void scene_AddCursor(const char *name)
{
    cursor.width = -1;
    cursor.height = -1;
    cursor.colorKey = -1;
    strcpy(cursor.name, name);
    cursor.player = PLAYER_Create(PATH_Format("%s/common/cursors/%s.smk", PATH_resources, name), 1);
    if (!cursor.player) {
        DEBUG_Warning("scene_AddCursor(%s): PLAYER_Create failed", name);
        return;
    }
    PLAYER_Start(cursor.player);
    cursor.surface = PLAYER_GetSurface(cursor.player);
    SCENE_InvalidateAnim(&cursor, NULL);
    cursor.playing = 1;
}

int SCENE_GetCursorRect(Rect *rect)
{
    return SCENE_GetAnimRect(&cursor, rect);
}

void SCENE_MoveCursor(int x, int y)
{
    SCENE_InvalidateAnim(&cursor, NULL);
    cursor.x = x;
    cursor.y = y;
    SCENE_InvalidateAnim(&cursor, NULL);
}

void SCENE_SetViewport(Rect *rect)
{
    viewport = rect ? *rect : defaultViewport;
}

void SCENE_SetAnimHotspot(Anim *anim, int type, int param, char *path)
{
    if (anim->hotspotBitmap) {
        UTILS_FreeBitmap(anim->hotspotBitmap);
        anim->hotspotBitmap = NULL;
    }
    anim->hotspotType = type;
    anim->hotspotParam = param;
    if (type == HOTSPOT_BITMAP)
        anim->hotspotBitmap = UTILS_LoadBitmap(path);
}

int SCENE_GetHotspot(int x, int y, int ignored)
{
    int i, hotspot;

    if (!RECT_Contains(x, y, &viewport))
        return 0;
    for (i = animCount - 1; i >= 0; i--) {
        Anim *anim = anims[i];

        if (anim->added && anim->surface && scene_HitTest(anim, x, y, &hotspot) && (!hotspot || hotspot != ignored))
            return hotspot;
    }
    return hotspots ? UTILS_GetPixel(hotspots, x, y) : 0;
}

static int scene_HitTest(Anim *anim, int x, int y, int *hotspot)
{
    Rect rect;
    Point center;
    int color;

    if (anim->hotspotType == HOTSPOT_NONE)
        return 0;
    SCENE_GetAnimRect(anim, &rect);
    if (anim->hotspotType == HOTSPOT_CIRCLE) {
        RECT_GetCenter(&rect, &center.x, &center.y);
        RECT_Make(&rect, center.x - anim->hotspotParam, center.y - anim->hotspotParam, anim->hotspotParam * 2,
            anim->hotspotParam * 2);
    }
    if (anim->hotspotType == HOTSPOT_RECT && anim->hotspotParam) {
        rect.top -= anim->hotspotParam;
        rect.left -= anim->hotspotParam;
        rect.bottom += anim->hotspotParam;
        rect.right += anim->hotspotParam;
    }
    if (!RECT_Contains(x, y, &rect))
        return 0;
    *hotspot = anim->hotspot;
    switch (anim->hotspotType) {
    case HOTSPOT_CIRCLE:
        if (!POINT_IsNear(center.x, center.y, anim->hotspotParam, x, y))
            return 0;
        break;
    case HOTSPOT_PIXEL:
        color = WINDRAW_GetPixel(anim->surface, x - anim->x, y - anim->y);
        if (WINDRAW_GetPixel(anim->surface, 0, 0) == color)
            return 0;
        break;
    case HOTSPOT_BITMAP:
        *hotspot = UTILS_GetPixel(anim->hotspotBitmap, x - anim->x, y - anim->y);
        if (!*hotspot)
            return 0;
        *hotspot += anim->hotspotParam;
        break;
    }
    return 1;
}

int SCENE_IsAdded(Anim *anim)
{
    return anim->added;
}

int SCENE_IsPlaying(Anim *anim)
{
    return anim->playing;
}

char *SCENE_GetPath(char *name)
{
    sprintf(scenePath, "%s/%s/%s", PATH_resources, sceneName, name);
    return scenePath;
}

Surface *SCENE_LoadSurface(char *name)
{
    char path[1024];

    sprintf(path, "%s/%s/bitmap/%s.bmp", PATH_resources, sceneName, name);
    return DRAW_LoadBitmap(path, 2);
}

Bitmap *SCENE_LoadBitmap(char *name)
{
    char path[1024];

    sprintf(path, "%s/%s/bitmap/%s.bmp", PATH_resources, sceneName, name);
    return UTILS_LoadBitmap(path);
}

Sound *SCENE_LoadSound(char *name)
{
    char path[1024];

    sprintf(path, "%s/%s/sound/%s.wav", PATH_resources, sceneName, name);
    return SOUND_LoadSample(path);
}

Sprite *SCENE_LoadSprite(char *name)
{
    char path[1024];

    sprintf(path, "%s/%s/bitmap/%s.bmp", PATH_resources, sceneName, name);
    return BITMAP_LoadSprite(path);
}

void SCENE_PlaySound(Sound *sound, int loop)
{
    SOUND_SetVolume(sound, (int)(MUSIC_GetSoundVolume() * -100.0f));
    SOUND_Play(sound, loop);
}
