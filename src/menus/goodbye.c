#include "menus/goodbye.h"

#include "dialogs/fact.h"
#include "dialogs/navigate.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "gui/subtitle.h"

#define HOTSPOT_TEXTINVADER 1
#define PICK_ATTEMPTS 100
#define PICK_RANGE 7
#define STAR_Z (-100)
#define FIREWORK_DELAY 3000
#define FIREWORK_INTERVAL 8000
#define STAR_INTERVAL 2000
#define OUTRO_DELAY 2000

typedef enum {
    TIMER_FIREWORK,
    TIMER_STAR,
    TIMER_OUTRO
} GoodbyeTimer;

static int goodbye_HandleEvent(Event *event);
static void goodbye_Begin(intptr_t data);
static void goodbye_MouseDown(int hotspot, int x, int y);
static void goodbye_RightMouseDown(int hotspot, int x, int y);
static void goodbye_AnimFinished(Anim *anim);
static void goodbye_Timer(int position, intptr_t timer);
static void goodbye_ShowFirework(void);
static int goodbye_PickAnim(Anim **anims, int count);
static int goodbye_FindIdle(Anim **anims, int count);
static void goodbye_ShowStar(void);
static void goodbye_KeyPress(int key);

static HotspotCursor cursors[] = {
    {HOTSPOT_TEXTINVADER, CURSOR_subgame},
    {141, CURSOR_factopedia},
    {142, CURSOR_factopedia},
    {143, CURSOR_factopedia},
    {144, CURSOR_factopedia},
    {145, CURSOR_factopedia},
    {146, CURSOR_factopedia},
    {147, CURSOR_factopedia},
    {-1, CURSOR_default},
};

static Anim narrator1 = {"S14AN-NAR-001", 1};
static Anim narrator2 = {"S14AN-NAR-002", 1};
static Anim star1 = {"star2", 1, 1, 1, 0, 0, 723, 218};
static Anim star2 = {"star3", 1, 1, 1, 0, 0, 704, 198};
static Anim star3 = {"star4", 1, 1, 1, 0, 0, 605, 370};
static Anim star4 = {"star6", 1, 1, 1, 0, 0, 529, 166};
static Anim star5 = {"star7", 1, 1, 1, 0, 0, 440, 50};
static Anim star6 = {"star8", 1, 1, 1, 0, 0, 296, 81};
static Anim star7 = {"star9", 1, 1, 1, 0, 0, 204, 292};
static Anim star8 = {"star10", 1, 1, 1, 0, 0, 165, 105};
static Anim star9 = {"star11", 1, 1, 1, 0, 0, 97, 127};
static Anim *stars[] = {&star1, &star2, &star3, &star4, &star5, &star6, &star7, &star8, &star9};
static Anim firework1 = {"firework1", 1, 1, 1, 0, 0, 0, -2};
static Anim firework2 = {"firework2", 1, 1, 1, 0, 0, 460, 47};
static Anim firework3 = {"firework3", 1, 1, 1, 0, 0, 479, 20};
static Anim firework4 = {"firework4", 1, 1, 1, 0, 0, 394, 51};
static Anim firework5 = {"firework5", 1, 1, 1, 0, 0, 421, 59};
static Anim firework6 = {"firework6", 1, 1, 1, 0, 0, 0, -2};
static Anim firework7 = {"firework7", 1, 1, 1, 0, 0, 0, -2};
static Anim *fireworks[] = {&firework1, &firework2, &firework3, &firework4, &firework5, &firework6, &firework7};

Scene GOODBYE_scene = {SCENE_STORY, "goodbye", "menu", "goodbye:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    goodbye_HandleEvent, SCENE_HIDES_CURSOR};

static int fireworkCount;

static int goodbye_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        goodbye_Begin(event->data);
        break;
    case EVENT_MOUSE_DOWN:
        goodbye_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        goodbye_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        goodbye_KeyPress(event->position);
        break;
    case EVENT_ANIM_FINISHED:
        goodbye_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        goodbye_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void goodbye_Begin(intptr_t data)
{
    if (!data)
        fireworkCount = 0;
    SUBTITLE_Load();
    if (!GAME_isOriginal)
        FACT_Load();
    MUSIC_Play("track14", 1);
    EVENT_AddTimer(EVENT_GetTime() + FIREWORK_DELAY, FIREWORK_INTERVAL, TIMER_FIREWORK);
    EVENT_AddTimer(EVENT_GetTime(), STAR_INTERVAL, TIMER_STAR);
}

static void goodbye_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_TEXTINVADER:
        GAME_SetScene("textinvader", 0);
        break;
    }
}

static void goodbye_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("outro", "tvstation", 0);
}

static void goodbye_AnimFinished(Anim *anim)
{
    if (anim == &narrator1) {
        Visit visit = {0};

        PROFILE_GetVisit(PROFILE_GetSection(), &visit);
        if (visit.count <= 1)
            SCENE_PlayAnim(&narrator2);
    }
    if (anim == &narrator2)
        EVENT_AddTimer(EVENT_GetTime() + OUTRO_DELAY, 0, TIMER_OUTRO);
    SCENE_RemoveAnim(anim);
}

static void goodbye_Timer(int position, intptr_t timer)
{
    switch (timer) {
    case TIMER_FIREWORK:
        goodbye_ShowFirework();
        break;
    case TIMER_STAR:
        goodbye_ShowStar();
        break;
    case TIMER_OUTRO:
        GAME_SetScene("outro", 0);
        break;
    }
}

static void goodbye_ShowFirework(void)
{
    int i = goodbye_PickAnim(fireworks, LENGTH(fireworks));

    if (i < 0)
        i = goodbye_FindIdle(fireworks, LENGTH(fireworks));
    if (i >= 0) {
        Anim *anim = fireworks[i];

        SCENE_AddAnim(anim, -1, -1, i);
        SCENE_StartAnim(anim);
        if (++fireworkCount == 2)
            SCENE_PlayAnim(&narrator1);
    }
}

static int goodbye_PickAnim(Anim **anims, int count)
{
    int attempts;

    for (attempts = 0; attempts < PICK_ATTEMPTS; attempts++) {
        int i = EVENT_Random(PICK_RANGE);
        Anim *anim = anims[i];

        if (!SCENE_IsPlaying(anim))
            return i;
    }
    return -1;
}

static int goodbye_FindIdle(Anim **anims, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (!SCENE_IsPlaying(anims[i]))
            return i;
    }
    return -1;
}

static void goodbye_ShowStar(void)
{
    int i = goodbye_PickAnim(stars, LENGTH(stars));

    if (i < 0)
        i = goodbye_FindIdle(stars, LENGTH(stars));
    if (i >= 0) {
        Anim *anim = stars[i];

        SCENE_AddAnim(anim, -1, -1, STAR_Z + i);
        SCENE_StartAnim(anim);
    }
}

static void goodbye_KeyPress(int key)
{
    if (key == ' ') {
        if (SCENE_IsAdded(&narrator1))
            goodbye_AnimFinished(&narrator1);
        if (SCENE_IsAdded(&narrator2))
            goodbye_AnimFinished(&narrator2);
    }
}
