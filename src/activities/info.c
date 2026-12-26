#include "activities/info.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/macros.h"
#include "engine/platform.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/label.h"

#define FILE_NAME_SIZE 32
#define KEY_SIZE 16
#define TEXT_SIZE 2048
#define FONT_COUNT 3

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_PREVIOUS,
    HOTSPOT_NEXT
};

static int info_HandleEvent(Event *event);
static void info_Begin(intptr_t data);
static void info_ShowPage(int page);
static void info_Step(int step);
static int info_FindPage(int step);
static void info_End(void);
static void info_ButtonClick(int hotspot, int x, int y);
static void info_KeyPress(int key);

static const Rect titleRect = {205, 12, 589, 60};
static const Rect pictureRect = {18, 85, 512, 579};
static const Rect textRect = {548, 85, 778, 494};

static Anim picture = {" ", 0, 1, 0, 0, 0, 22, 85};

Scene INFO_scene = {SCENE_ACTIVITY, "info", "sceneindex", "info:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    info_HandleEvent, 0};

static Ini *ini;
static int pageIndex;
static Font smallFont;
static Anim textLabel;
static Font mediumFont;
static InfoPage *currentPage;
static Anim titleLabel;
static Font largeFont;

static int info_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        info_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        info_End();
        break;
    case EVENT_BUTTON_CLICK:
        info_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        info_KeyPress(event->position);
        if (event->position == VK_ESCAPE)
            return 1;
        break;
    }
    return 0;
}

static void info_Begin(intptr_t data)
{
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&mediumFont, "Amerigo BT_14_");
    BITFONT_Load(&largeFont, "Amerigo BT_18_");
    BUTTON_Init();
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_PREVIOUS, 564, 513, NULL, "prev_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(HOTSPOT_NEXT, 677, 513, NULL, "next_1", NULL, NULL, NULL, NULL, 0);
    LABEL_CreateText(&titleLabel, (Rect *)&titleRect, 0, &largeFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&textLabel, (Rect *)&textRect, 0);
    currentPage = NULL;
    if (data) {
        char name[FILE_NAME_SIZE];

        currentPage = (InfoPage *)data;
        sprintf(name, "%s.ini", currentPage->name);
        ini = INI_Load(SCENE_GetPath(name));
        if (ini)
            info_ShowPage(currentPage->index);
    }
}

static void info_ShowPage(int page)
{
    Font *fonts[FONT_COUNT] = {&smallFont, &mediumFont, &largeFont};

    if (currentPage && ini) {
        char section[INI_NAME_SIZE];
        char key[KEY_SIZE];
        char text[TEXT_SIZE];
        Rect rect;
        Point size;
        Point position;
        int i;

        pageIndex = page;
        if (SCENE_IsAdded(&picture))
            SCENE_RemoveAnim(&picture);
        sprintf(picture.name, "..\\..\\common\\bitmap\\large\\%s_%02d", currentPage->name, page + 1);
        SCENE_AddAnim(&picture, -1, -1, 0);
        SCENE_GetAnimRect(&picture, &rect);
        RECT_GetSize(&rect, &size.x, &size.y);
        RECT_Align(&position.x, &position.y, size.x, size.y, (Rect *)&pictureRect, ALIGN_CENTER | ALIGN_MIDDLE);
        SCENE_MoveAnim(&picture, position.x, position.y);
        RECT_MoveTo((Rect *)&textRect, 0, 0, &rect);
        RECT_GetSize(&rect, &size.x, &size.y);
        if (currentPage->category == AWARD_BUTTERFLIES)
            page = AWARDDLG_GetButterflyNumber(page);
        INI_GetSectionName(ini, page, section);
        LABEL_Clear(&textLabel);
        i = 0;
        sprintf(key, "text%d", i);
        INI_CopyString(ini, section, key, text, "<EMPTY>");
        while (strcmp(text, "<EMPTY>")) {
            int font;

            if (!strcmp(text, "<NAME>"))
                strcpy(text, AWARDDLG_GetName(currentPage->category, page));
            sprintf(key, "font%d", i);
            font = INI_GetInt(ini, section, key, 0);
            font = CLAMP(font, 0, FONT_COUNT - 1);
            DRAW_PrintWrapped(textLabel.surface, &rect, fonts[font], 0, text);
            size.y = MAX(fonts[font]->largestSize.y, DRAW_GetTextHeight(fonts[font], text, size.x));
            rect.top += size.y;
            i++;
            sprintf(key, "text%d", i);
            INI_CopyString(ini, section, key, text, "<EMPTY>");
        }
        LABEL_Invalidate(&textLabel);
    }
}

static void info_End(void)
{
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&mediumFont);
    DRAW_DestroyFont(&largeFont);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&textLabel);
    if (ini) {
        INI_Free(ini);
        ini = NULL;
    }
    if (currentPage)
        currentPage->index = pageIndex;
}

static void info_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        if (currentPage)
            GAME_SetScene(currentPage->scene, currentPage->data);
        else
            GAME_GoBack();
        break;
    case HOTSPOT_PREVIOUS:
        info_Step(-1);
        break;
    case HOTSPOT_NEXT:
        info_Step(1);
        break;
    }
}

static void info_Step(int step)
{
    if (currentPage && ini) {
        int page;

        INI_GetSectionCount(ini);
        page = info_FindPage(step);
        if (page >= 0)
            info_ShowPage(page);
    }
}

static int info_FindPage(int step)
{
    int count = INI_GetSectionCount(ini);

    if (count) {
        int award;
        int i;

        if (currentPage->category < 0)
            return INFO_Wrap(pageIndex, count, step);
        award = AWARDDLG_Get(currentPage->category);
        for (i = 1; i <= count; i++) {
            int page = INFO_Wrap(pageIndex, count, i * step);

            if (AWARDDLG_IsUnlocked(currentPage->category, award, page))
                return page;
        }
    }
    return -1;
}

int INFO_Wrap(int value, int count, int delta)
{
    delta += value;
    if (count <= 1)
        return 0;
    return delta < 0 ? count - -delta % count : delta % count;
}

static void info_KeyPress(int key)
{
    if (key == VK_ESCAPE)
        info_ButtonClick(HOTSPOT_EXIT, 0, 0);
}
