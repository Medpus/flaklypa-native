#include "dialogs/ctrlcfg.h"

#include <stdio.h>
#include <string.h>

#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/joystick.h"
#include "engine/language.h"
#include "engine/platform.h"
#include "engine/scene.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"

#define CTRLCFG_Z 500
#define HANDLER_PRIORITY 50
#define KEY_NAME_SIZE 32
#define FIRST_GAME_KEY 4
#define UNASSIGNED '?'

#define OK_BUTTON 5001
#define CANCEL_BUTTON 5002
#define RESET_BUTTON 5003
#define ACCELERATE_BUTTON 5004
#define REVERSE_BUTTON 5005
#define LEFT_BUTTON 5006
#define RIGHT_BUTTON 5007
#define TRICK_BUTTON 5008
#define HORN_BUTTON 5009
#define DEVICE_GROUP 1
#define KEYBOARD_BUTTON 5010
#define JOYSTICK1_BUTTON 5011
#define JOYSTICK2_BUTTON 5012

#define JOYSTICK_INPUTS 8
#define KEY_NAMES 15

enum {
    ACTION_ACCELERATE,
    ACTION_REVERSE,
    ACTION_LEFT,
    ACTION_RIGHT,
    ACTION_TRICK,
    ACTION_HORN,
    ACTIONS
};

typedef struct {
    int key;
    char *name;
} KeyName;

static Dialog dialog = {"ctrlcfg"};
static char *actionNames[ACTIONS] = {
    "ctrlcfg:ACCELERATE",
    "ctrlcfg:REVERSE",
    "ctrlcfg:LEFT",
    "ctrlcfg:RIGHT",
    "ctrlcfg:TRICK",
    "ctrlcfg:HORN",
};
static int changeButtons[ACTIONS] = {
    ACCELERATE_BUTTON,
    REVERSE_BUTTON,
    LEFT_BUTTON,
    RIGHT_BUTTON,
    TRICK_BUTTON,
    HORN_BUTTON,
};
static int joystickInputs[JOYSTICK_INPUTS] = {
    JOYSTICK_UP,
    JOYSTICK_DOWN,
    JOYSTICK_LEFT,
    JOYSTICK_RIGHT,
    JOYSTICK_BUTTON1,
    JOYSTICK_BUTTON2,
    JOYSTICK_BUTTON3,
    JOYSTICK_BUTTON4,
};
static KeyName keyNames[KEY_NAMES] = {
    {VK_RETURN, "ctrlcfg:RETURN"},
    {VK_SPACE, "ctrlcfg:SPACE"},
    {VK_UP, "ctrlcfg:ARROW_UP"},
    {VK_DOWN, "ctrlcfg:ARROW_DOWN"},
    {VK_LEFT, "ctrlcfg:ARROW_LEFT"},
    {VK_RIGHT, "ctrlcfg:ARROW_RIGHT"},
    {VK_SHIFT, "ctrlcfg:SHIFT"},
    {VK_CONTROL, "ctrlcfg:CONTROL"},
    {VK_TAB, "ctrlcfg:TAB"},
    {VK_INSERT, "ctrlcfg:INS"},
    {VK_DELETE, "ctrlcfg:DEL"},
    {VK_HOME, "ctrlcfg:HOME"},
    {VK_END, "ctrlcfg:END"},
    {VK_NEXT, "ctrlcfg:PGDN"},
    {VK_PRIOR, "ctrlcfg:PGUP"},
};

static int done;
static int *capture;
static Controls settings;
static Controls *target;
static int player;
static int waiting;
static Font labelFont;
static Font keyFont;
static Font titleFont;
static Font buttonFont;
static Anim title;
static Anim subtitle;
static Anim nameLabels[ACTIONS];
static Anim keyLabels[ACTIONS];

static void ctrlcfg_UpdateKeys(void);
static int ctrlcfg_GetKey(ControlSet *set, int action);
static void ctrlcfg_GetKeyName(char *name, int key, int device);
static int ctrlcfg_HandleEvent(Event *event);
static void ctrlcfg_MouseDown(int hotspot, int x, int y);
static void ctrlcfg_MouseUp(int hotspot, int x, int y);
static void ctrlcfg_Enter(int hotspot);
static void ctrlcfg_Leave(int hotspot);
static void ctrlcfg_KeyPress(int key);
static void ctrlcfg_Accept(void);
static int ctrlcfg_UsesKey(ControlSet *set, int key);
static void ctrlcfg_Assign(int key);
static void ctrlcfg_PollJoystick(void);
static void ctrlcfg_ButtonClick(int hotspot, int x, int y);
static void ctrlcfg_Capture(int *key);

void CTRLCFG_Show(Controls *controls, int playerIndex)
{
    Rect rect;
    int i;

    player = playerIndex;
    target = controls;
    settings = *controls;
    BITFONT_Load(&buttonFont, "Amerigo BT_10_");
    BITFONT_Load(&labelFont, "Amerigo BT_10_");
    BITFONT_Load(&titleFont, "Amerigo BT_14_");
    BITFONT_Load(&keyFont, "Amerigo BT_10_");
    DIALOG_Open(&dialog, 226, 93, CTRLCFG_Z);
    BUTTON_SetZ(CTRLCFG_Z + 1);
    BUTTON_SetFont(&buttonFont);
    DIALOG_AddButton(&dialog, CANCEL_BUTTON, 251, 367, "button_0", "button_1", 0, 0,
        LANGUAGE_GetText("interfaceh:CANCEL"), 0, 0);
    DIALOG_AddButton(&dialog, OK_BUTTON, 165, 367, "button_0", "button_1", 0, 0, LANGUAGE_GetText("interfaceh:OK"), 0,
        0);
    DIALOG_AddButton(&dialog, RESET_BUTTON, 10, 367, "button_0", "button_1", 0, 0, LANGUAGE_GetText("ctrlcfg:RESET"), 0,
        0);
    RECT_Make(&rect, 13, 11, 318, 30);
    DIALOG_AddText(&dialog, &title, &rect, CTRLCFG_Z + 1, &titleFont, LANGUAGE_GetText("ctrlcfg:TITLE"), ALIGN_CENTER);
    DIALOG_AddRadioButton(&dialog, DEVICE_GROUP, KEYBOARD_BUTTON, 23, 87, "kb_0", "kb_1", "kb_grey", 0, 0, 0, 0);
    DIALOG_AddRadioButton(&dialog, DEVICE_GROUP, JOYSTICK1_BUTTON, 127, 87, "gp1_0", "gp1_1", "gp1_grey", 0, 0, 0, 0);
    DIALOG_AddRadioButton(&dialog, DEVICE_GROUP, JOYSTICK2_BUTTON, 230, 87, "gp2_0", "gp2_1", "gp2_grey", 0, 0, 0, 0);
    for (i = 0; i < JOYSTICK_COUNT; i++) {
        Joystick *joystick = JOYSTICK_Get(i);

        if (!joystick || !joystick->connected)
            BUTTON_SetState(JOYSTICK1_BUTTON + i, BUTTON_DISABLED);
    }
    switch (settings.sets[settings.selected].device) {
    case JOYSTICK_KEYBOARD:
        BUTTON_SetState(KEYBOARD_BUTTON, BUTTON_PRESSED);
        break;
    case JOYSTICK_FIRST:
        BUTTON_SetState(JOYSTICK1_BUTTON, BUTTON_PRESSED);
        break;
    case JOYSTICK_SECOND:
        BUTTON_SetState(JOYSTICK2_BUTTON, BUTTON_PRESSED);
        break;
    }
    RECT_Make(&rect, 241, 233, 220, 32);
    for (i = 0; i < ACTIONS; i++) {
        LABEL_CreateText(&nameLabels[i], &rect, CTRLCFG_Z + 1, &labelFont, LANGUAGE_GetText(actionNames[i]),
            ALIGN_MIDDLE);
        LABEL_Create(&keyLabels[i], 366, rect.top, 100, 32, CTRLCFG_Z + 1);
        DIALOG_AddButton(&dialog, changeButtons[i], 246, rect.top - 90, "button_0", "button_1", 0, 0,
            LANGUAGE_GetText("ctrlcfg:CHANGE"), 0, 0);
        rect.top += 32;
        rect.bottom = rect.top + 32;
    }
    ctrlcfg_UpdateKeys();
    HANDLER_Add(HANDLER_PRIORITY, ctrlcfg_HandleEvent);
    done = 0;
    waiting = 0;
    do {
    } while (GAME_Run() && !done);
    for (i = 0; i < ACTIONS; i++) {
        LABEL_Destroy(&nameLabels[i]);
        LABEL_Destroy(&keyLabels[i]);
        BUTTON_Destroy(changeButtons[i]);
    }
    BUTTON_Destroy(OK_BUTTON);
    BUTTON_Destroy(CANCEL_BUTTON);
    BUTTON_Destroy(RESET_BUTTON);
    BUTTON_Destroy(KEYBOARD_BUTTON);
    BUTTON_Destroy(JOYSTICK1_BUTTON);
    BUTTON_Destroy(JOYSTICK2_BUTTON);
    LABEL_Destroy(&title);
    LABEL_Destroy(&subtitle);
    DRAW_DestroyFont(&buttonFont);
    DRAW_DestroyFont(&labelFont);
    DRAW_DestroyFont(&titleFont);
    DRAW_DestroyFont(&keyFont);
    HANDLER_Remove(HANDLER_PRIORITY, ctrlcfg_HandleEvent);
    DIALOG_Close(&dialog);
}

static void ctrlcfg_UpdateKeys(void)
{
    int i;

    for (i = 0; i < ACTIONS; i++) {
        ControlSet *set = &settings.sets[settings.selected];
        char name[KEY_NAME_SIZE];

        ctrlcfg_GetKeyName(name, ctrlcfg_GetKey(set, i), set->device);
        LABEL_Print(&keyLabels[i], &keyFont, name, ALIGN_RIGHT | ALIGN_MIDDLE);
    }
}

static int ctrlcfg_GetKey(ControlSet *set, int action)
{
    switch (action) {
    case ACTION_ACCELERATE:
        return set->accelerate;
    case ACTION_REVERSE:
        return set->reverse;
    case ACTION_LEFT:
        return set->left;
    case ACTION_RIGHT:
        return set->right;
    case ACTION_TRICK:
        return set->trick;
    case ACTION_HORN:
        return set->horn;
    }
    return -1;
}

static void ctrlcfg_GetKeyName(char *name, int key, int device)
{
    int i;

    if (device == JOYSTICK_KEYBOARD) {
        for (i = 0; i < KEY_NAMES; i++) {
            if (key == keyNames[i].key) {
                strcpy(name, LANGUAGE_GetText(keyNames[i].name));
                return;
            }
        }
        sprintf(name, "%c", key);
        return;
    }
    switch (key) {
    case JOYSTICK_UP:
        strcpy(name, LANGUAGE_GetText("ctrlcfg:JOY_UP"));
        break;
    case JOYSTICK_DOWN:
        strcpy(name, LANGUAGE_GetText("ctrlcfg:JOY_DOWN"));
        break;
    case JOYSTICK_LEFT:
        strcpy(name, LANGUAGE_GetText("ctrlcfg:JOY_LEFT"));
        break;
    case JOYSTICK_RIGHT:
        strcpy(name, LANGUAGE_GetText("ctrlcfg:JOY_RIGHT"));
        break;
    case JOYSTICK_BUTTON1:
        strcpy(name, LANGUAGE_GetText("ctrlcfg:BUTTON1"));
        break;
    case JOYSTICK_BUTTON2:
        strcpy(name, LANGUAGE_GetText("ctrlcfg:BUTTON2"));
        break;
    case JOYSTICK_BUTTON3:
        strcpy(name, LANGUAGE_GetText("ctrlcfg:BUTTON3"));
        break;
    case JOYSTICK_BUTTON4:
        strcpy(name, LANGUAGE_GetText("ctrlcfg:BUTTON4"));
        break;
    default:
        strcpy(name, "??");
        break;
    }
}

static int ctrlcfg_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_MOUSE_DOWN:
        ctrlcfg_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_MOUSE_UP:
        ctrlcfg_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_KEY_PRESS:
        ctrlcfg_KeyPress(event->position);
        return 1;
    case EVENT_TICK:
        ctrlcfg_PollJoystick();
        return 1;
    case EVENT_HOTSPOT_ENTER:
        ctrlcfg_Enter(event->hotspot);
        return 1;
    case EVENT_HOTSPOT_LEAVE:
        ctrlcfg_Leave(event->hotspot);
        return 1;
    case EVENT_BUTTON_CLICK:
        ctrlcfg_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    }
    return 1;
}

static void ctrlcfg_MouseDown(int hotspot, int x, int y)
{
    if (!waiting)
        BUTTON_MouseDown(hotspot, x, y);
}

static void ctrlcfg_MouseUp(int hotspot, int x, int y)
{
    if (!waiting)
        BUTTON_MouseUp(hotspot, x, y);
}

static void ctrlcfg_Enter(int hotspot)
{
    if (!waiting)
        BUTTON_Enter(hotspot);
}

static void ctrlcfg_Leave(int hotspot)
{
    if (!waiting)
        BUTTON_Leave(hotspot);
}

static void ctrlcfg_KeyPress(int key)
{
    if (key >= FIRST_GAME_KEY) {
        if (waiting) {
            ControlSet *set = &settings.sets[settings.selected];

            if (key != VK_ESCAPE) {
                if (set->device == JOYSTICK_KEYBOARD && (key < VK_F1 || key > VK_F24)
                    && (!ctrlcfg_UsesKey(set, key) || key == *capture))
                    ctrlcfg_Assign(key);
            } else {
                waiting = 0;
            }
        } else {
            switch (key) {
            case VK_RETURN:
                ctrlcfg_Accept();
                break;
            case VK_ESCAPE:
                done = 1;
                break;
            }
        }
    }
}

static void ctrlcfg_Accept(void)
{
    *target = settings;
    done = 1;
}

static int ctrlcfg_UsesKey(ControlSet *set, int key)
{
    if (set->accelerate == key || set->reverse == key || set->left == key || set->right == key || set->trick == key
        || set->horn == key)
        return 1;
    return 0;
}

static void ctrlcfg_Assign(int key)
{
    *capture = key;
    waiting = 0;
    ctrlcfg_UpdateKeys();
}

static void ctrlcfg_PollJoystick(void)
{
    ControlSet *set = &settings.sets[settings.selected];

    if (waiting && set->device != JOYSTICK_KEYBOARD) {
        int i;

        for (i = 0; i < JOYSTICK_INPUTS; i++)
            if (JOYSTICK_IsPressed(set->joystick, joystickInputs[i]))
                ctrlcfg_Assign(joystickInputs[i]);
    }
}

static void ctrlcfg_ButtonClick(int hotspot, int x, int y)
{
    ControlSet *set = &settings.sets[settings.selected];

    switch (hotspot) {
    case ACCELERATE_BUTTON:
        ctrlcfg_Capture(&set->accelerate);
        break;
    case REVERSE_BUTTON:
        ctrlcfg_Capture(&set->reverse);
        break;
    case LEFT_BUTTON:
        ctrlcfg_Capture(&set->left);
        break;
    case RIGHT_BUTTON:
        ctrlcfg_Capture(&set->right);
        break;
    case TRICK_BUTTON:
        ctrlcfg_Capture(&set->trick);
        break;
    case HORN_BUTTON:
        ctrlcfg_Capture(&set->horn);
        break;
    case CANCEL_BUTTON:
        done = 1;
        break;
    case OK_BUTTON:
        ctrlcfg_Accept();
        break;
    case RESET_BUTTON:
        RACE_SetDefaultControls(set, player, set->device);
        ctrlcfg_UpdateKeys();
        break;
    case KEYBOARD_BUTTON:
        settings.selected = 0;
        ctrlcfg_UpdateKeys();
        break;
    case JOYSTICK1_BUTTON:
        settings.selected = 1;
        ctrlcfg_UpdateKeys();
        break;
    case JOYSTICK2_BUTTON:
        settings.selected = 2;
        ctrlcfg_UpdateKeys();
        break;
    }
}

static void ctrlcfg_Capture(int *key)
{
    *key = UNASSIGNED;
    capture = key;
    waiting = 1;
    ctrlcfg_UpdateKeys();
}
