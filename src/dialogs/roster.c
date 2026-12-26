#include "dialogs/roster.h"

#include <stdio.h>
#include <string.h>

#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/scene.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"

#define ROSTER_Z 500
#define CAR_Z 1000
#define HANDLER_PRIORITY 50
#define NO_TIME 0x7fffffff
#define TIME_SIZE 64
#define OK_BUTTON 666
#define BASE_IMAGE "../../common/dialogue/roster/base"

typedef struct {
    int unused;
    Anim position;
    Anim car;
    Anim base;
    Anim name;
    Rect nameRect;
    Anim time;
    Rect timeRect;
} Slot;

static Dialog dialog = {"roster", 1};
static Point dialogPosition = {204, 38};
static Rect titleRect = {8, 9, 219, 25};
static Point slotPositions[ROSTER_CARS] = {{11, 33}, {119, 33}, {11, 199}, {119, 199}};
static Point okPosition = {75, 367};
static Rect nameRect = {4, 5, 93, 21};
static Point carOffset = {11, 27};
static Point positionOffset = {30, 90};
static Rect timeRect = {4, 131, 93, 153};

static int done;
static Slot slots[ROSTER_CARS];
static Font titleFont;
static Anim title;
static Font buttonFont;
static Font nameFont;
static Font timeFont;

static void roster_ShowCar(int index, Car *car);
static void roster_Open(void);
static void roster_Reset(void);
static void roster_ResetSlot(int index, int x, int y);
static void roster_Close(void);
static int roster_HandleEvent(Event *event);
static void roster_Finish(void);
static void roster_ButtonClick(int hotspot, int x, int y);
static void roster_KeyPress(int key);

void ROSTER_Show(Car **cars)
{
    int i;

    DIALOG_Open(&dialog, dialogPosition.x, dialogPosition.y, ROSTER_Z);
    roster_Open();
    for (i = 0; i < ROSTER_CARS; i++)
        if (cars[i])
            roster_ShowCar(i, cars[i]);
    HANDLER_Add(HANDLER_PRIORITY, roster_HandleEvent);
    done = 0;
    do {
    } while (GAME_Run() && !done);
    roster_Close();
    HANDLER_Remove(HANDLER_PRIORITY, roster_HandleEvent);
    DIALOG_Close(&dialog);
}

static void roster_ShowCar(int index, Car *car)
{
    unsigned int time = car->time;
    Slot *slot = &slots[index];

    sprintf(slot->car.name, "../../common/dialogue/roster/car_%02d", car->number);
    SCENE_AddAnim(&slot->base, -1, -1, CAR_Z);
    SCENE_AddAnim(&slot->car, -1, -1, CAR_Z + 1);
    SCENE_AddAnim(&slot->position, -1, -1, CAR_Z + 1);
    LABEL_CreateInRect(&slot->time, &slot->timeRect, CAR_Z + 1);
    LABEL_CreateInRect(&slot->name, &slot->nameRect, CAR_Z + 1);
    if (car->damage < 1.0f && time < NO_TIME) {
        char text[TIME_SIZE];

        RACE_FormatTime(text, time);
        LABEL_Print(&slot->time, &timeFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
    } else {
        LABEL_Print(&slot->time, &timeFont, "-", ALIGN_CENTER | ALIGN_MIDDLE);
    }
    LABEL_Print(&slot->name, &nameFont, car->name, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void roster_Open(void)
{
    Rect rect;

    roster_Reset();
    BITFONT_Load(&titleFont, "Amerigo BT_10_b");
    BITFONT_Load(&buttonFont, "Amerigo BT_10_");
    BITFONT_Load(&timeFont, "LCD_14_");
    BITFONT_Load(&nameFont, "Amerigo BT_10_b");
    RECT_Set(&rect, titleRect.left + dialogPosition.x, titleRect.top + dialogPosition.y,
        titleRect.right + dialogPosition.x, titleRect.bottom + dialogPosition.y);
    LABEL_CreateInRect(&title, &rect, CAR_Z);
    LABEL_Print(&title, &titleFont, LANGUAGE_GetText("roster:TITLE"), ALIGN_CENTER | ALIGN_MIDDLE);
    BUTTON_Init();
    BUTTON_SetFont(&buttonFont);
    BUTTON_SetZ(CAR_Z);
    DIALOG_AddButton(&dialog, OK_BUTTON, okPosition.x, okPosition.y, "button_0", "button_1", 0, 0, "Ok", 0,
        BUTTON_TRANSPARENT);
}

static void roster_Reset(void)
{
    int i;

    for (i = 0; i < ROSTER_CARS; i++)
        roster_ResetSlot(i, dialogPosition.x + slotPositions[i].x, dialogPosition.y + slotPositions[i].y);
}

static void roster_ResetSlot(int index, int x, int y)
{
    Slot *slot = &slots[index];

    if (SCENE_IsAdded(&slot->base))
        SCENE_RemoveAnim(&slot->base);
    if (SCENE_IsAdded(&slot->car))
        SCENE_RemoveAnim(&slot->car);
    if (SCENE_IsAdded(&slot->position))
        SCENE_RemoveAnim(&slot->position);
    if (SCENE_IsAdded(&slot->time))
        LABEL_Destroy(&slot->time);
    if (SCENE_IsAdded(&slot->name))
        LABEL_Destroy(&slot->name);
    strcpy(slot->base.name, BASE_IMAGE);
    sprintf(slot->position.name, "../../common/dialogue/roster/pos%d", index + 1);
    slot->base.defaultX = x;
    slot->base.defaultY = y;
    slot->car.defaultX = x + carOffset.x;
    slot->car.defaultY = y + carOffset.y;
    slot->position.defaultX = x + positionOffset.x;
    slot->position.defaultY = y + positionOffset.y;
    RECT_Set(&slot->timeRect, x + timeRect.left, y + timeRect.top, x + timeRect.right, y + timeRect.bottom);
    RECT_Set(&slot->nameRect, x + nameRect.left, y + nameRect.top, x + nameRect.right, y + nameRect.bottom);
    slot->unused = 0;
}

static void roster_Close(void)
{
    roster_Reset();
    DRAW_DestroyFont(&titleFont);
    DRAW_DestroyFont(&buttonFont);
    DRAW_DestroyFont(&timeFont);
    DRAW_DestroyFont(&nameFont);
    LABEL_Destroy(&title);
    BUTTON_Destroy(OK_BUTTON);
}

static int roster_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        roster_Finish();
        return 0;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_MOUSE_DOWN:
        BUTTON_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_KEY_PRESS:
        roster_KeyPress(event->position);
        return 1;
    case EVENT_BUTTON_CLICK:
        roster_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    }
    return 1;
}

static void roster_Finish(void)
{
    done = 1;
}

static void roster_KeyPress(int key)
{
    switch (key) {
    case VK_RETURN:
    case VK_ESCAPE:
        roster_Finish();
        break;
    }
}

static void roster_ButtonClick(int hotspot, int x, int y)
{
    done = 1;
}
