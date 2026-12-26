#include "rooms/house.h"

#include "dialogs/awarddlg.h"
#include "dialogs/fact.h"
#include "dialogs/navigate.h"
#include "engine/animseq.h"
#include "engine/bag.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "gui/subtitle.h"

#define SOLAN 0x01
#define LUDVIG 0x02
#define ITEM_Z -10
#define ANAGLYPH_SCENE 4
#define DATA_CAR_PART 0
#define VARIANT_COUNT 2
#define INTRO_DELAY 2000
#define WINDMILL_DELAY 64000

enum {
    HOTSPOT_AUDIOPAIRS = 2,
    HOTSPOT_CHIMNEY,
    HOTSPOT_STEPS,
    HOTSPOT_WINDOW,
    HOTSPOT_LADDER,
    HOTSPOT_SHED_WINDOW,
    HOTSPOT_WALL_BOX,
    HOTSPOT_DOOR_HANDLE,
    HOTSPOT_TRIKE,
    HOTSPOT_PROPELLER = 14,
    HOTSPOT_DRAWING,
    HOTSPOT_HOPSCOTCH,
    HOTSPOT_CHALK,
    HOTSPOT_KNOB,
    HOTSPOT_CAR_PART = 20,
    HOTSPOT_WHACKAMOLE,
    HOTSPOT_GLASSES,
    HOTSPOT_SOLAN = 51,
    HOTSPOT_LUDVIG
};

typedef enum {
    TIMER_INTRO,
    TIMER_WINDMILL
} HouseTimer;

static int house_HandleEvent(Event *event);
static void house_Begin(intptr_t data);
static void house_AnimFinished(Anim *anim);
static void house_MouseDown(int hotspot, int x, int y);
static void house_KeyPress(int key);
static void house_Timer(int position, intptr_t timer);
static void house_RightMouseDown(int hotspot, int x, int y);
static void house_End(void);

static Anim welcome = {"S04AN-SS-001", 1, 1, 1, 0, 0, 152, 205, 0, SOLAN | LUDVIG};
static Anim window1 = {"S04AN-SS-002a", 1, 1, 1, 0, 0, 657, 253};
static Anim window3 = {"S04AN-SS-002c", 1, 1, 1, 0, 0, 638, 238};
static Anim doorHandle = {"S04AN-SS-004", 1, 1, 1, 0, 0, 214, 248};
static Anim ladder = {"S04AN-SS-005", 1, 1, 1, 0, 0, 118, 273};
static Anim wallBox = {"S04AN-SS-006", 1, 1, 1, 0, 0, 391, 332, 0, LUDVIG};
static Anim windmill = {"S04AN-SS-008", 1, 1, 1, 1, 0, 385, -2};
static Anim chalk = {"S04AN-SS-013a", 1, 1, 1, 0, 0, 151, 317, 0, SOLAN | LUDVIG};
static Anim drawing1 = {"S04AN-SS-013b", 1, 1, 1, 0, 0, 153, 341, 0, SOLAN | LUDVIG};
static Anim drawing2 = {"S04AN-SS-013c", 1, 1, 1, 0, 0, 156, 337, 0, SOLAN | LUDVIG};
static Anim trike = {"S04AN-SS-015a", 1, 1, 1, 0, 0, 0, 344, 0, SOLAN | LUDVIG};
static Anim knob = {"S04AN-SS-015b", 1, 1, 1, 0, 0, 114, 393, 0, SOLAN};
static Anim propeller1 = {"S04AN-SS-015c", 1, 1, 1, 0, 0, 0, 353, 0, SOLAN | LUDVIG};
static Anim propeller2 = {"S04AN-SS-015d", 1, 1, 1, 0, 0, 0, 352, 0, SOLAN | LUDVIG};
static Anim steps = {"S04AN-SS-014", 1, 1, 1, 0, 0, 380, 353, 0, LUDVIG};
static Anim shedWindow = {"S04AN-SS-009", 1, 1, 1, 0, 0, 38, 272};
static Anim smoke = {"smoke", 1, 1, 1, 0, 0, 258, -1};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 731, 359};
static Anim glasses = {"3dglasses", 0, 1, 1, 0, HOTSPOT_GLASSES, 89, 231};
static Anim narrator = {"S04AN-NAR-001", 1};
static Anim *story[] = {&welcome, NULL};
static Anim ludvigClicked1 = {"S04AN-LUD-014a", 1, 1, 1, 0, 0, 399, 347};
static Anim ludvigClicked2 = {"S04AN-LUD-014b", 1, 1, 1, 0, 0, 399, 347};
static Anim ludvigClicked3 = {"S04AN-LUD-014c", 1, 1, 1, 0, 0, 399, 347};
static Anim ludvigClicked4 = {"S04AN-LUD-014d", 1, 1, 1, 0, 0, 399, 347};
static Anim ludvigClicked6 = {"S04AN-LUD-014e", 1, 1, 1, 0, 0, 399, 347};
static Anim ludvigClicked7 = {"S04AN-LUD-014f", 1, 1, 1, 0, 0, 399, 347};
static Anim ludvigClicked8 = {"S04AN-LUD-014g", 1, 1, 1, 0, 0, 399, 347};
static Anim ludvigClicked9 = {"S04AN-LUD-014h", 1, 1, 1, 0, 0, 399, 347};
static Anim ludvigClicked5 = {"S04AN-LUD-016", 1, 1, 1, 0, 0, 396, 351};
static Anim solanClicked1 = {"S04AN-SOL-016a", 1, 1, 1, 0, 0, 155, 401};
static Anim solanClicked3 = {"S04AN-SOL-016b", 1, 1, 1, 0, 0, 155, 401};
static Anim solanClicked2 = {"S04AN-SOL-019", 1, 1, 1, 0, 0, 143, 362};
static Anim solanClicked4 = {"S04AN-SOL-020", 1, 1, 1, 0, 0, 126, 375};
static Anim *ludvigClicked[] = {&ludvigClicked1, &ludvigClicked2, &ludvigClicked3, &ludvigClicked4, &ludvigClicked5,
    &ludvigClicked6, &ludvigClicked7, &ludvigClicked8, &ludvigClicked9, NULL};
static Anim *solanClicked[] = {&solanClicked1, &solanClicked2, &solanClicked3, &solanClicked4, NULL};
static Anim ludvigBored1 = {"S04AN-LUD-002", 1, 1, 1, 0, 0, 380, 347};
static Anim ludvigBored2 = {"S04AN-LUD-004", 1, 1, 1, 0, 0, 390, 347};
static Anim ludvigBored3 = {"S04AN-LUD-005", 1, 1, 1, 0, 0, 385, 347};
static Anim ludvigBored4 = {"S04AN-LUD-006", 1, 1, 1, 0, 0, 396, 351};
static Anim ludvigBored5 = {"S04AN-LUD-007", 1, 1, 1, 0, 0, 381, 351};
static Anim solanBored1 = {"S04AN-SOL-001", 1, 1, 1, 0, 0, 150, 393};
static Anim solanBored2 = {"S04AN-SOL-002", 1, 1, 1, 0, 0, 133, 397};
static Anim solanBored3 = {"S04AN-SOL-003", 1, 1, 1, 0, 0, 156, 393};
static Anim solanBored4 = {"S04AN-SOL-004", 1, 1, 1, 0, 0, 146, 397};
static Anim solanBored5 = {"S04AN-SOL-005", 1, 1, 1, 0, 0, 141, 389};
static Anim solanBored6 = {"S04AN-SOL-006", 1, 1, 1, 0, 0, 156, 397};
static Anim solanBored7 = {"S04AN-SOL-007", 1, 1, 1, 0, 0, 156, 397};
static Anim solanBored8 = {"S04AN-SOL-008", 1, 1, 1, 0, 0, 150, 397};
static Anim solanBored9 = {"S04AN-SOL-009", 1, 1, 1, 0, 0, 146, 397};
static Anim solanBored10 = {"S04AN-SOL-010", 1, 1, 1, 0, 0, 125, 397};
static Anim solanBored11 = {"S04AN-SOL-011", 1, 1, 1, 0, 0, 136, 397};
static Anim solanBored12 = {"S04AN-SOL-014", 1, 1, 1, 0, 0, 152, 393};
static Anim *ludvigBored[] = {&ludvigBored1, &ludvigBored2, &ludvigBored3, &ludvigBored4, &ludvigBored5, NULL};
static Anim *solanBored[] = {&solanBored1, &solanBored2, &solanBored3, &solanBored4, &solanBored5, &solanBored6,
    &solanBored7, &solanBored8, &solanBored9, &solanBored10, &solanBored11, &solanBored12, NULL};
static Anim ludvigStill1 = {"S04AN-LUD-017", 1, 1, 1, 0, 0, 400, 351};
static Anim ludvigStill2 = {"S04AN-LUD-B01", 1, 1, 1, 0, 0, 400, 351};
static Anim ludvigStill3 = {"S04AN-LUD-B01b", 1, 1, 1, 0, 0, 400, 351};
static Anim solanStill1 = {"S04AN-SOL-021", 1, 1, 1, 0, 0, 155, 397};
static Anim solanStill2 = {"S04AN-SOL-022", 1, 1, 1, 0, 0, 156, 397};
static Anim solanStill3 = {"S04AN-SOL-023", 1, 1, 1, 0, 0, 156, 401};
static Anim solanStill4 = {"S04AN-SOL-024", 1, 1, 1, 0, 0, 156, 401};
static Anim solanStill5 = {"S04AN-SOL-025", 1, 1, 1, 0, 0, 156, 401};
static Anim solanStill6 = {"S04AN-SOL-026", 1, 1, 1, 0, 0, 156, 401};
static Anim *ludvigStill[] = {&ludvigStill1, &ludvigStill2, &ludvigStill3, NULL};
static Anim *solanStill[] = {&solanStill1, &solanStill2, &solanStill3, &solanStill4, &solanStill5, &solanStill6, NULL};
static HotspotCursor cursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_HOPSCOTCH, CURSOR_subgame},
    {HOTSPOT_AUDIOPAIRS, CURSOR_subgame},
    {HOTSPOT_WHACKAMOLE, CURSOR_subgame},
    {HOTSPOT_CHIMNEY, CURSOR_character},
    {HOTSPOT_STEPS, CURSOR_character},
    {HOTSPOT_WINDOW, CURSOR_character},
    {HOTSPOT_LADDER, CURSOR_character},
    {HOTSPOT_SHED_WINDOW, CURSOR_character},
    {HOTSPOT_WALL_BOX, CURSOR_character},
    {HOTSPOT_DOOR_HANDLE, CURSOR_character},
    {HOTSPOT_TRIKE, CURSOR_character},
    {HOTSPOT_KNOB, CURSOR_character},
    {HOTSPOT_PROPELLER, CURSOR_character},
    {HOTSPOT_DRAWING, CURSOR_character},
    {HOTSPOT_CHALK, CURSOR_character},
    {HOTSPOT_LUDVIG, CURSOR_character},
    {HOTSPOT_SOLAN, CURSOR_character},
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
    {114, CURSOR_factopedia},
    {115, CURSOR_factopedia},
    {116, CURSOR_factopedia},
    {-1, CURSOR_default},
};

Scene HOUSE_scene = {
    SCENE_STORY, "house", "menu", "house:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, house_HandleEvent, 0};

static int windowDrawn;
static int windowMask;
static int propellerDrawn;
static int propellerMask;
static int drawingDrawn;
static int drawingMask;
static int audioPairsHotspot;
static Timer *introTimer;

static int house_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        house_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        house_End();
        break;
    case EVENT_MOUSE_DOWN:
        house_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        house_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        house_KeyPress(event->position);
        break;
    case EVENT_ANIM_FINISHED:
        house_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        house_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void house_Begin(intptr_t data)
{
    int found;

    MUSIC_Play("track4", 1);
    MUSIC_StartAmbient();
    windowDrawn = 0;
    propellerDrawn = 0;
    drawingDrawn = 0;
    FACT_Load();
    SUBTITLE_Load();
    ANIMSEQ_Init();
    audioPairsHotspot = 0;
    ANIMSEQ_AddActor(SOLAN, HOTSPOT_SOLAN);
    ANIMSEQ_SetSequence(SOLAN, solanStill, ANIMSEQ_STILL);
    ANIMSEQ_SetSequence(SOLAN, solanBored, ANIMSEQ_BORED);
    ANIMSEQ_SetSequence(SOLAN, solanClicked, ANIMSEQ_CLICKED);
    ANIMSEQ_AddActor(LUDVIG, HOTSPOT_LUDVIG);
    ANIMSEQ_SetSequence(LUDVIG, ludvigStill, ANIMSEQ_STILL);
    ANIMSEQ_SetSequence(LUDVIG, ludvigBored, ANIMSEQ_BORED);
    ANIMSEQ_SetSequence(LUDVIG, ludvigClicked, ANIMSEQ_CLICKED);
    audioPairsHotspot = HOTSPOT_AUDIOPAIRS;
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    if (!AWARDDLG_IsSceneUnlocked(ANAGLYPH_SCENE))
        SCENE_AddAnim(&glasses, -1, -1, ITEM_Z);
    if (!data) {
        EVENT_SetCursor(CURSOR_none);
        introTimer = EVENT_AddTimer(EVENT_GetTime() + INTRO_DELAY, 0, TIMER_INTRO);
    } else {
        SCENE_PlayAnim(&windmill);
        ANIMSEQ_Reset();
    }
}

static void house_AnimFinished(Anim *anim)
{
    if (anim == &narrator)
        SCENE_RemoveAnim(anim);
}

static void house_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HOPSCOTCH:
        GAME_SetScene("hopscotch", 0);
        break;
    case HOTSPOT_WHACKAMOLE:
        GAME_SetScene("whackamole", 0);
        break;
    case HOTSPOT_LADDER:
        ANIMSEQ_PlayAnim(&ladder);
        break;
    case HOTSPOT_STEPS:
        ANIMSEQ_PlayAnim(&steps);
        break;
    case HOTSPOT_SHED_WINDOW:
        ANIMSEQ_PlayAnim(&shedWindow);
        break;
    case HOTSPOT_CHIMNEY:
        ANIMSEQ_PlayAnim(&smoke);
        break;
    case HOTSPOT_WALL_BOX:
        ANIMSEQ_PlayAnim(&wallBox);
        break;
    case HOTSPOT_DOOR_HANDLE:
        ANIMSEQ_PlayAnim(&doorHandle);
        break;
    case HOTSPOT_PROPELLER:
        switch (BAG_Draw(&propellerDrawn, &propellerMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&propeller1);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&propeller2);
            break;
        }
        break;
    case HOTSPOT_KNOB:
        ANIMSEQ_PlayAnim(&knob);
        break;
    case HOTSPOT_TRIKE:
        ANIMSEQ_PlayAnim(&trike);
        break;
    case HOTSPOT_WINDOW:
        switch (BAG_Draw(&windowDrawn, &windowMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&window1);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&window3);
            break;
        }
        break;
    case HOTSPOT_CHALK:
        ANIMSEQ_PlayAnim(&chalk);
        break;
    case HOTSPOT_DRAWING:
        switch (BAG_Draw(&drawingDrawn, &drawingMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&drawing1);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&drawing2);
            break;
        }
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
    default:
        if (hotspot == audioPairsHotspot)
            GAME_SetScene("audiopairs", 0);
        break;
    }
}

static void house_KeyPress(int key)
{
    if (key == ' ') {
        if (SCENE_IsAdded(&narrator))
            SCENE_RemoveAnim(&narrator);
        if (!SCENE_IsPlaying(&windmill))
            SCENE_PlayAnim(&windmill);
        if (introTimer)
            EVENT_RemoveTimer(introTimer);
        introTimer = NULL;
    }
}

static void house_Timer(int position, intptr_t timer)
{
    switch (timer) {
    case TIMER_INTRO:
        SCENE_PlayAnim(&narrator);
        ANIMSEQ_Play(story);
        introTimer = EVENT_AddTimer(EVENT_GetTime() + WINDMILL_DELAY, 0, TIMER_WINDMILL);
        break;
    case TIMER_WINDMILL:
        if (!SCENE_IsPlaying(&windmill))
            SCENE_PlayAnim(&windmill);
        break;
    }
}

static void house_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("tvroom", "desk", NULL);
}

static void house_End(void)
{
    if (introTimer) {
        EVENT_RemoveTimer(introTimer);
        introTimer = NULL;
    }
}
