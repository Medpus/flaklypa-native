#include "games/butterfly.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/debug.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define BUTTON_HELP 2
#define BUTTON_EXIT 3
#define BUTTON_ALBUM 4
#define SPECIES 15
#define PEST_SPECIES 2
#define SWARM_SIZE 30
#define MODE_CALM 0
#define MODE_SCARED 1
#define MODES 2
#define BUTTERFLY 0
#define PEST 1
#define LEVEL_COUNT 11
#define LEVELS_PER_PLAYER_LEVEL 3
#define BUTTERFLY_SIZE 32
#define CATCHER_OFFSET 35
#define CATCH_RADIUS 35
#define SCARE_RADIUS 150
#define FULL_TURN 360
#define OCTANT 45
#define QUADRANT 90
#define EAST 2
#define SOUTH 4
#define WEST 6
#define NORTH 0
#define DEGREES_TO_RADIANS 0.017453292f
#define BUTTERFLY_INTERVAL 550
#define PEST_INTERVAL 900
#define SLOWEST_LEVEL 10
#define PAUSE_CHANCE 4
#define LEVEL_BONUS 100
#define LEVEL_PICTURES 4
#define COMMON_ICON_X 77
#define COMMON_ICON_WIDTH 52
#define RARE_ICON_X 581
#define RARE_ICON_WIDTH 61
#define ICON_Y 6
#define ICON_Z 110
#define TIMER_X 728
#define TIMER_Y 425
#define TIMER_HEIGHT 322.0f
#define BORDER_Z 100

enum {
    CLASS_COMMON,
    CLASS_UNCOMMON,
    CLASS_RARE
};

typedef struct {
    int delayMin;
    int delayMax;
    int speedMin;
    int speedMax;
    int turnMin;
    int turnMax;
} Movement;

typedef struct {
    int rarity;
    char *name;
    int points;
    int weight;
    Movement movement[MODES];
} Species;

typedef struct {
    int time;
    int target;
    float speed;
} Level;

typedef struct {
    int active;
    int kind;
    int species;
    int stopped;
    int mode;
    int nextTurn;
    float x;
    float y;
    int angle;
    float directionX;
    float directionY;
    int speed;
    Anim anim;
} Butterfly;

typedef struct {
    int points;
    int score;
    int level;
    int levelStart;
} Game;

static int butterfly_HandleEvent(Event *event);
static void butterfly_Begin(intptr_t data);
static void butterfly_InitIcons(void);
static void butterfly_InitButterflies(void);
static void butterfly_Init(Butterfly *butterfly);
static void butterfly_InitPests(void);
static void butterfly_Start(void);
static void butterfly_ShowCatcher(int show);
static void butterfly_End(void);
static void butterfly_MouseDown(int hotspot, int x, int y);
static void butterfly_Catch(int x, int y);
static int butterfly_IsNear(Butterfly *butterfly, int x, int y, int radius);
static int butterfly_GetDistance(int x, int y, int otherX, int otherY);
static void butterfly_GetCenter(Butterfly *butterfly, int *x, int *y);
static void butterfly_SetMode(Butterfly *butterfly, int mode);
static void butterfly_Turn(Butterfly *butterfly);
static void butterfly_SetAngle(Butterfly *butterfly, int angle);
static int butterfly_GetAngle(int direction);
static int butterfly_GetQuadrant(int angle);
static int butterfly_GetOctant(int angle);
static void butterfly_GetVector(int angle, float *x, float *y);
static void butterfly_SetAnimName(char *name, char *species, int angle);
static int butterfly_WantsToStop(Butterfly *butterfly);
static void butterfly_SetStopped(Butterfly *butterfly, int stopped);
static void butterfly_Remove(Butterfly *butterfly);
static void butterfly_UpdateIcons(void);
static int butterfly_GetSpeciesInFlight(int *list);
static int butterfly_IsInList(const int *list, int count, int value);
static void butterfly_Sort(int *list, int count);
static int butterfly_Compare(const void *first, const void *second);
static void butterfly_SetIconName(char *name, int species);
static void butterfly_RemoveIcons(void);
static void butterfly_ShowScore(void);
static void butterfly_NextLevel(void);
static void butterfly_SetLevel(int level);
static void butterfly_StartTimer(void);
static void butterfly_AddPoints(Butterfly *butterfly);
static void butterfly_ButtonClick(int hotspot, int x, int y);
static void butterfly_MouseMove(int hotspot, int x, int y);
static void butterfly_Tick(void);
static void butterfly_Update(void);
static int butterfly_IsButterflyTurn(void);
static void butterfly_AddButterfly(void);
static void butterfly_Launch(Butterfly *butterfly, int species);
static void butterfly_PickStart(float *x, float *y, int *angle);
static int butterfly_PickSpecies(void);
static int butterfly_GetTotalWeight(const Species *table, int count);
static int butterfly_FindByWeight(const Species *table, int count, int weight);
static int butterfly_FindFreeButterfly(void);
static void butterfly_MoveButterflies(int now, int last);
static void butterfly_Move(Butterfly *butterfly, int now, int last);
static void butterfly_GetRect(Butterfly *butterfly, Rect *rect);
static int butterfly_IsClear(const Rect *first, const Rect *second);
static int butterfly_IsTurnTime(Butterfly *butterfly, int now);
static void butterfly_Advance(Butterfly *butterfly, int elapsed);
static int butterfly_IsPestTurn(void);
static void butterfly_AddPest(void);
static int butterfly_PickPest(void);
static int butterfly_FindFreePest(void);
static void butterfly_MovePests(int now, int last);
static void butterfly_EndTimer(void);
static int butterfly_UpdateTimer(int now);
static void butterfly_AnimFinished(Anim *anim);
static void butterfly_StartGame(void);
static void butterfly_GameOver(void);
static void butterfly_RemoveButterflies(void);
static void butterfly_RemovePests(void);
static void butterfly_ScoreSubmitted(int place);

static const Species butterflySpecies[SPECIES] = {
    {0, "largewhite", 4, 10, {{1000, 1500, 100, 150, 0, 25}, {750, 1000, 100, 200, 10, 45}}},
    {0, "smallwhite", 4, 10, {{750, 1000, 150, 200, 10, 45}, {500, 1000, 150, 250, 20, 75}}},
    {0, "redadmiral", 4, 10, {{200, 400, 150, 175, 5, 10}, {500, 500, 160, 200, 5, 10}}},
    {0, "peacock", 4, 10, {{1200, 1400, 120, 130, 30, 45}, {600, 800, 150, 160, 10, 20}}},
    {0, "tortoishell", 4, 10, {{1000, 1200, 180, 210, 20, 40}, {500, 700, 100, 110, 0, 10}}},
    {1, "painted", 6, 7, {{1200, 1400, 160, 180, 40, 55}, {1500, 1700, 190, 200, 45, 60}}},
    {1, "monarch", 8, 7, {{800, 1000, 200, 220, 5, 25}, {350, 500, 200, 230, 30, 45}}},
    {1, "bluemorph", 10, 7, {{250, 400, 200, 220, 20, 40}, {300, 500, 250, 260, 50, 75}}},
    {1, "heliconius", 12, 7, {{200, 1500, 100, 300, 0, 70}, {500, 600, 240, 260, 30, 35}}},
    {1, "leaf", 14, 6, {{800, 1000, 160, 180, 25, 45}, {200, 300, 250, 260, 10, 15}}},
    {1, "owl", 16, 6, {{900, 1300, 150, 175, 30, 35}, {1500, 1750, 230, 250, 40, 45}}},
    {2, "clearwing", 30, 3, {{250, 500, 125, 175, 30, 55}, {1000, 1500, 280, 340, 10, 20}}},
    {2, "largeblue", 40, 3, {{1200, 1600, 180, 300, 0, 30}, {500, 800, 240, 260, 65, 75}}},
    {2, "african", 50, 2, {{1000, 1500, 180, 220, 35, 50}, {2000, 2000, 270, 320, 50, 80}}},
    {2, "queen", 100, 2, {{2000, 2500, 75, 100, 0, 10}, {2500, 3000, 360, 380, 0, 0}}},
};
static const Species pestSpecies[PEST_SPECIES] = {
    {3, "wasp", -10, 50, {{100, 550, 120, 250, 20, 75}, {500, 750, 80, 100, 30, 75}}},
    {3, "bee", -20, 50, {{600, 1200, 75, 100, 10, 35}, {600, 800, 75, 75, 30, 45}}},
};
static const Level levels[LEVEL_COUNT] = {{120000, 250, 0.7f}, {110000, 500, 0.75f}, {100000, 750, 0.8f},
    {90000, 1000, 0.85f}, {95000, 1500, 0.9f}, {110000, 2000, 0.95f}, {125000, 2500, 1.0f}, {140000, 3250, 1.05f},
    {155000, 4000, 1.1f}, {170000, 5000, 1.15f}, {190000, 7500, 1.2f}};
static const int limits[HISCORE_LEVELS] = {1500, 3000, 5000, 7000};
static const Rect flightRect = {24, 88, 702, 532};
static const Rect commonRect = {190, 63, 457, 79};
static const Rect rareRect = {598, 63, 701, 79};
static const Rect scoreRect = {268, 554, 446, 584};
static const Rect levelRect = {616, 545, 666, 577};
static const Rect targetRect = {553, 545, 613, 577};
static const Rect scoreLabelRect = {268, 577, 446, 587};
static const Rect levelTitleRect = {616, 577, 666, 594};
static const Rect targetTitleRect = {553, 577, 613, 594};

static Anim timerStartAnim = {"timerstart", 1, 1, 1, 0, 0, TIMER_X, TIMER_Y};
static Anim timerMoveAnim = {"timermove", 1, 1, 1, 1, 0, TIMER_X, TIMER_Y};
static Anim timerEndAnim = {"timerend", 1, 1, 1, 0, 0, 728, 103};
static Anim catcherAnim = {"catcher", 1, 1, 1};
static Anim borderLeftAnim = {"borderleft", 0, 1, 0, 0, 0, -8, 104};
static Anim borderTopAnim = {"bordertop", 0, 1, 0, 0, 0, 37, 56};
static Anim borderBottomAnim = {"borderbottom", 0, 1, 0, 0, 0, 43, 533};
static Anim borderRightAnim = {"borderright", 0, 1, 0, 0, 0, 703, 110};
static Anim borderTopLeftAnim = {"bordertopleft", 0, 1, 1, 0, 0, -8, 56};
static Anim borderTopRightAnim = {"bordertopright", 0, 1, 1, 0, 0, 690, 56};
static Anim borderBottomLeftAnim = {"borderbottomleft", 0, 1, 1, 0, 0, -8, 516};
static Anim borderBottomRightAnim = {"borderbottomright", 0, 1, 1, 0, 0, 684, 510};
static Anim startAnim = {"startanim", 1, 1, 1, 1, 1, 211, 161};
static Anim catchSound = {"catch", 1};
static Anim missSound = {"miss", 1};
static Anim screamSound = {"scream", 1};
static Anim levelAnim = {" ", 0, 1, 0, 0, 0, 20, 82};

Scene BUTTERFLY_scene = {SCENE_SUBGAME, "butterfly", "pee", "butterfly:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, butterfly_HandleEvent, 0};

static Font smallFont;
static Anim commonLabel;
static Anim levelTitleLabel;
static int lastTime;
static Anim targetTitleLabel;
static Game game;
static int frames;
static Butterfly pests[SWARM_SIZE];
static int caught[SPECIES];
static Anim icons[SPECIES];
static Butterfly butterflies[SWARM_SIZE];
static Anim rareLabel;
static Anim scoreLabel;
static Anim levelLabel;
static Anim targetLabel;
static Font bigFont;

static int butterfly_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        butterfly_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        butterfly_End();
        break;
    case EVENT_MOUSE_DOWN:
        butterfly_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_MOVE:
        butterfly_MouseMove(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        butterfly_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        butterfly_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TICK:
        butterfly_Tick();
        break;
    }
    return 0;
}

static void butterfly_Begin(intptr_t data)
{
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&bigFont, "Amerigo BT_18_");
    LABEL_CreateText(&commonLabel, (Rect *)&commonRect, ICON_Z, &smallFont, LANGUAGE_GetText("butterfly:COMMON"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&rareLabel, (Rect *)&rareRect, ICON_Z, &smallFont, LANGUAGE_GetText("butterfly:RARE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&levelTitleLabel, (Rect *)&levelTitleRect, ICON_Z, &smallFont, LANGUAGE_GetText("butterfly:LEVEL"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&targetTitleLabel, (Rect *)&targetTitleRect, ICON_Z, &smallFont,
        LANGUAGE_GetText("butterfly:NEXTLEVEL"), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, ICON_Z);
    LABEL_CreateInRect(&targetLabel, (Rect *)&targetRect, ICON_Z);
    LABEL_CreateInRect(&levelLabel, (Rect *)&levelRect, ICON_Z);
    butterfly_InitButterflies();
    butterfly_InitPests();
    butterfly_InitIcons();
    BUTTON_Init();
    BUTTON_SetZ(150);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    if (!TOURNAMENT_IsActive()) {
        BUTTON_Create(BUTTON_ALBUM, 24, 541, "album_0", "album_1", "album_0", NULL, NULL, NULL, BUTTON_TRANSPARENT);
    }
    SCENE_AddAnim(&borderLeftAnim, -1, -1, BORDER_Z);
    SCENE_AddAnim(&borderRightAnim, -1, -1, BORDER_Z);
    SCENE_AddAnim(&borderTopAnim, -1, -1, BORDER_Z);
    SCENE_AddAnim(&borderBottomAnim, -1, -1, BORDER_Z);
    SCENE_AddAnim(&borderTopLeftAnim, -1, -1, BORDER_Z);
    SCENE_AddAnim(&borderTopRightAnim, -1, -1, BORDER_Z);
    SCENE_AddAnim(&borderBottomLeftAnim, -1, -1, BORDER_Z);
    SCENE_AddAnim(&borderBottomRightAnim, -1, -1, BORDER_Z);
    SCENE_AddAnim(&timerStartAnim, -1, -1, 0);
    SCENE_AddAnim(&startAnim, -1, -1, 150);
    SCENE_StartAnim(&startAnim);
    MUSIC_Play("subgame5", 0);
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        butterfly_Start();
    }
}

static void butterfly_InitIcons(void)
{
    int i;

    for (i = 0; i < LENGTH(icons); i++) {
        icons[i].animated = 0;
        icons[i].visible = 1;
        icons[i].transparent = 1;
        icons[i].flags = 0;
        icons[i].hotspot = HOTSPOT_NONE;
    }
}

static void butterfly_InitButterflies(void)
{
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        butterflies[i].kind = BUTTERFLY;
        butterfly_Init(&butterflies[i]);
    }
}

static void butterfly_Init(Butterfly *butterfly)
{
    butterfly->active = 0;
    butterfly->anim.animated = 1;
    butterfly->anim.visible = 1;
    butterfly->anim.transparent = 1;
    butterfly->anim.flags = 1;
    butterfly->anim.hotspot = HOTSPOT_NONE;
}

static void butterfly_InitPests(void)
{
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        pests[i].kind = PEST;
        butterfly_Init(&pests[i]);
    }
}

static void butterfly_Start(void)
{
    SCENE_RemoveAnim(&startAnim);
    SCENE_StartAnim(&timerStartAnim);
    butterfly_ShowCatcher(1);
}

static void butterfly_ShowCatcher(int show)
{
    if (show) {
        Point mouse;

        EVENT_GetMousePosition(&mouse.x, &mouse.y);
        MOUSE_SetMode(CURSOR_MODE_OFF);
        SCENE_AddAnim(&catcherAnim, mouse.x - CATCHER_OFFSET, mouse.y - CATCHER_OFFSET, 250);
    } else {
        if (SCENE_IsAdded(&catcherAnim)) {
            SCENE_RemoveAnim(&catcherAnim);
        }
        MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
    }
}

static void butterfly_End(void)
{
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&bigFont);
    LABEL_Destroy(&commonLabel);
    LABEL_Destroy(&rareLabel);
    LABEL_Destroy(&targetTitleLabel);
    LABEL_Destroy(&levelTitleLabel);
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&targetLabel);
    LABEL_Destroy(&levelLabel);
}

static void butterfly_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_CIRCLE:
        butterfly_Start();
        break;
    default:
        if (SCENE_IsAdded(&timerMoveAnim)) {
            butterfly_Catch(x, y);
        }
        break;
    }
}

static void butterfly_Catch(int x, int y)
{
    int caughtCount = 0;
    int missCount = 0;
    int stungCount = 0;
    int i;

    SCENE_StartAnim(&catcherAnim);
    for (i = 0; i < SWARM_SIZE; i++) {
        if (i >= 0 && i < SWARM_SIZE && pests[i].active && butterfly_IsNear(&pests[i], x, y, CATCH_RADIUS)) {
            butterfly_AddPoints(&pests[i]);
            stungCount++;
        }
    }
    if (stungCount > 0) {
        SCENE_PlayAnimClone(&screamSound);
        butterfly_ShowScore();
        return;
    }
    for (i = 0; i < SWARM_SIZE; i++) {
        if (i >= 0 && i < SWARM_SIZE && butterflies[i].active) {
            Butterfly *butterfly = &butterflies[i];

            if (butterfly_IsNear(butterfly, x, y, CATCH_RADIUS)) {
                butterfly_AddPoints(butterfly);
                caught[butterfly->species]++;
                butterfly_Remove(butterfly);
                caughtCount++;
            } else if (butterfly_IsNear(butterfly, x, y, SCARE_RADIUS)) {
                butterfly_SetMode(butterfly, MODE_SCARED);
                missCount++;
            }
        }
    }
    if (caughtCount > 0) {
        SCENE_PlayAnimClone(&catchSound);
        butterfly_ShowScore();
        if (levels[game.level].target < game.points) {
            const Level *level = &levels[game.level];

            game.score += (int)((float)(level->time + game.levelStart - EVENT_GetTime()) / level->time
                * (LEVEL_BONUS * (game.level + 1)));
            butterfly_NextLevel();
        }
    } else if (missCount > 0) {
        SCENE_PlayAnimClone(&missSound);
    }
}

static int butterfly_IsNear(Butterfly *butterfly, int x, int y, int radius)
{
    int centerX;
    int centerY;

    butterfly_GetCenter(butterfly, &centerX, &centerY);
    return radius >= butterfly_GetDistance(x, y, centerX, centerY);
}

static int butterfly_GetDistance(int x, int y, int otherX, int otherY)
{
    float dx = (float)(otherX - x);
    float dy = (float)(otherY - y);

    return (int)(sqrt(dx * dx + dy * dy) + 0.5);
}

static void butterfly_GetCenter(Butterfly *butterfly, int *x, int *y)
{
    *x = (int)butterfly->x + BUTTERFLY_SIZE / 2;
    *y = (int)butterfly->y + BUTTERFLY_SIZE / 2;
}

static void butterfly_SetMode(Butterfly *butterfly, int mode)
{
    const Movement *movement;

    butterfly->mode = mode;
    movement =
        &(butterfly->kind == BUTTERFLY ? &butterflySpecies[butterfly->species] : &pestSpecies[butterfly->species])
             ->movement[mode];
    butterfly->speed = EVENT_RandomRange(movement->speedMin, movement->speedMax);
    butterfly_Turn(butterfly);
}

static void butterfly_Turn(Butterfly *butterfly)
{
    const Species *species =
        butterfly->kind == BUTTERFLY ? &butterflySpecies[butterfly->species] : &pestSpecies[butterfly->species];
    const Movement *movement = &species->movement[butterfly->mode];
    int turn = EVENT_RandomRange(movement->turnMin, movement->turnMax);

    if (!EVENT_Random(2)) {
        turn = -turn;
    }
    butterfly_SetAngle(butterfly, butterfly->angle + turn);
    butterfly_SetStopped(butterfly, butterfly_WantsToStop(butterfly) != 0);
    butterfly->nextTurn = EVENT_RandomRange(movement->delayMin, movement->delayMax) + EVENT_GetTime();
}

static void butterfly_SetAngle(Butterfly *butterfly, int angle)
{
    int direction = butterfly->kind == BUTTERFLY ? butterfly_GetOctant(angle) : butterfly_GetQuadrant(angle);
    int oldDirection =
        butterfly->kind == BUTTERFLY ? butterfly_GetOctant(butterfly->angle) : butterfly_GetQuadrant(butterfly->angle);

    butterfly_GetVector(angle, &butterfly->directionX, &butterfly->directionY);
    butterfly->angle = angle;
    if (oldDirection != direction || !SCENE_IsAdded(&butterfly->anim)) {
        const Species *species;
        int index;

        if (SCENE_IsAdded(&butterfly->anim)) {
            SCENE_RemoveAnim(&butterfly->anim);
        }
        species =
            butterfly->kind == BUTTERFLY ? &butterflySpecies[butterfly->species] : &pestSpecies[butterfly->species];
        butterfly_SetAnimName(butterfly->anim.name, species->name, butterfly_GetAngle(direction));
        index = (butterfly - (butterfly->kind == BUTTERFLY ? butterflies : pests)) / (int)sizeof(Butterfly);
        SCENE_AddAnim(&butterfly->anim, (int)butterfly->x, (int)butterfly->y, (index + !butterfly->kind) ? -100 : 0);
    }
}

static int butterfly_GetAngle(int direction)
{
    return direction * OCTANT;
}

static int butterfly_GetQuadrant(int angle)
{
    if (angle < 0) {
        angle += (unsigned int)(FULL_TURN - 1 - angle) / FULL_TURN * FULL_TURN;
    }
    return (angle + QUADRANT / 2) % FULL_TURN / QUADRANT * 2;
}

static int butterfly_GetOctant(int angle)
{
    if (angle < 0) {
        angle += (unsigned int)(FULL_TURN - 1 - angle) / FULL_TURN * FULL_TURN;
    }
    return (angle + OCTANT / 2) % FULL_TURN / OCTANT;
}

static void butterfly_GetVector(int angle, float *x, float *y)
{
    Unrounded radians = angle * DEGREES_TO_RADIANS;

    *x = (float)sin(radians);
    *y = (float)-cos(radians);
}

static void butterfly_SetAnimName(char *name, char *species, int angle)
{
    sprintf(name, "%s%d", species, angle);
}

static int butterfly_WantsToStop(Butterfly *butterfly)
{
    if (butterfly->kind == BUTTERFLY && butterfly->mode != MODE_SCARED) {
        switch (butterfly_GetQuadrant(butterfly->angle)) {
        case NORTH:
        case EAST:
        case WEST:
            break;
        default:
            return !EVENT_Random(PAUSE_CHANCE);
        }
    }
    return 0;
}

static void butterfly_SetStopped(Butterfly *butterfly, int stopped)
{
    Anim *anim = &butterfly->anim;

    switch (stopped) {
    case 0:
        if (!SCENE_IsPlaying(anim)) {
            SCENE_StartAnim(anim);
        }
        break;
    case 1:
        if (SCENE_IsPlaying(anim)) {
            SCENE_StopAnim(anim);
        }
        break;
    }
    butterfly->stopped = stopped;
}

static void butterfly_Remove(Butterfly *butterfly)
{
    SCENE_RemoveAnim(&butterfly->anim);
    butterfly->active = 0;
    if (butterfly->kind == BUTTERFLY) {
        butterfly_UpdateIcons();
    }
}

static void butterfly_UpdateIcons(void)
{
    int list[SPECIES];
    int count;
    int rareX;
    int commonX;
    int i;
    int x;

    butterfly_RemoveIcons();
    count = butterfly_GetSpeciesInFlight(list);
    butterfly_Sort(list, count);
    commonX = COMMON_ICON_X;
    rareX = RARE_ICON_X;
    for (i = 0; i < count; i++) {
        butterfly_SetIconName(icons[i].name, list[i]);
        switch (butterflySpecies[list[i]].rarity) {
        case CLASS_COMMON:
        case CLASS_UNCOMMON:
            x = commonX;
            commonX += COMMON_ICON_WIDTH;
            break;
        case CLASS_RARE:
            x = rareX;
            rareX += RARE_ICON_WIDTH;
            break;
        default:
            DEBUG_Warning("butterfly::bfly_UpdateIcons: invalid class: %d", butterflySpecies[list[i]].rarity);
            return;
        }
        SCENE_AddAnim(&icons[i], x, ICON_Y, ICON_Z);
    }
}

static int butterfly_GetSpeciesInFlight(int *list)
{
    int count = 0;
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        if (i >= 0 && i < SWARM_SIZE && butterflies[i].active) {
            int species = butterflies[i].species;

            if (!butterfly_IsInList(list, count, species)) {
                list[count++] = species;
            }
        }
    }
    return count;
}

static int butterfly_IsInList(const int *list, int count, int value)
{
    int i;

    for (i = 0; i < count; i++) {
        if (list[i] == value) {
            return 1;
        }
    }
    return 0;
}

static void butterfly_Sort(int *list, int count)
{
    qsort(list, count, sizeof(*list), butterfly_Compare);
}

static int butterfly_Compare(const void *first, const void *second)
{
    return *(const int *)first - *(const int *)second;
}

static void butterfly_SetIconName(char *name, int species)
{
    sprintf(name, "%s", butterflySpecies[species].name);
}

static void butterfly_RemoveIcons(void)
{
    int i;

    for (i = 0; i < LENGTH(icons); i++) {
        if (SCENE_IsAdded(&icons[i])) {
            SCENE_RemoveAnim(&icons[i]);
        }
    }
}

static void butterfly_ShowScore(void)
{
    char text[16];

    sprintf(text, "%d", game.score);
    LABEL_Print(&scoreLabel, &bigFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void butterfly_NextLevel(void)
{
    butterfly_SetLevel(game.level + 1 < LENGTH(levels) ? game.level + 1 : LENGTH(levels) - 1);
}

static void butterfly_SetLevel(int level)
{
    const Level *next;
    char text[16];

    game.points = 0;
    game.level = level;
    if (SCENE_IsAdded(&levelAnim)) {
        SCENE_RemoveAnim(&levelAnim);
    }
    sprintf(levelAnim.name, "level_%d", level % LEVEL_PICTURES);
    SCENE_AddAnim(&levelAnim, -1, -1, -200);
    next = &levels[game.level];
    sprintf(text, "%d", level + 1);
    LABEL_Print(&levelLabel, &bigFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
    sprintf(text, "%d", next->target - game.points + game.score);
    LABEL_Print(&targetLabel, &bigFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
    butterfly_ShowScore();
    butterfly_StartTimer();
}

static void butterfly_StartTimer(void)
{
    if (SCENE_IsAdded(&timerMoveAnim)) {
        SCENE_RemoveAnim(&timerMoveAnim);
    }
    SCENE_AddAnim(&timerMoveAnim, -1, -1, 0);
    SCENE_StartAnim(&timerMoveAnim);
    game.levelStart = EVENT_GetTime();
}

static void butterfly_AddPoints(Butterfly *butterfly)
{
    const Species *species =
        butterfly->kind == BUTTERFLY ? &butterflySpecies[butterfly->species] : &pestSpecies[butterfly->species];

    game.points += species->points;
    game.score += species->points;
}

static void butterfly_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_ALBUM:
        GAME_SetScene("buttercol", 0);
        break;
    }
}

static void butterfly_MouseMove(int hotspot, int x, int y)
{
    if (SCENE_IsAdded(&catcherAnim)) {
        SCENE_MoveAnim(&catcherAnim, x - CATCHER_OFFSET, y - CATCHER_OFFSET);
    }
}

static void butterfly_Tick(void)
{
    if (SCENE_IsAdded(&timerMoveAnim)) {
        butterfly_Update();
    }
}

static void butterfly_Update(void)
{
    int now = EVENT_GetTime();

    if (!butterfly_UpdateTimer(now)) {
        butterfly_EndTimer();
    }
    frames++;
    if (butterfly_IsButterflyTurn()) {
        butterfly_AddButterfly();
    }
    if (butterfly_IsPestTurn()) {
        butterfly_AddPest();
    }
    butterfly_MoveButterflies(now, lastTime);
    butterfly_MovePests(now, lastTime);
    lastTime = now;
}

static int butterfly_IsButterflyTurn(void)
{
    return frames % (BUTTERFLY_INTERVAL / MAX(game.level + 1, SLOWEST_LEVEL)) == 0;
}

static void butterfly_AddButterfly(void)
{
    int index = butterfly_FindFreeButterfly();

    if (index >= 0 && index < SWARM_SIZE) {
        butterfly_Launch(&butterflies[index], butterfly_PickSpecies());
        butterfly_UpdateIcons();
    }
}

static void butterfly_Launch(Butterfly *butterfly, int species)
{
    int angle;

    butterfly->species = species;
    butterfly->active = 1;
    butterfly_PickStart(&butterfly->x, &butterfly->y, &angle);
    butterfly_SetAngle(butterfly, angle);
    butterfly_SetMode(butterfly, MODE_CALM);
    butterfly_SetStopped(butterfly, 0);
}

static void butterfly_PickStart(float *x, float *y, int *angle)
{
    int direction = EVENT_Random(2) ? EAST : WEST;

    *x = (float)(direction == EAST ? flightRect.left - BUTTERFLY_SIZE : flightRect.right);
    *y = (float)EVENT_RandomRange(flightRect.top, flightRect.bottom - BUTTERFLY_SIZE);
    *angle = butterfly_GetAngle(direction);
}

static int butterfly_PickSpecies(void)
{
    return butterfly_FindByWeight(butterflySpecies, SPECIES,
        EVENT_Random(butterfly_GetTotalWeight(butterflySpecies, SPECIES)));
}

static int butterfly_GetTotalWeight(const Species *table, int count)
{
    int total = 0;
    int i;

    for (i = 0; i < count; i++) {
        total += table[i].weight;
    }
    return total;
}

static int butterfly_FindByWeight(const Species *table, int count, int weight)
{
    int total = 0;
    int i;

    for (i = 0; i < count; i++) {
        total += table[i].weight;
        if (weight < total) {
            return i;
        }
    }
    return -1;
}

static int butterfly_FindFreeButterfly(void)
{
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        if (!(i >= 0 && i < SWARM_SIZE && butterflies[i].active)) {
            return i;
        }
    }
    return -1;
}

static void butterfly_MoveButterflies(int now, int last)
{
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        if (i >= 0 && i < SWARM_SIZE && butterflies[i].active) {
            butterfly_Move(&butterflies[i], now, last);
        }
    }
}

static void butterfly_Move(Butterfly *butterfly, int now, int last)
{
    Rect rect;

    if (butterfly_IsTurnTime(butterfly, now)) {
        butterfly_Turn(butterfly);
    }
    butterfly_Advance(butterfly, now - last);
    butterfly_GetRect(butterfly, &rect);
    if (butterfly_IsClear(&rect, &flightRect)) {
        butterfly_Remove(butterfly);
    }
}

static void butterfly_GetRect(Butterfly *butterfly, Rect *rect)
{
    rect->left = (int)butterfly->x;
    rect->top = (int)butterfly->y;
    rect->right = rect->left + BUTTERFLY_SIZE;
    rect->bottom = rect->top + BUTTERFLY_SIZE;
}

static int butterfly_IsClear(const Rect *first, const Rect *second)
{
    return first->bottom < second->top || first->right < second->left || second->bottom < first->top
        || second->right < first->left;
}

static int butterfly_IsTurnTime(Butterfly *butterfly, int now)
{
    return butterfly->nextTurn <= now;
}

static void butterfly_Advance(Butterfly *butterfly, int elapsed)
{
    Unrounded time = elapsed * 0.001f;
    float x;
    Unrounded y;

    time *= levels[game.level].speed;
    x = butterfly->speed * butterfly->directionX * time + butterfly->x;
    butterfly->x = x;
    y = butterfly->speed * butterfly->directionY * time + butterfly->y;
    butterfly->y = (float)y;
    SCENE_MoveAnim(&butterfly->anim, (int)x, (int)y);
}

static int butterfly_IsPestTurn(void)
{
    return frames % (PEST_INTERVAL / MAX(game.level + 1, SLOWEST_LEVEL)) == 0;
}

static void butterfly_AddPest(void)
{
    int index = butterfly_FindFreePest();

    if (index >= 0 && index < SWARM_SIZE) {
        butterfly_Launch(&pests[index], butterfly_PickPest());
    }
}

static int butterfly_PickPest(void)
{
    return EVENT_Random(PEST_SPECIES);
}

static int butterfly_FindFreePest(void)
{
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        if (!(i >= 0 && i < SWARM_SIZE && pests[i].active)) {
            return i;
        }
    }
    return -1;
}

static void butterfly_MovePests(int now, int last)
{
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        if (i >= 0 && i < SWARM_SIZE && pests[i].active) {
            butterfly_Move(&pests[i], now, last);
        }
    }
}

static void butterfly_EndTimer(void)
{
    if (SCENE_IsAdded(&timerMoveAnim)) {
        SCENE_RemoveAnim(&timerMoveAnim);
    }
    SCENE_AddAnim(&timerEndAnim, -1, -1, 0);
    SCENE_StartAnim(&timerEndAnim);
}

static int butterfly_UpdateTimer(int now)
{
    int time;

    now -= game.levelStart;
    time = levels[game.level].time;
    if (time < now) {
        return 0;
    }
    SCENE_MoveAnim(&timerMoveAnim, TIMER_X, TIMER_Y - (int)(TIMER_HEIGHT / time * now));
    return 1;
}

static void butterfly_AnimFinished(Anim *anim)
{
    if (anim == &timerStartAnim) {
        SCENE_RemoveAnim(anim);
        butterfly_StartGame();
    } else if (anim == &timerEndAnim) {
        butterfly_GameOver();
    }
}

static void butterfly_StartGame(void)
{
    int level = 0;

    GAME_SetInProgress(1);
    BUTTON_SetState(BUTTON_ALBUM, BUTTON_DISABLED);
    memset(&game, 0, sizeof(game));
    memset(caught, 0, sizeof(caught));
    frames = 0;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_GetPlayer(NULL, &level);
        level *= LEVELS_PER_PLAYER_LEVEL;
    }
    butterfly_SetLevel(level);
    lastTime = EVENT_GetTime();
}

static void butterfly_GameOver(void)
{
    int value;
    int i;

    GAME_SetInProgress(0);
    BUTTON_SetState(BUTTON_ALBUM, BUTTON_NORMAL);
    butterfly_ShowCatcher(0);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("butterfly:ENDMESSAGE"), MSGDLG_OK);
    butterfly_RemoveButterflies();
    butterfly_RemovePests();
    if (!TOURNAMENT_IsActive()) {
        for (i = 0; i < LENGTH(caught); i++) {
            if (caught[i] > 0) {
                AWARDDLG_Grant(AWARD_BUTTERFLIES, i, AWARD_BY_INDEX, NULL);
            }
            value = AWARDDLG_Get(AWARD_BUTTERFLIES);
            AWARDDLG_IsUnlocked(AWARD_BUTTERFLIES, value, i);
        }
    }
    HISCORE_SubmitScore(NULL, game.score, (int *)limits, butterfly_ScoreSubmitted);
    if (SCENE_IsAdded(&levelAnim)) {
        SCENE_RemoveAnim(&levelAnim);
    }
}

static void butterfly_RemoveButterflies(void)
{
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        if (i >= 0 && i < SWARM_SIZE && butterflies[i].active) {
            butterfly_Remove(&butterflies[i]);
        }
    }
}

static void butterfly_RemovePests(void)
{
    int i;

    for (i = 0; i < SWARM_SIZE; i++) {
        if (i >= 0 && i < SWARM_SIZE && pests[i].active) {
            butterfly_Remove(&pests[i]);
        }
    }
}

static void butterfly_ScoreSubmitted(int place)
{
    SCENE_RemoveAnim(&timerEndAnim);
    SCENE_AddAnim(&timerStartAnim, -1, -1, 0);
    SCENE_AddAnim(&startAnim, -1, -1, 150);
    SCENE_StartAnim(&startAnim);
}
