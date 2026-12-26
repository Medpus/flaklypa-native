#include "dialogs/calendar.h"

#include <stddef.h>

#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/platform.h"
#include "engine/scene.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"

#define HANDLER_PRIORITY 50

#define MONTHS 12
#define MAX_DAYS 31
#define DAYS_PER_WEEK 7

#define CELL_WIDTH 39
#define CELL_HEIGHT 38
#define GRID_X 13
#define GRID_Y 81
#define GRID_WIDTH 270
#define GRID_HEIGHT 185

#define DIALOG_Z 500
#define BUTTON_Z 505
#define MARK_Z 510
#define LABEL_Z 520

#define FIRST_DAY_HOTSPOT 100

#define BUTTON_PREVIOUS 201
#define BUTTON_NEXT 202
#define BUTTON_OK 203

static const int daysInMonth[MONTHS] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
static char *monthNames[MONTHS] = {"calendar:JAN", "calendar:FEB", "calendar:MAR", "calendar:APR", "calendar:MAY",
    "calendar:JUN", "calendar:JUL", "calendar:AUG", "calendar:SEP", "calendar:OCT", "calendar:NOV", "calendar:DES"};
static Dialog dialog = {"calendar", 1};
static Anim mark = {"../../common/dialogue/calendar/mark", 0, 1, 1};

static Anim monthLabel;
static Font largeFont;
static Anim gridLabel;
static Anim titleLabel;
static Font smallFont;
static int selectedDay;
static int selectedMonth;
static Point position;
static int result;
static int done;

static void calendar_SetDate(int month, int day);
static void calendar_SetMonth(int month);
static void calendar_DrawMonth(int month);
static void calendar_DrawMark(int day);
static void calendar_SetDay(int day);
static void calendar_GetDate(int *month, int *day);
static void calendar_Create(int x, int y);
static void calendar_CreateButtons(void);
static int calendar_HandleEvent(Event *event);
static void calendar_MouseDown(int hotspot, int x, int y);
static int calendar_IsDay(int day);
static void calendar_ButtonClick(int button, int x, int y);
static void calendar_ChangeMonth(int delta);
static void calendar_Close(int value);
static void calendar_Destroy(void);
static void calendar_KeyPress(int key);
static void calendar_MoveDay(int delta);
static void calendar_Cancel(void);

int CALENDAR_Show(int x, int y, int *month, int *day)
{
    GAME_Pause(1);
    calendar_SetDate(*month, *day);
    calendar_Create(x, y);
    result = IDCANCEL;
    done = 0;
    while (!done && GAME_Run())
        ;
    if (result == IDOK)
        calendar_GetDate(month, day);
    GAME_Pause(0);
    return result;
}

static void calendar_SetDate(int month, int day)
{
    calendar_SetMonth(month);
    calendar_SetDay(day);
}

static void calendar_SetMonth(int month)
{
    selectedMonth = CLAMP(month, 0, MONTHS - 1);
    calendar_DrawMonth(selectedMonth);
    calendar_DrawMark(selectedDay);
}

static void calendar_DrawMonth(int month)
{
    int i;

    if (DIALOG_IsOpen(&dialog)) {
        LABEL_Print(&monthLabel, &largeFont, LANGUAGE_GetText(monthNames[month]), ALIGN_CENTER | ALIGN_MIDDLE);
        LABEL_Clear(&gridLabel);
        for (i = 0; i < daysInMonth[month]; i++)
            DRAW_Print(gridLabel.surface, i % DAYS_PER_WEEK * CELL_WIDTH + 8, i / DAYS_PER_WEEK * CELL_HEIGHT + 4,
                &largeFont, 0, "%2d", i + 1);
        SCENE_InvalidateAnim(&gridLabel, NULL);
    }
}

static void calendar_DrawMark(int day)
{
    int x, y;

    if (DIALOG_IsOpen(&dialog)) {
        day--;
        x = day % DAYS_PER_WEEK * CELL_WIDTH + position.x + GRID_X;
        y = day / DAYS_PER_WEEK * CELL_HEIGHT + position.y + GRID_Y;
        if (SCENE_IsAdded(&mark))
            SCENE_MoveAnim(&mark, x, y);
        else
            SCENE_AddAnim(&mark, x, y, MARK_Z);
    }
}

static void calendar_SetDay(int day)
{
    selectedDay = CLAMP(day, 1, MAX_DAYS);
    calendar_DrawMark(MIN(selectedDay, daysInMonth[selectedMonth]));
}

static void calendar_GetDate(int *month, int *day)
{
    *month = selectedMonth;
    *day = MIN(selectedDay, daysInMonth[selectedMonth]);
}

static void calendar_Create(int x, int y)
{
    position.x = x;
    position.y = y;
    DIALOG_Open(&dialog, x, y, DIALOG_Z);
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&largeFont, "Amerigo BT_14_");
    calendar_CreateButtons();
    DIALOG_AddLabel(&dialog, &titleLabel, 13, 10, 275, 20, LABEL_Z);
    DIALOG_AddLabel(&dialog, &monthLabel, 55, 44, 190, 27, LABEL_Z);
    DIALOG_AddLabel(&dialog, &gridLabel, GRID_X, GRID_Y, GRID_WIDTH, GRID_HEIGHT, LABEL_Z);
    LABEL_Print(&titleLabel, &smallFont, LANGUAGE_GetText("calendar:TITLE"), ALIGN_MIDDLE);
    calendar_DrawMark(selectedDay);
    calendar_DrawMonth(selectedMonth);
    HANDLER_Add(HANDLER_PRIORITY, calendar_HandleEvent);
}

static void calendar_CreateButtons(void)
{
    BUTTON_SetFont(&smallFont);
    BUTTON_SetZ(BUTTON_Z);
    DIALOG_AddButton(&dialog, BUTTON_PREVIOUS, 11, 40, NULL, "prev_1", NULL, NULL, NULL, NULL, 0);
    DIALOG_AddButton(&dialog, BUTTON_NEXT, 249, 38, NULL, "next_1", NULL, NULL, NULL, NULL, 0);
    DIALOG_AddButton(&dialog, BUTTON_OK, 194, 239, NULL, "ok_1", NULL, NULL, LANGUAGE_GetText("interfaceh:OK"), NULL,
        0);
}

static int calendar_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        calendar_Cancel();
        return 0;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_MOUSE_DOWN:
        calendar_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        calendar_KeyPress(event->position);
        break;
    case EVENT_BUTTON_CLICK:
        calendar_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 1;
}

static void calendar_MouseDown(int hotspot, int x, int y)
{
    int day;

    BUTTON_MouseDown(hotspot, x, y);
    day = hotspot - (FIRST_DAY_HOTSPOT - 1);
    if (calendar_IsDay(day))
        calendar_SetDay(day);
}

static int calendar_IsDay(int day)
{
    return day > 0 && day <= daysInMonth[selectedMonth];
}

static void calendar_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_PREVIOUS:
        calendar_ChangeMonth(-1);
        break;
    case BUTTON_NEXT:
        calendar_ChangeMonth(1);
        break;
    case BUTTON_OK:
        calendar_Close(IDOK);
        break;
    }
}

static void calendar_ChangeMonth(int delta)
{
    int month = delta + selectedMonth;
    int day;

    while (month < 0)
        month += MONTHS;
    month %= MONTHS;
    calendar_SetMonth(month);
    day = MIN(selectedDay, daysInMonth[month]);
    calendar_DrawMark(day);
}

static void calendar_Close(int value)
{
    calendar_Destroy();
    done = 1;
    result = value;
}

static void calendar_Destroy(void)
{
    if (SCENE_IsAdded(&mark))
        SCENE_RemoveAnim(&mark);
    BUTTON_Destroy(BUTTON_NEXT);
    BUTTON_Destroy(BUTTON_PREVIOUS);
    BUTTON_Destroy(BUTTON_OK);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&monthLabel);
    LABEL_Destroy(&gridLabel);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&largeFont);
    HANDLER_Remove(HANDLER_PRIORITY, calendar_HandleEvent);
    DIALOG_Close(&dialog);
}

static void calendar_KeyPress(int key)
{
    switch (key) {
    case VK_UP:
        calendar_MoveDay(-DAYS_PER_WEEK);
        break;
    case VK_DOWN:
        calendar_MoveDay(DAYS_PER_WEEK);
        break;
    case VK_LEFT:
        calendar_MoveDay(-1);
        break;
    case VK_RIGHT:
        calendar_MoveDay(1);
        break;
    case VK_TAB:
        calendar_ChangeMonth(1);
        break;
    case VK_RETURN:
        calendar_Close(IDOK);
        break;
    }
}

static void calendar_MoveDay(int delta)
{
    int day = selectedDay + delta;

    if (calendar_IsDay(day))
        calendar_SetDay(day);
}

static void calendar_Cancel(void)
{
    calendar_Close(IDCANCEL);
}
