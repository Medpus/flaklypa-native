#include "menus/credits.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/slider.h"

#define MAX_TEXTS 100
#define KEY_SIZE 64
#define FONT_COUNT 2
#define IMAGE_HIDDEN_Y 3000
#define TEXT_SLIDER 1
#define SCROLL_LINE 24
#define SCROLL_PAGE 18

enum {
    HOTSPOT_HELP = 2,
    HOTSPOT_EXIT
};

static int credits_HandleEvent(Event *event);
static void credits_Begin(intptr_t data);
static int credits_Measure(Point *size, int *positions, int max);
static char *credits_GetText(int index, Font **font);
static int credits_GetPause(int index);
static void credits_Draw(int first, int top);
static void credits_ShowImage(int index, int y);
static void credits_End(void);
static void credits_SliderChange(int slider, int value);
static int credits_FindText(int y);
static void credits_ButtonClick(int hotspot, int x, int y);
static void credits_KeyPress(int key);

static const Rect sliderRect = {781, 107, 793, 563};
static const Rect textRect = {350, 5, 775, 479};

static char *creditsSection = "credits";
static Anim overlay = {"overlay", 0, 1, 1};
static Anim smacker = {"smacker", 0, 1, 1, 0, 0, 0, 3000};

Scene CREDITS_scene = {SCENE_MENU, "credits", "menu", "credits:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    credits_HandleEvent, 0};

static Anim textLabel;
static int textCount;
static int positions[MAX_TEXTS];
static Rect labelRect;
static Ini *credits;
static Font fonts[FONT_COUNT];

static int credits_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        credits_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        credits_End();
        break;
    case EVENT_SLIDER_CHANGE:
        credits_SliderChange(event->position, event->hotspot);
        break;
    case EVENT_BUTTON_CLICK:
        credits_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        credits_KeyPress(event->position);
        break;
    }
    return 0;
}

Ini *CREDITS_Load(void)
{
    if (!GAME_isOriginal)
        return INI_Load(SCENE_GetPath("credits.ini"));
    return INI_FromString("[credits]\n"
                          "text0=Fl\xe5klypa Grand Prix\npause0=1\n"
                          "text1=Caprino Filmcenter og Capricornus, 2000\nfont1=0\npause1=2\n"
                          "text2=Figurer og milj\xf8\nfont2=0\ntext3=Kjell Aukrust\npause3=1\n"
                          "text4=Film\nfont4=0\ntext5=Ivo Caprino\npause5=1\n"
                          "text6=Regi\nfont6=0\ntext7=Remo Caprino\npause7=1\n"
                          "text8=Spilldesign\nfont8=0\ntext9=Joe Dever\\nTerry Greer\\nRemo Caprino\npause9=1\n"
                          "text10=Programmeringsleder\nfont10=0\ntext11=Mario Caprino\npause11=1\n"
                          "text12=Animasjonsleder\nfont12=0\ntext13=Vojislav Dimitrijevic\npause13=1\n"
                          "text14=Grafikkleder\nfont14=0\ntext15=Jan Fulton\npause15=1\n"
                          "text16=Lyd\nfont16=0\ntext17=Aleksandar Dimitrijevic\\nJacob Trier\npause17=1\n"
                          "text18=Filmmusikk\nfont18=0\ntext19=Bent Fabricius-Bjerre\npause19=1\n"
                          "text20=Video\nfont20=0\ntext21=Smacker\nimage21=smacker\npause21=5\n");
}

static void credits_Begin(intptr_t data)
{
    Point size;
    Point view;
    Point position;

    MUSIC_Play("track16", 0);
    BITFONT_Load(&fonts[0], "White Amerigo BT_10_");
    BITFONT_Load(&fonts[1], "White Amerigo BT_14_");
    credits = CREDITS_Load();
    textCount = credits_Measure(&size, positions, MAX_TEXTS);
    RECT_GetSize((Rect *)&textRect, &view.x, &view.y);
    RECT_Align(&position.x, &position.y, size.x, size.y, (Rect *)&textRect, ALIGN_CENTER);
    RECT_Make(&labelRect, position.x, textRect.top, size.x, view.y);
    LABEL_CreateInRect(&textLabel, &labelRect, 0);
    BUTTON_Init();
    BUTTON_SetZ(2);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    SCENE_AddAnim(&overlay, -1, -1, 1);
    SCENE_AddAnim(&smacker, -1, -1, 0);
    SLIDER_Init();
    SLIDER_SetZ(1);
    SLIDER_Create(TEXT_SLIDER, sliderRect.left, sliderRect.top, sliderRect.right - sliderRect.left,
        sliderRect.bottom - sliderRect.top, "thumb", SLIDER_VERTICAL);
    SLIDER_AddButton(TEXT_SLIDER, 780, 77, "up_0", "up_1", SLIDER_DECREASE);
    SLIDER_AddButton(TEXT_SLIDER, 780, 577, "down_0", "down_1", SLIDER_INCREASE);
    size.y = (size.y - view.y) / SCROLL_LINE + 1;
    SLIDER_SetValue(TEXT_SLIDER, 0);
    SLIDER_SetRange(TEXT_SLIDER, 0, size.y);
    credits_Draw(0, 0);
}

static int credits_Measure(Point *size, int *positions, int max)
{
    Font *font;
    Point extent;
    char *text;
    int i;

    memset(size, 0, sizeof(*size));
    for (i = 0; (text = credits_GetText(i, &font)) != NULL; i++) {
        char *newline;

        if (positions && i < max)
            positions[i] = size->y;
        do {
            int length = strlen(text);

            newline = strchr(text, '\n');
            if (newline)
                length = newline - text;
            DRAW_GetTextExtent(font, text, length, &extent.x, &extent.y);
            size->x = MAX(size->x, extent.x);
            size->y += font->largestSize.y;
            if (newline)
                text = newline + 1;
        } while (newline);
        size->y += credits_GetPause(i);
    }
    return i;
}

static char *credits_GetText(int index, Font **font)
{
    char key[KEY_SIZE];
    char *text;
    int size;

    sprintf(key, "text%d", index);
    text = INI_GetString(credits, creditsSection, key, NULL);
    if (!text)
        return NULL;
    sprintf(key, "font%d", index);
    size = INI_GetInt(credits, creditsSection, key, 1);
    *font = &fonts[CLAMP(size, 0, FONT_COUNT - 1)];
    return text;
}

static int credits_GetPause(int index)
{
    char key[KEY_SIZE];
    int pause;

    sprintf(key, "pause%d", index);
    pause = INI_GetInt(credits, creditsSection, key, 0);
    return pause * fonts[0].largestSize.y;
}

static void credits_Draw(int first, int top)
{
    Point view;
    Point extent;
    Point position;
    Rect area;
    char *text;
    int i;

    RECT_GetSize(&labelRect, &view.x, &view.y);
    RECT_Set(&area, 0, top, view.x, view.y);
    LABEL_Clear(&textLabel);
    {
        Font *font;

        for (i = first; (text = credits_GetText(i, &font)) != NULL; i++) {
            char *newline;

            area.bottom = area.top + font->largestSize.y;
            do {
                int length = strlen(text);

                newline = strchr(text, '\n');
                if (newline)
                    length = newline - text;
                DRAW_GetTextExtent(font, text, length, &extent.x, &extent.y);
                RECT_Align(&position.x, &position.y, extent.x, extent.y, &area, ALIGN_CENTER | ALIGN_MIDDLE);
                DRAW_PrintText(textLabel.surface, position.x, position.y, font, 0, text, length);
                area.top = area.bottom;
                area.bottom += font->largestSize.y;
                if (newline)
                    text = newline + 1;
            } while (newline);
            credits_ShowImage(i, area.top);
            area.top += credits_GetPause(i);
            if (view.y <= area.top)
                break;
        }
    }
    LABEL_Invalidate(&textLabel);
}

static void credits_ShowImage(int index, int y)
{
    char key[KEY_SIZE];

    sprintf(key, "image%d", index);
    if (!INI_GetString(credits, creditsSection, key, NULL)) {
        SCENE_MoveAnim(&smacker, 0, IMAGE_HIDDEN_Y);
    } else {
        Rect rect;
        Point size;
        Point position;

        SCENE_GetAnimRect(&smacker, &rect);
        RECT_GetSize(&rect, &size.x, &size.y);
        RECT_Align(&position.x, &position.y, size.x, size.y, &labelRect, ALIGN_CENTER);
        SCENE_MoveAnim(&smacker, position.x, y);
    }
}

static void credits_End(void)
{
    INI_Free(credits);
    LABEL_Destroy(&textLabel);
    DRAW_DestroyFont(&fonts[0]);
    DRAW_DestroyFont(&fonts[1]);
}

static void credits_SliderChange(int slider, int value)
{
    if (slider == TEXT_SLIDER) {
        int y = value * SCROLL_LINE;
        int first = credits_FindText(y);

        credits_Draw(first, positions[first] - y);
    }
}

static int credits_FindText(int y)
{
    int i;

    for (i = 0; i < textCount; i++) {
        if (y < positions[i])
            break;
    }
    return CLAMP(i - 1, 0, textCount - 1);
}

static void credits_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    }
}

static void credits_KeyPress(int key)
{
    int value = SLIDER_GetValue(TEXT_SLIDER);
    int range = SLIDER_GetRange(TEXT_SLIDER);

    switch (key) {
    case VK_UP:
        SLIDER_SetValue(TEXT_SLIDER, value - 1);
        break;
    case VK_DOWN:
        SLIDER_SetValue(TEXT_SLIDER, value + 1);
        break;
    case VK_PRIOR:
        SLIDER_SetValue(TEXT_SLIDER, value - SCROLL_PAGE);
        break;
    case VK_NEXT:
        SLIDER_SetValue(TEXT_SLIDER, value + SCROLL_PAGE);
        break;
    case VK_HOME:
        SLIDER_SetValue(TEXT_SLIDER, 0);
        break;
    case VK_END:
        SLIDER_SetValue(TEXT_SLIDER, range);
        break;
    case VK_SPACE:
        GAME_GoBack();
        break;
    }
}
