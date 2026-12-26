#include "rooms/garage.h"

#include "dialogs/awarddlg.h"
#include "dialogs/fact.h"
#include "dialogs/navigate.h"
#include "engine/animseq.h"
#include "engine/bag.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "gui/subtitle.h"

#define SOLAN 0x01
#define LUDVIG 0x02
#define REODOR 0x04
#define DATA_CAR_PART 0
#define ITEM_Z -10
#define VARIANT_COUNT 2

enum {
    HOTSPOT_BICYCLE = 1,
    HOTSPOT_ACID,
    HOTSPOT_PUMP,
    HOTSPOT_WALL_WHEEL,
    HOTSPOT_ENGINE,
    HOTSPOT_COG_RACK,
    HOTSPOT_GRINDER,
    HOTSPOT_TURNTABLE,
    HOTSPOT_WINDOW,
    HOTSPOT_REODOR,
    HOTSPOT_SOLAN,
    HOTSPOT_LUDVIG,
    HOTSPOT_SPROCKET = 20,
    HOTSPOT_WHEEL,
    HOTSPOT_SINK,
    HOTSPOT_FRONT_SPRING,
    HOTSPOT_REAR_SPRING,
    HOTSPOT_HUBCAP,
    HOTSPOT_SEAT,
    HOTSPOT_CAR_PART
};

static int garage_HandleEvent(Event *event);
static void garage_Begin(intptr_t data);
static void garage_MouseDown(int hotspot, int x, int y);
static void garage_RightMouseDown(int hotspot, int x, int y);

static Anim welcome = {"S06AN-SS-001", 1, 1, 1, 0, 0, 150, 135, 0, SOLAN | LUDVIG | REODOR};
static Anim frontSpring = {"S06AN-SS-002", 1, 1, 1, 0, 0, 155, 242, 0, SOLAN | LUDVIG};
static Anim hubcap = {"S06AN-SS-003", 1, 1, 1, 0, 0, 0, 144, 0, SOLAN | LUDVIG | REODOR};
static Anim wheel = {"S06AN-SS-004", 1, 1, 1, 0, 0, 372, 144, 0, REODOR};
static Anim sprocket = {"S06AN-SS-005", 1, 1, 1, 0, 0, 419, 145, 0, REODOR};
static Anim seat = {"S06AN-SS-007", 1, 1, 1, 0, 0, 165, 133, 0, SOLAN | LUDVIG | REODOR};
static Anim sink1 = {"S06AN-SS-008a", 1, 1, 1, 0, 0, 589, 242, 0, LUDVIG};
static Anim sink2 = {"S06AN-SS-008b", 1, 1, 1, 0, 0, 80, 144, 0, SOLAN | LUDVIG | REODOR};
static Anim rearSpring1 = {"S06AN-SS-009a", 1, 1, 1, 0, 0, 165, 141, 0, SOLAN | LUDVIG | REODOR};
static Anim rearSpring2 = {"S06AN-SS-009b", 1, 1, 1, 0, 0, 166, 141, 0, SOLAN | LUDVIG | REODOR};
static Anim acid = {"acid", 1, 1, 1, 0, 0, 0, 271, 0, 0, -10};
static Anim polish = {"polish", 1, 1, 1, 0, 0, 350, 99, 0, 0, -10};
static Anim pump = {"pump", 1, 1, 1, 0, 0, 0, 213, 0, 0, -10};
static Anim turntable = {"turntable", 1, 1, 1, 0, 0, 372, 95, 0, 0, -10};
static Anim cog1 = {"cog1", 1, 1, 1, 0, 0, 0, 64, 0, 0, -10};
static Anim cog2 = {"cog2", 1, 1, 1, 0, 0, 252, 70, 0, 0, -10};
static Anim engine = {"engine", 1, 1, 1, 0, 0, 51, 106, 0, 0, -10};
static Anim ludvigStill1 = {"S06AN-LUD-B01", 1, 1, 1, 0, 0, 599, 241};
static Anim ludvigStill2 = {"S06AN-LUD-B02", 1, 1, 1, 0, 0, 599, 241};
static Anim ludvigStill3 = {"S06AN-LUD-B03", 1, 1, 1, 0, 0, 599, 241};
static Anim solanStill1 = {"S06AN-SOL-B01", 1, 1, 1, 0, 0, 166, 323};
static Anim solanStill2 = {"S06AN-SOL-B02", 1, 1, 1, 0, 0, 163, 323};
static Anim solanStill3 = {"S06AN-SOL-B03", 1, 1, 1, 0, 0, 163, 323};
static Anim reodorStill1 = {"S06AN-ROD-B01", 1, 1, 1, 0, 0, 434, 145};
static Anim reodorStill2 = {"S06AN-ROD-B02", 1, 1, 1, 0, 0, 434, 145};
static Anim reodorStill3 = {"S06AN-ROD-B03", 1, 1, 1, 0, 0, 434, 145};
static Anim ludvigBored1 = {"S06AN-LUD-001", 1, 1, 1, 0, 0, 593, 236};
static Anim ludvigBored2 = {"S06AN-LUD-002", 1, 1, 1, 0, 0, 594, 241};
static Anim ludvigBored3 = {"S06AN-LUD-003", 1, 1, 1, 0, 0, 595, 242};
static Anim ludvigBored4 = {"S06AN-LUD-004", 1, 1, 1, 0, 0, 599, 241};
static Anim ludvigBored5 = {"S06AN-LUD-005", 1, 1, 1, 0, 0, 599, 243};
static Anim ludvigBored6 = {"S06AN-LUD-006", 1, 1, 1, 0, 0, 594, 245};
static Anim solanBored1 = {"S06AN-SOL-004", 1, 1, 1, 0, 0, 136, 316};
static Anim solanBored2 = {"S06AN-SOL-005", 1, 1, 1, 0, 0, 135, 308};
static Anim solanBored3 = {"S06AN-SOL-006", 1, 1, 1, 0, 0, 166, 315};
static Anim solanBored4 = {"S06AN-SOL-007", 1, 1, 1, 0, 0, 163, 312};
static Anim solanBored5 = {"S06AN-SOL-008", 1, 1, 1, 0, 0, 135, 316};
static Anim solanBored6 = {"S06AN-SOL-009", 1, 1, 1, 0, 0, 139, 316};
static Anim solanBored7 = {"S06AN-SOL-010", 1, 1, 1, 0, 0, 152, 320};
static Anim solanBored8 = {"S06AN-SOL-011", 1, 1, 1, 0, 0, 163, 316};
static Anim reodorBored1 = {"S06AN-ROD-003", 1, 1, 1, 0, 0, 429, 145};
static Anim reodorBored2 = {"S06AN-ROD-004", 1, 1, 1, 0, 0, 429, 143};
static Anim reodorBored3 = {"S06AN-ROD-005", 1, 1, 1, 0, 0, 429, 145};
static Anim solanClicked1 = {"S06AN-SOL-001", 1, 1, 1, 0, 0, 38, 322};
static Anim solanClicked2 = {"S06AN-SOL-002", 1, 1, 1, 0, 0, 111, 321};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 650, 179};
static Anim *solanClicked[] = {&solanClicked1, &solanClicked2, NULL};
static Anim *solanBored[] = {&solanBored1, &solanBored2, &solanBored3, &solanBored4, &solanBored5, &solanBored6,
    &solanBored7, &solanBored8, NULL};
static Anim *reodorBored[] = {&reodorBored1, &reodorBored2, &reodorBored3, NULL};
static Anim *ludvigBored[] = {
    &ludvigBored1, &ludvigBored2, &ludvigBored3, &ludvigBored4, &ludvigBored5, &ludvigBored6, NULL};
static Anim *solanStill[] = {&solanStill1, &solanStill2, &solanStill3, NULL};
static Anim *ludvigStill[] = {&ludvigStill1, &ludvigStill2, &ludvigStill3, NULL};
static Anim *reodorStill[] = {&reodorStill1, &reodorStill2, &reodorStill3, NULL};
static HotspotCursor cursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_BICYCLE, CURSOR_subgame},
    {HOTSPOT_WINDOW, CURSOR_activity},
    {HOTSPOT_ACID, CURSOR_character},
    {HOTSPOT_PUMP, CURSOR_character},
    {HOTSPOT_WALL_WHEEL, CURSOR_character},
    {HOTSPOT_ENGINE, CURSOR_character},
    {HOTSPOT_COG_RACK, CURSOR_character},
    {HOTSPOT_GRINDER, CURSOR_character},
    {HOTSPOT_TURNTABLE, CURSOR_character},
    {HOTSPOT_SOLAN, CURSOR_character},
    {HOTSPOT_SPROCKET, CURSOR_character},
    {HOTSPOT_WHEEL, CURSOR_character},
    {HOTSPOT_SINK, CURSOR_character},
    {HOTSPOT_FRONT_SPRING, CURSOR_character},
    {HOTSPOT_REAR_SPRING, CURSOR_character},
    {HOTSPOT_HUBCAP, CURSOR_character},
    {HOTSPOT_SEAT, CURSOR_character},
    {200, CURSOR_factopedia},
    {201, CURSOR_factopedia},
    {203, CURSOR_factopedia},
    {204, CURSOR_factopedia},
    {205, CURSOR_factopedia},
    {206, CURSOR_factopedia},
    {207, CURSOR_factopedia},
    {208, CURSOR_factopedia},
    {209, CURSOR_factopedia},
    {210, CURSOR_factopedia},
    {211, CURSOR_factopedia},
    {212, CURSOR_factopedia},
    {213, CURSOR_factopedia},
    {-1, CURSOR_default},
};

Scene GARAGE_scene = {SCENE_STORY, "garage", "menu", "garage:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    garage_HandleEvent, 0};

static int sinkDrawn;
static int sinkMask;
static int springDrawn;
static int springMask;

static int garage_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        garage_Begin(event->data);
        break;
    case EVENT_MOUSE_DOWN:
        garage_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        garage_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void garage_Begin(intptr_t data)
{
    int found;

    MUSIC_Play("track6", 1);
    springDrawn = 0;
    sinkDrawn = 0;
    FACT_Load();
    SUBTITLE_Load();
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(SOLAN, HOTSPOT_SOLAN);
    ANIMSEQ_SetSequences(SOLAN, solanStill, solanBored, solanClicked);
    ANIMSEQ_AddActor(REODOR, HOTSPOT_REODOR);
    ANIMSEQ_SetSequences(REODOR, reodorStill, reodorBored, NULL);
    ANIMSEQ_AddActor(LUDVIG, HOTSPOT_LUDVIG);
    ANIMSEQ_SetSequences(LUDVIG, ludvigStill, ludvigBored, NULL);
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    if (!data)
        ANIMSEQ_PlayAnim(&welcome);
    else
        ANIMSEQ_Reset();
}

static void garage_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_BICYCLE:
        GAME_SetScene("buildabike", 0);
        break;
    case HOTSPOT_WINDOW:
        GAME_SetScene("sliding", 0);
        break;
    case HOTSPOT_ACID:
        ANIMSEQ_PlayAnim(&acid);
        break;
    case HOTSPOT_PUMP:
        ANIMSEQ_PlayAnim(&pump);
        break;
    case HOTSPOT_WALL_WHEEL:
        ANIMSEQ_PlayAnim(&cog1);
        break;
    case HOTSPOT_ENGINE:
        ANIMSEQ_PlayAnim(&engine);
        break;
    case HOTSPOT_COG_RACK:
        ANIMSEQ_PlayAnim(&cog2);
        break;
    case HOTSPOT_GRINDER:
        ANIMSEQ_PlayAnim(&polish);
        break;
    case HOTSPOT_TURNTABLE:
        ANIMSEQ_PlayAnim(&turntable);
        break;
    case HOTSPOT_SPROCKET:
        ANIMSEQ_PlayAnim(&sprocket);
        break;
    case HOTSPOT_WHEEL:
        ANIMSEQ_PlayAnim(&wheel);
        break;
    case HOTSPOT_SINK:
        switch (BAG_Draw(&sinkDrawn, &sinkMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&sink1);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&sink2);
            break;
        }
        break;
    case HOTSPOT_FRONT_SPRING:
        ANIMSEQ_PlayAnim(&frontSpring);
        break;
    case HOTSPOT_REAR_SPRING:
        switch (BAG_Draw(&springDrawn, &springMask, VARIANT_COUNT)) {
        case 0:
            ANIMSEQ_PlayAnim(&rearSpring1);
            break;
        case 1:
            ANIMSEQ_PlayAnim(&rearSpring2);
            break;
        }
        break;
    case HOTSPOT_HUBCAP:
        ANIMSEQ_PlayAnim(&hubcap);
        break;
    case HOTSPOT_SEAT:
        ANIMSEQ_PlayAnim(&seat);
        break;
    case HOTSPOT_CAR_PART: {
        int found = 1;

        PROFILE_SetSectionData(DATA_CAR_PART, &found, sizeof(found));
        AWARDDLG_ShowHidden();
        SCENE_RemoveAnim(&carPart);
        break;
    }
    }
}

static void garage_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("morning", "tvroom", NULL);
}
