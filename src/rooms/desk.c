#include "rooms/desk.h"

#include <time.h>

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
#include "engine/player.h"
#include "engine/profile.h"
#include "gui/subtitle.h"

#define SOLAN 0x01
#define LUDVIG 0x02
#define REODOR 0x04
#define DATA_CAR_PART 0
#define DATA_POTTY_VISITS 1
#define ITEM_Z -10
#define VARIANT_COUNT 3
#define CLOCK_INTERVAL 1000
#define REMINDER_DELAY 10000

enum {
    HOTSPOT_SOLAN = 1,
    HOTSPOT_LUDVIG,
    HOTSPOT_REODOR,
    HOTSPOT_SOCKS = 51,
    HOTSPOT_FLOWERS = 53,
    HOTSPOT_PAINTS,
    HOTSPOT_CAR_PART,
    HOTSPOT_WORKBENCH = 101,
    HOTSPOT_MANTELPIECE,
    HOTSPOT_TYRE,
    HOTSPOT_PLANKS,
    HOTSPOT_PENDULUM = 106,
    HOTSPOT_HOOK = 108,
    HOTSPOT_BRIEFCASE = 110,
    HOTSPOT_EXTINGUISHER = 113,
    HOTSPOT_CUPBOARD = 115,
    HOTSPOT_BOTTLE,
    HOTSPOT_JAR,
    HOTSPOT_ARC,
    HOTSPOT_CLOCK,
    HOTSPOT_POTTY,
    HOTSPOT_BEARSKIN
};

typedef enum {
    TIMER_CLOCK,
    TIMER_REMINDER
} DeskTimer;

static int desk_HandleEvent(Event *event);
static void desk_Begin(intptr_t data);
static void desk_UpdateClock(void);
static void desk_MouseDown(int hotspot, int x, int y);
static void desk_RemoveTimer(void);
static void desk_RightMouseDown(int hotspot, int x, int y);
static void desk_KeyPress(int key);
static void desk_AnimFinished(Anim *anim);
static void desk_SequenceFinished(Anim **anims);
static void desk_Timer(int position, intptr_t timer);
static void desk_Navigate(int button);

static Anim welcomeNarrator = {"S02AN-NAR-001", 1};
static Anim pottyNarrator = {"S02AN-NAR-002", 1};
static Anim welcome1 = {"S02AN-SS-001a", 1, 1, 1, 0, 0, 0, 304, 0, SOLAN};
static Anim welcome2 = {"S02AN-SS-001b", 1, 1, 1, 0, 0, 281, 268, 0, SOLAN | LUDVIG | REODOR};
static Anim welcome3 = {"S02AN-SS-001c", 1, 1, 1, 0, 0, 46, 311, 0, SOLAN | LUDVIG};
static Anim welcome4 = {"S02AN-SS-001d", 1, 1, 1, 0, 0, 553, 319, 0, LUDVIG};
static Anim welcome5 = {"S02AN-SS-001e", 1, 1, 1, 0, 0, 559, 319, 0, LUDVIG};
static Anim *welcome[] = {&welcome1, &welcome2, &welcome3, &welcome4, &welcome5, NULL};
static Anim clip003a = {"S02AN-SS-003a", 1, 1, 1, 0, 0, 450, 268, 0, LUDVIG | REODOR};
static Anim clip004a = {"S02AN-SS-004a", 1, 1, 1, 0, 0, 557, 318, 0, LUDVIG};
static Anim clip004b = {"S02AN-SS-004b", 1, 1, 1, 0, 0, 450, 265, 0, LUDVIG | REODOR};
static Anim clip004c = {"S02AN-SS-004c", 1, 1, 1, 0, 0, 558, 318, 0, LUDVIG};
static Anim clip005a1 = {"S02AN-SS-005a1", 1, 1, 1, 0, 0, 449, 269, 0, LUDVIG | REODOR};
static Anim clip005a2 = {"S02AN-SS-005a2", 1, 0, 0, 0, 0, 0, 0, 0, LUDVIG};
static Anim clip005b = {"S02AN-SS-005b", 1, 1, 1, 0, 0, 449, 271, 0, LUDVIG | REODOR};
static Anim clip005c = {"S02AN-SS-005c", 1, 1, 1, 0, 0, 558, 319, 0, LUDVIG};
static Anim clip003c = {"S02AN-SS-003c", 1, 1, 1, 0, 0, 450, 268, 0, LUDVIG | REODOR};
static Anim clip006a = {"S02AN-SS-006a", 1, 1, 1, 0, 0, 560, 309, 0, LUDVIG};
static Anim clip006b = {"S02AN-SS-006b", 1, 1, 1, 0, 0, 450, 265, 0, LUDVIG | REODOR};
static Anim clip004b2 = {"S02AN-SS-004b2", 1, 0, 0, 0, 0, 0, 0, 0, LUDVIG};
static Anim *workbench1[] = {&clip003a, &clip004a, &clip004b, &clip004b2, &clip004c, NULL};
static Anim *workbench3[] = {&clip005a1, &clip005a2, &clip005b, &clip004b2, &clip005c, NULL};
static Anim *workbench2[] = {&clip003c, &clip006a, &clip006b, &clip004b2, &clip004c, NULL};
static Anim potty = {"S02AN-SS-007a", 1, 1, 1, 0, 0, 0, 268, 0, LUDVIG | REODOR};
static Anim afterPotty = {"S02AN-SS-007b", 1, 1, 1, 0, 0, 0, 320, 0, LUDVIG};
static Anim clip011a = {"S02AN-SS-011a", 1, 1, 1, 0, 0, 25, 238, 0, SOLAN | LUDVIG | REODOR};
static Anim clip010 = {"S02AN-SS-010", 1, 1, 1, 0, 0, 25, 239, 0, SOLAN};
static Anim clip011b = {"S02AN-SS-011b", 1, 1, 1, 0, 0, 25, 110, 0, SOLAN | LUDVIG | REODOR};
static Anim clip014 = {"S02AN-SS-014", 1, 1, 1, 0, 0, 25, 237, 0, SOLAN};
static Anim clip012a = {"S02AN-SS-012a", 1, 1, 1, 0, 0, 25, 238, 0, SOLAN | LUDVIG | REODOR};
static Anim clip012b = {"S02AN-SS-012b", 1, 1, 1, 0, 0, 25, 74, 0, SOLAN | LUDVIG | REODOR};
static Anim clip013a = {"S02AN-SS-013a", 1, 1, 1, 0, 0, 25, 238, 0, SOLAN | LUDVIG | REODOR};
static Anim clip013b = {"S02AN-SS-013b", 1, 1, 1, 0, 0, 0, 121, 0, SOLAN | LUDVIG | REODOR};
static Anim *mantelpiece1[] = {&clip010, &clip011a, &clip011b, &clip014, NULL};
static Anim *mantelpiece2[] = {&clip010, &clip012a, &clip012b, &clip014, NULL};
static Anim *mantelpiece3[] = {&clip010, &clip013a, &clip013b, &clip014, NULL};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 524, 179};
static Anim minuteHand = {"long", 1, 1, 1, 0, 0, 642, 212, 0, 0, -11};
static Anim hourHand = {"short", 1, 1, 1, 0, 0, 642, 212, 0, 0, -10};
static Anim arc = {"arc", 1, 0, 0, 0, 0, 0, 0, 1};
static Anim chime = {"chime", 1, 0, 0, 0, 0, 0, 0, 1};
static Anim bear = {"bear", 1};
static Anim pendulum = {"S02AN-SS-017", 1, 1, 1, 0, 0, 633, 260};
static Anim extinguisher = {"S02AN-SS-024", 1, 1, 1, 0, 0, 128, 283};
static Anim cupboardDoor = {"S02AN-SS-026", 1, 1, 1, 0, 0, 566, 197};
static Anim jar = {"S02AN-SS-028", 1, 1, 1, 0, 0, 470, 312};
static Anim briefcase1 = {"S02AN-SS-021", 1, 1, 1, 0, 0, 109, 115};
static Anim briefcase2 = {"S02AN-SS-022", 1, 1, 1, 0, 0, 108, 111};
static Anim briefcase3 = {"S02AN-SS-023", 1, 1, 1, 0, 0, 101, 103};
static Anim hook1 = {"S02AN-SS-019", 1, 1, 1, 0, 0, 0, 198};
static Anim hook2 = {"S02AN-SS-019a", 1, 1, 1, 0, 0, 0, 226};
static Anim hook3 = {"S02AN-SS-020", 1, 1, 1, 0, 0, 0, 222};
static Anim *hook[] = {&hook1, &hook2, &hook3, NULL};
static Anim tyre = {"S02AN-SS-015", 1, 1, 1, 0, 0, 17, 172, 0, SOLAN | LUDVIG | REODOR};
static Anim planks = {"S02AN-SS-016", 1, 1, 1, 0, 0, 445, 316, 0, LUDVIG};
static Anim bottle = {"S02AN-SS-027", 1, 1, 1, 0, 0, 401, 263, 0, REODOR};
static Anim solanStill1 = {"S02AN-SOL-020", 1, 1, 1, 0, 0, 51, 327};
static Anim solanStill2 = {"S02AN-SOL-022", 1, 1, 1, 0, 0, 49, 327};
static Anim solanStill3 = {"S02AN-SOL-024", 1, 1, 1, 0, 0, 44, 323};
static Anim solanStill4 = {"S02AN-SOL-026", 1, 1, 1, 0, 0, 50, 327};
static Anim solanStill5 = {"S02AN-SOL-027", 1, 1, 1, 0, 0, 51, 327};
static Anim solanStill6 = {"S02AN-SOL-028", 1, 1, 1, 0, 0, 50, 327};
static Anim *solanStill[] = {&solanStill1, &solanStill2, &solanStill3, &solanStill4, &solanStill5, &solanStill6, NULL};
static Anim solanClicked1 = {"S02AN-SOL-001", 1, 1, 1, 0, 0, 45, 319};
static Anim solanBored1 = {"S02AN-SOL-002", 1, 1, 1, 0, 0, 31, 321};
static Anim solanBored2 = {"S02AN-SOL-003", 1, 1, 1, 0, 0, 32, 320};
static Anim solanBored3 = {"S02AN-SOL-004", 1, 1, 1, 0, 0, 38, 324};
static Anim *solanBored[] = {&solanBored1, &solanBored2, &solanBored3, NULL};
static Anim solanClicked2 = {"S02AN-SOL-005", 1, 1, 1, 0, 0, 30, 323};
static Anim solanClicked3 = {"S02AN-SOL-006", 1, 1, 1, 0, 0, 41, 327};
static Anim solanClicked4 = {"S02AN-SOL-007", 1, 1, 1, 0, 0, 15, 320};
static Anim solanClicked5 = {"S02AN-SOL-008", 1, 1, 1, 0, 0, 26, 321};
static Anim solanClicked6 = {"S02AN-SOL-010", 1, 1, 1, 0, 0, 37, 324};
static Anim solanClicked7 = {"S02AN-SOL-011", 1, 1, 1, 0, 0, 42, 319};
static Anim solanClicked8 = {"S02AN-SOL-012", 1, 1, 1, 0, 0, 50, 327};
static Anim solanClicked9 = {"S02AN-SOL-013", 1, 1, 1, 0, 0, 0, 324, 0, SOLAN, 11};
static Anim solanClicked10 = {"S02AN-SOL-014", 1, 1, 1, 0, 0, 22, 317};
static Anim *solanClicked[] = {&solanClicked1, &solanClicked2, &solanClicked3, &solanClicked4, &solanClicked5,
    &solanClicked6, &solanClicked7, &solanClicked8, &solanClicked9, &solanClicked10, NULL};
static Anim ludvigStill1 = {"S02AN-LUD-019", 1, 1, 1, 0, 0, 559, 319};
static Anim ludvigStill2 = {"S02AN-LUD-021", 1, 1, 1, 0, 0, 559, 319};
static Anim ludvigStill3 = {"S02AN-LUD-022", 1, 1, 1, 0, 0, 559, 319};
static Anim ludvigStill4 = {"S02AN-LUD-023", 1, 1, 1, 0, 0, 559, 319};
static Anim ludvigStill5 = {"S02AN-LUD-024", 1, 1, 1, 0, 0, 559, 315};
static Anim *ludvigStill[] = {&ludvigStill1, &ludvigStill2, &ludvigStill3, &ludvigStill4, &ludvigStill5, NULL};
static Anim ludvigBored1 = {"S02AN-LUD-001", 1, 1, 1, 0, 0, 560, 319};
static Anim ludvigBored3 = {"S02AN-LUD-003", 1, 1, 1, 0, 0, 556, 316};
static Anim ludvigBored4 = {"S02AN-LUD-004", 1, 1, 1, 0, 0, 553, 312};
static Anim ludvigBored2 = {"S02AN-LUD-025", 1, 1, 1, 0, 0, 561, 315};
static Anim *ludvigBored[] = {&ludvigBored1, &ludvigBored2, &ludvigBored3, &ludvigBored4, &ludvigBored2, NULL};
static Anim ludvigClicked1 = {"S02AN-LUD-006", 1, 1, 1, 0, 0, 554, 315};
static Anim ludvigClicked2 = {"S02AN-LUD-007", 1, 1, 1, 0, 0, 556, 315};
static Anim ludvigClicked3 = {"S02AN-LUD-009", 1, 1, 1, 0, 0, 558, 319};
static Anim ludvigClicked4 = {"S02AN-LUD-010", 1, 1, 1, 0, 0, 558, 319};
static Anim *ludvigClicked[] = {&ludvigClicked1, &ludvigClicked2, &ludvigClicked3, &ludvigClicked4, NULL};
static Anim reodorStill1 = {"S02AN-ROD-001", 1, 1, 1, 0, 0, 450, 271};
static Anim reodorStill2 = {"S02AN-ROD-014", 1, 1, 1, 0, 0, 449, 271};
static Anim reodorStill3 = {"S02AN-ROD-015", 1, 1, 1, 0, 0, 449, 271};
static Anim reodorStill4 = {"S02AN-ROD-017", 1, 1, 1, 0, 0, 449, 268};
static Anim *reodorStill[] = {&reodorStill1, &reodorStill2, &reodorStill3, &reodorStill4, NULL};
static Anim reodorBored1 = {"S02AN-ROD-002", 1, 1, 1, 0, 0, 448, 271};
static Anim reodorBored2 = {"S02AN-ROD-004", 1, 1, 1, 0, 0, 449, 267};
static Anim reodorBored3 = {"S02AN-ROD-008", 1, 1, 1, 0, 0, 449, 267};
static Anim reodorBored4 = {"S02AN-ROD-009", 1, 1, 1, 0, 0, 450, 271};
static Anim reodorBored5 = {"S02AN-ROD-010", 1, 1, 1, 0, 0, 450, 253};
static Anim reodorBored6 = {"S02AN-ROD-011", 1, 1, 1, 0, 0, 449, 267};
static Anim reodorBored7 = {"S02AN-ROD-012", 1, 1, 1, 0, 0, 450, 267};
static Anim reodorBored8 = {"S02AN-ROD-013", 1, 1, 1, 0, 0, 449, 266};
static Anim reodorBored9 = {"S02AN-ROD-018", 1, 1, 1, 0, 0, 448, 267};
static Anim reodorBored10 = {"S02AN-ROD-020", 1, 1, 1, 0, 0, 440, 267};
static Anim *reodorBored[] = {&reodorBored1, &reodorBored2, &reodorBored3, &reodorBored4, &reodorBored5, &reodorBored6,
    &reodorBored7, &reodorBored8, &reodorBored9, &reodorBored10, NULL};
static Anim reodorClicked1 = {"S02AN-ROD-003", 1, 1, 1, 0, 0, 446, 271};
static Anim reodorClicked2 = {"S02AN-ROD-005", 1, 1, 1, 0, 0, 410, 267};
static Anim reodorClicked3 = {"S02AN-ROD-006", 1, 1, 1, 0, 0, 379, 267};
static Anim reodorClicked4 = {"S02AN-ROD-019", 1, 1, 1, 0, 0, 424, 271};
static Anim *reodorClicked[] = {&reodorClicked1, &reodorClicked2, &reodorClicked3, &reodorClicked4, NULL};
static HotspotCursor cursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_SOLAN, CURSOR_character},
    {HOTSPOT_LUDVIG, CURSOR_character},
    {HOTSPOT_REODOR, CURSOR_character},
    {HOTSPOT_WORKBENCH, CURSOR_character},
    {HOTSPOT_MANTELPIECE, CURSOR_character},
    {HOTSPOT_TYRE, CURSOR_character},
    {HOTSPOT_PLANKS, CURSOR_character},
    {HOTSPOT_PENDULUM, CURSOR_character},
    {HOTSPOT_HOOK, CURSOR_character},
    {HOTSPOT_BRIEFCASE, CURSOR_character},
    {HOTSPOT_EXTINGUISHER, CURSOR_character},
    {HOTSPOT_CUPBOARD, CURSOR_character},
    {HOTSPOT_BOTTLE, CURSOR_character},
    {HOTSPOT_JAR, CURSOR_character},
    {HOTSPOT_CLOCK, CURSOR_sound},
    {HOTSPOT_BEARSKIN, CURSOR_sound},
    {151, CURSOR_factopedia},
    {152, CURSOR_factopedia},
    {153, CURSOR_factopedia},
    {154, CURSOR_factopedia},
    {155, CURSOR_factopedia},
    {156, CURSOR_factopedia},
    {157, CURSOR_factopedia},
    {158, CURSOR_factopedia},
    {159, CURSOR_factopedia},
    {160, CURSOR_factopedia},
    {161, CURSOR_factopedia},
    {162, CURSOR_factopedia},
    {163, CURSOR_factopedia},
    {164, CURSOR_factopedia},
    {165, CURSOR_factopedia},
    {166, CURSOR_factopedia},
    {167, CURSOR_factopedia},
    {168, CURSOR_factopedia},
    {169, CURSOR_factopedia},
    {HOTSPOT_SOCKS, CURSOR_subgame},
    {HOTSPOT_FLOWERS, CURSOR_activity},
    {HOTSPOT_PAINTS, CURSOR_activity},
    {HOTSPOT_POTTY, CURSOR_character},
    {-1, CURSOR_default},
};

Scene DESK_scene = {
    SCENE_STORY, "desk", "menu", "desk:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, desk_HandleEvent, 0};

static int workbenchDrawn;
static int workbenchMask;
static int mantelpieceDrawn;
static int mantelpieceMask;
static int briefcaseDrawn;
static int briefcaseMask;
static int pottyVisits;
static int sockHotspot;
static Timer *narratorTimer;

static int desk_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        desk_Begin(event->data);
        break;
    case EVENT_MOUSE_DOWN:
        desk_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        desk_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        desk_KeyPress(event->position);
        break;
    case EVENT_NAVIGATE:
        desk_Navigate(event->position);
        return 1;
    case EVENT_ANIM_FINISHED:
        desk_AnimFinished((Anim *)event->data);
        break;
    case EVENT_SEQUENCE_FINISHED:
        desk_SequenceFinished((Anim **)event->data);
        break;
    case EVENT_TIMER:
        desk_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void desk_Begin(intptr_t data)
{
    int found;

    MUSIC_Play("track2", 1);
    workbenchDrawn = 0;
    mantelpieceDrawn = 0;
    briefcaseDrawn = 0;
    pottyVisits = 0;
    narratorTimer = NULL;
    PROFILE_GetSectionData(DATA_POTTY_VISITS, &pottyVisits, sizeof(pottyVisits));
    sockHotspot = 0;
    FACT_Load();
    ANIMSEQ_Init();
    SUBTITLE_Load();
    ANIMSEQ_AddActor(SOLAN, HOTSPOT_SOLAN);
    ANIMSEQ_SetZ(SOLAN, 5);
    ANIMSEQ_SetSequences(SOLAN, solanStill, solanBored, solanClicked);
    ANIMSEQ_AddActor(LUDVIG, HOTSPOT_LUDVIG);
    ANIMSEQ_SetZ(LUDVIG, 10);
    ANIMSEQ_SetSequences(LUDVIG, ludvigStill, ludvigBored, ludvigClicked);
    ANIMSEQ_AddActor(REODOR, HOTSPOT_REODOR);
    ANIMSEQ_SetSequences(REODOR, reodorStill, reodorBored, reodorClicked);
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    sockHotspot = HOTSPOT_SOCKS;
    switch (data) {
    case DESK_ENTER_BACK:
        ANIMSEQ_Reset();
        break;
    case DESK_ENTER_FROM_POTTY:
        ANIMSEQ_Start(SOLAN, ANIMSEQ_STILL);
        ANIMSEQ_Start(REODOR, ANIMSEQ_STILL);
        ANIMSEQ_PlayAnim(&afterPotty);
        break;
    default:
        ANIMSEQ_Start(REODOR, ANIMSEQ_STILL);
        ANIMSEQ_Play(welcome);
        break;
    }
    desk_UpdateClock();
    EVENT_AddTimer(EVENT_GetTime() + CLOCK_INTERVAL, CLOCK_INTERVAL, TIMER_CLOCK);
}

static void desk_UpdateClock(void)
{
    struct tm date;
    int frame;
    Player *player;

    EVENT_GetDate(NULL, &date);
    frame = date.tm_min;
    if (!SCENE_IsAdded(&minuteHand))
        SCENE_AddAnim(&minuteHand, -1, -1, minuteHand.defaultZ);
    player = minuteHand.player;
    if (frame != PLAYER_GetFrame(player)) {
        PLAYER_ShowFrame(player, frame);
        SCENE_InvalidateAnim(&minuteHand, NULL);
    }
    frame = date.tm_hour % 12 * 5 + date.tm_min / 12;
    if (!SCENE_IsAdded(&hourHand))
        SCENE_AddAnim(&hourHand, -1, -1, hourHand.defaultZ);
    player = hourHand.player;
    if (frame != PLAYER_GetFrame(player)) {
        PLAYER_ShowFrame(player, frame);
        SCENE_InvalidateAnim(&hourHand, NULL);
    }
}

static void desk_MouseDown(int hotspot, int x, int y)
{
    desk_RemoveTimer();
    switch (hotspot) {
    case HOTSPOT_WORKBENCH:
        switch (BAG_Draw(&workbenchDrawn, &workbenchMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_Play(workbench1);
            break;
        case 1:
            ANIMSEQ_Play(workbench2);
            break;
        case 2:
            ANIMSEQ_Play(workbench3);
            break;
        }
        break;
    case HOTSPOT_MANTELPIECE:
        switch (BAG_Draw(&mantelpieceDrawn, &mantelpieceMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_Play(mantelpiece1);
            break;
        case 1:
            ANIMSEQ_Play(mantelpiece2);
            break;
        case 2:
            ANIMSEQ_Play(mantelpiece3);
            break;
        }
        break;
    case HOTSPOT_TYRE:
        ANIMSEQ_PlayAnim(&tyre);
        break;
    case HOTSPOT_PLANKS:
        ANIMSEQ_PlayAnim(&planks);
        break;
    case HOTSPOT_PENDULUM:
        ANIMSEQ_PlayAnim(&pendulum);
        break;
    case HOTSPOT_HOOK:
        ANIMSEQ_Play(hook);
        break;
    case HOTSPOT_BRIEFCASE:
        switch (BAG_Draw(&briefcaseDrawn, &briefcaseMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&briefcase1);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&briefcase2);
            break;
        case 2:
            ANIMSEQ_PlayAnim(&briefcase3);
            break;
        }
        break;
    case HOTSPOT_EXTINGUISHER:
        ANIMSEQ_PlayAnim(&extinguisher);
        break;
    case HOTSPOT_CUPBOARD:
        ANIMSEQ_PlayAnim(&cupboardDoor);
        break;
    case HOTSPOT_BOTTLE:
        ANIMSEQ_PlayAnim(&bottle);
        break;
    case HOTSPOT_JAR:
        ANIMSEQ_PlayAnim(&jar);
        break;
    case HOTSPOT_ARC:
        ANIMSEQ_PlayAnim(&arc);
        break;
    case HOTSPOT_CLOCK:
        ANIMSEQ_PlayAnim(&chime);
        break;
    case HOTSPOT_BEARSKIN:
        ANIMSEQ_PlayAnim(&bear);
        break;
    case HOTSPOT_POTTY:
        ANIMSEQ_PlayAnim(&potty);
        break;
    case HOTSPOT_FLOWERS:
        GAME_SetScene("bouquet", 0);
        break;
    case HOTSPOT_PAINTS:
        GAME_SetScene("colorfill", 0);
        break;
    case HOTSPOT_CAR_PART: {
        int found = 1;

        PROFILE_SetSectionData(DATA_CAR_PART, &found, sizeof(found));
        AWARDDLG_ShowHidden();
        SCENE_RemoveAnim(&carPart);
        break;
    }
    default:
        if (hotspot == sockHotspot)
            GAME_SetScene("sockdrawer", 0);
        break;
    }
}

static void desk_RemoveTimer(void)
{
    if (narratorTimer) {
        EVENT_RemoveTimer(narratorTimer);
        narratorTimer = NULL;
    }
}

static void desk_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("house", "yard", NULL);
}

static void desk_KeyPress(int key)
{
    desk_RemoveTimer();
    if (key == ' ') {
        if (SCENE_IsAdded(&welcomeNarrator))
            SCENE_RemoveAnim(&welcomeNarrator);
        if (SCENE_IsAdded(&pottyNarrator))
            SCENE_RemoveAnim(&pottyNarrator);
    }
}

static void desk_AnimFinished(Anim *anim)
{
    if (anim == &potty) {
        pottyVisits++;
        PROFILE_SetSectionData(DATA_POTTY_VISITS, &pottyVisits, sizeof(pottyVisits));
        GAME_SetScene("pee", 0);
    }
}

static void desk_SequenceFinished(Anim **anims)
{
    if (anims == welcome) {
        Visit visit = {0};

        PROFILE_GetVisit(PROFILE_GetSection(), &visit);
        if (visit.count <= 1)
            narratorTimer = EVENT_AddTimer(EVENT_GetTime() + REMINDER_DELAY, 0, TIMER_REMINDER);
    }
}

static void desk_Timer(int position, intptr_t timer)
{
    switch (timer) {
    case TIMER_REMINDER:
        ANIMSEQ_PlayAnim(&welcomeNarrator);
        narratorTimer = NULL;
        break;
    default:
        desk_UpdateClock();
        break;
    }
}

static void desk_Navigate(int button)
{
    if (button == NAVIGATE_NEXT && pottyVisits <= 0) {
        NAVIGATE_Close();
        ANIMSEQ_PlayAnim(&pottyNarrator);
        pottyVisits++;
        PROFILE_SetSectionData(DATA_POTTY_VISITS, &pottyVisits, sizeof(pottyVisits));
    } else {
        NAVIGATE_Go(button);
    }
}
