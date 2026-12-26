#include "dialogs/help.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/scene.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"
#include "gui/listbox.h"
#include "gui/slider.h"

#define HELP_Z 500
#define HANDLER_PRIORITY 50
#define OFFSET_X 242
#define OFFSET_Y 207
#define MAX_TOPICS 25
#define TOPIC_SIZE 129
#define KEY_SIZE 16
#define TEXT_SIZE 1024
#define EMPTY "<EMPTY>"

#define OK_BUTTON 5001
#define TEXT_SLIDER 5002
#define NEXT_BUTTON 5003
#define PREVIOUS_BUTTON 5004

enum {
    HELP_CLOSED = 1,
    HELP_CANCELLED
};

static Dialog dialog = {"help", 1};
static const Rect titleRect = {15, 10, 463, 39};
static const Rect listRect = {15, 56, 134, 348};
static const Rect textRect = {153, 56, 443, 348};

static int result;
static char *topics[MAX_TOPICS];
static char names[MAX_TOPICS][TOPIC_SIZE];
static Anim text;
static int done;
static Font titleFont;
static Listbox list;
static Anim title;
static Font font;
static int topicCount;
static Ini *ini;

static int help_LoadTopics(int x, int y, char *name);
static void help_Open(int x, int y);
static int help_ShowTopic(int line);
static int help_HandleEvent(Event *event);
static void help_KeyPress(int key);
static void help_Finish(int choice);
static void help_Close(void);
static void help_MouseDown(int hotspot, int x, int y);
static void help_ButtonClick(int hotspot, int x, int y);
static void help_SliderChange(int id, int value);
static void help_EndScene(void);

static void help_UpdateScroll(void)
{
    SLIDER_SetValue(TEXT_SLIDER, 0);
    SLIDER_SetRange(TEXT_SLIDER, 0, help_ShowTopic(0));
}

static int help_ShowTopic(int line)
{
    Rect rect;
    char key[KEY_SIZE];
    char buffer[TEXT_SIZE];
    int overflow;
    int lines;
    int i = 0;
    int topic = LISTBOX_GetSelected(&list);

    RECT_MoveTo((Rect *)&textRect, 0, -(line * font.largestSize.y), &rect);
    LABEL_Clear(&text);
    while (1) {
        sprintf(key, "text%d", i++);
        INI_CopyString(ini, topics[topic], key, buffer, EMPTY);
        if (strcmp(buffer, EMPTY)) {
            DRAW_PrintWrapped(text.surface, &rect, &font, 0, buffer);
            rect.top += MAX(font.largestSize.y, DRAW_GetTextHeight(&font, buffer, textRect.right - textRect.left));
        } else {
            break;
        }
    }
    LABEL_Invalidate(&text);
    overflow = textRect.top - textRect.bottom + rect.top;
    lines = (int)ceil(overflow / (double)font.largestSize.y);
    return MAX(lines, 0);
}

int HELP_ShowFile(char *name)
{
    int x = 157;
    int y = 93;

    if (DRAW_GetScreenSize(&x, &y)) {
        x = x / 2 - OFFSET_X;
        y = y / 2 - OFFSET_Y;
    }
    BITFONT_Load(&font, "Amerigo BT_10_");
    BITFONT_Load(&titleFont, "Amerigo BT_14_");
    if (help_LoadTopics(x, y, name) <= 0) {
        DRAW_DestroyFont(&font);
        DRAW_DestroyFont(&titleFont);
        return MSGDLG_Show(LANGUAGE_GetText("interfaceh:HELP"), LANGUAGE_GetText("help:NOHELP"), MSGDLG_OK);
    }
    GAME_Pause(1);
    help_Open(x, y);
    help_UpdateScroll();
    done = 0;
    do {
    } while (GAME_Run() && !done);
    GAME_Pause(0);
    return result;
}

static int help_LoadTopics(int x, int y, char *name)
{
    Rect rect;
    Font *previousFont;
    int previousZ;
    int i;

    ini = INI_Load(SCENE_GetPath(name));
    if (!ini)
        return 0;
    topicCount = INI_GetSectionCount(ini);
    if (topicCount <= 0)
        return 0;
    for (i = 0; i < topicCount; i++) {
        INI_GetSectionName(ini, i, names[i]);
        topics[i] = names[i];
    }
    RECT_MoveTo((Rect *)&listRect, x + listRect.left, y + listRect.top, &rect);
    previousZ = LISTBOX_SetZ(HELP_Z + 1);
    previousFont = LISTBOX_SetFont(&font);
    LISTBOX_CreateText(&list, &rect, topics, NULL, topicCount);
    LISTBOX_SetZ(previousZ);
    LISTBOX_SetFont(previousFont);
    return topicCount;
}

static void help_Open(int x, int y)
{
    Point size;
    Rect rect;
    Font *previousFont;
    int previousZ;

    RECT_GetSize((Rect *)&textRect, &size.x, &size.y);
    previousFont = BUTTON_SetFont(&font);
    previousZ = BUTTON_SetZ(HELP_Z + 1);
    DIALOG_Open(&dialog, x, y, HELP_Z);
    DIALOG_AddButton(&dialog, OK_BUTTON, 383, 365, "button_0", "button_1", 0, 0, LANGUAGE_GetText("interfaceh:OK"), 0,
        0);
    DIALOG_AddText(&dialog, &title, &titleRect, HELP_Z + 1, &titleFont, LANGUAGE_GetText("interfaceh:HELP"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddButton(&dialog, PREVIOUS_BUTTON, 10, 364, "prev_0", "prev_1", 0, 0, 0, 0, 0);
    DIALOG_AddButton(&dialog, NEXT_BUTTON, 109, 364, "next_0", "next_1", 0, 0, 0, 0, 0);
    SLIDER_SetZ(HELP_Z + 1);
    DIALOG_AddSlider(&dialog, TEXT_SLIDER, 450, 82, 14, 242, "thumb", SLIDER_VERTICAL);
    DIALOG_AddScrollButton(&dialog, TEXT_SLIDER, 450, 51, "up_0", "up_1", SLIDER_DECREASE);
    DIALOG_AddScrollButton(&dialog, TEXT_SLIDER, 450, 338, "down_0", "down_1", SLIDER_INCREASE);
    BUTTON_SetFont(previousFont);
    BUTTON_SetZ(previousZ);
    RECT_MoveTo((Rect *)&textRect, x + textRect.left, y + textRect.top, &rect);
    LABEL_CreateInRect(&text, &rect, HELP_Z + 1);
    HANDLER_Add(HANDLER_PRIORITY, help_HandleEvent);
}

int HELP_Show(void)
{
    return HELP_ShowFile("help.ini");
}

static int help_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        help_EndScene();
        return 0;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_MOUSE_DOWN:
        help_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_BUTTON_CLICK:
        help_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_KEY_PRESS:
        help_KeyPress(event->position);
        return 1;
    case EVENT_DRAG:
        SLIDER_Drag(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        return 1;
    case EVENT_DROP:
        SLIDER_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        return 1;
    case EVENT_SLIDER_CHANGE:
        help_SliderChange(event->position, event->hotspot);
        return 1;
    }
    return 1;
}

static void help_KeyPress(int key)
{
    if (LISTBOX_KeyPress(&list, key) >= 0)
        help_UpdateScroll();
    if (key == VK_RETURN || key == VK_ESCAPE)
        help_Finish(HELP_CLOSED);
}

static void help_Finish(int choice)
{
    help_Close();
    done = 1;
    result = choice;
}

static void help_Close(void)
{
    LISTBOX_Destroy(&list);
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&titleFont);
    SLIDER_Destroy(TEXT_SLIDER);
    BUTTON_Destroy(NEXT_BUTTON);
    BUTTON_Destroy(PREVIOUS_BUTTON);
    BUTTON_Destroy(OK_BUTTON);
    LABEL_Destroy(&title);
    LABEL_Destroy(&text);
    INI_Free(ini);
    ini = NULL;
    HANDLER_Remove(HANDLER_PRIORITY, help_HandleEvent);
    DIALOG_Close(&dialog);
}

static void help_MouseDown(int hotspot, int x, int y)
{
    BUTTON_MouseDown(hotspot, x, y);
    SLIDER_Click(TEXT_SLIDER, x, y);
    if (LISTBOX_Click(&list, x, y) >= 0)
        help_UpdateScroll();
}

static void help_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case OK_BUTTON:
        help_Finish(HELP_CLOSED);
        break;
    case NEXT_BUTTON:
        LISTBOX_Scroll(&list, 1);
        break;
    case PREVIOUS_BUTTON:
        LISTBOX_Scroll(&list, -1);
        break;
    default:
        SLIDER_ButtonClick(hotspot, x, y);
        break;
    }
}

static void help_SliderChange(int id, int value)
{
    if (id == TEXT_SLIDER)
        help_ShowTopic(value);
}

static void help_EndScene(void)
{
    help_Finish(HELP_CANCELLED);
}
