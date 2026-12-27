#include "activities/mahjong.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/music.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "racing/racemenu.h"

#define TEXT_SIZE 128
#define TRANSPARENT_COLOR 0xff00
#define LAYOUT_COUNT 3
#define TILT_HEIGHT 40.5f
#define TILT_WIDTH 20.25f
#define TILT_LIMIT 1.0f
#define END_DELAY 60.0f

enum {
    BUTTON_EXIT = 1,
    BUTTON_HELP,
    BUTTON_HINTS,
    BUTTON_UNDO,
    BUTTON_NEW,
    BUTTON_SCORES
};

static int mahjong_HandleEvent(Event *event);
static void mahjong_Begin(intptr_t data);
static void mahjong_End(void);
static void mahjong_MouseDown(int hotspot, int x, int y);
static void mahjong_MouseMove(int hotspot, int x, int y);
static void mahjong_MouseDrag(int hotspot, int x, int y);
static void mahjong_ButtonClick(int hotspot, int x, int y);
static void mahjong_CountPairs(Board *board);
static void mahjong_Restart(void);
static void mahjong_Tick(void);
static Tile *mahjong_PickTile(Board *board, int x, int y);

static const Rect titleRect = {297, 19, 503, 36};
static const Rect clockRect = {357, 46, 445, 62};

static Anim noSelectFirst = {"noselect1", 1};
static Anim noSelectSecond = {"noselect2", 1};
static Anim selectFirst = {"select1", 1};
static Anim selectSecond = {"select2", 1};
static Anim winSound = {"win", 1};
static Anim loseSound = {"loose", 1};

Scene MAHJONG_scene = {SCENE_ACTIVITY, "mahjong", "outtent", "mahjong:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, mahjong_HandleEvent, 0};

static int mouseX;
static int mouseY;
static int positions[HISCORE_LEVELS - 1];
static int hours;
static int seconds;
static int clicked;
static float tiltX;
static Tile *selected;
static float tiltY;
static Anim tileAnim;
static float endTime;
static int won;
static HiscoreEntry entry;
static int started;
static Font textFont;
static int hundredths;
static Font clockFont;
static int endPending;
static Board *board;
static Font buttonFont;
static int startTime;
static int finished;
static Anim titleLabel;
static Anim clockLabel;
static unsigned char *pickMap;
static int minutes;
static Anim backdropAnim;
static Stopwatch stopwatch;
static int lastTime;
static float elapsed;

static int mahjong_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        mahjong_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        mahjong_End();
        break;
    case EVENT_TICK:
        mahjong_Tick();
        break;
    case EVENT_MOUSE_DOWN:
        mahjong_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_MOVE:
        mahjong_MouseMove(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_DRAG:
        mahjong_MouseDrag(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        mahjong_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void mahjong_Begin(intptr_t data)
{
    Surface *backdrop;

    BITFONT_Load(&buttonFont, "Amerigo BT_10_b");
    BITFONT_Load(&clockFont, "LCD_14_WHITE");
    BITFONT_Load(&textFont, "Amerigo BT_10_c");
    DRAW_InitBlending();
    MUSIC_Stop();
    won = 0;
    pickMap = NULL;
    board = NULL;
    selected = NULL;
    started = 0;
    BUTTON_Init();
    BUTTON_SetFont(&buttonFont);
    BUTTON_Create(BUTTON_HELP, 2, 1, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 726, 2, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_SetFont(&textFont);
    BUTTON_Create(BUTTON_UNDO, 176, 541, "undo_0", "undo_1", NULL, NULL, LANGUAGE_GetText("mahjong:UNDO"), NULL,
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_HINTS, 293, 541, "hint_0", "undo_1", NULL, NULL, LANGUAGE_GetText("mahjong:HINT"), NULL,
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_NEW, 409, 541, "new_0", "new_1", NULL, NULL, LANGUAGE_GetText("mahjong:NEW"), NULL,
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_SCORES, 525, 541, "new_0", "new_1", NULL, NULL, LANGUAGE_GetText("mahjong:HISCORE"), NULL,
        BUTTON_TRANSPARENT);
    LABEL_CreateInRect(&titleLabel, (Rect *)&titleRect, 0);
    LABEL_CreateInRect(&clockLabel, (Rect *)&clockRect, 0);
    LABEL_Print(&titleLabel, &buttonFont, GAME_GetTitle(), 0x101);
    memset(&tileAnim, 0, sizeof(tileAnim));
    tileAnim.surface = DRAW_CreateSurface(PUZZLE_BOARD_WIDTH, PUZZLE_BOARD_HEIGHT);
    WINDRAW_FillRect(tileAnim.surface, NULL, WINDRAW_GetCompatibleColor(tileAnim.surface, TRANSPARENT_COLOR));
    tileAnim.animated = 0;
    tileAnim.visible = 1;
    tileAnim.transparent = 0;
    tileAnim.flags = 0;
    tileAnim.hotspot = 0;
    backdrop = SCENE_GetBackdrop();
    memset(&backdropAnim, 0, sizeof(backdropAnim));
    backdropAnim.surface = DRAW_CreateSurface(PUZZLE_BOARD_WIDTH, PUZZLE_BOARD_HEIGHT);
    WINDRAW_FillRect(backdropAnim.surface, NULL, WINDRAW_GetCompatibleColor(backdropAnim.surface, TRANSPARENT_COLOR));
    backdropAnim.animated = 0;
    backdropAnim.visible = 1;
    backdropAnim.transparent = 0;
    backdropAnim.flags = 0;
    backdropAnim.hotspot = 0;
    DRAW_BltRect(backdropAnim.surface, backdrop, PUZZLE_BOARD_LEFT, PUZZLE_BOARD_TOP, 0, 0, PUZZLE_BOARD_WIDTH,
        PUZZLE_BOARD_HEIGHT, 0);
    PUZZLE_Init();
    pickMap = malloc(PUZZLE_PICK_SIZE);
    memset(pickMap, 0, PUZZLE_PICK_SIZE);
    lastTime = startTime = EVENT_GetTime();
}

static void mahjong_End(void)
{
    free(pickMap);
    if (board) {
        PUZZLE_DestroyBoard(board);
    }
    DRAW_DestroyFont(&buttonFont);
    DRAW_DestroyFont(&clockFont);
    DRAW_DestroyFont(&textFont);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&clockLabel);
    LABEL_Destroy(&tileAnim);
    LABEL_Destroy(&backdropAnim);
    PUZZLE_Exit();
}

static void mahjong_MouseDown(int hotspot, int x, int y)
{
    clicked = 1;
    mouseX = x;
    mouseY = y;
}

static void mahjong_MouseMove(int hotspot, int x, int y)
{
    float down[4] = {0.0f, -50.0f, -50.0f, 0.0f};
    float up[4] = {0.0f, 50.0f, 50.0f, 0.0f};

    y = -y;
    tiltX = y * TILT_HEIGHT;
    tiltX = (tiltX * 0.0033333334f + TILT_HEIGHT) * 0.025f;
    tiltY = x * TILT_WIDTH;
    tiltY = tiltY * 0.0025f - TILT_WIDTH;
    if (tiltX < -TILT_LIMIT) {
        tiltX = -TILT_LIMIT;
    } else if (tiltX > TILT_LIMIT) {
        tiltX = TILT_LIMIT;
    }
    if (tiltX <= 0.0f) {
        tiltX = PUZZLE_Bezier(tiltX + 1.0f, down);
    } else {
        tiltX = PUZZLE_Bezier(tiltX, up);
    }
}

static void mahjong_MouseDrag(int hotspot, int x, int y)
{
}

static void mahjong_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_HINTS:
        if (started && !finished) {
            PUZZLE_Hint(board, 1);
            SCENE_PlayAnim(&noSelectFirst);
            mahjong_CountPairs(board);
        }
        break;
    case BUTTON_UNDO:
        if (started && !finished) {
            PUZZLE_Undo(board);
            mahjong_CountPairs(board);
        }
        break;
    case BUTTON_NEW:
        mahjong_Restart();
        break;
    case BUTTON_SCORES:
        HISCORE_Show(NULL, 0, won ? &entry : NULL, won ? positions : NULL, HISCORE_HOURS | HISCORE_LOWEST_FIRST);
        break;
    }
}

static void mahjong_CountPairs(Board *board)
{
    char text[TEXT_SIZE];
    char pairs;

    pairs = PUZZLE_Hint(board, 0);
    if (pairs == 0) {
        LABEL_Print(&titleLabel, &buttonFont, LANGUAGE_GetText("mahjong:NOMORETILES"), 0x101);
        if (PUZZLE_IsCleared(board)) {
            SCENE_PlayAnimClone(&winSound);
            won = 1;
        } else {
            SCENE_PlayAnimClone(&loseSound);
            won = 0;
        }
        finished = 1;
        endPending = 1;
        endTime = 0.0f;
        RACEMENU_StopStopwatch(&stopwatch);
    } else {
        sprintf(text, "%d %s", pairs, LANGUAGE_GetText("mahjong:PAIRS"));
        LABEL_Print(&titleLabel, &buttonFont, text, 0x101);
    }
}

static void mahjong_Restart(void)
{
    if (started) {
        PUZZLE_DestroyBoard(board);
    }
    RACEMENU_ResetStopwatch(&stopwatch);
    GAME_ShowLoading();
    if ((unsigned char)EVENT_Random(LAYOUT_COUNT)) {
        board = PUZZLE_CreateBoard(0, &backdropAnim);
    } else {
        board = PUZZLE_CreateBoard(0, &backdropAnim);
    }
    if (SCENE_IsAdded(&tileAnim)) {
        SCENE_RemoveAnim(&tileAnim);
    }
    SCENE_AddAnim(&tileAnim, PUZZLE_BOARD_LEFT, PUZZLE_BOARD_TOP, 100);
    selected = NULL;
    clicked = 0;
    started = 1;
    finished = 0;
    mahjong_CountPairs(board);
}

static void mahjong_Tick(void)
{
    char text[TEXT_SIZE];
    float delta;
    Tile *tile;

    delta = (unsigned int)RACEMENU_GetDelta(&stopwatch) * 0.1f;
    elapsed += delta;
    if (started) {
        HISCORE_SplitTime(RACEMENU_GetElapsed(&stopwatch), &hours, &minutes, &seconds, &hundredths);
        sprintf(text, "%02d:%02d:%02d", hours, minutes, seconds);
        LABEL_Print(&clockLabel, &clockFont, text, 0x101);
        PUZZLE_DrawBoard(board, delta, &tileAnim, tiltX, tiltY, pickMap);
        SCENE_InvalidateAnim(&tileAnim, NULL);
        if (endPending) {
            endTime += delta;
            if (endTime > END_DELAY) {
                if (won) {
                    MSGDLG_Show(LANGUAGE_GetText("mahjong:SOLVED"), LANGUAGE_GetText("mahjong:SOLVED_TEXT"), 1);
                } else {
                    MSGDLG_Show(LANGUAGE_GetText("mahjong:GAMEOVER"), LANGUAGE_GetText("mahjong:GAMEOVER_TEXT"), 1);
                }
                endPending = 0;
                if (won) {
                    HISCORE_Add(0, RACEMENU_GetElapsed(&stopwatch), NULL, HISCORE_HUNDREDTHS | HISCORE_LOWEST_FIRST,
                        &entry, positions);
                }
            }
        }
        if (clicked && !finished) {
            clicked = 0;
            if (started) {
                tile = mahjong_PickTile(board, mouseX, mouseY);
                if (!tile) {
                    if (selected) {
                        PUZZLE_DeselectTile(selected);
                        selected = NULL;
                        SCENE_PlayAnimClone(&noSelectSecond);
                    }
                } else if (selected) {
                    if (PUZZLE_IsBlocked(board, tile) || PUZZLE_IsBlocked(board, selected)) {
                        PUZZLE_DeselectTile(selected);
                        selected = tile;
                        PUZZLE_SelectTile(tile);
                        SCENE_PlayAnimClone(&selectSecond);
                    } else if (PUZZLE_Matches(tile, selected)) {
                        PUZZLE_RemovePair(board, tile, selected);
                        SCENE_PlayAnimClone(&selectFirst);
                        mahjong_CountPairs(board);
                        selected = NULL;
                    } else {
                        PUZZLE_DeselectTile(selected);
                        selected = tile;
                        PUZZLE_SelectTile(tile);
                        SCENE_PlayAnimClone(&selectSecond);
                    }
                } else {
                    SCENE_PlayAnimClone(&selectSecond);
                    PUZZLE_DeselectTile(selected);
                    selected = tile;
                    PUZZLE_SelectTile(tile);
                }
            }
        }
    }
}

static Tile *mahjong_PickTile(Board *board, int x, int y)
{
    unsigned char index;
    Tile *tile;
    int column = (x - PUZZLE_BOARD_LEFT) >> 1;
    int row = (y - PUZZLE_BOARD_TOP) >> 1;

    if (column > 0 && row > 0 && column < PUZZLE_PICK_WIDTH && row < PUZZLE_PICK_HEIGHT) {
        index = pickMap[row * PUZZLE_PICK_WIDTH + column];
        memset(pickMap, 0, PUZZLE_PICK_SIZE);
        if (index > 0) {
            tile = &board->tiles[index - 1];
            return PUZZLE_IsBlocked(board, tile) ? NULL : tile;
        }
    }
    return NULL;
}

static const float easeStart = 0.0f;
static const float easeEnd = 1.0f;

Unrounded MAHJONG_Ease(float from, float to, float value)
{
    Unrounded t;

    if (value < from) {
        return easeStart;
    }
    if (value >= to) {
        return easeEnd;
    }
    t = (value - from) / (to - from);
    return (3.0f - (t + t)) * t * t;
}

Unrounded MAHJONG_Length(float *vector)
{
    float y = vector[1];
    float x = vector[0];

    return (Unrounded)sqrt(x * x + y * y);
}

void MAHJONG_DestroyTile(Board *board, Tile *tile)
{
    if (tile && tile->front) {
        tile->box->visible = 0;
        PUZZLE3D_DestroyMaterial(tile->front);
        PUZZLE3D_DestroyMaterial(tile->sides);
        tile->front = NULL;
        tile->sides = NULL;
        if (tile->present)
            board->remaining--;
        tile->present = 0;
    }
}
