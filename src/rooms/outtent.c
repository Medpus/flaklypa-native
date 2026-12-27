#include "rooms/outtent.h"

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
#define EMANUEL 0x10
#define SOLAN_Z 10
#define ITEM_Z -11
#define LITTER_Z -20
#define DIM_Z -10
#define ANAGLYPH_SCENE 8
#define DATA_CAR_PART 0
#define CUSHIONS_VARIANTS 2
#define PATH_VARIANTS 2
#define CUPS_VARIANTS 3
#define BALLOON_DELAY_MIN 60000
#define BALLOON_DELAY_MAX 180000

enum {
    HOTSPOT_PIPELINE = 1,
    HOTSPOT_FRUIT,
    HOTSPOT_CRANK,
    HOTSPOT_CUSHIONS,
    HOTSPOT_VASE,
    HOTSPOT_POLE,
    HOTSPOT_INTENT,
    HOTSPOT_PATH,
    HOTSPOT_CUPS,
    HOTSPOT_CAR_PART,
    HOTSPOT_MAHJONG,
    HOTSPOT_BALLOONHUNT,
    HOTSPOT_GLASSES,
    HOTSPOT_SOLAN = 50,
    HOTSPOT_EMANUEL
};

static int outtent_HandleEvent(Event *event);
static void outtent_Begin(intptr_t data);
static void outtent_AnimStarted(Anim *anim);
static void outtent_AnimFinished(Anim *anim);
static void outtent_MouseDown(int hotspot, int x, int y);
static void outtent_RightMouseDown(int hotspot, int x, int y);
static void outtent_KeyPress(int key);
static void outtent_Timer(int position, intptr_t timer);

static Anim backdrop = {"", 0, 1};
static Anim bike = {"bike", 0, 1, 1, 0, 0, 491, 380};
static Anim banana = {"banana", 0, 1, 1, 0, 0, 562, 476};
static Anim paper = {"paper", 0, 1, 1, 0, 0, 506, 369};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 689, 106};
static Anim glasses = {"3dglasses", 0, 1, 1, 0, HOTSPOT_GLASSES, 1, 531};
static Anim blank = {"..\\..\\common\\animation\\blank2", 1, 0, 0, 0, 0, 0, 0, 0, SOLAN};
static Anim clip001a = {"S09AN-SS-001a", 1, 1, 1, 0, 0, 49, 336, 0, SOLAN};
static Anim clip001b = {"S09AN-SS-001b", 1, 1, 1, 0, 0, 233, 212, 0, SOLAN};
static Anim clip001d1 = {"S09AN-SS-001d1", 1, 1, 1, 0, 0, 0, 152, 0, SOLAN | EMANUEL};
static Anim clip001d2 = {"S09AN-SS-001d2", 1, 1, 1, 0, 0, 0, 232, 0, SOLAN | EMANUEL};
static Anim clip001e = {"S09AN-SS-001e", 1, 1, 1, 0, 0, 244, 432, 0, SOLAN};
static Anim clip005a = {"S09AN-SS-005a", 1, 1, 1, 0, 0, 217, 212, 0, SOLAN};
static Anim clip005b = {"S09AN-SS-005b", 1, 1, 1, 0, 0, 0, -2, 0, SOLAN | EMANUEL};
static Anim clipD01 = {"S09AN-SS-D01", 1, 1, 1, 0, 0, 247, 170, 0, SOLAN | EMANUEL};
static Anim clipD02 = {"S09AN-SS-D02", 1, 1, 1, 0, 0, 259, 171, 0, SOLAN | EMANUEL};
static Anim clipD01a = {"S09AN-SS-D01a", 1};
static Anim *pole[] = {&clip005a, &clipD01, &clip005b, &clip001e, NULL};
static Anim clip011 = {"S09AN-SS-011", 1, 1, 1, 0, 0, 0, 147, 0, SOLAN | EMANUEL};
static Anim *vase[] = {&clip005a, &clipD02, &clip011, &clip001e, NULL};
static Anim clip006a = {"S09AN-SS-006a", 1, 1, 1, 0, 0, 0, 230, 0, EMANUEL};
static Anim clip006b = {"S09AN-SS-006b", 1, 1, 1, 0, 0, 0, 20, 0, SOLAN | EMANUEL};
static Anim clip006c = {"S09AN-SS-006c", 1, 1, 1, 0, 0, 252, 424, 0, SOLAN};
static Anim clip006d = {"S09AN-SS-006d", 1, 1, 1, 0, 0, 0, 44, 0, SOLAN | EMANUEL};
static Anim clip007a = {"S09AN-SS-007a", 1, 1, 1, 0, 0, 0, 0, 0, EMANUEL};
static Anim clip007b = {"S09AN-SS-007b", 1, 1, 1, 0, 0, 233, 40, 0, SOLAN};
static Anim clip011a = {"S09AN-SS-011a", 1, 1, 1, 0, 0, 178, 424, 0, SOLAN};
static Anim clip011b1 = {"S09AN-SS-011b1", 1, 1, 1, 0, 0, 0, 176, 0, SOLAN | EMANUEL};
static Anim clip011b2 = {"S09AN-SS-011b2", 1, 1, 1, 0, 0, 0, 148, 0, SOLAN | EMANUEL};
static Anim clip010b1 = {"S09AN-SS-010b1", 1, 1, 1, 0, 0, 0, 225, 0, EMANUEL};
static Anim clip010b2 = {"S09AN-SS-010b2", 1};
static Anim clip008a = {"S09AN-SS-008a", 1, 1, 1, 0, 0, 259, 104, 0, SOLAN};
static Anim clip008b = {"S09AN-SS-008b", 1, 1, 1, 0, 0, 0, 40, 0, SOLAN | EMANUEL};
static Anim clip008c = {"S09AN-SS-008c", 1, 1, 1, 0, 0, 0, 44, 0, SOLAN | EMANUEL};
static Anim clip008d = {"S09AN-SS-008d", 1, 1, 1, 0, 0, 0, 234, 0, SOLAN | EMANUEL};
static Anim *cups1[] = {&clip010b1, &clip008a, &blank, &clip001e, NULL};
static Anim *cups2[] = {&clip008b, &blank, &clip001e, NULL};
static Anim *cups3[] = {&clip008c, &clip008d, &clip001e, NULL};
static Anim *path1[] = {&clip011a, &clip011b1, &clip001e, NULL};
static Anim *path2[] = {&clip011a, &clip011b2, &clip001e, NULL};
static Anim clip010 = {"S09AN-SS-010", 1, 1, 1, 0, 0, 0, 225, 0, EMANUEL};
static Anim emanuelB00 = {"S09AN-EMN-B00", 1, 1, 1, 0, 0, 0, 251};
static Anim emanuelB04 = {"S09AN-EMN-B04", 1, 1, 1, 0, 0, 0, 246};
static Anim emanuelB05 = {"S09AN-EMN-B05", 1, 1, 1, 0, 0, 0, 246};
static Anim emanuelB06 = {"S09AN-EMN-B06", 1, 1, 1, 0, 0, 0, 247};
static Anim emanuel004 = {"S09AN-EMN-004", 1, 1, 1, 0, 0, 0, 232};
static Anim solanB04 = {"S09AN-SOL-B04", 1, 1, 1, 0, 0, 252, 436};
static Anim solanB05 = {"S09AN-SOL-B05", 1, 1, 1, 0, 0, 252, 436};
static Anim solanB06 = {"S09AN-SOL-B06", 1, 1, 1, 0, 0, 252, 436};
static Anim solanB07 = {"S09AN-SOL-B07", 1, 1, 1, 0, 0, 246, 432};
static Anim windmill = {"windmill", 1, 1, 1, 1, 0, 214, 5, 0, 0, -20};
static Anim balloon = {"balloon", 1, 1, 1, 0, HOTSPOT_BALLOONHUNT, 0, 5, 0, 0, -25};
static Anim *arrival[] = {&clip001a, &clip001b, &clipD01, &clip001d1, &clip001d2, &clip001e, NULL};
static Anim *cushions1[] = {&clip006a, &clip006b, &clip006c, NULL};
static Anim *cushions2[] = {&clip011a, &clip006d, &clip001e, NULL};
static Anim *fruit[] = {&clip007a, &clip007b, NULL};
static Anim *solanStill[] = {&solanB04, &solanB05, &solanB06, &solanB07, NULL};
static Anim *emanuelStill[] = {&emanuelB00, &emanuelB04, &emanuelB06, &emanuelB05, NULL};
static Anim *emanuelBored[] = {&emanuel004, NULL};
static HotspotCursor cursors[] = {
    {HOTSPOT_NONE, CURSOR_default},
    {HOTSPOT_PIPELINE, CURSOR_subgame},
    {HOTSPOT_MAHJONG, CURSOR_activity},
    {HOTSPOT_BALLOONHUNT, CURSOR_subgame},
    {HOTSPOT_FRUIT, CURSOR_character},
    {HOTSPOT_CRANK, CURSOR_character},
    {HOTSPOT_CUSHIONS, CURSOR_character},
    {HOTSPOT_VASE, CURSOR_character},
    {HOTSPOT_POLE, CURSOR_character},
    {HOTSPOT_INTENT, CURSOR_character},
    {HOTSPOT_PATH, CURSOR_character},
    {HOTSPOT_CUPS, CURSOR_character},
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
    {212, CURSOR_factopedia},
    {213, CURSOR_factopedia},
    {214, CURSOR_factopedia},
    {-1, CURSOR_default},
};

Scene OUTTENT_scene = {SCENE_STORY, "outtent", "menu", "outtent:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    outtent_HandleEvent, 0};

static int cushionsDrawn;
static int cushionsMask;
static int cupsDrawn;
static int cupsMask;
static int pathDrawn;
static int pathMask;
static int speechCount;

static int outtent_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        outtent_Begin(event->data);
        break;
    case EVENT_MOUSE_DOWN:
        outtent_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        outtent_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        outtent_KeyPress(event->position);
        break;
    case EVENT_ANIM_STARTED:
        outtent_AnimStarted((Anim *)event->data);
        break;
    case EVENT_ANIM_FINISHED:
        outtent_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        outtent_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void outtent_Begin(intptr_t data)
{
    int found;

    backdrop.surface = SCENE_LoadSurface("backdrop2");
    MUSIC_Play("track9", 1);
    MUSIC_StartAmbient();
    if (!GAME_isOriginal)
        EVENT_AddTimer(EVENT_RandomRange(BALLOON_DELAY_MIN, BALLOON_DELAY_MAX) + EVENT_GetTime(), BALLOON_DELAY_MAX, 0);
    cupsDrawn = 0;
    cushionsDrawn = 0;
    pathDrawn = 0;
    speechCount = 0;
    FACT_Load();
    SUBTITLE_Load();
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(SOLAN, HOTSPOT_SOLAN);
    ANIMSEQ_SetSequence(SOLAN, solanStill, ANIMSEQ_STILL);
    ANIMSEQ_SetZ(SOLAN, SOLAN_Z);
    ANIMSEQ_AddActor(EMANUEL, HOTSPOT_EMANUEL);
    ANIMSEQ_SetSequence(EMANUEL, emanuelStill, ANIMSEQ_STILL);
    ANIMSEQ_SetSequence(EMANUEL, emanuelBored, ANIMSEQ_BORED);
    SCENE_PlayAnim(&windmill);
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    if (!AWARDDLG_IsSceneUnlocked(ANAGLYPH_SCENE))
        SCENE_AddAnim(&glasses, -1, -1, ITEM_Z);
    if (!data) {
        SCENE_AddAnim(&paper, -1, -1, LITTER_Z);
        ANIMSEQ_Start(EMANUEL, ANIMSEQ_STILL);
        ANIMSEQ_Play(arrival);
    } else {
        ANIMSEQ_Reset();
    }
}

static void outtent_AnimStarted(Anim *anim)
{
    if (anim == &clipD01 || anim == &clipD02) {
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 0.0f);
        SCENE_AddAnim(&backdrop, -1, -1, DIM_Z);
        if (!speechCount)
            SCENE_PlayAnim(&clipD01a);
        speechCount++;
    } else if (anim == &clip007b) {
        SCENE_RemoveAnim(&banana);
    }
}

static void outtent_AnimFinished(Anim *anim)
{
    if (anim == &clip007a) {
        SCENE_AddAnim(&banana, -1, -1, 0);
    } else if (anim == &clip001a) {
        SCENE_AddAnim(&bike, -1, -1, LITTER_Z);
    } else if (anim == &clipD01 || anim == &clipD02) {
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 1.0f);
        SCENE_RemoveAnim(&backdrop);
    } else if (anim == &clip001d1) {
        if (SCENE_IsAdded(&paper))
            SCENE_RemoveAnim(&paper);
        if (SCENE_IsAdded(&bike))
            SCENE_RemoveAnim(&bike);
    } else if (anim == &clip010b1) {
        SCENE_PlayAnim(&clip010b2);
    } else if (anim == &clipD01a || anim == &clip010b2 || anim == &balloon) {
        SCENE_RemoveAnim(anim);
    }
}

static void outtent_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_PIPELINE:
        GAME_SetScene("pipeline", 0);
        break;
    case HOTSPOT_MAHJONG:
        GAME_SetScene("mahjong", 0);
        break;
    case HOTSPOT_BALLOONHUNT:
        GAME_SetScene("balloonhunt", 0);
        break;
    case HOTSPOT_INTENT:
        GAME_SetScene("intent", 0);
        break;
    case HOTSPOT_PATH:
        switch (BAG_Draw(&pathDrawn, &pathMask, PATH_VARIANTS)) {
        case 0:
            ANIMSEQ_Play(path1);
            break;
        case 1:
            ANIMSEQ_Play(path2);
            break;
        }
        break;
    case HOTSPOT_FRUIT:
        ANIMSEQ_Play(fruit);
        break;
    case HOTSPOT_CRANK:
        ANIMSEQ_PlayAnim(&clip010);
        break;
    case HOTSPOT_CUSHIONS:
        switch (BAG_Draw(&cushionsDrawn, &cushionsMask, CUSHIONS_VARIANTS)) {
        case 0:
            ANIMSEQ_Play(cushions1);
            break;
        case 1:
            ANIMSEQ_Play(cushions2);
            break;
        }
        break;
    case HOTSPOT_VASE:
        ANIMSEQ_Play(vase);
        break;
    case HOTSPOT_POLE:
        ANIMSEQ_Play(pole);
        break;
    case HOTSPOT_CUPS:
        switch (BAG_Draw(&cupsDrawn, &cupsMask, CUPS_VARIANTS)) {
        case 0:
            ANIMSEQ_Play(cups1);
            break;
        case 1:
            ANIMSEQ_Play(cups2);
            break;
        case 2:
            ANIMSEQ_Play(cups3);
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
    }
}

static void outtent_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("intent", "garage", NULL);
}

static void outtent_KeyPress(int key)
{
    if (key == ' ') {
        MUSIC_SetVolume(MUSIC_OVERRIDE, MUSIC_BACKGROUND, 1.0f);
        if (SCENE_IsAdded(&backdrop))
            SCENE_RemoveAnim(&backdrop);
        if (SCENE_IsAdded(&bike))
            SCENE_RemoveAnim(&bike);
        if (SCENE_IsAdded(&banana))
            SCENE_RemoveAnim(&banana);
        if (SCENE_IsAdded(&paper))
            SCENE_RemoveAnim(&paper);
        if (SCENE_IsAdded(&clipD01a))
            SCENE_RemoveAnim(&clipD01a);
        if (SCENE_IsAdded(&clip010b2))
            SCENE_RemoveAnim(&clip010b2);
    }
}

static void outtent_Timer(int position, intptr_t timer)
{
    if (!SCENE_IsPlaying(&balloon))
        SCENE_PlayAnim(&balloon);
}
