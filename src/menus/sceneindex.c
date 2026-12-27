#include "menus/sceneindex.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "engine/bitfont.h"
#include "engine/config.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/tooltip.h"

#define EXIT_BUTTON 1
#define HELP_BUTTON 2
#define TAB_GROUP 1
#define FIRST_TAB_BUTTON 3
#define FIRST_SCENE_BUTTON 10

#define TABS 4
#define SCENES 15
#define COLUMNS 5
#define MEDALS 5
#define KEY_SIZE 64
#define HINT_SIZE 128

#define BUTTON_LAYER 10
#define TOOLTIP_WAIT 500
#define GRID_LEFT 51
#define GRID_TOP 126
#define COLUMN_WIDTH 142
#define ROW_HEIGHT 119
#define EMPTY_MARGIN 2
#define CHECK_PASSED 3
#define CHECK_VALUE "00000002094262E700000001"

enum {
    CURSOR_STORY_PAGE,
    CURSOR_SUBGAME,
    CURSOR_ACTIVITY,
    CURSOR_STORY_GAME
};

static int sceneindex_HandleEvent(Event *event);
static void sceneindex_Begin(intptr_t data);
static void sceneindex_Prepare(int check);
static void sceneindex_ShowTab(int tab);
static void sceneindex_RemoveImages(void);
static void sceneindex_DestroyButtons(void);
static HotspotCursor *sceneindex_GetCursors(char *section);
static const char *sceneindex_GetCursor(int type);
static void sceneindex_GetNames(char *section);
static void sceneindex_GetOriginalNames(void);
static void sceneindex_End(void);
static void sceneindex_ButtonClick(int hotspot, int x, int y);
static void sceneindex_ShowTooltip(int hotspot);
static void sceneindex_GetHint(int tab, int hotspot, char *text);
static int sceneindex_GetNumber(int index);

static char *names[SCENES] = {""};
static Anim logo = {"logo", 0, 1, 1, 0, 0, 209, 64};
static char *medalImages[MEDALS] = {"none", "bronze", "silver", "gold", "platinum"};
static char *selectedImages[TABS] = {"storypage", "subgame", "activity"};

Scene SCENEINDEX_scene = {SCENE_MENU, "sceneindex", "menu", "sceneindex:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, sceneindex_HandleEvent, SCENE_SHOWS_LOADING};

static const Rect titleRect = {210, 62, 588, 105};
static const Point tabPositions[TABS] = {{40, 498}, {249, 498}, {457, 498}};
static const SceneType originalTabTypes[] = {SCENE_STORY, SCENE_SUBGAME, SCENE_ACTIVITY};
static char *originalTabNames[] = {"Historie", "Minispill", "Aktiviteter"};

static Anim title;
static Anim frame;
static char tabs[TABS][INI_NAME_SIZE];
static Anim images[SCENES];
static Font font;
static HotspotCursor cursors[SCENES + 1];
static int gridTop;
static char nextScene[INI_NAME_SIZE];
static int tabCount;
static Ini *ini;
static int currentTab;
static char *enabledImages[TABS];

static int sceneindex_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        sceneindex_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        sceneindex_End();
        break;
    case EVENT_BUTTON_CLICK:
        sceneindex_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        if (event->position == VK_TAB)
            return 1;
        break;
    case EVENT_TOOLTIP:
        sceneindex_ShowTooltip(event->position);
        break;
    }
    return 0;
}

static void sceneindex_Begin(intptr_t data)
{
    int i;

    TOOLTIP_Begin(NULL);
    TOOLTIP_SetDelay(TOOLTIP_WAIT);
    BITFONT_Load(&font, "Amerigo BT_18_");
    SCENE_AddAnim(&logo, -1, -1, BUTTON_LAYER);
    LABEL_CreateText(&title, (Rect *)&titleRect, BUTTON_LAYER + 1, &font, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    BUTTON_Init();
    BUTTON_SetFont(&font);
    BUTTON_SetZ(BUTTON_LAYER);
    CONFIG_SetUserString(GAME_sceneIndexKey, CHECK_VALUE);
    BUTTON_Create(HELP_BUTTON, 0, 0, "help_0", "help_1", 0, 0, 0, 0, BUTTON_TRANSPARENT);
    BUTTON_Create(EXIT_BUTTON, 728, 0, "exit_0", "exit_1", 0, 0, 0, 0, BUTTON_TRANSPARENT);
    ini = GAME_isOriginal ? NULL : INI_Load(SCENE_GetPath("scene.ini"));
    tabCount = GAME_isOriginal ? LENGTH(originalTabTypes) : INI_GetSectionCount(ini);
    for (i = 0; i < tabCount; i++) {
        Point position;
        char *enabled;
        char *selected;
        char *caption;

        char *section = tabs[i];

        if (GAME_isOriginal)
            strcpy(section, selectedImages[i]);
        else
            INI_GetSectionName(ini, i, section);
        position.x = INI_GetInt(ini, section, "tabx", tabPositions[i].x);
        position.y = INI_GetInt(ini, section, "taby", tabPositions[i].y);
        enabled = INI_GetString(ini, section, "tabenabled", enabledImages[i]);
        selected = INI_GetString(ini, section, "tabselected", selectedImages[i]);
        caption = GAME_isOriginal ? originalTabNames[i] : LANGUAGE_GetText(section);
        BUTTON_CreateRadio(TAB_GROUP, FIRST_TAB_BUTTON + i, position.x, position.y, enabled, selected, 0, 0, caption, 0,
            BUTTON_TRANSPARENT);
    }
    sceneindex_Prepare(CHECK_PASSED);
    sceneindex_ShowTab(currentTab);
    BUTTON_SetState(FIRST_TAB_BUTTON + currentTab, BUTTON_PRESSED);
    MUSIC_Play("theme", 0);
}

static void sceneindex_Prepare(int check)
{
    int i;

    if (check != CHECK_PASSED) {
        for (i = 0; i < GAME_sceneCount / 8; i++) {
            int first = EVENT_Random(GAME_sceneCount);
            int second = EVENT_Random(GAME_sceneCount);
            EventHandler handler = GAME_scenes[first]->handler;

            GAME_scenes[first]->handler = GAME_scenes[second]->handler;
            GAME_scenes[second]->handler = handler;
        }
    }
    for (i = 0; i < SCENES; i++) {
        images[i].animated = 0;
        images[i].visible = 0;
        images[i].transparent = 1;
        images[i].flags = 0;
        images[i].hotspot = 0;
    }
}

static void sceneindex_ShowTab(int tab)
{
    char *medals[MEDALS];
    char key[KEY_SIZE];
    char *section;
    int count;
    int showMedals;
    int previousZ;
    int i;

    sceneindex_DestroyButtons();
    sceneindex_RemoveImages();
    CONFIG_GetUserHex(GAME_sceneIndexKey);
    currentTab = CLAMP(tab, 0, tabCount - 1);
    section = tabs[currentTab];
    if (GAME_isOriginal)
        sceneindex_GetOriginalNames();
    else
        sceneindex_GetNames(section);
    MOUSE_SetCursors(sceneindex_GetCursors(section));
    count = INI_GetInt(ini, section, "numscenes", SCENES);
    if (SCENE_IsAdded(&frame))
        SCENE_RemoveAnim(&frame);
    if (count != SCENES) {
        int frameX, frameY;

        sprintf(frame.name, "frame_%d", count);
        frameX = INI_GetInt(ini, section, "framex", 0);
        frameY = INI_GetInt(ini, section, "framey", 0);
        SCENE_AddAnim(&frame, frameX, frameY, -1);
    }
    showMedals = INI_GetInt(ini, section, "ismedals", GAME_isOriginal && currentTab == CURSOR_SUBGAME);
    if (showMedals) {
        for (i = 0; i < MEDALS; i++) {
            sprintf(key, "medal%d", i);
            medals[i] = INI_GetString(ini, section, key, medalImages[i]);
        }
    }
    gridTop = GRID_TOP;
    previousZ = BUTTON_SetZ(0);
    for (i = 0; i < count; i++) {
        char *name = names[i];
        Point position;

        position.x = GRID_LEFT + i % COLUMNS * COLUMN_WIDTH;
        position.y = gridTop + i / COLUMNS * ROW_HEIGHT;

        sprintf(key, "imagex%d", i);
        position.x = INI_GetInt(ini, section, key, position.x);
        sprintf(key, "imagey%d", i);
        position.y = INI_GetInt(ini, section, key, position.y);
        if (!name) {
            strcpy(images[i].name, "empty");
            SCENE_AddAnim(&images[i], position.x + EMPTY_MARGIN, position.y + EMPTY_MARGIN, 0);
        } else {
            char normal[KEY_SIZE];
            char pressed[KEY_SIZE];
            char disabled[KEY_SIZE];
            char stateKey[KEY_SIZE];
            Visit visit;

            sprintf(normal, "%s_%d", name, BUTTON_NORMAL);
            sprintf(pressed, "%s_%d", name, BUTTON_PRESSED);
            sprintf(disabled, "%s_%d", name, BUTTON_DISABLED);
            BUTTON_Create(FIRST_SCENE_BUTTON + i, position.x, position.y, normal, pressed, disabled, 0, 0, 0, 0);
            memset(&visit, 0, sizeof(visit));
            PROFILE_GetVisit(name, &visit);
            sprintf(stateKey, "state%d", i);
            visit.count = INI_GetInt(ini, section, stateKey, visit.count);
            if (GAME_isOriginal && !strcmp(name, "intro"))
                visit.count = 1;
            BUTTON_SetState(FIRST_SCENE_BUTTON + i, visit.count > 0 ? BUTTON_NORMAL : BUTTON_DISABLED);
            if (showMedals) {
                HiscoreTable table;

                memset(&table, 0, sizeof(table));
                PROFILE_GetHiscores(name, 0, &table);
                if (table.level) {
                    strcpy(images[i].name, medals[table.level]);
                    SCENE_AddAnim(&images[i], position.x, position.y, 1);
                }
            }
        }
    }
    BUTTON_SetZ(previousZ);
}

static void sceneindex_RemoveImages(void)
{
    int i;

    for (i = 0; i < SCENES; i++)
        if (SCENE_IsAdded(&images[i]))
            SCENE_RemoveAnim(&images[i]);
}

static void sceneindex_DestroyButtons(void)
{
    int i;

    for (i = 0; i < SCENES; i++)
        BUTTON_Destroy(FIRST_SCENE_BUTTON + i);
}

static HotspotCursor *sceneindex_GetCursors(char *section)
{
    char key[KEY_SIZE];
    int count = 0;
    int i;

    memset(cursors, 0, sizeof(cursors));
    for (i = 0; i < SCENES; i++) {
        int type;

        sprintf(key, "cursor%d", i);
        if (GAME_isOriginal)
            type = names[i] ? currentTab : -1;
        else
            type = INI_GetInt(ini, section, key, -1);
        if (type >= 0) {
            cursors[count].hotspot = FIRST_SCENE_BUTTON + i;
            cursors[count].cursor = sceneindex_GetCursor(type);
            count++;
        }
    }
    cursors[count].hotspot = -1;
    return cursors;
}

static const char *sceneindex_GetCursor(int type)
{
    switch (type) {
    case CURSOR_STORY_PAGE:
        return CURSOR_storyPage;
    case CURSOR_SUBGAME:
        return CURSOR_subgame;
    case CURSOR_ACTIVITY:
        return CURSOR_activity;
    case CURSOR_STORY_GAME:
        return CURSOR_storyGame;
    }
    return CURSOR_default;
}

static void sceneindex_GetNames(char *section)
{
    char key[KEY_SIZE];
    int i;

    memset(names, 0, sizeof(names));
    for (i = 0; i < SCENES; i++) {
        sprintf(key, "name%d", i);
        names[i] = INI_GetString(ini, section, key, NULL);
    }
}

static void sceneindex_GetOriginalNames(void)
{
    SceneType type = originalTabTypes[currentTab];
    int count = 0;
    int i;

    memset(names, 0, sizeof(names));
    for (i = 0; i < GAME_sceneCount && count < SCENES; i++) {
        Scene *scene = GAME_scenes[i];

        if (scene->type != type && !(type == SCENE_STORY && scene->type == SCENE_RACE))
            continue;
        /* The original index has no thumbnails for these scenes. */
        if (!strcmp(scene->name, "town") || !strcmp(scene->name, "info"))
            continue;
        names[count++] = scene->name;
    }
}

static void sceneindex_End(void)
{
    int i;

    INI_Free(ini);
    ini = NULL;
    CONFIG_DeleteUserKey(GAME_sceneIndexKey);
    sceneindex_DestroyButtons();
    for (i = 0; i < tabCount; i++)
        BUTTON_Destroy(FIRST_TAB_BUTTON + i);
    LABEL_Destroy(&title);
    DRAW_DestroyFont(&font);
}

static void sceneindex_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case EXIT_BUTTON:
        GAME_GoBack();
        break;
    case HELP_BUTTON:
        HELP_Show();
        break;
    default:
        if (hotspot >= FIRST_TAB_BUTTON && hotspot < FIRST_TAB_BUTTON + tabCount) {
            sceneindex_ShowTab(hotspot - FIRST_TAB_BUTTON);
        } else if (hotspot >= FIRST_SCENE_BUTTON && hotspot < FIRST_SCENE_BUTTON + SCENES) {
            strcpy(nextScene, names[hotspot - FIRST_SCENE_BUTTON]);
            GAME_SetScene(nextScene, 0);
        }
        break;
    }
}

static void sceneindex_ShowTooltip(int hotspot)
{
    if (hotspot >= FIRST_SCENE_BUTTON && hotspot < FIRST_SCENE_BUTTON + SCENES) {
        char text[HINT_SIZE];

        sceneindex_GetHint(currentTab, hotspot, text);
        TOOLTIP_Show(text);
    }
}

static void sceneindex_GetHint(int tab, int hotspot, char *text)
{
    int index = hotspot - FIRST_SCENE_BUTTON;
    int number;

    if (BUTTON_GetState(hotspot) == BUTTON_DISABLED) {
        char key[KEY_SIZE];
        char *section = tabs[currentTab];
        int page;

        sprintf(key, "hint%d", index);
        page = INI_GetInt(ini, section, key, -1);
        if (page >= 0) {
            sprintf(text, LANGUAGE_GetText("sceneindex:HIDDENIN"), page);
            return;
        }
    }
    number = sceneindex_GetNumber(index) + (tab != 0);
    sprintf(text, "%d. %s", number, GAME_GetSceneTitle(names[index]));
}

static int sceneindex_GetNumber(int index)
{
    int number = 0;
    int i;

    for (i = 0; i < index && i < SCENES; i++)
        if (names[i])
            number++;
    return number;
}
