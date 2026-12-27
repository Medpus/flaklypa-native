#include "rooms/intent.h"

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
#include "rooms/town.h"

#define BEN 0x100
#define EMANUEL 0x200
#define SOLINE 0x400
#define BEN_Z -10
#define ITEM_Z -20
#define ANAGLYPH_SCENE 9
#define DATA_CAR_PART 0
#define BANANA_VARIANTS 2
#define TV_DURATION 43000
#define QUIET_VOLUME 0.25f

enum {
    HOTSPOT_CHESS = 1,
    HOTSPOT_HUSTLE,
    HOTSPOT_BANANAS,
    HOTSPOT_GOBLET,
    HOTSPOT_INCENSE,
    HOTSPOT_SHELF,
    HOTSPOT_TELEVISION,
    HOTSPOT_GRAMOPHONE,
    HOTSPOT_CAR_PART,
    HOTSPOT_SOLINE,
    HOTSPOT_GLASSES,
    HOTSPOT_BEN = 50,
    HOTSPOT_PUZZLE,
    HOTSPOT_EMANUEL
};

static int intent_HandleEvent(Event *event);
static void intent_Begin(intptr_t data);
static void intent_AnimStarted(Anim *anim);
static void intent_AnimFinished(Anim *anim);
static void intent_Timer(int position, intptr_t timer);
static void intent_MouseDown(int hotspot, int x, int y);
static void intent_RightMouseDown(int hotspot, int x, int y);
static void intent_KeyPress(int key);
static void intent_StopTimer(void);

static Anim clip001 = {"S10AN-SS-001", 1, 1, 1, 0, 0, 354, 190, 0, BEN | EMANUEL};
static Anim clip004 = {"S10AN-SS-004", 1, 1, 1, 0, 0, 495, 217, 0, BEN};
static Anim clip005 = {"S10AN-SS-005", 1, 1, 1, 0, 0, 274, 4, 0, EMANUEL};
static Anim clip005b1 = {"S10AN-SS-005b1", 1, 1, 1, 0, 0, 392, 34, 0, BEN | EMANUEL};
static Anim clip005b2 = {"S10AN-SS-005b2", 1, 1, 1, 0, 0, 444, 254, 0, EMANUEL};
static Anim clip002b = {"S10AN-SS-002b", 1, 1, 1, 0, 0, 658, 117};
static Anim clip006a = {"S10AN-SS-006a", 1, 1, 1, 0, 0, 0, 293};
static Anim clip006b = {"S10AN-SS-006b", 1, 1, 1, 1, 0, 0, 292};
static Anim clip006c = {"S10AN-SS-006c", 1, 1, 1, 0, 0, 106, 116, 0, SOLINE};
static Anim clip006d = {"S10AN-SS-006d", 1, 1, 1, 0, 0, 0, 293};
static Anim *dance[] = {&clip006a, &clip006c, &clip006d, NULL};
static Anim *bananas[] = {&clip005b1, &clip005b2, NULL};
static Anim clip008 = {"S10AN-SS-008", 1, 1, 1, 0, 0, 310};
static Anim smoke = {"smoke", 1, 1, 1, 0, 0, 718, 245};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 318, 356};
static Anim glasses = {"3dglasses", 0, 1, 1, 0, HOTSPOT_GLASSES, 0, 527};
static Anim solineB01 = {"S10AN-SLI-B01", 1, 1, 1, 0, 0, 168, 261};
static Anim solineB02 = {"S10AN-SLI-B02", 1, 1, 1, 0, 0, 168, 261};
static Anim soline005 = {"S10AN-SLI-005", 1, 1, 1, 0, 0, 168, 261};
static Anim soline002 = {"S10AN-SLI-002", 1, 1, 1, 0, 0, 168, 260};
static Anim soline003 = {"S10AN-SLI-003", 1, 1, 1, 0, 0, 168, 262};
static Anim soline004 = {"S10AN-SLI-004", 1, 1, 1, 0, 0, 168, 261};
static Anim clip003a = {"S10AN-SS-003a", 1, 1, 1, 0, 0, 163, 261, 0, SOLINE};
static Anim emanuelB01 = {"S10AN-EML-B01", 1, 1, 1, 0, 0, 448, 254};
static Anim emanuelB02 = {"S10AN-EML-B02", 1, 1, 1, 0, 0, 448, 254};
static Anim emanuel001 = {"S10AN-EML-001", 1, 1, 1, 0, 0, 448, 254};
static Anim emanuel002 = {"S10AN-EML-002", 1, 1, 1, 0, 0, 448, 254};
static Anim emanuel003 = {"S10AN-EML-003", 1, 1, 1, 0, 0, 448, 254};
static Anim emanuel004 = {"S10AN-EML-004", 1, 1, 1, 0, 0, 409, 254};
static Anim emanuel005a = {"S10AN-EML-005a", 1, 1, 1, 0, 0, 420, 226, 0, BEN | EMANUEL};
static Anim emanuel006 = {"S10AN-EML-006", 1, 1, 1, 0, 0, 448, 222, 0, BEN | EMANUEL};
static Anim benB01 = {"S10AN-BEN-B01", 1, 1, 1, 0, 0, 547, 222};
static Anim benB02 = {"S10AN-BEN-B02", 1, 1, 1, 0, 0, 547, 226};
static Anim benB03 = {"S10AN-BEN-B03", 1, 1, 1, 0, 0, 547, 226};
static Anim ben011 = {"S10AN-BEN-011", 1, 1, 1, 0, 0, 547, 226};
static Anim ben012 = {"S10AN-BEN-012", 1, 1, 1, 0, 0, 526, 222};
static Anim ben003a = {"S10AN-BEN-003a", 1, 1, 1, 0, 0, 448, 226, 0, BEN | EMANUEL};
static Anim ben005 = {"S10AN-BEN-005", 1, 1, 1, 0, 0, 448, 202, 0, BEN | EMANUEL};
static Anim ben003 = {"S10AN-BEN-003", 1, 1, 1, 0, 0, 491, 210, 0, BEN};
static Anim ben004 = {"S10AN-BEN-004", 1, 1, 1, 0, 0, 547, 226, 0, BEN};
static Anim benT01 = {"S10AN-BEN-T01", 1, 1, 1, 0, 0, 493, 218};
static Anim benT02 = {"S10AN-BEN-T02", 1, 1, 1, 0, 0, 493, 219};
static Anim benT03 = {"S10AN-BEN-T03", 1, 1, 1, 0, 0, 493, 188};
static Anim emanuelT01 = {"S10AN-EML-T01", 1, 1, 1, 0, 0, 403, 250};
static Anim emanuelT02 = {"S10AN-EML-T02", 1, 1, 1, 0, 0, 427, 252};
static Anim emanuelT03 = {"S10AN-EML-T03", 1, 1, 1, 0, 0, 427, 254};
static Anim solineT01 = {"S10AN-SLI-T01", 1, 1, 1, 0, 0, 168, 245, 0, SOLINE};
static Anim solineT02 = {"S10AN-SLI-T02", 1, 1, 1, 0, 0, 168, 273};
static Anim solineT03 = {"S10AN-SLI-T03", 1, 1, 1, 0, 0, 168, 245, 0, SOLINE};
static Anim benD01 = {"S10AN-BEN-D01", 1, 1, 1, 0, 0, 531, 222};
static Anim benD02 = {"S10AN-BEN-D02", 1, 1, 1, 0, 0, 545, 222};
static Anim benD03 = {"S10AN-BEN-D03", 1, 1, 1, 0, 0, 512, 222};
static Anim emanuelD01 = {"S10AN-EML-D01", 1, 1, 1, 0, 0, 447, 258};
static Anim emanuelD02 = {"S10AN-EML-D02", 1, 1, 1, 0, 0, 448, 262};
static Anim emanuelD03 = {"S10AN-EML-D03", 1, 1, 1, 0, 0, 446, 254};
static Anim *television[] = {&solineT01, &clip002b, NULL};
static Anim *solineStill[] = {&solineB01, &solineB02, NULL};
static Anim *emanuelStill[] = {&emanuelB01, &emanuelB02, NULL};
static Anim *benStill[] = {&benB01, &benB02, NULL};
static Anim *benBored[] = {&ben011, &ben012, &benB03, NULL};
static Anim *emanuelBored[] = {&emanuel001, &emanuel002, &emanuel003, &emanuel004, NULL};
static Anim *solineBored[] = {&soline005, &soline002, &soline003, &soline004, NULL};
static Anim *benClicked[] = {&ben003a, &ben005, &ben003, &ben004, NULL};
static Anim *emanuelClicked[] = {&emanuel005a, &emanuel006, NULL};
static Anim *solineTvStill[] = {&solineT02, NULL};
static Anim *solineTvEnd[] = {&solineT03, NULL};
static Anim *emanuelTv[] = {&emanuelT01, NULL};
static Anim *emanuelTvStill[] = {&emanuelT02, NULL};
static Anim *emanuelTvEnd[] = {&emanuelT03, NULL};
static Anim *benTv[] = {&benT01, NULL};
static Anim *benTvStill[] = {&benT02, NULL};
static Anim *benTvEnd[] = {&benT03, NULL};
static Anim *benDance[] = {&benD01, NULL};
static Anim *benDanceStill[] = {&benD02, NULL};
static Anim *benDanceEnd[] = {&benD03, NULL};
static Anim *emanuelDance[] = {&emanuelD01, NULL};
static Anim *emanuelDanceStill[] = {&emanuelD02, NULL};
static Anim *emanuelDanceEnd[] = {&emanuelD03, NULL};
static HotspotCursor cursors[] = {
    {HOTSPOT_NONE, CURSOR_default},
    {HOTSPOT_CHESS, CURSOR_activity},
    {HOTSPOT_HUSTLE, CURSOR_subgame},
    {HOTSPOT_PUZZLE, CURSOR_activity},
    {HOTSPOT_BANANAS, CURSOR_character},
    {HOTSPOT_GOBLET, CURSOR_character},
    {HOTSPOT_INCENSE, CURSOR_character},
    {HOTSPOT_SHELF, CURSOR_character},
    {HOTSPOT_TELEVISION, CURSOR_character},
    {HOTSPOT_GRAMOPHONE, CURSOR_character},
    {HOTSPOT_SOLINE, CURSOR_character},
    {HOTSPOT_BEN, CURSOR_character},
    {HOTSPOT_EMANUEL, CURSOR_character},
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

Scene INTENT_scene = {SCENE_STORY, "intent", "menu", "intent:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    intent_HandleEvent, 0};

static int bananasMask;
static Timer *televisionTimer;
static int bananasDrawn;

static int intent_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        intent_Begin(event->data);
        break;
    case EVENT_ANIM_STARTED:
        intent_AnimStarted((Anim *)event->data);
        break;
    case EVENT_ANIM_FINISHED:
        intent_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        intent_Timer(event->position, event->data);
        break;
    case EVENT_MOUSE_DOWN:
        intent_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        intent_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        intent_KeyPress(event->position);
        break;
    }
    return 0;
}

static void intent_Begin(intptr_t data)
{
    int found;

    MUSIC_Play("track10", 1);
    bananasDrawn = 0;
    FACT_Load();
    SUBTITLE_Load();
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(SOLINE, GAME_isOriginal ? HOTSPOT_SOLINE : HOTSPOT_PUZZLE);
    ANIMSEQ_SetSequences(SOLINE, solineStill, solineBored, NULL);
    ANIMSEQ_AddActor(BEN, HOTSPOT_BEN);
    ANIMSEQ_SetZ(BEN, BEN_Z);
    ANIMSEQ_SetSequences(BEN, benStill, benBored, benClicked);
    ANIMSEQ_AddActor(EMANUEL, HOTSPOT_EMANUEL);
    ANIMSEQ_SetSequences(EMANUEL, emanuelStill, emanuelBored, emanuelClicked);
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    if (!AWARDDLG_IsSceneUnlocked(ANAGLYPH_SCENE))
        SCENE_AddAnim(&glasses, -1, -1, ITEM_Z);
    if (!data) {
        ANIMSEQ_Start(SOLINE, ANIMSEQ_STILL);
        ANIMSEQ_PlayAnim(&clip001);
    } else {
        ANIMSEQ_Reset();
    }
}

static void intent_AnimStarted(Anim *anim)
{
    if (anim == &clip002b) {
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, QUIET_VOLUME);
        televisionTimer = EVENT_AddTimer(EVENT_GetTime() + TV_DURATION, 0, 0);
    }
}

static void intent_AnimFinished(Anim *anim)
{
    if (anim == &solineT01) {
        ANIMSEQ_SetSequences(SOLINE, solineTvStill, NULL, NULL);
        ANIMSEQ_SetSequences(EMANUEL, emanuelTvStill, NULL, NULL);
        ANIMSEQ_PlayActor(EMANUEL, emanuelTv);
        ANIMSEQ_SetSequences(BEN, benTvStill, NULL, NULL);
        ANIMSEQ_PlayActor(BEN, benTv);
    }
    if (anim == &clip006a) {
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, QUIET_VOLUME);
        SCENE_PlayAnim(&clip006b);
        ANIMSEQ_SetSequences(EMANUEL, emanuelDanceStill, NULL, NULL);
        ANIMSEQ_PlayActor(EMANUEL, emanuelDance);
        ANIMSEQ_SetSequences(BEN, benDanceStill, NULL, NULL);
        ANIMSEQ_PlayActor(BEN, benDance);
    } else if (anim == &clip006c) {
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 1.0f);
        SCENE_RemoveAnim(&clip006b);
        ANIMSEQ_SetSequences(EMANUEL, emanuelStill, emanuelBored, emanuelClicked);
        ANIMSEQ_PlayActor(EMANUEL, emanuelDanceEnd);
        ANIMSEQ_SetSequences(BEN, benStill, benBored, benClicked);
        ANIMSEQ_PlayActor(BEN, benDanceEnd);
    }
}

static void intent_Timer(int position, intptr_t timer)
{
    MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 1.0f);
    ANIMSEQ_SetSequences(SOLINE, solineStill, solineBored, NULL);
    ANIMSEQ_PlayActor(SOLINE, solineTvEnd);
    ANIMSEQ_SetSequences(EMANUEL, emanuelStill, emanuelBored, emanuelClicked);
    ANIMSEQ_PlayActor(EMANUEL, emanuelTvEnd);
    ANIMSEQ_SetSequences(BEN, benStill, benBored, benClicked);
    ANIMSEQ_PlayActor(BEN, benTvEnd);
    televisionTimer = NULL;
}

static void intent_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_CHESS:
        GAME_SetScene("chess", 0);
        break;
    case HOTSPOT_HUSTLE:
        GAME_SetScene("hustle", 0);
        break;
    case HOTSPOT_PUZZLE:
        GAME_SetScene("puzzle", 0);
        break;
    case HOTSPOT_BANANAS:
        switch (BAG_Draw(&bananasDrawn, &bananasMask, BANANA_VARIANTS)) {
        case 0:
            ANIMSEQ_PlayAnim(&clip005);
            break;
        case 1:
            ANIMSEQ_Play(bananas);
            break;
        }
        break;
    case HOTSPOT_GOBLET:
        ANIMSEQ_PlayAnim(&clip004);
        break;
    case HOTSPOT_INCENSE:
        ANIMSEQ_PlayAnim(&smoke);
        break;
    case HOTSPOT_SHELF:
        ANIMSEQ_PlayAnim(&clip008);
        break;
    case HOTSPOT_TELEVISION:
        ANIMSEQ_Play(television);
        break;
    case HOTSPOT_GRAMOPHONE:
        ANIMSEQ_Play(dance);
        break;
    case HOTSPOT_SOLINE:
        ANIMSEQ_PlayAnim(&clip003a);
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

static void intent_RightMouseDown(int hotspot, int x, int y)
{
    intptr_t data[2] = {TOWN_TO_BUILDACAR, 0};

    NAVIGATE_Show("town", "outtent", data);
}

static void intent_KeyPress(int key)
{
    if (key == ' ') {
        if (SCENE_IsAdded(&clip006b))
            SCENE_RemoveAnim(&clip006b);
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 1.0f);
        ANIMSEQ_SetSequences(SOLINE, solineStill, solineBored, NULL);
        ANIMSEQ_SetSequences(BEN, benStill, benBored, benClicked);
        ANIMSEQ_SetSequences(EMANUEL, emanuelStill, emanuelBored, emanuelClicked);
        intent_StopTimer();
    }
}

static void intent_StopTimer(void)
{
    if (televisionTimer) {
        EVENT_RemoveTimer(televisionTimer);
        televisionTimer = NULL;
    }
}
