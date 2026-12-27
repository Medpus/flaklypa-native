#include "activities/puzzle.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "activities/mahjong.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/music.h"
#include "engine/player.h"
#include "gui/button.h"
#include "gui/label.h"
#include "racing/racemenu.h"
#include "engine/debug.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/macros.h"
#include "engine/types.h"
#include "engine/windraw.h"

#define COLUMNS 9
#define ROWS 8
#define SLOTS (COLUMNS * ROWS)
#define SLOT_SPREAD 0.99f
#define LERP(from, to, t) (((to) - (from)) * (t) + (from))
#define SLOT_HEIGHT 17.5f
#define TRACK_OFFSET 5.0f
#define FAR_AWAY 1e30f
#define CAMERA_X -0.369f
#define CAMERA_Y -208.731f
#define CAMERA_Z 422.08f
#define TARGET_X 0.085f
#define TARGET_Y 44.618f
#define TARGET_Z 24.401f
#define HALF_FIELD_OF_VIEW ((float)(69.0f * 3.14159265f / 180.0f))
#define ATOM_SIZE 64
#define ATOM_ANGLE 138.0f
#define ATOM_OBJECTS 2
#define ATOM_FACES 150
#define ATOM_Z 100
#define ATOM_SCALE 0.8f
#define INNER_SCALE 0.4f
#define ATOM_RAINBOW 8
#define ATOM_GOLD 9
#define ATOM_SILVER 10
#define NO_ATOM ((Atom *)(intptr_t)(int)0xdeadbeef)
#define NOT_A_SLOT ((int)0xdeadbeef)
#define NO_COLOR -1
#define ANY_COLOR -2
#define HALF_COLOR(color) (((color) >> 1) & 0x7bef)
#define APPEAR_TIME 75.0f
#define HARDEN_TIME 100.0f
#define REMOVE_DURATION 100
#define GAME_OVER_SLOTS 4
#define GAME_OVER_DELAY 120.0f
#define SPECIAL_FIRST 35
#define SPECIAL_END 50
#define LEVELS 8
#define SCORE_FACTOR 7
#define BOTTLE_FRAMES 101.0f
#define LEVEL_GOAL(level) levelGoals[MIN(level, LEVELS - 1)]
#define BOTTLE_LEFT 688
#define BOTTLE_TOP 94
#define BOTTLE_Z 100
#define MASK_WIDTH 200
#define MASK_HEIGHT 150
#define OVERLAY_LEFT 170
#define OVERLAY_TOP 172
#define OVERLAY_WIDTH 460
#define OVERLAY_HEIGHT 320
#define OVERLAY_Z 98
#define TRACK_KEYS 100
#define TRACK_STEP 10.0f
#define LID_LEFT 75
#define LID_RIGHT 727
#define LID_TOP 155
#define LID_BOTTOM 550
#define LID_Z 120
#define SOUND_FADE_TIME 100.0f
#define TEXT_SIZE 64

enum {
    BUTTON_EXIT = 1,
    BUTTON_HELP
};

#define SWAP(a, b) ((a) ^= (b), (b) ^= (a), (a) ^= (b))
#define EXPAND_565(color) (((((((color) & 0xf800) << 3 | ((color) & 0x7e0)) << 2) | ((color) & 0x1f)) << 3) | 0x30103)
#define TO_555(color) ((((color) >> 1) & 0x7fe0) | ((color) & 0x1f))

#define GREEN_555 0x3e0
#define GREEN_565 0x7e0

#define LAYOUT_LAYERS 10
#define LAYOUT_ROWS 8
#define TYPE_COUNT 7
#define COPIES 4
#define ENVMAP_SLOTS 40
#define CELL 32.0f
#define HALF_CELL 16.0f
#define REMOVE_TIME 50
#define REMOVE_SPEED 0.02f
#define BLINK_TIME 25.0f
#define BLINK_COUNT 7
#define CAMERA_NEAR 10000.0f
#define CAMERA_FAR 375.0f

/* the layers of a layout that hold something other than the cell grid */
enum {
    LAYER_TOP = 4,
    LAYER_RIGHT,
    LAYER_LEFT,
    LAYER_LAST
};

typedef struct {
    unsigned char used;
    unsigned char column;
    unsigned char count;
    unsigned char unused;
} LayoutRow;

typedef struct {
    unsigned char layers;
    LayoutRow rows[LAYOUT_LAYERS][LAYOUT_ROWS];
} Layout;

typedef struct {
    float x;
    float y;
    float z;
    int column;
    int row;
    int layer;
} Place;

typedef struct {
    int unused[16];
    int count;
    Tile *left;
} Placement;

typedef struct {
    short red;
    short green;
    short blue;
    short color;
} AtomColor;

typedef struct Atom {
    Scene3d *scene;
    Material *material;
    Object3d *mesh;
    Object3d *innerMesh;
    Material *innerMaterial;
    unsigned short *buffer;
    short slot;
    Vector3 spin;
    int appearing;
    float appearTime;
    int hardening;
    float hardenTime;
    int removing;
    float removeTime;
    int selected;
    int dirty;
    int selectTime;
    Anim anim;
    unsigned char type;
    struct Atom *next;
    struct Atom *previous;
    float colorTime;
} Atom;

typedef struct {
    short x;
    short y;
} Cell;

typedef struct {
    Atom *slots[SLOTS];
    Cell cells[SLOTS];
    int unused[11];
    Atom *atoms;
    unsigned char level;
    int madeRainbow;
    int madeGold;
    int madeSilver;
    int score;
    unsigned int created;
} AtomGame;

typedef struct {
    int x;
    int y;
    int width;
    int height;
} Area;

static int puzzle_Abs(int value);
static void puzzle_BuildPositions(const Layout *layout);
static void puzzle_Shuffle(void);
static Tile *puzzle_AddTile(Board *board, int type, int variant, int index);
static void puzzle_InitPath(Tile *tile);
static void puzzle_PlaceTile(Board *board, Tile *tile, int index);
static Tile *puzzle_FindTile(Board *board, int x, int y, int layer);
static int puzzle_IsOccupied(Board *board, int x, int y, int layer);
static void puzzle_ShowSides(Tile *tile);
static Material *puzzle_CreateTileMaterial(char *name, char *envName);
static void puzzle_UpdateTiles(Board *board);

static void puzzle_Project(Vector3 *point, Vector3 *screen);
static void puzzle_PlaceAtom(AtomGame *game, Atom *atom, short slot);
static void puzzle_Appear(Atom *atom, float delta);
static void puzzle_Harden(Atom *atom, float delta);
static void puzzle_Vanish(Atom *atom, float delta);
static void puzzle_UpdateRainbow(Atom *atom, float delta);
static int puzzle_RemoveMatches(AtomGame *game);
static int puzzle_IsOneColor(AtomGame *game, int x, int y, int width, int height);
static int puzzle_GetType(AtomGame *game, int x, int y);
static int puzzle_IsWild(int type);
static int puzzle_GrowArea(Area *area, AtomGame *game, int width, int height);
static int puzzle_AreaSize(Area *area);
static void puzzle_Recolor(AtomGame *game, unsigned char type);
static void puzzle_RemoveSomeAtoms(AtomGame *game);
static int puzzle_IsStuck(AtomGame *game, Atom *atom);
static int puzzle_IsFree(AtomGame *game, short slot);
static int puzzle_IsMovable(Atom *atom);
static void puzzle_FreeSearch(void);
static void puzzle_InitSearch(int width, int height);
static int puzzle_IsOpen(int x, int y);
static int puzzle_Visit(int x, int y, int fromX, int fromY);
static int puzzle_IsVisited(int x, int y);
static void puzzle_SpawnTurn(int appear);
static int puzzle_HandleEvent(Event *event);
static void puzzle_Begin(intptr_t data);
static void puzzle_FillMask(int x, int y);
static void puzzle_End(void);
static void puzzle_MouseMove(int hotspot, int x, int y);
static void puzzle_MouseDown(int hotspot, int x, int y);
static void puzzle_FadeSoundIn(void);
static void puzzle_FadeSoundOut(void);
static void puzzle_Move(AtomGame *board, Atom *atom, short slot, int replace);
static void puzzle_AddScore(AtomGame *board, unsigned int atoms);
static void puzzle_Tick(void);
static void puzzle_UpdateSound(float delta);
static void puzzle_AnimFinished(Anim *anim);
static void puzzle_NewGame(void);
static void puzzle_ButtonClick(int hotspot, int x, int y);

static const Rect scoreRect = {266, 43, 380, 78};
static const Rect levelRect = {418, 43, 533, 78};

static char *circleNames[9] = {"A1", "A2", "A3", "A4", "A5", "A6", "A7", "A8", "A9"};
static char *bambooNames[9] = {"B1", "B2", "B3", "B4", "B5", "B6", "B7", "B8", "B9"};
static char *characterNames[9] = {"C1", "C2", "C3", "C4", "C5", "C6", "C7", "C8", "C9"};
static char *windNames[4] = {"E1", "E2", "E3", "E4"};
static char *dragonNames[3] = {"D1", "D2", "D3"};
static char *seasonNames[4] = {"SUM", "AUT", "WIN", "SPR"};
static char *flowerNames[4] = {"MUM", "PLUM", "BAM", "ORC"};
static unsigned char typeCounts[TYPE_COUNT] = {9, 9, 9, 4, 3, 4, 4};
static const Layout layouts[3] = {
    {9,
        {{{1, 2, 12}, {1, 4, 8}, {1, 3, 10}, {1, 2, 12}, {1, 2, 12}, {1, 3, 10}, {1, 4, 8}, {1, 2, 12}},
            {{0}, {1, 5, 6}, {1, 5, 6}, {1, 5, 6}, {1, 5, 6}, {1, 5, 6}, {1, 5, 6}},
            {{0}, {0}, {1, 6, 4}, {1, 6, 4}, {1, 6, 4}, {1, 6, 4}}, {{0}, {0}, {0}, {1, 7, 2}, {1, 7, 2}},
            {{0}, {0}, {0}, {1, 7, 1}}, {{0}, {0}, {0}, {1, 1, 1}}, {{0}, {0}, {0}, {1, 14, 1}},
            {{0}, {0}, {0}, {1, 15, 1}}}},
    {4,
        {{{1, 5, 6}, {1, 2, 12}, {1, 1, 14}, {1, 1, 14}, {1, 1, 14}, {1, 1, 14}, {1, 2, 12}, {1, 5, 6}},
            {{0}, {0}, {1, 5, 6}, {1, 2, 12}, {1, 2, 12}, {1, 5, 6}}, {{0}, {0}, {0}, {1, 7, 2}, {1, 7, 2}},
            {{0}, {0}, {0}, {1, 7, 2}, {1, 7, 2}}}},
    {1, {{{0}, {1, 2, 12}, {1, 2, 12}, {1, 2, 12}, {1, 2, 12}, {1, 2, 12}, {1, 2, 12}}}}};

static Vector3 layoutSlots[SLOTS] = {{-0.4197f, -9.6065f, 43.4394f}, {-60.4197f, 70.3935f, 43.4394f},
    {-40.4197f, 70.3935f, 43.4394f}, {-20.4197f, 70.3935f, 43.4394f}, {-0.4197f, 70.3935f, 43.4394f},
    {19.5803f, 70.3935f, 43.4394f}, {39.5803f, 70.3935f, 43.4394f}, {59.5803f, 70.3935f, 43.4394f},
    {79.5803f, 70.3935f, 43.4394f}, {-0.4197f, 50.3935f, 43.4394f}, {-60.4197f, 50.3935f, 43.4394f},
    {-40.4197f, 50.3935f, 43.4394f}, {-20.4197f, 50.3935f, 43.4394f}, {-80.4197f, 50.3935f, 43.4394f},
    {19.5803f, 50.3935f, 43.4394f}, {39.5803f, 50.3935f, 43.4394f}, {59.5803f, 50.3935f, 43.4394f},
    {79.5803f, 50.3935f, 43.4394f}, {-0.4197f, 30.3935f, 43.4394f}, {-60.4197f, 30.3935f, 43.4394f},
    {-40.4197f, 30.3935f, 43.4394f}, {-20.4197f, 30.3935f, 43.4394f}, {-80.4197f, 30.3935f, 43.4394f},
    {19.5803f, 30.3935f, 43.4394f}, {39.5803f, 30.3935f, 43.4394f}, {59.5803f, 30.3935f, 43.4394f},
    {79.5803f, 30.3935f, 43.4394f}, {-0.4197f, 10.3935f, 43.4394f}, {-60.4197f, 10.3935f, 43.4394f},
    {-40.4197f, 10.3935f, 43.4394f}, {-20.4197f, 10.3935f, 43.4394f}, {-80.4197f, 10.3935f, 43.4394f},
    {19.5803f, 10.3935f, 43.4394f}, {39.5803f, 10.3935f, 43.4394f}, {59.5803f, 10.3935f, 43.4394f},
    {79.5803f, 10.3935f, 43.4394f}, {-80.4197f, 70.3935f, 43.4394f}, {-60.4197f, -9.6065f, 43.4394f},
    {-40.4197f, -9.6065f, 43.4394f}, {-20.4197f, -9.6065f, 43.4394f}, {-80.4197f, -9.6065f, 43.4394f},
    {19.5803f, -9.6065f, 43.4394f}, {39.5803f, -9.6065f, 43.4394f}, {59.5803f, -9.6065f, 43.4394f},
    {79.5803f, -9.6065f, 43.4394f}, {-0.4197f, -29.6065f, 43.4394f}, {-60.4197f, -29.6065f, 43.4394f},
    {-40.4197f, -29.6065f, 43.4394f}, {-20.4197f, -29.6065f, 43.4394f}, {-80.4197f, -29.6065f, 43.4394f},
    {19.5803f, -29.6065f, 43.4394f}, {39.5803f, -29.6065f, 43.4394f}, {59.5803f, -29.6065f, 43.4394f},
    {79.5803f, -29.6065f, 43.4394f}, {-0.4197f, -49.6065f, 43.4394f}, {-60.4197f, -49.6065f, 43.4394f},
    {-40.4197f, -49.6065f, 43.4394f}, {-20.4197f, -49.6065f, 43.4394f}, {-80.4197f, -49.6065f, 43.4394f},
    {19.5803f, -49.6065f, 43.4394f}, {39.5803f, -49.6065f, 43.4394f}, {59.5803f, -49.6065f, 43.4394f},
    {79.5803f, -49.6065f, 43.4394f}, {-0.4197f, -69.6065f, 43.4394f}, {-60.4197f, -69.6065f, 43.4394f},
    {-40.4197f, -69.6065f, 43.4394f}, {-20.4197f, -69.6065f, 43.4394f}, {-80.4197f, -69.6065f, 43.4394f},
    {19.5803f, -69.6065f, 43.4394f}, {39.5803f, -69.6065f, 43.4394f}, {59.5803f, -69.6065f, 43.4394f},
    {79.5803f, -69.6065f, 43.4394f}};
static AtomColor atomColors[11] = {{227, 215, 80}, {255, 0, 72}, {238, 72, 217}, {91, 39, 156}, {2, 107, 205},
    {134, 181, 21}, {0, 225, 127}, {225, 242, 255}, {0, 128, 128}, {128, 128}, {128, 128, 128}};
static float rainbowStops[8] = {0.0f, 1e+02f, 2e+02f, 3e+02f, 4e+02f, 5e+02f, 6e+02f, 7e+02f};
/* indexed by the level from 1, so the last level reads what follows the goals in the original */
static int levelGoals[LEVELS] = {45, 55, 75, 80, 100, 150, 150, 150};

static Anim rotate = {"rotate", 1, 0, 0, 1};
static Anim group = {"group", 1};
static Anim drop1 = {"drop1", 1};
static Anim drop2 = {"drop2", 1};
static Anim pickup = {"pickup", 1};
static Anim bottle = {"bottle", 1, 1, 1};
static Anim lid = {"lid", 1, 1, 1};
static Anim lid2 = {"lid2", 1, 1, 1};

Scene PUZZLE_scene = {SCENE_ACTIVITY, "puzzle", "intent", "puzzle:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    puzzle_HandleEvent, 0};

static Vector3 slotPositions[SLOTS];
static int slotsSorted;
static Point *searchNext;
static Point *searchList;
static Atom **searchSlots;
static int searchWidth;
static int searchHeight;
static int goalX;
static int goalY;
static int listCount;
static int nextCount;
static Point *visited;
static int searchReady;
static Anim overlay;
static AtomGame *game;
static Anim levelLabel;
static Font textFont;
static Font buttonFont;
static Anim scoreLabel;
static Anim *unused;
static int finalScore;
static Texture3d *mask;
static int soundFading;
static int lidMoving;
static int lidOpen;
static int removeDuration;
static int soundFadingOut;
static float progress;
static Spline *spline;
static int gameOver;
static Atom *selectedAtom;
static int maskWidth;
static Point *foundPath;
static short maskValue;
static unsigned int nextSpecial;
static short *maskPixels;
static int lost;
static float soundTime;
static Stopwatch stopwatch;
static float gameOverTime;

static Tile *rightTiles[2];
static Placement placement;
static Tile *otherLeft;
static unsigned char order[PUZZLE_TILE_COUNT];
static Tile *topTile;
static Texture3d **envMaps;
static unsigned char placedCount;
static Tile *rightTile;
static float removeSpeed;
static int removeTime;
static float cameraTime;
static Tile *leftTile;
static Place places[PUZZLE_TILE_COUNT];

Board *PUZZLE_CreateBoard(unsigned char layout, Anim *anim)
{
    Board *board;
    SurfaceDesc desc;
    const Layout *data;
    unsigned char *row;
    Tile *tile;
    int i;
    int j;
    int copy;
    int x;
    int y;

    memset(&placement, 0, sizeof(placement));
    placedCount = 0;
    removeTime = REMOVE_TIME;
    removeSpeed = REMOVE_SPEED;
    data = &layouts[layout];
    board = malloc(sizeof(*board));
    memset(board, 0, sizeof(*board));
    DRAW_LockSurface(anim->surface, &desc);
    if (desc.greenMask == GREEN_555) {
        board->buffer = malloc(PUZZLE_BOARD_WIDTH * PUZZLE_BOARD_HEIGHT * sizeof(*board->buffer));
    }
    board->background = malloc(PUZZLE_BOARD_WIDTH * PUZZLE_BOARD_HEIGHT * sizeof(*board->background));
    board->scene = PUZZLE3D_Create(PUZZLE_BOARD_WIDTH, PUZZLE_BOARD_HEIGHT, 100.0f, 200, 5000);
    row = desc.pixels;
    for (y = 0; y < PUZZLE_BOARD_HEIGHT; y++) {
        for (x = 0; x < PUZZLE_BOARD_WIDTH; x++) {
            short color = ((short *)row)[x];

            switch (desc.greenMask) {
            case GREEN_555:
                board->background[y * PUZZLE_BOARD_WIDTH + x] = PUZZLE_Rgb((unsigned char)(color >> 10) << 3,
                    (unsigned char)(color >> 5) << 3, (unsigned char)color << 3);
                break;
            case GREEN_565:
                board->background[y * PUZZLE_BOARD_WIDTH + x] = color;
                break;
            }
        }
        row += desc.pitch;
    }
    WINDRAW_UnlockSurface(anim->surface);
    puzzle_BuildPositions(data);
    puzzle_Shuffle();
    placement.count = 0;
    for (copy = 0; copy < COPIES; copy++) {
        for (i = 0; i < 5; i++) {
            for (j = 0; j < typeCounts[i]; j++) {
                puzzle_AddTile(board, i, j, placement.count++);
            }
        }
    }
    for (j = 0; j < typeCounts[5]; j++) {
        puzzle_AddTile(board, 5, j, placement.count++);
    }
    for (j = 0; j < typeCounts[6]; j++) {
        puzzle_AddTile(board, 6, j, placement.count++);
    }
    board->remaining = placedCount;
    for (i = 0; i < PUZZLE_TILE_COUNT; i++) {
        tile = &board->tiles[i];
        if (tile->layer == LAYER_TOP) {
            topTile = tile;
        }
        if (tile->layer == LAYER_RIGHT) {
            rightTile = tile;
            rightTiles[0] = puzzle_FindTile(board, rightTile->x + 1, rightTile->y, 0);
            rightTiles[1] = puzzle_FindTile(board, rightTile->x + 1, rightTile->y + 1, 0);
            rightTile->layer = 0;
        }
        if (tile->layer == LAYER_LEFT) {
            leftTile = tile;
            placement.left = puzzle_FindTile(board, leftTile->x - 1, leftTile->y, 0);
            otherLeft = puzzle_FindTile(board, leftTile->x - 1, leftTile->y + 1, 0);
            leftTile->layer = 0;
        }
        if (tile->layer == LAYER_LAST) {
            tile->layer = 0;
        }
    }
    memset(board->undo, 0, sizeof(board->undo));
    board->undoCount = 0;
    puzzle_UpdateTiles(board);
    cameraTime = 0.0f;
    return board;
}

static void puzzle_BuildPositions(const Layout *layout)
{
    Place *place;
    const LayoutRow *entry;
    int layer;
    int row;
    int column;
    int i;
    unsigned char first;
    unsigned char count;
    float y;

    placement.count = 0;
    for (layer = 0; layer < layout->layers; layer++) {
        for (row = 0; row < LAYOUT_ROWS; row++) {
            entry = &layout->rows[layer][row];
            if (entry->used) {
                first = entry->column;
                count = entry->count;
                y = (row - 4.0f) * CELL;
                place = &places[placement.count];
                placement.count += count;
                for (i = 0, column = first; i < count; i++) {
                    place->x = (column - 8.0f) * CELL;
                    place->y = y;
                    place->z = -layer * CELL;
                    place->column = column;
                    place->row = row;
                    place->layer = layer;
                    if (layer == LAYER_TOP) {
                        place->x += HALF_CELL;
                        place->y += HALF_CELL;
                        place->z -= 8.0f;
                    } else if (layer > LAYER_TOP) {
                        place->z = 0.0f;
                        place->y += HALF_CELL;
                    }
                    place++;
                    column++;
                }
            }
        }
    }
}

static void puzzle_Shuffle(void)
{
    int i;
    int j;
    int swapped;

    for (i = 0; i < PUZZLE_TILE_COUNT; i++) {
        order[i] = i;
    }
    for (i = 0; i < PUZZLE_TILE_COUNT; i++) {
        j = EVENT_Random(PUZZLE_TILE_COUNT);
        swapped = order[j];
        order[j] = order[i];
        order[i] = swapped;
    }
}

static Tile *puzzle_AddTile(Board *board, int type, int variant, int index)
{
    Tile *tile = &board->tiles[board->tileCount++];
    Texture3d *texture;
    float factor;
    int brightness;
    unsigned char sideRed;
    unsigned char sideGreen;
    unsigned char sideBlue;
    int i;

    memset(tile, 0, sizeof(*tile));
    tile->present = 1;
    switch (type) {
    case 0:
        tile->front = puzzle_CreateTileMaterial(circleNames[variant], "illum");
        break;
    case 1:
        tile->front = puzzle_CreateTileMaterial(bambooNames[variant], "illum");
        break;
    case 2:
        tile->front = puzzle_CreateTileMaterial(characterNames[variant], "illum");
        break;
    case 3:
        tile->front = puzzle_CreateTileMaterial(windNames[variant], "illum");
        break;
    case 4:
        tile->front = puzzle_CreateTileMaterial(dragonNames[variant], "illum");
        break;
    case 5:
        tile->front = puzzle_CreateTileMaterial(seasonNames[variant], "illum");
        break;
    case 6:
        tile->front = puzzle_CreateTileMaterial(flowerNames[variant], "illum");
        break;
    default:
        DEBUG_Error("typeIndex [ %d ]invalid!", type);
        tile->front = NULL;
        break;
    }
    tile->sides = PUZZLE3D_CreateMaterial(PUZZLE3D_FLAT);
    tile->sides->sides[0].diffuse = 0.0f;
    tile->sides->sides[0].specular = 0.0f;
    /* one at a time, in the order the original draws them */
    sideBlue = EVENT_RandomRange(0x68, 0x98);
    sideGreen = EVENT_RandomRange(0x68, 0x98);
    sideRed = EVENT_RandomRange(0x68, 0x98);
    tile->sides->sides[0].color = PUZZLE_Rgb(sideRed, sideGreen, sideBlue);
    puzzle_PlaceTile(board, tile, index);
    brightness = tile->layer > 4 ? 100 : (5 - tile->layer) * 20;
    PUZZLE_Rgb(brightness, brightness, brightness);
    factor = 1.0f - brightness * 0.01f + 0.6f;
    texture = tile->front->sides[0].texture;
    for (i = 0; i < texture->width * texture->height; i++) {
        short pixel = texture->pixels[i];
        /* the original rounds these to floats before it cuts them off, but not blue */
        float red = (short)((pixel >> 8) & 0xf8) * factor;
        float green = (short)((pixel >> 3) & 0xfc) * factor;
        Unrounded blue = (Unrounded)((pixel & 0x1f) << 3) * factor;

        if (red > 255.0f) {
            red = 255.0f;
        }
        if (green > 255.0f) {
            green = 255.0f;
        }
        if (blue > 255.0f) {
            blue = 255.0f;
        }
        tile->front->sides[0].texture->pixels[i] = PUZZLE_Rgb((int)red, (int)green, (int)blue);
        texture = tile->front->sides[0].texture;
    }
    tile->type = type;
    tile->variant = variant;
    board->list[board->listCount] = tile;
    board->listCount++;
    placedCount++;
    puzzle_InitPath(tile);
    return tile;
}

static void puzzle_InitPath(Tile *tile)
{
    Vector3 direction;
    Unrounded length;

    tile->removing = 0;
    tile->path[0].x = tile->box->position.x;
    tile->path[0].y = tile->box->position.y;
    direction.x = tile->path[0].x - 400.0f;
    direction.y = tile->path[0].y - 300.0f;
    if (MAHJONG_Length(&direction.x) < 400.0f) {
        do {
            direction.x *= 1.25f;
            direction.y *= 1.25f;
            length = MAHJONG_Length(&direction.x);
        } while (length > 0.001 && length < 400.0f);
    }
    tile->path[3].x = direction.x + 400.0f;
    tile->path[3].y = direction.y + 300.0f;
    tile->path[1].x =
        EVENT_RandomRange(0x80, 0x380) * (tile->path[3].y - tile->path[0].x) * (1.0f / 1024.0f) + tile->path[0].x;
    tile->path[1].y =
        EVENT_RandomRange(0x80, 0x380) * (tile->path[3].x - tile->path[0].y) * (1.0f / 1024.0f) + tile->path[0].y;
    tile->path[2].x =
        EVENT_RandomRange(0x80, 0x380) * (tile->path[3].y - tile->path[0].x) * (1.0f / 1024.0f) + tile->path[0].x;
    tile->path[2].y =
        EVENT_RandomRange(0x80, 0x380) * (tile->path[3].x - tile->path[0].y) * (1.0f / 1024.0f) + tile->path[0].y;
    tile->spin.x = EVENT_Random(360) - 180.0f;
    tile->spin.y = EVENT_Random(360) - 180.0f;
    tile->spin.z = EVENT_Random(360) - 180.0f;
}

static void puzzle_PlaceTile(Board *board, Tile *tile, int index)
{
    tile->x = places[order[index]].column;
    tile->y = places[order[index]].row;
    tile->layer = places[order[index]].layer;
    tile->position.x = places[order[index]].x + HALF_CELL;
    tile->position.y = places[order[index]].y + HALF_CELL;
    tile->position.z = places[order[index]].z + HALF_CELL;
    tile->box =
        PUZZLE3D_CreateBox(board->scene, HALF_CELL, HALF_CELL, HALF_CELL, tile->front, tile->sides, board->tileCount);
    PUZZLE3D_SetPosition(tile->box, tile->position.x, tile->position.y, tile->position.z);
    PUZZLE3D_UpdateMatrix(tile->box);
}

static Tile *puzzle_FindTile(Board *board, int x, int y, int layer)
{
    int i;

    for (i = 0; i < board->tileCount; i++) {
        if (board->tiles[i].x == x && board->tiles[i].y == y && board->tiles[i].layer == layer) {
            return &board->tiles[i];
        }
    }
    return NULL;
}

Unrounded PUZZLE_Bezier(float t, float *points)
{
    Unrounded first;
    float a[3];
    Unrounded low;
    Unrounded high;

    first = (points[1] - points[0]) * t + points[0];
    a[1] = (points[2] - points[1]) * t + points[1];
    a[2] = (points[3] - points[2]) * t + points[2];
    low = (a[1] - first) * t + first;
    high = (a[2] - a[1]) * t + a[1];
    return (high - low) * t + low;
}

void PUZZLE_DrawBoard(Board *board, float delta, Anim *anim, float tiltX, float tiltY, unsigned char *pickMap)
{
    float pitch[4][4];
    float yaw[4][4];
    float rotation[4][4];
    Vector3 camera;
    Vector3 position;
    SurfaceDesc desc;
    Tile *tile;
    int i;

    PUZZLE3D_Identity(pitch);
    PUZZLE3D_Identity(yaw);
    PUZZLE3D_RotateX(pitch, tiltX);
    PUZZLE3D_RotateY(yaw, tiltY);
    PUZZLE3D_Multiply(pitch, yaw, rotation);
    camera.x = 0.0f;
    camera.y = 0.0f;
    if (cameraTime < 1.0f) {
        camera.z = MAHJONG_Ease(0.0f, 1.0f, cameraTime) * (CAMERA_NEAR - CAMERA_FAR) - CAMERA_NEAR;
        cameraTime += delta * 0.005f;
    } else {
        camera.z = -CAMERA_FAR;
    }
    PUZZLE3D_Transform(&camera, rotation, &position);
    PUZZLE3D_SetCamera(board->scene, position.x + 10.0f, position.y, position.z, 10.0f, 0.0f, 0.0f);
    DRAW_LockSurface(anim->surface, &desc);
    if (desc.greenMask == GREEN_565) {
        unsigned short *source = board->background;
        unsigned char *row = desc.pixels;
        int x;
        int y;

        for (y = 0; y < desc.height; y++) {
            for (x = 0; x < desc.width; x++) {
                ((unsigned short *)row)[x] = source[x];
            }
            row += desc.pitch;
            source += desc.width;
        }
        PUZZLE3D_pitch = desc.pitch;
        PUZZLE3D_Render(board->scene, desc.pixels, pickMap);
    } else {
        memcpy(board->buffer, board->background, desc.width * desc.height * sizeof(*board->buffer));
        PUZZLE3D_pitch = desc.width * sizeof(*board->buffer);
        PUZZLE3D_Render(board->scene, board->buffer, pickMap);
        PUZZLE3D_CopyTo555(&desc, (short *)board->buffer);
    }
    WINDRAW_UnlockSurface(anim->surface);
    for (i = 0; i < PUZZLE_TILE_COUNT; i++) {
        tile = board->list[i];
        if (tile && tile->removing) {
            Vector3 value;
            double ease;

            value.x = 1.0f - MAHJONG_Ease(0.0f, 1.0f, removeSpeed * tile->time);
            PUZZLE3D_SetScale(tile->box, value.x, value.x, value.x);
            ease = MAHJONG_Ease(0.0f, 1.0f, removeSpeed * tile->time);
            value.x = (float)(tile->spin.x * ease);
            value.y = (float)(tile->spin.y * ease);
            value.z = (float)(tile->spin.z * ease);
            PUZZLE3D_SetRotation(tile->box, value.x, value.y, value.z);
            PUZZLE3D_UpdateMatrix(tile->box);
            tile->time += delta;
            if (tile->time > removeTime) {
                tile->removing = 0;
                tile->box->visible = 0;
            }
        }
        if (tile->blinking) {
            tile->blinkTime += delta;
            if (tile->blinkTime > BLINK_TIME) {
                tile->blinkCount++;
                tile->blinkTime = 0.0f;
                if (tile->blinkPhase) {
                    tile->front->sides[1].flags = 0;
                } else {
                    tile->front->sides[1].flags = PUZZLE3D_ENVMAPPED;
                }
                tile->blinkPhase ^= 1;
                if (tile->blinkCount > BLINK_COUNT) {
                    tile->blinking = 0;
                    if (tile->wasSelected) {
                        tile->front->sides[1].flags = 0;
                    } else {
                        tile->front->sides[1].flags = PUZZLE3D_ENVMAPPED;
                    }
                }
            }
        }
    }
}

void PUZZLE_DestroyBoard(Board *board)
{
    int i;

    if (board->background) {
        free(board->background);
    }
    board->background = NULL;
    if (board->buffer) {
        free(board->buffer);
    }
    board->buffer = NULL;
    for (i = 0; i < board->tileCount; i++) {
        MAHJONG_DestroyTile(board, &board->tiles[i]);
    }
    PUZZLE3D_Destroy(board->scene);
    free(board);
}

void PUZZLE_SelectTile(Tile *tile)
{
    if (tile && tile->present) {
        tile->selected = 1;
        tile->front->sides[1].flags = 0;
    }
}

void PUZZLE_DeselectTile(Tile *tile)
{
    if (tile && tile->present) {
        tile->selected = 0;
        tile->front->sides[1].flags = PUZZLE3D_ENVMAPPED;
    }
}

int PUZZLE_Matches(Tile *first, Tile *second)
{
    if (first != second) {
        switch (first->type) {
        default:
            if (!first) {
                break;
            }
        case 5:
        case 6:
            return first->type == second->type;
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
            break;
        }
        if (first->type == second->type && first->variant == second->variant) {
            return 1;
        }
    }
    return 0;
}

int PUZZLE_IsBlocked(Board *board, Tile *tile)
{
    int left;
    int right;
    int above;

    if (tile->layer == 3 && topTile && topTile->present) {
        return 1;
    }
    if ((tile == rightTiles[0] || tile == rightTiles[1]) && rightTile->present) {
        return 1;
    }
    if ((tile == placement.left || tile == otherLeft) && leftTile->present) {
        return 1;
    }
    left = puzzle_IsOccupied(board, tile->x - 1, tile->y, tile->layer);
    right = puzzle_IsOccupied(board, tile->x + 1, tile->y, tile->layer);
    above = puzzle_IsOccupied(board, tile->x, tile->y, tile->layer + 1);
    return (left && right) || above;
}

static int puzzle_IsOccupied(Board *board, int x, int y, int layer)
{
    int i;

    for (i = 0; i < board->tileCount; i++) {
        if (board->tiles[i].x == x && board->tiles[i].y == y && board->tiles[i].layer == layer
            && board->tiles[i].present) {
            return 1;
        }
    }
    return 0;
}

char PUZZLE_Hint(Board *board, int show)
{
    char pairs = 0;
    Tile *first;
    Tile *second;
    int i;
    int j;

    for (i = 0; i < board->tileCount - 1; i++) {
        first = &board->tiles[i];
        if (first->present && !PUZZLE_IsBlocked(board, first)) {
            for (j = i + 1; j < board->tileCount; j++) {
                second = &board->tiles[j];
                if (second->present && !PUZZLE_IsBlocked(board, second) && PUZZLE_Matches(first, second)) {
                    if (show) {
                        first->wasSelected = first->selected;
                        first->blinking = 1;
                        first->blinkCount = 0;
                        first->blinkPhase = 0;
                        first->blinkTime = 2 * BLINK_TIME;
                        second->wasSelected = second->selected;
                        second->blinking = 1;
                        second->blinkCount = 0;
                        second->blinkPhase = 1;
                        second->blinkTime = 2 * BLINK_TIME;
                        return -1;
                    }
                    pairs++;
                }
            }
        }
    }
    return pairs;
}

void PUZZLE_RemovePair(Board *board, Tile *first, Tile *second)
{
    board->undo[board->undoCount].first = first;
    board->undo[board->undoCount].second = second;
    board->undoCount++;
    first->present = 0;
    first->time = 0.0f;
    first->removing = 1;
    puzzle_ShowSides(first);
    second->present = 0;
    second->time = 0.0f;
    second->removing = 1;
    puzzle_ShowSides(second);
    puzzle_UpdateTiles(board);
    board->remaining -= 2;
}

static void puzzle_ShowSides(Tile *tile)
{
    if (tile && tile->box) {
        tile->box->faces[0].visible = 1;
        tile->box->faces[1].visible = 1;
        tile->box->faces[4].visible = 1;
        tile->box->faces[5].visible = 1;
        tile->box->faces[6].visible = 1;
        tile->box->faces[7].visible = 1;
        tile->box->faces[8].visible = 1;
        tile->box->faces[9].visible = 1;
        tile->box->faces[10].visible = 1;
        tile->box->faces[11].visible = 1;
    }
}

void PUZZLE_Undo(Board *board)
{
    Tile *tile;

    if (board->undoCount) {
        board->undoCount--;
        tile = board->undo[board->undoCount].first;
        tile->present = 1;
        tile->selected = 0;
        tile->box->visible = 1;
        tile->front->sides[1].flags = PUZZLE3D_ENVMAPPED;
        PUZZLE3D_SetPosition(tile->box, tile->position.x, tile->position.y, tile->position.z);
        PUZZLE3D_SetScale(tile->box, 1.0f, 1.0f, 1.0f);
        PUZZLE3D_SetRotation(tile->box, 0.0f, 0.0f, 90.0f);
        PUZZLE3D_UpdateMatrix(tile->box);
        tile = board->undo[board->undoCount].second;
        tile->present = 1;
        tile->selected = 0;
        tile->box->visible = 1;
        tile->front->sides[1].flags = PUZZLE3D_ENVMAPPED;
        PUZZLE3D_SetPosition(tile->box, tile->position.x, tile->position.y, tile->position.z);
        PUZZLE3D_SetScale(tile->box, 1.0f, 1.0f, 1.0f);
        PUZZLE3D_SetRotation(tile->box, 0.0f, 0.0f, 90.0f);
        PUZZLE3D_UpdateMatrix(tile->box);
    }
}

static Material *puzzle_CreateTileMaterial(char *name, char *envName)
{
    Material *material = PUZZLE3D_CreateMaterial(PUZZLE3D_TEXTURED);

    material->sides[0].texture = PUZZLE3D_LoadTexture(name);
    material->sides[0].flags = PUZZLE3D_TEXTURED;
    material->sides[0].unused = 0;
    material->sides[1].texture = PUZZLE3D_LoadTexture(envName);
    material->sides[1].flags = PUZZLE3D_ENVMAPPED;
    material->sides[1].unused = PUZZLE3D_ENVMAPPED;
    return material;
}

void PUZZLE_Init(void)
{
    char name[32];

    sprintf(name, "illum");
    envMaps = malloc(ENVMAP_SLOTS * sizeof(*envMaps));
    memset(envMaps, 0, ENVMAP_SLOTS * sizeof(*envMaps));
}

void PUZZLE_Exit(void)
{
    if (envMaps) {
        free(envMaps);
    }
}

static int puzzle_IsLeftOccupied(Board *board, Tile *tile)
{
    return puzzle_IsOccupied(board, tile->x - 1, tile->y, tile->layer);
}

static int puzzle_IsRightOccupied(Board *board, Tile *tile)
{
    return puzzle_IsOccupied(board, tile->x + 1, tile->y, tile->layer);
}

static int puzzle_IsAboveOccupied(Board *board, Tile *tile)
{
    return puzzle_IsOccupied(board, tile->x, tile->y - 1, tile->layer);
}

static int puzzle_IsBelowOccupied(Board *board, Tile *tile)
{
    return puzzle_IsOccupied(board, tile->x, tile->y + 1, tile->layer);
}

static void puzzle_UpdateTiles(Board *board)
{
    Tile *tile;
    int i;

    for (i = 0; i < board->tileCount; i++) {
        tile = &board->tiles[i];
        if (tile->present) {
            if (tile->layer != 3 && puzzle_IsOccupied(board, tile->x, tile->y, tile->layer + 1)) {
                tile->front->sides[0].flags = 0;
                tile->front->sides[1].flags = 0;
            } else {
                tile->front->sides[0].flags = PUZZLE3D_TEXTURED;
                tile->front->sides[1].flags = PUZZLE3D_ENVMAPPED;
            }
            if (puzzle_IsLeftOccupied(board, tile)) {
                tile->box->faces[0].visible = 0;
                tile->box->faces[1].visible = 0;
            } else {
                tile->box->faces[0].visible = 1;
                tile->box->faces[1].visible = 1;
            }
            if (puzzle_IsRightOccupied(board, tile)) {
                tile->box->faces[4].visible = 0;
                tile->box->faces[5].visible = 0;
            } else {
                tile->box->faces[4].visible = 1;
                tile->box->faces[5].visible = 1;
            }
            tile->box->faces[6].visible = 0;
            tile->box->faces[7].visible = 0;
            if (puzzle_IsAboveOccupied(board, tile)) {
                tile->box->faces[8].visible = 0;
                tile->box->faces[9].visible = 0;
            } else {
                tile->box->faces[8].visible = 1;
                tile->box->faces[9].visible = 1;
            }
            if (puzzle_IsBelowOccupied(board, tile)) {
                tile->box->faces[10].visible = 0;
                tile->box->faces[11].visible = 0;
            } else {
                tile->box->faces[10].visible = 1;
                tile->box->faces[11].visible = 1;
            }
        }
    }
}

int PUZZLE_IsCleared(Board *board)
{
    int i;

    for (i = 0; i < PUZZLE_TILE_COUNT; i++) {
        if (board->tiles[i].present) {
            return 0;
        }
    }
    return 1;
}

/* a 9 by 8 grid of slots, numbered row by row from the top left */
static void puzzle_InitSlots(void)
{
    float minX = FAR_AWAY;
    float minY = FAR_AWAY;
    float maxX = -FAR_AWAY;
    float maxY = -FAR_AWAY;
    int i;

    if (!slotsSorted) {
        slotsSorted = 1;
        for (i = 0; i < SLOTS; i++) {
            if (layoutSlots[i].x > maxX) {
                maxX = layoutSlots[i].x;
            }
            if (layoutSlots[i].x < minX) {
                minX = layoutSlots[i].x;
            }
            if (maxY < layoutSlots[i].y) {
                maxY = layoutSlots[i].y;
            }
            if (layoutSlots[i].y < minY) {
                minY = layoutSlots[i].y;
            }
        }
        memset(slotPositions, 0, sizeof(slotPositions));
        for (i = 0; i < SLOTS; i++) {
            int row = (int)((layoutSlots[i].y - minY) / (maxY - minY) * ((float)(ROWS * -SLOT_SPREAD)));
            int column = (int)((layoutSlots[i].x - minX) / (maxX - minX) * ((float)(COLUMNS * SLOT_SPREAD)));
            int index = column - row * COLUMNS;

            slotPositions[index].x = layoutSlots[i].x;
            slotPositions[index].y = layoutSlots[i].y;
            slotPositions[index].z = layoutSlots[i].z;
        }
    }
}

/* a number from 0 to 1 that is always the same for the same x */
static Unrounded puzzle_Hash(unsigned int x)
{
    x ^= x << 13;
    return (Unrounded)(int)((x * (x * x * 15731 + 789221) + 1376312589) & 0x7fffffff) * (1.0f / 2147483648.0f);
}

/*
 * Noise along a line: x is cut into cells whose borders are moved by jitter, every other cell is turned around,
 * the position within the cell is shaped by bias, and the result is scaled into a range of its own for each cell.
 */
static Unrounded puzzle_Noise(float x, float bias, float jitter, float amplitude)
{
    int first;
    int second;
    float start;
    Unrounded end;

    first = x < 0.0f ? (int)(x - 1.0) : (int)x;
    second = first + 1;
    x -= first;
    if (jitter != 0.0f) {
        start = (puzzle_Hash(first * 17) - 0.5f) * jitter;
        end = (puzzle_Hash(second * 17) - 0.5f) * jitter + 1.0f;
        if (x < start) {
            x += 1.0f;
            first--;
            second--;
            end = (float)(start + 1.0f);
            start = (puzzle_Hash(first * 17) - 0.5f) * jitter;
        } else if (x > end) {
            x -= 1.0f;
            first = second;
            second++;
            start = end - 1.0f;
            end = (puzzle_Hash(second * 17) - 0.5f) * jitter + 1.0f;
        }
        x = (x - start) / (end - start);
    }
    if (first & 1) {
        x = 1.0f - x;
        first++;
        second--;
    }
    if (bias < 0.0f) {
        x = (bias + 1.0f) * x / (x * bias + 1.0f);
    } else if (bias > 0.0f) {
        x = x / (x * bias + (1.0f - bias));
    }
    if (amplitude != 0.0f) {
        float low = puzzle_Hash(first * 97) * amplitude * 0.5f;
        float rest = 1.0f - low;

        return (rest - puzzle_Hash(second * 97) * amplitude * 0.5f) * x + low;
    }
    return x;
}

/* the same with a smooth step through each cell */
static Unrounded puzzle_SmoothNoise(float x, float bias, float jitter, float amplitude)
{
    int first;
    int second;
    float start;
    Unrounded end;
    Unrounded shaped;

    first = x < 0.0f ? (int)(x - 1.0) : (int)x;
    second = first + 1;
    shaped = x - first;
    x = shaped;
    if (jitter != 0.0f) {
        start = (puzzle_Hash(first * 17) - 0.5f) * jitter;
        end = (puzzle_Hash(second * 17) - 0.5f) * jitter + 1.0f;
        if (x < start) {
            x += 1.0f;
            first--;
            second--;
            end = (float)(start + 1.0f);
            start = (puzzle_Hash(first * 17) - 0.5f) * jitter;
        } else if (x > end) {
            x -= 1.0f;
            first = second;
            second++;
            start = end - 1.0f;
            end = (puzzle_Hash(second * 17) - 0.5f) * jitter + 1.0f;
        }
        shaped = (x - start) / (end - start);
    }
    if (first & 1) {
        shaped = 1.0f - shaped;
        first++;
        second--;
    }
    if (bias < 0.0f) {
        shaped = (bias + 1.0f) * shaped / (shaped * bias + 1.0f);
    } else if (bias > 0.0f) {
        shaped = shaped / (shaped * bias + (1.0f - bias));
    }
    shaped = (3.0f - shaped - shaped) * shaped * shaped;
    x = shaped;
    if (amplitude != 0.0f) {
        float low = puzzle_Hash(first * 97) * amplitude * 0.5f;
        float rest = 1.0f - low;

        return (rest - puzzle_Hash(second * 97) * amplitude * 0.5f) * x + low;
    }
    return x;
}

static Vector3 puzzle_SlotScreen(short slot)
{
    Vector3 point;
    Vector3 camera = {CAMERA_X, CAMERA_Y, CAMERA_Z};
    Vector3 target = {TARGET_X, TARGET_Y, TARGET_Z};
    Vector3 screen;

    point.x = slotPositions[slot].x;
    point.y = slotPositions[slot].y;
    point.z = slotPositions[slot].z;
    PUZZLE3D_SwapAxes(&camera);
    PUZZLE3D_SwapAxes(&target);
    PUZZLE3D_SwapAxes(&point);
    point.z += SLOT_HEIGHT;
    puzzle_Project(&point, &screen);
    return screen;
}

static void puzzle_Project(Vector3 *point, Vector3 *screen)
{
    Vector3 camera = {CAMERA_X, CAMERA_Y, CAMERA_Z};
    Vector3 target = {TARGET_X, TARGET_Y, TARGET_Z};
    float matrix[4][4];
    Vector3 view;
    Unrounded distance;

    PUZZLE3D_SwapAxes(&camera);
    PUZZLE3D_SwapAxes(&target);
    PUZZLE3D_LookAt(matrix, camera, target);
    PUZZLE3D_Transform(point, matrix, &view);
    distance = 1.0f / (Unrounded)tan(HALF_FIELD_OF_VIEW);
    screen->x = ((SCENE_WIDTH / 2) / distance) * view.x / view.z + SCENE_WIDTH / 2;
    screen->y = ((SCENE_WIDTH / 2) / distance) * view.y / view.z + SCENE_HEIGHT / 2;
    screen->z = view.z;
}

/* the same as puzzle_SlotScreen, a bit above the slot, for the track of the selected atom */
static Vector3 puzzle_SlotTrack(short slot)
{
    Vector3 point;
    Vector3 camera = {CAMERA_X, CAMERA_Y, CAMERA_Z};
    Vector3 target = {TARGET_X, TARGET_Y, TARGET_Z};
    Vector3 screen;

    point.x = slotPositions[slot].x;
    point.y = slotPositions[slot].y;
    point.z = slotPositions[slot].z;
    PUZZLE3D_SwapAxes(&camera);
    PUZZLE3D_SwapAxes(&target);
    PUZZLE3D_SwapAxes(&point);
    point.z += SLOT_HEIGHT;
    point.y += TRACK_OFFSET;
    puzzle_Project(&point, &screen);
    return screen;
}

static Material *puzzle_CreateAtomMaterial(int type)
{
    Material *material = PUZZLE3D_CreateMaterial(PUZZLE3D_LIT_ENVMAP);

    material->sides[0].unused = 0;
    material->sides[0].diffuse = 0.5f;
    material->sides[0].specular = 1.0f;
    material->sides[0].shininess = 50.0f;
    material->sides[0].texture = PUZZLE3D_LoadTexture("illum");
    material->sides[0].color = atomColors[type].color;
    if (type == ATOM_GOLD) {
        material->sides[0].flags = PUZZLE3D_TEXTURED;
        material->sides[1].flags = PUZZLE3D_ENVMAPPED;
        material->sides[1].texture = PUZZLE3D_LoadTexture("gold");
    } else if (type == ATOM_SILVER) {
        material->sides[0].flags = PUZZLE3D_TEXTURED;
        material->sides[1].flags = PUZZLE3D_ENVMAPPED;
        material->sides[1].texture = PUZZLE3D_LoadTexture("silver");
    }
    return material;
}

static Atom *puzzle_CreateAtom(AtomGame *game, short slot, int type, int appear)
{
    MeshData *mesh = &PUZZLE_meshes[0];
    Atom **cell;
    Atom *atom;
    SurfaceDesc desc;

    if (!game) {
        return NULL;
    }
    cell = &game->slots[slot];
    if (*cell) {
        DEBUG_Warning("Uh? Diamond slot buzy...");
    }
    atom = malloc(sizeof(*atom));
    memset(atom, 0, sizeof(*atom));
    atom->type = type;
    DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
    if (desc.greenMask == GREEN_555) {
        atom->buffer = malloc(ATOM_SIZE * ATOM_SIZE * sizeof(*atom->buffer));
    }
    atom->scene = PUZZLE3D_Create(ATOM_SIZE, ATOM_SIZE, ATOM_ANGLE, ATOM_OBJECTS, ATOM_FACES);
    PUZZLE3D_SetPerspective(atom->scene, SCENE_WIDTH, SCENE_HEIGHT, ATOM_ANGLE);
    atom->material = puzzle_CreateAtomMaterial(type);
    switch (type) {
    case 0:
        mesh = &PUZZLE_meshes[0];
        break;
    case 1:
    case 2:
        mesh = &PUZZLE_meshes[2];
        break;
    case 3:
        mesh = &PUZZLE_meshes[3];
        break;
    case 4:
        mesh = &PUZZLE_meshes[4];
        break;
    case 5:
        mesh = &PUZZLE_meshes[5];
        break;
    case ATOM_GOLD:
        mesh = &PUZZLE_meshes[7];
        break;
    case ATOM_SILVER:
        mesh = &PUZZLE_meshes[8];
        break;
    }
    atom->innerMaterial = PUZZLE3D_CreateMaterial(PUZZLE3D_LIT_ENVMAP);
    atom->innerMaterial->sides[0].color = HALF_COLOR(atomColors[atom->type].color);
    atom->innerMaterial->sides[0].diffuse = 1.0f;
    atom->innerMaterial->sides[0].texture = PUZZLE3D_LoadTexture("illum");
    atom->mesh = PUZZLE3D_CreateMesh(atom->scene, ATOM_SCALE, ATOM_SCALE, ATOM_SCALE, atom->material, mesh);
    atom->innerMesh =
        PUZZLE3D_CreateMesh(atom->scene, INNER_SCALE, INNER_SCALE, INNER_SCALE, atom->innerMaterial, mesh);
    puzzle_PlaceAtom(game, atom, slot);
    atom->spin.x = (float)EVENT_Random(360);
    atom->spin.y = (float)EVENT_Random(360);
    atom->spin.z = (float)EVENT_Random(360);
    atom->next = NULL;
    atom->previous = NULL;
    if (game->atoms) {
        Atom *last = NULL;
        Atom *other;

        for (other = game->atoms; other; other = other->next) {
            last = other;
        }
        last->next = atom;
        atom->previous = last;
    } else {
        game->atoms = atom;
    }
    *cell = atom;
    atom->slot = slot;
    if (appear) {
        atom->appearing = 1;
        atom->appearTime = 0.0f;
        atom->mesh->visible = 0;
        atom->innerMesh->visible = 1;
        atom->material->sides[0].flags = PUZZLE3D_FLAT;
    } else {
        atom->mesh->visible = 1;
        atom->innerMesh->visible = 0;
    }
    atom->colorTime = 0.0f;
    game->created++;
    return atom;
}

static void puzzle_PlaceAtom(AtomGame *game, Atom *atom, short slot)
{
    Vector3 point;
    Vector3 camera = {CAMERA_X, CAMERA_Y, CAMERA_Z};
    Vector3 screen;

    point.x = slotPositions[slot].x;
    point.y = slotPositions[slot].y;
    point.z = slotPositions[slot].z;
    PUZZLE3D_SwapAxes(&point);
    PUZZLE3D_SwapAxes(&camera);
    screen = puzzle_SlotScreen(slot);
    PUZZLE3D_SetCamera(atom->scene, camera.x, camera.y, camera.z, point.x, point.y, point.z);
    if (SCENE_IsAdded(&atom->anim)) {
        SCENE_MoveAnim(&atom->anim, (int)screen.x - ATOM_SIZE / 2, (int)screen.y - ATOM_SIZE / 2);
    } else {
        memset(&atom->anim, 0, sizeof(atom->anim));
        atom->anim.surface = DRAW_CreateSurface(ATOM_SIZE, ATOM_SIZE);
        WINDRAW_FillRect(atom->anim.surface, NULL, WINDRAW_GetCompatibleColor(atom->anim.surface, 0));
        atom->anim.animated = 0;
        atom->anim.visible = 1;
        atom->anim.transparent = 1;
        atom->anim.flags = 0;
        atom->anim.hotspot = 0;
        SCENE_AddAnim(&atom->anim, (int)screen.x - ATOM_SIZE / 2, (int)screen.y - ATOM_SIZE / 2, ATOM_Z);
    }
    PUZZLE3D_SwapAxes(&atom->mesh->position);
    PUZZLE3D_SetPosition(atom->mesh, point.x, point.y, point.z);
    PUZZLE3D_SetPosition(atom->innerMesh, point.x, point.y, point.z);
    PUZZLE3D_UpdateMatrix(atom->mesh);
    PUZZLE3D_UpdateMatrix(atom->innerMesh);
    atom->dirty = 1;
    atom->slot = slot;
    game->slots[slot] = atom;
}

static void puzzle_DestroyAtom(AtomGame *game, Atom *atom)
{
    SurfaceDesc desc;

    if (game && atom) {
        if (atom->previous) {
            atom->previous->next = atom->next;
        } else {
            game->atoms = atom->next;
        }
        if (atom->next) {
            atom->next->previous = atom->previous;
        }
        PUZZLE3D_DestroyMaterial(atom->material);
        PUZZLE3D_DestroyMaterial(atom->innerMaterial);
        LABEL_Destroy(&atom->anim);
        PUZZLE3D_Destroy(atom->scene);
        DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
        if (desc.greenMask == GREEN_555 && atom->buffer) {
            free(atom->buffer);
            atom->buffer = NULL;
        }
        free(atom);
    }
}

static void puzzle_RemoveAtom(AtomGame *game, Atom *atom)
{
    if (game && atom) {
        atom->removing = 1;
        atom->removeTime = 0.0f;
    }
}

static void puzzle_RemoveAllAtoms(AtomGame *game)
{
    Atom *atom;

    for (atom = game->atoms; atom; atom = atom->next) {
        if (!atom->removing) {
            puzzle_RemoveAtom(game, atom);
        }
    }
}

static AtomGame *puzzle_CreateGame(void)
{
    AtomGame *game = malloc(sizeof(*game));
    int x;
    int y;
    int i;

    memset(game, 0, sizeof(*game));
    puzzle_InitSlots();
    for (i = 0; i < (int)LENGTH(atomColors); i++) {
        atomColors[i].color = PUZZLE_Rgb((unsigned char)atomColors[i].red, (unsigned char)atomColors[i].green,
            (unsigned char)atomColors[i].blue);
    }
    game->level = 1;
    puzzle_InitSearch(COLUMNS, ROWS);
    for (y = 0; y < ROWS; y++) {
        for (x = 0; x < COLUMNS; x++) {
            game->cells[y * COLUMNS + x].x = x;
            game->cells[y * COLUMNS + x].y = y;
        }
    }
    removeDuration = REMOVE_DURATION;
    game->created = 0;
    return game;
}

/* as puzzle_SlotScreen, but with the projection written out */
static Vector3 puzzle_SlotCentre(short slot)
{
    Vector3 point;
    Vector3 camera = {CAMERA_X, CAMERA_Y, CAMERA_Z};
    Vector3 target = {TARGET_X, TARGET_Y, TARGET_Z};
    float matrix[4][4];
    Vector3 view;
    Vector3 screen;
    Unrounded distance;

    point.x = slotPositions[slot].x;
    point.y = slotPositions[slot].y;
    point.z = slotPositions[slot].z;
    PUZZLE3D_SwapAxes(&camera);
    PUZZLE3D_SwapAxes(&target);
    PUZZLE3D_SwapAxes(&point);
    point.z += SLOT_HEIGHT;
    PUZZLE3D_LookAt(matrix, camera, target);
    PUZZLE3D_Transform(&point, matrix, &view);
    distance = 1.0f / (Unrounded)tan(HALF_FIELD_OF_VIEW);
    screen.x = ((SCENE_WIDTH / 2) / distance) * view.x / view.z + SCENE_WIDTH / 2;
    screen.y = ((SCENE_WIDTH / 2) / distance) * view.y / view.z + SCENE_HEIGHT / 2;
    screen.z = view.z;
    return screen;
}

static void puzzle_DestroyGame(AtomGame *game)
{
    Atom *atom;
    Atom *next;

    if (game) {
        for (atom = game->atoms; atom; atom = next) {
            next = atom->next;
            puzzle_DestroyAtom(game, atom);
        }
        free(game);
        puzzle_FreeSearch();
    }
}

static void puzzle_UpdateGame(AtomGame *game, float delta)
{
    SurfaceDesc desc;
    Atom *atom;
    Atom *next;

    if (game) {
        for (atom = game->atoms; atom; atom = next) {
            next = atom->next;
            if (atom->appearing) {
                puzzle_Appear(atom, delta);
            }
            if (atom->hardening) {
                puzzle_Harden(atom, delta);
            }
            if (atom->removing) {
                puzzle_Vanish(atom, delta);
            }
            if (atom->type == ATOM_RAINBOW) {
                puzzle_UpdateRainbow(atom, delta);
            }
            if (atom->selected || atom->dirty) {
                WINDRAW_FillRect(atom->anim.surface, NULL, WINDRAW_GetCompatibleColor(atom->anim.surface, 0));
                DRAW_LockSurface(atom->anim.surface, &desc);
                if (desc.greenMask == GREEN_555) {
                    memset(atom->buffer, 0, desc.width * desc.height * sizeof(*atom->buffer));
                    PUZZLE3D_pitch = desc.width * sizeof(*atom->buffer);
                    PUZZLE3D_Render(atom->scene, atom->buffer, NULL);
                    PUZZLE3D_CopyTo555(&desc, (short *)atom->buffer);
                } else {
                    PUZZLE3D_pitch = desc.pitch;
                    PUZZLE3D_Render(atom->scene, desc.pixels, NULL);
                }
                WINDRAW_UnlockSurface(atom->anim.surface);
                SCENE_InvalidateAnim(&atom->anim, NULL);
                atom->dirty = 0;
            }
            if (atom->removing && atom->removeTime > removeDuration) {
                puzzle_DestroyAtom(game, atom);
            }
        }
    }
}

static void puzzle_Appear(Atom *atom, float delta)
{
    if (atom->appearTime < APPEAR_TIME) {
        Unrounded t = atom->appearTime * INVERSE(APPEAR_TIME);

        atom->innerMesh->scale.x = LERP(0.0f, INNER_SCALE, t);
        atom->innerMesh->scale.y = LERP(0.0f, INNER_SCALE, t);
        atom->innerMesh->scale.z = LERP(0.0f, INNER_SCALE, t);
        atom->mesh->rotation.x = LERP(atom->spin.x, 0.0f, t);
        atom->mesh->rotation.y = LERP(atom->spin.y, 0.0f, t);
        atom->mesh->rotation.z = LERP(atom->spin.z, 0.0f, t);
        PUZZLE3D_UpdateMatrix(atom->innerMesh);
        atom->dirty = 1;
    }
    atom->appearTime += delta;
}

static void puzzle_Harden(Atom *atom, float delta)
{
    if (atom->hardenTime < HARDEN_TIME) {
        float t = atom->hardenTime * INVERSE(HARDEN_TIME);

        atom->material->sides[0].diffuse = t * 0.5f;
        atom->material->sides[0].specular = t;
        PUZZLE3D_SetRotation(atom->mesh, 0.0f, 0.0f, 0.0f);
        PUZZLE3D_SetScale(atom->mesh, ATOM_SCALE, ATOM_SCALE, ATOM_SCALE);
        PUZZLE3D_UpdateMatrix(atom->mesh);
        atom->dirty = 1;
    }
    atom->material->sides[0].flags = PUZZLE3D_LIT_ENVMAP;
    atom->hardenTime += delta;
}

static void puzzle_Vanish(Atom *atom, float delta)
{
    if (removeDuration > atom->removeTime) {
        float t = atom->removeTime / removeDuration;

        atom->material->sides[0].diffuse = LERP(0.5f, 0.0f, t);
        atom->material->sides[0].specular = LERP(1.0f, 0.0f, t);
        atom->mesh->scale.x = LERP(ATOM_SCALE, 0.0f, t);
        atom->mesh->scale.y = LERP(ATOM_SCALE, 0.0f, t);
        atom->mesh->scale.z = LERP(ATOM_SCALE, 0.0f, t);
        atom->mesh->rotation.x = LERP(0.0f, atom->spin.x, t);
        atom->mesh->rotation.y = LERP(0.0f, atom->spin.y, t);
        atom->mesh->rotation.z = LERP(0.0f, atom->spin.z, t);
        PUZZLE3D_UpdateMatrix(atom->mesh);
        atom->innerMesh->scale.x = LERP(INNER_SCALE, 0.0f, t);
        atom->innerMesh->scale.y = LERP(INNER_SCALE, 0.0f, t);
        atom->innerMesh->scale.z = LERP(INNER_SCALE, 0.0f, t);
        atom->innerMesh->rotation.x = LERP(0.0f, atom->spin.x, t);
        atom->innerMesh->rotation.y = LERP(0.0f, atom->spin.y, t);
        atom->innerMesh->rotation.z = LERP(0.0f, atom->spin.z, t);
        PUZZLE3D_UpdateMatrix(atom->innerMesh);
        atom->dirty = 1;
    }
    atom->removeTime += delta;
}

/* drifts through the colours of the other atoms */
static void puzzle_UpdateRainbow(Atom *atom, float delta)
{
    AtomColor *from;
    AtomColor *to;
    float red;
    float green;
    Unrounded blue;
    Unrounded position;
    Unrounded t;
    int first;

    position = puzzle_Noise(atom->colorTime * 0.005f, 0.0f, 0.7f, 0.7f) * 319.9f + 320.0f;
    atom->colorTime += delta;
    first = LENGTH(rainbowStops) - 2;
    while (first > 0 && position < rainbowStops[first])
        first--;
    t = (position - rainbowStops[first]) / (rainbowStops[first + 1] - rainbowStops[first]);
    from = &atomColors[first];
    to = &atomColors[first + 1];
    red = LERP(from->red, to->red, t);
    green = LERP(from->green, to->green, t);
    blue = LERP(from->blue, to->blue, t);
    atom->material->sides[0].color = PUZZLE_Rgb((unsigned char)red, (unsigned char)green, (unsigned char)blue);
    atom->innerMaterial->sides[0].color = PUZZLE_Rgb((unsigned char)red, (unsigned char)green, (unsigned char)blue);
    atom->dirty = 1;
}

static int puzzle_RandomSlot(AtomGame *game)
{
    int i;

    for (i = 0; i < SLOTS * SLOTS; i++) {
        int slot = EVENT_Random(SLOTS);

        if (!game->slots[slot]) {
            return slot;
        }
    }
    return -1;
}

static int puzzle_SpawnAtoms(AtomGame *game, int appear, int special)
{
    short slot;
    short i;

    if (!special) {
        for (i = 0; i < game->level; i++) {
            slot = puzzle_RandomSlot(game);
            if (slot == -1) {
                return 0;
            }
            puzzle_CreateAtom(game, slot, i, appear);
        }
    } else {
        slot = puzzle_RandomSlot(game);
        if (slot == -1) {
            return 0;
        }
        if (game->slots[slot]) {
            DEBUG_Warning("ATOMICA_spawnAtoms() != NULL");
        }
        switch (EVENT_Random(3)) {
        case 0:
            puzzle_CreateAtom(game, slot, ATOM_RAINBOW, appear);
            break;
        case 1:
            puzzle_CreateAtom(game, slot, ATOM_GOLD, appear);
            break;
        case 2:
            puzzle_CreateAtom(game, slot, ATOM_SILVER, appear);
            break;
        }
    }
    return 1;
}

/* the atom in the slot that the mask numbers from 1, or NO_ATOM outside the slots */
static Atom *puzzle_GetAtom(AtomGame *game, short index)
{
    if (index >= 1 && index <= SLOTS) {
        return game->slots[index - 1];
    }
    return NO_ATOM;
}

static void puzzle_SelectAtom(Atom *atom)
{
    if (atom) {
        atom->selected = 1;
        atom->selectTime = 0;
    }
}

static void puzzle_DeselectAtom(Atom *atom)
{
    if (atom) {
        PUZZLE3D_SetRotation(atom->mesh, 0.0f, 0.0f, 0.0f);
        PUZZLE3D_SetScale(atom->mesh, ATOM_SCALE, ATOM_SCALE, ATOM_SCALE);
        PUZZLE3D_UpdateMatrix(atom->mesh);
        atom->selected = 0;
        atom->dirty = 1;
    }
}

static int puzzle_MoveAtom(AtomGame *game, Atom *atom, short index, int replace)
{
    int removed;

    if (replace) {
        puzzle_DestroyAtom(game, game->slots[index - 1]);
        game->slots[index - 1] = NULL;
    }
    index--;
    game->slots[atom->slot] = NULL;
    puzzle_PlaceAtom(game, atom, index);
    game->madeRainbow = 0;
    game->madeGold = 0;
    game->madeSilver = 0;
    removed = puzzle_RemoveMatches(game);
    if (removed) {
        if (game->madeGold) {
            puzzle_Recolor(game, EVENT_Random(game->level));
        }
        if (game->madeSilver) {
            puzzle_RemoveSomeAtoms(game);
        }
    }
    return removed;
}

/* every rectangle of at least 2 by 2 atoms of one colour */
static int puzzle_RemoveMatches(AtomGame *game)
{
    int removed = 0;
    int x;
    int y;
    int i;
    int j;

    for (y = 0; y < ROWS - 1; y++) {
        for (x = 0; x < COLUMNS - 1; x++) {
            if (puzzle_IsOneColor(game, x, y, 2, 2)) {
                Area area;

                area.width = 2;
                area.height = 2;
                area.x = x;
                area.y = y;
                puzzle_GrowArea(&area, game, 0, 0);
                for (j = 0; j < area.height; j++) {
                    for (i = 0; i < area.width; i++) {
                        Atom *atom = game->slots[(area.y + j) * COLUMNS + i + area.x];

                        if (atom) {
                            if (atom->type == ATOM_RAINBOW) {
                                game->madeRainbow = 1;
                            }
                            if (atom->type == ATOM_GOLD) {
                                game->madeGold = 1;
                            }
                            if (atom->type == ATOM_SILVER) {
                                game->madeSilver = 1;
                            }
                            puzzle_RemoveAtom(game, atom);
                            game->slots[(area.y + j) * COLUMNS + i + area.x] = NULL;
                            removed++;
                        }
                    }
                }
            }
        }
    }
    return removed;
}

static int puzzle_IsOneColor(AtomGame *game, int x, int y, int width, int height)
{
    int types[SLOTS];
    int count = 0;
    int color;
    int i;
    int j;

    for (j = 0; j < height; j++) {
        for (i = 0; i < width; i++) {
            types[count++] = puzzle_GetType(game, x + i, y + j);
        }
    }
    color = ANY_COLOR;
    for (i = 0; i < count; i++) {
        if (color == NO_COLOR) {
            return 0;
        }
        if (color == ANY_COLOR) {
            if (!puzzle_IsWild(types[i])) {
                color = types[i];
            }
        } else if (!puzzle_IsWild(types[i]) && types[i] != color) {
            return 0;
        }
    }
    return 1;
}

static int puzzle_GetType(AtomGame *game, int x, int y)
{
    Atom *atom = game->slots[y * COLUMNS + x];

    if (atom) {
        return atom->type;
    }
    return NO_COLOR;
}

/* the rainbow, gold and silver atoms go with every colour */
static int puzzle_IsWild(int type)
{
    if (type == ATOM_RAINBOW) {
        return 1;
    }
    if (type == ATOM_GOLD) {
        return 1;
    }
    return type == ATOM_SILVER;
}

/* makes the area wider and higher while it stays one colour, and keeps the largest */
static int puzzle_GrowArea(Area *area, AtomGame *game, int width, int height)
{
    Area best;
    Area wider;
    Area higher;
    int size;
    int areaSize;

    area->width += width;
    area->height += height;
    size = puzzle_AreaSize(area);
    best = *area;
    if (area->x + area->width > COLUMNS) {
        return 0;
    }
    if (area->y + area->height > ROWS) {
        return 0;
    }
    if (!puzzle_IsOneColor(game, area->x, area->y, area->width, area->height)) {
        return 0;
    }
    wider = *area;
    if (puzzle_GrowArea(&wider, game, 1, 0) && (areaSize = puzzle_AreaSize(&wider)) > size) {
        best = wider;
        size = areaSize;
    }
    higher = *area;
    if (puzzle_GrowArea(&higher, game, 0, 1) && puzzle_AreaSize(&higher) > size) {
        best = higher;
    }
    *area = best;
    return 1;
}

static int puzzle_AreaSize(Area *area)
{
    return area->height * area->width;
}

/* the reward for gold: every atom turns into one colour */
static void puzzle_Recolor(AtomGame *game, unsigned char type)
{
    MeshData *mesh = &PUZZLE_meshes[0];
    Atom *atom;
    int i;

    for (atom = game->atoms; atom; atom = atom->next) {
        if (!atom->appearing && !atom->removing) {
            PUZZLE3D_DestroyMaterial(atom->material);
            atom->material = puzzle_CreateAtomMaterial(type);
            switch (type) {
            case 0:
                mesh = &PUZZLE_meshes[0];
                break;
            case 1:
            case 2:
                mesh = &PUZZLE_meshes[2];
                break;
            case 3:
                mesh = &PUZZLE_meshes[3];
                break;
            case 4:
                mesh = &PUZZLE_meshes[4];
                break;
            case 5:
                mesh = &PUZZLE_meshes[5];
                break;
            case ATOM_GOLD:
                mesh = &PUZZLE_meshes[7];
                break;
            case ATOM_SILVER:
                mesh = &PUZZLE_meshes[8];
                break;
            }
            for (i = 0; i < atom->scene->maxObjects; i++) {
                if (atom->scene->objects[i]) {
                    if (atom->scene->objects[i]->vertices) {
                        free(atom->scene->objects[i]->vertices);
                    }
                    if (atom->scene->objects[i]->faces) {
                        free(atom->scene->objects[i]->faces);
                    }
                    free(atom->scene->objects[i]);
                }
            }
            free(atom->scene->objects);
            atom->scene->objects = malloc(atom->scene->maxObjects * sizeof(*atom->scene->objects));
            memset(atom->scene->objects, 0, atom->scene->maxObjects * sizeof(*atom->scene->objects));
            atom->scene->objectCount = 0;
            atom->mesh = PUZZLE3D_CreateMesh(atom->scene, ATOM_SCALE, ATOM_SCALE, ATOM_SCALE, atom->material, mesh);
            atom->innerMesh = PUZZLE3D_CreateMesh(atom->scene, ATOM_SCALE, ATOM_SCALE, ATOM_SCALE, atom->innerMaterial,
                &PUZZLE_meshes[6]);
            PUZZLE3D_MapTexture(atom->innerMesh, atom->innerMaterial->sides[0].texture, 1);
            puzzle_PlaceAtom(game, atom, atom->slot);
            atom->appearing = 0;
            atom->hardening = 1;
            atom->hardenTime = 0.0f;
            atom->mesh->visible = 1;
            atom->innerMesh->visible = 0;
            atom->type = type;
        }
    }
}

/* the reward for silver: about a third of the atoms vanish */
static void puzzle_RemoveSomeAtoms(AtomGame *game)
{
    Atom *atom = game->atoms;
    Atom *next;
    unsigned char chosen = EVENT_Random(3);

    for (; atom; atom = next) {
        next = atom->next;
        if (!atom->appearing && !atom->removing && EVENT_Random(3) == chosen) {
            puzzle_RemoveAtom(game, atom);
            game->slots[atom->slot] = NULL;
        }
    }
}

static void puzzle_HardenAtoms(AtomGame *game)
{
    Atom *atom;

    for (atom = game->atoms; atom; atom = atom->next) {
        if (atom->appearing) {
            atom->appearing = 0;
            atom->hardening = 1;
            atom->hardenTime = 0.0f;
            atom->mesh->visible = 1;
            atom->innerMesh->visible = 0;
        }
    }
}

/* the game is over when at most 4 slots have an open side */
static int puzzle_IsGameOver(AtomGame *game)
{
    short open = 0;
    int i;

    for (i = 0; i < SLOTS; i++) {
        if (!puzzle_IsStuck(game, game->slots[i])) {
            open++;
        }
    }
    return open <= GAME_OVER_SLOTS;
}

/* the original looks a whole board away for the slots above and below, so only the sides count */
static int puzzle_IsStuck(AtomGame *game, Atom *atom)
{
    if (!atom) {
        return 0;
    }
    if (atom == NO_ATOM) {
        return 0;
    }
    if (!atom->appearing && !atom->removing) {
        if (puzzle_IsFree(game, atom->slot - SLOTS)) {
            return 0;
        }
        if (puzzle_IsFree(game, atom->slot - 1)) {
            return 0;
        }
        if (puzzle_IsFree(game, atom->slot + 1)) {
            return 0;
        }
        return !puzzle_IsFree(game, atom->slot + SLOTS);
    }
    return 1;
}

static int puzzle_IsFree(AtomGame *game, short slot)
{
    Atom *atom;

    if (slot < 0 || slot > SLOTS) {
        return 0;
    }
    /* one past the slots is the first cell, which is all zero; a pointer of 8 bytes reaches further */
    if (sizeof(Atom *) > sizeof(Cell) && slot == SLOTS) {
        return 1;
    }
    atom = game->slots[slot];
    if (!atom) {
        return 1;
    }
    if (atom->appearing) {
        return 1;
    }
    return atom->removing != 0;
}

static int puzzle_HasNoMoves(AtomGame *game)
{
    short i;

    for (i = 0; i < SLOTS; i++) {
        Atom *atom = puzzle_GetAtom(game, i);

        if (atom && atom != NO_ATOM && puzzle_IsMovable(atom)) {
            return 0;
        }
    }
    return 1;
}

static int puzzle_IsMovable(Atom *atom)
{
    if (!atom->appearing && !atom->removing && atom->type != ATOM_GOLD && atom->type != ATOM_SILVER) {
        return 1;
    }
    return 0;
}

static void puzzle_FreeSearch(void)
{
    if (searchReady) {
        free(visited);
        free(searchList);
        free(searchNext);
        searchReady = 0;
    }
}

/* the grid of the path search, which the original numbers with the height where the width belongs */
static void puzzle_InitSearch(int width, int height)
{
    int size;

    if (searchReady) {
        puzzle_FreeSearch();
    }
    size = height * width * sizeof(Point);
    visited = malloc(size);
    searchNext = malloc(size);
    searchList = malloc(size);
    searchWidth = width;
    searchHeight = height;
    searchReady = 1;
}

/* breadth first through the empty slots; the path goes from the end to the start and ends with x = -1 */
static Point *puzzle_FindPath(int startX, int startY, int endX, int endY, Atom **slots)
{
    Point *swap;
    int x;
    int y;
    int i;
    int k;

    searchSlots = slots;
    if (!puzzle_IsOpen(endX, endY)) {
        return NULL;
    }
    searchList[0].x = startX;
    searchList[0].y = startY;
    listCount = 1;
    if (startX == endX && startY == endY) {
        searchList[1].x = -1;
        return searchList;
    }
    goalX = endX;
    goalY = endY;
    k = 0;
    for (y = 0; y < searchWidth; y++) {
        for (x = 0; x < searchHeight; x++) {
            visited[k++].x = -1;
        }
    }
    visited[startY * searchWidth + startX].x = -2;
    for (;;) {
        nextCount = 0;
        for (i = 0; i < listCount; i++) {
            x = searchList[i].x;
            y = searchList[i].y;
            if (puzzle_Visit(x - 1, y, x, y) || puzzle_Visit(x + 1, y, x, y) || puzzle_Visit(x, y - 1, x, y)
                || puzzle_Visit(x, y + 1, x, y)) {
                goto found;
            }
        }
        if (!nextCount) {
            break;
        }
        swap = searchNext;
        searchNext = searchList;
        searchList = swap;
        listCount = nextCount;
    }
    return NULL;
found:
    searchNext[0].x = endX;
    searchNext[0].y = endY;
    searchNext[1].x = x;
    searchNext[1].y = y;
    for (nextCount = 2; x != startX || y != startY; nextCount++) {
        searchNext[nextCount] = visited[y * searchWidth + x];
        x = searchNext[nextCount].x;
        y = searchNext[nextCount].y;
    }
    searchNext[nextCount].x = -1;
    return searchNext;
}

static int puzzle_IsOpen(int x, int y)
{
    if (x < searchWidth && y < searchHeight && x >= 0 && y >= 0) {
        Atom *atom = searchSlots[y * searchWidth + x];

        if (!atom || atom->appearing) {
            return 1;
        }
        return atom->removing != 0;
    }
    return 0;
}

static int puzzle_Visit(int x, int y, int fromX, int fromY)
{
    if (x == goalX && y == goalY) {
        return 1;
    }
    if (puzzle_IsOpen(x, y) && !puzzle_IsVisited(x, y)) {
        searchNext[nextCount].x = x;
        searchNext[nextCount].y = y;
        visited[y * searchWidth + x].x = fromX;
        visited[y * searchWidth + x].y = fromY;
        nextCount++;
    }
    return 0;
}

static int puzzle_IsVisited(int x, int y)
{
    return visited[y * searchWidth + x].x != -1;
}

static void puzzle_GameOver(void)
{
    if (SCENE_IsPlaying(&rotate)) {
        SCENE_StopAnim(&rotate);
    }
    finalScore = game->score * SCORE_FACTOR;
    lost = 1;
    puzzle_RemoveAllAtoms(game);
    lidOpen = 0;
    gameOver = 1;
    gameOverTime = 0.0f;
}

/* a special atom comes after 35 to 49 others */
static int puzzle_IsSpecialDue(void)
{
    if (game->created < nextSpecial) {
        return 0;
    }
    game->created = 0;
    nextSpecial = EVENT_RandomRange(SPECIAL_FIRST, SPECIAL_END);
    return 1;
}

static void puzzle_CheckEnd(void)
{
    if (!gameOver) {
        if (puzzle_HasNoMoves(game)) {
            puzzle_SpawnTurn(0);
        } else if (puzzle_IsGameOver(game)) {
            LABEL_Destroy(&levelLabel);
            LABEL_Destroy(&scoreLabel);
            puzzle_GameOver();
        }
    }
}

/* more colours mean fewer atoms of each */
static void puzzle_SpawnTurn(int appear)
{
    char count = 1;
    int i;

    switch (game->level) {
    case 1:
        count = 4;
        break;
    case 2:
        count = 3;
        break;
    case 3:
        count = 2;
        break;
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
        count = 1;
        break;
    }
    for (i = 0; i < count; i++) {
        puzzle_SpawnAtoms(game, appear, 0);
    }
    if (puzzle_IsSpecialDue()) {
        puzzle_SpawnAtoms(game, appear, 1);
    }
}

static int puzzle_IsOnBoard(int x, int y)
{
    return x >= 0 && x < SCENE_WIDTH && y >= 0 && y < SCENE_HEIGHT;
}

/* draws the way from the slot to the other one, or only finds out whether there is one */
static int puzzle_ShowPath(short from, short to, int draw)
{
    SurfaceDesc desc;
    Point *path;
    short i;

    to--;
    path = puzzle_FindPath(from % COLUMNS, from / COLUMNS, to % COLUMNS, to / COLUMNS, game->slots);
    foundPath = path;
    if (!path) {
        return 0;
    }
    if (!draw) {
        WINDRAW_FillRect(overlay.surface, NULL, WINDRAW_GetCompatibleColor(overlay.surface, 0));
        SCENE_InvalidateAnim(&overlay, NULL);
        return 1;
    }
    spline->count = 0;
    WINDRAW_FillRect(overlay.surface, NULL, WINDRAW_GetCompatibleColor(overlay.surface, 0));
    DRAW_LockSurface(overlay.surface, &desc);
    for (i = 0; path[i].x != -1; i++) {
        Vector3 point = puzzle_SlotTrack(path[i].y * COLUMNS + path[i].x);

        point.x -= OVERLAY_LEFT - 2;
        point.y -= OVERLAY_TOP + 8;
        PUZZLE3D_AddKey(spline, point, i * TRACK_STEP);
    }
    PUZZLE3D_width = OVERLAY_WIDTH;
    PUZZLE3D_height = OVERLAY_HEIGHT;
    PUZZLE3D_pitch = desc.pitch;
    PUZZLE3D_DrawSpline(spline, desc.pixels, spline->count * 10, (unsigned char)atomColors[selectedAtom->type].red,
        (unsigned char)atomColors[selectedAtom->type].green, (unsigned char)atomColors[selectedAtom->type].blue);
    WINDRAW_UnlockSurface(overlay.surface);
    SCENE_InvalidateAnim(&overlay, NULL);
    return 1;
}

static int puzzle_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        puzzle_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        puzzle_End();
        break;
    case EVENT_TICK:
        puzzle_Tick();
        break;
    case EVENT_MOUSE_DOWN:
        puzzle_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        puzzle_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        puzzle_AnimFinished((Anim *)event->data);
        break;
    case EVENT_MOUSE_MOVE:
        puzzle_MouseMove(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void puzzle_Begin(intptr_t data)
{
    short i;

    BITFONT_Load(&buttonFont, "Amerigo BT_10_b");
    BUTTON_Init();
    BUTTON_SetFont(&buttonFont);
    BUTTON_Create(BUTTON_HELP, 2, 1, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 726, 2, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BITFONT_Load(&textFont, "Amerigo BT_10_");
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, 0);
    LABEL_CreateInRect(&levelLabel, (Rect *)&levelRect, 0);
    selectedAtom = NULL;
    game = NULL;
    mask = NULL;
    spline = NULL;
    spline = PUZZLE3D_CreateSpline(TRACK_KEYS);
    gameOver = 0;
    gameOverTime = 0.0f;
    progress = 0.0f;
    finalScore = 0;
    puzzle_InitSlots();
    mask = PUZZLE3D_LoadTexture("mask");
    maskWidth = MASK_WIDTH;
    maskPixels = (short *)mask->pixels;
    for (i = 0; i < SLOTS; i++) {
        Vector3 screen = puzzle_SlotCentre(i);

        maskValue = i + 1;
        puzzle_FillMask((short)screen.x >> 2, (short)screen.y >> 2);
    }
    memset(&overlay, 0, sizeof(overlay));
    overlay.surface = DRAW_CreateSurface(OVERLAY_WIDTH, OVERLAY_HEIGHT);
    WINDRAW_FillRect(overlay.surface, NULL, WINDRAW_GetCompatibleColor(overlay.surface, 0));
    overlay.animated = 0;
    overlay.visible = 1;
    overlay.transparent = 1;
    overlay.flags = 0;
    overlay.hotspot = 0;
    SCENE_AddAnim(&overlay, OVERLAY_LEFT, OVERLAY_TOP, OVERLAY_Z);
    lidMoving = 0;
    lidOpen = 0;
    soundFading = 0;
    SCENE_AddAnim(&lid, 0, 0, LID_Z);
    MUSIC_Play("track20", 0);
}

/* marks every pixel of the mask that is connected with the point */
static void puzzle_FillMask(int x, int y)
{
    short *pixel = &maskPixels[y * maskWidth + x];

    while (*pixel != maskValue && *pixel) {
        *pixel = maskValue;
        puzzle_FillMask(x + 1, y);
        puzzle_FillMask(x - 1, y);
        puzzle_FillMask(x, y + 1);
        y--;
        pixel = &maskPixels[y * maskWidth + x];
    }
}

static void puzzle_End(void)
{
    puzzle_DestroyGame(game);
    LABEL_Destroy(&overlay);
    free(mask->pixels);
    free(mask);
    free(spline->keys);
    free(spline);
    DRAW_DestroyFont(&textFont);
    DRAW_DestroyFont(&buttonFont);
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&levelLabel);
}

static void puzzle_MouseMove(int hotspot, int x, int y)
{
    if (!lidMoving && lidOpen && game && puzzle_IsOnBoard(x, y) && selectedAtom) {
        short slot = ((short *)mask->pixels)[(y >> 2) * MASK_WIDTH + (x >> 2)];
        int value = slot;

        if (value != NOT_A_SLOT) {
            puzzle_ShowPath(selectedAtom->slot, slot, 1);
        }
    }
}

static void puzzle_MouseDown(int hotspot, int x, int y)
{
    Atom *atom;
    short slot;

    if (!lidMoving) {
        if (!lidOpen) {
            if (x > LID_LEFT && x < LID_RIGHT && y > LID_TOP && y < LID_BOTTOM) {
                SCENE_PlayAnim(&lid);
                lidMoving = 1;
            }
        } else if (game && puzzle_IsOnBoard(x, y)) {
            slot = ((short *)mask->pixels)[(y >> 2) * MASK_WIDTH + (x >> 2)];
            atom = puzzle_GetAtom(game, slot);
            WINDRAW_FillRect(overlay.surface, NULL, WINDRAW_GetCompatibleColor(overlay.surface, 0));
            SCENE_InvalidateAnim(&overlay, NULL);
            if (atom == NO_ATOM) {
                if (selectedAtom) {
                    puzzle_DeselectAtom(selectedAtom);
                    SCENE_PlayAnimClone(&drop1);
                    selectedAtom = NULL;
                    puzzle_FadeSoundOut();
                }
            } else if (atom && atom->appearing && !selectedAtom) {
                puzzle_DeselectAtom(NULL);
                selectedAtom = NULL;
            } else if (selectedAtom) {
                if (atom == selectedAtom) {
                    SCENE_PlayAnimClone(&drop1);
                    puzzle_DeselectAtom(selectedAtom);
                    selectedAtom = NULL;
                    puzzle_FadeSoundOut();
                } else if (selectedAtom->type == ATOM_GOLD || selectedAtom->type == ATOM_SILVER) {
                    puzzle_DeselectAtom(selectedAtom);
                    SCENE_PlayAnimClone(&drop1);
                    puzzle_FadeSoundOut();
                    selectedAtom = NULL;
                } else if (!atom) {
                    SCENE_PlayAnimClone(&drop2);
                    puzzle_Move(game, selectedAtom, slot, 0);
                    puzzle_FadeSoundOut();
                } else if (atom->appearing) {
                    SCENE_PlayAnimClone(&drop2);
                    puzzle_Move(game, selectedAtom, slot, 1);
                    puzzle_FadeSoundOut();
                }
            } else if (atom) {
                selectedAtom = atom;
                SCENE_PlayAnimClone(&pickup);
                puzzle_SelectAtom(selectedAtom);
                puzzle_FadeSoundIn();
            }
        }
    }
}

static void puzzle_FadeSoundIn(void)
{
    soundTime = 0.0f;
    soundFadingOut = 0;
    soundFading = 1;
    SCENE_PlayAnim(&rotate);
}

static void puzzle_FadeSoundOut(void)
{
    soundTime = 0.0f;
    soundFadingOut = 1;
    soundFading = 1;
}

static void puzzle_Move(AtomGame *board, Atom *atom, short slot, int replace)
{
    if (puzzle_ShowPath(atom->slot, slot, 0)) {
        int removed = puzzle_MoveAtom(game, selectedAtom, slot, replace);

        if (!removed) {
            puzzle_DeselectAtom(selectedAtom);
            selectedAtom = NULL;
            puzzle_HardenAtoms(game);
            puzzle_SpawnTurn(1);
            puzzle_CheckEnd();
        } else {
            puzzle_DeselectAtom(selectedAtom);
            selectedAtom = NULL;
            puzzle_AddScore(board, removed);
            SCENE_PlayAnimClone(&group);
            puzzle_CheckEnd();
        }
    }
}

static void puzzle_AddScore(AtomGame *board, unsigned int atoms)
{
    char text[TEXT_SIZE];
    unsigned int points = 0;
    int top = 0;

    if (atoms > 0) {
        points = atoms;
    }
    board->score += points;
    progress += points;
    if (progress > LEVEL_GOAL(board->level)) {
        if (board->level < LEVELS) {
            board->level++;
        } else {
            top = 1;
        }
        progress = 0.0f;
    }
    sprintf(text, "%s %d", LANGUAGE_GetText("puzzle:SCORE"), board->score * SCORE_FACTOR);
    LABEL_Print(&scoreLabel, &textFont, text, 0x101);
    PLAYER_ShowFrame(bottle.player, (int)(progress / LEVEL_GOAL(board->level) * BOTTLE_FRAMES));
    SCENE_InvalidateAnim(&bottle, NULL);
    if (top) {
        _snprintf(text, sizeof(text), "%s", LANGUAGE_GetText("puzzle:TOPLEVEL"));
    } else {
        sprintf(text, "%s %d", LANGUAGE_GetText("puzzle:LEVEL"), board->level);
    }
    LABEL_Print(&levelLabel, &textFont, text, 0x101);
}

static void puzzle_Tick(void)
{
    float delta;

    if (game) {
        delta = (unsigned int)RACEMENU_GetDelta(&stopwatch) * 0.1f;
        if (gameOver && !lidMoving) {
            gameOverTime += delta;
            if (gameOverTime > GAME_OVER_DELAY) {
                MSGDLG_Show(LANGUAGE_GetText("puzzle:GAMEOVER"), LANGUAGE_GetText("puzzle:LOOSE"), 1);
                HISCORE_SubmitScore(NULL, finalScore, NULL, NULL);
                SCENE_PlayAnim(&lid2);
                lidMoving = 1;
            }
        }
        if (selectedAtom) {
            Object3d *mesh;

            selectedAtom->mesh->scale.x =
                puzzle_SmoothNoise((unsigned int)RACEMENU_GetTime() * INVERSE(750.0f), 0.0f, 0.0f, 0.0f) * 0.25f
                + 0.75f;
            selectedAtom->mesh->scale.y =
                puzzle_SmoothNoise((unsigned int)RACEMENU_GetTime() * INVERSE(750.0f), 0.0f, 0.0f, 0.0f) * 0.25f
                + 0.75f;
            selectedAtom->mesh->scale.z =
                puzzle_SmoothNoise((unsigned int)RACEMENU_GetTime() * INVERSE(750.0f), 0.0f, 0.0f, 0.0f) * 0.25f
                + 0.75f;
            selectedAtom->mesh->rotation.x =
                puzzle_SmoothNoise((unsigned int)RACEMENU_GetTime() * 0.001f, 0.0f, 0.75f, 0.75f) * 35.0f;
            selectedAtom->mesh->rotation.z =
                puzzle_SmoothNoise((unsigned int)RACEMENU_GetTime() * -0.001f, 0.0f, 0.75f, 0.75f) * 35.0f;
            mesh = selectedAtom->mesh;
            mesh->rotation.y += puzzle_SmoothNoise((unsigned int)RACEMENU_GetTime() * 0.00125f, 0.0f, 0.75f, 0.75f);
            PUZZLE3D_UpdateMatrix(selectedAtom->mesh);
        }
        puzzle_UpdateGame(game, delta);
        puzzle_UpdateSound(delta);
    }
}

static void puzzle_UpdateSound(float delta)
{
    if (soundFading && soundTime <= SOUND_FADE_TIME) {
        float volume = soundTime * INVERSE(SOUND_FADE_TIME);

        if (soundFadingOut) {
            volume = 1.0f - volume;
        }
        volume *= MUSIC_GetSoundVolume();
        PLAYER_SetVolume(rotate.player, volume, 0);
        if (soundFadingOut) {
            soundTime += delta * 3.0f;
        } else {
            soundTime += delta;
        }
        if (soundTime >= SOUND_FADE_TIME && soundFadingOut) {
            soundFading = 0;
            SCENE_StopAnim(&rotate);
        }
    }
}

static void puzzle_AnimFinished(Anim *anim)
{
    if (anim == &lid) {
        SCENE_RemoveAnim(anim);
        puzzle_NewGame();
        lidOpen = 1;
        lidMoving = 0;
    }
    if (anim == &lid2) {
        puzzle_End();
        game = NULL;
        unused = 0;
        SCENE_RemoveAnim(anim);
        puzzle_Begin(0);
    }
}

static void puzzle_NewGame(void)
{
    if (game) {
        puzzle_DestroyGame(game);
    }
    if (!SCENE_IsAdded(&bottle))
        SCENE_AddAnim(&bottle, BOTTLE_LEFT, BOTTLE_TOP, BOTTLE_Z);
    game = puzzle_CreateGame();
    puzzle_AddScore(game, 0);
    lost = 0;
    nextSpecial = EVENT_RandomRange(SPECIAL_FIRST, SPECIAL_END);
    progress = 0.0f;
    finalScore = 0;
    puzzle_SpawnTurn(0);
    puzzle_SpawnTurn(0);
    selectedAtom = NULL;
    RACEMENU_ResetStopwatch(&stopwatch);
}

static void puzzle_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_HELP:
        HELP_Show();
        break;
    }
}

unsigned short PUZZLE_Rgb(unsigned char red, unsigned char green, unsigned char blue)
{
    return (unsigned short)((((((red & 0xf8) << 5) + (green & 0xfc))) << 3) + (blue >> 3));
}

/* adds two colours, each channel stopping at white */
unsigned short PUZZLE_AddColors(unsigned short first, unsigned short second)
{
    unsigned int a = EXPAND_565(first);
    unsigned int b = EXPAND_565(second);
    unsigned int sum = (a & 0xfefeff) + (b & 0xfefeff);

    sum |= 0x1010100 - ((sum & 0x1010100) >> 7);
    return (unsigned short)(((((sum >> 3) & 0x1f0000) | (sum & 0xfc00)) >> 2 | (sum & 0xf8)) >> 3);
}

void PUZZLE_DrawLine(int x0, int y0, int x1, int y1, unsigned short *pixels)
{
    unsigned short color = PUZZLE_Rgb(0xc0, 0, 0);
    int majorStep = PUZZLE3D_width;
    int minorStep = 1;
    int gradient;
    int x;
    int rows;
    int top;
    unsigned short *row;

    if (puzzle_Abs(x1 - x0) >= puzzle_Abs(y1 - y0)) {
        SWAP(x0, y0);
        SWAP(x1, y1);
        SWAP(majorStep, minorStep);
    }
    if (y0 > y1) {
        SWAP(x0, x1);
        SWAP(y0, y1);
    }
    if (y1 - y0 == 0)
        return;
    gradient = PUZZLE_FixedDiv(x1 - x0, y1 - y0);
    x = x0 + PUZZLE_FixedMul(gradient, (PUZZLE_FixedCeil(y0) << 16) - y0);
    top = PUZZLE_FixedCeil(y0);
    row = pixels + top * majorStep;
    for (rows = PUZZLE_FixedCeil(y1) - top; rows > 0; rows--) {
        int column = PUZZLE_FixedCeil(x) * minorStep;
        unsigned char coverage = (unsigned char)(x >> 8);
        unsigned char rest = (unsigned char)((1 - x) >> 8);

        row[column] = PUZZLE_AddColors(PUZZLE_Rgb(coverage, coverage, coverage), color);
        column -= minorStep;
        row[column] = PUZZLE_AddColors(PUZZLE_Rgb(rest, rest, rest), color);
        x += gradient;
        row += majorStep;
    }
}

static int puzzle_Abs(int value)
{
    return value >= 0 ? value : -value;
}

int PUZZLE_FixedDiv(int value, int divisor)
{

    if (divisor < 0x7fff)
        divisor = 0x7fff;
    return (int)((int64_t)value * (1 << 16) / divisor);
}

int PUZZLE_FixedMul(int first, int second)
{
    return (int)(((int64_t)first * second) >> 16);
}

int PUZZLE_FixedCeil(int value)
{
    return (value + 0xffff) >> 16;
}

void PUZZLE_DrawColorLine(int x0, int y0, int x1, int y1, unsigned short *pixels, int red, int green, int blue)
{
    unsigned short color = PUZZLE_Rgb(0x8b, 0x2f, 0x3f);
    int majorStep = PUZZLE3D_width;
    int minorStep = 1;
    int gradient;
    int x;
    int rows;
    int top;
    unsigned short *row;

    if (puzzle_Abs(x1 - x0) >= puzzle_Abs(y1 - y0)) {
        SWAP(x0, y0);
        SWAP(x1, y1);
        SWAP(majorStep, minorStep);
    }
    if (y0 > y1) {
        SWAP(x0, x1);
        SWAP(y0, y1);
    }
    if (y1 - y0 == 0)
        return;
    gradient = PUZZLE_FixedDiv(x1 - x0, y1 - y0);
    x = x0 + PUZZLE_FixedMul(gradient, (PUZZLE_FixedCeil(y0) << 16) - y0);
    top = PUZZLE_FixedCeil(y0);
    row = pixels + top * majorStep;
    for (rows = PUZZLE_FixedCeil(y1) - top; rows > 0; rows--) {
        int column = PUZZLE_FixedCeil(x) * minorStep;
        int coverage = ((x >> 8) & 0xff) >> 1;
        int rest = ((unsigned char)(1 - (x >> 8))) >> 1;

        row[column] =
            PUZZLE_AddColors(PUZZLE_Rgb((coverage * red) >> 16, (coverage * green) >> 16, (coverage * blue) >> 16),
                color);
        column -= minorStep;
        row[column] =
            PUZZLE_AddColors(PUZZLE_Rgb((rest * red) >> 16, (rest * green) >> 16, (rest * blue) >> 16), color);
        x += gradient;
        row += majorStep;
    }
}

void PUZZLE_DrawColorLine555(int x0, int y0, int x1, int y1, unsigned short *pixels, int red, int green, int blue)
{
    unsigned short color = PUZZLE_Rgb(0x8b, 0x2f, 0x3f);
    int majorStep = PUZZLE3D_width;
    int minorStep = 1;
    int gradient;
    int x;
    int rows;
    int top;
    unsigned short *row;

    if (puzzle_Abs(x1 - x0) >= puzzle_Abs(y1 - y0)) {
        SWAP(x0, y0);
        SWAP(x1, y1);
        SWAP(majorStep, minorStep);
    }
    if (y0 > y1) {
        SWAP(x0, x1);
        SWAP(y0, y1);
    }
    if (y1 - y0 == 0)
        return;
    gradient = PUZZLE_FixedDiv(x1 - x0, y1 - y0);
    x = x0 + PUZZLE_FixedMul(gradient, (PUZZLE_FixedCeil(y0) << 16) - y0);
    top = PUZZLE_FixedCeil(y0);
    row = pixels + top * majorStep;
    for (rows = PUZZLE_FixedCeil(y1) - top; rows > 0; rows--) {
        int column = PUZZLE_FixedCeil(x) * minorStep;
        int coverage = ((x >> 8) & 0xff) >> 1;
        int rest = ((unsigned char)(1 - (x >> 8))) >> 1;
        unsigned short mixed;

        mixed = PUZZLE_AddColors(PUZZLE_Rgb((coverage * red) >> 16, (coverage * green) >> 16, (coverage * blue) >> 16),
            color);
        row[column] = (unsigned short)TO_555((short)mixed);
        mixed = PUZZLE_AddColors(PUZZLE_Rgb((rest * red) >> 16, (rest * green) >> 16, (rest * blue) >> 16), color);
        column -= minorStep;
        row[column] = (unsigned short)TO_555((short)mixed);
        x += gradient;
        row += majorStep;
    }
}
