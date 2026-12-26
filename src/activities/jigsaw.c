#include "activities/jigsaw.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "activities/activity.h"
#include "activities/colorfill.h"
#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/listdlg.h"
#include "engine/animseq.h"
#include "engine/bitfont.h"
#include "engine/debug.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/print.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"

#define MAX_SIZE 6
#define MIN_SIZE 3
#define PICTURE_COUNT 128
#define TITLE_SIZE 52
#define CLOCK_TEXT_SIZE 12
#define ROW_TEXT_SIZE 64
#define PRINT_TEXT_SIZE 32
#define SCORE_TABLES 3
#define MS_PER_SECOND 1000
#define SECONDS_PER_MINUTE 60
#define PREVIEW_LEFT 688
#define PREVIEW_TOP 151
#define AWARD_INTERVAL 6
#define TIMER_INTERVAL 500
#define SOLUTION_INTERVAL 100
#define SCORE_ORDER (HISCORE_LOWEST_FIRST | HISCORE_HUNDREDTHS)
#define TRANSPARENT_GREEN 0xff00
#define ROW_WIDTH 238
#define ROW_HEIGHT 40
#define PREVIEW_X 2
#define PREVIEW_Y 5
#define TITLE_X 40
#define TITLE_Y 6
#define TIME_Y 22
#define STATUS_X 160
#define SIZE_X 190
#define CLOCK_X 688
#define CLOCK_Y 106
#define CLOCK_WIDTH 92
#define CLOCK_HEIGHT 29
#define EXIT_X 728
#define PRINT_X 2
#define PRINT_Y 528
#define BUTTON_X 15
#define START_Y 102
#define HISCORE_Y 155
#define FRAME_LEFT 131
#define FRAME_TOP 34
#define CONTROL_Z (-1000)
#define FRAME_Z 1
#define PICTURE_Z 2
#define Z_LIMIT 100
#define BOARD_LEFT 153
#define BOARD_TOP 55
#define BOARD_SIZE 490
#define SNAP_DISTANCE 8
#define CENTER_STEP 5
#define DROP_SOUNDS 2
#define ROTATIONS 4
#define NO_PIECE (-1)
#define FIRST_PIECE 1000
#define END_PIECES 1999

#define LIGHT_ANGLE (3.1415926535 / 3.0)
#define HEIGHT_SCALE 3
#define GREEN_565 0x7e0
#define RED_SHIFT_565 11
#define RED_SHIFT_555 10
#define FIVE_BITS 0x1f
#define SIX_BITS 0x3f
#define CHANNEL_BITS 8
#define BLUE_BITS 5
#define DISCARD_BITS (CHANNEL_BITS - BLUE_BITS)
#define CHANNEL_MAX 255
#define MID_GRAY 128
#define EDGE_POINTS 9
#define EDGE_SAMPLES 400
#define SPLINE_POINTS 4
#define EDGE_PADDING SPLINE_POINTS
#define MIN_HALF_SIZE 2
#define EDGE_LEAD 30.0f
#define EDGE_TENSION 0.7f
#define BLUR_PASSES 4
#define FIRST_COLOR 100
#define QUEUE_CAPACITY 30000
#define DIMENSIONS 2
#define MAX_DIMENSIONS 3
#define X 0
#define Y 1

enum {
    BUTTON_HELP = 1,
    BUTTON_EXIT,
    BUTTON_START,
    BUTTON_PRINT,
    BUTTON_HISCORE
};

enum {
    UNPLAYED,
    STARTED = 2,
    SOLVED
};

enum {
    CLOCKWISE = 111,
    COUNTERCLOCKWISE
};

enum {
    TOP = 1,
    LEFT = 2,
    RIGHT = 4,
    BOTTOM = 8,
    ALL_EDGES = TOP | LEFT | RIGHT | BOTTOM
};

typedef struct {
    int picture;
    char title[TITLE_SIZE];
    int allowRotation;
    int columns;
    int rows;
    int unused[3];
    int status;
} Puzzle;

typedef struct {
    float vertical[EDGE_POINTS][DIMENSIONS];
    float horizontal[EDGE_POINTS][DIMENSIONS];
} Edges;

typedef struct {
    short x;
    short y;
} FillPoint;

#define PIECE(i) pieces[rotation[i]][i]
#define PIECE_COUNT (current->rows * current->columns)
#define EDGE_UNIT(n) (BOARD_SIZE / (gridSize * (n)))

static int jigsaw_HandleEvent(Event *event);
static void jigsaw_Drop(int hotspot, int x, int y, Anim *anim, intptr_t data);
static void jigsaw_PlaySound(char *name, int count);
static void jigsaw_Finish(void);
static int jigsaw_IsSolved(void);
static void jigsaw_Connect(int index);
static void jigsaw_MoveGroup(int index);
static void jigsaw_Drag(int hotspot, int x, int y, Anim *anim, intptr_t data);
static void jigsaw_RightMouseDown(int hotspot, int x, int y);
static void jigsaw_Rotate(int direction, int x, int y);
static void jigsaw_RotateGroup(int angle, int index);
static void jigsaw_SendToBack(int index);
static void jigsaw_SetGroupZ(int index, int z);
static void jigsaw_MouseDown(int hotspot, int x, int y);
static void jigsaw_PickUp(int index, int x, int y);
static void jigsaw_BringToFront(int index);
static void jigsaw_MouseDrag(int hotspot, int x, int y);
static void jigsaw_MouseUp(int hotspot, int x, int y);
static void jigsaw_KeyPress(int key);
static void jigsaw_Tick(void);
static void jigsaw_Center(void);
static void jigsaw_Timer(int time, intptr_t data);
static void jigsaw_ShowTime(int time);
static void jigsaw_Solve(void);
static void jigsaw_PlacePiece(int index);
static void jigsaw_Exit(void);
static void jigsaw_ButtonClick(int hotspot, int x, int y);
static void jigsaw_Print(void);
static void jigsaw_Start(void);
static void jigsaw_Scatter(void);
static void jigsaw_CreatePieces(void);
static void jigsaw_Clear(void);
static int jigsaw_ChoosePicture(void);
static int jigsaw_GetSize(int index);
static void jigsaw_Setup(int index);
static void jigsaw_Begin(intptr_t data);
static void jigsaw_End(void);
static unsigned short jigsaw_ShadePixel(unsigned short pixel, unsigned char light, SurfaceDesc *desc);
static unsigned int jigsaw_ShadeColor(unsigned int color, unsigned char light);
static void jigsaw_CutPicture(Surface *image, Anim **sets, int size);
static void jigsaw_DrawEdges(unsigned char *map, unsigned char *heights, int columns, int rows, int width, int height,
    int seed);
static void jigsaw_Interpolate(float *dest, float *a, float *b, float *c, float *d, float t, int dimensions);
static void jigsaw_RandomizeEdges(Edges *edges);
static void jigsaw_HorizontalEdge(Edges *edges, int flip);
static void jigsaw_VerticalEdge(Edges *edges, int flip);
static void jigsaw_FillPieces(unsigned char *map, int columns, int rows);
static void jigsaw_FloodFill(unsigned char *map, int x, int y, int color);
static int jigsaw_FillPixel(unsigned char *map, FillPoint *point, int x, int y, int color);
static int jigsaw_CheckMap(unsigned char *map);
static Surface *jigsaw_CreateMask(unsigned char *map);
static void jigsaw_CutPieces(Anim *set, Surface *mask, Surface *image);

static Anim frame = {"frame", 0, 1, 0, 0, 0, FRAME_LEFT, FRAME_TOP};
static Anim picture = {" ", 0, 1, 0, 0, 0, BOARD_LEFT, BOARD_TOP};
static Anim preview = {" ", 0, 1, 0, 0, 0, PREVIEW_LEFT, PREVIEW_TOP};
static Anim pieceSound = {" ", 1};
static int selectedPiece = NO_PIECE;
static int rotationDepth = -1;
static int moveDepth = -1;
static int connectDepth = -1;
static int solutionPiece = NO_PIECE;
static int edgeColor = FIRST_COLOR;

Scene JIGSAW_scene = {SCENE_ACTIVITY, "jigsaw", "yard", "jigsaw:GAMENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    jigsaw_HandleEvent, 0};

static int elapsed;
static int *connected;
static int zVisited[MAX_SIZE * MAX_SIZE];
static int startTime;
static int offsetY;
static int offsetX;
static Font largeFont;
static HiscoreEntry entry;
static int pieceCount;
static Font clockFont;
static int *links;
static Puzzle *current;
static int *rotation;
static Puzzle puzzle;
static Font smallFont;
static Anim **pieces;
static int pictureSize;
static Anim clockLabel;
static int stopped;
static int positions[SCORE_TABLES];
static Timer *timer;
static int category;
static int *rotated;
static int centering;
static int solving;
static int solutionShown;
static int snapped;
static int zDepth;
static int *moved;
static unsigned char *pieceMap;
static unsigned char *blurMap;
static unsigned char *heightMap;
static FillPoint *fillQueue;
static FillPoint *nextQueue;
static int transparentColor;
static int gridSize;

static int jigsaw_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        jigsaw_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        jigsaw_End();
        break;
    case EVENT_MOUSE_DOWN:
        jigsaw_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        jigsaw_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        jigsaw_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_DRAG:
        jigsaw_MouseDrag(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DRAG:
        jigsaw_Drag(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
        break;
    case EVENT_DROP:
        jigsaw_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
        break;
    case EVENT_KEY_PRESS:
        jigsaw_KeyPress(event->position);
        if (event->position == VK_ESCAPE) {
            jigsaw_Exit();
            return 1;
        }
        break;
    case EVENT_TIMER:
        jigsaw_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        jigsaw_Tick();
        break;
    case EVENT_BUTTON_CLICK:
        jigsaw_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void jigsaw_Drop(int hotspot, int x, int y, Anim *anim, intptr_t data)
{
    int before = links[data];

    jigsaw_Connect((int)data);
    if (links[data] != before)
        jigsaw_PlaySound("drop", DROP_SOUNDS);
    selectedPiece = NO_PIECE;
    if (jigsaw_IsSolved())
        jigsaw_Finish();
}

static void jigsaw_PlaySound(char *name, int count)
{
    sprintf(pieceSound.name, "%s%d", name, EVENT_Random(count) + 1);
    SCENE_PlayAnimClone(&pieceSound);
}

static void jigsaw_Finish(void)
{
    stopped = 1;
    centering = 1;
    EVENT_RemoveTimer(timer);
}

static int jigsaw_IsSolved(void)
{
    int i;

    if (current)
        for (i = 0; i < PIECE_COUNT; i++)
            if (rotation[i] != 0 || links[i] != ALL_EDGES)
                return 0;
    return 1;
}

static void jigsaw_Connect(int index)
{
    int dx, dy, top, left, right, bottom;

    if (connectDepth == -1)
        connected = calloc(PIECE_COUNT, sizeof(*connected));
    if (connected[index])
        return;
    connected[index] = 1;
    connectDepth++;
    dx = PIECE(index).x - PIECE(index).defaultX;
    dy = PIECE(index).y - PIECE(index).defaultY;
    top = index - current->columns;
    left = index - 1;
    right = index + 1;
    bottom = index + current->rows;

    if (top >= 0) {
        if (links[index] & TOP)
            jigsaw_Connect(top);
        else if (rotation[top] == rotation[index] && abs(PIECE(top).defaultX - PIECE(top).x + dx) < SNAP_DISTANCE
            && abs(PIECE(top).defaultY - PIECE(top).y + dy) < SNAP_DISTANCE) {
            links[index] |= TOP;
            links[top] |= BOTTOM;
            SCENE_MoveAnim(&PIECE(index), PIECE(index).defaultX - PIECE(top).defaultX + PIECE(top).x,
                PIECE(index).defaultY - PIECE(top).defaultY + PIECE(top).y);
            snapped = 1;
        }
    } else if (!(links[index] & TOP))
        links[index] |= TOP;

    if (left % current->columns != current->columns - 1 && left >= 0) {
        if (links[index] & LEFT)
            jigsaw_Connect(left);
        else if (rotation[left] == rotation[index] && abs(PIECE(left).defaultX - PIECE(left).x + dx) < SNAP_DISTANCE
            && abs(PIECE(left).defaultY - PIECE(left).y + dy) < SNAP_DISTANCE) {
            links[index] |= LEFT;
            links[left] |= RIGHT;
            SCENE_MoveAnim(&PIECE(index), PIECE(index).defaultX - PIECE(left).defaultX + PIECE(left).x,
                PIECE(index).defaultY - PIECE(left).defaultY + PIECE(left).y);
            snapped = 1;
        }
    } else if (!(links[index] & LEFT))
        links[index] |= LEFT;

    if (right % current->columns != 0 && right < PIECE_COUNT) {
        if (links[index] & RIGHT)
            jigsaw_Connect(right);
        else if (rotation[right] == rotation[index] && abs(PIECE(right).defaultX - PIECE(right).x + dx) < SNAP_DISTANCE
            && abs(PIECE(right).defaultY - PIECE(right).y + dy) < SNAP_DISTANCE) {
            links[index] |= RIGHT;
            links[right] |= LEFT;
            SCENE_MoveAnim(&PIECE(index), PIECE(index).defaultX - PIECE(right).defaultX + PIECE(right).x,
                PIECE(index).defaultY - PIECE(right).defaultY + PIECE(right).y);
            snapped = 1;
        }
    } else if (!(links[index] & RIGHT))
        links[index] |= RIGHT;

    if (bottom < current->columns * current->columns) {
        if (links[index] & BOTTOM)
            jigsaw_Connect(bottom);
        else if (rotation[bottom] == rotation[index]
            && abs(PIECE(bottom).defaultX - PIECE(bottom).x + dx) < SNAP_DISTANCE
            && abs(PIECE(bottom).defaultY - PIECE(bottom).y + dy) < SNAP_DISTANCE) {
            links[index] |= BOTTOM;
            links[bottom] |= TOP;
            SCENE_MoveAnim(&PIECE(index), PIECE(index).defaultX - PIECE(bottom).defaultX + PIECE(bottom).x,
                PIECE(index).defaultY - PIECE(bottom).defaultY + PIECE(bottom).y);
            snapped = 1;
        }
    } else if (!(links[index] & BOTTOM))
        links[index] |= BOTTOM;

    connectDepth--;
    if (connectDepth == -1) {
        free(connected);
        if (!solving)
            jigsaw_MoveGroup(index);
    }
}

static void jigsaw_MoveGroup(int index)
{
    int top, left, right, bottom;

    if (!moved)
        moved = calloc(PIECE_COUNT, sizeof(*moved));
    top = index - current->columns;
    left = index - 1;
    right = index + 1;
    bottom = index + current->rows;
    SCENE_MoveAnim(&PIECE(index), PIECE(index).defaultX - PIECE(selectedPiece).defaultX + PIECE(selectedPiece).x,
        PIECE(index).defaultY - PIECE(selectedPiece).defaultY + PIECE(selectedPiece).y);
    SCENE_SetAnimZ(&PIECE(index), PIECE(selectedPiece).z);
    moved[index] = 1;
    moveDepth++;
    if (top >= 0 && !moved[top] && (links[index] & TOP))
        jigsaw_MoveGroup(top);
    if (left % current->columns != current->columns - 1 && left >= 0 && !moved[left] && (links[index] & LEFT))
        jigsaw_MoveGroup(left);
    if (right % current->columns != 0 && right < PIECE_COUNT && !moved[right] && (links[index] & RIGHT))
        jigsaw_MoveGroup(right);
    if (bottom < current->columns * current->columns && !moved[bottom] && (links[index] & BOTTOM))
        jigsaw_MoveGroup(bottom);
    moveDepth--;
    if (moveDepth == -1) {
        free(moved);
        moved = NULL;
    }
}

static void jigsaw_Drag(int hotspot, int x, int y, Anim *anim, intptr_t data)
{
    jigsaw_MoveGroup((int)data);
}

static void jigsaw_RightMouseDown(int hotspot, int x, int y)
{
    if (selectedPiece != NO_PIECE) {
        if (current->allowRotation > 0)
            jigsaw_Rotate(CLOCKWISE, x, y);
    } else if (hotspot >= FIRST_PIECE && !jigsaw_IsSolved())
        jigsaw_SendToBack(hotspot - FIRST_PIECE);
}

static void jigsaw_Rotate(int direction, int x, int y)
{
    SurfaceDesc desc;
    int z, mouseX, mouseY;

    if (selectedPiece == NO_PIECE)
        return;
    if (x != -1 && y != -1) {
        mouseX = x;
        mouseY = y;
    } else
        EVENT_GetMousePosition(&mouseX, &mouseY);
    z = PIECE(selectedPiece).z;
    SCENE_RemoveAnim(&PIECE(selectedPiece));
    if (direction == CLOCKWISE) {
        rotation[selectedPiece] = rotation[selectedPiece] == ROTATIONS - 1 ? 0 : rotation[selectedPiece] + 1;
    } else if (direction == COUNTERCLOCKWISE) {
        rotation[selectedPiece] = rotation[selectedPiece] == 0 ? ROTATIONS - 1 : rotation[selectedPiece] - 1;
    }
    DRAW_GetSurfaceDesc(PIECE(selectedPiece).surface, &desc);
    SCENE_AddAnim(&PIECE(selectedPiece), mouseX - desc.width / 2, mouseY - desc.height / 2, z);
    offsetX = -(desc.width / 2);
    offsetY = -(desc.height / 2);
    jigsaw_RotateGroup(rotation[selectedPiece], selectedPiece);
}

static void jigsaw_RotateGroup(int angle, int index)
{
    int x, y, z, top, left, right, bottom;

    if (rotationDepth == -1)
        rotated = calloc(PIECE_COUNT, sizeof(*rotated));
    if (rotated[index])
        return;
    rotated[index] = 1;
    rotationDepth++;
    x = PIECE(selectedPiece).x;
    y = PIECE(selectedPiece).y;
    z = PIECE(index).z;
    SCENE_RemoveAnim(&PIECE(index));
    rotation[index] = angle;
    SCENE_AddAnim(&PIECE(index), PIECE(index).defaultX - PIECE(selectedPiece).defaultX + x,
        PIECE(index).defaultY - PIECE(selectedPiece).defaultY + y, z);
    top = index - current->columns;
    left = index - 1;
    right = index + 1;
    bottom = index + current->rows;
    if (top >= 0 && !rotated[top] && (links[index] & TOP))
        jigsaw_RotateGroup(angle, top);
    if (left % current->columns != current->columns - 1 && left >= 0 && !rotated[left] && (links[index] & LEFT))
        jigsaw_RotateGroup(angle, left);
    if (right % current->columns != 0 && !rotated[right] && (links[index] & RIGHT))
        jigsaw_RotateGroup(angle, right);
    if (bottom < PIECE_COUNT && !rotated[bottom] && (links[index] & BOTTOM))
        jigsaw_RotateGroup(angle, bottom);
    rotationDepth--;
    if (rotationDepth == -1)
        free(rotated);
}

static void jigsaw_SendToBack(int index)
{
    int i, z = INT_MAX;

    for (i = 0; i < PIECE_COUNT; i++) {
        Anim *piece = &PIECE(i);
        if (piece->z < z)
            z = piece->z;
    }
    if (z < -Z_LIMIT) {
        for (i = 0; i < PIECE_COUNT; i++)
            SCENE_SetAnimZ(&PIECE(i), PIECE(i).z - z);
        jigsaw_SetGroupZ(index, -1);
    } else
        jigsaw_SetGroupZ(index, z - 1);
}

static void jigsaw_SetGroupZ(int index, int z)
{
    int top = index - current->columns, left = index - 1, right = index + 1, bottom = index + current->columns;

    zDepth++;
    if (zDepth == 1)
        memset(zVisited, 0, sizeof(zVisited));
    SCENE_SetAnimZ(&PIECE(index), z);
    zVisited[index] = 1;
    if (top > 0 && (links[index] & TOP) && !zVisited[top])
        jigsaw_SetGroupZ(top, z);
    if (index % current->columns != 0 && (links[index] & LEFT) && !zVisited[left])
        jigsaw_SetGroupZ(left, z);
    if (right % current->columns != 0 && (links[index] & RIGHT) && !zVisited[right])
        jigsaw_SetGroupZ(right, z);
    if (bottom < current->columns * current->columns && (links[index] & BOTTOM) && !zVisited[bottom])
        jigsaw_SetGroupZ(bottom, z);
    zDepth--;
}

static void jigsaw_MouseDown(int hotspot, int x, int y)
{
    if (!solving && !jigsaw_IsSolved() && hotspot >= FIRST_PIECE && hotspot < END_PIECES)
        jigsaw_PickUp(hotspot - FIRST_PIECE, x, y);
}

static void jigsaw_PickUp(int index, int x, int y)
{
    selectedPiece = index;
    jigsaw_BringToFront(index);
    offsetX = PIECE(selectedPiece).x - x;
    offsetY = PIECE(selectedPiece).y - y;
}

static void jigsaw_BringToFront(int index)
{
    int i, z = INT_MIN;

    for (i = 0; i < PIECE_COUNT; i++) {
        Anim *piece = &PIECE(i);
        if (piece->z > z)
            z = piece->z;
    }
    if (z > Z_LIMIT) {
        for (i = 0; i < PIECE_COUNT; i++)
            SCENE_SetAnimZ(&PIECE(i), PIECE(i).z - z);
        jigsaw_SetGroupZ(index, 1);
    } else
        jigsaw_SetGroupZ(index, z + 1);
}

static void jigsaw_MouseDrag(int hotspot, int x, int y)
{
    if (selectedPiece != NO_PIECE) {
        SCENE_MoveAnim(&PIECE(selectedPiece), offsetX + x, offsetY + y);
        jigsaw_MoveGroup(selectedPiece);
    }
}

static void jigsaw_MouseUp(int hotspot, int x, int y)
{
    if (selectedPiece != NO_PIECE) {
        snapped = 0;
        jigsaw_Connect(selectedPiece);
        if (snapped)
            jigsaw_PlaySound("drop", DROP_SOUNDS);
        selectedPiece = NO_PIECE;
        if (jigsaw_IsSolved())
            jigsaw_Finish();
    }
}

static void jigsaw_KeyPress(int key)
{
    if (current && current->allowRotation > 0)
        switch (key) {
        case VK_LEFT:
            jigsaw_Rotate(COUNTERCLOCKWISE, -1, -1);
            break;
        case VK_RIGHT:
            jigsaw_Rotate(CLOCKWISE, -1, -1);
            break;
        }
}

static void jigsaw_Tick(void)
{
    if (!stopped)
        elapsed = EVENT_GetTime() - startTime;
    if (centering)
        jigsaw_Center();
}

static void jigsaw_Center(void)
{
    int i;
    int x = PIECE(0).x - BOARD_LEFT;
    int y = PIECE(0).y - BOARD_TOP;
    int dx = x > 0 ? -MIN(x, CENTER_STEP) : MIN(-x, CENTER_STEP);
    int dy = y > 0 ? -MIN(y, CENTER_STEP) : MIN(-y, CENTER_STEP);

    if (!dx && !dy) {
        for (i = 0; i < PIECE_COUNT; i++)
            SCENE_SetAnimZ(&PIECE(i), 0);
        SCENE_AddAnim(&frame, -1, -1, FRAME_Z);
        SCENE_AddAnim(&picture, -1, -1, PICTURE_Z);
        centering = 0;
        if (!solving) {
            if (current->status == STARTED) {
                int count = 1;
                for (i = 0; i < AWARDDLG_GetPictureCount(); i++) {
                    int status = UNPLAYED;
                    PROFILE_GetSectionData(i, &status, sizeof(status));
                    if (status == SOLVED)
                        count++;
                }
                if (count % AWARD_INTERVAL == 0)
                    AWARDDLG_ShowJigsaw();
                current->status = SOLVED;
                PROFILE_SetSectionData(current->picture, &current->status, sizeof(current->status));
            }
            HISCORE_Add(current->picture, elapsed, NULL, SCORE_ORDER, &entry, positions);
        }
        BUTTON_SetState(BUTTON_PRINT, BUTTON_NORMAL);
        BUTTON_SetFont(&smallFont);
        BUTTON_SetProperty(BUTTON_START, BUTTON_TEXT, LANGUAGE_GetText("jigsaw:START"));
    } else {
        for (i = 0; i < PIECE_COUNT; i++)
            SCENE_MoveAnim(&PIECE(i), PIECE(i).x + dx, PIECE(i).y + dy);
    }
}

static void jigsaw_Timer(int time, intptr_t data)
{
    if (!stopped) {
        if (data == (intptr_t)jigsaw_Solve)
            jigsaw_Solve();
        jigsaw_ShowTime(time);
    }
}

static void jigsaw_ShowTime(int time)
{
    char text[CLOCK_TEXT_SIZE];
    int passed = time - startTime;
    int seconds = ANIMSEQ_Divide(passed, MS_PER_SECOND);

    sprintf(text, "%c%02d:%02d", seconds < 0 ? '-' : ' ', abs(seconds) / SECONDS_PER_MINUTE,
        abs(seconds) % SECONDS_PER_MINUTE);
    LABEL_Print(&clockLabel, &clockFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void jigsaw_Solve(void)
{
    if (solutionPiece == NO_PIECE) {
        solving = 1;
        solutionPiece = 0;
    }
    jigsaw_PlacePiece(solutionPiece);
    snapped = 0;
    jigsaw_Connect(solutionPiece);
    if (snapped)
        jigsaw_PlaySound("drop", DROP_SOUNDS);
    if ((PIECE(solutionPiece).x == PIECE(solutionPiece).defaultX + BOARD_LEFT)
        & (PIECE(solutionPiece).y == PIECE(solutionPiece).defaultY + BOARD_TOP))
        solutionPiece++;
    if (solutionPiece == PIECE_COUNT) {
        solutionPiece = NO_PIECE;
        stopped = 1;
        solutionShown = 1;
        BUTTON_SetFont(&smallFont);
        BUTTON_SetProperty(BUTTON_START, BUTTON_TEXT, LANGUAGE_GetText("jigsaw:START"));
    } else
        EVENT_AddTimer(EVENT_GetTime() + SOLUTION_INTERVAL, 0, (intptr_t)jigsaw_Solve);
}

static void jigsaw_PlacePiece(int index)
{
    if (rotation[index]) {
        int x = PIECE(index).x;
        int y = PIECE(index).y;
        int z = PIECE(index).z;
        SCENE_RemoveAnim(&PIECE(index));
        rotation[index] = 0;
        SCENE_AddAnim(&PIECE(index), x, y, z);
    }
    SCENE_MoveAnim(&PIECE(index), PIECE(index).defaultX + BOARD_LEFT, PIECE(index).defaultY + BOARD_TOP);
}

static void jigsaw_Exit(void)
{
    if (category != AWARD_ANAGLYPHS)
        GAME_GoBack();
    else
        GAME_SetScene("anaglyph", 0);
}

static void jigsaw_ButtonClick(int hotspot, int x, int y)
{
    int highlight;

    switch (hotspot) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        jigsaw_Exit();
        break;
    case BUTTON_START:
        if (!centering) {
            if (!jigsaw_IsSolved() && !solutionShown)
                jigsaw_Solve();
            else
                jigsaw_Start();
        }
        break;
    case BUTTON_PRINT:
        if (current && jigsaw_IsSolved())
            jigsaw_Print();
        break;
    case BUTTON_HISCORE:
        highlight = jigsaw_IsSolved() && !solutionShown;
        HISCORE_Show(NULL, current->picture, highlight ? &entry : NULL, highlight ? positions : NULL, SCORE_ORDER);
        break;
    }
}

static void jigsaw_Print(void)
{
    ActivityArgs args;
    char date[PRINT_TEXT_SIZE], score[PRINT_TEXT_SIZE];
    int i;
    Surface *surface = DRAW_CreateSurface(pictureSize, pictureSize);

    if (!surface) {
        DEBUG_Warning("jigsaw::jp_PrintIt: DRAW_CreateSurface failed.");
        DEBUG_Error(LANGUAGE_GetText("gameh:DIRECTDRAW"));
    }
    WINDRAW_FillRect(surface, NULL, TRANSPARENT_GREEN);
    for (i = 0; i < PIECE_COUNT; i++) {
        Anim *piece = &PIECE(i);
        WINDRAW_Blt(surface, piece->defaultX, piece->defaultY, piece->surface, NULL, BLT_TRANSPARENT);
    }
    HISCORE_FormatDate(time(NULL), date, sizeof(date));
    HISCORE_FormatScore(elapsed, SCORE_ORDER, score, sizeof(score));
    DRAW_PrintInRect(surface, NULL, ALIGN_RIGHT | ALIGN_BOTTOM, &smallFont, 0, "%s   %s   %s", PROFILE_GetName(), date,
        score);
    args.scene = "jigsaw";
    args.data = 0;
    args.picture = surface;
    GAME_SetScene("activity", (intptr_t)&args);
}

static void jigsaw_Start(void)
{
    char file[PATH_SIZE];
    int index = jigsaw_ChoosePicture();

    if (index == -1)
        return;
    jigsaw_Clear();
    BUTTON_SetState(BUTTON_PRINT, BUTTON_ALTERNATE);
    BUTTON_SetState(BUTTON_HISCORE, BUTTON_NORMAL);
    jigsaw_Setup(index);
    current = &puzzle;
    BUTTON_SetFont(&smallFont);
    BUTTON_SetProperty(BUTTON_START, BUTTON_TEXT, LANGUAGE_GetText("jigsaw:SOLUTION"));
    solving = 0;
    solutionShown = 0;
    if (current->status != SOLVED)
        current->status = STARTED;
    GAME_ShowLoading();
    jigsaw_CreatePieces();
    jigsaw_Scatter();
    if (SCENE_IsAdded(&preview))
        SCENE_RemoveAnim(&preview);
    AWARDDLG_GetPictureFile(current->picture, file);
    sprintf(preview.name, "..\\..\\common\\bitmap\\medium\\%s", file);
    SCENE_AddAnim(&preview, -1, -1, CONTROL_Z);
    MUSIC_Resume();
    stopped = 0;
    startTime = EVENT_GetTime();
    timer = EVENT_AddTimer(startTime + TIMER_INTERVAL, TIMER_INTERVAL, 0);
    jigsaw_ShowTime(startTime);
}

static void jigsaw_Scatter(void)
{
    int i;

    for (i = 0; i < pieceCount; i++) {
        int x = EVENT_Random(pictureSize - pictureSize / current->columns) + BOARD_LEFT;
        int y = EVENT_Random(pictureSize - PRINT_Divide(pictureSize, current->rows)) + BOARD_TOP;
        SCENE_AddAnim(&PIECE(i), x, y, i);
    }
}

static void jigsaw_CreatePieces(void)
{
    int angle, i;
    char file[PATH_SIZE];
    Surface *surface;

    pieces = calloc(ROTATIONS, sizeof(*pieces));
    for (angle = 0; angle < ROTATIONS; angle++)
        pieces[angle] = calloc(PIECE_COUNT, sizeof(**pieces));
    links = calloc(PIECE_COUNT, sizeof(*links));
    rotation = calloc(PIECE_COUNT, sizeof(*rotation));
    pieceCount = current->columns * current->columns;
    AWARDDLG_GetPictureFile(current->picture, file);
    sprintf(picture.name, "..\\..\\common\\bitmap\\large\\%s", file);
    surface = SCENE_LoadSurface(picture.name);
    jigsaw_CutPicture(surface, pieces, current->columns);
    WINDRAW_DestroySurface(surface);
    for (angle = 0; angle < ROTATIONS; angle++)
        for (i = 0; i < PIECE_COUNT; i++) {
            pieces[angle][i].animated = 0;
            pieces[angle][i].visible = 1;
            pieces[angle][i].transparent = 1;
            pieces[angle][i].hotspot = FIRST_PIECE + i;
            if (current->allowRotation)
                rotation[i] = EVENT_Random(ROTATIONS);
            if (i < current->columns)
                links[i] |= TOP;
            if (i >= (current->columns - 1) * current->columns)
                links[i] |= BOTTOM;
            if (i % current->columns == 0)
                links[i] |= LEFT;
            if (i % current->columns == current->columns - 1)
                links[i] |= RIGHT;
        }
}

static void jigsaw_Clear(void)
{
    int angle, i;

    if (current) {
        for (i = 0; i < PIECE_COUNT; i++)
            if (SCENE_IsAdded(&PIECE(i)))
                SCENE_RemoveAnim(&PIECE(i));
        for (angle = 0; angle < ROTATIONS; angle++)
            for (i = 0; i < PIECE_COUNT; i++)
                WINDRAW_DestroySurface(pieces[angle][i].surface);
        for (angle = 0; angle < ROTATIONS; angle++)
            free(pieces[angle]);
        free(pieces);
        free(links);
        free(rotation);
        current = NULL;
    }
    if (SCENE_IsAdded(&picture))
        SCENE_RemoveAnim(&picture);
    if (SCENE_IsAdded(&frame))
        SCENE_RemoveAnim(&frame);
}

static int jigsaw_ChoosePicture(void)
{
    Surface *items[PICTURE_COUNT], *check, *cross;
    intptr_t values[PICTURE_COUNT], selected;
    int count = 0, i, result, first, end;
    char file[PATH_SIZE], text[ROW_TEXT_SIZE];

    HiscoreTable scores;

    check = SCENE_LoadSurface("check");
    cross = SCENE_LoadSurface("cross");
    WINDRAW_SetColorKey(check, WINDRAW_GetPixel(check, 0, 0));
    WINDRAW_SetColorKey(cross, WINDRAW_GetPixel(cross, 0, 0));
    first = 0;
    end = AWARDDLG_GetPictureCount();
    if (category >= 0)
        AWARDDLG_GetPictureRange(category, &first, &end);
    for (i = first; i < end; i++) {
        Surface *row, *thumb, *mark;
        int status, seconds;
        if (!AWARDDLG_IsPictureUnlocked(i))
            continue;
        row = DRAW_CreateSurface(ROW_WIDTH, ROW_HEIGHT);
        WINDRAW_FillRect(row, NULL, WINDRAW_GetCompatibleColor(row, TRANSPARENT_GREEN));
        WINDRAW_SetColorKey(row, WINDRAW_GetPixel(row, 0, 0));
        AWARDDLG_GetPictureFile(i, file);
        thumb = SCENE_LoadSurface(PATH_Format("..\\..\\common\\bitmap\\small\\%s", file));
        WINDRAW_Blt(row, PREVIEW_X, PREVIEW_Y, thumb, NULL, 0);
        WINDRAW_DestroySurface(thumb);
        status = UNPLAYED;
        PROFILE_GetSectionData(i, &status, sizeof(status));
        switch (status) {
        case SOLVED:
            mark = check;
            break;
        case STARTED:
            mark = cross;
            break;
        default:
            mark = NULL;
            break;
        }
        if (mark)
            WINDRAW_Blt(row, STATUS_X, TITLE_Y, mark, NULL, BLT_TRANSPARENT);
        DRAW_Print(row, TITLE_X, TITLE_Y, &smallFont, 0, AWARDDLG_GetPictureTitle(i));
        seconds = 0;
        HISCORE_Load("jigsaw", i, &scores, NULL, NULL, SCORE_ORDER);
        if (scores.count > 0)
            seconds = scores.entries[0].score / MS_PER_SECOND;
        sprintf(text, "%02d:%02d", UTILS_Divide(seconds, SECONDS_PER_MINUTE), seconds % SECONDS_PER_MINUTE);
        DRAW_Print(row, TITLE_X, TIME_Y, &smallFont, 0, text);
        sprintf(text, "%dx%d", jigsaw_GetSize(i), jigsaw_GetSize(i));
        DRAW_Print(row, SIZE_X, TITLE_Y, &largeFont, 0, text);
        items[count] = row;
        values[count] = i;
        count++;
    }
    WINDRAW_DestroySurface(check);
    WINDRAW_DestroySurface(cross);
    result = LISTDLG_Show(LANGUAGE_GetText("jigsaw:CHOOSE"), items, values, count, LISTDLG_CANCEL, &selected);
    for (i = 0; i < count; i++)
        WINDRAW_DestroySurface(items[i]);
    if (result >= 0)
        return (int)selected;
    return -1;
}

static int jigsaw_GetSize(int index)
{
    return index % (MAX_SIZE - MIN_SIZE + 1) + MIN_SIZE;
}

static void jigsaw_Setup(int index)
{
    puzzle.columns = puzzle.rows = jigsaw_GetSize(index);
    puzzle.allowRotation = puzzle.columns > MIN_SIZE;
    puzzle.picture = index;
    strcpy(puzzle.title, AWARDDLG_GetPictureTitle(index));
    puzzle.status = UNPLAYED;
    PROFILE_GetSectionData(index, &puzzle.status, sizeof(puzzle.status));
    if (!puzzle.status) {
        puzzle.status = STARTED;
        PROFILE_SetSectionData(index, &puzzle.status, sizeof(puzzle.status));
    }
}

static void jigsaw_Begin(intptr_t data)
{
    LABEL_Create(&clockLabel, CLOCK_X, CLOCK_Y, CLOCK_WIDTH, CLOCK_HEIGHT, CONTROL_Z);
    BITFONT_Load(&clockFont, "LCD_14_");
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&largeFont, "Amerigo BT_18_");
    category = -1;
    if (data)
        category = (int)data;
    pictureSize = 0;
    BUTTON_Init();
    BUTTON_SetZ(CONTROL_Z);
    BUTTON_SetFont(&smallFont);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, EXIT_X, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_PRINT, PRINT_X, PRINT_Y, "print_0", "print_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_START, BUTTON_X, START_Y, "solution_0", "solution_1", NULL, NULL,
        LANGUAGE_GetText("jigsaw:START"), NULL, 0);
    BUTTON_Create(BUTTON_HISCORE, BUTTON_X, HISCORE_Y, "solution_0", "solution_1", "solution_0", NULL,
        LANGUAGE_GetText("jigsaw:HISCORE"), NULL, 0);
    BUTTON_SetState(BUTTON_PRINT, BUTTON_ALTERNATE);
    BUTTON_SetState(BUTTON_HISCORE, BUTTON_DISABLED);
    MUSIC_Play("activity9", 0);
    pictureSize = BOARD_SIZE;
    jigsaw_Start();
}

static void jigsaw_End(void)
{
    LABEL_Destroy(&clockLabel);
    DRAW_DestroyFont(&clockFont);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&largeFont);
    jigsaw_Clear();
}

void JIGSAW_ShadeSurface(Surface *surface, unsigned char *heights, int direction)
{
    float lightX, lightY, lightZ;
    SurfaceDesc desc;
    unsigned short *row;
    int x, y, pitch;

    switch (direction) {
    case JIGSAW_LIGHT_RIGHT:
        lightZ = (float)cos(LIGHT_ANGLE);
        lightX = (float)sin(LIGHT_ANGLE);
        lightY = 0;
        break;
    case JIGSAW_LIGHT_UP:
        lightZ = (float)cos(LIGHT_ANGLE);
        lightY = -(float)sin(LIGHT_ANGLE);
        lightX = 0;
        break;
    case JIGSAW_LIGHT_LEFT:
        lightZ = (float)cos(LIGHT_ANGLE);
        lightX = -(float)sin(LIGHT_ANGLE);
        lightY = 0;
        break;
    case JIGSAW_LIGHT_DOWN:
        lightZ = (float)cos(LIGHT_ANGLE);
        lightY = (float)sin(LIGHT_ANGLE);
        lightX = 0;
        break;
    case JIGSAW_LIGHT_CORNER:
        lightZ = (float)cos(LIGHT_ANGLE);
        lightX = lightY = (float)sin(LIGHT_ANGLE);
        break;
    }
    DRAW_LockSurface(surface, &desc);
    pitch = desc.pitch / (int)sizeof(*row);
    row = desc.pixels;
    for (y = 0; y < desc.height; y++) {
        for (x = 0; x < desc.width; x++) {
            Unrounded nx =
                (heights[y * SCENE_WIDTH + x + 1] - heights[y * SCENE_WIDTH + x]) * HEIGHT_SCALE * INVERSE(CHANNEL_MAX);
            Unrounded ny = (heights[y * SCENE_WIDTH + x + SCENE_WIDTH] - heights[y * SCENE_WIDTH + x]) * HEIGHT_SCALE
                * INVERSE(CHANNEL_MAX);
            Unrounded nz = (Unrounded)sqrt(1.0f - (ny * ny + nx * nx));
            Unrounded light = nx * lightX + (ny * lightY + nz * lightZ);

            if (light < 0.0f)
                light = 0.0f;
            else if (light > 1.0f)
                light = 1.0f;
            row[y * pitch + x] = jigsaw_ShadePixel(row[y * pitch + x], (unsigned char)(light * CHANNEL_MAX), &desc);
        }
    }
    WINDRAW_UnlockSurface(surface);
}

static unsigned short jigsaw_ShadePixel(unsigned short pixel, unsigned char light, SurfaceDesc *desc)
{
    unsigned int color = COLORFILL_UnpackColor(pixel, desc);

    color = jigsaw_ShadeColor(color, light);
    return JIGSAW_PackColor(color, desc);
}

unsigned short JIGSAW_PackColor(unsigned int color, SurfaceDesc *desc)
{
    int redShift, greenShift, greenMask;

    if (desc->greenMask == GREEN_565) {
        redShift = RED_SHIFT_565;
        greenShift = CHANNEL_BITS + 2;
        greenMask = SIX_BITS;
    } else {
        redShift = RED_SHIFT_555;
        greenShift = CHANNEL_BITS + DISCARD_BITS;
        greenMask = FIVE_BITS;
    }
    return (unsigned short)((((color >> (2 * CHANNEL_BITS + DISCARD_BITS)) & FIVE_BITS) << redShift)
        | (((color >> greenShift) & greenMask) << BLUE_BITS) | ((color >> DISCARD_BITS) & FIVE_BITS));
}

static unsigned int jigsaw_ShadeColor(unsigned int color, unsigned char light)
{
    int red = (color >> (2 * CHANNEL_BITS)) & CHANNEL_MAX;
    int green = (color >> CHANNEL_BITS) & CHANNEL_MAX;
    int blue = color & CHANNEL_MAX;

    if (light < MID_GRAY) {
        red = light * red / (MID_GRAY - 1);
        green = light * green / (MID_GRAY - 1);
        blue = light * blue / (MID_GRAY - 1);
    } else if (light > MID_GRAY) {
        light -= MID_GRAY;
        red += (CHANNEL_MAX - red) * light / (MID_GRAY - 1);
        green += (CHANNEL_MAX - green) * light / (MID_GRAY - 1);
        blue += (CHANNEL_MAX - blue) * light / (MID_GRAY - 1);
    }
    return (((red << CHANNEL_BITS) + green) << CHANNEL_BITS) + blue;
}

void JIGSAW_Blur(unsigned char *dest, unsigned char *source)
{
    int x, y;

    for (y = 0; y < SCENE_WIDTH; y++)
        for (x = 0; x < SCENE_WIDTH; x++) {
            int pos = y * SCENE_WIDTH + x;
            int sum = source[pos];
            int count = 1;
            if (y >= 1) {
                sum += source[pos - SCENE_WIDTH];
                count++;
            }
            if (x >= 1) {
                sum += source[pos - 1];
                count++;
            }
            if (y < SCENE_WIDTH - 1) {
                sum += source[pos + SCENE_WIDTH];
                count++;
            }
            if (x < SCENE_WIDTH - 1) {
                sum += source[pos + 1];
                count++;
            }
            dest[pos] = (unsigned char)(sum / count);
        }
}

static void jigsaw_CutPicture(Surface *image, Anim **sets, int size)
{
    Surface *mask, *turnedMask, *turnedImage;
    int i;

    pieceMap = malloc(JIGSAW_MAP_SIZE);
    heightMap = malloc(JIGSAW_MAP_SIZE);
    blurMap = malloc(JIGSAW_MAP_SIZE);
    fillQueue = malloc(QUEUE_CAPACITY * sizeof(*fillQueue));
    nextQueue = malloc(QUEUE_CAPACITY * sizeof(*nextQueue));
    gridSize = size;
    do {
        memset(pieceMap, 0, JIGSAW_MAP_SIZE);
        memset(heightMap, JIGSAW_FLAT_HEIGHT, JIGSAW_MAP_SIZE);
        jigsaw_DrawEdges(pieceMap, heightMap, size, size, BOARD_SIZE, BOARD_SIZE, rand());
        jigsaw_FillPieces(pieceMap, gridSize, gridSize);
    } while (!jigsaw_CheckMap(pieceMap));
    for (i = 0; i < BLUR_PASSES; i++) {
        JIGSAW_Blur(blurMap, heightMap);
        JIGSAW_Blur(heightMap, blurMap);
    }
    mask = jigsaw_CreateMask(pieceMap);

    for (i = 0; i < ROTATIONS; i++) {
        Surface *shaded = DRAW_TransformSurface(image, 0);
        JIGSAW_ShadeSurface(shaded, heightMap, i);
        switch (i) {
        case 0:
            turnedMask = DRAW_TransformSurface(mask, 0);
            turnedImage = DRAW_TransformSurface(shaded, 0);
            break;
        case 1:
            turnedMask = DRAW_TransformSurface(mask, 1);
            turnedImage = DRAW_TransformSurface(shaded, 1);
            break;
        case 2:
            turnedMask = DRAW_TransformSurface(mask, 2);
            turnedImage = DRAW_TransformSurface(shaded, 2);
            break;
        case 3:
            turnedMask = DRAW_TransformSurface(mask, 3);
            turnedImage = DRAW_TransformSurface(shaded, 3);
            break;
        }
        jigsaw_CutPieces(sets[i], turnedMask, turnedImage);
        WINDRAW_DestroySurface(turnedMask);
        WINDRAW_DestroySurface(shaded);
        WINDRAW_DestroySurface(turnedImage);
    }
    WINDRAW_DestroySurface(mask);
    free(pieceMap);
    free(heightMap);
    free(blurMap);
    free(fillQueue);
    free(nextQueue);
}

static void jigsaw_DrawEdges(unsigned char *map, unsigned char *heights, int columns, int rows, int width, int height,
    int seed)
{
    Edges **grid;
    int i, j, k, sample;
    float horizontal[DIMENSIONS], vertical[DIMENSIONS];

    srand(seed);
    grid = calloc(rows + EDGE_PADDING, sizeof(*grid));
    for (i = 0; i < rows + EDGE_PADDING; i++)
        grid[i] = calloc(columns + EDGE_PADDING, sizeof(**grid));
    if ((int)((float)width / columns * 0.5f) < MIN_HALF_SIZE || (int)((float)height / rows * 0.5f) < MIN_HALF_SIZE)
        return;
    for (i = 0; i < columns + EDGE_PADDING; i++)
        for (j = 0; j < rows + EDGE_PADDING; j++) {
            grid[i][j].vertical[1][X] = grid[i][j].horizontal[1][X] = (float)EDGE_UNIT(1) * j;
            grid[i][j].vertical[1][Y] = grid[i][j].horizontal[1][Y] = (float)EDGE_UNIT(1) * i;
            grid[i][j].vertical[0][X] = grid[i][j].vertical[1][X];
            grid[i][j].vertical[0][Y] = grid[i][j].vertical[1][Y] - EDGE_LEAD;
            grid[i][j].horizontal[0][X] = grid[i][j].horizontal[1][X] - EDGE_LEAD;
            grid[i][j].horizontal[0][Y] = grid[i][j].horizontal[1][Y];
            jigsaw_RandomizeEdges(&grid[i][j]);
            if (i == 0)
                for (k = 0; k < EDGE_POINTS; k++)
                    grid[i][j].horizontal[k][Y] = 0;
            if (j == 0)
                for (k = 0; k < EDGE_POINTS; k++)
                    grid[i][j].vertical[k][X] = 0;
            if (i == gridSize)
                for (k = 0; k < EDGE_POINTS; k++)
                    grid[i][j].horizontal[k][Y] = BOARD_SIZE;
            if (j == gridSize)
                for (k = 0; k < EDGE_POINTS; k++)
                    grid[i][j].vertical[k][X] = BOARD_SIZE;
        }

    edgeColor = FIRST_COLOR;
    for (i = 0; i < columns + 1; i++)
        for (j = 0; j < rows + 1; j++) {
            for (k = 0; k < EDGE_POINTS - SPLINE_POINTS + 1; k++)
                for (sample = 0; sample < EDGE_SAMPLES; sample++) {
                    float t = (float)sample * INVERSE(EDGE_SAMPLES - 1);
                    int x, y;
                    if (i < columns + 1) {
                        jigsaw_Interpolate(horizontal, grid[i][j].horizontal[k], grid[i][j].horizontal[k + 1],
                            grid[i][j].horizontal[k + 2], grid[i][j].horizontal[k + 3], t, DIMENSIONS);
                        x = (int)horizontal[X];
                        y = (int)horizontal[Y];
                        if (x < 0)
                            x = 0;
                        if (y < 0)
                            y = 0;
                        if (x > SCENE_WIDTH - 1)
                            x = SCENE_WIDTH - 1;
                        if (y > SCENE_WIDTH - 1)
                            y = SCENE_WIDTH - 1;
                        map[y * SCENE_WIDTH + x] = (unsigned char)edgeColor;
                        heights[y * SCENE_WIDTH + x] = 0;
                        heights[y * SCENE_WIDTH + x + 1] = 0;
                    }
                    if (j < rows + 1) {
                        jigsaw_Interpolate(vertical, grid[i][j].vertical[k], grid[i][j].vertical[k + 1],
                            grid[i][j].vertical[k + 2], grid[i][j].vertical[k + 3], t, DIMENSIONS);
                        x = (int)vertical[X];
                        y = (int)vertical[Y];
                        if (x < 0)
                            x = 0;
                        if (y < 0)
                            y = 0;
                        if (x > SCENE_WIDTH - 1)
                            x = SCENE_WIDTH - 1;
                        if (y > SCENE_WIDTH - 1)
                            y = SCENE_WIDTH - 1;
                        map[y * SCENE_WIDTH + x] = (unsigned char)edgeColor;
                        heights[y * SCENE_WIDTH + x] = 0;
                        heights[(y + 1) * SCENE_WIDTH + x] = 0;
                    }
                }
            if (j != gridSize - 1)
                edgeColor++;
            if (i == gridSize - 1 && j == gridSize)
                edgeColor -= gridSize;
        }
    for (i = 0; i < rows + EDGE_PADDING; i++)
        free(grid[i]);
    free(grid);
}

static void jigsaw_Interpolate(float *dest, float *a, float *b, float *c, float *d, float t, int dimensions)
{
    Unrounded square = t * t, cube = square * t;
    float start = 2 * cube - 3 * square + 1;
    float end = 3 * square - 2 * cube;
    float slopeStart = cube - 2 * square + t;
    float slopeEnd = cube - square;
    float first[MAX_DIMENSIONS], last[MAX_DIMENSIONS];
    int i;

    if (dimensions > MAX_DIMENSIONS)
        return;
    for (i = 0; i < dimensions; i++) {
        first[i] = (b[i] - a[i]) * EDGE_TENSION;
        last[i] = (d[i] - c[i]) * EDGE_TENSION;
    }
    for (i = 0; i < dimensions; i++)
        dest[i] = slopeStart * first[i] + slopeEnd * last[i] + start * b[i] + end * c[i];
}

static void jigsaw_RandomizeEdges(Edges *edges)
{
    switch (rand() % 2) {
    case 0:
        jigsaw_VerticalEdge(edges, 0);
        break;
    case 1:
        jigsaw_VerticalEdge(edges, 1);
        break;
    }
    switch (rand() % 2) {
    case 0:
        jigsaw_HorizontalEdge(edges, 0);
        break;
    case 1:
        jigsaw_HorizontalEdge(edges, 1);
        break;
    }
}

static void jigsaw_HorizontalEdge(Edges *edges, int flip)
{
    int sign = flip ? -1 : 1;
    float (*points)[DIMENSIONS] = edges->horizontal;

    points[2][X] = (float)(rand() % EDGE_UNIT(7)) + 2 * EDGE_UNIT(7) + points[1][X];
    points[2][Y] = (rand() % EDGE_UNIT(8)) * sign + points[1][Y];
    points[3][X] = (float)(rand() % EDGE_UNIT(8)) + EDGE_UNIT(4) + points[1][X];
    points[3][Y] = points[1][Y] - EDGE_UNIT(5) * sign;
    points[4][X] = EDGE_UNIT(2) + points[1][X];
    points[4][Y] = (rand() % EDGE_UNIT(12)) * sign + (points[1][Y] - EDGE_UNIT(3) * sign);
    points[5][X] = points[1][X] + 3 * EDGE_UNIT(4) - rand() % EDGE_UNIT(8);
    points[5][Y] = points[1][Y] - EDGE_UNIT(5) * sign;
    points[6][X] = points[1][X] + 5 * EDGE_UNIT(7) - rand() % EDGE_UNIT(7);
    points[6][Y] = (rand() % EDGE_UNIT(8)) * sign + points[1][Y];
    points[7][X] = EDGE_UNIT(1) + points[1][X];
    points[7][Y] = points[1][Y];
    points[8][X] = 2 * EDGE_UNIT(1) + points[1][X];
    points[8][Y] = points[1][Y];
}

static void jigsaw_VerticalEdge(Edges *edges, int flip)
{
    int sign = flip ? -1 : 1;
    float (*points)[DIMENSIONS] = edges->vertical;

    points[2][Y] = (float)(rand() % EDGE_UNIT(7)) + 2 * EDGE_UNIT(7) + points[1][Y];
    points[2][X] = (rand() % EDGE_UNIT(8)) * sign + points[1][X];
    points[3][Y] = (float)(rand() % EDGE_UNIT(8)) + EDGE_UNIT(4) + points[1][Y];
    points[3][X] = points[1][X] - EDGE_UNIT(5) * sign;
    points[4][Y] = EDGE_UNIT(2) + points[1][Y];
    points[4][X] = (rand() % EDGE_UNIT(12)) * sign + (points[1][X] - EDGE_UNIT(3) * sign);
    points[5][Y] = points[1][Y] + 3 * EDGE_UNIT(4) - rand() % EDGE_UNIT(8);
    points[5][X] = points[1][X] - EDGE_UNIT(5) * sign;
    points[6][Y] = (float)(rand() % EDGE_UNIT(7)) + 5 * EDGE_UNIT(7) + points[1][Y];
    points[6][X] = (rand() % EDGE_UNIT(8)) * sign + points[1][X];
    points[7][Y] = EDGE_UNIT(1) + points[1][Y];
    points[7][X] = points[1][X];
    points[8][Y] = 2 * EDGE_UNIT(1) + points[1][Y];
    points[8][X] = points[1][X];
}

static void jigsaw_FillPieces(unsigned char *map, int columns, int rows)
{
    int x, y, color = FIRST_COLOR;

    for (y = 0; y < rows; y++)
        for (x = 0; x < columns; x++) {
            jigsaw_FloodFill(map, EDGE_UNIT(1) * x + EDGE_UNIT(2), EDGE_UNIT(1) * y + EDGE_UNIT(2), color);
            color++;
        }
}

static void jigsaw_FloodFill(unsigned char *map, int x, int y, int color)
{
    FillPoint *queue = fillQueue, *next = nextQueue;
    int count;

    if (!jigsaw_FillPixel(map, queue, x, y, color))
        return;
    count = 1;
    do {
        FillPoint *swap;
        int i, n = 0;
        for (i = 0; i < count; i++) {
            if (jigsaw_FillPixel(map, &next[n], queue[i].x - 1, queue[i].y, color))
                n++;
            if (jigsaw_FillPixel(map, &next[n], queue[i].x + 1, queue[i].y, color))
                n++;
            if (jigsaw_FillPixel(map, &next[n], queue[i].x, queue[i].y - 1, color))
                n++;
            if (jigsaw_FillPixel(map, &next[n], queue[i].x, queue[i].y + 1, color))
                n++;
        }
        swap = queue;
        queue = next;
        next = swap;
        count = n;
    } while (count);
}

static int jigsaw_FillPixel(unsigned char *map, FillPoint *point, int x, int y, int color)
{
    if (x >= BOARD_SIZE || x < 0 || y >= BOARD_SIZE || y < 0 || map[y * SCENE_WIDTH + x])
        return 0;
    map[y * SCENE_WIDTH + x] = (unsigned char)color;
    point->x = (short)x;
    point->y = (short)y;
    return 1;
}

static int jigsaw_CheckMap(unsigned char *map)
{
    int x, y;

    for (y = 0; y < BOARD_SIZE; y++)
        for (x = 0; x < BOARD_SIZE; x++) {
            if (!map[y * SCENE_WIDTH + x]) {
                if (!map[y * SCENE_WIDTH + x + 1] || !map[y * SCENE_WIDTH + x - 1] || !map[(y + 1) * SCENE_WIDTH + x]
                    || !map[(y - 2) * SCENE_WIDTH + x])
                    return 0;
                map[y * SCENE_WIDTH + x] = map[y * SCENE_WIDTH + x + 1];
            }
        }
    return 1;
}

static Surface *jigsaw_CreateMask(unsigned char *map)
{
    Surface *surface = DRAW_CreateSurface(BOARD_SIZE, BOARD_SIZE);
    SurfaceDesc desc;
    unsigned short *pixels;
    int x, y;

    WINDRAW_FillRect(surface, NULL, WINDRAW_GetCompatibleColor(surface, TRANSPARENT_GREEN));
    WINDRAW_SetColorKey(surface, WINDRAW_GetPixel(surface, 0, 0));
    DRAW_LockSurface(surface, &desc);
    pixels = desc.pixels;
    for (y = 0; y < BOARD_SIZE; y++)
        for (x = 0; x < BOARD_SIZE; x++)
            pixels[y * (desc.pitch / (int)sizeof(*pixels)) + x] = map[y * SCENE_WIDTH + x];
    WINDRAW_UnlockSurface(surface);
    return surface;
}

static void jigsaw_CutPieces(Anim *set, Surface *mask, Surface *image)
{
    SurfaceDesc maskDesc, imageDesc, desc;
    unsigned short *colors, *source, *dest;
    int i, x, y;

    DRAW_LockSurface(mask, &maskDesc);
    colors = maskDesc.pixels;
    DRAW_LockSurface(image, &imageDesc);
    source = imageDesc.pixels;
    for (i = 0; i < gridSize * gridSize; i++) {
        int left, top, right, bottom = -1;
        for (y = 0; y < BOARD_SIZE; y++)
            for (x = 0; x < BOARD_SIZE; x++) {
                if (colors[y * maskDesc.pitch / (int)sizeof(*colors) + x] == i + FIRST_COLOR) {
                    if (bottom == -1) {
                        top = y;
                        left = x;
                        right = x + 1;
                        bottom = y + 1;
                    }
                    if (left > x)
                        left = x;
                    if (right < x + 1)
                        right = x + 1;
                    if (bottom < y + 1)
                        bottom = y + 1;
                }
            }
        set[i].surface = DRAW_CreateSurface(right - left, bottom - top);
        set[i].defaultX = left;
        set[i].defaultY = top;
        WINDRAW_FillRect(set[i].surface, NULL, WINDRAW_GetCompatibleColor(set[i].surface, TRANSPARENT_GREEN));
        WINDRAW_SetColorKey(set[i].surface, WINDRAW_GetPixel(set[i].surface, 0, 0));
        transparentColor = WINDRAW_GetCompatibleColor(set[i].surface, TRANSPARENT_GREEN);
        DRAW_LockSurface(set[i].surface, &desc);
        dest = desc.pixels;
        for (y = 0; y < desc.height; y++) {
            int sy = top + y;
            for (x = 0; x < desc.width; x++) {
                int sx = left + x;
                if (sx < BOARD_SIZE && sy < BOARD_SIZE) {
                    if (colors[sy * maskDesc.pitch / (int)sizeof(*colors) + sx] == i + FIRST_COLOR)
                        dest[y * desc.pitch / (int)sizeof(*dest) + x] =
                            source[sy * imageDesc.pitch / (int)sizeof(*source) + sx];
                    else
                        dest[y * desc.pitch / (int)sizeof(*dest) + x] = (unsigned short)transparentColor;
                } else
                    dest[y * desc.pitch / (int)sizeof(*dest) + x] = (unsigned short)transparentColor;
            }
        }
        dest[0] = (unsigned short)transparentColor;
        WINDRAW_UnlockSurface(set[i].surface);
    }
    WINDRAW_UnlockSurface(mask);
    WINDRAW_UnlockSurface(image);
}
