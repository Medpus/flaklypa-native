#include "rooms/town.h"

#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "gui/dialog.h"
#include "gui/subtitle.h"

#define SHADE_Z 5
#define FRAME_Z 7

static int town_HandleEvent(Event *event);
static void town_Begin(intptr_t data);
static void town_KeyPress(int key);
static void town_AnimFinished(Anim *anim);
static void town_End(void);

static Anim bike = {"bike", 1, 1, 1, 0, 0, 0, 397};
static Anim birds = {"birds", 1, 1, 1, 0, 0, 148, 102};
static Anim ben = {"ben", 1, 1, 1, 0, 0, 0, 410};
static Anim frame = {"frame", 0, 1, 0, 0, 0, 206, 143};
static Anim reel1 = {"reel1", 1, 1, 0, 0, 0, 240, 180, 0, 0, 10};

Scene TOWN_scene = {
    SCENE_STORY, "town", "outtent", "town:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, town_HandleEvent, 0};

static intptr_t destination;

static int town_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        town_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        town_End();
        break;
    case EVENT_KEY_PRESS:
        town_KeyPress(event->position);
        return event->position == VK_ESCAPE;
    case EVENT_ANIM_FINISHED:
        town_AnimFinished((Anim *)event->data);
        break;
    }
    return 0;
}

static void town_Begin(intptr_t data)
{
    MUSIC_Play("subgame10", 0);
    SUBTITLE_Load();
    EVENT_SetCursor(CURSOR_none);
    destination = data;
    switch (destination) {
    case TOWN_TO_BUILDACAR:
        SCENE_PlayAnim(&ben);
        break;
    default:
        SCENE_PlayAnim(&bike);
        break;
    }
}

static void town_KeyPress(int key)
{
    if (key == VK_ESCAPE || key == ' ') {
        switch (destination) {
        case TOWN_TO_BUILDACAR:
            GAME_SetScene("buildacar", 0);
            break;
        default:
            GAME_SetScene("outtent", 0);
            break;
        }
    }
}

static void town_AnimFinished(Anim *anim)
{
    if (anim == &bike) {
        GAME_SetScene("outtent", 0);
    } else if (anim == &ben) {
        SCENE_RemoveAnim(anim);
        SCENE_AddAnim(&frame, -1, -1, FRAME_Z);
        SCENE_PlayAnim(&reel1);
        MUSIC_Stop();
        DIALOG_ShowShade(NULL, SHADE_Z);
    } else if (anim == &reel1) {
        GAME_SetScene("buildacar", 0);
    }
}

static void town_End(void)
{
    DIALOG_HideShade();
}
