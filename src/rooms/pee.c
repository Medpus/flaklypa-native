#include "rooms/pee.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/fact.h"
#include "dialogs/navigate.h"
#include "engine/animseq.h"
#include "engine/bag.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/rect.h"
#include "gui/subtitle.h"
#include "racing/collision.h"
#include "rooms/desk.h"

#define LUDVIG 0x02
#define MAGPIE 0x10
#define DATA_CAR_PART 0
#define ITEM_Z -20
#define DOOR_Z -10
#define ANAGLYPH_SCENE 3
#define VARIANT_COUNT 2
#define PATH_SIZE 50
#define PATH_LEFT -100
#define PATH_RIGHT 900
#define PATH_WIDTH 1000
#define PATH_MIDDLE 150
#define PATH_AMPLITUDE 100.0
#define PATH_MAX_START_Y 300
#define MIN_SPEED 0.075f
#define MAX_FRAME_TIME 1000
#define MIN_PATH_LENGTH 25
#define BUTTERFLY_Z 100
#define BUTTERFLY_RADIUS 20
#define PI 3.14159274f
#define COSINE_ORDER 30
#define DEGREES_PER_RADIAN 57.29577791868204
#define FRAME_ANGLE 45

enum {
    HOTSPOT_BACK = 1,
    HOTSPOT_LUDVIG,
    HOTSPOT_WATERING_CAN = 18,
    HOTSPOT_BUSH,
    HOTSPOT_MAGPIE = 21,
    HOTSPOT_MACHINE = 23,
    HOTSPOT_WHEELBARROW = 25,
    HOTSPOT_BUTTERFLY,
    HOTSPOT_FLOWER_BED,
    HOTSPOT_FENCE = 29,
    HOTSPOT_DOOR,
    HOTSPOT_CAR_PART,
    HOTSPOT_GLASSES,
    HOTSPOT_INDOORS = 39
};

static int pee_HandleEvent(Event *event);
static void pee_Begin(intptr_t data);
static void pee_ResetButterfly(void);
static Unrounded pee_Random(float range);
static void pee_MouseDown(int hotspot, int x, int y);
static void pee_AnimStarted(Anim *anim);
static void pee_KeyPress(int key);
static void pee_AnimFinished(Anim *anim);
static void pee_Tick(void);
static void pee_MoveButterfly(void);
static int pee_Ease(int from, int to, float t);
static int pee_GetDirection(Point *from, Point *to);
static void pee_RightMouseDown(int hotspot, int x, int y);

static const float speedSpread = 0.05f;

static Anim ludvigStill1 = {"S03AN-LUD-010", 1, 1, 1, 0, HOTSPOT_LUDVIG, 355, 362, 1};
static Anim ludvigStill2 = {"S03AN-LUD-012", 1, 1, 1, 0, HOTSPOT_LUDVIG, 355, 362, 1};
static Anim ludvigBored1 = {"S03AN-LUD-001", 1, 1, 1, 0, 0, 339, 354, 1, LUDVIG};
static Anim ludvigBored2 = {"S03AN-LUD-002", 1, 1, 1, 0, 0, 350, 358, 1, LUDVIG};
static Anim ludvigBored3 = {"S03AN-LUD-003", 1, 1, 1, 0, 0, 353, 348, 1, LUDVIG};
static Anim ludvigBored4 = {"S03AN-LUD-004", 1, 1, 1, 0, 0, 342, 358, 1, LUDVIG};
static Anim ludvigBored5 = {"S03AN-LUD-005", 1, 1, 1, 0, 0, 348, 358, 1, LUDVIG};
static Anim ludvigBored6 = {"S03AN-LUD-006", 1, 1, 1, 0, 0, 354, 358, 1, LUDVIG};
static Anim ludvigBored7 = {"S03AN-LUD-007", 1, 1, 1, 0, 0, 351, 358, 1, LUDVIG};
static Anim ludvigBored8 = {"S03AN-LUD-008", 1, 1, 1, 0, 0, 350, 358, 1, LUDVIG};
static Anim ludvigClicked1 = {"S03AN-LUD-009", 1, 1, 1, 0, 0, 352, 351, 0, LUDVIG};
static Anim magpieStill1 = {"S03AN-MAG-001", 1, 1, 1, 0, 0, 255, 63, 1};
static Anim magpieStill2 = {"S03AN-MAG-002", 1, 1, 1, 0, 0, 253, 61, 1};
static Anim greeting1 = {"S03AN-SS-001A", 1, 1, 1, 0, 0, 466, 298, 0, LUDVIG};
static Anim greeting2 = {"S03AN-SS-001B", 1, 1, 1, 0, 0, 465, 299, 0, LUDVIG};
static Anim greeting3 = {"S03AN-SS-001C", 1, 1, 1, 0, 0, 344, 298, 0, LUDVIG};
static Anim goBack = {"S03AN-SS-002", 1, 1, 1, 0, 0, 354, 364, 0, LUDVIG};
static Anim wateringCan = {"S03AN-SS-003", 1, 1, 1, 0, 0, 346, 364, 0, LUDVIG};
static Anim bush1 = {"S03AN-SS-004A", 1, 1, 1, 0, 0, 353, 299, 0, LUDVIG};
static Anim bush2 = {"S03AN-SS-004B", 1, 1, 1, 0, 0, 449, 300, 0, LUDVIG};
static Anim bush3 = {"S03AN-SS-004C", 1, 1, 1, 0, 0, 329, 298, 0, LUDVIG};
static Anim bushAgain = {"S03AN-SS-005", 1, 1, 1, 0, 0, 344, 362, 0, LUDVIG};
static Anim magpieArrives = {"S03AN-SS-006", 1, 1, 1, 0, 0, 207, -2, 0, MAGPIE};
static Anim magpieLeaves = {"S03AN-SS-009", 1, 1, 1, 0, 0, 189, 0, 0, MAGPIE};
static Anim machine = {"S03AN-SS-010", 1, 1, 1, 0, 0, 124, 239, 0, 0, -100};
static Anim flowerBed = {"S03AN-SS-014", 1, 1, 1, 0, 0, 322, 353, 0, LUDVIG};
static Anim door = {"door", 1, 1, 1, 0, HOTSPOT_DOOR, 603, 233};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 48, 401};
static Anim glasses = {"3dglasses", 0, 1, 1, 0, HOTSPOT_GLASSES, 723, 289};
static Anim narrator1 = {"S03AN-NAR-001", 1};
static Anim narrator2 = {"S03AN-NAR-002", 1};
static Anim *greeting[] = {&greeting1, &greeting2, &greeting3, NULL};
static Anim *bush[] = {&bush1, &bush2, &bush3, NULL};
static Anim *ludvigStill[] = {&ludvigStill1, &ludvigStill2, NULL};
static Anim *ludvigBored[] = {&ludvigBored1, &ludvigBored2, &ludvigBored3, &ludvigBored4, &ludvigBored5, &ludvigBored6,
    &ludvigBored7, &ludvigBored8, NULL};
static Anim *ludvigClicked[] = {&ludvigClicked1, NULL};
static Anim *magpieStill[] = {&magpieStill1, &magpieStill2, NULL};
static char *butterflyColors[] = {"largeblue", "smallwhite", "bluemorph"};
static HotspotCursor cursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_BACK, CURSOR_character},
    {HOTSPOT_INDOORS, CURSOR_character},
    {HOTSPOT_LUDVIG, CURSOR_character},
    {200, CURSOR_factopedia},
    {201, CURSOR_factopedia},
    {202, CURSOR_factopedia},
    {203, CURSOR_factopedia},
    {204, CURSOR_factopedia},
    {205, CURSOR_factopedia},
    {206, CURSOR_factopedia},
    {207, CURSOR_factopedia},
    {HOTSPOT_WATERING_CAN, CURSOR_character},
    {HOTSPOT_BUSH, CURSOR_character},
    {HOTSPOT_MAGPIE, CURSOR_character},
    {HOTSPOT_MACHINE, CURSOR_character},
    {HOTSPOT_FLOWER_BED, CURSOR_character},
    {HOTSPOT_DOOR, CURSOR_character},
    {HOTSPOT_WHEELBARROW, CURSOR_subgame},
    {HOTSPOT_BUTTERFLY, CURSOR_subgame},
    {HOTSPOT_FENCE, CURSOR_activity},
    {-1, CURSOR_default},
};

Scene PEE_scene = {
    SCENE_STORY, "pee", "menu", "pee:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, pee_HandleEvent, 0};

static int bushDrawn;
static int bushMask;
static int pathLength;
static Point path[PATH_SIZE];
static float progress;
static float speed;
static int color;
static Anim butterfly;
static int lastTime;

static int pee_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        pee_Begin(event->data);
        break;
    case EVENT_MOUSE_DOWN:
        pee_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        pee_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        pee_KeyPress(event->position);
        break;
    case EVENT_ANIM_STARTED:
        pee_AnimStarted((Anim *)event->data);
        break;
    case EVENT_ANIM_FINISHED:
        pee_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TICK:
        pee_Tick();
        break;
    }
    return 0;
}

static void pee_Begin(intptr_t data)
{
    int found;

    MUSIC_Play("track3", 1);
    pee_ResetButterfly();
    bushDrawn = 0;
    FACT_Load();
    SUBTITLE_Load();
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(LUDVIG, HOTSPOT_LUDVIG);
    ANIMSEQ_SetZ(LUDVIG, 10);
    ANIMSEQ_SetSequence(LUDVIG, ludvigStill, ANIMSEQ_STILL);
    ANIMSEQ_SetSequence(LUDVIG, ludvigBored, ANIMSEQ_BORED);
    ANIMSEQ_SetSequence(LUDVIG, ludvigClicked, ANIMSEQ_CLICKED);
    SCENE_AddAnim(&door, -1, -1, DOOR_Z);
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    if (!AWARDDLG_IsSceneUnlocked(ANAGLYPH_SCENE))
        SCENE_AddAnim(&glasses, -1, -1, ITEM_Z);
    if (!data)
        ANIMSEQ_Play(greeting);
    else
        ANIMSEQ_Reset();
}

static void pee_ResetButterfly(void)
{
    float angle = 0.0f;
    int leftToRight = EVENT_Random(2);
    int i;

    pathLength = EVENT_Random(MIN_PATH_LENGTH) + MIN_PATH_LENGTH;
    path[0].x = leftToRight ? PATH_LEFT : PATH_RIGHT;
    path[0].y = EVENT_RandomRange(0, PATH_MAX_START_Y);
    for (i = 1; i < pathLength; i++) {
        int x = i * PATH_WIDTH / (pathLength - 1);

        path[i].x = leftToRight ? x : PATH_RIGHT - x;
        path[i].y = PATH_MIDDLE - (int)(sin(angle) * -PATH_AMPLITUDE);
        angle += rand() * ((float)(0.5f / RAND_MAX));
    }
    progress = 0.0f;
    color = EVENT_Random(LENGTH(butterflyColors));
    speed = pee_Random(speedSpread) + MIN_SPEED;
    butterfly.animated = 1;
    butterfly.transparent = 1;
    butterfly.hotspot = HOTSPOT_BUTTERFLY;
    butterfly.flags = 1;
    butterfly.visible = 1;
}

static Unrounded pee_Random(float range)
{
    return (0.5f - rand() * ((float)(1.0f / RAND_MAX))) * range;
}

static void pee_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_BACK:
        ANIMSEQ_PlayAnim(&goBack);
        break;
    case HOTSPOT_WATERING_CAN:
        ANIMSEQ_PlayAnim(&wateringCan);
        break;
    case HOTSPOT_BUSH:
        switch (BAG_Draw(&bushDrawn, &bushMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_Play(bush);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&bushAgain);
            break;
        }
        break;
    case HOTSPOT_MAGPIE:
        if (!ANIMSEQ_IsActorShown(MAGPIE)) {
            ANIMSEQ_AddActor(MAGPIE, HOTSPOT_MAGPIE);
            ANIMSEQ_SetSequence(MAGPIE, magpieStill, ANIMSEQ_STILL);
            ANIMSEQ_PlayAnim(&magpieArrives);
        } else {
            ANIMSEQ_PlayAnim(&magpieLeaves);
        }
        break;
    case HOTSPOT_MACHINE:
        ANIMSEQ_PlayAnim(&machine);
        break;
    case HOTSPOT_FLOWER_BED:
        ANIMSEQ_PlayAnim(&flowerBed);
        break;
    case HOTSPOT_DOOR:
        ANIMSEQ_PlayAnim(&door);
        break;
    case HOTSPOT_WHEELBARROW:
        GAME_SetScene("wheelbarrow", 0);
        break;
    case HOTSPOT_FENCE:
        GAME_SetScene("fence", 0);
        break;
    case HOTSPOT_INDOORS:
        GAME_SetScene("desk", DESK_ENTER_BACK);
        break;
    case HOTSPOT_BUTTERFLY:
        GAME_SetScene("butterfly", 0);
        break;
    case HOTSPOT_CAR_PART: {
        int found = 1;

        PROFILE_SetSectionData(DATA_CAR_PART, &found, sizeof(found));
        AWARDDLG_ShowHidden();
        SCENE_RemoveAnim(&carPart);
        break;
    }
    case HOTSPOT_GLASSES:
        AWARDDLG_ShowScene(ANAGLYPH_SCENE);
        SCENE_RemoveAnim(&glasses);
        break;
    }
}

static void pee_AnimStarted(Anim *anim)
{
    if (anim == &greeting3)
        SCENE_PlayAnim(&narrator1);
}

static void pee_KeyPress(int key)
{
    if (key == ' ') {
        if (SCENE_IsAdded(&narrator1))
            SCENE_RemoveAnim(&narrator1);
        if (SCENE_IsAdded(&narrator2))
            SCENE_RemoveAnim(&narrator2);
    }
}

static void pee_AnimFinished(Anim *anim)
{
    if (anim == &narrator1) {
        SCENE_RemoveAnim(anim);
        SCENE_PlayAnim(&narrator2);
    } else if (anim == &narrator2) {
        SCENE_RemoveAnim(anim);
    } else if (anim == &magpieLeaves) {
        ANIMSEQ_RemoveActor(MAGPIE);
    } else if (anim == &goBack) {
        GAME_SetScene("desk", DESK_ENTER_FROM_POTTY);
    }
}

static void pee_Tick(void)
{
    pee_MoveButterfly();
}

static void pee_MoveButterfly(void)
{
    int now = EVENT_GetTime();
    int elapsed = now - lastTime;

    if (elapsed < MAX_FRAME_TIME) {
        char name[32];
        Unrounded position;
        float t;
        int i;
        Point *from;
        Point *to;

        if (progress < 1.0f)
            progress += elapsed * speed * 0.001f;
        if (progress > 1.0f)
            pee_ResetButterfly();
        position = (pathLength - 1) * progress;
        i = (int)position;
        t = (float)fmod((float)position, 1.0);
        from = &path[i];
        to = &path[(i + 1) % PATH_SIZE];
        sprintf(name, "%s%d", butterflyColors[color], pee_GetDirection(from, to));
        if (strcmp(butterfly.name, name)) {
            if (SCENE_IsAdded(&butterfly))
                SCENE_RemoveAnim(&butterfly);
            strcpy(butterfly.name, name);
        }
        if (!SCENE_IsAdded(&butterfly)) {
            SCENE_AddAnim(&butterfly, -1, -1, BUTTERFLY_Z);
            SCENE_SetAnimHotspot(&butterfly, HOTSPOT_CIRCLE, BUTTERFLY_RADIUS, NULL);
            SCENE_StartAnim(&butterfly);
        }
        SCENE_MoveAnim(&butterfly, from->x + (int)((double)(to->x - from->x) * t), pee_Ease(from->y, to->y, t));
    }
    lastTime = now;
}

/* Rounding cos(x) before subtracting it from 1 can shift a level flight by one pixel.
 * Evaluate the series for 1 - cos(x) directly, carrying the error of each product and division.
 * For x up to pi the first omitted term is smaller than 2^-64. */
static double pee_OneMinusCos(double x)
{
    double square = x * x;
    double tail = fma(x, x, -square);
    double sum = 0.0;
    double error = 0.0;
    int n;

    for (n = COSINE_ORDER; n > 0; n -= 2) {
        double divisor = n * (n - 1);
        double factor = 1.0 - sum;
        double remainder = (1.0 - factor) - sum - error;
        double product = square * factor;
        double residual = fma(square, factor, -product) + tail * factor + square * remainder;

        sum = product / divisor;
        error = (fma(-sum, divisor, product) + residual) / divisor;
    }
    return sum + error;
}

static int pee_Ease(int from, int to, float t)
{
    Unrounded s = pee_OneMinusCos((double)t * PI) * 0.5;

    return (int)((1.0f - s) * (double)from + to * s);
}

static int pee_GetDirection(Point *from, Point *to)
{
    Vector direction;
    int angle;

    direction.x = (float)(to->x - from->x);
    direction.y = (float)(to->y - from->y);
    COL_Normalize(&direction);
    angle = (int)(asin(direction.y) * DEGREES_PER_RADIAN);
    if (direction.x < 0.0f)
        angle += 180;
    else
        angle = (360 - angle) % 360;
    return ((450 - angle) % 360 + FRAME_ANGLE / 2) % 360 / FRAME_ANGLE * FRAME_ANGLE;
}

static void pee_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("house", "desk", NULL);
}
