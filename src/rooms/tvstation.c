#include "rooms/tvstation.h"

#include <stdio.h>

#include "dialogs/awarddlg.h"
#include "dialogs/fact.h"
#include "dialogs/navigate.h"
#include "engine/animseq.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "gui/subtitle.h"

#define RANDULF 1
#define MONITOR_Z -9
#define ITEM_Z -10
#define DATA_CAR_PART 0
#define MAX_REELS 12
#define MONITOR_INTERVAL 2000
#define LIGHTS_INTERVAL 10000
#define LIGHTS_CHANCE 3
#define PICK_ATTEMPTS 100

enum {
    HOTSPOT_MOVIEPLAYER = 1,
    HOTSPOT_FUSE,
    HOTSPOT_DRAWER = 4,
    HOTSPOT_RANDULF,
    HOTSPOT_MONITOR3_BUTTON = 11,
    HOTSPOT_MONITOR4_BUTTON,
    HOTSPOT_MONITOR1_BUTTON,
    HOTSPOT_CAR_PART = 100
};

enum {
    MONITOR_1,
    MONITOR_2,
    MONITOR_3,
    MONITOR_4,
    MONITOR_COUNT
};

typedef enum {
    TIMER_MONITORS = 1,
    TIMER_LIGHTS
} TvstationTimer;

typedef struct {
    int monitor;
    Anim *anim;
} Playback;

static int tvstation_HandleEvent(Event *event);
static void tvstation_Begin(intptr_t data);
static void tvstation_ShowProgram(int monitor);
static void tvstation_ClearMonitor(int monitor);
static void tvstation_Timer(int position, intptr_t timer);
static void tvstation_ChangeProgram(void);
static int tvstation_PickMonitor(void);
static int tvstation_IsBusy(int monitor);
static int tvstation_FindIdleMonitor(void);
static void tvstation_AnimFinished(Anim *anim);
static int tvstation_FindMonitor(Anim *anim);
static void tvstation_MouseDown(int hotspot, int x, int y);
static void tvstation_RightMouseDown(int hotspot, int x, int y);
static void tvstation_KeyPress(int key);

static Anim clip001 = {"S12AN-SS-001", 1, 1, 1, 0, 0, 292, 209, 0, RANDULF};
static Anim clip002 = {"S12AN-SS-002", 1, 1, 1, 0, 0, 300, 212, 0, RANDULF};
static Anim narrator001 = {"S12AN-NAR-001", 1};
static Anim narrator002 = {"S12AN-NAR-002", 1};
static Anim randulf001 = {"S12AN-RAN-001", 1, 1, 1, 0, 0, 377, 220};
static Anim randulf002 = {"S12AN-RAN-002", 1, 1, 1, 0, 0, 370, 220};
static Anim randulf003 = {"S12AN-RAN-003", 1, 1, 1, 0, 0, 375, 216};
static Anim randulf004 = {"S12AN-RAN-004", 1, 1, 1, 0, 0, 292, 213};
static Anim randulf005 = {"S12AN-RAN-005", 1, 1, 1, 0, 0, 354, 216};
static Anim *randulfStill[] = {&randulf001, NULL};
static Anim *randulfBored[] = {&randulf002, &randulf003, NULL};
static Anim *randulfClicked[] = {&randulf004, &randulf005, NULL};
static Anim fuse = {"fuse", 1, 1, 1, 0, 0, 7, 90};
static Anim lights = {"lights", 1, 1, 1, 0, 0, 0, 359};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 0, 560};
static Anim reel = {" ", 0, 1, 1, 0, HOTSPOT_MOVIEPLAYER, 155, 167};
static Anim monitor1a = {"monitor1a", 1, 1, 1, 0, 0, 198, 284, 0, 0, MONITOR_Z};
static Anim monitor1b = {"monitor1b", 0, 1, 1, 0, 0, 198, 284};
static Anim monitor1c = {"monitor1c", 0, 1, 1, 0, 0, 198, 284};
static Anim monitor1d = {"monitor1d", 0, 1, 1, 0, 0, 198, 284};
static Anim monitor1e = {"monitor1e", 0, 1, 1, 0, 0, 198, 284};
static Anim monitor2b = {"monitor2b", 0, 1, 1, 0, 0, 287, 190};
static Anim monitor2c = {"monitor2c", 0, 1, 1, 0, 0, 287, 190};
static Anim monitor2d = {"monitor2d", 0, 1, 1, 0, 0, 287, 190};
static Anim monitor2e = {"monitor2e", 0, 1, 1, 0, 0, 287, 190};
static Anim monitor3a = {"monitor3a", 1, 1, 1, 0, 0, 386, 187, 0, 0, MONITOR_Z};
static Anim monitor3b = {"monitor3b", 0, 1, 1, 0, 0, 386, 187};
static Anim monitor3c = {"monitor3c", 0, 1, 1, 0, 0, 386, 187};
static Anim monitor3d = {"monitor3d", 0, 1, 1, 0, 0, 386, 187};
static Anim monitor3e = {"monitor3e", 0, 1, 1, 0, 0, 386, 187};
static Anim monitor3f = {"monitor3f", 1, 1, 1, 0, 0, 386, 187, 0, 0, MONITOR_Z};
static Anim monitor4a = {"monitor4a", 1, 1, 1, 0, 0, 476, 185, 0, 0, MONITOR_Z};
static Anim monitor4b = {"monitor4b", 0, 1, 1, 0, 0, 476, 185};
static Anim monitor4c = {"monitor4c", 0, 1, 1, 0, 0, 476, 185};
static Anim monitor4d = {"monitor4d", 0, 1, 1, 0, 0, 476, 185};
static Anim monitor4e = {"monitor4e", 0, 1, 1, 0, 0, 476, 185};
static Anim *monitor3Clips[] = {&monitor3a, &monitor3f, NULL};
static Anim *monitor1Programs[] = {&monitor1b, &monitor1c, &monitor1d, &monitor1e};
static Anim *monitor2Programs[] = {&monitor2b, &monitor2c, &monitor2d, &monitor2e};
static Anim *monitor3Programs[] = {&monitor3b, &monitor3c, &monitor3d, &monitor3e};
static Anim *monitor4Programs[] = {&monitor4b, &monitor4c, &monitor4d, &monitor4e};
static Anim **programs[] = {monitor1Programs, monitor2Programs, monitor3Programs, monitor4Programs};
static const int programCounts[] = {
    LENGTH(monitor1Programs), LENGTH(monitor2Programs), LENGTH(monitor3Programs), LENGTH(monitor4Programs)};
static const Playback playbacks[] = {
    {MONITOR_1, &monitor1a}, {MONITOR_3, &monitor3a}, {MONITOR_3, &monitor3f}, {MONITOR_4, &monitor4a}};
static HotspotCursor cursors[] = {
    {HOTSPOT_MOVIEPLAYER, CURSOR_activity},
    {HOTSPOT_RANDULF, CURSOR_character},
    {HOTSPOT_FUSE, CURSOR_character},
    {HOTSPOT_DRAWER, CURSOR_character},
    {HOTSPOT_MONITOR3_BUTTON, CURSOR_character},
    {HOTSPOT_MONITOR4_BUTTON, CURSOR_character},
    {HOTSPOT_MONITOR1_BUTTON, CURSOR_character},
    {200, CURSOR_factopedia},
    {201, CURSOR_factopedia},
    {202, CURSOR_factopedia},
    {203, CURSOR_factopedia},
    {204, CURSOR_factopedia},
    {205, CURSOR_factopedia},
    {206, CURSOR_factopedia},
    {207, CURSOR_factopedia},
    {208, CURSOR_factopedia},
    {209, CURSOR_factopedia},
    {210, CURSOR_factopedia},
    {211, CURSOR_factopedia},
    {-1, CURSOR_default},
};

Scene TVSTATION_scene = {SCENE_STORY, "tvstation", "menu", "tvstation:SCENENAME", cursors,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, tvstation_HandleEvent, 0};

static int moviePlayerHotspot;

static int tvstation_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        tvstation_Begin(event->data);
        break;
    case EVENT_MOUSE_DOWN:
        tvstation_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        tvstation_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        tvstation_KeyPress(event->position);
        break;
    case EVENT_ANIM_FINISHED:
        tvstation_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        tvstation_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void tvstation_Begin(intptr_t data)
{
    int monitor;
    int reels;
    int found;

    if (!GAME_isOriginal)
        MUSIC_Play("ambience5", 0);
    SUBTITLE_Load();
    FACT_Load();
    EVENT_AddTimer(EVENT_GetTime() + MONITOR_INTERVAL, MONITOR_INTERVAL, TIMER_MONITORS);
    EVENT_AddTimer(EVENT_GetTime() + LIGHTS_INTERVAL, LIGHTS_INTERVAL, TIMER_LIGHTS);
    moviePlayerHotspot = HOTSPOT_MOVIEPLAYER;
    for (monitor = 0; monitor < MONITOR_COUNT; monitor++)
        tvstation_ShowProgram(monitor);
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(RANDULF, HOTSPOT_RANDULF);
    ANIMSEQ_SetSequences(RANDULF, randulfStill, randulfBored, randulfClicked);
    reels = AWARDDLG_CountUnlocked(AWARD_FILMCLIPS, AWARDDLG_Get(AWARD_FILMCLIPS));
    reels = CLAMP(reels, 0, MAX_REELS);
    if (reels > 0) {
        sprintf(reel.name, "reel_%02d", reels);
        SCENE_AddAnim(&reel, -1, -1, ITEM_Z);
    }
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    if (!data) {
        ANIMSEQ_PlayAnim(&clip001);
        SCENE_PlayAnim(&narrator001);
    } else {
        ANIMSEQ_Reset();
    }
}

static void tvstation_ShowProgram(int monitor)
{
    Anim *anim;

    tvstation_ClearMonitor(monitor);
    anim = programs[monitor][EVENT_Random(programCounts[monitor])];
    SCENE_AddAnim(anim, -1, -1, ITEM_Z);
    if (anim->visible)
        SCENE_StartAnim(anim);
}

static void tvstation_ClearMonitor(int monitor)
{
    Anim **anims = programs[monitor];
    int i;

    for (i = 0; i < programCounts[monitor]; i++) {
        if (SCENE_IsAdded(anims[i]))
            SCENE_RemoveAnim(anims[i]);
    }
}

static void tvstation_Timer(int position, intptr_t timer)
{
    switch (timer) {
    case TIMER_MONITORS:
        tvstation_ChangeProgram();
        break;
    case TIMER_LIGHTS:
        if (!EVENT_Random(LIGHTS_CHANCE))
            SCENE_PlayAnim(&lights);
        break;
    }
}

static void tvstation_ChangeProgram(void)
{
    int monitor = tvstation_PickMonitor();

    if (monitor < 0)
        monitor = tvstation_FindIdleMonitor();
    tvstation_ShowProgram(monitor);
}

static int tvstation_PickMonitor(void)
{
    int i;

    for (i = 0; i < PICK_ATTEMPTS; i++) {
        int monitor = EVENT_Random(MONITOR_COUNT);

        if (!tvstation_IsBusy(monitor))
            return monitor;
    }
    return -1;
}

static int tvstation_IsBusy(int monitor)
{
    int i;

    for (i = 0; i < (int)LENGTH(playbacks); i++) {
        const Playback *playback = &playbacks[i];

        if (playback->monitor == monitor && SCENE_IsPlaying(playback->anim))
            return 1;
    }
    return 0;
}

static int tvstation_FindIdleMonitor(void)
{
    int monitor;

    for (monitor = 0; monitor < MONITOR_COUNT; monitor++) {
        if (!tvstation_IsBusy(monitor))
            return monitor;
    }
    return 1;
}

static void tvstation_AnimFinished(Anim *anim)
{
    if (anim == &narrator001) {
        Visit visit = {0};

        SCENE_RemoveAnim(anim);
        PROFILE_GetVisit(PROFILE_GetSection(), &visit);
        if (visit.count <= 1)
            SCENE_PlayAnim(&narrator002);
    } else if (anim == &narrator002) {
        SCENE_RemoveAnim(anim);
    } else {
        int monitor = tvstation_FindMonitor(anim);

        if (monitor >= 0)
            tvstation_ShowProgram(monitor);
    }
}

static int tvstation_FindMonitor(Anim *anim)
{
    int monitor;
    int i;

    for (monitor = 0; monitor < MONITOR_COUNT; monitor++) {
        Anim **anims = programs[monitor];

        for (i = 0; i < programCounts[monitor]; i++) {
            if (anim == anims[i])
                return monitor;
        }
    }
    return -1;
}

static void tvstation_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_CAR_PART: {
        int found = 1;

        PROFILE_SetSectionData(DATA_CAR_PART, &found, sizeof(found));
        AWARDDLG_ShowHidden();
        SCENE_RemoveAnim(&carPart);
        break;
    }
    case HOTSPOT_FUSE:
        ANIMSEQ_PlayAnim(&fuse);
        break;
    case HOTSPOT_DRAWER:
        ANIMSEQ_PlayAnim(&clip002);
        break;
    case HOTSPOT_MONITOR3_BUTTON:
        tvstation_ClearMonitor(MONITOR_3);
        ANIMSEQ_Play(monitor3Clips);
        break;
    case HOTSPOT_MONITOR4_BUTTON:
        tvstation_ClearMonitor(MONITOR_4);
        ANIMSEQ_PlayAnim(&monitor4a);
        break;
    case HOTSPOT_MONITOR1_BUTTON:
        tvstation_ClearMonitor(MONITOR_1);
        ANIMSEQ_PlayAnim(&monitor1a);
        break;
    default:
        if (hotspot == moviePlayerHotspot)
            GAME_SetScene("movieplayer", 0);
        break;
    }
}

static void tvstation_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("racing", "buildacar", NULL);
}

static void tvstation_KeyPress(int key)
{
    if (key == ' ') {
        if (SCENE_IsAdded(&narrator001))
            SCENE_RemoveAnim(&narrator001);
        if (SCENE_IsAdded(&narrator002))
            SCENE_RemoveAnim(&narrator002);
    }
}
