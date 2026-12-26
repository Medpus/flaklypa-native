#include "games/pipeline.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/debug.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/progress.h"
#include "menus/tournament.h"

#define COLS 10
#define ROWS 8
#define LAYOUT_COUNT 5
#define SLOT_COUNT 7
#define BUTTON_HELP 12
#define BUTTON_EXIT 13
#define BUTTON_START 14
#define BUTTON_TURBO 15
#define BOARD_HOTSPOT 1
#define SLOT_HOTSPOT 2
#define PIPE_Z 3
#define HELD_PIPE_Z 11
#define ENDPOINT_Z 4
#define HINT_Z 5
#define BRANCH_CHANCE 5
#define PIPE_SCORE 25
#define LEVEL_SCORE 100
#define BEND_THRESHOLD 0.33f
#define TURN(from, to) ((from) + (to) * DIRECTIONS)

enum {
    NORTH,
    EAST,
    SOUTH,
    WEST,
    DIRECTIONS
};

enum {
    CLEAR,
    BRIDGE,
    BLOCKED
};

enum {
    EMPTY,
    STRAIGHT,
    BEND,
    TEE,
    CROSS,
    SOURCE,
    GOAL,
    VALVE,
    RESERVOIR,
    VENT,
    PART_COUNT
};

enum {
    UNSEEN,
    OPEN,
    CLOSED
};

enum {
    SEALED,
    LEAK,
    CONNECTED
};

typedef struct {
    char *name;
    int branches;
    int width;
    int capacity;
    int open[DIRECTIONS];
} Part;

typedef struct {
    int incoming;
    int outgoing;
} Flow;

typedef struct {
    int terrain;
    int type;
    int rotation;
    int oil;
    Flow flow[DIRECTIONS];
    Anim anim;
    int first;
} Cell;

typedef struct {
    int distance;
    int estimate;
    int cost;
    int state;
    int parentX;
    int parentY;
} Node;

typedef struct Path {
    Cell *cell;
    struct Path *previous;
} Path;

static int pl_HandleEvent(Event *event);
static void pl_Begin(intptr_t data);
static void pl_InitBoard(int unused);
static void pl_ToScreen(int *x, int *y);
static void pl_LoadPipes(void);
static void pl_Start(void);
static void pl_InitLevel(void);
static void pl_ShowPipes(void);
static void pl_ShowPipe(Cell *cell);
static void pl_ShowCounts(void);
static void pl_ShowCount(int slot);
static void pl_SetTurbo(float value);
static void pl_LoadLevel(void);
static void pl_Build(void);
static int pl_BuildPath(int randomEnd);
static int pl_FindBestNode(int *bestX, int *bestY);
static int pl_HasOpenNodes(void);
static void pl_CheckSuccessors(int x, int y, int randomEnd);
static int pl_Opposite(int dir);
static int pl_DistanceToEnd(int x, int y);
static int pl_DistanceFromStart(int x, int y);
static int pl_PickDirection(int x, int y);
static int pl_TracePath(void);
static void pl_AddBranches(void);
static int pl_BendToCross(int x, int y);
static int pl_ClampCell(int *x, int *y);
static int pl_CanBuild(Cell *cell, int x, int y);
static int pl_BendToTee(int x, int y);
static int pl_BranchStraight(int x, int y);
static void pl_StockPipes(void);
static int pl_FindSlot(int type);
static int pl_Connect(Cell *cell, int nextX, int nextY, int x, int y, int prevX, int prevY);
static void pl_End(void);
static void pl_FreePipes(void);
static void pl_MouseDown(int hotspot, int x, int y);
static void pl_PlaySound(char *name, int count);
static void pl_ReturnPipe(void);
static void pl_ShowHeldPipe(void);
static void pl_ToCell(int *x, int *y);
static void pl_TakePipe(int slot, int x, int y);
static int pl_PlacePipe(int x, int y);
static int pl_PickUp(int x, int y);
static void pl_MouseMove(int hotspot, int x, int y);
static void pl_MovePipe(int x, int y);
static void pl_RightMouseDown(int hotspot, int x, int y);
static void pl_RotateHeldPipe(int turns);
static int pl_RotatePipe(int x, int y, int turns);
static void pl_Tick(void);
static void pl_ShowTime(int now);
static void pl_LevelComplete(void);
static void pl_ShowScore(void);
static void pl_GameOver(void);
static int pl_Pump(float seconds);
static int pl_Flow(int dir, int x, int y, int amount, Path *previous);
static int pl_IsOpen(int type, int rotation, int dir);
static void pl_DrawOil(Cell *cell);
static void pl_DrawTriangle(Anim *anim, int x1, int y1, int x2, int y2, int x3, int y3);
static int pl_Visited(Cell *cell, Path *path);
static int pl_ShareOut(int *shares, int amount, int *outlets);
static void pl_FillPipe(int dir, Cell *cell, int amount);
static void pl_ButtonClick(int hotspot, int x, int y);
static void pl_Turbo(void);

static const Point steps[DIRECTIONS] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
static const int boardLeft = 70;
static const int cellWidth = 56;
static const int cellHeight = 56;
static const int slots[SLOT_COUNT] = {BEND, TEE, CROSS, STRAIGHT, VALVE, RESERVOIR, VENT};
static const Part parts[PART_COUNT] = {
    {"none"},
    {"straight", 2, 10, 56000, {1, 0, 1}},
    {"bend", 2, 10, 56000, {0, 1, 1}},
    {"tee", 3, 10, 84000, {1, 1, 0, 1}},
    {"cross", 4, 10, 112000, {1, 1, 1, 1}},
    {"point", 1, 10, 0, {1}},
    {"valve", 1, 10, 28000, {1}},
    {"valve", 1, 10, 28000, {1}},
    {"reservoir", 2, 34, 224000, {1, 0, 1}},
    {"vent", 2, 10, 112000, {1, 0, 1}},
};
static const unsigned char layouts[LAYOUT_COUNT][ROWS][COLS] = {
    {
        {'0', '0', '0', '0', '0', '0', '0', '0', '0', '0'},
        {'0', '2', '0', '0', '0', '0', '0', '2', '2', '0'},
        {'0', '2', '2', '0', '0', '0', '0', '0', '0', '0'},
        {'0', '0', '2', '2', '0', '0', '2', '2', '0', '0'},
        {'0', '0', '0', '0', '0', '0', '0', '2', '0', '0'},
        {'0', '2', '0', '0', '0', '0', '0', '0', '0', '0'},
        {'0', '0', '0', '0', '0', '0', '0', '0', '0', '0'},
        {'0', '0', '0', '0', '0', '0', '0', '0', '0', '2'},
    },
    {
        {'0', '0', '0', '0', '0', '0', '2', '2', '2', '2'},
        {'0', '2', '2', '0', '0', '0', '2', '0', '0', '0'},
        {'0', '0', '0', '0', '0', '0', '1', '0', '0', '0'},
        {'0', '0', '0', '0', '0', '0', '2', '0', '0', '2'},
        {'0', '0', '0', '0', '0', '2', '0', '0', '0', '2'},
        {'0', '0', '2', '2', '0', '1', '0', '2', '0', '0'},
        {'2', '0', '0', '0', '0', '2', '0', '0', '0', '0'},
        {'2', '2', '2', '2', '2', '2', '2', '2', '2', '2'},
    },
    {
        {'2', '2', '2', '2', '2', '2', '0', '0', '0', '2'},
        {'2', '0', '0', '0', '0', '1', '0', '0', '0', '2'},
        {'0', '0', '0', '2', '0', '2', '0', '0', '0', '0'},
        {'0', '0', '0', '0', '0', '2', '2', '0', '0', '0'},
        {'0', '0', '0', '0', '2', '2', '0', '0', '2', '0'},
        {'2', '2', '1', '2', '0', '1', '0', '0', '0', '0'},
        {'2', '0', '0', '0', '0', '2', '0', '0', '0', '2'},
        {'2', '0', '0', '0', '0', '2', '2', '2', '2', '2'},
    },
    {
        {'0', '0', '2', '0', '0', '0', '2', '2', '2', '2'},
        {'0', '0', '0', '0', '2', '0', '0', '0', '0', '0'},
        {'2', '1', '0', '0', '2', '2', '0', '2', '2', '0'},
        {'0', '0', '2', '0', '0', '0', '0', '0', '2', '0'},
        {'0', '0', '2', '2', '2', '2', '2', '0', '0', '0'},
        {'2', '0', '2', '2', '0', '0', '1', '0', '0', '2'},
        {'2', '0', '2', '0', '0', '0', '2', '0', '0', '2'},
        {'2', '0', '0', '0', '0', '0', '0', '2', '2', '2'},
    },
    {
        {'0', '0', '0', '0', '0', '0', '0', '2', '0', '0'},
        {'0', '2', '2', '0', '0', '0', '0', '0', '0', '0'},
        {'0', '0', '0', '0', '0', '2', '2', '0', '0', '2'},
        {'0', '0', '2', '0', '2', '2', '2', '2', '2', '2'},
        {'0', '0', '0', '0', '0', '2', '2', '2', '2', '2'},
        {'2', '0', '0', '0', '0', '0', '0', '0', '2', '2'},
        {'2', '2', '2', '0', '0', '0', '2', '0', '0', '2'},
        {'2', '2', '2', '2', '0', '0', '0', '0', '2', '2'},
    },
};
static const float scoreFactors[LAYOUT_COUNT] = {1.0f, 1.1f, 1.2f, 1.5f, 1.5f};
static const unsigned int targetTimes[LAYOUT_COUNT] = {15000, 20000, 30000, 25000, 30000};
static const int limits[HISCORE_LEVELS] = {2500, 5000, 10000, 20000};
static const int baseRate = 10000;
static const float maxTurbo = 10.0f;
static const int baseDelay = 20000;
static const int initialLength = 10;
static const int maxLength = 20;
static const int attempts = 10;
static const int firstFreeLevel = 2;
static const int firstUnmarkedLevel = 4;
static const Rect startRect = {146, 34, 203, 56};
static const Rect turboRect = {494, 34, 551, 56};
static const Rect timerRect = {314, 28, 382, 53};
static const Rect scoreRect = {695, 91, 787, 119};
static const int oilColor = 0;
static const int countLeft = 757;
static const int countTop = 158;
static const int countWidth = 26;
static const int countHeight = 56;
static const int countSpacing = 62;

static char *sourceNames[LAYOUT_COUNT] = {"pump", "well", "pump", "well", "platform"};
static Anim background = {"level01", 0, 1, 1};
static Anim timerLabel = {"timer", 0, 1, 0, 0, 0, 150, 20};
static Anim scoreLabel = {"score", 0, 1, 0, 0, 0, 695, 91};
static Anim source = {"well", 1, 1, 1, 1};
static Anim lamp = {"lamp", 1, 1, 1, 1};
static Anim hint = {"cursor", 1, 1, 1, 1};
static Anim sound = {"<unknown>", 1};
static Anim running = {"running-1", 1, 0, 0, 1};
static Anim heldPipe = {"<unknown>", 0, 1, 1};

static int flowRate;
static int startTime;
static Cell board[ROWS][COLS];
static int heldSlot;
static int counts[SLOT_COUNT];
static int endDir;
static Point end;
static int reachedEnd;
static int heldRotation;
static float turbo;
static int startDir;
static Point start;
static int pipeCount;
static Node nodes[ROWS][COLS];
static Anim turboLabel;
static int score;
static int minimum;
static Font font;
static int level;
static int maximum;
static Surface *overlays[PART_COUNT][DIRECTIONS];
static int playing;
static int delay;
static Anim countLabels[SLOT_COUNT];
static Anim startLabel;
static int boardTop;
static Progress *turboBar;
static unsigned int lastTime;

Scene PIPELINE_scene = {SCENE_SUBGAME, "pipeline", "outtent", "pipeline:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, pl_HandleEvent, 0};

static int pl_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        pl_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        pl_End();
        break;
    case EVENT_MOUSE_DOWN:
        pl_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        pl_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_MOVE:
        pl_MouseMove(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_TICK:
        pl_Tick();
        break;
    case EVENT_BUTTON_CLICK:
        pl_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void pl_Begin(intptr_t data)
{
    playing = 0;
    pl_InitBoard(0);
    pl_LoadPipes();
    MUSIC_Play("subgame16", 0);
    BITFONT_Load(&font, "Amerigo BT_14_");
    BUTTON_Init();
    BUTTON_SetZ(7);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_START, 138, 29, "start_0", "start_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_TURBO, 463, 29, "turbo_0", "turbo_1", NULL, NULL, NULL, NULL, 0);
    turboBar = PROGRESS_Create(453, 35, 1, "turbo", 0.0f, PROGRESS_VERTICAL);
    LABEL_CreateText(&turboLabel, (Rect *)&turboRect, 8, &font, LANGUAGE_GetText("pipeline:TURBO"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&startLabel, (Rect *)&startRect, 8, &font, LANGUAGE_GetText("pipeline:START"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    strcpy(background.name, "level00");
    SCENE_AddAnim(&background, -1, -1, 0);
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        pl_Start();
    }
}

static void pl_InitBoard(int unused)
{
    int x, y, i;
    Rect rect;
    boardTop = 106;
    for (y = 0; y < ROWS; y++) {
        for (x = 0; x < COLS; x++) {
            Anim *anim = &board[y][x].anim;
            Point pos;
            pos.x = x;
            pos.y = y;
            pl_ToScreen(&pos.x, &pos.y);
            anim->visible = 1;
            anim->transparent = 1;
            anim->defaultX = pos.x;
            anim->defaultY = pos.y;
            anim->defaultZ = PIPE_Z;
            anim->hotspot = 0;
        }
    }
    for (i = 0; i < SLOT_COUNT; i++) {
        RECT_Make(&rect, countLeft, countTop + i * countSpacing, countWidth, countHeight);
        LABEL_CreateInRect(&countLabels[i], &rect, 1);
    }
    LABEL_CreateInRect(&timerLabel, (Rect *)&timerRect, 1);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, 2);
}

static void pl_ToScreen(int *x, int *y)
{
    *x = *x * cellWidth + boardLeft;
    *y = *y * cellHeight + boardTop;
}

static void pl_LoadPipes(void)
{
    int type, i, key = 0;
    for (type = 0; type < PART_COUNT; type++) {
        for (i = 0; i < DIRECTIONS; i++) {
            if (type != EMPTY && type != SOURCE) {
                overlays[type][i] =
                    DRAW_LoadBitmap(PATH_Format("%s/pipeline/bitmap/%s-%d.bmp", PATH_resources, parts[type].name, i),
                        MEMORY_SYSTEM);
                if (!key)
                    key = WINDRAW_GetPixel(overlays[type][i], cellWidth / 2, cellHeight / 2);
                WINDRAW_SetColorKey(overlays[type][i], key);
            } else
                overlays[type][i] = NULL;
        }
    }
}

static void pl_Start(void)
{
    GAME_SetInProgress(1);
    level = 0;
    score = 0;
    pl_InitLevel();
    playing = 1;
    startTime = EVENT_GetTime();
    heldSlot = -1;
    heldRotation = 0;
}

static void pl_InitLevel(void)
{
    pl_LoadLevel();
    pl_Build();
    pl_AddBranches();
    pl_StockPipes();
    pl_ShowPipes();
    pl_ShowCounts();
    pl_SetTurbo(0.0f);
    reachedEnd = 0;
}

static void pl_ShowPipes(void)
{
    int x, y;
    for (y = 0; y < ROWS; y++)
        for (x = 0; x < COLS; x++)
            pl_ShowPipe(&board[y][x]);
}

static void pl_ShowPipe(Cell *cell)
{
    Anim *anim = &cell->anim;
    if (SCENE_IsAdded(anim))
        SCENE_RemoveAnim(anim);
    sprintf(anim->name, "%s-%d", parts[cell->type].name, cell->rotation);
    SCENE_AddAnim(anim, -1, -1, PIPE_Z);
    if (cell->type == SOURCE) {
        if (SCENE_IsAdded(&source))
            SCENE_RemoveAnim(&source);
        strcpy(source.name, sourceNames[level % LAYOUT_COUNT]);
        SCENE_AddAnim(&source, anim->defaultX - 5, anim->defaultY - 15, ENDPOINT_Z);
        SCENE_StartAnim(&source);
    }
    if (cell->type == GOAL) {
        if (SCENE_IsAdded(&lamp))
            SCENE_RemoveAnim(&lamp);
        SCENE_AddAnim(&lamp, anim->defaultX - 9, anim->defaultY - 5, ENDPOINT_Z);
        SCENE_StartAnim(&lamp);
    }
}

static void pl_ShowCounts(void)
{
    int i;
    for (i = 0; i < SLOT_COUNT; i++)
        pl_ShowCount(i);
}

static void pl_ShowCount(int slot)
{
    char text[8];
    _itoa(counts[slot], text, 10);
    LABEL_Print(&countLabels[slot], &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void pl_SetTurbo(float value)
{
    turbo = CLAMP(value, 0.0f, maxTurbo);
    PROGRESS_SetValue(turboBar, turbo / maxTurbo);
}

static void pl_LoadLevel(void)
{
    int layout = level % LAYOUT_COUNT;
    int x, y;
    if (SCENE_IsAdded(&background))
        SCENE_RemoveAnim(&background);
    sprintf(background.name, "level%02d", layout);
    SCENE_AddAnim(&background, -1, -1, 0);
    flowRate = (int)(baseRate * (3.0f - 8.0f / (level + 4)));
    delay = (int)(baseDelay * (10.0f / (level + 10)));
    minimum = initialLength + level * 2;
    maximum = maxLength;
    minimum = MAX(minimum, maximum);
    for (y = 0; y < ROWS; y++) {
        for (x = 0; x < COLS; x++) {
            Cell *cell = &board[y][x];
            cell->terrain = layouts[layout][y][x] - '0';
            cell->type = EMPTY;
            cell->rotation = 0;
            cell->oil = 0;
            memset(cell->flow, 0, sizeof(cell->flow));
            pl_ShowPipe(cell);
        }
    }
}

static void pl_Build(void)
{
    int i;
    for (i = 0; i < attempts; i++) {
        OutputDebugString(PATH_Format("Trying random build number %d.\n", i));
        if (pl_BuildPath(1)) {
            int length = pl_TracePath();
            if (length >= minimum && length <= maximum)
                return;
        }
    }
    OutputDebugString("Random build failed, using sized pipe.\n");
    pl_BuildPath(0);
    pl_TracePath();
}

static int pl_BuildPath(int randomEnd)
{
    int row, col;
    OutputDebugString("Initializing nodearray.\n");
    for (row = 0; row < ROWS; row++) {
        for (col = 0; col < COLS; col++) {
            Node *node = &nodes[row][col];
            node->distance = 0;
            node->estimate = 0;
            node->cost = 0;
            node->state = UNSEEN;
            node->parentX = -1;
            node->parentY = -1;
        }
    }
    do {
        start.x = EVENT_Random(COLS);
        start.y = EVENT_Random(ROWS);
    } while (board[start.y][start.x].terrain != CLEAR);
    OutputDebugString(PATH_Format("Start point set to (%d, %d).\n", start.x, start.y));
    if (randomEnd) {
        do {
            end.x = EVENT_Random(COLS);
            end.y = EVENT_Random(ROWS);
        } while ((end.x == start.x && end.y == start.y) || board[end.y][end.x].terrain != CLEAR);
        OutputDebugString(PATH_Format("End point set to (%d, %d).\n", end.x, end.y));
        startDir = pl_PickDirection(start.x, start.y);
        endDir = pl_PickDirection(end.x, end.y);
        OutputDebugString(PATH_Format("Directions set to %d (start) and %d (end).\n", startDir, endDir));
        if (startDir < 0 || endDir < 0)
            return 0;
    } else {
        startDir = -1;
        endDir = -1;
    }
    nodes[start.y][start.x].distance = 0;
    nodes[start.y][start.x].estimate =
        randomEnd ? pl_DistanceToEnd(start.x, start.y) : pl_DistanceFromStart(start.x, start.y);
    nodes[start.y][start.x].state = OPEN;
    while (pl_HasOpenNodes()) {
        int x, y;
        pl_FindBestNode(&x, &y);
        if (randomEnd) {
            if (x == end.x && y == end.y)
                return 1;
        } else {
            end.x = x;
            end.y = y;
            OutputDebugString(PATH_Format("Trying end-point as (%d, %d).\n", x, y));
            if (abs(end.x - start.x) + abs(end.y - start.y) >= minimum)
                return 1;
        }
        OutputDebugString(PATH_Format("Checking successors for (%d, %d).\n", x, y));
        pl_CheckSuccessors(x, y, randomEnd);
        nodes[y][x].state = CLOSED;
        OutputDebugString(PATH_Format("Closing node (%d, %d).\n", x, y));
    }
    OutputDebugString("Build failed.\n");
    return !randomEnd;
}

static int pl_FindBestNode(int *bestX, int *bestY)
{
    int x, y, best = INT_MAX;
    for (y = 0; y < ROWS; y++) {
        for (x = 0; x < COLS; x++) {
            Node *node = &nodes[y][x];
            if (node->state == OPEN && node->cost < best) {
                best = node->cost;
                *bestX = x;
                *bestY = y;
            }
        }
    }
    return best != INT_MAX;
}

static int pl_HasOpenNodes(void)
{
    int x, y;
    for (y = 0; y < ROWS; y++)
        for (x = 0; x < COLS; x++)
            if (nodes[y][x].state == OPEN)
                return 1;
    return 0;
}

static void pl_CheckSuccessors(int x, int y, int randomEnd)
{
    int i;
    for (i = 0; i < DIRECTIONS; i++) {
        int nx, ny, estimate;
        Node *node;
        if (startDir > -1 && x == start.x && y == start.y) {
            if (i != startDir)
                continue;
            OutputDebugString("\tStart-direction forced.\n");
        }
        nx = x + steps[i].x;
        ny = y + steps[i].y;
        if (nx < 0 || ny < 0 || nx >= COLS || ny >= ROWS)
            continue;
        if (endDir > -1 && nx == end.x && y == end.y) {
            if (i != pl_Opposite(endDir))
                continue;
            OutputDebugString("\tEnd-direction forced.\n");
        }
        if (board[y][x].terrain == BRIDGE) {
            if (board[y - steps[i].y][x - steps[i].x].terrain != CLEAR)
                continue;
            OutputDebugString("\tBridge-exit is valid.\n");
        }
        if (board[ny][nx].terrain == BRIDGE) {
            if (board[ny + steps[i].y][nx + steps[i].x].terrain != CLEAR)
                continue;
            OutputDebugString("\tBridge-entry is valid.\n");
        }
        node = &nodes[ny][nx];
        estimate = randomEnd ? pl_DistanceToEnd(nx, ny) : pl_DistanceFromStart(nx, ny);
        if (board[ny][nx].terrain != BLOCKED
            && (node->state == UNSEEN || node->cost > nodes[y][x].distance + estimate)) {
            node->state = OPEN;
            node->distance = nodes[y][x].distance + 1;
            node->estimate = estimate;
            node->cost = node->distance + estimate;
            node->parentX = x;
            node->parentY = y;
            OutputDebugString(PATH_Format("\tNode (%d, %d) opened.\n", nx, ny));
        }
    }
}

static int pl_Opposite(int dir)
{
    return (dir + 2) % DIRECTIONS;
}

static int pl_DistanceToEnd(int x, int y)
{
    return abs(end.x - x) + abs(end.y - y);
}

static int pl_DistanceFromStart(int x, int y)
{
    return abs(x - start.x) + abs(y - start.y);
}

static int pl_PickDirection(int x, int y)
{
    int first = EVENT_Random(DIRECTIONS);
    int dir = first;
    do {
        int nx = x + steps[dir].x;
        int ny = y + steps[dir].y;
        if (nx >= 0 && ny >= 0 && nx < COLS && ny < ROWS && board[ny][nx].terrain == CLEAR)
            return dir;
        dir = (dir + 1) % DIRECTIONS;
    } while (dir != first);
    return -1;
}

static int pl_TracePath(void)
{
    int x, y, length;
    int nextX = nodes[end.y][end.x].parentX;
    int nextY = nodes[end.y][end.x].parentY;
    int curX = nodes[nextY][nextX].parentX;
    int curY = nodes[nextY][nextX].parentY;

    for (y = 0; y < ROWS; y++) {
        for (x = 0; x < COLS; x++) {
            board[y][x].type = EMPTY;
            board[y][x].first = 0;
        }
    }
    board[end.y][end.x].type = GOAL;
    if (end.y > nextY)
        board[end.y][end.x].rotation = NORTH;
    else if (end.x < nextX)
        board[end.y][end.x].rotation = EAST;
    else if (end.y < nextY)
        board[end.y][end.x].rotation = SOUTH;
    else
        board[end.y][end.x].rotation = WEST;
    pl_Connect(&board[nextY][nextX], end.x, end.y, nextX, nextY, curX, curY);
    length = 3;
    while (curX >= 0 && curY >= 0) {
        int prevX = nodes[curY][curX].parentX;
        int prevY = nodes[curY][curX].parentY;
        if (prevX < 0 || prevY < 0)
            break;
        if (nodes[prevY][prevX].parentX < 0)
            board[curY][curX].first = 1;
        if (prevX <= -1 || prevY <= -1)
            break;
        pl_Connect(&board[curY][curX], nextX, nextY, curX, curY, prevX, prevY);
        length++;
        nextX = curX;
        nextY = curY;
        curX = prevX;
        curY = prevY;
    }
    if (curX < 0 || curY < 0)
        return length;
    board[curY][curX].type = SOURCE;
    if (curY > nextY)
        board[curY][curX].rotation = NORTH;
    else if (curX < nextX)
        board[curY][curX].rotation = EAST;
    else if (curY < nextY)
        board[curY][curX].rotation = SOUTH;
    else
        board[curY][curX].rotation = WEST;
    return length;
}

static void pl_AddBranches(void)
{
    int count = (int)pow(2.0, level);
    int x, y;
    for (y = 0; y < ROWS && count; y++) {
        for (x = 0; x < COLS && count; x++) {
            if (board[y][x].first && level < firstFreeLevel)
                continue;
            switch (board[y][x].type) {
            case STRAIGHT:
                if (!EVENT_Random(BRANCH_CHANCE) && pl_BranchStraight(x, y))
                    count--;
                break;
            case BEND:
                if (pl_BendToCross(x, y) || pl_BendToTee(x, y))
                    count--;
                break;
            }
        }
    }
}

static int pl_BendToCross(int x, int y)
{
    Cell *cell = &board[y][x];
    int first = cell->rotation;
    int ax = x + steps[first].x;
    int ay = y + steps[first].y;
    int second = (first + 3) % DIRECTIONS;
    int bx = x + steps[second].x;
    int by = y + steps[second].y;
    Cell *a, *b;
    if (!pl_ClampCell(&ax, &ay) || !pl_ClampCell(&bx, &by))
        return 0;
    a = &board[ay][ax];
    b = &board[by][bx];
    if (!pl_CanBuild(a, ax, ay) || !pl_CanBuild(b, bx, by))
        return 0;
    cell->type = CROSS;
    a->type = VALVE;
    a->rotation = pl_Opposite(first);
    b->type = VALVE;
    b->rotation = pl_Opposite(second);
    return 1;
}

static int pl_ClampCell(int *x, int *y)
{
    int inside = 1;
    if (*x < 0) {
        *x = 0;
        inside = 0;
    }
    if (*x > COLS - 1) {
        *x = COLS - 1;
        inside = 0;
    }
    if (*y < 0) {
        *y = 0;
        inside = 0;
    }
    if (*y > ROWS - 1) {
        *y = ROWS - 1;
        inside = 0;
    }
    return inside;
}

static int pl_CanBuild(Cell *cell, int x, int y)
{
    if (x < 0 || x >= COLS || y < 0 || y >= ROWS || cell->type != EMPTY)
        return 0;
    return cell->terrain != BLOCKED;
}

static int pl_BendToTee(int x, int y)
{
    int first = EVENT_Random(2);
    int i = first;
    Cell *cell = &board[y][x];
    do {
        int dir = first ? cell->rotation : (cell->rotation + 3) % DIRECTIONS;
        int nx = x + steps[dir].x;
        int ny = y + steps[dir].y;
        if (pl_ClampCell(&nx, &ny)) {
            Cell *valve = &board[ny][nx];
            if (pl_CanBuild(valve, nx, ny)) {
                valve->type = VALVE;
                valve->rotation = pl_Opposite(dir);
                cell->type = TEE;
                cell->rotation = (cell->rotation + (i ? 1 : 2)) % DIRECTIONS;
                return 1;
            }
        }
        i = (i + 1) % 2;
    } while (i != first);
    return 0;
}

static int pl_BranchStraight(int x, int y)
{
    Cell *cell = &board[y][x];
    int dirs[2], xs[2], ys[2];
    int i, first, count;
    dirs[0] = (cell->rotation + 1) % DIRECTIONS;
    dirs[1] = (cell->rotation + 3) % DIRECTIONS;
    xs[0] = x + steps[dirs[0]].x;
    xs[1] = x + steps[dirs[1]].x;
    ys[0] = y + steps[dirs[0]].y;
    ys[1] = y + steps[dirs[1]].y;
    first = EVENT_Random(2);
    i = first;
    count = 0;
    do {
        if (pl_ClampCell(&xs[i], &ys[i])) {
            Cell *valve = &board[ys[i]][xs[i]];
            if (pl_CanBuild(valve, xs[i], ys[i])) {
                cell->type = TEE;
                cell->rotation = dirs[i];
                valve->type = VALVE;
                valve->rotation = pl_Opposite(dirs[i]);
                count++;
            }
        }
        i = (i + 1) % 2;
    } while (i != first);
    if (count == 2)
        cell->type = CROSS;
    return count != 0;
}

static void pl_StockPipes(void)
{
    int x, y;
    int straight = pl_FindSlot(STRAIGHT);
    int bridges = 0;
    pipeCount = 0;
    memset(counts, 0, sizeof(counts));
    for (y = 0; y < ROWS; y++) {
        for (x = 0; x < COLS; x++) {
            Cell *cell = &board[y][x];
            int slot = pl_FindSlot(cell->type);
            if (slot < 0)
                continue;
            pipeCount++;
            if (cell->first) {
                if (level < firstUnmarkedLevel) {
                    int px = x, py = y;
                    pl_ToScreen(&px, &py);
                    if (SCENE_IsAdded(&hint))
                        SCENE_MoveAnim(&hint, px, py);
                    else
                        SCENE_AddAnim(&hint, px, py, HINT_Z);
                    SCENE_StartAnim(&hint);
                }
                if (level < firstFreeLevel)
                    continue;
            }
            counts[slot] += EVENT_Random(level + 1) ? 1 : 2;
            cell->type = EMPTY;
            if (cell->terrain == BRIDGE)
                bridges++;
        }
    }
    while (counts[straight] > bridges && EVENT_Random(2)) {
        int slot = pl_FindSlot(EVENT_Random(2) ? RESERVOIR : VENT);
        counts[straight]--;
        counts[slot]++;
    }
}

static int pl_FindSlot(int type)
{
    int i;
    for (i = 0; i < SLOT_COUNT; i++)
        if (slots[i] == type)
            return i;
    return -1;
}

static int pl_Connect(Cell *cell, int nextX, int nextY, int x, int y, int prevX, int prevY)
{
    int next;
    int prev;

    if (nextY < y)
        next = NORTH;
    else if (nextX > x)
        next = EAST;
    else if (nextY > y)
        next = SOUTH;
    else
        next = WEST;
    if (prevY < y)
        prev = NORTH;
    else if (prevX > x)
        prev = EAST;
    else if (prevY > y)
        prev = SOUTH;
    else
        prev = WEST;
    switch (TURN(next, prev)) {
    case TURN(EAST, NORTH):
    case TURN(NORTH, EAST):
        cell->type = BEND;
        cell->rotation = WEST;
        return 1;
    case TURN(SOUTH, NORTH):
    case TURN(NORTH, SOUTH):
        cell->type = STRAIGHT;
        cell->rotation = NORTH;
        return 1;
    case TURN(WEST, NORTH):
    case TURN(NORTH, WEST):
        cell->type = BEND;
        cell->rotation = SOUTH;
        return 1;
    case TURN(SOUTH, EAST):
    case TURN(EAST, SOUTH):
        cell->type = BEND;
        cell->rotation = NORTH;
        return 1;
    case TURN(WEST, EAST):
    case TURN(EAST, WEST):
        cell->type = STRAIGHT;
        cell->rotation = EAST;
        return 1;
    case TURN(WEST, SOUTH):
    case TURN(SOUTH, WEST):
        cell->type = BEND;
        cell->rotation = EAST;
        return 1;
    default:
        return 0;
    }
}

static void pl_End(void)
{
    int i;
    for (i = 0; i < SLOT_COUNT; i++)
        LABEL_Destroy(&countLabels[i]);
    LABEL_Destroy(&timerLabel);
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&startLabel);
    LABEL_Destroy(&turboLabel);
    PROGRESS_Destroy(turboBar);
    DRAW_DestroyFont(&font);
    pl_FreePipes();
}

static void pl_FreePipes(void)
{
    int type, i;
    for (type = 0; type < PART_COUNT; type++) {
        for (i = 0; i < DIRECTIONS; i++) {
            if (overlays[type][i])
                WINDRAW_DestroySurface(overlays[type][i]);
        }
    }
}

static void pl_MouseDown(int hotspot, int x, int y)
{
    if (!playing)
        return;
    switch (hotspot) {
    case BOARD_HOTSPOT:
        if (heldSlot >= 0) {
            if (pl_PlacePipe(x, y))
                pl_PlaySound("building", 1);
        } else if (pl_PickUp(x, y))
            pl_PlaySound("building", 1);
        break;
    case SLOT_HOTSPOT:
    case SLOT_HOTSPOT + 1:
    case SLOT_HOTSPOT + 2:
    case SLOT_HOTSPOT + 3:
    case SLOT_HOTSPOT + 4:
    case SLOT_HOTSPOT + 5:
    case SLOT_HOTSPOT + 6:
        pl_ReturnPipe();
        pl_TakePipe(hotspot - SLOT_HOTSPOT, x, y);
        break;
    case 0:
        pl_ReturnPipe();
        break;
    }
}

static void pl_PlaySound(char *name, int count)
{
    sprintf(sound.name, "%s-%d", name, EVENT_Random(count) + 1);
    SCENE_PlayAnimClone(&sound);
}

static void pl_ReturnPipe(void)
{
    if (heldSlot < 0)
        return;
    counts[heldSlot]++;
    pl_ShowCount(heldSlot);
    heldSlot = -1;
    pl_ShowHeldPipe();
}

static void pl_ShowHeldPipe(void)
{
    int x = heldPipe.x, y = heldPipe.y;
    if (SCENE_IsAdded(&heldPipe))
        SCENE_RemoveAnim(&heldPipe);
    if (heldSlot >= 0) {
        sprintf(heldPipe.name, "%s-%d", parts[slots[heldSlot]].name, heldRotation);
        SCENE_AddAnim(&heldPipe, x, y, HELD_PIPE_Z);
        pl_ToCell(&x, &y);
        if (pl_ClampCell(&x, &y)) {
            pl_ToScreen(&x, &y);
            SCENE_MoveAnim(&heldPipe, x, y);
        }
    }
}

static void pl_ToCell(int *x, int *y)
{
    float col = (float)(*x - boardLeft) / cellWidth;
    float row = (float)(*y - boardTop) / cellHeight;
    *x = (int)(col < 0.0f ? -1.0f : col);
    *y = (int)(row < 0.0f ? -1.0f : row);
}

static void pl_TakePipe(int slot, int x, int y)
{
    if (counts[slot] > 0) {
        counts[slot]--;
        pl_ShowCount(slot);
        heldPipe.x = x - cellWidth / 2;
        heldPipe.y = y - cellHeight / 2;
        heldSlot = slot;
        heldRotation = 0;
        pl_ShowHeldPipe();
    }
}

static int pl_PlacePipe(int x, int y)
{
    Cell *cell;
    if (heldSlot < 0)
        return 0;
    pl_ToCell(&x, &y);
    if (!pl_ClampCell(&x, &y))
        return 0;
    cell = &board[y][x];
    if (!pl_CanBuild(cell, x, y))
        return 0;
    if (cell->terrain == BRIDGE && slots[heldSlot] != STRAIGHT && slots[heldSlot] != VENT && slots[heldSlot] != VALVE)
        return 0;
    if (SCENE_IsAdded(&hint))
        SCENE_RemoveAnim(&hint);
    cell->type = slots[heldSlot];
    cell->rotation = heldRotation;
    cell->oil = 0;
    memset(cell->flow, 0, sizeof(cell->flow));
    pl_ShowPipe(cell);
    heldSlot = -1;
    pl_ShowHeldPipe();
    return 1;
}

static int pl_PickUp(int x, int y)
{
    Cell *cell;
    pl_ToCell(&x, &y);
    if (!pl_ClampCell(&x, &y))
        return 0;
    cell = &board[y][x];
    if (cell->type == EMPTY || cell->type == SOURCE || cell->type == GOAL || cell->oil > 0)
        return 0;
    heldSlot = pl_FindSlot(cell->type);
    heldRotation = cell->rotation;
    pl_ToScreen(&x, &y);
    heldPipe.x = x;
    heldPipe.y = y;
    pl_ShowHeldPipe();
    cell->type = EMPTY;
    pl_ShowPipe(cell);
    return 1;
}

static void pl_MouseMove(int hotspot, int x, int y)
{
    if (playing && heldSlot >= 0)
        pl_MovePipe(x, y);
}

static void pl_MovePipe(int x, int y)
{
    int px = x, py = y;
    pl_ToCell(&px, &py);
    if (pl_ClampCell(&px, &py)) {
        pl_ToScreen(&px, &py);
        SCENE_MoveAnim(&heldPipe, px, py);
    } else
        SCENE_CenterAnim(&heldPipe, x, y);
}

static void pl_RightMouseDown(int hotspot, int x, int y)
{
    if (!playing)
        return;
    if (heldSlot >= 0) {
        pl_RotateHeldPipe(1);
        pl_PlaySound("rotating", 3);
    } else if (pl_RotatePipe(x, y, 1))
        pl_PlaySound("rotating", 3);
}

static void pl_RotateHeldPipe(int turns)
{
    if (heldSlot < 0)
        return;
    heldRotation = (heldRotation + DIRECTIONS + turns) % DIRECTIONS;
    pl_ShowHeldPipe();
}

static int pl_RotatePipe(int x, int y, int turns)
{
    Cell *cell;
    pl_ToCell(&x, &y);
    if (!pl_ClampCell(&x, &y))
        return 0;
    cell = &board[y][x];
    if (cell->type == EMPTY || cell->type == SOURCE || cell->type == GOAL || cell->oil > 0)
        return 0;
    cell->rotation = (cell->rotation + DIRECTIONS + turns) % DIRECTIONS;
    pl_ShowPipe(cell);
    return 1;
}

static void pl_Tick(void)
{
    unsigned int now = EVENT_GetTime();
    if (!playing)
        return;
    if (!lastTime)
        lastTime = startTime;
    pl_ShowTime(now);
    if (now > (unsigned int)(startTime + delay)) {
        int result = pl_Pump((now - lastTime) * 0.001f);
        switch (result) {
        case -1:
            pl_GameOver();
            break;
        case 0:
            break;
        default:
            if (reachedEnd)
                pl_LevelComplete();
            else
                pl_GameOver();
            break;
        }
    }
    lastTime = now;
}

static void pl_ShowTime(int now)
{
    char text[16];
    int seconds = ROUNDF((now - startTime - delay) * 0.001f);
    int elapsed = abs(seconds);
    int minutes = elapsed / 60;
    int rest = elapsed % 60;
    if (seconds < 0)
        sprintf(text, "-%02d:%02d", minutes, rest);
    else
        sprintf(text, "%02d:%02d", minutes, rest);
    LABEL_Print(&timerLabel, &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void pl_LevelComplete(void)
{
    int layout = level % LAYOUT_COUNT;
    int elapsed = EVENT_GetTime() - startTime - delay;
    int points = (int)((level * LEVEL_SCORE) * ((float)targetTimes[layout] / elapsed)) + pipeCount * PIPE_SCORE;
    points = (int)(points * scoreFactors[layout]);
    score += points;
    playing = 0;
    pl_ShowScore();
    pl_ReturnPipe();
    if (SCENE_IsPlaying(&running))
        SCENE_StopAnim(&running);
    MSGDLG_Show(LANGUAGE_GetText("pipeline:LEVELCOMPLETE"), LANGUAGE_GetText("pipeline:LEVELMESSAGE"), MSGDLG_OK);
    level++;
    pl_InitLevel();
    playing = 1;
    startTime = EVENT_GetTime();
}

static void pl_ShowScore(void)
{
    char text[16];
    _itoa(score, text, 10);
    LABEL_Print(&scoreLabel, &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void pl_GameOver(void)
{
    int x, y, i;
    GAME_SetInProgress(0);
    playing = 0;
    if (SCENE_IsPlaying(&source))
        SCENE_StopAnim(&source);
    if (SCENE_IsPlaying(&lamp))
        SCENE_StopAnim(&lamp);
    if (SCENE_IsPlaying(&hint))
        SCENE_StopAnim(&hint);
    if (SCENE_IsPlaying(&running))
        SCENE_StopAnim(&running);
    pl_ReturnPipe();
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("pipeline:ENDMESSAGE"), MSGDLG_OK);
    HISCORE_SubmitScore(NULL, score, (int *)limits, NULL);
    if (!TOURNAMENT_IsActive()) {
        for (y = 0; y < ROWS; y++) {
            for (x = 0; x < COLS; x++) {
                Anim *anim = &board[y][x].anim;
                if (SCENE_IsAdded(anim))
                    SCENE_RemoveAnim(anim);
            }
        }
        if (SCENE_IsAdded(&background))
            SCENE_RemoveAnim(&background);
        if (SCENE_IsAdded(&source))
            SCENE_RemoveAnim(&source);
        if (SCENE_IsAdded(&lamp))
            SCENE_RemoveAnim(&lamp);
        if (SCENE_IsAdded(&hint))
            SCENE_RemoveAnim(&hint);
        for (i = SLOT_COUNT - 1; i >= 0; i--)
            LABEL_Clear(&countLabels[i]);
        LABEL_Clear(&scoreLabel);
        LABEL_Clear(&timerLabel);
        pl_SetTurbo(0.0f);
        strcpy(background.name, "level00");
        SCENE_AddAnim(&background, -1, -1, 0);
    }
}

static int pl_Pump(float seconds)
{
    if (!SCENE_IsPlaying(&running)) {
        sprintf(running.name, "running-%d", EVENT_Random(4) + 1);
        SCENE_PlayAnim(&running);
    }
    return pl_Flow(0, start.x, start.y, (int)((turbo + 1.0f) * flowRate * seconds), NULL);
}

static int pl_Flow(int dir, int x, int y, int amount, Path *previous)
{
    Cell *cell = &board[y][x];
    const Part *part = &parts[cell->type];
    int full = cell->oil >= part->capacity;
    int remaining, i, count;
    int outlets[DIRECTIONS], shares[DIRECTIONS];
    Path path;
    if (cell->type == GOAL)
        reachedEnd = 1;
    if (pl_Visited(cell, previous))
        return amount;
    pl_FillPipe(dir, cell, amount);
    remaining = cell->oil - part->capacity;
    if (remaining <= 0) {
        if (!full)
            pl_DrawOil(cell);
        return 0;
    }
    cell->oil -= remaining;
    path.cell = cell;
    path.previous = previous;
    count = 0;
    for (i = 0; i < DIRECTIONS; i++) {
        int nx = x + steps[i].x;
        int ny = y + steps[i].y;
        Cell *neighbor;
        if (!pl_IsOpen(cell->type, cell->rotation, i)) {
            outlets[i] = SEALED;
            continue;
        }
        if (nx < 0 || nx >= COLS || ny < 0 || ny >= ROWS) {
            outlets[i] = LEAK;
        } else {
            neighbor = &board[ny][nx];
            if (previous && previous->cell == neighbor) {
                outlets[i] = SEALED;
                continue;
            }
            if (pl_IsOpen(neighbor->type, neighbor->rotation, pl_Opposite(i)))
                outlets[i] = CONNECTED;
            else
                outlets[i] = LEAK;
        }
        count++;
    }
    while (count > 0 && remaining > 0) {
        pl_ShareOut(shares, remaining, outlets);
        for (i = 0; i < DIRECTIONS; i++) {
            int nx = x + steps[i].x;
            int ny = y + steps[i].y;
            switch (outlets[i]) {
            case SEALED:
                break;
            case LEAK:
                return -1;
            default:
                shares[i] = pl_Flow(i, nx, ny, shares[i], &path);
                if (shares[i] < 0)
                    return -1;
                if (shares[i] > 0) {
                    outlets[i] = SEALED;
                    count--;
                }
                break;
            }
        }
        remaining = 0;
        for (i = 0; i < DIRECTIONS; i++)
            remaining += shares[i];
    }
    if (!full)
        pl_DrawOil(cell);
    return remaining;
}

static int pl_IsOpen(int type, int rotation, int dir)
{
    return parts[type].open[(dir - rotation + DIRECTIONS) % DIRECTIONS];
}

static void pl_DrawOil(Cell *cell)
{
    Anim *anim = &cell->anim;
    const Part *part;
    float capacity;
    int halfWidth, cx, cy, i;
    if (cell->oil <= 0)
        return;
    part = &parts[cell->type];
    capacity = (float)UTILS_Divide(part->capacity, part->branches);
    halfWidth = part->width / 2;
    cx = cellWidth / 2;
    cy = cellHeight / 2;
    for (i = 0; i < DIRECTIONS; i++) {
        float in = 1.0f - cell->flow[i].incoming / capacity;
        float out = cell->flow[i].outgoing / capacity;
        if (cell->type == BEND) {
            int left = cx - part->width;
            int top = cy - part->width;
            int right = cx + part->width;
            int bottom = cy + part->width;
            if (in < BEND_THRESHOLD) {
                int d = (int)((1.0f - 3.0f * in) * (2 * part->width));
                int next =
                    (part->open[(i - cell->rotation + DIRECTIONS + 1) % DIRECTIONS] ? i + 1 : i + 3) % DIRECTIONS;
                switch (TURN(i, next)) {
                case TURN(NORTH, EAST):
                    pl_DrawTriangle(anim, right, top, left, top + d, left, top);
                    break;
                case TURN(EAST, SOUTH):
                    pl_DrawTriangle(anim, right, bottom, right - d, top, right, top);
                    break;
                case TURN(SOUTH, WEST):
                    pl_DrawTriangle(anim, left, bottom, right, bottom - d, right, bottom);
                    break;
                case TURN(WEST, NORTH):
                    pl_DrawTriangle(anim, left, top, left + d, bottom, left, bottom);
                    break;
                case TURN(EAST, NORTH):
                    pl_DrawTriangle(anim, right, top, right - d, bottom, right, bottom);
                    break;
                case TURN(SOUTH, EAST):
                    pl_DrawTriangle(anim, right, bottom, left, bottom - d, left, bottom);
                    break;
                case TURN(WEST, SOUTH):
                    pl_DrawTriangle(anim, left, bottom, left + d, top, left, top);
                    break;
                case TURN(NORTH, WEST):
                    pl_DrawTriangle(anim, left, top, right, top + d, right, top);
                    break;
                }
            }
            if (out > 0.0f) {
                int d = (int)(MIN(3.0f * out, 1.0f) * (2 * part->width));
                int prev =
                    (part->open[(i - cell->rotation + DIRECTIONS + 1) % DIRECTIONS] ? i + 1 : i + 3) % DIRECTIONS;
                switch (TURN(prev, i)) {
                case TURN(NORTH, EAST):
                    pl_DrawTriangle(anim, right, top, left + d, bottom, left, bottom);
                    break;
                case TURN(EAST, SOUTH):
                    pl_DrawTriangle(anim, right, bottom, left, top + d, left, top);
                    break;
                case TURN(SOUTH, WEST):
                    pl_DrawTriangle(anim, left, bottom, right - d, top, right, top);
                    break;
                case TURN(WEST, NORTH):
                    pl_DrawTriangle(anim, left, top, right, bottom - d, right, bottom);
                    break;
                case TURN(EAST, NORTH):
                    pl_DrawTriangle(anim, right, top, left, bottom - d, left, bottom);
                    break;
                case TURN(SOUTH, EAST):
                    pl_DrawTriangle(anim, right, bottom, left + d, top, left, top);
                    break;
                case TURN(WEST, SOUTH):
                    pl_DrawTriangle(anim, left, bottom, right, top + d, right, top);
                    break;
                case TURN(NORTH, WEST):
                    pl_DrawTriangle(anim, left, top, right - d, bottom, right, bottom);
                    break;
                }
            }
        }
        if (in < 1.0f && (cell->type != BEND || in >= BEND_THRESHOLD)) {
            int x1 = (int)(steps[i].x * cx * in) - steps[i].y * halfWidth + cx;
            int y1 = (int)(steps[i].y * cy * in) - steps[i].x * halfWidth + cy;
            int x2 = steps[i].x * cx + steps[i].y * halfWidth + cx;
            int y2 = steps[i].y * cy + steps[i].x * halfWidth + cy;
            Rect rect;
            rect.left = MIN(x1, x2);
            rect.top = MIN(y1, y2);
            rect.right = MAX(x1, x2);
            rect.bottom = MAX(y1, y2);
            if (rect.left >= rect.right || rect.top >= rect.bottom)
                continue;
            WINDRAW_FillRect(anim->surface, &rect, oilColor);
        }
        if (out > 0.0f && (cell->type != BEND || out >= BEND_THRESHOLD)) {
            int x1 = (int)(steps[i].x * cx * out) + steps[i].y * halfWidth + cx;
            int y1 = (int)(steps[i].y * cy * out) + steps[i].x * halfWidth + cy;
            int x2 = cx - steps[i].y * halfWidth;
            int y2 = cy - steps[i].x * halfWidth;
            Rect rect;
            rect.left = MIN(x1, x2);
            rect.top = MIN(y1, y2);
            rect.right = MAX(x1, x2);
            rect.bottom = MAX(y1, y2);
            if (rect.left >= rect.right || rect.top >= rect.bottom)
                continue;
            WINDRAW_FillRect(anim->surface, &rect, oilColor);
        }
    }
    WINDRAW_Blt(anim->surface, 0, 0, overlays[cell->type][cell->rotation], NULL, BLT_TRANSPARENT);
    SCENE_InvalidateAnim(anim, NULL);
}

static void pl_DrawTriangle(Anim *anim, int x1, int y1, int x2, int y2, int x3, int y3)
{
    POINT points[3];
    HDC context;
    points[0].x = x1;
    points[0].y = y1;
    points[1].x = x2;
    points[1].y = y2;
    points[2].x = x3;
    points[2].y = y3;
    if (WINDRAW_GetDC(anim->surface, &context) >= 0) {
        SelectObject(context, GetStockObject(BLACK_BRUSH));
        SelectObject(context, GetStockObject(BLACK_PEN));
        Polygon(context, points, LENGTH(points));
        WINDRAW_ReleaseDC(anim->surface, context);
    }
}

static int pl_Visited(Cell *cell, Path *path)
{
    while (path) {
        if (path->cell == cell)
            return 1;
        path = path->previous;
    }
    return 0;
}

static int pl_ShareOut(int *shares, int amount, int *outlets)
{
    int dirs[DIRECTIONS], i, count = 0;
    for (i = 0; i < DIRECTIONS; i++)
        if (outlets[i])
            dirs[count++] = i;
    memset(shares, 0, sizeof(*shares) * DIRECTIONS);
    switch (count) {
    case 0:
        return amount;
    case 1:
        shares[dirs[0]] = amount;
        return 0;
    case 2:
        shares[dirs[0]] = amount / 2;
        shares[dirs[1]] = amount - amount / 2;
        return 0;
    case 3:
        shares[dirs[0]] = amount / 3;
        shares[dirs[1]] = amount / 3;
        shares[dirs[2]] = amount - amount * 2 / 3;
        return 0;
    case 4:
        DEBUG_Warning("pipeline::pl_ShareOut: internal error");
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    DEBUG_Warning("pipeline::pl_ShareOut: reality failure");
    DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    return 0;
}

static void pl_FillPipe(int dir, Cell *cell, int amount)
{
    const Part *part = &parts[cell->type];
    int capacity = part->capacity / part->branches;
    Flow *flow = cell->flow;
    int entry = pl_Opposite(dir);
    int i, extra, count;
    int outlets[DIRECTIONS], shares[DIRECTIONS];
    cell->oil += amount;
    if (cell->oil >= part->capacity) {
        for (i = 0; i < DIRECTIONS; i++) {
            flow[i].incoming = flow[i].incoming ? capacity : 0;
            flow[i].outgoing = flow[i].outgoing ? capacity : 0;
        }
        return;
    }
    flow[entry].incoming += amount;
    extra = flow[entry].incoming + flow[entry].outgoing;
    if (extra <= capacity)
        return;
    extra -= capacity;
    flow[entry].incoming = capacity;
    flow[entry].outgoing = 0;
    if (part->branches <= 1)
        return;
    count = 0;
    for (i = 0; i < DIRECTIONS; i++) {
        outlets[i] = i != entry && pl_IsOpen(cell->type, cell->rotation, i);
        if (outlets[i])
            count++;
    }
    while (count > 0 && extra > 0) {
        extra = pl_ShareOut(shares, extra, outlets);
        for (i = 0; i < DIRECTIONS; i++) {
            if (outlets[i]) {
                int total;
                flow[i].outgoing += shares[i];
                total = flow[i].outgoing + flow[i].incoming;
                if (total > capacity) {
                    extra += total - capacity;
                    flow[i].incoming = capacity;
                    flow[i].outgoing = 0;
                    outlets[i] = 0;
                    count--;
                }
            }
        }
    }
}

static void pl_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_START:
        if (!playing)
            pl_Start();
        break;
    case BUTTON_TURBO:
        if (playing) {
            if (EVENT_GetTime() < startTime + delay)
                delay = EVENT_GetTime() - startTime;
            pl_Turbo();
        }
        break;
    }
}

static void pl_Turbo(void)
{
    if (turbo < maxTurbo)
        turbo += 1.0f;
    pl_SetTurbo(turbo);
}
