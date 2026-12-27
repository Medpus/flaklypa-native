#include "games/buildabike.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/cheat.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/utils.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/progress.h"
#include "menus/tournament.h"

#define BUTTON_EXIT 0x10
#define BUTTON_HELP 0x11
#define ALIGN_RIGHT_MIDDLE 0x101
#define ALIGN_CENTER_MIDDLE 0x201
#define UNUSED_NAME "<unknown>"
#define PLATFORMS 3
#define PART_SLOTS 9
#define PART_KINDS 11
#define BELT_ITEMS 11
#define LINE_ITEMS 22
#define DIFFICULTIES 3
#define LEVELS 4
#define SHELF_START_COUNT 3
#define MAX_SHELF_COUNT 9
#define MAX_PARTS_BROKEN 4
#define LINE_TIME 25
#define ENERGY_PENALTY_DIVISOR 100
#define SECONDS_PER_MINUTE 60
#define TIME_BONUS 5.0f

enum {
    HOTSPOT_SHELF = 1,
    HOTSPOT_MACHINE = 12,
    HOTSPOT_PLATFORM = 13,
    HOTSPOT_START = 18,
    HOTSPOT_PART = 19,
    HOTSPOT_PART_END = HOTSPOT_PART + PLATFORMS * PART_SLOTS,
    HOTSPOT_BELT = 48,
    HOTSPOT_BELT_END = HOTSPOT_BELT + BELT_ITEMS
};

enum {
    BLACK_SEAT,
    BLUE_FRAME,
    BOTTLE,
    BROWN_SEAT,
    FRONT_WHEEL,
    HANDLEBAR,
    HEADLIGHT,
    PEDALS,
    RACK,
    REAR_WHEEL,
    RED_FRAME
};

enum {
    SLOT_BOTTLE,
    SLOT_FRAME,
    SLOT_FRONT_WHEEL,
    SLOT_HANDLEBAR,
    SLOT_HEADLIGHT,
    SLOT_PEDALS,
    SLOT_RACK,
    SLOT_REAR_WHEEL,
    SLOT_SEAT
};

enum {
    PLATFORM_LOWERING,
    PLATFORM_RAISING,
    PLATFORM_DOWN = 3,
    PLATFORM_UP
};

typedef struct {
    Anim anim;
    int state;
    float position;
    float timeLeft;
    int hasBike;
    int waiting;
    int bike;
    unsigned short broken;
} Platform;

typedef struct {
    Anim anim;
    int round;
    float position;
} BeltItem;

typedef struct {
    Anim anim;
    float delay;
    int used;
} LineItem;

typedef struct {
    int level;
    int energy;
} Difficulty;

static void buildabike_UpdateTimeLabels(void);
static void buildabike_DrawTime(int platform, float time);
static void buildabike_DrawScore(float elapsed);
static void buildabike_DrawEnergy(float elapsed);
static void buildabike_UpdatePlatforms(float elapsed);
static void buildabike_SetPosition(int platform, float position);
static void buildabike_SetState(int platform, int state);
static void buildabike_UpdatePlatform(int index, float elapsed);
static float buildabike_GetWorkTime(void);
static int buildabike_CountPlatforms(void);
static void buildabike_SpawnBike(int platform);
static void buildabike_RemoveBike(int platform);
static void buildabike_SetPart(int platform, int slot, char *name);
static void buildabike_MoveBike(int platform);
static int buildabike_CheckBike(int platform, int award);
static int buildabike_IsBroken(char *name);
static void buildabike_UpdateBelt(float elapsed);
static void buildabike_UpdateLine(float elapsed);
static Anim *buildabike_TakeLineItem(void);
static void buildabike_EndGame(void);
static void buildabike_SetShelfCount(int kind, int count);
static int buildabike_GetKind(int slot);
static int buildabike_FindKind(char *name);
static int buildabike_HandleEvent(Event *event);
static void buildabike_Begin(intptr_t data);
static void buildabike_CreateTimeLabels(void);
static void buildabike_CreateEnergyBar(void);
static void buildabike_CreateCountLabels(void);
static void buildabike_InitShelf(void);
static void buildabike_InitPlatforms(void);
static void buildabike_InitParts(void);
static void buildabike_InitBelt(void);
static void buildabike_InitLine(void);
static void buildabike_StartGame(void);
static void buildabike_ResetEnergyBar(int energy);
static void buildabike_ResetShelf(void);
static void buildabike_ResetPlatforms(void);
static void buildabike_ResetParts(void);
static void buildabike_ResetBelt(void);
static void buildabike_ResetLine(void);
static void buildabike_FillShelf(void);
static void buildabike_End(void);
static void buildabike_DestroyEnergyBar(void);
static void buildabike_MouseDown(int hotspot, int x, int y);
static void buildabike_PickUp(int hotspot, int x, int y);
static void buildabike_TakeFromBike(int hotspot, int x, int y);
static void buildabike_TakeFromBelt(int hotspot, int x, int y);
static void buildabike_TakeFromShelf(int hotspot, int x, int y);
static void buildabike_Drop(int hotspot, int x, int y, intptr_t data, intptr_t dragData);
static void buildabike_DropItem(int hotspot, int x, int y, intptr_t data, intptr_t dragData);
static int buildabike_DropOnBike(int hotspot, int x, int y, intptr_t data, intptr_t dragData);
static int buildabike_GetSlot(int kind);
static int buildabike_DropOnMachine(int hotspot, int x, int y, intptr_t data, intptr_t dragData);
static int buildabike_AddLineItem(char *name);
static int buildabike_DropOnShelf(int hotspot, int x, int y, intptr_t data, intptr_t dragData);
static void buildabike_ReturnToBike(int hotspot, int x, int y, intptr_t data, intptr_t dragData);
static void buildabike_ReturnToBelt(int hotspot, int x, int y, intptr_t data, intptr_t dragData);
static void buildabike_ReturnToShelf(int hotspot, int x, int y, intptr_t data, intptr_t dragData);
static void buildabike_ButtonClick(int hotspot, int x, int y);

static const int partBits[PART_SLOTS] = {0x001, 0x002, 0x004, 0x008, 0x010, 0x020, 0x040, 0x080, 0x100};
static const int platformHotspots[PLATFORMS] = {19, 28, 37};
static const int shelfZ[PART_KINDS] = {4, 3, 4, 4, 2, 4, 4, 1, 4, 2, 3};
static const int partZ[PART_SLOTS] = {4, 3, 2, 4, 4, 1, 4, 2, 4};
static const int hitSizes[PART_KINDS] = {5, 0, 10, 5, 0, 5, 10, 5, 5, 0, 0};
static const Rect brokenRects[PART_KINDS] = {{132, 15, 176, 47}, {35, 31, 231, 131}, {126, 47, 146, 79},
    {134, 28, 186, 48}, {2, 60, 90, 152}, {66, 0, 106, 44}, {44, 36, 76, 56}, {109, 83, 201, 139}, {158, 42, 230, 110},
    {142, 65, 234, 149}, {35, 36, 235, 132}};
static const Rect fixedRects[PART_KINDS] = {{131, 20, 179, 44}, {35, 35, 231, 131}, {126, 47, 146, 79},
    {134, 25, 182, 45}, {0, 58, 96, 150}, {68, 8, 96, 40}, {47, 36, 75, 56}, {113, 81, 201, 133}, {159, 50, 219, 110},
    {141, 58, 237, 150}, {35, 35, 231, 131}};
static const Rect shelfRects[PART_KINDS] = {{511, 232, 543, 268}, {102, 120, 234, 188}, {476, 232, 496, 268},
    {553, 228, 585, 268}, {293, 112, 373, 196}, {407, 120, 491, 144}, {589, 247, 625, 267}, {405, 270, 445, 358},
    {352, 255, 372, 307}, {29, 241, 113, 321}, {169, 244, 301, 312}};
static const Rect countRects[PART_KINDS] = {{521, 278, 532, 292}, {178, 191, 189, 205}, {481, 278, 492, 292},
    {564, 278, 575, 292}, {312, 206, 323, 220}, {448, 155, 459, 169}, {603, 278, 614, 292}, {405, 364, 416, 378},
    {350, 317, 361, 331}, {85, 331, 96, 345}, {259, 313, 270, 327}};
static const Rect bikeRects[PLATFORMS] = {{20, 425, 257, 595}, {288, 425, 525, 595}, {556, 425, 793, 595}};
static const Rect platformRects[PLATFORMS] = {{10, 552, 274, 596}, {281, 552, 533, 596}, {538, 551, 802, 595}};
static const Rect timeRects[PLATFORMS] = {{177, 377, 226, 391}, {248, 377, 297, 391}, {316, 377, 365, 391}};
static const Rect scoreRect = {555, 133, 628, 147};
static const Rect energyRect = {513, 162, 632, 166};
static const int partPoints[PART_SLOTS] = {50, 110, 100, 90, 50, 90, 60, 100, 90};
static const int partEnergy[PART_SLOTS] = {5, 20, 15, 10, 5, 10, 5, 15, 10};
static const int platformLevels[PLATFORMS] = {0, 15, 40};
static const Difficulty difficulties[DIFFICULTIES] = {{0, 100}, {5, 75}, {10, 50}};
static const int limits[LEVELS] = {2500, 5000, 10000, 20000};
static const float workTimeScale = 42.0f;
static const float platformTime = 2.0f;
static const float beltTime = 15.0f;
static const int scoreRate = 250;
static const int energyRate = 50;
static const int beltLeft = -100;
static const int beltTop = 60;
static const int beltRight = 900;

static char *brokenHitImages[PART_KINDS] = {
    NULL, "broken_blueframe_hs", NULL, NULL, NULL, NULL, NULL, NULL, "broken_rack_hs", NULL, "broken_redframe_hs"};
static char *fixedHitImages[PART_KINDS] = {
    NULL, "fixed_blueframe_hs", NULL, NULL, NULL, NULL, NULL, NULL, "fixed_rack_hs", NULL, "fixed_redframe_hs"};
static char *brokenNames[PART_KINDS] = {"broken_blackseat", "broken_blueframe", "broken_bottle", "broken_brownseat",
    "broken_frontwheel", "broken_handlebar", "broken_headlight", "broken_pedals", "broken_rack", "broken_rearwheel",
    "broken_redframe"};
static char *fixedNames[PART_KINDS] = {"fixed_blackseat", "fixed_blueframe", "fixed_bottle", "fixed_brownseat",
    "fixed_frontwheel", "fixed_handlebar", "fixed_headlight", "fixed_pedals", "fixed_rack", "fixed_rearwheel",
    "fixed_redframe"};
static char *lineNames[PART_KINDS] = {"line_blackseat", "line_blueframe", "line_bottle", "line_brownseat",
    "line_frontwheel", "line_handlebar", "line_headlight", "line_pedals", "line_rack", "line_rearwheel",
    "line_redframe"};
static char *wallNames[PART_KINDS] = {"wall_blackseat", "wall_blueframe", "wall_bottle", "wall_brownseat",
    "wall_frontwheel", "wall_handlebar", "wall_headlight", "wall_pedals", "wall_rack", "wall_rearwheel",
    "wall_redframe"};
static char *platformNames[PLATFORMS] = {"platform_left", "platform_middle", "platform_right"};
static Anim leftCogwheel = {"lcogwheel", 1, 1, 1, 1, 0, 0, 18};
static Anim rightCogwheel = {"rcogwheel", 1, 1, 1, 1, 0, 684, 10};
static Anim wheel = {"wheel", 1, 1, 1, 1, 0, 718, 335};
static Anim lever = {"lever", 1, 1, 1, 0, HOTSPOT_MACHINE, 604, 315};
static Anim string = {"string", 1, 0, 0, 1};
static Anim machine = {"machine", 1, 0, 0, 1};
static Anim drag = {UNUSED_NAME, 0, 1, 1};
static Anim start = {"start", 0, 1, 1, 0, HOTSPOT_START, 259, 159};
static Anim platformCover = {"platform_cover", 0, 1, 1, 0, 0, 0, 552};
static Anim points = {"points", 0, 1, 1, 0, 0, 511, 128};

Scene BUILDABIKE_scene = {SCENE_SUBGAME, "buildabike", "garage", "buildabike:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, buildabike_HandleEvent, 0};

static Anim parts[PLATFORMS][PART_SLOTS];
static Progress *energyBar;
static int shelfCounts[PART_KINDS];
static Platform platforms[PLATFORMS];
static int score;
static LineItem line[LINE_ITEMS];
static int lineTime;
static int maxEnergy;
static int energy;
static Anim timeLabels[PLATFORMS];
static int nextLineItem;
static int level;
static unsigned int lastTime;
static Anim countLabels[PART_KINDS];
static int playing;
static BeltItem belt[BELT_ITEMS];
static unsigned int startTime;
static Anim shelf[PART_KINDS];
static Anim scoreLabel;
static Font counterFont;

static int buildabike_Random(int count)
{
    return rand() % count;
}

static void buildabike_Update(void)
{
    unsigned int now = EVENT_GetTime();

    if (playing) {
        float elapsed = (now - lastTime) * 0.001f;

        buildabike_UpdatePlatforms(elapsed);
        if (playing) {
            buildabike_UpdateTimeLabels();
            buildabike_UpdateBelt(elapsed);
            buildabike_UpdateLine(elapsed);
            buildabike_DrawScore(elapsed);
            buildabike_DrawEnergy(elapsed);
            lastTime = now;
        }
    }
}

static void buildabike_UpdateTimeLabels(void)
{
    int i;

    for (i = 0; i < PLATFORMS; i++) {
        if (platforms[i].hasBike && platforms[i].state == PLATFORM_UP) {
            buildabike_DrawTime(i, platforms[i].timeLeft);
        } else {
            LABEL_Clear(&timeLabels[i]);
            LABEL_Invalidate(&timeLabels[i]);
        }
    }
}

static void buildabike_DrawTime(int platform, float time)
{
    char text[8];

    if (time >= 60.0f)
        sprintf(text, "%02d %02d", (int)time / SECONDS_PER_MINUTE, (int)time % SECONDS_PER_MINUTE);
    else
        sprintf(text, "%.2f", time);
    LABEL_Print(&timeLabels[platform], &counterFont, text, ALIGN_CENTER_MIDDLE);
}

static void buildabike_DrawScore(float elapsed)
{
    static float shownScore;
    float target = (float)score;

    if (target < shownScore)
        shownScore = 0.0f;
    if (shownScore != target) {
        char text[16];

        if (shownScore < target)
            shownScore += scoreRate * elapsed;
        if (shownScore > target)
            shownScore = target;
        sprintf(text, "%03d %03d", (int)shownScore / 1000, (int)shownScore % 1000);
        LABEL_Print(&scoreLabel, &counterFont, text, ALIGN_CENTER_MIDDLE);
    }
}

static void buildabike_DrawEnergy(float elapsed)
{
    static float shownEnergy;
    float target = (float)energy;

    if (shownEnergy != target) {
        if (target > shownEnergy)
            shownEnergy = MIN(energyRate * elapsed + shownEnergy, target);
        else
            shownEnergy = MAX(shownEnergy - energyRate * elapsed, target);
        PROGRESS_SetValue(energyBar, shownEnergy > 0.0f ? shownEnergy / maxEnergy : 0.0f);
    }
}

static void buildabike_UpdatePlatforms(float elapsed)
{
    int wanted = 0;
    int busy = 0;
    int i;

    for (i = 0; i < PLATFORMS; i++) {
        if (level >= platformLevels[i])
            wanted++;
        if (platforms[i].hasBike || platforms[i].waiting)
            busy++;
    }
    if (wanted > busy) {
        int first = buildabike_Random(PLATFORMS);

        i = first;
        do {
            if (!platforms[i].hasBike && !platforms[i].waiting) {
                if (platforms[i].state == PLATFORM_DOWN) {
                    platforms[i].hasBike = 1;
                    platforms[i].bike++;
                    buildabike_SpawnBike(i);
                    buildabike_SetPosition(i, 1.0f);
                } else if (platforms[i].state == PLATFORM_UP) {
                    buildabike_SetState(i, PLATFORM_LOWERING);
                    platforms[i].waiting = 1;
                    platforms[i].bike++;
                }
                busy++;
            }
            if (++i >= PLATFORMS)
                i = 0;
        } while (i != first && busy < wanted);
    }
    for (i = 0; i < PLATFORMS; i++) {
        if (platforms[i].hasBike == 1 || platforms[i].state != PLATFORM_UP)
            buildabike_UpdatePlatform(i, elapsed);
    }
}

static void buildabike_SetPosition(int platform, float position)
{
    Anim *anim = &platforms[platform].anim;
    const Rect *rect = &bikeRects[platform];

    platforms[platform].position = position;
    SCENE_MoveAnim(anim, platformRects[platform].left,
        (int)((rect->bottom - rect->top) * position) + platformRects[platform].top);
    buildabike_MoveBike(platform);
}

static void buildabike_SetState(int platform, int state)
{
    platforms[platform].state = state;
    switch (state) {
    case PLATFORM_LOWERING:
        BUILDABIKE_PlaySound("down");
        if (platforms[platform].hasBike)
            BUILDABIKE_PlaySound(buildabike_CheckBike(platform, 0) ? "correct" : "wrong");
        break;
    case PLATFORM_RAISING:
        BUILDABIKE_PlaySound("up");
        break;
    }
}

void BUILDABIKE_PlaySound(char *name)
{
    Anim sound = {"", 1, 0, 0, 0};

    strcpy(sound.name, name);
    SCENE_PlayAnimClone(&sound);
}

static void buildabike_UpdatePlatform(int index, float elapsed)
{
    Platform *platform = &platforms[index];

    if (platform->state == PLATFORM_UP) {
        platform->timeLeft -= elapsed;
        if (platform->timeLeft <= 0.0f) {
            buildabike_SetPosition(index, -platform->timeLeft);
            buildabike_SetState(index, PLATFORM_LOWERING);
            platform->timeLeft = 0.0f;
        }
    } else if (platform->state == PLATFORM_RAISING) {
        platform->position -= elapsed / platformTime;
        if (platform->position <= 0.0f) {
            platform->timeLeft = buildabike_GetWorkTime() + platformTime * platform->position;
            platform->state = PLATFORM_UP;
            platform->position = 0.0f;
        }
        buildabike_SetPosition(index, platform->position);
    } else if (platform->state == PLATFORM_DOWN) {
        buildabike_SetState(index, PLATFORM_RAISING);
        buildabike_SetPosition(index, 1.0f);
    } else if (platform->state == PLATFORM_LOWERING) {
        platform->position += elapsed / platformTime;
        if (platform->position >= 1.0f) {
            if (platform->hasBike) {
                buildabike_CheckBike(index, 1);
                buildabike_RemoveBike(index);
                if (energy <= 0) {
                    buildabike_EndGame();
                    return;
                }
                platform->hasBike = 0;
                level++;
            } else if (platform->waiting) {
                buildabike_SpawnBike(index);
                platform->hasBike = 1;
                platform->waiting = 0;
            }
            platform->state = PLATFORM_DOWN;
        }
        buildabike_SetPosition(index, platform->position);
    }
}

static float buildabike_GetWorkTime(void)
{
    float time = (4.0f / (level * 2 + 10) + 0.6f) * workTimeScale;
    float step = time;
    int i;

    for (i = 1; i < buildabike_CountPlatforms(); i++) {
        double next = step * 0.4;

        step = (float)next;
        time += (Unrounded)next;
    }
    return time;
}

static int buildabike_CountPlatforms(void)
{
    int count = 0;
    int i;

    for (i = 0; i < PLATFORMS; i++) {
        if (platformLevels[i] <= level)
            count++;
    }
    return count;
}

static void buildabike_SpawnBike(int platform)
{
    int value = level / 3 - buildabike_Random(3) + 1;
    int broken;
    int first;
    int slot;

    if (value > 0) {
        if (value > MAX_PARTS_BROKEN)
            broken = MAX_PARTS_BROKEN;
        else
            broken = value;
    } else {
        broken = 1;
    }
    first = buildabike_Random(PART_SLOTS);
    slot = first;
    do {
        Anim *part = &parts[platform][slot];
        int kind = buildabike_GetKind(slot);

        if (SCENE_IsAdded(part))
            SCENE_RemoveAnim(part);
        buildabike_SetPart(platform, slot, broken-- > 0 ? brokenNames[kind] : fixedNames[kind]);
        if (broken >= 0)
            platforms[platform].broken |= partBits[slot];
        else
            platforms[platform].broken &= ~partBits[slot];
        if (++slot == PART_SLOTS)
            slot = 0;
    } while (slot != first);
}

static void buildabike_RemoveBike(int platform)
{
    int i;

    for (i = 0; i < PART_SLOTS; i++) {
        if (SCENE_IsAdded(&parts[platform][i]))
            SCENE_RemoveAnim(&parts[platform][i]);
    }
}

static void buildabike_SetPart(int platform, int slot, char *name)
{
    int kind = buildabike_FindKind(name);
    Anim *part = &parts[platform][slot];
    char *image;

    if (SCENE_IsAdded(part))
        SCENE_RemoveAnim(part);
    strcpy(part->name, name);
    if (buildabike_IsBroken(part->name)) {
        part->defaultX = bikeRects[platform].left + brokenRects[kind].left;
        part->defaultY = bikeRects[platform].top + brokenRects[kind].top;
    } else {
        part->defaultX = bikeRects[platform].left + fixedRects[kind].left;
        part->defaultY = bikeRects[platform].top + fixedRects[kind].top;
    }
    SCENE_AddAnim(part, -1, -1, partZ[slot]);
    image = buildabike_IsBroken(part->name) ? brokenHitImages[kind] : fixedHitImages[kind];
    if (image)
        SCENE_SetAnimHotspot(part, HOTSPOT_BITMAP, platformHotspots[platform] + slot - 1,
            PATH_Format("%s/buildabike/bitmap/%s.bmp", PATH_resources, image));
    else
        SCENE_SetAnimHotspot(part, HOTSPOT_RECT, 0, NULL);
}

static void buildabike_MoveBike(int platform)
{
    int i;

    for (i = 0; i < PART_SLOTS; i++) {
        Anim *part = &parts[platform][i];

        if (SCENE_IsAdded(part))
            SCENE_MoveAnim(part, part->x,
                platforms[platform].anim.y - platforms[platform].anim.defaultY + part->defaultY);
    }
}

static int buildabike_CheckBike(int platform, int award)
{
    int gained = 0;
    int lost = 0;
    int i;

    for (i = 0; i < PART_SLOTS; i++) {
        Anim *part = &parts[platform][i];

        if (!buildabike_IsBroken(part->name) && SCENE_IsAdded(part)) {
            if (platforms[platform].broken & partBits[i])
                gained += partPoints[i];
        } else {
            lost -= partEnergy[i];
        }
    }
    if (award) {
        score += gained;
        energy += lost;
    }
    return lost >= 0;
}

static int buildabike_IsBroken(char *name)
{
    return strstr(name, "broken_") != NULL;
}

static void buildabike_UpdateBelt(float elapsed)
{
    int moving = 0;
    int i;

    for (i = 0; i < BELT_ITEMS; i++) {
        BeltItem *item = &belt[i];

        item->position += elapsed / beltTime;
        if (item->position > 1.0f) {
            Anim *next = buildabike_TakeLineItem();

            if (SCENE_IsAdded(&item->anim))
                SCENE_RemoveAnim(&item->anim);
            item->position = (float)fmod(item->position, 1.0);
            belt[i].round++;
            if (next) {
                int kind = buildabike_FindKind(next->name);

                strcpy(item->anim.name, lineNames[kind]);
                SCENE_AddAnim(&item->anim, -1, -1, item->anim.defaultZ);
                SCENE_SetAnimHotspot(&item->anim, HOTSPOT_RECT, hitSizes[kind], NULL);
                SCENE_StartAnim(&item->anim);
            }
        }
        if (SCENE_IsAdded(&item->anim)) {
            SCENE_MoveAnim(&item->anim, (int)((beltRight - beltLeft) * item->position) + beltLeft, beltTop);
            moving = 1;
        }
    }
    if (!moving && SCENE_IsAdded(&drag))
        moving = drag.hotspot > HOTSPOT_BELT && drag.hotspot < HOTSPOT_BELT_END;
    if (moving) {
        if (!SCENE_IsPlaying(&leftCogwheel))
            SCENE_StartAnim(&leftCogwheel);
        if (!SCENE_IsPlaying(&rightCogwheel))
            SCENE_StartAnim(&rightCogwheel);
        if (!SCENE_IsPlaying(&string))
            SCENE_PlayAnim(&string);
    } else {
        if (SCENE_IsPlaying(&leftCogwheel))
            SCENE_StopAnim(&leftCogwheel);
        if (SCENE_IsPlaying(&rightCogwheel))
            SCENE_StopAnim(&rightCogwheel);
        if (SCENE_IsPlaying(&string))
            SCENE_RemoveAnim(&string);
    }
}

static void buildabike_UpdateLine(float elapsed)
{
    int moving = 0;
    int i;

    for (i = 0; i < LINE_ITEMS; i++) {
        if (line[i].used && line[i].delay > 0.0f) {
            moving = 1;
            line[i].delay -= elapsed;
        }
    }
    if (moving) {
        if (!SCENE_IsPlaying(&wheel))
            SCENE_StartAnim(&wheel);
        if (!SCENE_IsPlaying(&machine))
            SCENE_PlayAnim(&machine);
    } else {
        if (SCENE_IsPlaying(&wheel))
            SCENE_StopAnim(&wheel);
        if (SCENE_IsPlaying(&machine))
            SCENE_RemoveAnim(&machine);
    }
}

static Anim *buildabike_TakeLineItem(void)
{
    int i = nextLineItem;

    do {
        if (--i < 0)
            i = LINE_ITEMS - 1;
        if (line[i].used == 1 && line[i].delay <= 0.0f) {
            line[i].used = 0;
            return &line[i].anim;
        }
    } while (i != nextLineItem);
    return NULL;
}

static void buildabike_EndGame(void)
{
    unsigned int elapsed = EVENT_GetTime() - startTime;
    int minutes = elapsed / 60000;
    int seconds = elapsed / 1000 % SECONDS_PER_MINUTE;
    char message[256];
    int i;

    GAME_SetInProgress(0);
    playing = 0;
    buildabike_DrawScore((float)score / scoreRate);
    buildabike_DrawEnergy((float)(ENERGY_PENALTY_DIVISOR - energy) / energyRate);
    SCENE_StopAnim(&leftCogwheel);
    SCENE_StopAnim(&rightCogwheel);
    SCENE_StopAnim(&lever);
    SCENE_StopAnim(&wheel);
    if (SCENE_IsAdded(&drag))
        SCENE_RemoveAnim(&drag);
    sprintf(message, LANGUAGE_GetText("buildabike:ENDMESSAGE"), minutes, seconds, score);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), message, MSGDLG_OK);
    HISCORE_SubmitScore(NULL, score, (int *)limits, NULL);
    if (!TOURNAMENT_IsActive()) {
        for (i = 0; i < BELT_ITEMS; i++) {
            if (SCENE_IsAdded(&belt[i].anim))
                SCENE_RemoveAnim(&belt[i].anim);
        }
        for (i = 0; i < LINE_ITEMS; i++)
            line[i].used = 0;
        for (i = 0; i < PART_KINDS; i++) {
            buildabike_SetShelfCount(i, 0);
            LABEL_Clear(&countLabels[i]);
        }
        for (i = 0; i < PLATFORMS; i++) {
            buildabike_RemoveBike(i);
            buildabike_SetPosition(i, 0.0f);
            LABEL_Clear(&timeLabels[i]);
            LABEL_Invalidate(&timeLabels[i]);
        }
        score = 0;
        LABEL_Clear(&scoreLabel);
        LABEL_Invalidate(&scoreLabel);
        SCENE_AddAnim(&start, -1, -1, 22);
    }
}

static void buildabike_SetShelfCount(int kind, int count)
{
    Anim *item = &shelf[kind];
    char text[4];

    if (count <= MAX_SHELF_COUNT)
        count = MAX(0, count);
    else
        count = MAX_SHELF_COUNT;
    shelfCounts[kind] = count;
    _itoa(count, text, 10);
    LABEL_Print(&countLabels[kind], &counterFont, text, ALIGN_RIGHT_MIDDLE);
    if (count > 0) {
        if (!SCENE_IsAdded(item)) {
            SCENE_AddAnim(item, -1, -1, shelfZ[kind]);
            SCENE_SetAnimHotspot(item, HOTSPOT_RECT, 0, NULL);
        }
    } else if (count == 0) {
        if (SCENE_IsAdded(item))
            SCENE_RemoveAnim(item);
    }
}

static int buildabike_GetKind(int slot)
{
    switch (slot) {
    case SLOT_FRAME:
        return buildabike_Random(2) ? BLUE_FRAME : RED_FRAME;
    case SLOT_FRONT_WHEEL:
        return FRONT_WHEEL;
    case SLOT_HANDLEBAR:
        return HANDLEBAR;
    case SLOT_PEDALS:
        return PEDALS;
    case SLOT_REAR_WHEEL:
        return REAR_WHEEL;
    case SLOT_SEAT:
        return buildabike_Random(2) ? BLACK_SEAT : BROWN_SEAT;
    case SLOT_BOTTLE:
        return BOTTLE;
    case SLOT_HEADLIGHT:
        return HEADLIGHT;
    case SLOT_RACK:
        return RACK;
    }
    return -1;
}

static int buildabike_FindKind(char *name)
{
    int i;

    for (i = 0; i < PART_KINDS; i++) {
        if (!strcmp(name, brokenNames[i]) || !strcmp(name, fixedNames[i]) || !strcmp(name, wallNames[i])
            || !strcmp(name, lineNames[i]))
            return i;
    }
    return -1;
}

static int buildabike_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        buildabike_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        buildabike_End();
        break;
    case EVENT_MOUSE_DOWN:
        buildabike_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DROP:
        buildabike_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        break;
    case EVENT_TICK:
        buildabike_Update();
        break;
    case EVENT_BUTTON_CLICK:
        buildabike_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void buildabike_Begin(intptr_t data)
{
    MUSIC_Play("subgame8", 1);
    CHEAT_Add("MAJKA", buildabike_FillShelf, NULL, 1);
    BUTTON_Init();
    BUTTON_SetZ(20);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    lineTime = 0;
    if (!GAME_isOriginal)
        SCENE_AddAnim(&points, -1, -1, 5);
    BITFONT_Load(&counterFont, "Counter");
    counterFont.spacing.x = 1;
    buildabike_CreateTimeLabels();
    buildabike_CreateEnergyBar();
    buildabike_CreateCountLabels();
    buildabike_InitShelf();
    buildabike_InitPlatforms();
    buildabike_InitParts();
    buildabike_InitBelt();
    buildabike_InitLine();
    lineTime = LINE_TIME;
    SCENE_AddAnim(&leftCogwheel, -1, -1, 0);
    SCENE_AddAnim(&rightCogwheel, -1, -1, 0);
    SCENE_AddAnim(&wheel, -1, -1, 0);
    SCENE_AddAnim(&lever, -1, -1, 0);
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        buildabike_StartGame();
    } else {
        SCENE_AddAnim(&start, -1, -1, 22);
    }
}

static void buildabike_CreateTimeLabels(void)
{
    int i;

    for (i = 0; i < PLATFORMS; i++)
        LABEL_CreateInRect(&timeLabels[i], (Rect *)&timeRects[i], 19);
}

static void buildabike_CreateEnergyBar(void)
{
    energyBar = PROGRESS_Create(energyRect.left, energyRect.top, 5, "energy", 0.0f, 0);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, 5);
}

static void buildabike_CreateCountLabels(void)
{
    int i;

    for (i = 0; i < PART_KINDS; i++)
        LABEL_CreateInRect(&countLabels[i], (Rect *)&countRects[i], 18);
    buildabike_CreateTimeLabels();
}

static void buildabike_InitShelf(void)
{
    int i;

    for (i = 0; i < PART_KINDS; i++) {
        Anim *item = &shelf[i];

        strcpy(item->name, wallNames[i]);
        item->animated = 0;
        item->visible = 1;
        item->transparent = 1;
        item->flags = 0;
        item->hotspot = HOTSPOT_SHELF + i;
        item->defaultX = shelfRects[i].left;
        item->defaultY = shelfRects[i].top;
        item->defaultZ = shelfZ[i];
    }
}

static void buildabike_InitPlatforms(void)
{
    int i;

    for (i = 0; i < PLATFORMS; i++) {
        Anim *anim = &platforms[i].anim;

        anim->animated = 0;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 0;
        anim->hotspot = 0;
        anim->defaultX = platformRects[i].left;
        anim->defaultY = platformRects[i].top;
        anim->defaultZ = 0;
        strcpy(anim->name, platformNames[i]);
        SCENE_AddAnim(anim, -1, -1, 0);
    }
    SCENE_AddAnim(&platformCover, -1, -1, 17);
}

static void buildabike_InitParts(void)
{
    int i, j;

    for (i = 0; i < PLATFORMS; i++) {
        for (j = 0; j < PART_SLOTS; j++) {
            Anim *part = &parts[i][j];

            part->animated = 0;
            part->visible = 1;
            part->transparent = 1;
            part->flags = 0;
            part->hotspot = platformHotspots[i] + j;
            part->defaultX = bikeRects[i].left;
            part->defaultY = bikeRects[i].top;
            part->defaultZ = partZ[j];
            strcpy(part->name, UNUSED_NAME);
        }
    }
}

static void buildabike_InitBelt(void)
{
    int i;

    for (i = 0; i < BELT_ITEMS; i++) {
        Anim *anim = &belt[i].anim;

        anim->animated = 1;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 1;
        anim->hotspot = HOTSPOT_BELT + i;
        anim->defaultZ = 6 + i;
    }
}

static void buildabike_InitLine(void)
{
    int i;

    for (i = 0; i < LINE_ITEMS; i++) {
        Anim *anim = &line[i].anim;

        anim->animated = 0;
        anim->visible = 0;
        anim->transparent = 0;
        anim->flags = 0;
        anim->hotspot = 0;
        anim->defaultX = 0;
        anim->defaultY = 0;
        anim->defaultZ = 0;
    }
}

static void buildabike_StartGame(void)
{
    int difficulty = 1;

    GAME_SetInProgress(1);
    if (TOURNAMENT_IsActive())
        TOURNAMENT_GetPlayer(NULL, &difficulty);
    playing = 1;
    level = difficulties[difficulty].level;
    lastTime = EVENT_GetTime();
    startTime = lastTime;
    score = 0;
    buildabike_DrawScore(0.0f / scoreRate);
    maxEnergy = difficulties[difficulty].energy;
    energy = maxEnergy;
    buildabike_ResetEnergyBar(0);
    buildabike_ResetPlatforms();
    buildabike_ResetShelf();
    buildabike_ResetParts();
    buildabike_ResetBelt();
    buildabike_ResetLine();
}

static void buildabike_ResetEnergyBar(int value)
{
    int saved = energy;

    energy = value;
    buildabike_DrawEnergy((float)abs(value - energy) / energyRate);
    energy = saved;
}

static void buildabike_ResetShelf(void)
{
    int i;

    for (i = 0; i < PART_KINDS; i++)
        buildabike_SetShelfCount(i, SHELF_START_COUNT);
}

static void buildabike_ResetPlatforms(void)
{
    int i;

    for (i = 0; i < PLATFORMS; i++) {
        platforms[i].hasBike = 0;
        platforms[i].waiting = 0;
        platforms[i].state = PLATFORM_UP;
        platforms[i].bike = 0;
        buildabike_SetPosition(i, 0.0f);
    }
}

static void buildabike_ResetParts(void)
{
    int i, j;

    for (i = 0; i < PLATFORMS; i++) {
        for (j = 0; j < PART_SLOTS; j++) {
            Anim *part = &parts[i][j];

            if (SCENE_IsAdded(part))
                SCENE_RemoveAnim(part);
            strcpy(part->name, UNUSED_NAME);
        }
    }
}

static void buildabike_ResetBelt(void)
{
    int i;

    for (i = 0; i < BELT_ITEMS; i++) {
        BeltItem *item = &belt[i];

        if (SCENE_IsAdded(&item->anim))
            SCENE_RemoveAnim(&item->anim);
        strcpy(item->anim.name, UNUSED_NAME);
        belt[i].position = i * ((float)(1.0f / BELT_ITEMS));
        belt[i].round = 0;
    }
}

static void buildabike_ResetLine(void)
{
    int i;

    for (i = 0; i < LINE_ITEMS; i++) {
        line[i].delay = 0.0f;
        line[i].used = 0;
        strcpy(line[i].anim.name, UNUSED_NAME);
    }
    nextLineItem = 0;
}

static void buildabike_FillShelf(void)
{
    int i;

    for (i = 0; i < PART_KINDS; i++)
        buildabike_SetShelfCount(i, MAX_SHELF_COUNT);
}

static void buildabike_End(void)
{
    int i;

    playing = 0;
    buildabike_DestroyEnergyBar();
    LABEL_Destroy(&scoreLabel);
    for (i = 0; i < PLATFORMS; i++)
        LABEL_Destroy(&timeLabels[i]);
    for (i = 0; i < PART_KINDS; i++)
        LABEL_Destroy(&countLabels[i]);
    DRAW_DestroyFont(&counterFont);
    CHEAT_Remove("MAJKA");
}

static void buildabike_DestroyEnergyBar(void)
{
    if (energyBar) {
        PROGRESS_Destroy(energyBar);
        energyBar = NULL;
    }
}

static void buildabike_MouseDown(int hotspot, int x, int y)
{
    if (playing) {
        buildabike_PickUp(hotspot, x, y);
    } else if (hotspot == HOTSPOT_START) {
        if (SCENE_IsAdded(&start))
            SCENE_RemoveAnim(&start);
        buildabike_StartGame();
    }
}

static void buildabike_PickUp(int hotspot, int x, int y)
{
    if (SCENE_IsAdded(&drag))
        SCENE_RemoveAnim(&drag);
    if (hotspot >= HOTSPOT_PART && hotspot < HOTSPOT_PART_END) {
        buildabike_TakeFromBike(hotspot, x, y);
    } else if (hotspot >= HOTSPOT_BELT && hotspot < HOTSPOT_BELT_END) {
        buildabike_TakeFromBelt(hotspot, x, y);
    } else if (hotspot >= HOTSPOT_SHELF && hotspot <= PART_KINDS) {
        buildabike_TakeFromShelf(hotspot, x, y);
    } else {
        return;
    }
    BUILDABIKE_PlaySound("click");
}

static void buildabike_TakeFromBike(int hotspot, int x, int y)
{
    int platform = (hotspot - HOTSPOT_PART) / PART_SLOTS;
    int slot = (hotspot - HOTSPOT_PART) % PART_SLOTS;
    Anim *part = &parts[platform][slot];

    if (SCENE_IsAdded(part) && platforms[platform].hasBike && platforms[platform].state == PLATFORM_UP) {
        SCENE_RemoveAnim(part);
        drag.hotspot = hotspot;
        strcpy(drag.name, part->name);
        SCENE_AddAnim(&drag, x, y, 21);
        SCENE_CenterAnim(&drag, x, y);
        EVENT_BeginDrag(&drag, platforms[platform].bike);
    }
}

static void buildabike_TakeFromBelt(int hotspot, int x, int y)
{
    Anim *item = &belt[hotspot - HOTSPOT_BELT].anim;
    int kind = buildabike_FindKind(item->name);

    if (SCENE_IsAdded(item)) {
        SCENE_RemoveAnim(item);
        drag.hotspot = hotspot;
        strcpy(drag.name, wallNames[kind]);
        SCENE_AddAnim(&drag, x, y, 21);
        SCENE_CenterAnim(&drag, x, y);
        EVENT_BeginDrag(&drag, belt[hotspot - HOTSPOT_BELT].round);
    }
}

static void buildabike_TakeFromShelf(int hotspot, int x, int y)
{
    int kind = hotspot - HOTSPOT_SHELF;

    if (shelfCounts[kind]) {
        buildabike_SetShelfCount(kind, shelfCounts[kind] - 1);
        drag.hotspot = hotspot;
        strcpy(drag.name, wallNames[kind]);
        SCENE_AddAnim(&drag, x, y, 21);
        SCENE_CenterAnim(&drag, x, y);
        EVENT_BeginDrag(&drag, 0);
    }
}

static void buildabike_Drop(int hotspot, int x, int y, intptr_t data, intptr_t dragData)
{
    if (playing)
        buildabike_DropItem(hotspot, x, y, data, dragData);
}

static void buildabike_DropItem(int hotspot, int x, int y, intptr_t data, intptr_t dragData)
{
    if (SCENE_IsAdded(&drag)) {
        int dropped = 0;

        if ((hotspot >= HOTSPOT_PLATFORM && hotspot <= HOTSPOT_PLATFORM + PLATFORMS - 1)
            || (hotspot >= HOTSPOT_PART && hotspot < HOTSPOT_PART_END))
            dropped = buildabike_DropOnBike(hotspot, x, y, data, dragData);
        else if (hotspot == HOTSPOT_MACHINE)
            dropped = buildabike_DropOnMachine(hotspot, x, y, data, dragData);
        else if (hotspot >= HOTSPOT_SHELF && hotspot <= PART_KINDS)
            dropped = buildabike_DropOnShelf(hotspot, x, y, data, dragData);
        if (!dropped) {
            if (drag.hotspot >= HOTSPOT_PART && drag.hotspot < HOTSPOT_PART_END)
                buildabike_ReturnToBike(hotspot, x, y, data, dragData);
            else if (drag.hotspot >= HOTSPOT_BELT && drag.hotspot < HOTSPOT_BELT_END)
                buildabike_ReturnToBelt(hotspot, x, y, data, dragData);
            else if (drag.hotspot >= HOTSPOT_SHELF && drag.hotspot <= PART_KINDS)
                buildabike_ReturnToShelf(hotspot, x, y, data, dragData);
            BUILDABIKE_PlaySound("drop2");
        } else {
            BUILDABIKE_PlaySound("drop1");
        }
    }
}

static int buildabike_DropOnBike(int hotspot, int x, int y, intptr_t data, intptr_t dragData)
{
    int kind = buildabike_FindKind(drag.name);
    int slot = buildabike_GetSlot(kind);
    int index;
    int i;

    if (hotspot >= HOTSPOT_PLATFORM && hotspot <= HOTSPOT_PLATFORM + PLATFORMS - 1)
        index = hotspot - HOTSPOT_PLATFORM;
    else
        index = UTILS_Divide(hotspot - HOTSPOT_PART, PART_SLOTS);
    if (platforms[index].hasBike && platforms[index].state == PLATFORM_UP && !SCENE_IsAdded(&parts[index][slot])) {
        if (SCENE_IsAdded(&drag))
            SCENE_RemoveAnim(&drag);
        buildabike_SetPart(index, slot, buildabike_IsBroken(drag.name) ? brokenNames[kind] : fixedNames[kind]);
        for (i = 0; i < PART_SLOTS; i++) {
            if (buildabike_IsBroken(parts[index][i].name))
                return 1;
        }
        score += (int)(platforms[index].timeLeft * TIME_BONUS);
        buildabike_SetState(index, PLATFORM_LOWERING);
        return 1;
    }
    return 0;
}

static int buildabike_GetSlot(int kind)
{
    switch (kind) {
    case BLACK_SEAT:
    case BROWN_SEAT:
        return SLOT_SEAT;
    case BOTTLE:
        return SLOT_BOTTLE;
    case FRONT_WHEEL:
        return SLOT_FRONT_WHEEL;
    case HANDLEBAR:
        return SLOT_HANDLEBAR;
    case HEADLIGHT:
        return SLOT_HEADLIGHT;
    case PEDALS:
        return SLOT_PEDALS;
    case RACK:
        return SLOT_RACK;
    case REAR_WHEEL:
        return SLOT_REAR_WHEEL;
    case BLUE_FRAME:
    case RED_FRAME:
        return SLOT_FRAME;
    }
    return -1;
}

static int buildabike_DropOnMachine(int hotspot, int x, int y, intptr_t data, intptr_t dragData)
{
    buildabike_FindKind(drag.name);
    if (!buildabike_AddLineItem(drag.name))
        return 0;
    if (SCENE_IsAdded(&drag))
        SCENE_RemoveAnim(&drag);
    SCENE_StartAnim(&lever);
    return 1;
}

static int buildabike_AddLineItem(char *name)
{
    int i = nextLineItem;
    int kind;

    while (line[i].used) {
        if (++i == LINE_ITEMS)
            i = 0;
        if (i == nextLineItem)
            return 0;
    }
    kind = buildabike_FindKind(name);
    strcpy(line[i].anim.name, wallNames[kind]);
    line[i].used = 1;
    line[i].delay = (float)lineTime;
    nextLineItem = (nextLineItem + 1) % LINE_ITEMS;
    return 1;
}

static int buildabike_DropOnShelf(int hotspot, int x, int y, intptr_t data, intptr_t dragData)
{
    int wanted = hotspot - HOTSPOT_SHELF;
    int kind = buildabike_FindKind(drag.name);

    if (buildabike_IsBroken(drag.name))
        return 0;
    if (wanted != kind)
        return 0;
    if (SCENE_IsAdded(&drag))
        SCENE_RemoveAnim(&drag);
    buildabike_SetShelfCount(wanted, shelfCounts[wanted] + 1);
    return 1;
}

static void buildabike_ReturnToBike(int hotspot, int x, int y, intptr_t data, intptr_t dragData)
{
    int index = (drag.hotspot - HOTSPOT_PART) / PART_SLOTS;
    int slot = (drag.hotspot - HOTSPOT_PART) % PART_SLOTS;
    Anim *part = &parts[index][slot];

    if (SCENE_IsAdded(&drag) && !SCENE_IsAdded(part)) {
        SCENE_RemoveAnim(&drag);
        if (platforms[index].hasBike && platforms[index].state == PLATFORM_UP && platforms[index].bike == dragData)
            buildabike_SetPart(index, slot, part->name);
    }
}

static void buildabike_ReturnToBelt(int hotspot, int x, int y, intptr_t data, intptr_t dragData)
{
    int index = drag.hotspot - HOTSPOT_BELT;
    Anim *item = &belt[index].anim;

    if (SCENE_IsAdded(&drag)) {
        SCENE_RemoveAnim(&drag);
        if (belt[index].round == dragData) {
            SCENE_PlayAnim(item);
            SCENE_SetAnimHotspot(item, HOTSPOT_RECT, 0, NULL);
        }
    }
}

static void buildabike_ReturnToShelf(int hotspot, int x, int y, intptr_t data, intptr_t dragData)
{
    int kind = drag.hotspot - HOTSPOT_SHELF;

    if (SCENE_IsAdded(&drag)) {
        SCENE_RemoveAnim(&drag);
        buildabike_SetShelfCount(kind, shelfCounts[kind] + 1);
    }
}

static void buildabike_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_HELP:
        HELP_Show();
        break;
    }
}
