#include "activities/gallery.h"

#include <stdio.h>

#include "dialogs/help.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/subtitle.h"

#define CHARACTER_COUNT 6
#define VOICE_DELAY 1500
#define TIMER_VOICE 1

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_PREVIOUS,
    HOTSPOT_NEXT
};

static int gallery_HandleEvent(Event *event);
static void gallery_Begin(intptr_t data);
static void gallery_Show(int character);
static void gallery_StopTimer(void);
static void gallery_ButtonClick(int hotspot, int x, int y);
static void gallery_Leave(void);
static void gallery_Step(int step);
static int gallery_KeyPress(int key);
static void gallery_Timer(int position, intptr_t data);
static void gallery_AnimFinished(Anim *anim);

static const Point positions[CHARACTER_COUNT] = {{206, 131}, {244, 158}, {197, 27}, {135, 42}, {146, 29}, {106, 9}};

static Anim picture = {" ", 0, 1, 1};
static Anim voice = {" ", 1};

Scene GALLERY_scene = {SCENE_ACTIVITY, "gallery", "tvroom", "gallery:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, gallery_HandleEvent, 0};

static int current;
static Timer *voiceTimer;

static int gallery_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        gallery_Begin(event->data);
        break;
    case EVENT_BUTTON_CLICK:
        gallery_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        return gallery_KeyPress(event->position);
    case EVENT_TIMER:
        gallery_Timer(event->position, event->data);
        break;
    case EVENT_ANIM_FINISHED:
        gallery_AnimFinished((Anim *)event->data);
        break;
    }
    return 0;
}

static void gallery_Begin(intptr_t data)
{
    SUBTITLE_Load();
    BUTTON_Init();
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_PREVIOUS, 678, 549, "prev_0", "prev_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_NEXT, 741, 549, "next_0", "next_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    voiceTimer = NULL;
    gallery_Show(0);
    MUSIC_Play("theme", 0);
}

static void gallery_Show(int character)
{
    if (SCENE_IsAdded(&picture))
        SCENE_RemoveAnim(&picture);
    if (SCENE_IsAdded(&voice))
        SCENE_RemoveAnim(&voice);
    gallery_StopTimer();
    sprintf(picture.name, "character_%02d", character + 1);
    SCENE_AddAnim(&picture, positions[character].x, positions[character].y, 0);
    sprintf(voice.name, "character_%02d", character + 1);
    voiceTimer = EVENT_AddTimer(EVENT_GetTime() + VOICE_DELAY, 0, TIMER_VOICE);
    current = character;
}

static void gallery_StopTimer(void)
{
    if (voiceTimer) {
        EVENT_RemoveTimer(voiceTimer);
        voiceTimer = NULL;
    }
}

static void gallery_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        gallery_Leave();
        break;
    case HOTSPOT_NEXT:
        gallery_Step(1);
        break;
    case HOTSPOT_PREVIOUS:
        gallery_Step(-1);
        break;
    }
}

static void gallery_Leave(void)
{
    Visit visit = {0};

    PROFILE_GetVisit("tvroom", &visit);
    if (visit.count > 0)
        GAME_GoBack();
    else
        GAME_SetScene("sceneindex", 0);
}

static void gallery_Step(int step)
{
    int next = step + current;

    if (next < 0)
        next += CHARACTER_COUNT;
    gallery_Show(next % CHARACTER_COUNT);
}

static int gallery_KeyPress(int key)
{
    switch (key) {
    case VK_ESCAPE:
        gallery_Leave();
        return 1;
    case VK_SPACE:
        gallery_StopTimer();
        if (SCENE_IsAdded(&voice))
            SCENE_RemoveAnim(&voice);
        break;
    }
    return 0;
}

static void gallery_Timer(int position, intptr_t data)
{
    switch (data) {
    case TIMER_VOICE:
        SCENE_PlayAnim(&voice);
        break;
    }
}

static void gallery_AnimFinished(Anim *anim)
{
    if (anim == &voice)
        SCENE_RemoveAnim(anim);
}
