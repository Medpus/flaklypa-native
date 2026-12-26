#include "dialogs/listdlg.h"

#include <stddef.h>

#include "engine/bitfont.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"
#include "gui/listbox.h"
#include "gui/slider.h"

#define HANDLER_PRIORITY 50

#define DIALOG_Z 100
#define ITEM_Z (DIALOG_Z + 1)

#define DIALOG_WIDTH 320
#define DIALOG_HEIGHT 483

#define BUTTON_TOP 427
#define RIGHT_BUTTON_LEFT 215
#define MIDDLE_BUTTON_LEFT 126

#define SLIDER_LEFT 277
#define SLIDER_TOP 86
#define SLIDER_WIDTH 15
#define SLIDER_HEIGHT 290
#define UP_LEFT 271
#define UP_TOP 49
#define DOWN_LEFT 272
#define DOWN_TOP 390

#define OK_BUTTON 1000
#define CANCEL_BUTTON 1001
#define LIST_SLIDER 1002

#define KEY_ENTER 13
#define KEY_ESCAPE 27

enum {
    RESULT_OK = 1,
    RESULT_CANCEL
};

static Dialog dialog = {"listdlg", 1};
static Rect listRect = {20, 61, 258, 410};
static Rect titleRect = {17, 13, 286, 40};

static Anim titleLabel;
static Listbox list;
static Font smallFont;
static Font largeFont;
static int result;
static int done;

static void listdlg_CreateButtons(int flags);
static void listdlg_CreateSlider(int count);
static void listdlg_CreateList(void *items, intptr_t *values, int count, int flags);
static int listdlg_HandleEvent(Event *event);
static void listdlg_ButtonClick(int hotspot, int x, int y);
static void listdlg_Answer(int answer);
static void listdlg_Close(void);
static void listdlg_DestroyButtons(void);
static void listdlg_MouseDown(int hotspot, int x, int y);
static void listdlg_KeyPress(int key);
static void listdlg_Scroll(int slider, int top);
static void listdlg_Cancel(void);

int LISTDLG_ShowAt(int x, int y, char *title, void *items, intptr_t *values, int count, int flags, intptr_t *value)
{
    int selected;

    GAME_Pause(1);
    DIALOG_Open(&dialog, x, y, DIALOG_Z);
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&largeFont, "Amerigo BT_14_");
    DIALOG_AddText(&dialog, &titleLabel, &titleRect, ITEM_Z, &largeFont, title, ALIGN_CENTER | ALIGN_MIDDLE);
    listdlg_CreateButtons(flags);
    listdlg_CreateList(items, values, count, flags);
    listdlg_CreateSlider(count);
    HANDLER_Add(HANDLER_PRIORITY, listdlg_HandleEvent);
    if (value)
        *value = 0;
    done = 0;
    result = RESULT_CANCEL;
    do {
    } while (GAME_Run() && !done);
    selected = LISTBOX_GetSelected(&list);
    LISTBOX_GetItem(&list, selected, NULL, value);
    LISTBOX_Destroy(&list);
    GAME_Pause(0);
    if (result == RESULT_OK && selected >= 0)
        return selected;
    return -1;
}

static void listdlg_CreateButtons(int flags)
{
    int x = RIGHT_BUTTON_LEFT;

    BUTTON_SetFont(&smallFont);
    BUTTON_SetZ(ITEM_Z);
    if (flags & LISTDLG_CANCEL) {
        DIALOG_AddButton(&dialog, CANCEL_BUTTON, x, BUTTON_TOP, "button_0", "button_1", NULL, NULL,
            LANGUAGE_GetText("interfaceh:CANCEL"), NULL, 0);
        x = MIDDLE_BUTTON_LEFT;
    }
    DIALOG_AddButton(&dialog, OK_BUTTON, x, BUTTON_TOP, "button_0", "button_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:OK"), NULL, 0);
}

static void listdlg_CreateSlider(int count)
{
    SLIDER_SetZ(ITEM_Z);
    DIALOG_AddSlider(&dialog, LIST_SLIDER, SLIDER_LEFT, SLIDER_TOP, SLIDER_WIDTH, SLIDER_HEIGHT, "thumb",
        SLIDER_VERTICAL);
    DIALOG_AddScrollButton(&dialog, LIST_SLIDER, UP_LEFT, UP_TOP, "up_0", "up_1", SLIDER_DECREASE);
    DIALOG_AddScrollButton(&dialog, LIST_SLIDER, DOWN_LEFT, DOWN_TOP, "down_0", "down_1", SLIDER_INCREASE);
    SLIDER_SetRange(LIST_SLIDER, 0, count - list.visibleRows);
}

static void listdlg_CreateList(void *items, intptr_t *values, int count, int flags)
{
    Point size, position;
    Rect rect;
    int z;

    RECT_GetSize(&listRect, &size.x, &size.y);
    position.x = dialog.rect.left + listRect.left;
    position.y = dialog.rect.top + listRect.top;
    RECT_Make(&rect, position.x, position.y, size.x, size.y);
    z = LISTBOX_SetZ(ITEM_Z);
    if (flags & LISTDLG_TEXT)
        LISTBOX_CreateText(&list, &rect, items, values, count);
    else
        LISTBOX_Create(&list, &rect, items, values, count, LISTBOX_SHARED_SURFACES);
    LISTBOX_SetZ(z);
}

int LISTDLG_Show(char *title, void *items, intptr_t *values, int count, int flags, intptr_t *value)
{
    Point position;

    DIALOG_Center(&position.x, &position.y, DIALOG_WIDTH, DIALOG_HEIGHT, ALIGN_CENTER | ALIGN_MIDDLE);
    return LISTDLG_ShowAt(position.x, position.y, title, items, values, count, flags, value);
}

static int listdlg_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        listdlg_Cancel();
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_KEY_PRESS:
        listdlg_KeyPress(event->position);
        break;
    case EVENT_MOUSE_DOWN:
        listdlg_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        listdlg_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DRAG:
        SLIDER_Drag(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        break;
    case EVENT_DROP:
        SLIDER_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        break;
    case EVENT_SLIDER_CHANGE:
        listdlg_Scroll(event->position, event->hotspot);
        break;
    }
    return 1;
}

static void listdlg_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case OK_BUTTON:
        listdlg_Answer(RESULT_OK);
        break;
    case CANCEL_BUTTON:
        listdlg_Answer(RESULT_CANCEL);
        break;
    default:
        SLIDER_ButtonClick(hotspot, x, y);
        break;
    }
}

static void listdlg_Answer(int answer)
{
    listdlg_Close();
    done = 1;
    result = answer;
}

static void listdlg_Close(void)
{
    listdlg_DestroyButtons();
    LABEL_Destroy(&titleLabel);
    SLIDER_Destroy(LIST_SLIDER);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&largeFont);
    HANDLER_Remove(HANDLER_PRIORITY, listdlg_HandleEvent);
    DIALOG_Close(&dialog);
}

static void listdlg_DestroyButtons(void)
{
    BUTTON_Destroy(OK_BUTTON);
    BUTTON_Destroy(CANCEL_BUTTON);
}

static void listdlg_MouseDown(int hotspot, int x, int y)
{
    BUTTON_MouseDown(hotspot, x, y);
    SLIDER_Click(LIST_SLIDER, x, y);
    LISTBOX_Click(&list, x, y);
}

static void listdlg_KeyPress(int key)
{
    switch (key) {
    case KEY_ENTER:
        listdlg_Answer(RESULT_OK);
        break;
    case KEY_ESCAPE:
        listdlg_Answer(RESULT_CANCEL);
        break;
    default:
        if (LISTBOX_KeyPress(&list, key) >= 0)
            SLIDER_SetValue(LIST_SLIDER, list.top);
        break;
    }
}

static void listdlg_Scroll(int slider, int top)
{
    LISTBOX_SetTop(&list, top);
}

static void listdlg_Cancel(void)
{
    listdlg_Answer(RESULT_CANCEL);
}
