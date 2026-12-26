#include "dialogs/navigate.h"

#include "dialogs/help.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "gui/button.h"
#include "gui/dialog.h"

#define NAVIGATE_Z 500
#define OFFSET_X 82
#define OFFSET_Y 62
#define HANDLER_PRIORITY 50
#define RESULT_PRIORITY -10

enum {
    NAVIGATE_CHOSEN = 1,
    NAVIGATE_CANCELLED
};

static Dialog dialog = {"navigate", 1};

static intptr_t nextData;
static intptr_t previousData;
static char *previousScene;
static int done;
static char *nextScene;

static void navigate_Open(char *next, char *previous, intptr_t *data);
static void navigate_Finish(int result);
static void navigate_Destroy(void);
static int navigate_HandleEvent(Event *event);
static void navigate_MouseDown(int hotspot, int x, int y);
static void navigate_ButtonClick(int hotspot, int x, int y);
static void navigate_KeyPress(int key);
static void navigate_EndScene(void);
static int navigate_HandleResult(Event *event);

void NAVIGATE_Show(char *next, char *previous, intptr_t *data)
{
    GAME_Pause(1);
    navigate_Open(next, previous, data);
    done = 0;
    do {
    } while (GAME_Run() && !done);
    GAME_Pause(0);
}

static void navigate_Open(char *next, char *previous, intptr_t *data)
{
    Point position;

    EVENT_GetMousePosition(&position.x, &position.y);
    position.x -= OFFSET_X;
    position.y -= OFFSET_Y;
    DIALOG_Open(&dialog, position.x, position.y, NAVIGATE_Z);
    BUTTON_SetZ(NAVIGATE_Z + 1);
    DIALOG_AddButton(&dialog, NAVIGATE_NEXT, 91, 27, "next_0", "next_1", "next_2", 0, 0, 0, BUTTON_TRANSPARENT);
    DIALOG_AddButton(&dialog, NAVIGATE_PREVIOUS, 4, 25, "prev_0", "prev_1", "prev_2", 0, 0, 0, BUTTON_TRANSPARENT);
    DIALOG_AddButton(&dialog, NAVIGATE_HELP, 59, 5, "help_0", "help_1", "help_2", 0, 0, 0, BUTTON_TRANSPARENT);
    DIALOG_AddButton(&dialog, NAVIGATE_EXIT, 59, 71, "exit_0", "exit_1", "exit_2", 0, 0, 0, BUTTON_TRANSPARENT);
    nextScene = next;
    if (!next)
        BUTTON_SetState(NAVIGATE_NEXT, BUTTON_DISABLED);
    previousScene = previous;
    if (!previous)
        BUTTON_SetState(NAVIGATE_PREVIOUS, BUTTON_DISABLED);
    if (data) {
        nextData = data[0];
        previousData = data[1];
    } else {
        nextData = 0;
        previousData = 0;
    }
    HANDLER_Add(HANDLER_PRIORITY, navigate_HandleEvent);
    HANDLER_Add(RESULT_PRIORITY, navigate_HandleResult);
}

void NAVIGATE_Go(int button)
{
    navigate_Finish(NAVIGATE_CHOSEN);
    switch (button) {
    case NAVIGATE_NEXT:
        GAME_SetScene(nextScene, nextData);
        break;
    case NAVIGATE_PREVIOUS:
        GAME_SetScene(previousScene, previousData);
        break;
    case NAVIGATE_HELP:
        HELP_Show();
        break;
    case NAVIGATE_EXIT:
        GAME_GoBack();
        break;
    }
}

static void navigate_Finish(int result)
{
    done = 1;
    navigate_Destroy();
}

static void navigate_Destroy(void)
{
    BUTTON_Destroy(NAVIGATE_NEXT);
    BUTTON_Destroy(NAVIGATE_PREVIOUS);
    BUTTON_Destroy(NAVIGATE_HELP);
    BUTTON_Destroy(NAVIGATE_EXIT);
    HANDLER_Remove(HANDLER_PRIORITY, navigate_HandleEvent);
    HANDLER_Remove(RESULT_PRIORITY, navigate_HandleResult);
    if (DIALOG_IsOpen(&dialog))
        DIALOG_Close(&dialog);
}

void NAVIGATE_Close(void)
{
    navigate_Finish(NAVIGATE_CANCELLED);
}

static int navigate_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        navigate_EndScene();
        return 0;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_MOUSE_DOWN:
        navigate_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_RIGHT_MOUSE_DOWN:
        navigate_Finish(NAVIGATE_CANCELLED);
    default:
        return 1;
    case EVENT_KEY_PRESS:
        navigate_KeyPress(event->position);
        break;
    case EVENT_BUTTON_CLICK:
        navigate_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_NAVIGATE:
        return 0;
    }
    return 1;
}

static void navigate_MouseDown(int hotspot, int x, int y)
{
    if (hotspot >= NAVIGATE_PREVIOUS && hotspot <= NAVIGATE_EXIT)
        BUTTON_MouseDown(hotspot, x, y);
    else
        navigate_Finish(NAVIGATE_CANCELLED);
}

static void navigate_ButtonClick(int hotspot, int x, int y)
{
    if (hotspot >= NAVIGATE_PREVIOUS && hotspot <= NAVIGATE_EXIT)
        HANDLER_Post(EVENT_NAVIGATE, hotspot, 0, 0, 0, 0, 0, 0);
}

static void navigate_KeyPress(int key)
{
    switch (key) {
    case VK_RETURN:
    case VK_ESCAPE:
        navigate_Finish(NAVIGATE_CANCELLED);
        break;
    case VK_LEFT:
        navigate_ButtonClick(NAVIGATE_PREVIOUS, 0, 0);
        break;
    case VK_RIGHT:
        navigate_ButtonClick(NAVIGATE_NEXT, 0, 0);
        break;
    case VK_UP:
        navigate_ButtonClick(NAVIGATE_HELP, 0, 0);
        break;
    case VK_DOWN:
        navigate_ButtonClick(NAVIGATE_EXIT, 0, 0);
        break;
    }
}

static void navigate_EndScene(void)
{
    navigate_Finish(NAVIGATE_CANCELLED);
}

static int navigate_HandleResult(Event *event)
{
    if (event->type == EVENT_NAVIGATE)
        NAVIGATE_Go(event->position);
    return 1;
}
