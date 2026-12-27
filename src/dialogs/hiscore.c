#include "dialogs/hiscore.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "engine/array.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/fixes.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/rect.h"
#include "engine/scene.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define HANDLER_PRIORITY 50

#define DIALOG_Z 500
#define BUTTON_Z 505
#define LABEL_Z 510

#define DIALOG_WIDTH 325
#define DIALOG_HEIGHT 395

#define DIRECTION_MASK 0xff00

#define BUTTON_OWN 201
#define BUTTON_ALL 202
#define BUTTON_BEST 203
#define BUTTON_CLOSE 204
#define TABLE_GROUP 1

#define TABLE_X 15
#define ENTRY_Y 72
#define TABLE_Y 100
#define LINE_HEIGHT 21
#define TABLE_WIDTH 291
#define TABLE_HEIGHT (HISCORE_ENTRIES * LINE_HEIGHT)

#define NAME_X 15
#define DATE_X 134
#define SCORE_X 218
#define NAME_WIDTH 102
#define DATE_WIDTH 68
#define SCORE_WIDTH 88
#define TEXT_SIZE 32

static Dialog dialog = {"highscore", 1};

static HiscoreTable ownTable;
static HiscoreTable allTable;
static HiscoreTable bestTable;
static Anim entryLabel;
static Anim tableLabel;
static Anim titleLabel;
static Anim nameLabel;
static Anim dateLabel;
static Anim scoreLabel;
static Font font;
static Font boldFont;
static int currentOrder;
static int done;
static int result;
static int noPrizes;

static int hiscore_Award(int level, HiscoreEntry *entry, int *limits, int order);
static void hiscore_Place(HiscoreTable *own, HiscoreTable *all, HiscoreTable *best, HiscoreEntry *entry, int order);
static int hiscore_GetMedal(int score, int order, int *limits);
static void hiscore_ShowEntry(HiscoreEntry *entry, int order);
static void hiscore_PrintEntry(Anim *label, int x, int y, Font *entryFont, HiscoreEntry *entry, int order);
static void hiscore_Create(char *title, int order);
static void hiscore_ShowTable(HiscoreTable *table, int order);
static void hiscore_CreateButtons(int order);
static void hiscore_CreateLabels(char *title, int order);
static int hiscore_HandleEvent(Event *event);
static void hiscore_ButtonClick(int button, int x, int y);
static void hiscore_Close(int value);
static void hiscore_Destroy(void);
static void hiscore_KeyPress(int key);
static void hiscore_Cancel(void);
static int hiscore_ShowResult(char *title, int level, int score, int *limits, int order);

static void hiscore_Swap(int *a, int *b)
{
    int value = *a;

    *a = *b;
    *b = value;
}

static void hiscore_SetEntry(HiscoreEntry *entry, int score)
{
    strcpy(entry->name, PROFILE_GetName());
    entry->date = time(NULL);
    entry->score = score;
}

static int hiscore_Compare(int a, int b, int order)
{
    if ((order & DIRECTION_MASK) == HISCORE_LOWEST_FIRST)
        hiscore_Swap(&a, &b);
    return a - b;
}

static int hiscore_Find(char *name, HiscoreTable *table)
{
    int i;

    for (i = 0; i < table->count; i++)
        if (strcmp(name, table->entries[i].name) == 0)
            return i;
    return -1;
}

int HISCORE_Insert(HiscoreTable *table, HiscoreEntry *entry, int order)
{
    int i;

    for (i = 0; i < table->count; i++) {
        if (hiscore_Compare(entry->score, table->entries[i].score, order) > 0) {
            table->count =
                ARRAY_Insert(table->entries, MIN(table->count, HISCORE_ENTRIES - 1), sizeof(*entry), i, entry);
            return i;
        }
    }
    if (i < HISCORE_ENTRIES) {
        table->count = ARRAY_Insert(table->entries, table->count, sizeof(*entry), i, entry);
        return i;
    }
    return -1;
}

static int hiscore_InsertBest(HiscoreTable *table, HiscoreEntry *entry, int order)
{
    int i = hiscore_Find(entry->name, table);

    if (i >= 0) {
        if (hiscore_Compare(entry->score, table->entries[i].score, order) <= 0)
            return -1;
        table->count = ARRAY_Remove(table->entries, table->count, sizeof(*entry), i);
    }
    return HISCORE_Insert(table, entry, order);
}

static void hiscore_GetOwn(char *section, int level, HiscoreTable *table)
{
    memset(table, 0, sizeof(*table));
    PROFILE_GetHiscores(section, level, table);
}

static void hiscore_MergeAll(HiscoreTable *tables, int count, HiscoreTable *all, int order)
{
    int i, j;

    memset(all, 0, sizeof(*all));
    for (i = 0; i < count; i++)
        for (j = 0; j < tables[i].count; j++)
            if (HISCORE_Insert(all, &tables[i].entries[j], order) < 0)
                break;
}

static void hiscore_MergeBest(HiscoreTable *tables, int count, HiscoreTable *best, int order)
{
    int i, j;

    memset(best, 0, sizeof(*best));
    for (i = 0; i < count; i++)
        for (j = 0; j < tables[i].count; j++)
            if (hiscore_InsertBest(best, &tables[i].entries[j], order) < 0)
                break;
}

void HISCORE_Load(char *section, int level, HiscoreTable *own, HiscoreTable *all, HiscoreTable *best, int order)
{
    HiscoreTable tables[PROFILE_MAX_PROFILES];
    int count;

    if (all || best) {
        count = PROFILE_CollectHiscores(section, level, tables, LENGTH(tables));
        if (all)
            hiscore_MergeAll(tables, count, all, order);
        if (best)
            hiscore_MergeBest(tables, count, best, order);
    }
    if (own)
        hiscore_GetOwn(section, level, own);
}

void HISCORE_Get(char *section, HiscoreTable *own, HiscoreTable *all, HiscoreTable *best, int order)
{
    HISCORE_Load(section, 0, own, all, best, order);
}

void HISCORE_SplitTime(int time, int *hours, int *minutes, int *seconds, int *hundredths)
{
    *hundredths = time;
    if (seconds) {
        *seconds = time / 1000;
        *hundredths = *hundredths % 1000 / 10;
    }
    if (minutes) {
        *minutes = *seconds / 60;
        *seconds %= 60;
    }
    if (hours) {
        *hours = *minutes / 60;
        *minutes %= 60;
    }
}

void HISCORE_FormatDate(time_t date, char *text, int size)
{
    struct tm *local = localtime(&date);

    sprintf(text, "%02d.%02d.%02d", local->tm_mday, local->tm_mon + 1, (local->tm_year + 1900) % 100);
}

void HISCORE_FormatScore(int score, int order, char *text, int size)
{
    int hours, minutes, seconds, hundredths;

    switch (order & HISCORE_FORMAT_MASK) {
    case HISCORE_POINTS:
        sprintf(text, "%d", score);
        break;
    case HISCORE_HOURS:
        HISCORE_SplitTime(score, &hours, &minutes, &seconds, &hundredths);
        sprintf(text, "%02d:%02d:%02d", hours, minutes, seconds);
        break;
    case HISCORE_HUNDREDTHS:
        HISCORE_SplitTime(score, NULL, &minutes, &seconds, &hundredths);
        sprintf(text, "%02d:%02d.%02d", minutes, seconds, hundredths);
        break;
    }
}

int HISCORE_Add(int level, int score, int *limits, int order, HiscoreEntry *entry, int *positions)
{
    HiscoreEntry newEntry;
    int position;

    if (!entry)
        entry = &newEntry;
    hiscore_SetEntry(entry, score);
    HISCORE_Load(PROFILE_GetSection(), level, &ownTable, &allTable, &bestTable, order);
    position = hiscore_Award(level, entry, limits, order);
    if (positions) {
        positions[0] = ownTable.position;
        positions[1] = allTable.position;
        positions[2] = bestTable.position;
    }
    return position;
}

static int hiscore_Award(int level, HiscoreEntry *entry, int *limits, int order)
{
    int lowest = GAME_GetLowestLevel();
    int medal, count;

    hiscore_Place(&ownTable, &allTable, &bestTable, entry, order);
    medal = hiscore_GetMedal(entry->score, order, limits);
    count = medal - ownTable.level;
    if (count > 0) {
        if (!FIXES_IsEnabled(FIX_SCORE_SAVE))
            AWARDDLG_Show(AWARD_PARTS, NULL, NULL, noPrizes ? 0 : count, medal);
        ownTable.level = medal;
    }
    if (ownTable.position >= 0)
        PROFILE_SetSectionHiscores(level, &ownTable);
    if (count > 0 && FIXES_IsEnabled(FIX_SCORE_SAVE))
        AWARDDLG_Show(AWARD_PARTS, NULL, NULL, noPrizes ? 0 : count, medal);
    count = GAME_GetLowestLevel() - lowest;
    if (count > 0)
        AWARDDLG_Show(AWARD_PARTS, NULL, NULL, count, 0);
    return ownTable.position;
}

static void hiscore_Place(HiscoreTable *own, HiscoreTable *all, HiscoreTable *best, HiscoreEntry *entry, int order)
{
    if (own)
        own->position = HISCORE_Insert(own, entry, order);
    if (all)
        all->position = HISCORE_Insert(all, entry, order);
    if (best)
        best->position = hiscore_InsertBest(best, entry, order);
}

static int hiscore_GetMedal(int score, int order, int *limits)
{
    int i;

    if (limits)
        for (i = HISCORE_LEVELS - 1; i >= 0; i--)
            if (hiscore_Compare(score, limits[i], order) >= 0)
                return i + 1;
    return 0;
}

int HISCORE_ShowSection(char *section, char *title, int level, HiscoreEntry *entry, int *positions, int order)
{
    int mode;

    GAME_Pause(1);
    mode = MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
    HISCORE_Load(section, level, &ownTable, &allTable, &bestTable, order);
    if (positions) {
        ownTable.position = positions[0];
        allTable.position = positions[1];
        bestTable.position = positions[2];
    }
    hiscore_Create(title, order);
    if (entry)
        hiscore_ShowEntry(entry, order);
    done = 0;
    while (!done && GAME_Run())
        ;
    MOUSE_SetMode(mode);
    GAME_Pause(0);
    return result;
}

static void hiscore_ShowEntry(HiscoreEntry *entry, int order)
{
    LABEL_Clear(&entryLabel);
    hiscore_PrintEntry(&entryLabel, TABLE_X, 0, &boldFont, entry, order);
    LABEL_Invalidate(&entryLabel);
}

static void hiscore_PrintEntry(Anim *label, int x, int y, Font *entryFont, HiscoreEntry *entry, int order)
{
    Rect rect;
    char text[TEXT_SIZE];

    RECT_Make(&rect, NAME_X - x, y, NAME_WIDTH, LINE_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_MIDDLE, entryFont, 0, "%s", entry->name);
    HISCORE_FormatDate(entry->date, text, sizeof(text));
    RECT_Make(&rect, DATE_X - x, y, DATE_WIDTH, LINE_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_CENTER | ALIGN_MIDDLE, entryFont, 0, "%s", text);
    HISCORE_FormatScore(entry->score, order, text, sizeof(text));
    RECT_Make(&rect, SCORE_X - x, y, SCORE_WIDTH, LINE_HEIGHT);
    DRAW_PrintInRect(label->surface, &rect, ALIGN_RIGHT | ALIGN_MIDDLE, entryFont, 0, "%s", text);
}

static void hiscore_Create(char *title, int order)
{
    SurfaceDesc desc;
    Point position;

    BITFONT_Load(&font, "Amerigo BT_10_");
    BITFONT_Load(&boldFont, "Amerigo BT_10_b");
    DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
    position.x = (desc.width - DIALOG_WIDTH) / 2;
    position.y = (desc.height - DIALOG_HEIGHT) / 2;
    DIALOG_Open(&dialog, position.x, position.y, DIALOG_Z);
    if (!title)
        title = GAME_GetTitle();
    hiscore_CreateButtons(order);
    hiscore_CreateLabels(title, order);
    hiscore_ShowTable(&ownTable, order);
    BUTTON_SetState(BUTTON_OWN, BUTTON_PRESSED);
    currentOrder = order;
    HANDLER_Add(HANDLER_PRIORITY, hiscore_HandleEvent);
}

static void hiscore_ShowTable(HiscoreTable *table, int order)
{
    int i, y;

    LABEL_Clear(&tableLabel);
    y = 0;
    for (i = 0; i < table->count; i++) {
        Font *entryFont = table->position != i ? &font : &boldFont;

        hiscore_PrintEntry(&tableLabel, TABLE_X, y, entryFont, &table->entries[i], order);
        y += LINE_HEIGHT;
    }
    LABEL_Invalidate(&tableLabel);
}

static void hiscore_CreateButtons(int order)
{
    int timed = order & HISCORE_TIMED;
    Font *previousFont;
    int previousZ;
    char *text;

    previousFont = BUTTON_SetFont(&font);
    previousZ = BUTTON_SetZ(BUTTON_Z);
    if (timed)
        text = LANGUAGE_GetText("interfaceh:SCORE_PROFILE_TIME");
    else
        text = LANGUAGE_GetText("interfaceh:SCORE_PROFILE");
    DIALOG_AddRadioButton(&dialog, TABLE_GROUP, BUTTON_OWN, 14, 0, NULL, "profile_1", NULL, NULL, text, NULL,
        BUTTON_TRANSPARENT);
    if (timed)
        text = LANGUAGE_GetText("interfaceh:SCORE_GLOBAL_TIME");
    else
        text = LANGUAGE_GetText("interfaceh:SCORE_GLOBAL");
    DIALOG_AddRadioButton(&dialog, TABLE_GROUP, BUTTON_ALL, 112, 0, NULL, "global_1", NULL, NULL, text, NULL,
        BUTTON_TRANSPARENT);
    if (timed)
        text = LANGUAGE_GetText("interfaceh:SCORE_UNION_TIME");
    else
        text = LANGUAGE_GetText("interfaceh:SCORE_UNION");
    DIALOG_AddRadioButton(&dialog, TABLE_GROUP, BUTTON_BEST, 211, 0, NULL, "union_1", NULL, NULL, text, NULL,
        BUTTON_TRANSPARENT);
    DIALOG_AddButton(&dialog, BUTTON_CLOSE, 221, 352, NULL, "close_1", NULL, NULL, LANGUAGE_GetText("interfaceh:CLOSE"),
        NULL, 0);
    BUTTON_SetFont(previousFont);
    BUTTON_SetZ(previousZ);
}

static void hiscore_CreateLabels(char *title, int order)
{
    Rect titleRect = {8, 31, 310, 46};
    Rect nameRect = {6, 51, 124, 67};
    Rect dateRect = {126, 51, 209, 67};
    Rect scoreRect = {211, 51, 313, 67};
    char *text;

    if (title)
        DIALOG_AddText(&dialog, &titleLabel, &titleRect, LABEL_Z, &boldFont, title, ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddText(&dialog, &nameLabel, &nameRect, LABEL_Z, &font, LANGUAGE_GetText("interfaceh:NAME"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddText(&dialog, &dateLabel, &dateRect, LABEL_Z, &font, LANGUAGE_GetText("interfaceh:DATE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    if (order & HISCORE_TIMED)
        text = LANGUAGE_GetText("interfaceh:TIME");
    else
        text = LANGUAGE_GetText("interfaceh:POINTS");
    DIALOG_AddText(&dialog, &scoreLabel, &scoreRect, LABEL_Z, &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddLabel(&dialog, &entryLabel, TABLE_X, ENTRY_Y, TABLE_WIDTH, LINE_HEIGHT, LABEL_Z);
    DIALOG_AddLabel(&dialog, &tableLabel, TABLE_X, TABLE_Y, TABLE_WIDTH, TABLE_HEIGHT, LABEL_Z);
}

int HISCORE_Show(char *title, int level, HiscoreEntry *entry, int *positions, int order)
{
    return HISCORE_ShowSection(PROFILE_GetSection(), title, level, entry, positions, order);
}

static int hiscore_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        hiscore_Cancel();
        return 0;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_MOUSE_DOWN:
        BUTTON_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        hiscore_KeyPress(event->position);
        break;
    case EVENT_BUTTON_CLICK:
        hiscore_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 1;
}

static void hiscore_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_OWN:
        hiscore_ShowTable(&ownTable, currentOrder);
        break;
    case BUTTON_ALL:
        hiscore_ShowTable(&allTable, currentOrder);
        break;
    case BUTTON_BEST:
        hiscore_ShowTable(&bestTable, currentOrder);
        break;
    case BUTTON_CLOSE:
        hiscore_Close(HISCORE_CLOSED);
        break;
    }
}

static void hiscore_Close(int value)
{
    done = 1;
    result = value;
    hiscore_Destroy();
}

static void hiscore_Destroy(void)
{
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&boldFont);
    BUTTON_Destroy(BUTTON_OWN);
    BUTTON_Destroy(BUTTON_ALL);
    BUTTON_Destroy(BUTTON_BEST);
    BUTTON_Destroy(BUTTON_CLOSE);
    LABEL_Destroy(&entryLabel);
    LABEL_Destroy(&tableLabel);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&nameLabel);
    LABEL_Destroy(&dateLabel);
    LABEL_Destroy(&scoreLabel);
    HANDLER_Remove(HANDLER_PRIORITY, hiscore_HandleEvent);
    DIALOG_Close(&dialog);
}

static void hiscore_KeyPress(int key)
{
    switch (key) {
    case VK_RETURN:
    case VK_ESCAPE:
        hiscore_Close(HISCORE_CLOSED);
        break;
    }
}

static void hiscore_Cancel(void)
{
    hiscore_Close(HISCORE_CLOSED);
}

void HISCORE_Submit(char *title, int level, int score, int *limits, int order, void (*callback)(int))
{
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_AddScore(score);
        TOURNAMENT_NextPlayer();
    } else {
        hiscore_ShowResult(title, level, score, limits, order);
        if (callback)
            callback(0);
    }
}

static int hiscore_ShowResult(char *title, int level, int score, int *limits, int order)
{
    HiscoreEntry entry;
    int mode;

    GAME_Pause(1);
    mode = MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
    HISCORE_Add(level, score, limits, order, &entry, NULL);
    hiscore_Create(title, order);
    hiscore_ShowEntry(&entry, order);
    done = 0;
    while (!done && GAME_Run())
        ;
    MOUSE_SetMode(mode);
    GAME_Pause(0);
    return result;
}

void HISCORE_SubmitScore(char *title, int score, int *limits, void (*callback)(int))
{
    HISCORE_Submit(title, 0, score, limits, HISCORE_POINTS, callback);
}

void HISCORE_SubmitQuizScore(char *title, int score, int *limits)
{
    noPrizes = 1;
    HISCORE_Submit(title, 0, score, limits, HISCORE_POINTS, NULL);
    noPrizes = 0;
}
