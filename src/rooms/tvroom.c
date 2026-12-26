#include "rooms/tvroom.h"

#include <time.h>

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
#include "engine/player.h"
#include "engine/profile.h"
#include "gui/label.h"
#include "gui/subtitle.h"

#define SOLAN 0x01
#define LUDVIG 0x02
#define REODOR 0x04
#define DATA_CAR_PART 0
#define ITEM_Z -9
#define ANAGLYPH_SCENE 5
#define HOUR_HAND_Z -15
#define MINUTE_HAND_Z -16
#define DARKNESS_Z -10
#define VARIANT_COUNT 2
#define STORY_COUNT 4
#define CLOCK_INTERVAL 1000
#define IDLE_DELAY 30000
#define IDLE_INTERVAL 45000

enum {
    HOTSPOT_PHOTO = 1,
    HOTSPOT_NIGHTSTAND,
    HOTSPOT_HAT,
    HOTSPOT_TOP_DRAWER,
    HOTSPOT_MIDDLE_DRAWER,
    HOTSPOT_TELEPHONE = 7,
    HOTSPOT_CUCKOO_CLOCK,
    HOTSPOT_FLOWERS,
    HOTSPOT_BOARD,
    HOTSPOT_FLOWER_POT,
    HOTSPOT_CAR_PART,
    HOTSPOT_MOOSE,
    HOTSPOT_INSULATOR,
    HOTSPOT_GLASSES,
    HOTSPOT_SOLAN = 51,
    HOTSPOT_LUDVIG,
    HOTSPOT_REODOR
};

typedef enum {
    TIMER_CLOCK,
    TIMER_IDLE
} TvroomTimer;

static int tvroom_HandleEvent(Event *event);
static void tvroom_Begin(intptr_t data);
static void tvroom_UpdateClock(void);
static void tvroom_MouseDown(int hotspot, int x, int y);
static void tvroom_AnimStarted(Anim *anim);
static void tvroom_SequenceFinished(Anim **anims);
static void tvroom_AnimFinished(Anim *anim);
static int tvroom_IsIdleAnim(Anim *anim);
static void tvroom_RightMouseDown(int hotspot, int x, int y);
static void tvroom_End(void);
static void tvroom_Timer(int position, intptr_t timer);
static void tvroom_KeyPress(int key);

static Anim darkness = {"", 0, 1};
static Anim welcome1 = {"S05AN-SS-001", 1, 1, 1, 0, 0, 238, 220, 0, SOLAN | LUDVIG | REODOR};
static Anim welcome2 = {"S05AN-SS-002a", 1, 1, 1, 0, 0, 150, 227, 0, SOLAN | LUDVIG | REODOR};
static Anim welcome3 = {"S05AN-SS-002b", 1, 1, 1, 0, 0, 198, 224, 0, SOLAN | LUDVIG | REODOR};
static Anim welcome4 = {"S05AN-SS-003a", 1, 1, 1, 0, 0, 266, 226, 0, SOLAN | LUDVIG | REODOR};
static Anim welcome5 = {"S05AN-SS-003b", 1, 1, 1, 0, 0, 489, 304, 0, LUDVIG};
static Anim soundInTheDark = {"S05AN-SS-003c", 1};
static Anim repair1 = {"S05AN-ROD-T04a", 1, 1, 1, 0, 0, 360, 230, 0, REODOR};
static Anim repair2 = {"S05AN-ROD-T04b", 1, 1, 1, 0, 0, 285, 218, 0, REODOR};
static Anim lightsOn = {"S05AN-SS-004a1", 1, 1, 1, 0, 0, 189, 224, 0, SOLAN | LUDVIG | REODOR};
static Anim repair4 = {"S05AN-SS-004a2", 1, 1, 1, 0, 0, 189, 224, 0, SOLAN | LUDVIG | REODOR};
static Anim repair5 = {"S05AN-SS-004b", 1, 1, 1, 0, 0, 248, 223, 0, SOLAN | LUDVIG | REODOR};
static Anim hat = {"S05AN-SS-003", 1, 1, 1, 0, 0, 0, 220, 0, SOLAN | LUDVIG | REODOR};
static Anim nightstand21 = {"S05AN-SS-005a1", 1, 1, 1, 0, 0, 356, 226, 0, LUDVIG | REODOR};
static Anim nightstand22 = {"S05AN-SS-005a2", 1, 1, 1, 0, 0, 491, 272, 0, LUDVIG, 15};
static Anim nightstand11 = {"S05AN-SS-005b1", 1, 1, 1, 0, 0, 359, 228, 0, LUDVIG | REODOR};
static Anim nightstand12 = {"S05AN-SS-005b2", 1, 1, 1, 0, 0, 481, 274, 0, LUDVIG, 15};
static Anim topDrawer = {"S05AN-SS-016", 1, 1, 1, 0, 0, 0, 256};
static Anim middleDrawer = {"S05AN-SS-017", 1, 1, 1, 0, 0, 0, 291};
static Anim candle1 = {"candle1", 1, 1, 1, 1, 0, 23, 172};
static Anim candle2 = {"candle2", 1, 1, 1, 1, 0, 529, 113};
static Anim idleAnims1 = {"moose1", 1, 1, 1, 0, 0, 313, 83, 0, 0, -15};
static Anim idleAnims2 = {"moose2", 1, 1, 1, 0, 0, 325, 84, 0, 0, -15};
static Anim idleAnims3 = {"moose5", 1, 1, 1, 0, 0, 325, 83, 0, 0, -15};
static Anim idleAnims4 = {"moose6", 1, 1, 1, 0, 0, 325, 84, 0, 0, -15};
static Anim idleAnims5 = {"moose7", 1, 1, 1, 0, 0, 313, 83, 0, 0, -15};
static Anim moose3 = {"moose3", 1, 1, 1, 0, 0, 258, 67, 0, 0, -14};
static Anim moose4 = {"moose4", 1, 1, 1, 0, 0, 201, 15, 0, 0, -14};
static Anim insulator = {"electric", 1, 1, 1, 0, 0, 700, 287};
static Anim bee = {"bee", 1, 1, 1, 0, 0, 700, 287};
static Anim telephone = {"phone", 1, 1, 1, 0, 0, 423, 191};
static Anim flower = {"flower", 1, 1, 1, 0, 0, 684, 307};
static Anim cuckoo = {"bird", 1, 1, 1, 0, 0, 93, 68};
static Anim hourHand = {"short", 1, 1, 1, 0, 0, 84, 124};
static Anim minuteHand = {"long", 1, 1, 1, 0, 0, 84, 124};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 541, 219};
static Anim glasses = {"3dglasses", 0, 1, 1, 0, HOTSPOT_GLASSES, 668, 71};
static Anim *idleAnims[] = {&idleAnims1, &idleAnims2, &idleAnims3, &idleAnims4, &idleAnims5};
static Anim *welcome[] = {&welcome1, &welcome2, &welcome3, &welcome4, &welcome5, NULL};
static Anim *repair[] = {&repair1, &repair2, &lightsOn, &repair4, &repair5, NULL};
static Anim *nightstand1[] = {&nightstand11, &nightstand12, NULL};
static Anim *nightstand2[] = {&nightstand21, &nightstand22, NULL};
static Anim reodorClicked1 = {"S05AN-SS-007a", 1, 1, 1, 0, 0, 358, 219, 0, REODOR};
static Anim ludvigClicked1 = {"S05AN-SS-007b", 1, 1, 1, 0, 0, 356, 223, 0, LUDVIG | REODOR};
static Anim story1 = {"S05AN-SS-007c", 1, 1, 1, 0, 0, 217, 70, 0, SOLAN | REODOR};
static Anim story2 = {"S05AN-SS-007d", 1, 1, 1, 0, 0, 220, 67, 0, SOLAN | REODOR};
static Anim story31 = {"S05AN-SS-007e1", 1, 1, 1, 0, 0, 220, 35, 0, SOLAN | REODOR};
static Anim story32 = {"S05AN-SS-007e2", 1, 1, 1, 0, 0, 239, 35, 0, SOLAN};
static Anim story42 = {"S05AN-SS-007f2", 1, 1, 1, 0, 0, 239, 35, 0, SOLAN};
static Anim *reodorClicked[] = {&reodorClicked1, NULL};
static Anim *ludvigClicked[] = {&ludvigClicked1, NULL};
static Anim *story3[] = {&story31, &story32, NULL};
static Anim *story4[] = {&story31, &story42, NULL};
static Anim ludvigBored2 = {"S05AN-LUD-001", 1, 1, 1, 0, 0, 474, 295};
static Anim ludvigBored3 = {"S05AN-LUD-002", 1, 1, 1, 0, 0, 491, 300};
static Anim ludvigBored4 = {"S05AN-LUD-004", 1, 1, 1, 0, 0, 489, 296};
static Anim ludvigBored1 = {"S05AN-LUD-005", 1, 1, 1, 0, 0, 508, 297};
static Anim reodorBored1 = {"S05AN-ROD-001", 1, 1, 1, 0, 0, 359, 227};
static Anim reodorDarkBored1 = {"S05AN-ROD-T02", 1, 1, 1, 0, 0, 359, 230};
static Anim solanBored1 = {"S05AN-SOL-001", 1, 1, 1, 0, 0, 248, 312};
static Anim solanBored2 = {"S05AN-SOL-002", 1, 1, 1, 0, 0, 248, 307};
static Anim solanBored3 = {"S05AN-SOL-003", 1, 1, 1, 0, 0, 248, 303};
static Anim solanBored4 = {"S05AN-SOL-004", 1, 1, 1, 0, 0, 245, 311};
static Anim solanBored5 = {"S05AN-SOL-005", 1, 1, 1, 0, 0, 248, 311};
static Anim solanBored6 = {"S05AN-SOL-007", 1, 1, 1, 0, 0, 248, 311};
static Anim solanDarkBored1 = {"S05AN-SOL-T02", 1, 1, 1, 0, 0, 256, 313};
static Anim *ludvigBored[] = {&ludvigBored1, &ludvigBored2, &ludvigBored3, &ludvigBored4, NULL};
static Anim *reodorBored[] = {&reodorBored1, NULL};
static Anim *reodorDarkBored[] = {&reodorDarkBored1, NULL};
static Anim *solanBored[] = {&solanBored1, &solanBored2, &solanBored3, &solanBored4, &solanBored5, &solanBored6, NULL};
static Anim *solanDarkBored[] = {&solanDarkBored1, NULL};
static Anim ludvigStill1 = {"S05AN-LUD-B01", 1, 1, 1, 0, 0, 508, 304};
static Anim ludvigStill2 = {"S05AN-LUD-B02", 1, 1, 1, 0, 0, 508, 300};
static Anim ludvigStill3 = {"S05AN-LUD-B03", 1, 1, 1, 0, 0, 508, 304};
static Anim ludvigDarkStill1 = {"S05AN-LUD-T03a", 1, 1, 1, 0, 0, 488, 304};
static Anim ludvigDarkStill2 = {"S05AN-LUD-T03", 1, 1, 1, 0, 0, 489, 304};
static Anim reodorStill1 = {"S05AN-ROD-B03", 1, 1, 1, 0, 0, 359, 227};
static Anim reodorStill2 = {"S05AN-ROD-B04", 1, 1, 1, 0, 0, 359, 227};
static Anim reodorDarkStill1 = {"S05AN-ROD-T03a", 1, 1, 1, 0, 0, 360, 230};
static Anim reodorDarkStill2 = {"S05AN-ROD-T03", 1, 1, 1, 0, 0, 359, 230};
static Anim solanStill1 = {"S05AN-SOL-B01", 1, 1, 1, 0, 0, 248, 311};
static Anim solanStill2 = {"S05AN-SOL-B02", 1, 1, 1, 0, 0, 261, 311};
static Anim solanStill3 = {"S05AN-SOL-B03", 1, 1, 1, 0, 0, 248, 311};
static Anim solanDarkStill1 = {"S05AN-SOL-T03a", 1, 1, 1, 0, 0, 256, 313};
static Anim solanDarkStill2 = {"S05AN-SOL-T03", 1, 1, 1, 0, 0, 256, 313};
static Anim *ludvigStill[] = {&ludvigStill1, &ludvigStill2, &ludvigStill3, NULL};
static Anim *ludvigDarkStill[] = {&ludvigDarkStill1, &ludvigDarkStill2, NULL};
static Anim *reodorStill[] = {&reodorStill1, &reodorStill2, NULL};
static Anim *reodorDarkStill[] = {&reodorDarkStill1, &reodorDarkStill2, NULL};
static Anim *solanStill[] = {&solanStill1, &solanStill2, &solanStill3, NULL};
static Anim *solanDarkStill[] = {&solanDarkStill1, &solanDarkStill2, NULL};
static HotspotCursor cursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_FLOWERS, CURSOR_subgame},
    {HOTSPOT_BOARD, CURSOR_activity},
    {HOTSPOT_PHOTO, CURSOR_activity},
    {HOTSPOT_SOLAN, CURSOR_character},
    {HOTSPOT_LUDVIG, CURSOR_character},
    {HOTSPOT_REODOR, CURSOR_character},
    {HOTSPOT_NIGHTSTAND, CURSOR_character},
    {HOTSPOT_HAT, CURSOR_character},
    {HOTSPOT_FLOWER_POT, CURSOR_character},
    {HOTSPOT_TELEPHONE, CURSOR_character},
    {HOTSPOT_CUCKOO_CLOCK, CURSOR_character},
    {HOTSPOT_MOOSE, CURSOR_character},
    {HOTSPOT_TOP_DRAWER, CURSOR_character},
    {HOTSPOT_MIDDLE_DRAWER, CURSOR_character},
    {HOTSPOT_INSULATOR, CURSOR_sound},
    {100, CURSOR_factopedia},
    {101, CURSOR_factopedia},
    {102, CURSOR_factopedia},
    {103, CURSOR_factopedia},
    {104, CURSOR_factopedia},
    {105, CURSOR_factopedia},
    {106, CURSOR_factopedia},
    {107, CURSOR_factopedia},
    {108, CURSOR_factopedia},
    {109, CURSOR_factopedia},
    {110, CURSOR_factopedia},
    {111, CURSOR_factopedia},
    {112, CURSOR_factopedia},
    {113, CURSOR_factopedia},
    {-1, CURSOR_default},
};

Scene TVROOM_scene = {SCENE_STORY, "tvroom", "menu", "tvroom:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    tvroom_HandleEvent, 0};

static int idleMask;
static int storyDrawn;
static int storyMask;
static int flowerPotDrawn;
static int nightstandDrawn;
static int flowerPotMask;
static int mooseDrawn;
static int idleDrawn;
static int mooseMask;
static int nightstandMask;

static int tvroom_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        tvroom_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        tvroom_End();
        break;
    case EVENT_MOUSE_DOWN:
        tvroom_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        tvroom_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        tvroom_KeyPress(event->position);
        break;
    case EVENT_ANIM_STARTED:
        tvroom_AnimStarted((Anim *)event->data);
        break;
    case EVENT_ANIM_FINISHED:
        tvroom_AnimFinished((Anim *)event->data);
        break;
    case EVENT_SEQUENCE_FINISHED:
        tvroom_SequenceFinished((Anim **)event->data);
        break;
    case EVENT_TIMER:
        tvroom_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void tvroom_Begin(intptr_t data)
{
    int found;

    darkness.surface = SCENE_LoadSurface("backdrop2");
    MUSIC_Play("track5", 0);
    EVENT_AddTimer(EVENT_GetTime() + CLOCK_INTERVAL, CLOCK_INTERVAL, TIMER_CLOCK);
    EVENT_AddTimer(EVENT_GetTime() + IDLE_DELAY, IDLE_INTERVAL, TIMER_IDLE);
    tvroom_UpdateClock();
    SCENE_PlayAnim(&candle1);
    SCENE_PlayAnim(&candle2);
    storyDrawn = 0;
    flowerPotDrawn = 0;
    idleDrawn = 0;
    nightstandDrawn = 0;
    mooseDrawn = 0;
    FACT_Load();
    SUBTITLE_Load();
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(LUDVIG, HOTSPOT_LUDVIG);
    ANIMSEQ_SetZ(LUDVIG, 0);
    ANIMSEQ_SetSequences(LUDVIG, ludvigStill, ludvigBored, ludvigClicked);
    ANIMSEQ_AddActor(SOLAN, HOTSPOT_SOLAN);
    ANIMSEQ_SetZ(SOLAN, 10);
    ANIMSEQ_SetSequences(SOLAN, solanStill, solanBored, NULL);
    ANIMSEQ_AddActor(REODOR, HOTSPOT_REODOR);
    ANIMSEQ_SetZ(REODOR, 5);
    ANIMSEQ_SetSequences(REODOR, reodorStill, reodorBored, reodorClicked);
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    if (!AWARDDLG_IsSceneUnlocked(ANAGLYPH_SCENE))
        SCENE_AddAnim(&glasses, -1, -1, ITEM_Z);
    if (!data)
        ANIMSEQ_Play(welcome);
    else
        ANIMSEQ_Reset();
}

static void tvroom_UpdateClock(void)
{
    struct tm date;
    int frame;
    Player *player;

    EVENT_GetDate(NULL, &date);
    if (!SCENE_IsAdded(&minuteHand))
        SCENE_AddAnim(&minuteHand, -1, -1, MINUTE_HAND_Z);
    frame = date.tm_min;
    player = minuteHand.player;
    if (frame != PLAYER_GetFrame(player)) {
        PLAYER_ShowFrame(player, frame);
        SCENE_InvalidateAnim(&minuteHand, NULL);
    }
    if (!SCENE_IsAdded(&hourHand))
        SCENE_AddAnim(&hourHand, -1, -1, HOUR_HAND_Z);
    player = hourHand.player;
    frame = date.tm_hour % 12 * 5 + date.tm_min / 12;
    if (frame != PLAYER_GetFrame(player)) {
        PLAYER_ShowFrame(player, frame);
        SCENE_InvalidateAnim(&hourHand, NULL);
    }
}

static void tvroom_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_SOLAN:
        switch (BAG_Draw(&storyDrawn, &storyMask, STORY_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&story1);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&story2);
            break;
        case 2:
            ANIMSEQ_Play(story3);
            break;
        case 3:
            ANIMSEQ_Play(story4);
            break;
        }
        break;
    case HOTSPOT_MOOSE:
        switch (BAG_Draw(&mooseDrawn, &mooseMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&moose3);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&moose4);
            break;
        }
        break;
    case HOTSPOT_HAT:
        ANIMSEQ_PlayAnim(&hat);
        break;
    case HOTSPOT_TOP_DRAWER:
        ANIMSEQ_PlayAnim(&topDrawer);
        break;
    case HOTSPOT_MIDDLE_DRAWER:
        ANIMSEQ_PlayAnim(&middleDrawer);
        break;
    case HOTSPOT_TELEPHONE:
        ANIMSEQ_PlayAnim(&telephone);
        break;
    case HOTSPOT_FLOWER_POT:
        switch (BAG_Draw(&flowerPotDrawn, &flowerPotMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&bee);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&flower);
            break;
        }
        break;
    case HOTSPOT_CUCKOO_CLOCK:
        ANIMSEQ_PlayAnim(&cuckoo);
        break;
    case HOTSPOT_NIGHTSTAND:
        switch (BAG_Draw(&nightstandDrawn, &nightstandMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_Play(nightstand2);
            break;
        case 1:
            ANIMSEQ_Play(nightstand1);
            break;
        }
        break;
    case HOTSPOT_FLOWERS:
        GAME_SetScene("beemaze", 0);
        break;
    case HOTSPOT_BOARD:
        GAME_SetScene("draughts", 0);
        break;
    case HOTSPOT_PHOTO:
        GAME_SetScene("gallery", 0);
        break;
    case HOTSPOT_INSULATOR:
        ANIMSEQ_PlayAnim(&insulator);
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

static void tvroom_AnimStarted(Anim *anim)
{
    if (anim == &soundInTheDark)
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 0.25f);
}

static void tvroom_SequenceFinished(Anim **anims)
{
    if (anims == welcome)
        EVENT_SetCursor(CURSOR_none);
}

static void tvroom_AnimFinished(Anim *anim)
{
    if (tvroom_IsIdleAnim(anim)) {
        SCENE_RemoveAnim(anim);
    } else if (anim == &welcome2) {
        SCENE_RemoveAnim(&candle1);
        SCENE_RemoveAnim(&candle2);
        ANIMSEQ_SetSequences(REODOR, reodorDarkStill, reodorDarkBored, NULL);
        ANIMSEQ_SetSequences(LUDVIG, ludvigDarkStill, NULL, NULL);
        ANIMSEQ_SetSequences(SOLAN, solanDarkStill, solanDarkBored, NULL);
        SCENE_AddAnim(&darkness, -1, -1, DARKNESS_Z);
        SCENE_PlayAnim(&soundInTheDark);
    } else if (anim == &soundInTheDark) {
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 1.0f);
        SCENE_RemoveAnim(anim);
        ANIMSEQ_Play(repair);
        EVENT_SetCursor(CURSOR_none);
    } else if (anim == &lightsOn) {
        SCENE_PlayAnim(&candle1);
        SCENE_PlayAnim(&candle2);
        ANIMSEQ_SetSequences(REODOR, reodorStill, reodorBored, reodorClicked);
        ANIMSEQ_SetSequences(LUDVIG, ludvigStill, ludvigBored, ludvigClicked);
        ANIMSEQ_SetSequences(SOLAN, solanStill, solanBored, NULL);
        SCENE_RemoveAnim(&darkness);
    }
}

static int tvroom_IsIdleAnim(Anim *anim)
{
    int i;

    for (i = 0; i < (int)LENGTH(idleAnims); i++) {
        if (idleAnims[i] == anim)
            return 1;
    }
    return 0;
}

static void tvroom_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("garage", "house", NULL);
}

static void tvroom_End(void)
{
    MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 1.0f);
    LABEL_Destroy(&darkness);
}

static void tvroom_Timer(int position, intptr_t timer)
{
    switch (timer) {
    case TIMER_IDLE:
        SCENE_PlayAnim(idleAnims[BAG_Draw(&idleDrawn, &idleMask, LENGTH(idleAnims))]);
        break;
    default:
        tvroom_UpdateClock();
        break;
    }
}

static void tvroom_KeyPress(int key)
{
    if (key == ' ') {
        if (SCENE_IsAdded(&darkness))
            SCENE_RemoveAnim(&darkness);
        if (SCENE_IsPlaying(&soundInTheDark))
            SCENE_RemoveAnim(&soundInTheDark);
        if (!SCENE_IsPlaying(&candle1))
            SCENE_PlayAnim(&candle1);
        if (!SCENE_IsPlaying(&candle2))
            SCENE_PlayAnim(&candle2);
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 1.0f);
        ANIMSEQ_SetSequences(REODOR, reodorStill, reodorBored, reodorClicked);
        ANIMSEQ_SetSequences(LUDVIG, ludvigStill, ludvigBored, ludvigClicked);
        ANIMSEQ_SetSequences(SOLAN, solanStill, solanBored, NULL);
    }
}
