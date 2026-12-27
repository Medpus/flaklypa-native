#include "menus/tourneyscore.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/fixes.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/music.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/listbox.h"
#include "gui/slider.h"
#include "menus/tournament.h"

#define MAX_GAMES 20
#define LABEL_Z 50
#define LOGO_Z 49
#define LIST_X 213
#define LIST_Y 210
#define LIST_WIDTH 539
#define LIST_HEIGHT 335
#define ENTRY_HEIGHT 25
#define NAME_COLUMN 220
#define POINTS_COLUMN 448
#define SCORE_COLUMN 576
#define ROW_PADDING 2
#define KEY_COLOR 0xff00

#define BUTTON_EXIT 1
#define BUTTON_HELP 2
#define BUTTON_NEXT 666
#define TAB_GROUP 1
#define SLIDER_GAMES 101

enum {
    TAB_GAME = 3,
    TAB_TOTAL
};

static int tourneyscore_HandleEvent(Event *event);
static void tourneyscore_Begin(intptr_t data);
static void tourneyscore_CreateGameList(void);
static Surface *tourneyscore_CreateRow(char *name, int version);
static void tourneyscore_CountPoints(void);
static void tourneyscore_GivePoints(HiscoreTable *table);
static void tourneyscore_AddTotals(char *name);
static int tourneyscore_GetPoints(HiscoreTable *table, char *name);
static void tourneyscore_CreateLabels(void);
static void tourneyscore_SelectGame(int game);
static void tourneyscore_Refresh(void);
static void tourneyscore_ShowTable(HiscoreTable *table, int order);
static void tourneyscore_DrawEntry(Anim *label, int x, int y, Font *font, HiscoreEntry *entry, int order);
static void tourneyscore_SetTab(int tab);
static void tourneyscore_CreateButtons(void);
static void tourneyscore_End(void);
static void tourneyscore_DestroyLabels(void);
static void tourneyscore_MouseDown(int hotspot, int x, int y);
static void tourneyscore_ButtonClick(int button, int x, int y);
static void tourneyscore_KeyPress(int key);

static Anim logo = {"logo", 0, 1, 1, 0, 0, 217, 29};

static const Rect listArea = {48, 143, 132, 518};

Scene TOURNEYSCORE_scene = {SCENE_MENU, "tourneyscore", "menu", "tourneyscore:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, tourneyscore_HandleEvent, 0};

static HiscoreTable totals[MAX_GAMES];
static int selectedGame;
static Anim listLabel;
static Listbox gameList;
static Surface *rows[MAX_GAMES];
static int currentTab;
static Font buttonFont;
static Font titleFont;
static Anim titleLabel;
static Anim nameLabel;
static HiscoreTable gameScores[MAX_GAMES];
static Anim gameLabel;
static Anim scoreLabel;
static Font rowFont;
static Anim awardLabel;
static Anim numberLabel;

static int tourneyscore_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        tourneyscore_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        tourneyscore_End();
        break;
    case EVENT_MOUSE_DOWN:
        tourneyscore_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        tourneyscore_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        tourneyscore_KeyPress(event->position);
        break;
    case EVENT_SLIDER_CHANGE:
        if (FIXES_IsEnabled(FIX_TOURNAMENT_SCORE) && event->position == SLIDER_GAMES)
            LISTBOX_SetTop(&gameList, event->hotspot);
        break;
    }
    return 0;
}

static void tourneyscore_Begin(intptr_t data)
{
    int game;

    MUSIC_Play("theme", 0);
    BITFONT_Load(&buttonFont, "Amerigo BT_10_");
    BITFONT_Load(&rowFont, "Amerigo BT_14_");
    BITFONT_Load(&titleFont, "Amerigo BT_18_");
    tourneyscore_CreateGameList();
    tourneyscore_CreateLabels();
    tourneyscore_CreateButtons();
    tourneyscore_CountPoints();
    game = TOURNAMENT_GetCurrentGame(NULL, NULL);
    tourneyscore_SelectGame(game);
    LISTBOX_Select(&gameList, game);
    SLIDER_SetValue(SLIDER_GAMES, gameList.top);
    tourneyscore_SetTab(TAB_GAME);
    BUTTON_SetState(TAB_GAME, BUTTON_PRESSED);
    if (TOURNAMENT_IsLastGame()) {
        char winners[512] = "\0";
        char text[1024];
        int current = TOURNAMENT_GetCurrentGame(NULL, NULL);
        int count = TOURNAMENT_GetPlayers(NULL, NULL, 0);
        int best = totals[current].entries[0].score;
        int i;

        for (i = 0; i < count; i++) {
            HiscoreEntry *entry = &totals[current].entries[i];

            if (entry->score != best)
                break;
            if (i > 0) {
                int more = FIXES_IsEnabled(FIX_TOURNAMENT_SCORE)
                    ? i + 1 < count && totals[current].entries[i + 1].score == best
                    : i < count - 1;

                if (more)
                    strcat(winners, LANGUAGE_GetText("tourneyscore:COMMA"));
                else
                    strcat(winners, LANGUAGE_GetText("tourneyscore:AND"));
            }
            strcat(winners, entry->name);
        }
        sprintf(text, LANGUAGE_GetText("tourneyscore:WINNER"), winners);
        MSGDLG_Show(LANGUAGE_GetText("tourneyscore:WINNERTITLE"), text, MSGDLG_OK);
    }
}

static void tourneyscore_CreateGameList(void)
{
    int i;

    LISTBOX_Create(&gameList, (Rect *)&listArea, NULL, NULL, 0, LISTBOX_SHARED_SURFACES);
    for (i = 0; i <= TOURNAMENT_GetCurrentGame(NULL, NULL); i++) {
        char *name;
        int version;

        TOURNAMENT_GetGame(i, &name, NULL, &version);
        rows[i] = tourneyscore_CreateRow(name, version);
        LISTBOX_Add(&gameList, rows[i], 0);
    }
}

static Surface *tourneyscore_CreateRow(char *name, int version)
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

static void tourneyscore_CountPoints(void)
{
    char *names[TOURNAMENT_MAX_PLAYERS];
    int count;
    int i;

    for (i = 0; i <= TOURNAMENT_GetCurrentGame(NULL, NULL); i++) {
        TOURNAMENT_GetScores(i, &gameScores[i]);
        tourneyscore_GivePoints(&gameScores[i]);
    }
    memset(totals, 0, sizeof(totals));
    count = TOURNAMENT_GetPlayers(names, NULL, TOURNAMENT_MAX_PLAYERS);
    for (i = 0; i < count; i++)
        tourneyscore_AddTotals(names[i]);
}

static void tourneyscore_GivePoints(HiscoreTable *table)
{
    int points[HISCORE_ENTRIES] = {10, 7, 5, 4, 3, 2, 2, 1, 1, 0};
    int previous;
    int i;

    for (i = 0; i < table->count; i++) {
        if (i > 0 && table->entries[i].score == previous)
            table->entries[i].date = table->entries[i - 1].date;
        else
            table->entries[i].date = points[i];
        previous = table->entries[i].score;
    }
}

static void tourneyscore_AddTotals(char *name)
{
    HiscoreEntry entry;
    int i;

    strcpy(entry.name, name);
    entry.score = 0;
    for (i = 0; i <= TOURNAMENT_GetCurrentGame(NULL, NULL); i++) {
        entry.date = tourneyscore_GetPoints(&gameScores[i], name);
        entry.score += entry.date;
        HISCORE_Insert(&totals[i], &entry, HISCORE_POINTS);
    }
}

static int tourneyscore_GetPoints(HiscoreTable *table, char *name)
{
    int points = 0;
    int i;

    for (i = 0; i < table->count; i++) {
        HiscoreEntry *entry = &table->entries[i];

        if (!_strcmpi(entry->name, name))
            points += entry->date;
    }
    return points;
}

static void tourneyscore_CreateLabels(void)
{
    Rect titleArea = {206, 25, 587, 73};
    Rect numberArea = {41, 102, 160, 127};
    Rect gameArea = {201, 138, 751, 165};
    Rect nameArea = {208, 173, 421, 199};
    Rect awardArea = {437, 173, 551, 199};
    Rect scoreArea = {567, 173, 746, 199};
    char number[16];
    int game;

    SCENE_AddAnim(&logo, -1, -1, LOGO_Z);
    game = TOURNAMENT_GetCurrentGame(NULL, NULL);
    sprintf(number, "%d / %d", game + 1, TOURNAMENT_GetGameNames(NULL, 0));
    LABEL_Create(&listLabel, LIST_X, LIST_Y, LIST_WIDTH, LIST_HEIGHT, LABEL_Z);
    LABEL_CreateInRect(&gameLabel, &gameArea, LABEL_Z);
    LABEL_CreateText(&titleLabel, &titleArea, LABEL_Z, &titleFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&numberLabel, &numberArea, LABEL_Z, &buttonFont, number, ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&nameLabel, &nameArea, LABEL_Z, &buttonFont, LANGUAGE_GetText("interfaceh:NAME"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&awardLabel, &awardArea, LABEL_Z, &buttonFont, LANGUAGE_GetText("tourneyscore:AWARD"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&scoreLabel, &scoreArea, LABEL_Z, &buttonFont, LANGUAGE_GetText("interfaceh:POINTS"),
        ALIGN_CENTER | ALIGN_MIDDLE);
}

static void tourneyscore_SelectGame(int game)
{
    selectedGame = game;
    tourneyscore_Refresh();
}

static void tourneyscore_Refresh(void)
{
    if (selectedGame >= 0) {
        HiscoreTable *table;
        char *title;
        char text[256];

        TOURNAMENT_GetGame(selectedGame, NULL, &title, NULL);
        sprintf(text, "%s (%d)", title, selectedGame + 1);
        LABEL_Print(&gameLabel, &rowFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
        switch (currentTab) {
        case TAB_GAME:
            table = &gameScores[selectedGame];
            break;
        case TAB_TOTAL:
            table = &totals[selectedGame];
            break;
        default:
            return;
        }
        tourneyscore_ShowTable(table, HISCORE_POINTS);
    }
}

static void tourneyscore_ShowTable(HiscoreTable *table, int order)
{
    int i;
    int y;

    LABEL_Clear(&listLabel);
    y = 0;
    for (i = 0; i < table->count; i++) {
        tourneyscore_DrawEntry(&listLabel, LIST_X, y, &rowFont, &table->entries[i], order);
        y += ENTRY_HEIGHT;
    }
    LABEL_Invalidate(&listLabel);
}

static void tourneyscore_DrawEntry(Anim *label, int x, int y, Font *font, HiscoreEntry *entry, int order)
{
    Rect rect;
    char score[32];

    RECT_Make(&rect, NAME_COLUMN - x, y, 203, ENTRY_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_MIDDLE, font, 0, "%s", entry->name);
    RECT_Make(&rect, POINTS_COLUMN - x, y, 105, ENTRY_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_CENTER | ALIGN_MIDDLE, font, 0, "%d", entry->date);
    HISCORE_FormatScore(entry->score, order, score, sizeof(score));
    RECT_Make(&rect, SCORE_COLUMN - x, y, 171, ENTRY_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_RIGHT | ALIGN_MIDDLE, font, 0, "%s", score);
}

static void tourneyscore_SetTab(int tab)
{
    currentTab = tab;
    tourneyscore_Refresh();
}

static void tourneyscore_CreateButtons(void)
{
    BUTTON_Init();
    SLIDER_Init();
    BUTTON_SetFont(&buttonFont);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_NEXT, 643, 547, "button_0", "button_1", NULL, NULL, NULL, NULL, 0);
    if (TOURNAMENT_IsLastGame())
        BUTTON_SetProperty(BUTTON_NEXT, BUTTON_TEXT, LANGUAGE_GetText("tourneyscore:ENDGAME"));
    else
        BUTTON_SetProperty(BUTTON_NEXT, BUTTON_TEXT, LANGUAGE_GetText("tourneyscore:NEXTGAME"));
    BUTTON_CreateRadio(TAB_GROUP, TAB_GAME, 209, 98, "tab_0", "tab_1", NULL, NULL,
        LANGUAGE_GetText("tourneyscore:GAME"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(TAB_GROUP, TAB_TOTAL, 326, 98, "tab_0", "tab_1", NULL, NULL,
        LANGUAGE_GetText("tourneyscore:TOTAL"), NULL, BUTTON_TRANSPARENT);
    SLIDER_Create(SLIDER_GAMES, 149, 168, 14, 336, "scrolltab", SLIDER_VERTICAL);
    SLIDER_AddButton(SLIDER_GAMES, 149, 136, "up_0", "up_1", SLIDER_DECREASE);
    SLIDER_AddButton(SLIDER_GAMES, 149, 509, "down_0", "down_1", SLIDER_INCREASE);
    SLIDER_SetRange(SLIDER_GAMES, 0, gameList.count - gameList.visibleRows);
    SLIDER_SetStep(SLIDER_GAMES, 1);
}

static void tourneyscore_End(void)
{
    int i;

    tourneyscore_DestroyLabels();
    LISTBOX_Destroy(&gameList);
    for (i = 0; i < MAX_GAMES; i++) {
        if (rows[i]) {
            WINDRAW_DestroySurface(rows[i]);
            rows[i] = NULL;
        }
    }
    DRAW_DestroyFont(&buttonFont);
    DRAW_DestroyFont(&rowFont);
    DRAW_DestroyFont(&titleFont);
}

static void tourneyscore_DestroyLabels(void)
{
    LABEL_Destroy(&listLabel);
    LABEL_Destroy(&gameLabel);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&numberLabel);
    LABEL_Destroy(&nameLabel);
    LABEL_Destroy(&awardLabel);
    LABEL_Destroy(&scoreLabel);
}

static void tourneyscore_MouseDown(int hotspot, int x, int y)
{
    int row = LISTBOX_Click(&gameList, x, y);

    if (row >= 0)
        tourneyscore_SelectGame(row);
}

static void tourneyscore_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        TOURNAMENT_ConfirmAbort();
        break;
    case TAB_GAME:
    case TAB_TOTAL:
        tourneyscore_SetTab(button);
        break;
    case BUTTON_NEXT:
        TOURNAMENT_NextGame();
        break;
    }
}

static void tourneyscore_KeyPress(int key)
{
    int row = LISTBOX_KeyPress(&gameList, key);

    if (row >= 0) {
        SLIDER_SetValue(SLIDER_GAMES, gameList.top);
        tourneyscore_SelectGame(row);
    }
}
