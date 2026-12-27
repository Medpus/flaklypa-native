#include "games/mountain.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "engine/animseq.h"
#include "engine/bitfont.h"
#include "engine/config.h"
#include "engine/debug.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/fixes.h"
#include "engine/game.h"
#include "engine/imgupdt.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/package.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/player.h"
#include "engine/print.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/progress.h"
#include "menus/tournament.h"
#include "racing/blit.h"
#include "racing/race.h"

#define VIEW_WIDTH 640
#define VIEW_HEIGHT 480
#define TILE_SIZE 32
#define VISIBLE_COLUMNS (VIEW_WIDTH / TILE_SIZE)
#define VISIBLE_ROWS (VIEW_HEIGHT / TILE_SIZE)
#define VISIBLE_CELLS (VISIBLE_COLUMNS * VISIBLE_ROWS)
#define NO_TILE (-1)
#define MAP_NAME_SIZE 64
#define MAX_LINKS 4
#define LINE_LINKS 2
#define DIFFICULTIES 3
#define EASY 0
#define MEDIUM 1
#define HARD 2
#define RIDER_OUTLINE 5
#define VEHICLE_OUTLINE 6
#define ANIM_QUEUE_SIZE 16
#define SLOTS 3
#define PARTS 2
#define PANEL_HEIGHT 80
#define PANEL_KEY_COLOR 0xff00
#define FRAME_TRIM 3
/* The outline segments 1 and 2 are at the back of the rider */
#define BACK_SEGMENTS_END 3
#define LIVES 3
#define TOURNAMENT_LIVES 1
#define TEXTURE_WIDTH 256
#define TEXTURE_HEIGHT 512
#define TRUCK_SPEED 10.0f
#define WALKER_SPEED 2.2f
#define MIN_SPEED_X 200.0f
#define SOUND_COPIES 20
#define JUMP_PATH_LENGTH 300
#define JUMP_PATH_RATE 20.0f
#define BUFFER_COUNT 3
#define TIMER_INTERVAL 66
#define REDRAW_FRAMES 2
#define GAME_SPEED 300
#define SPEED_UNIT (gameSpeed / 10.0f)
#define SLOW_SPEED 7.0f
#define NORMAL_SPEED 14.0f
#define FAST_SPEED 21.0f
#define ACCELERATION 0.5f
#define GRAVITY 29.0f
#define JUMP_SPEED 12.5f
#define GRAVITY_STEPS 20.0f
#define TURN_SPEED 0.1f
#define BACK_ANGLE 4.71238899f
#define UP_TIME 1000
#define PI 3.14159274f
#define PIVOT_SCALE 0.6f
#define VEHICLE_SCALE 0.75f
#define WALKER_ANGLE (-1.5707964f)
#define WALKER_OFFSET 60.0f
#define CAMERA_MARGIN_X 20
#define CAMERA_MARGIN_Y 50
#define SOUND_NEAR 350.0f
#define SOUND_RANGE 900.0f
#define SOUND_SILENT 99.0f
#define AIR_VOLUME (-30)
#define AIR_HEIGHT 10.0f
#define GROUND_SNAP 750
#define LAUNCH_ANGLE 0.2f
#define OUTLINE_ROTATION 1.57
#define SLOW_PITCH 0.84f
#define SLOW_PITCH_DROP 0.16f
#define FAST_PITCH 1.5f
#define FAST_PITCH_RISE 0.5f
#define SAME_SLOTS_FACTOR 10
#define DIFFERENT_SLOTS_BONUS 1500
#define OTHER_SLOTS_BONUS 500
#define LINE_SIGNATURE_LENGTH 18
#define ITEM_SIGNATURE_LENGTH 24

enum {
    BUTTON_HELP = 32,
    BUTTON_EXIT,
    BUTTON_EASY = 111,
    BUTTON_MEDIUM,
    BUTTON_HARD,
    BUTTON_START,
    BUTTON_NEXT_LEVEL = 201,
    BUTTON_PREVIOUS_LEVEL
};

enum {
    NODE_CHECKPOINT = 1,
    NODE_START,
    NODE_FINISH,
    NODE_TRUCK_TRIGGER,
    NODE_TRUCK,
    NODE_WALKER_TRIGGER,
    NODE_WALKER
};

enum {
    VEHICLE_TRUCK,
    VEHICLE_WALKER
};

enum {
    SIDE_ON = 1,
    SIDE_BEFORE,
    SIDE_AFTER
};

enum {
    CRASH_NONE,
    CRASH_FORWARD,
    CRASH_BACKWARD
};

enum {
    FORMAT_RGB565 = 3
};

enum {
    PART_FILM,
    PART_DINGS
};

enum {
    PAUSED_ROLL_SOUND = 1,
    PAUSED_GROUND_SOUND = 2,
    PAUSED_AIR_SOUND = 4
};

typedef struct {
    float x;
    float y;
} FloatPoint;

typedef struct {
    FloatPoint start;
    FloatPoint end;
} Segment;

typedef struct Line Line;

typedef struct {
    float x;
    float y;
    int type;
    int linkCount;
    int outCount;
    int inCount;
    int links[MAX_LINKS];
    Line *out[LINE_LINKS];
    Line *in[LINE_LINKS];
} Node;

struct Line {
    Node *from;
    Node *to;
    float directionX;
    float directionY;
    float normalX;
    float normalY;
    float friction;
    float elasticity;
    float angle;
    int unused;
};

typedef struct {
    float x;
    float y;
    float speed;
    float startSpeed;
    int type;
    Player *player;
    Player *crashPlayer;
    int hit;
    Surface *surface;
    float angle;
    Node *start;
    Node *trigger;
    int active;
    Line *line;
    Texture texture;
    Segment outline[VEHICLE_OUTLINE];
    const Segment *shape;
    Sound *sound;
} Vehicle;

typedef struct {
    int x;
    int y;
    int type;
    Rect bounds;
    int unused;
    int phase;
    int visible;
} Item;

typedef struct {
    int unused1[2];
    int layers;
    int columns;
    int rows;
    char unused2[132];
    char tileset[68];
} LevelHeader;

typedef struct {
    Surface *surface;
    int unused;
} Tile;

typedef struct {
    Rect rect;
    Surface *surface;
} Cell;

typedef struct {
    int columns;
    int rows;
    int width;
    int height;
    int startX;
    int finishX;
    int tileCount;
    Tile **tiles;
    short *background;
    short *ground;
    short *front;
    short *scenery;
    int cameraX;
    int cameraY;
    int unused1[2];
    Surface *tileset;
    int itemCount;
    Item *items;
    int nodeCount;
    Node *nodes;
    int lineCount;
    Line *lines;
    int unused2;
    int vehicleCount;
    Vehicle *vehicles;
    int *trucks;
    int truckCount;
    int nextTruck;
    int *walkers;
    int walkerCount;
    int nextWalker;
    Line *startLine;
    int cellCount;
    Cell cells[VISIBLE_CELLS];
} Level;

typedef struct {
    Player *player;
    int loop;
} QueuedAnim;

typedef struct {
    float x;
    float y;
    float speedX;
    float speedY;
    int unused1[2];
    float acceleration;
    float jumpSpeed;
    float jumpTime;
    float mass;
    int jumping;
    int airborne;
    int ducking;
    int standUp;
    int crashed;
    int crashStarted;
    int crash;
    int width;
    int height;
    int pivotX;
    int pivotY;
    int unused2;
    Line *line;
    Line *checkpoint;
    int unused3[2];
    int unused4;
    int upTime;
    int started;
    int finished;
    int startTime;
    int finishTime;
    int score;
    int lives;
    int collected[SLOTS];
    int bonus;
    int parts[PARTS];
    int slots[SLOTS];
    Surface *surface;
    Player *current;
    int unused5;
    Player *cyclePlayer;
    Player *inAirPlayer;
    Player *jumpPlayer;
    Player *landPlayer;
    Player *duckPlayer;
    int unused6[2];
    Player *crashForwardPlayer;
    Player *crashBackwardPlayer;
    float angle;
    float launchAngle;
    Texture texture;
    int unused7;
    QueuedAnim queue[ANIM_QUEUE_SIZE];
    int lastAnim;
    int currentAnim;
    Segment outline[RIDER_OUTLINE];
    Sound *rollSound;
    Sound *airSound;
    Sound *jumpSound;
    Sound *groundSound;
    int jumped;
} Rider;

typedef struct {
    int frames;
    int size;
    char image[256];
    int once;
    float speed;
    int points;
    int counter;
    int part;
    int slot;
    char soundName[64];
    Sound *sound;
    Surface *surface;
} ItemType;

typedef struct {
    int used;
    Sound sound;
} SoundCopy;

static int mountain_HandleEvent(Event *event);
static void mountain_Pause(void);
static void mountain_Resume(void);
static void mountain_Draw(void);
static int mountain_DrawItem(int x, int y, ItemType *type, int phase);
static void mountain_DrawRider(void);
static int mountain_IsQueueEmpty(Rider *unused);
static int mountain_NextAnim(Rider *unused);
static void mountain_RestoreTiles(void);
static void mountain_ClampCamera(Level *map);
static void mountain_DrawVehicles(void);
static void mountain_Begin(intptr_t data);
static int mountain_AllocJumpPath(void);
static void mountain_StartLevel(void);
static void mountain_SelectLevel(void);
static void mountain_ClearSoundCopies(void);
static void mountain_StartRun(void);
static void mountain_ReleaseSoundCopies(void);
static void mountain_ShowLives(void);
static void mountain_ResetVehicles(void);
static void mountain_ReloadMap(void);
static int mountain_ReadRLE(void *buffer, int size, int count, File *file, int *run);
static Level *mountain_LoadLevel(char *mapPath, char *lineFilePath, char *itemFilePath);
static void mountain_InitLine(Line *line);
static int mountain_ValidateMap(Level *map);
static void mountain_CreateVehicles(Level *map, int key);
static void mountain_ConvertColors(int format);
static void mountain_CreateTiles(Level *map);
static Tile *mountain_AllocTile(void);
static void mountain_ResetRider(void);
static void mountain_ClearQueue(void);
static void mountain_PlayAnim(Player *player, int loop);
static int mountain_QueueAnim(Player *player, int loop);
static int mountain_IsQueueFull(Rider *unused);
static Unrounded mountain_GetLineY(Line *line, float x);
static Rider *mountain_CreateRider(char *name);
static void mountain_FreeLevel(void);
static void mountain_FreeRider(void);
static void mountain_SetupScreen(void);
static void mountain_End(void);
static void mountain_FreeJumpPath(void);
static void mountain_RestoreScreen(void);
static void mountain_ShowMenu(void);
static void mountain_Tick(void);
static void mountain_ReleaseSounds(void);
static void mountain_CollectItems(void);
static void mountain_AddScore(int points);
static void mountain_PlaySoundCopy(Sound *sound, int loop);
static int mountain_TouchesItem(Item *item, Rider *racer);
static int mountain_SegmentHitsRect(Segment *segment, Rect *rect);
static Unrounded mountain_GetSegmentX(float x, float y, float dx, float dy, float atY);
static Unrounded mountain_GetSegmentY(float x, float y, float dx, float dy, float atX);
static int mountain_RectContains(Rect *rect, FloatPoint *point);
static void mountain_AddSlot(int slot);
static void mountain_CheckSlots(void);
static void mountain_UpdateCamera(void);
static void mountain_UpdateAcceleration(void);
static void mountain_Jump(void);
static void mountain_BuildJumpPath(void);
static int mountain_UpdateRider(void);
static float mountain_GetJumpHeight(float time);
static int mountain_GameOver(void);
static int mountain_LoseLife(void);
static int mountain_TurnsUpwards(float x, float y, float previousX, float previousY);
static float mountain_GetSpeed(void);
static void mountain_AlignSpeed(void);
static int mountain_GetLineSide(Line *line, float x);
static void mountain_UpdateRiderOutline(void);
static void mountain_Rotate(FloatPoint *dest, const FloatPoint *source, float cosine, float sine);
static int mountain_CheckCrash(void);
static void mountain_UpdateVehicleOutline(Vehicle *vehicle);
static int mountain_SegmentsIntersect(Segment *a, Segment *b);
static int mountain_IsOnSegment(Segment *segment, float x, float y);
static int mountain_HitsStamp(int x1, int y1, int x2, int y2);
static void mountain_StampCell(Cell *cell);
static int mountain_Limit(int value, int max);
static void mountain_UpdateVehicles(void);
static void mountain_Coast(void);
static void mountain_SetSpeed(float speed);
static void mountain_Brake(void);
static void mountain_SpeedUp(void);
static void mountain_LimitSpeed(void);
static void mountain_Duck(void);
static void mountain_SaveResult(void);
static int mountain_CheckFinish(void);
static void mountain_UpdateLabels(void);
static float mountain_GetProgress(void);
static Unrounded mountain_GetTime(void);
static Unrounded mountain_GetFinishTime(void);
static void mountain_KeyPress(int key);
static void mountain_Timer(int id, intptr_t data);
static void mountain_MouseDown(int hotspot, int x, int y);
static void mountain_RightMouseDown(int hotspot, int x, int y);
static void mountain_ButtonClick(int button, int x, int y);
static int mountain_Wrap(int value, int count, int step);

static ClipRect clipRect = {0, 0, VIEW_WIDTH - 1, VIEW_HEIGHT - 1};
static Segment ridingOutline[RIDER_OUTLINE] = {{{0.0f, 0.0f}, {0.0f, -30.0f}}, {{0.0f, -30.0f}, {35.0f, -57.0f}},
    {{35.0f, -57.0f}, {65.0f, -30.0f}}, {{65.0f, -30.0f}, {65.0f, 0.0f}}, {{65.0f, 0.0f}, {0.0f, 0.0f}}};
static Segment duckingOutline[RIDER_OUTLINE] = {{{0.0f, 0.0f}, {0.0f, -30.0f}}, {{0.0f, -30.0f}, {50.0f, -45.0f}},
    {{50.0f, -45.0f}, {65.0f, -30.0f}}, {{65.0f, -30.0f}, {65.0f, 0.0f}}, {{65.0f, 0.0f}, {0.0f, 0.0f}}};
static Segment jumpingOutline[RIDER_OUTLINE] = {{{0.0f, 0.0f}, {0.0f, -30.0f}}, {{0.0f, -30.0f}, {30.0f, -65.0f}},
    {{30.0f, -65.0f}, {65.0f, -30.0f}}, {{65.0f, -30.0f}, {65.0f, 0.0f}}, {{65.0f, 0.0f}, {0.0f, 0.0f}}};
static Segment truckOutline[VEHICLE_OUTLINE] = {{{-25.0f, 0.0f}, {-22.0f, -40.0f}}, {{-22.0f, -40.0f}, {-8.0f, -70.0f}},
    {{-8.0f, -70.0f}, {45.0f, -70.0f}}, {{45.0f, -70.0f}, {50.0f, -45.0f}}, {{50.0f, -45.0f}, {162.0f, -45.0f}},
    {{162.0f, -45.0f}, {167.0f, 0.0f}}};
static Segment walkerOutline[VEHICLE_OUTLINE] = {{{20.0f, 35.0f}, {20.0f, -40.0f}}, {{20.0f, -40.0f}, {28.0f, -70.0f}},
    {{28.0f, -70.0f}, {45.0f, -70.0f}}, {{45.0f, -70.0f}, {50.0f, -45.0f}}, {{50.0f, -45.0f}, {50.0f, -45.0f}},
    {{50.0f, -45.0f}, {50.0f, 35.0f}}};

static int inMenu = 1;
static float scoreFactors[DIFFICULTIES] = {0.75f, 1.0f, 1.25f};
static char mapNames[DIFFICULTIES][MAP_NAME_SIZE] = {"dritenkelt2", "middels2", "new_level10"};
static Anim startInterface = {"Start interface", 0, 1, 1, 0, 0, 200, 162, 1};
static Anim originalStartInterface = {"nonepressed", 0, 1, 1, 0, 0, 200, 200, 1};
static Anim panel = {"interface", 0, 1};
static Anim lifeIcons[LIVES] = {
    {"solanhead", 0, 1, 1, 0, 0, 240, 26},
    {"solanhead", 0, 1, 1, 0, 0, 294, 26},
    {"solanhead", 0, 1, 1, 0, 0, 349, 26},
};
static Anim slotAnims[SLOTS] = {
    {"", 0, 1, 1, 0, 0, 98, 32},
    {"", 0, 1, 1, 0, 0, 134, 32},
    {"", 0, 1, 1, 0, 0, 170, 32},
};
static char *slotNames[SLOTS] = {"propell", "brev", "avis"};
static int collectLimits[SLOTS] = {100, 3, 3};
static int collectBonuses[SLOTS] = {1000, 2000, 3000};
static int scoreLimits[HISCORE_LEVELS] = {2500, 5000, 10000, 15000};
static ItemType itemTypes[] = {
    {32, 32, "cup", 0, 1.0f, 100, -1, -1, -1, "pickup1"},
    {32, 32, "coin", 0, 1.0f, 25, -1, -1, -1, "pickup2"},
    {32, 32, "film", 0, 1.0f, 0, -1, PART_FILM, -1, "pickup2"},
    {32, 32, "dings", 0, 1.0f, 0, -1, PART_DINGS, -1, "pickup2"},
    {32, 32, "slot1", 0, 1.0f, 200, -1, -1, 0, "pickup3"},
    {32, 32, "slot2", 0, 1.0f, 150, -1, -1, 1, "pickup3"},
    {32, 32, "slot3", 0, 1.0f, 100, -1, -1, 2, "pickup3"},
};

Scene MOUNTAIN_scene = {SCENE_SUBGAME, "mountain", "town", "mountain:NAME", NULL, {0, 0, VIEW_WIDTH, VIEW_HEIGHT},
    mountain_HandleEvent, SCENE_HIDES_CURSOR | SCENE_SHOWS_LOADING};

static int now;
static int lastTime;
static char walkName[256];
static Rider *rider;
static Anim timeLabel;
static Anim gameOverLabel;
static Progress *progressBar;
static Anim mediumLabel;
static Font font;
static Ini *maps;
static Level *level;
static Anim titleLabel;
static Anim startLabel;
static Anim scoreLabel;
static Surface *target;
static unsigned short keyColor;
static float frameTime;
static int pausedSounds;
static int gameSpeed;
static char itemFileName[64];
static char lineFileName[64];
static int collisionStamp;
static Rider *player;
static char levelPath[MAX_PATH];
static int groundSnap;
static float *jumpPath;
static char linePath[MAX_PATH];
static SoundCopy soundCopies[SOUND_COPIES];
static char itemPath[MAX_PATH];
static char crashName[260];
static Anim easyLabel;
static int inJumpAnim;
static int beginTime;
static int redrawFrames;
static int soundMode;
static Anim hardLabel;
static Sound *fanfare;
static int difficulty;
static int loadedDifficulty;
static int loadedLevel;
static int levelIndex;
static int *collisionMap;
static int ticks;
static Timer *ticker;
static int running;
static char backdrop[4];

static int mountain_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        mountain_Begin(event->data);
        break;
    case EVENT_TIMER:
        mountain_Timer(event->position, event->data);
        break;
    case EVENT_END_SCENE:
        mountain_End();
        break;
    case EVENT_KEY_PRESS:
        mountain_KeyPress(event->position);
        break;
    case EVENT_MOUSE_DOWN:
        mountain_MouseDown(event->hotspot, EVENT_X(event), HIWORD(event->position));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        mountain_RightMouseDown(event->hotspot, EVENT_X(event), HIWORD(event->position));
        break;
    case EVENT_TICK:
        mountain_Tick();
        break;
    case EVENT_BUTTON_CLICK:
        mountain_ButtonClick(event->hotspot, EVENT_X(event), HIWORD(event->position));
        break;
    case EVENT_DIALOG_OPEN:
        mountain_Pause();
        break;
    case EVENT_DIALOG_CLOSE:
        mountain_Resume();
        break;
    }
    return 0;
}

static void mountain_Pause(void)
{
    Rect rect = {0, 0, VIEW_WIDTH, PANEL_HEIGHT};

    if (inMenu)
        return;
    LABEL_Create(&gameOverLabel, 0, 0, VIEW_WIDTH, VIEW_HEIGHT, 1);
    target = gameOverLabel.surface;
    mountain_Draw();
    WINDRAW_FillRect(gameOverLabel.surface, &rect, PANEL_KEY_COLOR);
    if (rider) {
        pausedSounds = 0;
        if (SOUND_IsPlaying(rider->rollSound)) {
            SOUND_Stop(rider->rollSound);
            pausedSounds |= PAUSED_ROLL_SOUND;
        }
        if (rider->groundSound && SOUND_IsPlaying(rider->groundSound)) {
            SOUND_Stop(rider->groundSound);
            pausedSounds |= PAUSED_GROUND_SOUND;
        }
        if (rider->airSound && SOUND_IsPlaying(rider->airSound)) {
            SOUND_Stop(rider->airSound);
            pausedSounds |= PAUSED_AIR_SOUND;
        }
    }
}

static void mountain_Resume(void)
{
    if (SCENE_IsAdded(&gameOverLabel))
        LABEL_Destroy(&gameOverLabel);
    if (rider) {
        if (pausedSounds & PAUSED_ROLL_SOUND)
            SCENE_PlaySound(rider->rollSound, 1);
        if (pausedSounds & PAUSED_GROUND_SOUND)
            SCENE_PlaySound(rider->groundSound, 1);
        if (rider->airSound && (pausedSounds & PAUSED_AIR_SOUND))
            SCENE_PlaySound(rider->airSound, 1);
    }
}

static void mountain_Draw(void)
{
    int col;
    SurfaceDesc desc;
    int scrollY;
    Surface *surface;
    int tileX;
    int tileY;
    short *foreground;
    short *sceneryTile;
    short *ground;
    SurfaceDesc destDesc;
    int index;
    int scrollX;
    int screenX;
    short *backTiles;
    int firstX;
    Tile *tile;
    int gridLine;
    int n;
    int drawnY;
    int tileRow;

    if (!level)
        return;
    mountain_RestoreTiles();
    mountain_ClampCamera(level);
    scrollX = level->cameraX - VIEW_WIDTH / 4;
    scrollY = level->cameraY - VIEW_HEIGHT / 2;
    col = scrollX / TILE_SIZE;
    tileRow = scrollY / TILE_SIZE;
    tileX = scrollX % TILE_SIZE;
    tileY = scrollY % TILE_SIZE;
    index = tileRow * level->columns + col;
    firstX = -tileX;
    drawnY = -tileY;
    level->cellCount = 0;
    for (gridLine = 0; gridLine <= VISIBLE_ROWS; gridLine++) {
        screenX = firstX;
        backTiles = level->background + index;
        sceneryTile = level->scenery + index;
        ground = level->ground + index;
        for (n = 0; n <= VISIBLE_COLUMNS; n++) {
            if (*backTiles >= 0 && *backTiles < level->tileCount) {
                tile = level->tiles[*backTiles];
                if (tile) {
                    surface = tile->surface;
                    if (surface)
                        DRAW_BltClipped(target, screenX, drawnY, surface, 0);
                }
            }
            if (*sceneryTile >= 0 && *sceneryTile < level->tileCount) {
                tile = level->tiles[*sceneryTile];
                if (tile) {
                    surface = tile->surface;
                    if (surface)
                        DRAW_BltClipped(target, screenX, drawnY, surface, 1);
                }
            }
            if (*ground >= 0 && *ground < level->tileCount) {
                tile = level->tiles[*ground];
                level->cells[level->cellCount].surface = NULL;
                if (tile) {
                    surface = tile->surface;
                    if (surface) {
                        DRAW_BltClipped(target, screenX, drawnY, surface, 1);
                        level->cells[level->cellCount].surface = surface;
                    }
                }
                level->cells[level->cellCount].rect.left = (col + n) * TILE_SIZE;
                level->cells[level->cellCount].rect.top = (tileRow + gridLine) * TILE_SIZE;
                level->cells[level->cellCount].rect.right = level->cells[level->cellCount].rect.left + TILE_SIZE;
                level->cells[level->cellCount].rect.bottom = level->cells[level->cellCount].rect.top + TILE_SIZE;
                level->cellCount++;
            }
            backTiles++;
            sceneryTile++;
            ground++;
            screenX += TILE_SIZE;
        }
        index += level->columns;
        drawnY += TILE_SIZE;
    }
    mountain_DrawRider();
    DRAW_LockSurface(rider->surface, &desc);
    DRAW_LockSurface(target, &destDesc);
    rider->texture.pixels = desc.pixels;
    BLIT_DrawPivoted(destDesc.pixels, &rider->texture, rider->x - scrollX, rider->y - scrollY, rider->angle,
        PIVOT_SCALE, destDesc.pitch / 2, &clipRect);
    WINDRAW_UnlockSurface(rider->surface);
    WINDRAW_UnlockSurface(target);
    mountain_DrawVehicles();
    for (n = 0; n < level->itemCount; n++) {
        if (level->items[n].type < LENGTH(itemTypes) && level->items[n].visible)
            mountain_DrawItem(level->items[n].x - scrollX, level->items[n].y - scrollY,
                &itemTypes[level->items[n].type], level->items[n].phase);
    }
    index = tileRow * level->columns + col;
    firstX = -tileX;
    drawnY = -tileY;
    for (gridLine = 0; gridLine <= VISIBLE_ROWS; gridLine++) {
        screenX = firstX;
        foreground = level->front + index;
        for (n = 0; n <= VISIBLE_COLUMNS; n++) {
            if (*foreground >= 0 && *foreground < level->tileCount) {
                tile = level->tiles[*foreground];
                if (tile) {
                    surface = tile->surface;
                    if (surface)
                        DRAW_BltClipped(target, screenX, drawnY, surface, 1);
                }
            }
            foreground++;
            screenX += TILE_SIZE;
        }
        index += level->columns;
        drawnY += TILE_SIZE;
    }
}

static int mountain_DrawItem(int x, int y, ItemType *type, int phase)
{
    int finished = 0;
    int frame;

    if (!type) {
        return 0;
    } else {
        frame = ticks - phase;
        if (frame < 0)
            frame = 0;
        frame = (int)(frame * type->speed);
        if (type->once) {
            if (frame >= type->frames) {
                frame = type->frames - 1;
                finished = 1;
            }
        } else {
            frame %= type->frames;
        }
        x -= ANIMSEQ_Divide(type->size, 2);
        y -= type->size / 2;
        DRAW_BltRectClipped(WINDRAW_GetBackBuffer(), type->surface, frame * type->size, 0, x, y, type->size, type->size,
            1);
        return finished;
    }
}

static void mountain_DrawRider(void)
{
    int slot;
    SurfaceDesc surfaceDesc;

    if (mountain_IsQueueEmpty(rider))
        return;
    slot = rider->currentAnim % ANIM_QUEUE_SIZE;
    DRAW_LockSurface(rider->surface, &surfaceDesc);
    PLAYER_UpdateDirect(rider->queue[slot].player, 0, 0, &surfaceDesc);
    WINDRAW_UnlockSurface(rider->surface);
    if (rider->queue[slot].loop)
        return;
    if (PLAYER_GetFrame(rider->queue[slot].player) == PLAYER_GetFrameCount(rider->queue[slot].player) - 1) {
        PLAYER_Stop(rider->queue[slot].player);
        if (mountain_NextAnim(rider)) {
            slot = rider->currentAnim % ANIM_QUEUE_SIZE;
            PLAYER_StartDirect(rider->queue[slot].player);
            PLAYER_GotoFrame(rider->queue[slot].player, 0);
        }
    }
}

static int mountain_IsQueueEmpty(Rider *unused)
{
    if (rider->lastAnim < rider->currentAnim)
        return 1;
    else
        return 0;
}

static int mountain_NextAnim(Rider *unused)
{
    rider->currentAnim++;
    if (mountain_IsQueueEmpty(rider))
        return 0;
    else
        return 1;
}

static void mountain_RestoreTiles(void)
{
    int columns;
    SurfaceDesc desc;
    int j;
    int rowCount;
    int k;
    int index;
    Tile *tile;

    if (!level)
        return;
    DRAW_GetSurfaceDesc(level->tileset, &desc);
    columns = desc.width / TILE_SIZE;
    rowCount = desc.height / TILE_SIZE;
    index = 0;
    for (j = 0; j < rowCount; j++) {
        for (k = 0; k < columns; k++) {
            tile = level->tiles[index];
            if (DRAW_IsLost(tile->surface) && WINDRAW_RestoreSurface(tile->surface) >= 0) {
                WINDRAW_RestoreSurface(tile->surface);
                DRAW_BltRect(tile->surface, level->tileset, k * TILE_SIZE, j * TILE_SIZE, 0, 0, TILE_SIZE, TILE_SIZE,
                    0);
                WINDRAW_SetColorKey(tile->surface, keyColor);
            }
            index++;
        }
    }
}

static void mountain_ClampCamera(Level *map)
{
    if (map->cameraX < VIEW_WIDTH / 2)
        map->cameraX = VIEW_WIDTH / 2;
    else if (map->cameraX >= map->width - VIEW_WIDTH / 2)
        map->cameraX = map->width - VIEW_WIDTH / 2;
    if (map->cameraY < VIEW_HEIGHT / 2)
        map->cameraY = VIEW_HEIGHT / 2;
    else if (map->cameraY >= map->height - VIEW_HEIGHT / 2)
        map->cameraY = map->height - VIEW_HEIGHT / 2;
}

static void mountain_DrawVehicles(void)
{
    SurfaceDesc desc;
    int scrollY;
    SurfaceDesc screenDesc;
    int scrollX;
    int n;

    DRAW_LockSurface(WINDRAW_GetBackBuffer(), &screenDesc);
    scrollX = level->cameraX - VIEW_WIDTH / 4;
    scrollY = level->cameraY - VIEW_HEIGHT / 2;
    for (n = 0; n < level->vehicleCount; n++) {
        if (!level->vehicles[n].active)
            continue;
        DRAW_LockSurface(level->vehicles[n].surface, &desc);
        level->vehicles[n].texture.pixels = desc.pixels;
        if (!level->vehicles[n].type)
            BLIT_DrawPivoted(screenDesc.pixels, &level->vehicles[n].texture, level->vehicles[n].x - scrollX,
                level->vehicles[n].y - scrollY, level->vehicles[n].angle, PIVOT_SCALE, screenDesc.pitch / 2, &clipRect);
        else
            BLIT_DrawPivoted(screenDesc.pixels, &level->vehicles[n].texture, level->vehicles[n].x - scrollX,
                level->vehicles[n].y - scrollY + WALKER_OFFSET, WALKER_ANGLE, VEHICLE_SCALE, screenDesc.pitch / 2,
                &clipRect);
        WINDRAW_UnlockSurface(level->vehicles[n].surface);
    }
    WINDRAW_UnlockSurface(WINDRAW_GetBackBuffer());
}

static void mountain_Begin(intptr_t data)
{
    int unused;
    int pages;
    int i;

    mountain_SetupScreen();
    maps = GAME_isOriginal ? NULL : INI_Load(SCENE_GetPath("maps.ini"));
    unused = 0;
    (void)unused;
    loadedDifficulty = -1;
    loadedLevel = -1;
    difficulty = 1;
    levelIndex = 0;
    level = NULL;
    player = NULL;
    collisionMap = malloc(VIEW_WIDTH * VIEW_HEIGHT * sizeof(*collisionMap));
    memset(collisionMap, 0, VIEW_WIDTH * VIEW_HEIGHT * sizeof(*collisionMap));
    collisionStamp = 0;
    CONFIG_SetUserString(GAME_mountainKey, "00036E4F4E4D8AE400017FD5");
    BUTTON_Init();
    BUTTON_SetZ(1);
    BUTTON_Create(BUTTON_HELP, 12, 7, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 577, 9, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    fanfare = SCENE_LoadSound("fanfare");
    SCENE_AddAnim(&panel, -1, -1, 0);
    LABEL_Create(&timeLabel, 465, 25, 65, 13, 1);
    LABEL_Create(&scoreLabel, 465, 50, 65, 13, 1);
    progressBar = PROGRESS_Create(0, 74, 1, "progress", 0.0f, PROGRESS_HORIZONTAL);
    pages = mountain_AllocJumpPath();
    rider = player;
    beginTime = EVENT_GetTime();
    running = 0;
    now = beginTime;
    lastTime = beginTime;
    for (i = 0; i < LENGTH(itemTypes); i++) {
        itemTypes[i].surface = SCENE_LoadSurface(itemTypes[i].image);
        WINDRAW_SetColorKey(itemTypes[i].surface, WINDRAW_GetPixel(itemTypes[i].surface, 0, 0));
        itemTypes[i].sound = SCENE_LoadSound(itemTypes[i].soundName);
    }
    ticker = EVENT_AddTimer(0, TIMER_INTERVAL, (intptr_t)&ticks);
    if (pages != BUFFER_COUNT)
        IMGUPDT_SetBufferCount(1);
    BITFONT_Load(&font, "Amerigo BT_10_");
    MUSIC_Play("subgame10", 0);
    EVENT_SkipTimers();
    inMenu = 1;
    groundSnap = GROUND_SNAP;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        TOURNAMENT_GetPlayer(NULL, &difficulty);
        if (GAME_isOriginal)
            mountain_SelectLevel();
        mountain_StartLevel();
    } else {
        mountain_ShowMenu();
    }
    redrawFrames = REDRAW_FRAMES;
}

static int mountain_AllocJumpPath(void)
{
    jumpPath = malloc(JUMP_PATH_LENGTH * sizeof(*jumpPath));
    return BUFFER_COUNT;
}

static void mountain_StartLevel(void)
{
    char linesName[MAX_PATH];
    char levelName[MAX_PATH];
    int i;
    char itemName[MAX_PATH];
    char *section;

    GAME_SetInProgress(1);
    if (TOURNAMENT_IsActive() && maps) {
        int count = INI_GetSectionCount(maps);

        TOURNAMENT_GetCurrentGame(NULL, &i);
        i = CLAMP(i, 0, count);
        levelIndex = i;
        loadedLevel = -1;
        mountain_SelectLevel();
    }
    section = maps ? maps->section : NULL;
    if (loadedLevel != levelIndex) {
        if (level)
            mountain_FreeLevel();
        if (player)
            mountain_FreeRider();
        soundMode = INI_GetInt(maps, section, "soundmode", 0);
        player = mountain_CreateRider("player");
        rider = player;
        strcpy(levelName, PATH_Format("%s/mountain/maps/%s.l", PATH_resources, mapNames[difficulty]));
        strcpy(linesName, PATH_Format("%s/mountain/maps/%s.fff", PATH_resources, lineFileName));
        strcpy(itemName, PATH_Format("%s/mountain/maps/%s.eff", PATH_resources, itemFileName));
        mountain_ClearSoundCopies();
        level = mountain_LoadLevel(levelName, linesName, itemName);
        mountain_ConvertColors(FORMAT_RGB565);
        loadedLevel = levelIndex;
        SCENE_RemoveAnim(&panel);
        INI_CopyString(maps, section, "interface", panel.name, "interface");
        SCENE_AddAnim(&panel, -1, -1, 0);
    } else {
        mountain_ReloadMap();
    }
    rider->checkpoint = level->startLine;
    rider->started = 0;
    rider->lives = TOURNAMENT_IsActive() ? TOURNAMENT_LIVES : LIVES;
    rider->score = 0;
    rider->bonus = 0;
    for (i = 0; i < SLOTS; i++)
        rider->collected[i] = 0;
    for (i = 0; i < SLOTS; i++) {
        rider->slots[i] = -1;
        if (SCENE_IsAdded(&slotAnims[i]))
            SCENE_RemoveAnim(&slotAnims[i]);
    }
    for (i = 0; i < PARTS; i++)
        rider->parts[i] = 0;
    PROFILE_GetSectionData(0, rider->parts, sizeof(rider->parts));
    for (i = 0; i < level->itemCount; i++) {
        int part = itemTypes[level->items[i].type].part;

        level->items[i].visible = part >= 0 && rider->parts[part] ? 0 : 1;
    }
    level->nextTruck = EVENT_Random(level->truckCount);
    level->nextWalker = EVENT_Random(level->walkerCount);
    inMenu = 0;
    BUTTON_Destroy(BUTTON_START);
    BUTTON_Destroy(BUTTON_EASY);
    BUTTON_Destroy(BUTTON_MEDIUM);
    BUTTON_Destroy(BUTTON_HARD);
    BUTTON_Destroy(BUTTON_PREVIOUS_LEVEL);
    BUTTON_Destroy(BUTTON_NEXT_LEVEL);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&easyLabel);
    LABEL_Destroy(&mediumLabel);
    LABEL_Destroy(&hardLabel);
    LABEL_Destroy(&startLabel);
    if (SCENE_IsAdded(&startInterface))
        SCENE_RemoveAnim(&startInterface);
    if (SCENE_IsAdded(&originalStartInterface))
        SCENE_RemoveAnim(&originalStartInterface);
    MOUSE_SetMode(CURSOR_MODE_IDLE);
    mountain_StartRun();
}

static void mountain_SelectLevel(void)
{
    char key[260];
    char *section = NULL;

    if (maps) {
        INI_GetSectionName(maps, levelIndex, key);
        INI_SetSection(maps, key);
        section = maps->section;
        if (!TOURNAMENT_IsActive())
            LABEL_Print(&titleLabel, &font, LANGUAGE_GetText(key), ALIGN_CENTER | ALIGN_MIDDLE);
    }
    INI_CopyString(maps, section, "easy", mapNames[0], "dritenkelt2");
    INI_CopyString(maps, section, "medium", mapNames[1], "middels2");
    INI_CopyString(maps, section, "hard", mapNames[2], "new_level10");
    INI_CopyString(maps, section, "fff", lineFileName, "new_level10");
    INI_CopyString(maps, section, "eff", itemFileName, "new_level10");
    INI_CopyString(maps, section, "postwalk", walkName, "gustav_walk");
    INI_CopyString(maps, section, "postcrash", crashName, "gustav_fall");
}

static void mountain_ClearSoundCopies(void)
{
    memset(soundCopies, 0, sizeof(soundCopies));
}

static void mountain_StartRun(void)
{
    mountain_ResetVehicles();
    mountain_ResetRider();
    mountain_ReleaseSoundCopies();
    SCENE_PlaySound(rider->rollSound, 1);
    if (rider->groundSound)
        SCENE_PlaySound(rider->groundSound, 1);
    mountain_ShowLives();
    ticks = level->itemCount;
    lastTime = EVENT_GetTime();
    running = 1;
    inJumpAnim = 0;
}

static void mountain_ReleaseSoundCopies(void)
{
    int i;

    for (i = 0; i < SOUND_COPIES; i++) {
        if (soundCopies[i].used) {
            SOUND_Release(&soundCopies[i].sound);
            soundCopies[i].used = 0;
        }
    }
}

static void mountain_ShowLives(void)
{
    int i;

    for (i = 0; i < LIVES; i++) {
        if (rider->lives > i) {
            if (!SCENE_IsAdded(&lifeIcons[i]))
                SCENE_AddAnim(&lifeIcons[i], -1, -1, 1);
        } else if (SCENE_IsAdded(&lifeIcons[i])) {
            SCENE_RemoveAnim(&lifeIcons[i]);
        }
    }
}

static void mountain_ResetVehicles(void)
{
    int i;

    for (i = 0; i < level->vehicleCount; i++) {
        Vehicle *vehicle = &level->vehicles[i];

        vehicle->angle = vehicle->start->in[0]->angle;
        vehicle->x = vehicle->start->x;
        vehicle->y = vehicle->start->y;
        vehicle->speed = vehicle->startSpeed;
        vehicle->active = 0;
        vehicle->hit = 0;
        vehicle->line = vehicle->start->in[0];
        if (vehicle->sound && SOUND_IsPlaying(vehicle->sound))
            SOUND_Stop(vehicle->sound);
        if (vehicle->player)
            PLAYER_Stop(vehicle->player);
        if (vehicle->crashPlayer)
            PLAYER_Stop(vehicle->crashPlayer);
    }
}

static void mountain_ReloadMap(void)
{
    char path[MAX_PATH];
    int repeat = 0;
    int x;
    int y;
    File *handle;
    LevelHeader fileHeader;

    if (loadedDifficulty == difficulty)
        return;
    GAME_ShowLoading();
    loadedDifficulty = difficulty;
    strcpy(path, PATH_Format("%s/mountain/maps/%s.l", PATH_resources, mapNames[difficulty]));
    handle = GAME_OpenFile(path);
    FILE_Read(&x, sizeof(x), 1, handle);
    mountain_ReadRLE(&fileHeader, sizeof(fileHeader), 1, handle, &repeat);
    level->columns = fileHeader.columns;
    level->rows = fileHeader.rows;
    level->width = level->columns * TILE_SIZE;
    level->height = level->rows * TILE_SIZE;
    level->cameraX = VIEW_WIDTH / 2;
    level->cameraY = VIEW_HEIGHT / 2;
    for (x = 0; x < level->columns; x++) {
        for (y = 0; y < level->rows; y++) {
            if (fileHeader.layers > 0)
                mountain_ReadRLE(level->background + y * level->columns + x, 1, sizeof(short), handle, &repeat);
            else
                level->background[y * level->columns + x] = NO_TILE;
        }
    }
    for (x = 0; x < level->columns; x++) {
        for (y = 0; y < level->rows; y++) {
            if (fileHeader.layers > 1)
                mountain_ReadRLE(level->ground + y * level->columns + x, 1, sizeof(short), handle, &repeat);
            else
                level->ground[y * level->columns + x] = NO_TILE;
        }
    }
    for (x = 0; x < level->columns; x++) {
        for (y = 0; y < level->rows; y++) {
            if (fileHeader.layers > 2)
                mountain_ReadRLE(level->front + y * level->columns + x, 1, sizeof(short), handle, &repeat);
            else
                level->front[y * level->columns + x] = NO_TILE;
        }
    }
    for (x = 0; x < level->columns; x++) {
        for (y = 0; y < level->rows; y++) {
            if (fileHeader.layers > 3)
                mountain_ReadRLE(level->scenery + y * level->columns + x, 1, sizeof(short), handle, &repeat);
            else
                level->scenery[y * level->columns + x] = NO_TILE;
        }
    }
    FILE_Close(handle);
    mountain_ConvertColors(FORMAT_RGB565);
    MUSIC_Resume();
}

static int mountain_ReadRLE(void *buffer, int size, int count, File *file, int *run)
{
    /* A run can continue into the next call */
    KEPT_ON_STACK unsigned char header;
    char *out;
    KEPT_ON_STACK unsigned char data;
    unsigned int i;
    unsigned int j;
    int pos;

    if (!file) {
        return 0;
    } else {
        out = buffer;
        pos = 0;
        for (i = 0; i < (unsigned int)count; i++) {
            for (j = 0; j < (unsigned int)size; j++) {
                if (!*run) {
                    FILE_Read(&header, 1, 1, file);
                    if (header & 0x80)
                        FILE_Read(&data, 1, 1, file);
                    *run = header & 0x7f;
                }
                if (!(header & 0x80))
                    FILE_Read(&data, 1, 1, file);
                out[pos] = data;
                pos++;
                (*run)--;
            }
        }
        return i;
    }
}

static Level *mountain_LoadLevel(char *mapPath, char *lineFilePath, char *itemFilePath)
{
    int run = 0;
    int key;
    int x;
    Level *loaded;
    int y;
    File *handle;
    LevelHeader fileHeader;
    char itemSignature[28];
    char magic[20];

    loaded = malloc(sizeof(Level));
    memset(loaded, 0, sizeof(Level));
    GAME_ShowLoading();
    handle = GAME_OpenFile(mapPath);
    FILE_Read(&x, sizeof(x), 1, handle);
    mountain_ReadRLE(&fileHeader, sizeof(fileHeader), 1, handle, &run);
    loaded->columns = fileHeader.columns;
    loaded->rows = fileHeader.rows;
    loaded->width = loaded->columns * TILE_SIZE;
    loaded->height = loaded->rows * TILE_SIZE;
    loaded->cameraX = VIEW_WIDTH / 2;
    loaded->cameraY = VIEW_HEIGHT / 2;
    loaded->background = malloc(loaded->columns * loaded->rows * sizeof(short));
    loaded->ground = malloc(loaded->columns * loaded->rows * sizeof(short));
    loaded->front = malloc(loaded->columns * loaded->rows * sizeof(short));
    loaded->scenery = malloc(loaded->columns * loaded->rows * sizeof(short));
    for (x = 0; x < loaded->columns; x++) {
        for (y = 0; y < loaded->rows; y++) {
            if (fileHeader.layers > 0)
                mountain_ReadRLE(loaded->background + y * loaded->columns + x, 1, sizeof(short), handle, &run);
            else
                loaded->background[y * loaded->columns + x] = NO_TILE;
        }
    }
    for (x = 0; x < loaded->columns; x++) {
        for (y = 0; y < loaded->rows; y++) {
            if (fileHeader.layers > 1)
                mountain_ReadRLE(loaded->ground + y * loaded->columns + x, 1, sizeof(short), handle, &run);
            else
                loaded->ground[y * loaded->columns + x] = NO_TILE;
        }
    }
    for (x = 0; x < loaded->columns; x++) {
        for (y = 0; y < loaded->rows; y++) {
            if (fileHeader.layers > 2)
                mountain_ReadRLE(loaded->front + y * loaded->columns + x, 1, sizeof(short), handle, &run);
            else
                loaded->front[y * loaded->columns + x] = NO_TILE;
        }
    }
    for (x = 0; x < loaded->columns; x++) {
        for (y = 0; y < loaded->rows; y++) {
            if (fileHeader.layers > 3)
                mountain_ReadRLE(loaded->scenery + y * loaded->columns + x, 1, sizeof(short), handle, &run);
            else
                loaded->scenery[y * loaded->columns + x] = NO_TILE;
        }
    }
    *strstr(fileHeader.tileset, ".") = '\0';
    loaded->tileset = SCENE_LoadSurface(&fileHeader.tileset[1]);
    FILE_Close(handle);
    mountain_CreateTiles(loaded);
    key = CONFIG_GetUserHex(GAME_mountainKey);
    handle = NULL;
    handle = GAME_OpenFile(lineFilePath);
    if (!handle) {
        loaded->nodes = malloc(3 * sizeof(Node));
        loaded->nodeCount = 3;
        loaded->nodes[0].linkCount = 1;
        loaded->nodes[0].x = -10.0f;
        loaded->nodes[0].y = 90.0f;
        loaded->nodes[0].in[0] = NULL;
        loaded->nodes[1].x = 400.0f;
        loaded->nodes[1].y = 200.0f;
        loaded->nodes[2].x = 8000.0f;
        loaded->nodes[2].y = 800.0f;
        loaded->lines = malloc(2 * sizeof(Line));
        loaded->lineCount = 2;
        loaded->lines[0].from = loaded->nodes;
        loaded->lines[0].to = &loaded->nodes[1];
        loaded->lines[0].elasticity = 0.9f;
        loaded->lines[0].friction = 0.1f;
        loaded->nodes->linkCount = 1;
        loaded->nodes->out[0] = loaded->lines;
        loaded->lines[1].from = &loaded->nodes[1];
        loaded->lines[1].to = &loaded->nodes[2];
        loaded->lines[1].elasticity = 0.5f;
        loaded->lines[1].friction = 0.1f;
        loaded->nodes[1].linkCount = 1;
        loaded->nodes[1].out[0] = &loaded->lines[1];
        loaded->nodes[1].in[0] = loaded->lines;
        loaded->nodes[2].linkCount = 0;
        loaded->nodes[2].out[0] = NULL;
        loaded->nodes[2].in[0] = &loaded->lines[1];
    } else {
        FILE_Seek(handle, 0, SEEK_SET);
        FILE_Read(magic, 1, LINE_SIGNATURE_LENGTH, handle);
        magic[LINE_SIGNATURE_LENGTH] = '\0';
        if (strcmp(magic, "FUNKY FILE FORMAT"))
            FILE_Close(handle);
        FILE_Read(&loaded->nodeCount, sizeof(loaded->nodeCount), 1, handle);
        loaded->nodes = malloc(loaded->nodeCount * sizeof(Node));
        memset(loaded->nodes, 0, loaded->nodeCount * sizeof(Node));
        for (x = 0; x < loaded->nodeCount; x++) {
            FILE_Read(&loaded->nodes[x].x, sizeof(float), 1, handle);
            FILE_Read(&loaded->nodes[x].y, sizeof(float), 1, handle);
            FILE_Read(&loaded->nodes[x].type, sizeof(int), 1, handle);
            FILE_Read(&loaded->nodes[x].linkCount, sizeof(int), 1, handle);
            for (y = 0; y < loaded->nodes[x].linkCount; y++)
                FILE_Read(&loaded->nodes[x].links[y], sizeof(int), 1, handle);
        }
        y = 0;
        for (x = 0; x < loaded->nodeCount; x++)
            y += loaded->nodes[x].linkCount;
        loaded->lines = malloc(y * sizeof(Line));
        loaded->lineCount = 0;
        for (x = 0; x < loaded->nodeCount; x++) {
            for (y = 0; y < loaded->nodes[x].linkCount; y++) {
                loaded->lines[loaded->lineCount].from = &loaded->nodes[x];
                loaded->lines[loaded->lineCount].to = &loaded->nodes[loaded->nodes[x].links[y]];
                loaded->lines[loaded->lineCount].elasticity = 0.5f;
                loaded->lines[loaded->lineCount].friction = 0.1f;
                loaded->lineCount++;
            }
        }
        for (x = 0; x < loaded->nodeCount; x++) {
            for (y = 0; y < loaded->lineCount; y++) {
                if (&loaded->nodes[x] == loaded->lines[y].from) {
                    loaded->nodes[x].out[loaded->nodes[x].outCount] = &loaded->lines[y];
                    loaded->nodes[x].outCount++;
                }
            }
        }
        for (x = 0; x < loaded->nodeCount; x++) {
            loaded->nodes[x].inCount = 0;
            for (y = 0; y < loaded->lineCount; y++) {
                if (&loaded->nodes[x] == loaded->lines[y].to) {
                    loaded->nodes[x].in[loaded->nodes[x].inCount] = &loaded->lines[y];
                    loaded->nodes[x].inCount++;
                }
            }
        }
        FILE_Close(handle);
    }
    for (x = 0; x < loaded->lineCount; x++)
        mountain_InitLine(&loaded->lines[x]);
    handle = NULL;
    handle = GAME_OpenFile(itemFilePath);
    if (!handle) {
        loaded->itemCount = 0;
    } else {
        FILE_Seek(handle, 0, SEEK_SET);
        FILE_Read(itemSignature, 1, ITEM_SIGNATURE_LENGTH, handle);
        itemSignature[ITEM_SIGNATURE_LENGTH] = '\0';
        if (strcmp(itemSignature, "EVEN FUNKIER FILEFORMAT")) {
            FILE_Close(handle);
            return NULL;
        }
        FILE_Read(&loaded->itemCount, sizeof(loaded->itemCount), 1, handle);
        loaded->items = malloc(loaded->itemCount * sizeof(Item));
        memset(loaded->items, 0, loaded->itemCount * sizeof(Item));
        for (x = 0; x < loaded->itemCount; x++) {
            int half;

            FILE_Read(&loaded->items[x].x, sizeof(int), 1, handle);
            FILE_Read(&loaded->items[x].y, sizeof(int), 1, handle);
            FILE_Read(&loaded->items[x].type, sizeof(int), 1, handle);
            half = itemTypes[loaded->items[x].type].size / 2;
            loaded->items[x].phase = x;
            loaded->items[x].visible = 1;
            loaded->items[x].bounds.left = loaded->items[x].x - half;
            loaded->items[x].bounds.right = loaded->items[x].x + half;
            loaded->items[x].bounds.top = loaded->items[x].y - half;
            loaded->items[x].bounds.bottom = loaded->items[x].y + half;
        }
        FILE_Close(handle);
    }
    strcpy(levelPath, mapPath);
    strcpy(linePath, lineFilePath);
    strcpy(itemPath, itemFilePath);
    mountain_CreateVehicles(loaded, key);
    mountain_ValidateMap(loaded);
    loadedDifficulty = difficulty;
    MUSIC_Resume();
    return loaded;
}

static void mountain_InitLine(Line *line)
{
    float length;
    Unrounded direction;

    line->directionX = line->to->x - line->from->x;
    line->directionY = line->to->y - line->from->y;
    length = (float)sqrt(line->directionX * line->directionX + line->directionY * line->directionY);
    line->directionX /= length;
    line->directionY /= length;
    line->normalX = line->directionY;
    line->normalY = -line->directionX;
    direction = (Unrounded)atan2(line->directionX, line->directionY);
    line->angle = (float)(direction + PI);
}

static int mountain_ValidateMap(Level *map)
{
    int i;

    map->startX = -1;
    map->finishX = -1;
    for (i = 0; i < map->nodeCount; i++) {
        if (map->nodes[i].type == NODE_START) {
            map->startX = (int)map->nodes[i].x;
            map->startLine = map->nodes[i].out[0];
        }
        if (map->nodes[i].type == NODE_FINISH)
            map->finishX = (int)map->nodes[i].x;
    }
    if (map->startX == -1 || map->finishX == -1) {
        DEBUG_Warning("mountain_ValidateMap: unable to validate map. using defaults");
        map->startX = 10;
        map->finishX = 100;
        map->startLine = map->lines;
        return 0;
    }
    return 1;
}

static void mountain_CreateVehicles(Level *map, int key)
{
    int frameHeight;
    int spawnType;
    int width;
    int i;
    int j;
    int prev = -1;
    Vehicle *car;
    int spawned;

    spawned = 0;
    for (i = 0; i < map->nodeCount; i++) {
        if (map->nodes[i].type == NODE_TRUCK_TRIGGER || map->nodes[i].type == NODE_WALKER_TRIGGER)
            spawned++;
    }
    map->vehicles = malloc(spawned * sizeof(Vehicle));
    map->vehicleCount = 0;
    map->trucks = malloc(spawned * sizeof(int));
    map->truckCount = 0;
    map->walkers = malloc(spawned * sizeof(int));
    map->walkerCount = 0;
    gameSpeed = GAME_SPEED;
    for (i = 0; i < map->nodeCount; i++) {
        if (map->nodes[i].type == NODE_TRUCK_TRIGGER || map->nodes[i].type == NODE_WALKER_TRIGGER) {
            if (map->nodes[i].type == NODE_TRUCK_TRIGGER)
                spawnType = NODE_TRUCK;
            else if (map->nodes[i].type == NODE_WALKER_TRIGGER)
                spawnType = NODE_WALKER;
            for (j = i + 1; j < map->nodeCount; j++) {
                if (map->nodes[j].type == spawnType && prev != j) {
                    car = &map->vehicles[map->vehicleCount];
                    car->trigger = &map->nodes[i];
                    car->angle = map->nodes[j].in[0]->angle;
                    car->x = map->nodes[j].x;
                    car->y = map->nodes[j].y;
                    car->start = &map->nodes[j];
                    car->speed = 0;
                    car->active = 0;
                    car->line = map->nodes[j].in[0];
                    car->surface = DRAW_CreateSurface(TEXTURE_WIDTH, TEXTURE_HEIGHT);
                    car->player = NULL;
                    car->crashPlayer = NULL;
                    car->type = VEHICLE_TRUCK;
                    car->hit = 0;
                    car->sound = NULL;
                    switch (spawnType) {
                    case NODE_TRUCK:
                        car->sound = SCENE_LoadSound("melkebil");
                        car->startSpeed = SPEED_UNIT * TRUCK_SPEED;
                        car->player =
                            PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/melkebil.smk", PATH_resources), 1);
                        car->shape = truckOutline;
                        map->trucks[map->truckCount] = map->vehicleCount;
                        map->truckCount++;
                        break;
                    case NODE_WALKER:
                        car->startSpeed = SPEED_UNIT * WALKER_SPEED;
                        car->player =
                            PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s.smk", PATH_resources, walkName),
                                1);
                        car->crashPlayer = PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s%d.smk",
                                                                   PATH_resources, crashName, EVENT_Random(2) + 1),
                            0);
                        car->type = VEHICLE_WALKER;
                        car->shape = walkerOutline;
                        map->walkers[map->walkerCount] = map->vehicleCount;
                        map->walkerCount++;
                        break;
                    }
                    PLAYER_GetSize(car->player, &width, &frameHeight);
                    car->texture.u = 0;
                    car->texture.v = 0;
                    car->texture.width = (float)width;
                    car->texture.height = (float)frameHeight - (float)FRAME_TRIM;
                    car->texture.halfWidth = (float)width / 2.0f;
                    car->texture.halfHeight = (float)(frameHeight - FRAME_TRIM) / 2.0f;
                    prev = j;
                    map->vehicleCount++;
                    break;
                }
            }
        }
    }
}

static void mountain_ConvertColors(int format)
{
    int count;
    int i;
    int j;
    int k;
    int n;

    for (i = 0; i < format; i++) {
        if (level->background) {
            count = 0;
            for (i = 0; i < level->columns; i++) {
                for (j = 0; j < level->rows; j++) {
                    short tile = level->background[count];

                    level->background[count] = tile;
                    count++;
                }
            }
        }
        if (level->ground) {
            count = 0;
            for (i = 0; i < level->columns; i++) {
                for (j = 0; j < level->rows; j++) {
                    short tile = level->background[count];

                    level->background[count] = tile;
                    count++;
                }
            }
        }
        if (level->front) {
            count = 0;
            for (i = 0; i < level->columns; i++) {
                for (j = 0; j < level->rows; j++) {
                    short tile = level->background[count];

                    level->background[count] = tile;
                    count++;
                }
            }
        }
        if (level->scenery) {
            count = 0;
            for (i = 0; i < level->columns; i++) {
                for (j = 0; j < level->rows; j++) {
                    short tile = level->background[count];

                    level->background[count] = tile;
                    count++;
                }
            }
        }
        for (j = 0; j < level->tileCount; j++) {
            SurfaceDesc desc;
            unsigned short *pixels;

            DRAW_LockSurface(level->tiles[j]->surface, &desc);
            pixels = desc.pixels;
            count = 0;
            for (k = 0; k < desc.height; k++) {
                for (n = 0; n < desc.width; n++) {
                    unsigned short pixel;

                    count = k * (desc.pitch / 2) + n;
                    pixel = pixels[count];
                    pixels[count] = pixel;
                }
            }
            WINDRAW_UnlockSurface(level->tiles[j]->surface);
        }
    }
}

static void mountain_CreateTiles(Level *map)
{
    int columns;
    SurfaceDesc desc;
    int j;
    int rowCount;
    int k;
    Tile *tile;

    if (!map)
        return;
    DRAW_GetSurfaceDesc(map->tileset, &desc);
    columns = desc.width / TILE_SIZE;
    rowCount = desc.height / TILE_SIZE;
    map->tiles = malloc(columns * rowCount * sizeof(*map->tiles));
    keyColor = WINDRAW_GetPixel(map->tileset, desc.width - 1, desc.height - 1);
    for (j = 0; j < rowCount; j++) {
        for (k = 0; k < columns; k++) {
            tile = mountain_AllocTile();
            tile->surface = DRAW_CreateVideoSurface(TILE_SIZE, TILE_SIZE);
            if (!tile->surface)
                tile->surface = DRAW_CreateSurface(TILE_SIZE, TILE_SIZE);
            DRAW_BltRect(tile->surface, map->tileset, k * TILE_SIZE, j * TILE_SIZE, 0, 0, TILE_SIZE, TILE_SIZE, 0);
            WINDRAW_SetColorKey(tile->surface, keyColor);
            map->tiles[map->tileCount] = tile;
            map->tileCount++;
        }
    }
}

static Tile *mountain_AllocTile(void)
{
    Tile *tile = malloc(sizeof(Tile));

    memset(tile, 0, sizeof(Tile));
    return tile;
}

static void mountain_ResetRider(void)
{
    rider->x = rider->checkpoint->from->x + 1.0f;
    rider->y = (float)(mountain_GetLineY(rider->checkpoint, rider->x) + 1.0f);
    rider->jumping = 0;
    rider->airborne = 0;
    rider->ducking = 0;
    rider->standUp = 0;
    rider->crashed = 0;
    rider->crashStarted = 0;
    rider->unused4 = 0;
    rider->upTime = -UP_TIME;
    rider->current = rider->cyclePlayer;
    rider->angle = rider->checkpoint->angle;
    rider->line = rider->checkpoint;
    rider->finished = 0;
    rider->speedX = rider->line->directionX * (SPEED_UNIT * NORMAL_SPEED);
    rider->speedY = rider->line->directionY * (SPEED_UNIT * NORMAL_SPEED);
    rider->acceleration = 0;
    rider->jumped = 0;
    mountain_ClearQueue();
    mountain_PlayAnim(rider->cyclePlayer, 1);
}

static void mountain_ClearQueue(void)
{
    rider->currentAnim = 0;
    rider->lastAnim = -1;
}

static void mountain_PlayAnim(Player *player, int loop)
{
    int slot;

    if (rider->lastAnim < rider->currentAnim) {
        slot = rider->currentAnim % ANIM_QUEUE_SIZE;
        rider->lastAnim = rider->currentAnim;
    } else {
        int current = rider->currentAnim % ANIM_QUEUE_SIZE;

        slot = (current + 1) % ANIM_QUEUE_SIZE;
        rider->queue[current].loop = 0;
        rider->lastAnim = rider->currentAnim + 1;
        PLAYER_Stop(rider->queue[current].player);
    }
    mountain_ClearQueue();
    mountain_QueueAnim(player, loop);
    PLAYER_StartDirect(player);
    (void)slot;
}

static int mountain_QueueAnim(Player *player, int loop)
{
    int slot;

    rider->lastAnim++;
    slot = rider->lastAnim % ANIM_QUEUE_SIZE;
    rider->queue[slot].player = player;
    rider->queue[slot].loop = loop;
    if (mountain_IsQueueFull(rider))
        return 0;
    else
        return 1;
}

static int mountain_IsQueueFull(Rider *unused)
{
    if (rider->lastAnim - rider->currentAnim >= ANIM_QUEUE_SIZE - 1)
        return 1;
    else
        return 0;
}

static Unrounded mountain_GetLineY(Line *line, float x)
{
    return (line->to->y - line->from->y) * ((x - line->from->x) / (line->to->x - line->from->x)) + line->from->y;
}

static Rider *mountain_CreateRider(char *unused)
{
    Rider *racer;
    char name[256];
    char *section = maps ? maps->section : NULL;

    racer = malloc(sizeof(Rider));
    memset(racer, 0, sizeof(Rider));
    racer->mass = 50.0f;
    racer->surface = DRAW_CreateSurface(TEXTURE_WIDTH, TEXTURE_HEIGHT);
    INI_CopyString(maps, section, "cycle", name, "cycle");
    racer->cyclePlayer = PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s.smk", PATH_resources, name), 1);
    INI_CopyString(maps, section, "jump", name, "jumpup");
    racer->jumpPlayer = PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s.smk", PATH_resources, name), 1);
    INI_CopyString(maps, section, "inair", name, "inair_cycle");
    racer->inAirPlayer = PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s.smk", PATH_resources, name), 1);
    INI_CopyString(maps, section, "land", name, "jumpdown");
    racer->landPlayer = PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s.smk", PATH_resources, name), 1);
    INI_CopyString(maps, section, "crash2", name, "crashforward");
    racer->crashForwardPlayer =
        PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s.smk", PATH_resources, name), 1);
    INI_CopyString(maps, section, "crash1", name, "crashbackward");
    racer->crashBackwardPlayer =
        PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s.smk", PATH_resources, name), 1);
    INI_CopyString(maps, section, "duck", name, "downcycle");
    racer->duckPlayer = PLAYER_CreateDirect(PATH_Format("%s/mountain/animation/%s.smk", PATH_resources, name), 1);
    PLAYER_StartDirect(racer->cyclePlayer);
    PLAYER_GetSize(racer->cyclePlayer, &racer->width, &racer->height);
    racer->pivotX = racer->width / 2;
    racer->pivotY = racer->height - FRAME_TRIM;
    racer->texture.u = 0;
    racer->texture.v = 0;
    racer->texture.width = (float)racer->width;
    racer->texture.height = (float)racer->height - (float)FRAME_TRIM;
    racer->texture.halfWidth = (float)racer->width / 2.0f;
    racer->texture.halfHeight = (float)(racer->height - FRAME_TRIM) / 2.0f;
    racer->rollSound = SCENE_LoadSound("bloop5");
    INI_CopyString(maps, section, "jumpsound", name, "jump1");
    racer->jumpSound = SCENE_LoadSound(name);
    if (!GAME_isOriginal)
        racer->airSound = SCENE_LoadSound("during jump");
    if (soundMode == 1) {
        INI_CopyString(maps, section, "groundsound", name, "bloop5");
        racer->groundSound = SCENE_LoadSound(name);
    } else {
        racer->groundSound = NULL;
    }
    return racer;
}

static void mountain_FreeLevel(void)
{
    int i;

    if (!level)
        return;
    for (i = 0; i < level->tileCount; i++) {
        if (level->tiles[i]) {
            WINDRAW_DestroySurface(level->tiles[i]->surface);
            free(level->tiles[i]);
        }
    }
    if (level->tiles)
        free(level->tiles);
    if (level->tileset)
        WINDRAW_DestroySurface(level->tileset);
    for (i = 0; i < level->vehicleCount; i++) {
        WINDRAW_DestroySurface(level->vehicles[i].surface);
        if (level->vehicles[i].player)
            PLAYER_Destroy(level->vehicles[i].player);
        if (level->vehicles[i].crashPlayer)
            PLAYER_Destroy(level->vehicles[i].crashPlayer);
        if (level->vehicles[i].sound)
            SOUND_Destroy(level->vehicles[i].sound);
    }
    if (level->vehicles)
        free(level->vehicles);
    if (level->nodes)
        free(level->nodes);
    if (level->lines)
        free(level->lines);
    if (level->items)
        free(level->items);
    if (level->background)
        free(level->background);
    if (level->ground)
        free(level->ground);
    if (level->front)
        free(level->front);
    if (level->scenery)
        free(level->scenery);
    if (level->trucks)
        free(level->trucks);
    if (level->walkers)
        free(level->walkers);
    free(level);
    level = NULL;
}

static void mountain_FreeRider(void)
{
    if (!rider)
        return;
    WINDRAW_DestroySurface(rider->surface);
    SOUND_Destroy(rider->rollSound);
    if (rider->airSound)
        SOUND_Destroy(rider->airSound);
    if (rider->groundSound)
        SOUND_Destroy(rider->groundSound);
    SOUND_Destroy(rider->jumpSound);
    PLAYER_Destroy(rider->cyclePlayer);
    PLAYER_Destroy(rider->jumpPlayer);
    PLAYER_Destroy(rider->inAirPlayer);
    PLAYER_Destroy(rider->landPlayer);
    PLAYER_Destroy(rider->crashForwardPlayer);
    PLAYER_Destroy(rider->crashBackwardPlayer);
    PLAYER_Destroy(rider->duckPlayer);
    free(rider);
    rider = NULL;
    player = NULL;
}

static void mountain_SetupScreen(void)
{
    Rect rect = {0, PANEL_HEIGHT, VIEW_WIDTH, VIEW_HEIGHT};

    DRAW_SetMode(VIEW_WIDTH, VIEW_HEIGHT);
    SCENE_Draw();
    GAME_ShowLoading();
    DRAW_SetClipRect(&rect);
}

static void mountain_End(void)
{
    int i;

    PROGRESS_Destroy(progressBar);
    LABEL_Destroy(&timeLabel);
    LABEL_Destroy(&scoreLabel);
    mountain_FreeJumpPath();
    mountain_ReleaseSoundCopies();
    CONFIG_DeleteUserKey(GAME_mountainKey);
    mountain_RestoreScreen();
    mountain_FreeLevel();
    mountain_FreeRider();
    for (i = 0; i < LENGTH(itemTypes); i++) {
        WINDRAW_DestroySurface(itemTypes[i].surface);
        SOUND_Destroy(itemTypes[i].sound);
    }
    SOUND_Destroy(fanfare);
    if (collisionMap)
        free(collisionMap);
    collisionMap = NULL;
    EVENT_RemoveTimer(ticker);
    DRAW_DestroyFont(&font);
    INI_Free(maps);
}

static void mountain_FreeJumpPath(void)
{
    free(jumpPath);
}

static void mountain_RestoreScreen(void)
{
    DRAW_SetMode(SCENE_WIDTH, SCENE_HEIGHT);
}

static void mountain_ShowMenu(void)
{
    inMenu = 1;
    SCENE_SetBackdrop(backdrop);
    SCENE_AddAnim(GAME_isOriginal ? &originalStartInterface : &startInterface, -1, -1, 1);
    BUTTON_SetZ(2);
    BUTTON_Create(BUTTON_START, 284, 258, "strbtnoff", "strbtnon", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(1, BUTTON_EASY, 228, 222, "levelnonchk", "levelcheck", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(1, BUTTON_MEDIUM, 305, 222, "levelnonchk", "levelcheck", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(1, BUTTON_HARD, 378, 222, "levelnonchk", "levelcheck", NULL, NULL, NULL, NULL, 0);
    BUTTON_SetGroupState(1, BUTTON_NORMAL);
    if (!GAME_isOriginal) {
        BUTTON_Create(BUTTON_PREVIOUS_LEVEL, 210, 176, "down_0", "down_1", NULL, NULL, NULL, NULL, 0);
        BUTTON_Create(BUTTON_NEXT_LEVEL, 405, 176, "up_0", "up_1", NULL, NULL, NULL, NULL, 0);
    }
    BUTTON_SetState(difficulty + BUTTON_EASY, BUTTON_PRESSED);
    LABEL_Create(&easyLabel, 207, 205, 67, 15, 3);
    LABEL_Create(&mediumLabel, 284, 205, 67, 15, 3);
    LABEL_Create(&hardLabel, 358, 205, 67, 15, 3);
    LABEL_Create(&startLabel, 291, 263, 51, 18, 3);
    if (!GAME_isOriginal)
        LABEL_Create(&titleLabel, 228, 173, 176, 20, 3);
    LABEL_Print(&easyLabel, &font, LANGUAGE_GetText("mountain:EASY"), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_Print(&mediumLabel, &font, LANGUAGE_GetText("mountain:MEDIUM"), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_Print(&hardLabel, &font, LANGUAGE_GetText("mountain:HARD"), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_Print(&startLabel, &font, LANGUAGE_GetText("mountain:START"), ALIGN_CENTER | ALIGN_MIDDLE);
    mountain_SelectLevel();
}

static void mountain_Tick(void)
{
    int elapsed;

    redrawFrames--;
    if (redrawFrames >= 0)
        DRAW_Invalidate(0, 0, VIEW_WIDTH, VIEW_HEIGHT);
    if (inMenu)
        return;
    if (!running) {
        mountain_StartLevel();
    } else {
        SCENE_SetBackdrop(NULL);
        now = EVENT_GetTime();
        elapsed = now - lastTime;
        frameTime = (float)elapsed * 0.001f;
        lastTime = now;
        if (EVENT_IsKeyDown(VK_UP))
            player->upTime = now;
        if (EVENT_IsKeyDown(VK_RIGHT))
            mountain_SpeedUp();
        else if (EVENT_IsKeyDown(VK_LEFT))
            mountain_Brake();
        else
            mountain_Coast();
        if (EVENT_IsKeyDown(VK_DOWN)) {
            mountain_Duck();
        } else {
            if (rider->standUp && !rider->crashed) {
                mountain_PlayAnim(player->cyclePlayer, 1);
                rider->standUp = 0;
            }
            rider->ducking = 0;
        }
        mountain_UpdateAcceleration();
        mountain_LimitSpeed();
        if (!mountain_UpdateRider()) {
            if (!TOURNAMENT_IsActive())
                mountain_ShowMenu();
        } else {
            mountain_UpdateCamera();
            if (EVENT_IsKeyDown(VK_SPACE))
                mountain_Jump();
            mountain_CollectItems();
            target = WINDRAW_GetBackBuffer();
            mountain_Draw();
            mountain_UpdateLabels();
            if (mountain_CheckFinish()) {
                GAME_SetInProgress(0);
                running = 0;
                mountain_SaveResult();
                if (!TOURNAMENT_IsActive())
                    GAME_SetScene("town", 0);
            } else {
                mountain_ReleaseSounds();
            }
        }
    }
}

static void mountain_ReleaseSounds(void)
{
    int i;

    for (i = 0; i < SOUND_COPIES; i++) {
        if (!soundCopies[i].used)
            continue;
        if (!SOUND_IsPlaying(&soundCopies[i].sound)) {
            SOUND_Release(&soundCopies[i].sound);
            soundCopies[i].used = 0;
        }
    }
}

static void mountain_CollectItems(void)
{
    int i;

    mountain_CheckSlots();
    rider->bonus = 0;
    for (i = 0; i < SLOTS; i++) {
        if (rider->collected[i] > collectLimits[i]) {
            rider->bonus += collectBonuses[i];
            rider->collected[i] -= collectLimits[i];
        }
    }
    if (rider->bonus)
        mountain_PlaySoundCopy(fanfare, 0);
    mountain_AddScore(rider->bonus);
    for (i = 0; i < level->itemCount; i++) {
        if (!level->items[i].visible)
            continue;
        if (mountain_TouchesItem(&level->items[i], player)) {
            level->items[i].visible = 0;
            mountain_AddScore(itemTypes[level->items[i].type].points);
            if (itemTypes[level->items[i].type].counter != -1)
                player->collected[itemTypes[level->items[i].type].counter]++;
            if (itemTypes[level->items[i].type].part != -1)
                player->parts[itemTypes[level->items[i].type].part] = 1;
            if (itemTypes[level->items[i].type].slot != -1)
                mountain_AddSlot(itemTypes[level->items[i].type].slot);
            if (itemTypes[level->items[i].type].sound)
                mountain_PlaySoundCopy(itemTypes[level->items[i].type].sound, 0);
        }
    }
}

static void mountain_AddScore(int points)
{
    rider->score += (int)(points * scoreFactors[difficulty]);
}

static void mountain_PlaySoundCopy(Sound *sound, int loop)
{
    int i;

    if (!SOUND_IsPlaying(sound)) {
        SCENE_PlaySound(sound, loop);
    } else {
        for (i = 0; i < SOUND_COPIES; i++) {
            if (soundCopies[i].used)
                continue;
            if (SOUND_Duplicate(&soundCopies[i].sound, sound)) {
                SCENE_PlaySound(&soundCopies[i].sound, loop);
                soundCopies[i].used = 1;
                break;
            }
        }
        if (i == SOUND_COPIES)
            DEBUG_Message("No more sound buffers or failed to duplicate sound... Are fucked up something.");
    }
}

static int mountain_TouchesItem(Item *item, Rider *racer)
{
    int i;

    if (item && racer) {
        for (i = 0; i < RIDER_OUTLINE; i++) {
            if (mountain_RectContains(&item->bounds, &racer->outline[i].start))
                return 1;
            if (mountain_SegmentHitsRect(&racer->outline[i], &item->bounds))
                return 1;
        }
    }
    return 0;
}

static int mountain_SegmentHitsRect(Segment *segment, Rect *rect)
{
    int fromX;
    int toX;
    int fromY;
    int hitX;
    int toY;
    int hitY;
    int startSide;
    int after;
    float dx;
    float dy;

    fromY = (int)segment->start.y;
    toY = (int)segment->end.y;
    fromX = (int)segment->start.x;
    toX = (int)segment->end.x;
    if (fromX == toX) {
        if (fromX < rect->left)
            return 0;
        if (fromX > rect->right)
            return 0;
        if (fromY < rect->top && toY < rect->top)
            return 0;
        if (fromY > rect->bottom && toY > rect->bottom)
            return 0;
        return 1;
    }
    if (fromY == toY) {
        if (fromY < rect->top)
            return 0;
        if (fromY > rect->bottom)
            return 0;
        if (fromX < rect->left && toX < rect->left)
            return 0;
        if (fromX > rect->right && toX > rect->right)
            return 0;
        return 1;
    }
    dx = segment->end.x - segment->start.x;
    dy = segment->end.y - segment->start.y;
    startSide = fromX < rect->left;
    after = toX < rect->left;
    if (startSide != after) {
        hitY = (int)mountain_GetSegmentY(segment->start.x, segment->start.y, dx, dy, (float)rect->left);
        if (hitY >= rect->top && hitY <= rect->bottom)
            return 1;
    }
    startSide = fromX > rect->right;
    after = toX > rect->right;
    if (startSide != after) {
        hitY = (int)mountain_GetSegmentY(segment->start.x, segment->start.y, dx, dy, (float)rect->right);
        if (hitY >= rect->top && hitY <= rect->bottom)
            return 1;
    }
    startSide = fromY < rect->top;
    after = toY < rect->top;
    if (startSide != after) {
        hitX = (int)mountain_GetSegmentX(segment->start.x, segment->start.y, dx, dy, (float)rect->top);
        if (hitX >= rect->left && hitX <= rect->right)
            return 1;
    }
    startSide = fromY > rect->bottom;
    after = toY > rect->bottom;
    if (startSide != after) {
        hitX = (int)mountain_GetSegmentX(segment->start.x, segment->start.y, dx, dy, (float)rect->bottom);
        if (hitX >= rect->top && hitX <= rect->bottom)
            return 1;
    }
    return 0;
}

static Unrounded mountain_GetSegmentX(float x, float y, float dx, float dy, float atY)
{
    Unrounded t = (atY - y) / dy;

    return t * dx + x;
}

static Unrounded mountain_GetSegmentY(float x, float y, float dx, float dy, float atX)
{
    Unrounded t = (atX - x) / dx;

    return t * dy + y;
}

static int mountain_RectContains(Rect *rect, FloatPoint *point)
{
    int x = (int)point->x;
    int y = (int)point->y;

    if (x < rect->left)
        return 0;
    if (x > rect->right)
        return 0;
    if (y < rect->top)
        return 0;
    if (y > rect->bottom)
        return 0;
    return 1;
}

static void mountain_AddSlot(int slot)
{
    int i;

    for (i = 0; i < SLOTS; i++) {
        if (rider->slots[i] < 0) {
            rider->slots[i] = slot;
            if (SCENE_IsAdded(&slotAnims[i]))
                SCENE_RemoveAnim(&slotAnims[i]);
            strcpy(slotAnims[i].name, slotNames[rider->slots[i]]);
            SCENE_AddAnim(&slotAnims[i], -1, -1, 1);
            break;
        }
    }
}

static void mountain_CheckSlots(void)
{
    int i;

    for (i = 0; i < SLOTS; i++) {
        if (rider->slots[i] < 0)
            return;
    }
    mountain_PlaySoundCopy(fanfare, 0);
    if (rider->slots[0] == rider->slots[1] && rider->slots[0] == rider->slots[2]) {
        for (i = 0; i < LENGTH(itemTypes); i++) {
            if (itemTypes[i].slot == rider->slots[0]) {
                mountain_AddScore(itemTypes[i].points * SAME_SLOTS_FACTOR);
                break;
            }
        }
    } else if (rider->slots[0] != rider->slots[1] && rider->slots[1] != rider->slots[2]
        && rider->slots[0] != rider->slots[2]) {
        mountain_AddScore(DIFFERENT_SLOTS_BONUS);
    } else {
        mountain_AddScore(OTHER_SLOTS_BONUS);
    }
    for (i = 0; i < SLOTS; i++) {
        rider->slots[i] = -1;
        if (SCENE_IsAdded(&slotAnims[i]))
            SCENE_RemoveAnim(&slotAnims[i]);
    }
}

static void mountain_UpdateCamera(void)
{
    if (level->cameraX - player->x > CAMERA_MARGIN_X)
        level->cameraX = (int)(player->x + CAMERA_MARGIN_X);
    else if (level->cameraX - player->x < -CAMERA_MARGIN_X)
        level->cameraX = (int)player->x - CAMERA_MARGIN_X;
    if (level->cameraY - player->y > CAMERA_MARGIN_Y)
        level->cameraY = (int)(player->y + CAMERA_MARGIN_Y);
    else if (level->cameraY - player->y < -CAMERA_MARGIN_Y)
        level->cameraY = (int)player->y - CAMERA_MARGIN_Y;
}

static void mountain_UpdateAcceleration(void)
{
    float normalX;
    float load;
    float normalY;
    float sumX;
    float sumY;
    float forceX;
    float forceY;

    if (rider->line) {
        if (!rider->jumping) {
            forceX = 0;
            forceY = SPEED_UNIT * GRAVITY * rider->mass;
            load = rider->line->normalX * -forceX + rider->line->normalY * -forceY;
            normalX = load * rider->line->normalX;
            normalY = load * rider->line->normalY;
            if (normalX < 0.0f)
                normalX = 0;
            sumX = forceX + normalX;
            sumY = forceY + normalY;
            rider->acceleration = sumY / rider->mass;
        } else {
            rider->acceleration = SPEED_UNIT * GRAVITY;
        }
    } else {
        rider->acceleration = SPEED_UNIT * GRAVITY;
    }
    (void)sumX;
}

static void mountain_Jump(void)
{
    if (rider->jumping || rider->ducking || !rider->line || rider->crashed)
        return;
    rider->acceleration = 0;
    rider->airborne = 0;
    rider->ducking = 0;
    rider->standUp = 0;
    rider->launchAngle = rider->line->angle + LAUNCH_ANGLE;
    rider->jumped = 1;
    mountain_BuildJumpPath();
    SCENE_PlaySound(rider->jumpSound, 0);
}

static void mountain_BuildJumpPath(void)
{
    float velocity;
    float altitude;
    int n;
    float step;
    int tick;
    float pull;

    pull = SPEED_UNIT * GRAVITY / GRAVITY_STEPS;
    step = 1.0f / JUMP_PATH_RATE;
    rider->jumping = 1;
    if (rider->airborne)
        return;
    rider->jumpSpeed = rider->speedY;
    tick = EVENT_GetTime();
    rider->jumpTime = (float)tick / 1000.0f;
    if (rider->jumped)
        velocity = -(SPEED_UNIT * JUMP_SPEED);
    else
        velocity = rider->speedY;
    altitude = rider->y - (float)groundSnap / 1000.0f * 2.0f;
    for (n = 0; n < JUMP_PATH_LENGTH; n++) {
        jumpPath[n] = altitude;
        altitude = velocity * step + altitude;
        velocity += pull;
    }
}

static int mountain_UpdateRider(void)
{
    float momentum;
    Line *passed;
    int crash;
    float pitch;
    float groundY;
    int halt;

    rider->x = frameTime * rider->speedX + rider->x;
    if (rider->jumping)
        rider->y = mountain_GetJumpHeight((float)EVENT_GetTime() * 0.001f - rider->jumpTime);
    else
        rider->y = frameTime * rider->speedY + rider->y;
    while (rider->line) {
        passed = rider->line;
        switch (mountain_GetLineSide(rider->line, rider->x)) {
        case SIDE_ON:
            goto moved;
        case SIDE_BEFORE:
            rider->line = rider->line->from->in[0];
            if (rider->line
                && !mountain_TurnsUpwards(rider->line->directionX, rider->line->directionY, passed->directionX,
                    passed->directionY)
                && !rider->jumping) {
                momentum = mountain_GetSpeed();
                rider->speedX = momentum * rider->line->directionX;
                rider->speedY = momentum * rider->line->directionY;
            }
            break;
        case SIDE_AFTER:
            if (rider->line->to->linkCount > 0) {
                /* A few alternate paths lead back to the previous junction or to themselves. */
                if (EVENT_GetTime() - rider->upTime < UP_TIME && rider->line->to->linkCount > 1
                    && (!FIXES_IsEnabled(FIX_MOUNTAIN_LOOP) || rider->line->to->out[1]->to->x > rider->line->to->x))
                    rider->line = rider->line->to->out[1];
                else
                    rider->line = rider->line->to->out[0];
                if (mountain_TurnsUpwards(rider->line->directionX, rider->line->directionY, passed->directionX,
                        passed->directionY)
                    && !rider->jumping) {
                    rider->speedX = rider->line->directionX
                        * (rider->speedX * rider->line->directionX + rider->speedY * rider->line->directionY);
                    rider->speedY = rider->line->directionY
                        * (rider->speedX * rider->line->directionX + rider->speedY * rider->line->directionY);
                }
            } else {
                rider->line = NULL;
            }
            break;
        }
    }
moved:
    mountain_UpdateVehicles();
    if (rider->line && rider->line != rider->checkpoint && rider->line->from->type == NODE_CHECKPOINT)
        rider->checkpoint = rider->line;
    if (rider->line) {
        groundY = (float)mountain_GetLineY(rider->line, rider->x);
        if (groundY - rider->y < (float)groundSnap / 1000.0f) {
            if (rider->jumping && !rider->crashed && inJumpAnim) {
                mountain_PlayAnim(rider->landPlayer, 0);
                mountain_QueueAnim(rider->cyclePlayer, 1);
                inJumpAnim = 0;
            }
            if (rider->airborne) {
                mountain_AlignSpeed();
                SOUND_Stop(rider->jumpSound);
            }
            rider->jumping = 0;
            rider->airborne = 0;
            if (rider->jumped && !rider->crashed)
                SOUND_Stop(rider->jumpSound);
            if (rider->groundSound && !rider->crashed)
                SCENE_PlaySound(rider->groundSound, 1);
            rider->jumped = 0;
        } else {
            mountain_BuildJumpPath();
            if (!rider->airborne) {
                rider->airborne = 1;
                rider->ducking = 0;
            }
        }
        if (groundY - rider->y < AIR_HEIGHT) {
            if (rider->airSound && SOUND_IsPlaying(rider->airSound)) {
                SOUND_Stop(rider->airSound);
                SOUND_Play(rider->rollSound, 1);
            }
        } else {
            if (rider->airSound && SOUND_IsPlaying(rider->rollSound)) {
                SOUND_Stop(rider->rollSound);
                SOUND_Play(rider->airSound, 1);
                SOUND_SetVolume(rider->airSound, AIR_VOLUME);
            }
            if (!inJumpAnim && !rider->crashed) {
                mountain_PlayAnim(rider->jumpPlayer, 0);
                mountain_QueueAnim(rider->inAirPlayer, 1);
                inJumpAnim = 1;
            }
            if (rider->groundSound && SOUND_IsPlaying(rider->groundSound))
                SOUND_Stop(rider->groundSound);
        }
        if (rider->y - (float)groundSnap / 1000.0f > groundY) {
            rider->y = groundY;
            rider->jumping = 0;
        }
        if (!rider->jumping) {
            if (rider->angle < rider->line->angle)
                rider->angle = MIN(SPEED_UNIT * TURN_SPEED * frameTime + rider->angle, rider->line->angle);
            if (rider->angle > rider->line->angle)
                rider->angle = MAX(rider->angle - SPEED_UNIT * TURN_SPEED * frameTime, rider->line->angle);
        } else if (rider->jumped && rider->angle < BACK_ANGLE) {
            rider->angle = MIN(SPEED_UNIT * TURN_SPEED * frameTime + rider->angle, BACK_ANGLE);
        }
        SOUND_SetPitch(rider->rollSound, (float)MIN(fabs(rider->angle - rider->line->angle + 1.0f), FAST_PITCH));
    }
    pitch = mountain_GetSpeed();
    if (SPEED_UNIT * NORMAL_SPEED > pitch)
        pitch = MAX(1.0f
                - (pitch - SPEED_UNIT * NORMAL_SPEED) / (SPEED_UNIT * SLOW_SPEED - SPEED_UNIT * NORMAL_SPEED)
                    * SLOW_PITCH_DROP,
            SLOW_PITCH);
    else
        pitch = MIN((pitch - SPEED_UNIT * NORMAL_SPEED) / (SPEED_UNIT * FAST_SPEED - SPEED_UNIT * NORMAL_SPEED)
                    * FAST_PITCH_RISE
                + 1.0f,
            FAST_PITCH);
    SOUND_SetPitch(rider->rollSound, pitch);
    mountain_UpdateRiderOutline();
    crash = mountain_CheckCrash();
    if (crash) {
        player->crashed = 1;
        player->crashStarted = 0;
        player->crash = crash;
        if (SOUND_IsPlaying(rider->rollSound))
            SOUND_Stop(rider->rollSound);
        if (rider->airSound && SOUND_IsPlaying(rider->airSound))
            SOUND_Stop(rider->airSound);
        if (SOUND_IsPlaying(rider->jumpSound))
            SOUND_Stop(rider->jumpSound);
        if (rider->groundSound && SOUND_IsPlaying(rider->groundSound))
            SOUND_Stop(rider->groundSound);
    }
    if (rider->crashed) {
        if (!rider->jumping) {
            rider->speedX = 0;
            rider->speedY = 0;
        }
        if (!rider->crashStarted) {
            switch (rider->crash) {
            case CRASH_FORWARD:
                mountain_PlayAnim(rider->crashForwardPlayer, 0);
                break;
            case CRASH_BACKWARD:
                mountain_PlayAnim(rider->crashBackwardPlayer, 0);
                rider->speedX = 0;
                rider->speedY = 0;
                break;
            }
            rider->crashStarted = 1;
        } else if (PLAYER_GetFrame(rider->crashForwardPlayer) >= PLAYER_GetFrameCount(rider->crashForwardPlayer) - 1
            || PLAYER_GetFrame(rider->crashBackwardPlayer) >= PLAYER_GetFrameCount(rider->crashBackwardPlayer) - 1) {
            halt = 0;
            PLAYER_GotoFrame(rider->crashForwardPlayer, 0);
            PLAYER_GotoFrame(rider->crashBackwardPlayer, 0);
            if (mountain_LoseLife())
                mountain_StartRun();
            else
                halt = !mountain_GameOver();
            if (halt)
                return 0;
        }
    }
    return 1;
}

static float mountain_GetJumpHeight(float time)
{
    float position;
    int index;
    float ratio;

    position = time * JUMP_PATH_RATE;
    index = (int)position;
    if (index < 0)
        index = 0;
    if (index >= JUMP_PATH_LENGTH - 1)
        index = JUMP_PATH_LENGTH - 2;
    ratio = position - (float)index;
    return (jumpPath[index + 1] - jumpPath[index]) * ratio + jumpPath[index];
}

static int mountain_GameOver(void)
{
    GAME_SetInProgress(0);
    running = 0;
    mountain_SaveResult();
    return 0;
}

static int mountain_LoseLife(void)
{
    if (SOUND_IsPlaying(rider->rollSound))
        SOUND_Stop(rider->rollSound);
    if (rider->airSound && SOUND_IsPlaying(rider->airSound))
        SOUND_Stop(rider->airSound);
    if (rider->groundSound && SOUND_IsPlaying(rider->groundSound))
        SOUND_Stop(rider->groundSound);
    rider->lives = rider->lives - 1;
    mountain_ShowLives();
    return rider->lives > 0;
}

static int mountain_TurnsUpwards(float x, float y, float previousX, float previousY)
{
    int result;

    if (x * previousY - y * previousX > 0.0f)
        result = 1;
    else
        result = 0;
    return result;
}

static float mountain_GetSpeed(void)
{
    float square = rider->speedX * rider->speedX + rider->speedY * rider->speedY;

    if (square < 0.000001f) {
        return 0.0f;
    } else {
        float length = (float)sqrt(square);

        return length;
    }
}

static void mountain_AlignSpeed(void)
{
    float speed = mountain_GetSpeed();

    if (rider->line) {
        rider->speedY = speed * rider->line->directionY;
    } else {
        rider->speedX = 0;
        rider->speedY = 0;
    }
}

static int mountain_GetLineSide(Line *line, float x)
{
    if (x < line->from->x)
        return SIDE_BEFORE;
    else if (x > line->to->x)
        return SIDE_AFTER;
    else
        return SIDE_ON;
}

static void mountain_UpdateRiderOutline(void)
{
    float s;
    float c;
    const Segment *source;
    int i;

    c = (float)cos(-rider->angle - OUTLINE_ROTATION);
    s = (float)sin(-rider->angle - OUTLINE_ROTATION);
    if (rider->ducking)
        source = duckingOutline;
    else if (rider->jumping)
        source = jumpingOutline;
    else
        source = ridingOutline;
    for (i = 0; i < RIDER_OUTLINE; i++) {
        mountain_Rotate(&rider->outline[i].start, &source[i].start, c, s);
        rider->outline[i].start.x += rider->x;
        rider->outline[i].start.y += rider->y;
        mountain_Rotate(&rider->outline[i].end, &source[i].end, c, s);
        rider->outline[i].end.x += rider->x;
        rider->outline[i].end.y += rider->y;
    }
}

static void mountain_Rotate(FloatPoint *dest, const FloatPoint *source, float cosine, float sine)
{
    dest->x = cosine * source->x - sine * source->y;
    dest->y = sine * source->x + cosine * source->y;
}

static int mountain_CheckCrash(void)
{
    int scrollY;
    int stamped;
    int unused;
    int i;
    int j;
    int k;
    int found;
    int scrollX;

    unused = 0;
    (void)unused;
    stamped = 0;
    if (rider->crashed)
        return CRASH_NONE;
    collisionStamp++;
    for (i = 0; i < level->cellCount; i++) {
        found = 0;
        for (j = 0; j < RIDER_OUTLINE; j++) {
            if (mountain_RectContains(&level->cells[i].rect, &rider->outline[j].start))
                found = 1;
        }
        for (j = 0; j < RIDER_OUTLINE; j++) {
            if (mountain_SegmentHitsRect(&rider->outline[j], &level->cells[i].rect)) {
                found = 1;
                break;
            }
        }
        if (found) {
            mountain_StampCell(&level->cells[i]);
            stamped = 1;
        }
    }
    if (stamped) {
        int x1;
        int x2;
        int y1;
        int y2;

        scrollX = level->cameraX - VIEW_WIDTH / 4;
        scrollY = level->cameraY - VIEW_HEIGHT / 2;
        for (i = 0; i < RIDER_OUTLINE; i++) {
            x1 = (int)rider->outline[i].start.x - scrollX;
            y1 = (int)rider->outline[i].start.y - scrollY;
            x2 = (int)rider->outline[i].end.x - scrollX;
            y2 = (int)rider->outline[i].end.y - scrollY;
            if (mountain_HitsStamp(x1, y1, x2, y2)) {
                if (i > 0 && i < BACK_SEGMENTS_END)
                    return CRASH_BACKWARD;
                return CRASH_FORWARD;
            }
        }
        for (j = 0; j < RIDER_OUTLINE; j++) {
            for (i = 0; i < RIDER_OUTLINE; i++) {
                if (j == i)
                    continue;
                x1 = (int)rider->outline[i].start.x - scrollX;
                y1 = (int)rider->outline[i].start.y - scrollY;
                x2 = (int)rider->outline[j].start.x - scrollX;
                y2 = (int)rider->outline[j].start.y - scrollY;
                if (mountain_HitsStamp(x1, y1, x2, y2)) {
                    if (i > 0 && i < BACK_SEGMENTS_END)
                        return CRASH_BACKWARD;
                    return CRASH_FORWARD;
                }
            }
        }
    }
    for (i = 0; i < level->vehicleCount; i++) {
        if (level->vehicles[i].active) {
            mountain_UpdateVehicleOutline(&level->vehicles[i]);
            for (j = 0; j < RIDER_OUTLINE; j++) {
                for (k = 0; k < VEHICLE_OUTLINE; k++) {
                    if (mountain_SegmentsIntersect(&level->vehicles[i].outline[k], &rider->outline[j])) {
                        if (level->vehicles[i].crashPlayer)
                            level->vehicles[i].speed = 0;
                        level->vehicles[i].hit = 1;
                        return CRASH_FORWARD;
                    }
                }
            }
        }
    }
    return CRASH_NONE;
}

static void mountain_UpdateVehicleOutline(Vehicle *vehicle)
{
    float s;
    float c;
    const Segment *source;
    int i;

    c = (float)cos(-vehicle->angle - OUTLINE_ROTATION);
    s = (float)sin(-vehicle->angle - OUTLINE_ROTATION);
    source = vehicle->shape;
    if (vehicle->type) {
        for (i = 0; i < VEHICLE_OUTLINE; i++) {
            vehicle->outline[i].start.x = vehicle->x + source[i].start.x;
            vehicle->outline[i].start.y = vehicle->y + source[i].start.y;
            vehicle->outline[i].end.x = vehicle->x + source[i].end.x;
            vehicle->outline[i].end.y = vehicle->y + source[i].end.y;
        }
    } else {
        for (i = 0; i < VEHICLE_OUTLINE; i++) {
            mountain_Rotate(&vehicle->outline[i].start, &source[i].start, c, s);
            vehicle->outline[i].start.x += vehicle->x;
            vehicle->outline[i].start.y += vehicle->y;
            mountain_Rotate(&vehicle->outline[i].end, &source[i].end, c, s);
            vehicle->outline[i].end.x += vehicle->x;
            vehicle->outline[i].end.y += vehicle->y;
        }
    }
}

static int mountain_SegmentsIntersect(Segment *a, Segment *b)
{
    float wa;
    float wb;
    float ha;
    float hb;
    float crossX;
    float aY0;
    float bY0;
    float crossY;
    float bSlope;
    float aSlope;

    wa = a->end.x - a->start.x;
    ha = a->end.y - a->start.y;
    wb = b->end.x - b->start.x;
    hb = b->end.y - b->start.y;
    if (wa != 0.0f)
        aSlope = ha / wa;
    else
        aSlope = 0;
    if (wb != 0.0f)
        bSlope = hb / wb;
    else
        bSlope = 0;
    if (aSlope == bSlope)
        return 0;
    aY0 = a->start.y - aSlope * a->start.x;
    bY0 = b->start.y - bSlope * b->start.x;
    if (wa == 0.0f) {
        crossX = a->start.x;
        crossY = bSlope * crossX + bY0;
    } else if (wb == 0.0f) {
        crossX = b->start.x;
        crossY = aSlope * crossX + aY0;
    } else {
        crossX = (bY0 - aY0) / (aSlope - bSlope);
        crossY = aSlope * crossX + aY0;
    }
    if (!mountain_IsOnSegment(a, crossX, crossY) || !mountain_IsOnSegment(b, crossX, crossY))
        return 0;
    return 1;
}

static int mountain_IsOnSegment(Segment *segment, float x, float y)
{
    float t;
    float offset;
    float span;

    offset = x - segment->start.x;
    if ((span = segment->end.x - segment->start.x) == 0.0f) {
        offset = y - segment->start.y;
        span = segment->end.y - segment->start.y;
    }
    if ((t = offset / span) > 1.0f || t < 0.0f)
        return 0;
    return 1;
}

static int mountain_HitsStamp(int x1, int y1, int x2, int y2)
{
    int incX;
    int offset;
    int incY;
    int i;
    int restX;
    int span;
    int restY;
    int dx;
    int dy;

    if (x1 < x2) {
        dx = x2 - x1;
        incX = 1;
    } else {
        dx = x1 - x2;
        incX = -1;
    }
    if (y1 < y2) {
        dy = y2 - y1;
        incY = 1;
    } else {
        dy = y1 - y2;
        incY = -1;
    }
    if (dx > dy)
        span = dx;
    else
        span = dy;
    if (!span)
        return 0;
    restX = restY = span >> 1;
    for (i = 0; i < span; i++) {
        offset = y1 * VIEW_WIDTH + x1;
        if (x1 >= 0 && x1 < VIEW_WIDTH - 1 && y1 >= 0 && y1 < VIEW_HEIGHT - 1 && collisionMap[offset] == collisionStamp)
            return 1;
        restX += dx;
        if (restX >= span) {
            restX -= span;
            x1 += incX;
        }
        restY += dy;
        if (restY >= span) {
            restY -= span;
            y1 += incY;
            offset += VIEW_WIDTH;
        }
    }
    return 0;
}

static void mountain_StampCell(Cell *cell)
{
    SurfaceDesc desc;
    int cameraY;
    unsigned char *pixels;
    int x0;
    int x;
    int *dst;
    int i;
    int y;
    int x2;
    int j;
    int top;
    int scrollX;
    int y2;

    if (!cell->surface)
        return;
    scrollX = level->cameraX - PRINT_Divide(VIEW_WIDTH / 2, 2);
    cameraY = level->cameraY - VIEW_HEIGHT / 2;
    y = cell->rect.top - cameraY;
    top = mountain_Limit(y, VIEW_HEIGHT - 1);
    y2 = mountain_Limit(y + TILE_SIZE, VIEW_HEIGHT - 1);
    if (top >= y2)
        return;
    x = cell->rect.left - scrollX;
    x0 = mountain_Limit(x, VIEW_HEIGHT - 1);
    x2 = mountain_Limit(x + TILE_SIZE, VIEW_WIDTH - 1);
    if (x0 >= x2)
        return;
    DRAW_LockSurface(cell->surface, &desc);
    pixels = desc.pixels;
    for (j = top; j < y2; j++) {
        dst = &collisionMap[j * VIEW_WIDTH] + x0;
        for (i = x0; i < x2; i++) {
            if (((unsigned short *)pixels)[i - x0] != keyColor)
                dst[i - x0] = collisionStamp;
        }
        pixels += desc.pitch;
    }
    WINDRAW_UnlockSurface(cell->surface);
}

static int mountain_Limit(int value, int max)
{
    if (value < 0)
        return 0;
    if (value > max)
        return max;
    return value;
}

static void mountain_UpdateVehicles(void)
{
    SurfaceDesc desc;
    float range;
    Line *track;
    int i;
    float gain;
    float dx;
    float dy;

    for (i = 0; i < level->vehicleCount; i++) {
        if (level->vehicles[i].active) {
            track = level->vehicles[i].line;
            if (track && track->to->x > level->cameraX - VIEW_WIDTH) {
                level->vehicles[i].x -= frameTime * track->directionX * level->vehicles[i].speed;
                level->vehicles[i].y -= frameTime * track->directionY * level->vehicles[i].speed;
                if (level->vehicles[i].angle < track->angle)
                    level->vehicles[i].angle =
                        MIN(level->vehicles[i].angle + SPEED_UNIT * TURN_SPEED * frameTime, track->angle);
                if (level->vehicles[i].angle > track->angle)
                    level->vehicles[i].angle =
                        MAX(level->vehicles[i].angle - SPEED_UNIT * TURN_SPEED * frameTime, track->angle);
                switch (mountain_GetLineSide(track, level->vehicles[i].x)) {
                case SIDE_ON:
                    break;
                case SIDE_BEFORE:
                    level->vehicles[i].line = track->from->in[0];
                    break;
                default:
                    level->vehicles[i].line = NULL;
                    break;
                }
                if (level->vehicles[i].hit && level->vehicles[i].crashPlayer && level->vehicles[i].player->playing) {
                    PLAYER_Stop(level->vehicles[i].player);
                    PLAYER_StartDirect(level->vehicles[i].crashPlayer);
                }
                DRAW_LockSurface(level->vehicles[i].surface, &desc);
                if (level->vehicles[i].hit && level->vehicles[i].crashPlayer)
                    PLAYER_UpdateDirect(level->vehicles[i].crashPlayer, 0, 0, &desc);
                else
                    PLAYER_UpdateDirect(level->vehicles[i].player, 0, 0, &desc);
                WINDRAW_UnlockSurface(level->vehicles[i].surface);
                if (level->vehicles[i].sound && SOUND_IsPlaying(level->vehicles[i].sound)) {
                    dx = level->vehicles[i].x - (float)level->cameraX;
                    dy = level->vehicles[i].y - (float)level->cameraY;
                    if ((range = dx * dx + dy * dy) > 0.0f)
                        range = (float)sqrt(range);
                    if ((gain = 1.0f - (range - SOUND_NEAR) / SOUND_RANGE) < 0.0f)
                        gain = 0;
                    if (gain > 1.0f)
                        gain = 1.0f;
                    SOUND_SetVolume(level->vehicles[i].sound, -(int)(SOUND_SILENT * gain));
                }
            } else {
                level->vehicles[i].active = 0;
                if (level->vehicles[i].sound && SOUND_IsPlaying(level->vehicles[i].sound))
                    SOUND_Stop(level->vehicles[i].sound);
            }
        } else if (rider->line && rider->line->from == level->vehicles[i].trigger) {
            if ((i == level->trucks[level->nextTruck] && level->truckCount > 0)
                || (i == level->walkers[level->nextWalker] && level->walkerCount > 0)) {
                PLAYER_StartDirect(level->vehicles[i].player);
                level->vehicles[i].active = 1;
                if (level->vehicles[i].sound && !SOUND_IsPlaying(level->vehicles[i].sound)) {
                    SOUND_Play(level->vehicles[i].sound, 1);
                    SOUND_SetVolume(level->vehicles[i].sound, 0);
                }
            }
        }
    }
}

static void mountain_Coast(void)
{
    float speed;

    if (rider->jumping)
        return;
    speed = mountain_GetSpeed();
    if (speed < SPEED_UNIT * NORMAL_SPEED)
        mountain_SetSpeed(SPEED_UNIT * NORMAL_SPEED);
    else if (speed > SPEED_UNIT * NORMAL_SPEED)
        mountain_SetSpeed(SPEED_UNIT * NORMAL_SPEED);
}

static void mountain_SetSpeed(float speed)
{
    float scale;
    float square;

    square = rider->speedX * rider->speedX + rider->speedY * rider->speedY;
    if (square < 0.000001f)
        return;
    scale = speed / (Unrounded)sqrt(square);
    rider->speedX = scale * rider->speedX;
    rider->speedY = scale * rider->speedY;
    if (rider->speedX < MIN_SPEED_X)
        rider->speedX = rider->speedX;
}

static void mountain_Brake(void)
{
    float speed;

    if (rider->ducking || rider->jumping) {
        mountain_Coast();
    } else {
        speed = mountain_GetSpeed();
        if (speed > SPEED_UNIT * SLOW_SPEED)
            mountain_SetSpeed(MAX(speed - SPEED_UNIT * ACCELERATION, SPEED_UNIT * SLOW_SPEED));
    }
}

static void mountain_SpeedUp(void)
{
    float speed;

    if (rider->ducking || rider->jumping) {
        mountain_Coast();
    } else {
        speed = mountain_GetSpeed();
        if (speed < SPEED_UNIT * FAST_SPEED)
            mountain_SetSpeed(MIN(SPEED_UNIT * ACCELERATION + speed, SPEED_UNIT * FAST_SPEED));
    }
}

static void mountain_LimitSpeed(void)
{
    float speed;

    if (rider->jumping)
        return;
    speed = mountain_GetSpeed();
    if (speed < SPEED_UNIT * SLOW_SPEED)
        mountain_SetSpeed(SPEED_UNIT * SLOW_SPEED);
    else if (speed > SPEED_UNIT * FAST_SPEED)
        mountain_SetSpeed(SPEED_UNIT * FAST_SPEED);
}

static void mountain_Duck(void)
{
    if (rider->ducking || rider->jumping || rider->crashed)
        return;
    rider->ducking = 1;
    rider->standUp = 1;
    mountain_PlayAnim(rider->duckPlayer, 1);
    mountain_Coast();
}

static void mountain_SaveResult(void)
{
    int i;
    int stored[PARTS];
    char name[260];
    char *title = MOUNTAIN_scene.title;

    PRESET_FLAGS(stored);
    PROFILE_GetSectionData(0, stored, sizeof(stored));
    PROFILE_SetSectionData(0, rider->parts, sizeof(rider->parts));
    for (i = 0; i < PARTS; i++) {
        if (!stored[i] && rider->parts[i]) {
            switch (i) {
            case PART_FILM:
                AWARDDLG_Show(AWARD_FILMCLIPS, NULL, NULL, 1, 0);
                break;
            case PART_DINGS:
                AWARDDLG_Show(AWARD_PARTS, NULL, NULL, 1, 0);
                break;
            }
        }
    }
    if (maps && INI_GetSectionName(maps, levelIndex, name) == 0)
        title = name;
    HISCORE_Submit(LANGUAGE_GetText(title), levelIndex, rider->score, scoreLimits, HISCORE_POINTS, NULL);
}

static int mountain_CheckFinish(void)
{
    if (!rider->started && level->startX <= rider->x) {
        rider->started = 1;
        rider->startTime = EVENT_GetTime();
        rider->finished = 0;
    } else if (!rider->finished && level->finishX <= rider->x) {
        rider->finishTime = EVENT_GetTime();
        rider->finished = 1;
    }
    return rider->finished;
}

static void mountain_UpdateLabels(void)
{
    Rect rect;

    LABEL_Print(&timeLabel, &font,
        PATH_Format("%d:%02d", (int)mountain_GetTime(), (int)(fmod(mountain_GetTime(), 1.0) * 100.0)),
        ALIGN_RIGHT | ALIGN_MIDDLE);
    LABEL_Print(&scoreLabel, &font, PATH_Format("%d", rider->score), ALIGN_RIGHT | ALIGN_MIDDLE);
    PROGRESS_SetValue(progressBar, mountain_GetProgress());
    SCENE_GetCursorRect(&rect);
    DRAW_Invalidate(rect.left, rect.top, rect.right, rect.bottom);
}

static float mountain_GetProgress(void)
{
    float progress;

    if (!running) {
        return 0.0f;
    } else {
        progress = (rider->x - level->startX) / (level->finishX - level->startX);
        return MAX(0.0f, MIN(1.0f, progress));
    }
}

static Unrounded mountain_GetTime(void)
{
    if (rider->finished)
        return mountain_GetFinishTime();
    else if (rider->started)
        return (EVENT_GetTime() - rider->startTime) / 1000.0f;
    else
        return 0.0f;
}

static Unrounded mountain_GetFinishTime(void)
{
    if (rider->finished)
        return (rider->finishTime - rider->startTime) / 1000.0f;
    else
        return 0.0f;
}

static void mountain_KeyPress(int key)
{
    switch (key) {
    case VK_UP:
        if (player)
            player->upTime = EVENT_GetTime();
        break;
    }
}

static void mountain_Timer(int id, intptr_t data)
{
    if (data) {
        int *counter = (int *)data;

        (*counter)++;
    }
}

static void mountain_MouseDown(int hotspot, int x, int y)
{
}

static void mountain_RightMouseDown(int hotspot, int x, int y)
{
}

static void mountain_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_EASY:
        difficulty = EASY;
        break;
    case BUTTON_MEDIUM:
        difficulty = MEDIUM;
        break;
    case BUTTON_HARD:
        difficulty = HARD;
        break;
    case BUTTON_START:
        mountain_StartLevel();
        break;
    case BUTTON_PREVIOUS_LEVEL:
        levelIndex = mountain_Wrap(levelIndex, INI_GetSectionCount(maps), -1);
        mountain_SelectLevel();
        break;
    case BUTTON_NEXT_LEVEL:
        levelIndex = mountain_Wrap(levelIndex, INI_GetSectionCount(maps), 1);
        mountain_SelectLevel();
        break;
    }
}

static int mountain_Wrap(int value, int count, int step)
{
    int result = value + step;

    if (count <= 1)
        result = 0;
    else if (result < 0)
        result = count - (-result % count);
    else
        result %= count;
    return result;
}
