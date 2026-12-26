#pragma once

#include "engine/draw.h"
#include "engine/handler.h"
#include "engine/player.h"
#include "engine/rect.h"
#include "engine/sound.h"
#include "engine/utils.h"
#include "racing/bitmap.h"

#define SCENE_HIDES_CURSOR 1
#define SCENE_SHOWS_LOADING 2

#define SCENE_WIDTH 800
#define SCENE_HEIGHT 600

#define HOTSPOT_NONE 0
#define HOTSPOT_CIRCLE 1
#define HOTSPOT_RECT 2
#define HOTSPOT_PIXEL 3
#define HOTSPOT_BITMAP 4

typedef struct {
    char name[64];
    int animated;
    int visible;
    int transparent;
    int flags;
    int hotspot;
    int defaultX;
    int defaultY;
    int unused;
    int conflicts;
    int defaultZ;
    int hasOverlay;
    int x;
    int y;
    int z;
    int playing;
    int added;
    int cloned;
    Player *player;
    Player *overlay;
    Surface *surface;
    int width;
    int height;
    int colorKey;
    int hotspotType;
    int hotspotParam;
    Bitmap *hotspotBitmap;
} Anim;

typedef enum {
    SCENE_OLD,
    SCENE_MENU,
    SCENE_STORY,
    SCENE_SUBGAME,
    SCENE_ACTIVITY,
    SCENE_RACE
} SceneType;

typedef struct {
    int hotspot;
    const char *cursor;
} HotspotCursor;

typedef struct {
    SceneType type;
    char *name;
    char *parent;
    char *title;
    HotspotCursor *cursors;
    Rect viewport;
    EventHandler handler;
    int flags;
} Scene;

Surface *SCENE_GetBackdrop(void);
void SCENE_SetBackdrop(char *name);
void SCENE_SetHotspots(char *name);
void SCENE_AddAnim(Anim *anim, int x, int y, int z);
void SCENE_StartAnim(Anim *anim);
void SCENE_LoopAnim(Anim *anim);
void SCENE_StopAnim(Anim *anim);
void SCENE_RemoveAnim(Anim *anim);
void SCENE_PlayAnim(Anim *anim);
void SCENE_PlayAnimClone(Anim *anim);
void SCENE_MoveAnim(Anim *anim, int x, int y);
void SCENE_CenterAnim(Anim *anim, int x, int y);
void SCENE_SetAnimZ(Anim *anim, int z);
void SCENE_SetText(int row, int color, char *format, ...);
void SCENE_Init(void);
void SCENE_Begin(Scene *scene);
void SCENE_RemoveAllAnims(void);
void SCENE_End(void);
void SCENE_Draw(void);
void SCENE_SetVolume(int track, float volume);
void SCENE_Update(void);
void SCENE_InvalidateAnim(Anim *anim, Rect *rect);
int SCENE_GetAnimRect(Anim *anim, Rect *rect);
void SCENE_SetCursor(const char *name);
int SCENE_GetCursorRect(Rect *rect);
void SCENE_MoveCursor(int x, int y);
void SCENE_SetViewport(Rect *rect);
void SCENE_SetAnimHotspot(Anim *anim, int type, int param, char *path);
int SCENE_GetHotspot(int x, int y, int ignored);
int SCENE_IsAdded(Anim *anim);
int SCENE_IsPlaying(Anim *anim);
char *SCENE_GetPath(char *name);
Surface *SCENE_LoadSurface(char *name);
Bitmap *SCENE_LoadBitmap(char *name);
Sound *SCENE_LoadSound(char *name);
Sprite *SCENE_LoadSprite(char *name);
void SCENE_PlaySound(Sound *sound, int loop);
