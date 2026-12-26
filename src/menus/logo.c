#include "menus/logo.h"

#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/mouse.h"

static int logo_HandleEvent(Event *event);
static void logo_Begin(intptr_t data);
static void logo_AnimFinished(Anim *anim);

static Anim credits = {"credits", 1, 1, 1, 0, 0, 104, 55};

Scene LOGO_scene = {
    SCENE_MENU, "logo", "birthday", "logo:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, logo_HandleEvent, 0};

static int logo_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        logo_Begin(event->data);
        break;
    case EVENT_KEY_PRESS:
        if (event->position == '\t')
            return 1;
        break;
    case EVENT_ANIM_FINISHED:
        logo_AnimFinished((Anim *)event->data);
        break;
    }
    return 0;
}

static void logo_Begin(intptr_t data)
{
    EVENT_SetCursor(CURSOR_none);
    SCENE_PlayAnim(&credits);
}

static void logo_AnimFinished(Anim *anim)
{
    if (anim == &credits)
        GAME_GoBack();
}
