#include "games/buttercol.h"

#include "activities/info.h"
#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "engine/cheat.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/macros.h"
#include "gui/button.h"

#define BUTTON_EXIT 1
#define BUTTON_HELP 2
#define SPECIES 15
#define SPECIMEN_HOTSPOT 20
#define SPECIMEN_Z (-10)

static int buttercol_HandleEvent(Event *event);
static void buttercol_Begin(intptr_t data);
static void buttercol_ShowCollection(void);
static void buttercol_CollectAll(void);
static void buttercol_MouseDown(int hotspot, int x, int y);
static void buttercol_ButtonClick(int hotspot, int x, int y);

static Anim largeWhiteAnim = {"large_white_coll", 0, 1, 1, 0, 0, 290, 397};
static Anim smallWhiteAnim = {"small_white_coll", 0, 1, 1, 0, 0, 366, 485};
static Anim redAdmiralAnim = {"red_admiiral_coll", 0, 1, 1, 0, 0, 217, 482};
static Anim peacockAnim = {"peacock_coll", 0, 1, 1, 0, 0, 46, 405};
static Anim tortoiseshellAnim = {"small_tortoshell_coll", 0, 1, 1, 0, 0, 510, 486};
static Anim paintedLadyAnim = {"paint_coll", 0, 1, 1, 0, 0, 170, 401};
static Anim monarchAnim = {"monarch_coll", 0, 1, 1, 0, 0, 615, 397};
static Anim blueMorphoAnim = {"blue_morphus_coll", 0, 1, 1, 0, 0, 66, 273};
static Anim heliconiusAnim = {"heliconius_coll", 0, 1, 1, 0, 0, 432, 396};
static Anim leafAnim = {"leaf_coll", 0, 1, 1, 0, 0, 338, 257};
static Anim owlAnim = {"owl_coll", 0, 1, 1, 0, 0, 558, 215};
static Anim clearwingAnim = {"clear_wing_coll", 0, 1, 1, 0, 0, 74, 489};
static Anim largeBlueAnim = {"big_blue_coll", 0, 1, 1, 0, 0, 660, 504};
static Anim africanAnim = {"african_coll", 0, 1, 1, 0, 0, 429, 64};
static Anim queenAnim = {"queen_coll", 0, 1, 1, 0, 0, 47, 59};

static Anim *collection[SPECIES] = {&smallWhiteAnim, &largeWhiteAnim, &redAdmiralAnim, &peacockAnim, &tortoiseshellAnim,
    &paintedLadyAnim, &monarchAnim, &blueMorphoAnim, &heliconiusAnim, &leafAnim, &owlAnim, &clearwingAnim,
    &largeBlueAnim, &africanAnim, &queenAnim};

Scene BUTTERCOL_scene = {SCENE_MENU, "buttercol", "butterfly", "buttercol:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, buttercol_HandleEvent, 0};

static InfoPage page;
static int owned[SPECIES];

static int buttercol_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        buttercol_Begin(event->data);
        break;
    case EVENT_MOUSE_DOWN:
        buttercol_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        buttercol_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void buttercol_Begin(intptr_t data)
{
    int value = AWARDDLG_Get(AWARD_BUTTERFLIES);
    int i;

    for (i = 0; i < SPECIES; i++) {
        owned[i] = AWARDDLG_IsUnlocked(AWARD_BUTTERFLIES, value, i) != 0;
    }
    BUTTON_Init();
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    buttercol_ShowCollection();
    CHEAT_Add("LOVELYFLIES", buttercol_CollectAll, NULL, 1);
}

static void buttercol_ShowCollection(void)
{
    int i;

    for (i = 0; i < SPECIES; i++) {
        Anim *anim = collection[i];

        anim->hotspot = SPECIMEN_HOTSPOT + i;
        if (SCENE_IsAdded(anim)) {
            SCENE_RemoveAnim(anim);
        }
        if (owned[i] > 0) {
            SCENE_AddAnim(anim, -1, -1, SPECIMEN_Z);
        }
    }
}

static void buttercol_CollectAll(void)
{
    int i;

    for (i = 0; i < SPECIES; i++) {
        owned[i] = 1;
    }
    buttercol_ShowCollection();
}

static void buttercol_MouseDown(int hotspot, int x, int y)
{
    if (hotspot >= SPECIMEN_HOTSPOT && hotspot < SPECIMEN_HOTSPOT + SPECIES) {
        page.unused = 0;
        page.name = "butterfly";
        page.scene = "buttercol";
        page.data = 0;
        page.index = hotspot - SPECIMEN_HOTSPOT;
        page.category = AWARD_BUTTERFLIES;
        GAME_SetScene("info", (intptr_t)&page);
    }
}

static void buttercol_ButtonClick(int hotspot, int x, int y)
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
