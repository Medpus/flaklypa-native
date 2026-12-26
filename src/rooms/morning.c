#include "rooms/morning.h"

#include "dialogs/msgdlg.h"
#include "engine/animseq.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "gui/subtitle.h"

#define SOLAN 0x01
#define LUDVIG 0x02
#define BIRD 0x10
#define BIRD_DELAY 6000
#define LUDVIG_DELAY 23200

typedef enum {
    TIMER_BIRD,
    TIMER_LUDVIG
} MorningTimer;

static int morning_HandleEvent(Event *event);
static void morning_Begin(intptr_t data);
static void morning_AnimFinished(Anim *anim);
static void morning_AskToRide(void);
static void morning_SequenceFinished(Anim **anims);
static void morning_RightMouseDown(int hotspot, int x, int y);
static void morning_KeyPress(int key);
static void morning_Timer(int position, intptr_t timer);

static Anim bike = {"bike", 0, 1, 1, 0, 0, 206, 325};
static Anim smoke = {"smoke", 1, 1, 1, 1, 0, 263, -3};
static Anim windmill = {"windmill", 1, 1, 1, 1, 0, 484};
static Anim ripple = {"ripple", 1, 1, 1, 1, 0, 559, 552};
static Anim birdbreath = {"birdbreath", 1, 1, 1, 0, 0, 218, 99};
static Anim birdidle = {"birdidle", 1, 1, 1, 0, 0, 218, 99};
static Anim birdleave = {"birdleave", 1, 1, 1, 0, 0, 170, -1};
static Anim squirrel = {"squirrel", 1, 1, 1, 0, 0, 0, 399};
static Anim solan001 = {"S07AN-SOL-001", 1, 1, 1, 0, 0, 0, 280, 0, SOLAN};
static Anim ludvig001 = {"S07AN-LUD-001", 1, 1, 1, 0, 0, 616, 269, 0, LUDVIG};
static Anim narrator001 = {"S07AN-NAR-001", 1};
static Anim *story[] = {&squirrel, &solan001, NULL};
static Anim *birdStill[] = {&birdbreath, NULL};
static Anim *birdBored[] = {&birdidle, NULL};
static Anim *birdLeaving[] = {&birdleave, NULL};

Scene MORNING_scene = {SCENE_STORY, "morning", "menu", "morning:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    morning_HandleEvent, 0};

static int morning_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        morning_Begin(event->data);
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        morning_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        morning_KeyPress(event->position);
        return event->position == ' ';
    case EVENT_ANIM_FINISHED:
        morning_AnimFinished((Anim *)event->data);
        break;
    case EVENT_SEQUENCE_FINISHED:
        morning_SequenceFinished((Anim **)event->data);
        break;
    case EVENT_TIMER:
        morning_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void morning_Begin(intptr_t data)
{
    SUBTITLE_Load();
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(BIRD, HOTSPOT_NONE);
    ANIMSEQ_SetSequence(BIRD, birdStill, ANIMSEQ_STILL);
    ANIMSEQ_SetSequence(BIRD, birdBored, ANIMSEQ_BORED);
    ANIMSEQ_Reset();
    ANIMSEQ_Play(story);
    SCENE_PlayAnim(&smoke);
    SCENE_PlayAnim(&windmill);
    SCENE_PlayAnim(&ripple);
    MUSIC_Play("track7", 1);
    MUSIC_StartAmbient();
    SCENE_PlayAnim(&narrator001);
}

static void morning_AnimFinished(Anim *anim)
{
    if (anim == &birdleave) {
        ANIMSEQ_RemoveActor(BIRD);
    } else if (anim == &squirrel) {
        EVENT_AddTimer(EVENT_GetTime() + BIRD_DELAY, 0, TIMER_BIRD);
        EVENT_AddTimer(EVENT_GetTime() + LUDVIG_DELAY, 0, TIMER_LUDVIG);
    } else if (anim == &solan001) {
        SCENE_AddAnim(&bike, -1, -1, 0);
    } else if (anim == &ludvig001) {
        morning_AskToRide();
    }
}

static void morning_AskToRide(void)
{
    GAME_SetScene(MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("morning:RIDEDOWN"),
                      MSGDLG_YES | MSGDLG_NO)
                == MSGDLG_YES
            ? "mountain"
            : "town",
        0);
}

static void morning_SequenceFinished(Anim **anims)
{
    if (anims == story)
        EVENT_SetCursor(CURSOR_none);
}

static void morning_RightMouseDown(int hotspot, int x, int y)
{
}

static void morning_KeyPress(int key)
{
    if (key == ' ')
        morning_AskToRide();
}

static void morning_Timer(int position, intptr_t timer)
{
    switch (timer) {
    case TIMER_BIRD:
        ANIMSEQ_PlayActor(BIRD, birdLeaving);
        break;
    case TIMER_LUDVIG:
        SCENE_PlayAnim(&ludvig001);
        break;
    }
}
