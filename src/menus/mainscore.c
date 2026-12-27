#include "menus/mainscore.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "engine/bitfont.h"
#include "engine/fixes.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/listbox.h"
#include "gui/slider.h"
#include "gui/tooltip.h"

#define MAX_GAMES 20
#define SUBGAME_NAME_SIZE 32
#define MEDAL_COUNT 4
#define PART_COUNT 62
#define PART_HOTSPOT 500
#define PART_COLUMNS 9
#define PART_LEFT 215
#define PART_TOP 151
#define PART_SPACING_X 59
#define PART_SPACING_Y 53
#define LABEL_Z 50
#define LOGO_Z 49
#define PARTS_BACKGROUND_Z 59
#define PART_Z 60
#define LIST_X 206
#define LIST_Y 210
#define LIST_WIDTH 542
#define LIST_HEIGHT 313
#define ENTRY_TOP 5
#define ENTRY_HEIGHT 30
#define NAME_COLUMN 219
#define DATE_COLUMN 438
#define SCORE_COLUMN 579
#define ROW_PADDING 2
#define KEY_COLOR 0xff00
#define HIGHLIGHT_COLOR 0x808080

#define BUTTON_EXIT 1
#define BUTTON_HELP 2
#define TAB_GROUP 1
#define SLIDER_GAMES 101

enum {
    TAB_PROFILE = 3,
    TAB_GLOBAL,
    TAB_UNION,
    TAB_CAR_PARTS
};

typedef struct {
    char name[SUBGAME_NAME_SIZE];
    char *title;
    int version;
} Subgame;

static int mainscore_HandleEvent(Event *event);
static void mainscore_Begin(intptr_t data);
static void mainscore_LoadMedals(void);
static int mainscore_LoadGames(void);
static void mainscore_DrawMedal(Surface *row, int medal);
static Surface *mainscore_CreateRow(char *name, int version);
static void mainscore_InitParts(void);
static void mainscore_CreateLabels(void);
static void mainscore_SelectGame(int game);
static void mainscore_Refresh(void);
static void mainscore_ShowTable(HiscoreTable *table, int order);
static void mainscore_DrawEntry(Anim *label, int x, int y, Font *font, HiscoreEntry *entry, int order);
static void mainscore_SetTab(int tab);
static void mainscore_CreateButtons(void);
static void mainscore_End(void);
static void mainscore_DestroyMedals(void);
static void mainscore_DestroyLabels(void);
static void mainscore_MouseDown(int hotspot, int x, int y);
static void mainscore_ShowPartName(int hotspot);
static void mainscore_ButtonClick(int button, int x, int y);
static void mainscore_ShowParts(int count);
static void mainscore_HideParts(void);
static void mainscore_KeyPress(int key);
static void mainscore_SliderChange(int slider, int value);

static Anim logo = {"logo", 0, 1, 1, 0, 0, 217, 29};
static Anim partsBackground = {"carpartsbg", 0, 1, 0, 0, 0, 198, 136};

static const Rect listArea = {48, 143, 132, 518};

Scene MAINSCORE_scene = {SCENE_MENU, "mainscore", "menu", "mainscore:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, mainscore_HandleEvent, SCENE_SHOWS_LOADING};

static Font buttonFont;
static HiscoreTable globalScores[MAX_GAMES];
static Anim titleLabel;
static HiscoreTable unionScores[MAX_GAMES];
static Anim nameLabel;
static Subgame games[MAX_GAMES];
static Surface *rows[MAX_GAMES];
static Font rowFont;
static Anim listLabel;
static HiscoreTable profileScores[MAX_GAMES];
static Font titleFont;
static Anim pointsLabel;
static Surface *medals[MEDAL_COUNT];
static int selectedGame;
static Anim dateLabel;
static int gameCount;
static Anim parts[PART_COUNT];
static Anim gameLabel;
static Listbox gameList;
static Anim playerLabel;
static int currentTab;
static int partCount;

static int mainscore_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        mainscore_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        mainscore_End();
        break;
    case EVENT_TOOLTIP:
        mainscore_ShowPartName(event->position);
        break;
    case EVENT_MOUSE_DOWN:
        mainscore_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        mainscore_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        mainscore_KeyPress(event->position);
        break;
    case EVENT_SLIDER_CHANGE:
        mainscore_SliderChange(event->position, event->hotspot);
        break;
    }
    return 0;
}

static void mainscore_Begin(intptr_t data)
{
    MUSIC_Play("theme", 0);
    TOOLTIP_Begin(NULL);
    BITFONT_Load(&rowFont, "Amerigo BT_14_");
    BITFONT_Load(&titleFont, "Amerigo BT_18_");
    BITFONT_Load(&buttonFont, "Amerigo BT_10_");
    mainscore_LoadMedals();
    partCount = AWARDDLG_CountUnlocked(AWARD_PARTS, AWARDDLG_Get(AWARD_PARTS));
    gameCount = mainscore_LoadGames();
    mainscore_CreateLabels();
    mainscore_InitParts();
    mainscore_CreateButtons();
    mainscore_SelectGame(-1);
    if (gameCount > 0) {
        mainscore_SelectGame(0);
        LISTBOX_Select(&gameList, 0);
        SLIDER_SetValue(SLIDER_GAMES, 0);
    }
    mainscore_SetTab(TAB_PROFILE);
    BUTTON_SetState(TAB_PROFILE, BUTTON_PRESSED);
}

static void mainscore_LoadMedals(void)
{
    char *names[MEDAL_COUNT] = {"bronze", "silver", "gold", "platinum"};
    int i;

    for (i = 0; i < MEDAL_COUNT; i++) {
        Surface *medal = SCENE_LoadSurface(names[i]);

        WINDRAW_SetColorKey(medal, WINDRAW_GetPixel(medal, 0, 0));
        medals[i] = medal;
    }
}

static int mainscore_LoadGames(void)
{
    int count = 0;
    Ini *ini = GAME_isOriginal ? NULL : INI_Load(SCENE_GetPath("subgame.ini"));
    int limit = GAME_isOriginal ? GAME_sceneCount : MAX_GAMES;
    int i;

    LISTBOX_Create(&gameList, (Rect *)&listArea, NULL, NULL, 0, LISTBOX_SHARED_SURFACES);
    LISTBOX_SetHighlightColor(&gameList, HIGHLIGHT_COLOR);
    memset(games, 0, sizeof(games));
    for (i = 0; i < limit && count < MAX_GAMES; i++) {
        Subgame *game = &games[count];
        char *name = "";
        char key[32];
        char title[32];

        if (GAME_isOriginal) {
            if (GAME_scenes[i]->type != SCENE_SUBGAME)
                continue;
            name = GAME_scenes[i]->name;
        }
        sprintf(key, "game%d", i);
        INI_CopyString(ini, "subgame", key, game->name, name);
        if (!game->name[0])
            break;
        sprintf(key, "version%d", i);
        game->version = INI_GetInt(ini, "subgame", key, 0);
        memset(&profileScores[count], 0, sizeof(profileScores[count]));
        HISCORE_Load(game->name, game->version, &profileScores[count], NULL, NULL, HISCORE_POINTS);
        if (FIXES_IsEnabled(FIX_MAINSCORE_VISITED)) {
            if (!profileScores[count].count) {
                Visit visit;

                if (!PROFILE_GetVisit(game->name, &visit) || visit.count <= 0)
                    continue;
            }
            HISCORE_Load(game->name, game->version, NULL, &globalScores[count], &unionScores[count], HISCORE_POINTS);
        }
        if (profileScores[count].count || (FIXES_IsEnabled(FIX_MAINSCORE_VISITED) && globalScores[count].count)) {
            Surface *row;

            sprintf(key, "name%d", i);
            INI_CopyString(ini, "subgame", key, title, "");
            if (!title[0])
                game->title = GAME_GetSceneTitle(game->name);
            else
                game->title = LANGUAGE_GetText(title);
            row = mainscore_CreateRow(game->name, game->version);
            mainscore_DrawMedal(row, profileScores[count].level);
            rows[count] = row;
            LISTBOX_Add(&gameList, row, (intptr_t)game);
            if (!FIXES_IsEnabled(FIX_MAINSCORE_VISITED))
                HISCORE_Load(game->name, game->version, NULL, &globalScores[count], &unionScores[count],
                    HISCORE_POINTS);
            count++;
        }
    }
    INI_Free(ini);
    return count;
}

static void mainscore_DrawMedal(Surface *row, int medal)
{
    if (medal > 0) {
        SurfaceDesc desc;
        Surface *image;
        Point position;

        DRAW_GetSurfaceDesc(row, &desc);
        position.x = desc.width;
        position.y = 0;
        image = medals[medal - 1];
        DRAW_GetSurfaceDesc(image, &desc);
        position.x -= desc.width;
        WINDRAW_Blt(row, position.x, position.y, image, NULL, BLT_TRANSPARENT);
    }
}

static Surface *mainscore_CreateRow(char *name, int version)
{
    char number[8] = "";
    char file[64];
    Point size;
    SurfaceDesc desc;
    Surface *image;
    Surface *row;
    int x;

    if (version > 0)
        sprintf(number, "%d", version);
    sprintf(file, "%s%s", name, number);
    RECT_GetSize((Rect *)&listArea, &size.x, &size.y);
    size.x -= ROW_PADDING;
    image = SCENE_LoadSurface(file);
    DRAW_GetSurfaceDesc(image, &desc);
    x = (size.x - desc.width) / 2;
    row = DRAW_CreateSurface(size.x, desc.height + 2 * ROW_PADDING);
    WINDRAW_FillRect(row, NULL, WINDRAW_GetCompatibleColor(row, KEY_COLOR));
    WINDRAW_Blt(row, x, ROW_PADDING, image, NULL, 0);
    WINDRAW_SetColorKey(row, WINDRAW_GetPixel(row, 0, 0));
    WINDRAW_DestroySurface(image);
    return row;
}

static void mainscore_InitParts(void)
{
    int i;

    for (i = 0; i < PART_COUNT; i++) {
        Anim *part = &parts[i];

        sprintf(part->name, "..\\..\\common\\bitmap\\award\\part_%02d", i + 1);
        part->animated = 0;
        part->visible = 1;
        part->transparent = 1;
        part->flags = 0;
        part->hotspot = PART_HOTSPOT + i;
        part->defaultX = PART_LEFT + i % PART_COLUMNS * PART_SPACING_X;
        part->defaultY = PART_TOP + i / PART_COLUMNS * PART_SPACING_Y;
    }
}

static void mainscore_CreateLabels(void)
{
    Rect titleArea = {206, 25, 587, 73};
    Rect listRect = {206, 210, 748, 523};
    Rect playerArea = {41, 102, 160, 127};
    Rect gameArea = {201, 138, 751, 165};
    Rect nameArea = {208, 173, 421, 199};
    Rect dateArea = {437, 173, 551, 199};
    Rect pointsArea = {567, 173, 746, 199};

    SCENE_AddAnim(&logo, -1, -1, LOGO_Z);
    LABEL_CreateInRect(&listLabel, &listRect, LABEL_Z);
    LABEL_CreateInRect(&gameLabel, &gameArea, LABEL_Z);
    LABEL_CreateText(&titleLabel, &titleArea, LABEL_Z, &titleFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&playerLabel, &playerArea, LABEL_Z, &buttonFont, PROFILE_GetName(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&nameLabel, &nameArea, LABEL_Z, &buttonFont, LANGUAGE_GetText("interfaceh:NAME"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&dateLabel, &dateArea, LABEL_Z, &buttonFont, LANGUAGE_GetText("interfaceh:DATE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&pointsLabel, &pointsArea, LABEL_Z, &buttonFont, LANGUAGE_GetText("interfaceh:POINTS"),
        ALIGN_CENTER | ALIGN_MIDDLE);
}

static void mainscore_SelectGame(int game)
{
    selectedGame = game;
    mainscore_Refresh();
}

static void mainscore_Refresh(void)
{
    if (selectedGame >= 0) {
        HiscoreTable *table;

        LABEL_Print(&gameLabel, &rowFont, games[selectedGame].title, ALIGN_CENTER | ALIGN_MIDDLE);
        switch (currentTab) {
        case TAB_PROFILE:
            table = &profileScores[selectedGame];
            break;
        case TAB_GLOBAL:
            table = &globalScores[selectedGame];
            break;
        case TAB_UNION:
            table = &unionScores[selectedGame];
            break;
        default:
            return;
        }
        mainscore_ShowTable(table, HISCORE_POINTS);
    }
}

static void mainscore_ShowTable(HiscoreTable *table, int order)
{
    int i;
    int y;

    LABEL_Clear(&listLabel);
    y = ENTRY_TOP;
    for (i = 0; i < table->count; i++) {
        mainscore_DrawEntry(&listLabel, LIST_X, y, &rowFont, &table->entries[i], order);
        y += ENTRY_HEIGHT;
    }
    LABEL_Invalidate(&listLabel);
}

static void mainscore_DrawEntry(Anim *label, int x, int y, Font *font, HiscoreEntry *entry, int order)
{
    Rect rect;
    char text[32];

    RECT_Make(&rect, NAME_COLUMN - x, y, 190, ENTRY_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_MIDDLE, font, 0, "%s", entry->name);
    HISCORE_FormatDate(entry->date, text, sizeof(text));
    RECT_Make(&rect, DATE_COLUMN - x, y, 113, ENTRY_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_CENTER | ALIGN_MIDDLE, font, 0, "%s", text);
    HISCORE_FormatScore(entry->score, order, text, sizeof(text));
    RECT_Make(&rect, SCORE_COLUMN - x, y, 157, ENTRY_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_RIGHT | ALIGN_MIDDLE, font, 0, "%s", text);
}

static void mainscore_SetTab(int tab)
{
    currentTab = tab;
    mainscore_Refresh();
}

static void mainscore_CreateButtons(void)
{
    BUTTON_Init();
    SLIDER_Init();
    BUTTON_SetFont(&buttonFont);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(TAB_GROUP, TAB_PROFILE, 209, 98, "tab_0", "tab_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:SCORE_PROFILE"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(TAB_GROUP, TAB_GLOBAL, 326, 98, "tab_0", "tab_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:SCORE_GLOBAL"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(TAB_GROUP, TAB_UNION, 442, 98, "tab_0", "tab_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:SCORE_UNION"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(TAB_GROUP, TAB_CAR_PARTS, 638, 98, "tab_0", "tab_1", NULL, NULL,
        LANGUAGE_GetText("mainscore:CARPARTS"), NULL, BUTTON_TRANSPARENT);
    SLIDER_Create(SLIDER_GAMES, 149, 168, 14, 326, "scrolltab", SLIDER_VERTICAL);
    SLIDER_AddButton(SLIDER_GAMES, 149, 136, "up_0", "up_1", SLIDER_DECREASE);
    SLIDER_AddButton(SLIDER_GAMES, 149, 509, "down_0", "down_1", SLIDER_INCREASE);
    SLIDER_SetRange(SLIDER_GAMES, 0, gameList.count - gameList.visibleRows);
    SLIDER_SetStep(SLIDER_GAMES, 1);
}

static void mainscore_End(void)
{
    int i;

    mainscore_DestroyMedals();
    mainscore_DestroyLabels();
    LISTBOX_Destroy(&gameList);
    for (i = 0; i < gameCount; i++) {
        if (rows[i]) {
            WINDRAW_DestroySurface(rows[i]);
            rows[i] = NULL;
        }
    }
    DRAW_DestroyFont(&rowFont);
    DRAW_DestroyFont(&titleFont);
    DRAW_DestroyFont(&buttonFont);
}

static void mainscore_DestroyMedals(void)
{
    Surface **surfaces = medals;
    int i;

    for (i = 0; i < MEDAL_COUNT; i++) {
        if (surfaces) {
            WINDRAW_DestroySurface(medals[i]);
            medals[i] = NULL;
        }
    }
}

static void mainscore_DestroyLabels(void)
{
    LABEL_Destroy(&listLabel);
    LABEL_Destroy(&gameLabel);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&playerLabel);
    LABEL_Destroy(&nameLabel);
    LABEL_Destroy(&dateLabel);
    LABEL_Destroy(&pointsLabel);
}

static void mainscore_MouseDown(int hotspot, int x, int y)
{
    int row = LISTBOX_Click(&gameList, x, y);

    if (row >= 0)
        mainscore_SelectGame(row);
}

static void mainscore_ShowPartName(int hotspot)
{
    if (hotspot >= PART_HOTSPOT && hotspot < PART_HOTSPOT + PART_COUNT)
        TOOLTIP_Show(AWARDDLG_GetName(AWARD_PARTS, hotspot - PART_HOTSPOT));
}

static void mainscore_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case TAB_PROFILE:
    case TAB_GLOBAL:
    case TAB_UNION:
        mainscore_HideParts();
        mainscore_SetTab(button);
        break;
    case TAB_CAR_PARTS:
        mainscore_ShowParts(partCount);
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_HELP:
        HELP_Show();
        break;
    }
}

static void mainscore_ShowParts(int count)
{
    int i;

    if (!SCENE_IsAdded(&partsBackground))
        SCENE_AddAnim(&partsBackground, -1, -1, PARTS_BACKGROUND_Z);
    for (i = 0; i < count; i++) {
        if (!SCENE_IsAdded(&parts[i])) {
            SCENE_AddAnim(&parts[i], -1, -1, PART_Z);
            SCENE_SetAnimHotspot(&parts[i], HOTSPOT_RECT, 0, NULL);
        }
    }
}

static void mainscore_HideParts(void)
{
    int i;

    if (SCENE_IsAdded(&partsBackground))
        SCENE_RemoveAnim(&partsBackground);
    for (i = 0; i < PART_COUNT; i++) {
        if (SCENE_IsAdded(&parts[i]))
            SCENE_RemoveAnim(&parts[i]);
    }
}

static void mainscore_KeyPress(int key)
{
    int row = LISTBOX_KeyPress(&gameList, key);

    if (row >= 0) {
        SLIDER_SetValue(SLIDER_GAMES, gameList.top);
        mainscore_SelectGame(row);
    }
}

static void mainscore_SliderChange(int slider, int value)
{
    if (slider == SLIDER_GAMES)
        LISTBOX_SetTop(&gameList, value);
}
