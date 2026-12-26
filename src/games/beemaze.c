#include "games/beemaze.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/animseq.h"
#include "engine/bitfont.h"
#include "engine/cheat.h"
#include "engine/debug.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/rect.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define BEE_COUNT 7
#define LIFE_COUNT 3
#define HONEY_SPOT_COUNT 4
#define FLOWER_COUNT 2
#define ARROW_COUNT 5
#define MAX_TRAIL 25
#define MAX_BEES 7
#define MAX_GUNS 7
#define MAX_HONEY 4

#define CELL_SIZE 32
#define SHEET_WIDTH 15
#define PLAYER_WIDTH 40
#define PLAYER_HEIGHT 52
#define WRAP_X (BEEMAZE_WIDTH * CELL_SIZE)
#define WRAP_Y (BEEMAZE_HEIGHT * CELL_SIZE)
#define PLAYER_X 43
#define PLAYER_Y 66
#define BEE_X 48
#define BEE_Y 74
#define MAZE_LEFT 48
#define MAZE_RIGHT 752
#define MAZE_TOP 74
#define MAZE_BOTTOM 586

#define TOUCH_DISTANCE 16
#define SAFE_DISTANCE 160
#define BEE_INTERVAL 20
#define BEE_SPEED 0.6
#define ANGRY_SPEED 0.9
#define LEVEL_SPEEDUP 0.1
#define MUSHROOM_SPEEDUP 1.5
#define PLAYER_SPEED 128
#define PLAYER_PAUSE 1000
#define FRAME_TIME 25
#define FAST_FRAME_TIME 15
#define FLOWER_TIME 5000
#define EFFECT_TIME 10000
#define FLASH_TIME 300
#define FLASH_COUNT 6
#define START_TIME 1000
#define TOURNAMENT_LEVELS 5

#define STICK_POINTS 2
#define BERRY_POINTS 10
#define NUT_POINTS 20
#define MUSHROOM_POINTS 30
#define HONEY_POINTS 250

#define COLOR_KEY 0xff00

#define SMOKE 1
#define MUSHROOM 2
#define HONEY 4
#define FLASH 8

enum {
    HOTSPOT_EXIT = 1,
    HOTSPOT_HELP,
    HOTSPOT_START = 101
};

enum {
    NONE,
    RIGHT,
    DOWN,
    LEFT,
    UP
};

enum {
    CELL_START = 1,
    CELL_ITEM,
    CELL_HONEY,
    CELL_WALL,
    CELL_PATH,
    CELL_TUNNEL
};

enum {
    ITEM_NONE,
    ITEM_BERRIES,
    ITEM_NUT,
    ITEM_MUSHROOM,
    ITEM_KINDS = 20
};

static int beemaze_HandleEvent(Event *event);
static void beemaze_KeyPress(int key);
static void beemaze_KeyRelease(int key);
static void beemaze_Tick(void);
static void beemaze_AnimateFlowers(void);
static void beemaze_MoveBees(void);
static int beemaze_IsBeeCell(int x, int y);
static int beemaze_IsOnTrail(int x, int y);
static Point beemaze_MoveBeePanic(int bee, int step);
static int beemaze_GetFleeDirection(int bee);
static void beemaze_LowerStep(int x, int y, int *step);
static Point beemaze_MoveBeeOnTrail(int bee, int step);
static int beemaze_GetTrailDirection(int x, int y);
static Point beemaze_MoveBeeAngry(int bee, int step);
static int beemaze_FindPlayer(int bee);
static Point beemaze_MoveBeeRandom(int bee, int step);
static int beemaze_ChooseDirection(int bee);
static int beemaze_ChooseAfterDown(int bee);
static int beemaze_ChooseAfterRight(int bee);
static int beemaze_ChooseAfterUp(int bee);
static int beemaze_ChooseAfterLeft(int bee);
static void beemaze_SmokeBees(void);
static void beemaze_MoveSmoke(void);
static void beemaze_MovePlayer(void);
static Point beemaze_StepPlayer(Point position, int step);
static int beemaze_IsTunnel(int x, int y, int direction);
static void beemaze_PickUp(int x, int y);
static void beemaze_PlaySound(char *name, int count);
static void beemaze_ShowScore(void);
static void beemaze_AddTrail(int x, int y);
static int beemaze_IsPlayerCell(int x, int y);
static void beemaze_ClipPlayer(void);
static void beemaze_RestartLevel(void);
static void beemaze_RemoveFlowers(void);
static void beemaze_StartLevel(void);
static void beemaze_PlaceBees(void);
static int beemaze_IsOpenArea(Point position);
static int beemaze_IsFarFromPlayer(Point position);
static void beemaze_PlaceGuns(void);
static int beemaze_IsItemCell(int x, int y);
static void beemaze_PlaceItems(void);
static void beemaze_StartFlowers(void);
static void beemaze_PlaceRandomItem(int x, int y);
static void beemaze_PlaceHoney(void);
static void beemaze_FreeTrail(void);
static void beemaze_LoseLife(void);
static void beemaze_GameOver(void);
static void beemaze_ShowStart(int position);
static int beemaze_IsStung(void);
static void beemaze_Timer(int position, intptr_t data);
static void beemaze_MouseDown(int hotspot, int x, int y);
static void beemaze_StartGame(void);
static void beemaze_ButtonClick(int hotspot, int x, int y);
static void beemaze_AnimFinished(Anim *anim);
static void beemaze_Begin(intptr_t data);
static void beemaze_LoadFonts(void);
static void beemaze_CheatMushroom(void);
static void beemaze_CheatZoom(void);
static void beemaze_ZoomOut(void);
static void beemaze_End(void);
static void beemaze_HotspotEnter(int hotspot);

static const Rect titleRect = {300, 22, 501, 54};
static const Rect scoreRect = {625, 32, 716, 55};
static const int limits[HISCORE_LEVELS] = {2500, 5000, 10000, 20000};

static int beeDirections[BEE_COUNT] = {DOWN, DOWN, DOWN, DOWN, DOWN, DOWN, DOWN};
static Point arrowPositions[ARROW_COUNT] = {{46, 72}, {366, 106}, {688, 72}, {688, 522}, {46, 522}};

static Anim flower1a = {"level1a", 1, 1, 1, 0, 0, 232, 294};
static Anim flower1b = {"level1b", 1, 1, 1, 0, 0, 232, 294};
static Anim flower2a = {"level2a", 1, 1, 1, 1, 0, 341, 214};
static Anim flower2b = {"level2b", 1, 1, 1, 0, 0, 530, 360};
static Anim flower3 = {"level3", 1, 1, 1, 1, 0, 358, 328};
static Anim flower4 = {"level4", 1, 1, 1, 0, 0, 560, 302};
static Anim flower5 = {"level5", 1, 1, 1, 1, 0, 190, 348};
static Anim cry = {"cry", 1};
static Anim startIcon = {"start_icon", 0, 1, 1, 0, HOTSPOT_START, 225, 172};

static Anim *flowers1[] = {&flower1a, &flower1b, NULL};
static Anim *flowers2[] = {&flower2a, &flower2b, NULL};
static Anim *flowers3[] = {&flower3, NULL};
static Anim *flowers4[] = {&flower4, NULL};
static Anim *flowers5[] = {&flower5, NULL};
static Anim **flowers[BEEMAZE_MAZE_COUNT] = {flowers1, flowers2, flowers3, flowers4, flowers5};

static Anim playerAnim = {"", 1, 1, 1, 1};
static Anim smokeAnim = {"smoke", 1, 1, 1, 1};
static Anim arrowAnim = {"arrow", 1, 1, 1, 1};
static Anim pointsAnim = {"250_points", 1, 1, 1};
static Anim bees[BEE_COUNT] = {{"bees", 1, 1, 1, 1}, {"bees", 1, 1, 1, 1}, {"bees", 1, 1, 1, 1}, {"bees", 1, 1, 1, 1},
    {"bees", 1, 1, 1, 1}, {"bees", 1, 1, 1, 1}, {"bees", 1, 1, 1, 1}};
static Anim sleepingBees[BEE_COUNT] = {{"bee_sleep", 1, 1, 1, 1}, {"bee_sleep", 1, 1, 1, 1}, {"bee_sleep", 1, 1, 1, 1},
    {"bee_sleep", 1, 1, 1, 1}, {"bee_sleep", 1, 1, 1, 1}, {"bee_sleep", 1, 1, 1, 1}, {"bee_sleep", 1, 1, 1, 1}};
static Anim levelAnim = {" ", 0, 1, 0, 0, 0, 47, 73};
static Anim sound = {" ", 1};
static int lastWanted = -1;

Scene BEEMAZE_scene = {SCENE_SUBGAME, "beemaze", "tvroom", "beemaze:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    beemaze_HandleEvent, SCENE_HIDES_CURSOR};

static Point beeCells[BEE_COUNT];
static int animStep;
static Timer *stunTimers[BEE_COUNT];
static Anim scoreLabel;
static int trailIndex;
static int levelDone;
static int lastTime;
static Timer *smokeTimer;
static int gunCount;
static Surface *honeySmokeCycle;
static Anim items[BEEMAZE_HEIGHT][BEEMAZE_WIDTH];
static Font bigFont;
static Point *trail;
static int mushroomCount;
static int beesReset;
static int running;
static int score;
static Timer *flashTimer;
static int stunned[BEE_COUNT];
static int honeyCount;
static int shownScore;
static Surface *smokeCycle;
static int gameOver;
static int stickCount;
static Point player;
static int direction;
static int powerups;
static Surface *honeyCycle;
static Point beePositions[BEE_COUNT];
static int frameTime;
static Surface *walkCycle;
static int berryCount;
static Timer *mushroomTimer;
static int nextFlowerTime;
static Point smokePosition;
static int clearHoneyMask;
static Point playerCenter;
static int nutCount;
static Point target;
static int wanted;
static Anim title;
static Font smallFont;
static int lives;
static Anim *trailAnims;
static Anim lifeAnims[LIFE_COUNT];
static Point honeySpots[HONEY_SPOT_COUNT];
static int level;
static int beeCount;
static int beeLastTime;
static int moveLastTime;
static int lastStep;
static int lastFrameTime;
static unsigned int frame;
static int flashCount;

static int beemaze_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        beemaze_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        beemaze_End();
        break;
    case EVENT_MOUSE_DOWN:
        beemaze_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        beemaze_KeyPress(event->position);
        break;
    case EVENT_KEY_RELEASE:
        beemaze_KeyRelease(event->position);
        break;
    case EVENT_BUTTON_CLICK:
        beemaze_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        beemaze_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        beemaze_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        beemaze_Tick();
        break;
    case EVENT_HOTSPOT_ENTER:
        beemaze_HotspotEnter(event->hotspot);
        break;
    }
    return 0;
}

static void beemaze_KeyPress(int key)
{
    switch (key) {
    case VK_RIGHT:
        if (running)
            wanted = RIGHT;
        break;
    case VK_LEFT:
        if (running)
            wanted = LEFT;
        break;
    case VK_UP:
        if (running)
            wanted = UP;
        break;
    case VK_DOWN:
        if (running)
            wanted = DOWN;
        break;
    }
}

static void beemaze_KeyRelease(int key)
{
    switch (key) {
    case VK_RIGHT:
        if (wanted == RIGHT)
            wanted = NONE;
        break;
    case VK_LEFT:
        if (wanted == LEFT)
            wanted = NONE;
        break;
    case VK_UP:
        if (wanted == UP)
            wanted = NONE;
        break;
    case VK_DOWN:
        if (wanted == DOWN)
            wanted = NONE;
        break;
    }
}

static void beemaze_Tick(void)
{
    int now;

    if (running) {
        beemaze_AnimateFlowers();
        now = EVENT_GetTime();
        frameTime = now - lastTime;
        lastTime = now;
        if (!stickCount && !berryCount && !nutCount && !mushroomCount) {
            levelDone = 1;
            beemaze_RestartLevel();
        }
        if (running) {
            beemaze_MovePlayer();
            beemaze_MoveSmoke();
            beemaze_MoveBees();
            if (powerups & SMOKE)
                beemaze_SmokeBees();
            else if (beemaze_IsStung())
                beemaze_LoseLife();
        }
    }
}

static void beemaze_AnimateFlowers(void)
{
    Anim **list = flowers[level % BEEMAZE_MAZE_COUNT];
    int i;

    if (nextFlowerTime <= EVENT_GetTime()) {
        nextFlowerTime = EVENT_GetTime() + FLOWER_TIME;
        for (i = 0; list[i]; i++) {
            Anim *anim = list[i];

            if (!anim->flags && SCENE_IsPlaying(anim))
                return;
        }
        for (i = 0; list[i]; i++) {
            Anim *anim = list[i];

            if (!anim->flags && !EVENT_Random(3)) {
                if (!SCENE_IsAdded(anim))
                    SCENE_AddAnim(anim, -1, -1, 101);
                SCENE_PlayAnim(anim);
                return;
            }
        }
    }
}

static void beemaze_MoveBees(void)
{
    int now;
    int elapsed;
    int step;
    int i;

    if (beesReset) {
        beeLastTime = 0;
        beesReset = 0;
    }
    now = EVENT_GetTime();
    if (!beeLastTime)
        beeLastTime = now;
    elapsed = now - beeLastTime;
    if (elapsed >= BEE_INTERVAL) {
        if (powerups & HONEY)
            step = (int)((level / BEEMAZE_MAZE_COUNT * LEVEL_SPEEDUP + ANGRY_SPEED) * (elapsed * PLAYER_SPEED)) / 1000;
        else
            step = (int)((level / BEEMAZE_MAZE_COUNT * LEVEL_SPEEDUP + BEE_SPEED) * (elapsed * PLAYER_SPEED)) / 1000;
        beeLastTime = now;
        if (step) {
            for (i = 0; i < beeCount; i++) {
                if (SCENE_IsPlaying(&bees[i])) {
                    Point position;
                    int x = beePositions[i].x / CELL_SIZE;
                    int y = beePositions[i].y / CELL_SIZE;

                    if (powerups & HONEY) {
                        position = beemaze_MoveBeeAngry(i, step);
                        if (!beemaze_IsBeeCell(beeCells[i].x, beeCells[i].y))
                            DEBUG_Log("BEEMAZE::bm_movebees, bee_nextcell IS ILLEGAL, move = pissed");
                    } else if (beemaze_IsOnTrail(x, y)) {
                        position = beemaze_MoveBeeOnTrail(i, step);
                        if (!beemaze_IsBeeCell(beeCells[i].x, beeCells[i].y))
                            DEBUG_Log("BEEMAZE::bm_movebees, bee_nextcell IS ILLEGAL, move = trail");
                    } else if (powerups & SMOKE) {
                        position = beemaze_MoveBeePanic(i, step);
                        if (!beemaze_IsBeeCell(beeCells[i].x, beeCells[i].y))
                            DEBUG_Log("BEEMAZE::bm_movebees, bee_nextcell IS ILLEGAL, move = panic");
                    } else {
                        position = beemaze_MoveBeeRandom(i, step);
                        if (!beemaze_IsBeeCell(beeCells[i].x, beeCells[i].y))
                            DEBUG_Log("BEEMAZE::bm_movebees, bee_nextcell IS ILLEGAL, move = random");
                    }
                    beePositions[i] = position;
                    SCENE_MoveAnim(&bees[i], beePositions[i].x + BEE_X, beePositions[i].y + BEE_Y);
                }
            }
        }
    }
}

static int beemaze_IsBeeCell(int x, int y)
{
    int maze = level % BEEMAZE_MAZE_COUNT;

    if (x < BEEMAZE_WIDTH && x >= 0 && y < BEEMAZE_HEIGHT && y >= 0) {
        if (BEEMAZE_mazes[maze][y][x] == CELL_TUNNEL)
            return 1;
        if (BEEMAZE_mazes[maze][y][x] == CELL_START)
            return 1;
        if (BEEMAZE_mazes[maze][y][x] == CELL_ITEM)
            return 1;
        if (BEEMAZE_mazes[maze][y][x] == CELL_HONEY)
            return 1;
        return BEEMAZE_mazes[maze][y][x] == CELL_PATH;
    }
    return 0;
}

static int beemaze_IsOnTrail(int x, int y)
{
    int i;

    for (i = 0; i < level; i++) {
        if (trail[i].x == x && trail[i].y == y)
            return 1;
    }
    return 0;
}

static Point beemaze_MoveBeePanic(int bee, int step)
{
    Point position = beePositions[bee];
    int dx = abs(position.x - beeCells[bee].x * CELL_SIZE);
    int dy = abs(position.y - beeCells[bee].y * CELL_SIZE);

    beemaze_LowerStep(dx, dy, &step);
    if ((dx < step) ^ (dy < step)) {
        switch (beeDirections[bee]) {
        case RIGHT:
            position.x += step;
            break;
        case DOWN:
            position.y += step;
            break;
        case LEFT:
            position.x -= step;
            break;
        case UP:
            position.y -= step;
            break;
        }
    } else {
        position.x = beeCells[bee].x * CELL_SIZE;
        position.y = beeCells[bee].y * CELL_SIZE;
        if (dx)
            dx = step - dx;
        else if (dy)
            dx = step - dy;
        else
            dx = step;
        switch (beemaze_GetFleeDirection(bee)) {
        case RIGHT:
            beeCells[bee].x++;
            position.x += dx;
            beeDirections[bee] = RIGHT;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovepanic, bee_nextcell = ILLEGAL, BM_RIGHT");
            break;
        case DOWN:
            beeCells[bee].y++;
            position.y += dx;
            beeDirections[bee] = DOWN;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovepanic, bee_nextcell = ILLEGAL, BM_DOWN");
            break;
        case LEFT:
            beeCells[bee].x--;
            position.x -= dx;
            beeDirections[bee] = LEFT;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovepanic, bee_nextcell = ILLEGAL, BM_LEFT");
            break;
        case UP:
            beeCells[bee].y--;
            position.y -= dx;
            beeDirections[bee] = UP;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovepanic, bee_nextcell = ILLEGAL, BM_UP");
            break;
        }
    }
    return position;
}

static int beemaze_GetFleeDirection(int bee)
{
    int dx = player.x - beePositions[bee].x;
    int dy = player.y - beePositions[bee].y;

    if (dx < 0 && dy < 0) {
        if (dx > dy) {
            if (beemaze_IsBeeCell(beeCells[bee].x + 1, beeCells[bee].y))
                return RIGHT;
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y + 1))
                return DOWN;
        } else {
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y + 1))
                return DOWN;
            if (beemaze_IsBeeCell(beeCells[bee].x + 1, beeCells[bee].y))
                return RIGHT;
        }
    }
    if (dx >= 0 && dy < 0) {
        if (abs(dx) > abs(dy)) {
            if (beemaze_IsBeeCell(beeCells[bee].x - 1, beeCells[bee].y))
                return LEFT;
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y + 1))
                return DOWN;
        } else {
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y + 1))
                return DOWN;
            if (beemaze_IsBeeCell(beeCells[bee].x - 1, beeCells[bee].y))
                return LEFT;
        }
    }
    if (dx >= 0 && dy >= 0) {
        if (dx < dy) {
            if (beemaze_IsBeeCell(beeCells[bee].x - 1, beeCells[bee].y))
                return LEFT;
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y - 1))
                return UP;
        } else {
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y - 1))
                return UP;
            if (beemaze_IsBeeCell(beeCells[bee].x - 1, beeCells[bee].y))
                return LEFT;
        }
    }
    if (dx < 0 && dy >= 0) {
        if (abs(dx) < abs(dy)) {
            if (beemaze_IsBeeCell(beeCells[bee].x + 1, beeCells[bee].y))
                return RIGHT;
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y - 1))
                return UP;
        } else {
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y - 1))
                return UP;
            if (beemaze_IsBeeCell(beeCells[bee].x + 1, beeCells[bee].y))
                return RIGHT;
        }
    }
    return NONE;
}

static void beemaze_LowerStep(int x, int y, int *step)
{
    int largest = MAX(x, y);

    if (largest < *step)
        *step = largest;
}

static Point beemaze_MoveBeeOnTrail(int bee, int step)
{
    Point position = beePositions[bee];
    int dx = abs(position.x - beeCells[bee].x * CELL_SIZE);
    int dy = abs(position.y - beeCells[bee].y * CELL_SIZE);

    beemaze_LowerStep(dx, dy, &step);
    if ((dx < step) ^ (dy < step)) {
        switch (beeDirections[bee]) {
        case RIGHT:
            position.x += step;
            break;
        case DOWN:
            position.y += step;
            break;
        case LEFT:
            position.x -= step;
            break;
        case UP:
            position.y -= step;
            break;
        }
    } else {
        position.x = beeCells[bee].x * CELL_SIZE;
        position.y = beeCells[bee].y * CELL_SIZE;
        if (dx)
            dx = step - dx;
        else if (dy)
            dx = step - dy;
        else
            dx = step;
        switch (beemaze_GetTrailDirection(beeCells[bee].x, beeCells[bee].y)) {
        case RIGHT:
            if (beemaze_IsBeeCell(beeCells[bee].x + 1, beeCells[bee].y))
                beeCells[bee].x++;
            position.x += dx;
            beeDirections[bee] = RIGHT;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovetrail; direction == BM_RIGHT");
            break;
        case DOWN:
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y + 1))
                beeCells[bee].y++;
            position.y += dx;
            beeDirections[bee] = DOWN;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovetrail; direction == BM_DOWN");
            break;
        case LEFT:
            if (beemaze_IsBeeCell(beeCells[bee].x - 1, beeCells[bee].y))
                beeCells[bee].x--;
            position.x -= dx;
            beeDirections[bee] = LEFT;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovetrail; direction == BM_LEFT");
            break;
        case UP:
            if (beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y - 1))
                beeCells[bee].y--;
            position.y -= dx;
            beeDirections[bee] = UP;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovetrail; direction == BM_UP");
            break;
        }
    }
    return position;
}

static int beemaze_GetTrailDirection(int x, int y)
{
    int count = MIN(level, MAX_TRAIL);
    int i;
    int found = -1;
    int next;

    for (i = trailIndex - 1; i > -1; i--) {
        if (trail[i].x == x && trail[i].y == y) {
            found = i;
            break;
        }
    }
    if (found == -1) {
        count--;
        for (i = count; i >= trailIndex; i--) {
            if (trail[i].x == x && trail[i].y == y) {
                found = i;
                break;
            }
        }
        if (found == -1)
            return NONE;
    }
    next = found == (level < MAX_TRAIL ? level - 1 : MAX_TRAIL - 1) ? 0 : found + 1;
    DEBUG_Log("BEEMAZE::bm_beeontrail; bees going to step %i", next);
    if (trail[next].x > x)
        return RIGHT;
    if (trail[next].x < x)
        return LEFT;
    if (trail[next].y > y)
        return DOWN;
    if (trail[next].y < y)
        return UP;
    return NONE;
}

static Point beemaze_MoveBeeAngry(int bee, int step)
{
    Point position = beePositions[bee];
    int dx = abs(position.x - beeCells[bee].x * CELL_SIZE);
    int dy = abs(position.y - beeCells[bee].y * CELL_SIZE);

    beemaze_LowerStep(dx, dy, &step);
    if ((dx < step) ^ (dy < step)) {
        switch (beeDirections[bee]) {
        case RIGHT:
            position.x += step;
            break;
        case DOWN:
            position.y += step;
            break;
        case LEFT:
            position.x -= step;
            break;
        case UP:
            position.y -= step;
            break;
        }
    } else {
        position.x = beeCells[bee].x * CELL_SIZE;
        position.y = beeCells[bee].y * CELL_SIZE;
        if (dx)
            dx = step - dx;
        else if (dy)
            dx = step - dy;
        else
            dx = step;
        switch (beemaze_FindPlayer(bee)) {
        case RIGHT:
            beeCells[bee].x++;
            position.x += dx;
            beeDirections[bee] = RIGHT;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovepissed, bee_nextcell = ILLEGAL, BM_RIGHT");
            break;
        case DOWN:
            beeCells[bee].y++;
            position.y += dx;
            beeDirections[bee] = DOWN;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovepissed, bee_nextcell = ILLEGAL, BM_DOWN");
            break;
        case LEFT:
            beeCells[bee].x--;
            position.x -= dx;
            beeDirections[bee] = LEFT;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovepissed, bee_nextcell = ILLEGAL, BM_LEFT");
            break;
        case UP:
            beeCells[bee].y--;
            position.y -= dx;
            beeDirections[bee] = UP;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemovepissed, bee_nextcell = ILLEGAL, BM_UP");
            break;
        }
    }
    return position;
}

static int beemaze_FindPlayer(int bee)
{
    int distances[BEEMAZE_WIDTH][BEEMAZE_HEIGHT];
    int distance = 0;
    int x;
    int y;
    int first = 1;

    memset(distances, -1, sizeof(distances));
    for (;;) {
        distance++;
        for (x = 0; x < BEEMAZE_WIDTH; x++) {
            for (y = 0; y < BEEMAZE_HEIGHT; y++) {
                if (first) {
                    first = 0;
                    x = player.x / CELL_SIZE;
                    y = player.y / CELL_SIZE;
                    distances[x][y] = distance - 1;
                }
                if (distances[x][y] == distance - 1) {
                    if (beemaze_IsBeeCell(x + 1, y)) {
                        if (x + 1 == beeCells[bee].x && y == beeCells[bee].y)
                            return LEFT;
                        if (distances[x + 1][y] == -1)
                            distances[x + 1][y] = distance;
                    }
                    if (beemaze_IsBeeCell(x, y + 1)) {
                        if (x == beeCells[bee].x && y + 1 == beeCells[bee].y)
                            return UP;
                        if (distances[x][y + 1] == -1)
                            distances[x][y + 1] = distance;
                    }
                    if (beemaze_IsBeeCell(x - 1, y)) {
                        if (x - 1 == beeCells[bee].x && y == beeCells[bee].y)
                            return RIGHT;
                        if (distances[x - 1][y] == -1)
                            distances[x - 1][y] = distance;
                    }
                    if (beemaze_IsBeeCell(x, y - 1)) {
                        if (x == beeCells[bee].x && y - 1 == beeCells[bee].y)
                            return DOWN;
                        if (distances[x][y - 1] == -1)
                            distances[x][y - 1] = distance;
                    }
                }
            }
        }
    }
}

static Point beemaze_MoveBeeRandom(int bee, int step)
{
    char name[32];
    Point position;
    int dx;
    int dy;

    switch (beeDirections[bee]) {
    case RIGHT:
        sprintf(name, "BM_RIGHT");
        break;
    case DOWN:
        sprintf(name, "BM_DOWN");
        break;
    case LEFT:
        sprintf(name, "BM_LEFT");
        break;
    case UP:
        sprintf(name, "BM_UP");
        break;
    }
    position = beePositions[bee];
    dx = abs(position.x - beeCells[bee].x * CELL_SIZE);
    dy = abs(position.y - beeCells[bee].y * CELL_SIZE);
    beemaze_LowerStep(dx, dy, &step);
    if ((dx < step) ^ (dy < step)) {
        switch (beeDirections[bee]) {
        case RIGHT:
            position.x += step;
            break;
        case DOWN:
            position.y += step;
            break;
        case LEFT:
            position.x -= step;
            break;
        case UP:
            position.y -= step;
            break;
        }
    } else {
        position.x = beeCells[bee].x * CELL_SIZE;
        position.y = beeCells[bee].y * CELL_SIZE;
        if (dx)
            dx = step - dx;
        else if (dy)
            dx = step - dy;
        else
            dx = step;
        switch (beemaze_ChooseDirection(bee)) {
        case RIGHT:
            beeCells[bee].x++;
            position.x += dx;
            beeDirections[bee] = RIGHT;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemoverandom, bee_nextcell = ILLEGAL, %s > BM_RIGHT", name);
            break;
        case DOWN:
            beeCells[bee].y++;
            position.y += dx;
            beeDirections[bee] = DOWN;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemoverandom, bee_nextcell = ILLEGAL, %s > BM_DOWN", name);
            break;
        case LEFT:
            beeCells[bee].x--;
            position.x -= dx;
            beeDirections[bee] = LEFT;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemoverandom, bee_nextcell = ILLEGAL, %s > BM_LEFT", name);
            break;
        case UP:
            beeCells[bee].y--;
            position.y -= dx;
            beeDirections[bee] = UP;
            if (!beemaze_IsBeeCell(beeCells[bee].x, beeCells[bee].y))
                DEBUG_Log("BEEMAZE::bm_beemoverandom, bee_nextcell = ILLEGAL, % > BM_UP", name);
            break;
        }
    }
    return position;
}

static int beemaze_ChooseDirection(int bee)
{
    int direction = beeDirections[bee];

    if (direction != NONE && direction != DOWN) {
        if (direction == RIGHT)
            return beemaze_ChooseAfterRight(bee);
        if (direction == LEFT)
            return beemaze_ChooseAfterLeft(bee);
        if (direction == UP)
            return beemaze_ChooseAfterUp(bee);
        return NONE;
    }
    return beemaze_ChooseAfterDown(bee);
}

static int beemaze_ChooseAfterDown(int bee)
{
    int x = beeCells[bee].x;
    int y = beeCells[bee].y;
    int exits = 0;
    int chance;

    if (beemaze_IsBeeCell(x, y + 1))
        exits |= 1;
    if (beemaze_IsBeeCell(x - 1, y))
        exits |= 2;
    if (beemaze_IsBeeCell(x + 1, y))
        exits |= 4;
    chance = rand() % 10;
    switch (exits) {
    case 0:
        return UP;
    case 1:
        return DOWN;
    case 2:
        return LEFT;
    case 3:
        return chance == 1 ? LEFT : DOWN;
    case 4:
        return RIGHT;
    case 5:
        return chance == 1 ? RIGHT : DOWN;
    case 6:
        return chance < 5 ? LEFT : RIGHT;
    case 7:
        if (chance == 1)
            return LEFT;
        return chance == 2 ? RIGHT : DOWN;
    }
    return -1;
}

static int beemaze_ChooseAfterRight(int bee)
{
    int x = beeCells[bee].x;
    int y = beeCells[bee].y;
    int exits = 0;
    int chance;

    if (beemaze_IsBeeCell(x + 1, y))
        exits |= 1;
    if (beemaze_IsBeeCell(x, y + 1))
        exits |= 2;
    if (beemaze_IsBeeCell(x, y - 1))
        exits |= 4;
    chance = rand() % 10;
    switch (exits) {
    case 0:
        return LEFT;
    case 1:
        return RIGHT;
    case 2:
        return DOWN;
    case 3:
        return chance == 1 ? DOWN : RIGHT;
    case 4:
        return LEFT;
    case 5:
        return chance == 1 ? UP : RIGHT;
    case 6:
        return chance < 5 ? DOWN : UP;
    case 7:
        if (chance == 1)
            return DOWN;
        return chance == 2 ? UP : RIGHT;
    }
    return -1;
}

static int beemaze_ChooseAfterUp(int bee)
{
    int x = beeCells[bee].x;
    int y = beeCells[bee].y;
    int exits = 0;
    int chance;

    if (beemaze_IsBeeCell(x, y - 1))
        exits |= 1;
    if (beemaze_IsBeeCell(x + 1, y))
        exits |= 2;
    if (beemaze_IsBeeCell(x - 1, y))
        exits |= 4;
    chance = rand() % 10;
    switch (exits) {
    case 0:
        return DOWN;
    case 1:
        return UP;
    case 2:
        return RIGHT;
    case 3:
        return chance == 1 ? RIGHT : UP;
    case 4:
        return LEFT;
    case 5:
        return chance == 1 ? LEFT : UP;
    case 6:
        return chance < 5 ? RIGHT : LEFT;
    case 7:
        if (chance == 1)
            return RIGHT;
        return chance == 2 ? LEFT : UP;
    }
    return -1;
}

static int beemaze_ChooseAfterLeft(int bee)
{
    int x = beeCells[bee].x;
    int y = beeCells[bee].y;
    int exits = 0;
    int chance;

    if (beemaze_IsBeeCell(x - 1, y))
        exits |= 1;
    if (beemaze_IsBeeCell(x, y - 1))
        exits |= 2;
    if (beemaze_IsBeeCell(x, y + 1))
        exits |= 4;
    chance = rand() % 10;
    switch (exits) {
    case 0:
        return RIGHT;
    case 1:
        return LEFT;
    case 2:
        return UP;
    case 3:
        return chance == 1 ? UP : LEFT;
    case 4:
        return DOWN;
    case 5:
        return chance == 1 ? DOWN : LEFT;
    case 6:
        return chance < 5 ? UP : DOWN;
    case 7:
        if (chance == 1)
            return UP;
        return chance == 2 ? DOWN : LEFT;
    }
    return -1;
}

static void beemaze_SmokeBees(void)
{
    int i;

    if (powerups & SMOKE) {
        for (i = 0; i < beeCount; i++) {
            if (abs(smokePosition.x - beePositions[i].x) < TOUCH_DISTANCE
                && abs(smokePosition.y - beePositions[i].y) < TOUCH_DISTANCE) {
                if (stunned[i] && stunTimers[i])
                    EVENT_RemoveTimer(stunTimers[i]);
                stunTimers[i] = EVENT_AddTimer(EVENT_GetTime() + EFFECT_TIME, 0, (intptr_t)&stunned[i]);
                stunned[i] = 1;
                if (SCENE_IsPlaying(&bees[i])) {
                    SCENE_RemoveAnim(&bees[i]);
                    DEBUG_Log("BEEMAZE::bm_smokebees, bees #%i stunned", i);
                }
                if (!SCENE_IsPlaying(&sleepingBees[i])) {
                    SCENE_AddAnim(&sleepingBees[i], beePositions[i].x + BEE_X, beePositions[i].y + BEE_Y, 202);
                    SCENE_StartAnim(&sleepingBees[i]);
                }
            }
        }
    }
}

static void beemaze_MoveSmoke(void)
{
    if (powerups & SMOKE) {
        if (direction == RIGHT) {
            smokePosition.x = player.x + CELL_SIZE;
            smokePosition.y = player.y;
        } else if (direction == DOWN) {
            smokePosition.x = player.x;
            smokePosition.y = player.y + CELL_SIZE;
        } else if (direction == LEFT) {
            smokePosition.x = player.x - CELL_SIZE;
            smokePosition.y = player.y;
        } else if (direction == UP) {
            smokePosition.x = player.x;
            smokePosition.y = player.y - CELL_SIZE;
        }
        if (SCENE_IsPlaying(&smokeAnim))
            SCENE_MoveAnim(&smokeAnim, smokePosition.x + BEE_X, smokePosition.y + BEE_Y);
    }
}

static void beemaze_MovePlayer(void)
{
    int now = EVENT_GetTime();
    int elapsed;
    int step;

    if (!moveLastTime) {
        moveLastTime = now;
        lastFrameTime = now;
        frame = 0;
        lastStep = 0;
    }
    elapsed = now - moveLastTime;
    if (elapsed > PLAYER_PAUSE) {
        moveLastTime = 0;
        return;
    }
    if (elapsed > BEE_INTERVAL) {
        if (powerups & MUSHROOM)
            step = (int)((elapsed * PLAYER_SPEED) * MUSHROOM_SPEEDUP) / 1000;
        else
            step = elapsed * PLAYER_SPEED / 1000;
        moveLastTime = now;
        player = beemaze_StepPlayer(player, step);
        if (wanted != lastWanted && wanted != NONE)
            lastWanted = wanted;
    }
    if (lastStep != animStep) {
        lastStep = animStep;
        if (powerups & MUSHROOM) {
            if (now - lastFrameTime > FAST_FRAME_TIME) {
                lastFrameTime = now;
                frame++;
                if ((powerups & SMOKE) && (powerups & HONEY))
                    DRAW_BltRect(playerAnim.surface, honeySmokeCycle, frame % SHEET_WIDTH * PLAYER_WIDTH,
                        direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
                else if (powerups & HONEY)
                    DRAW_BltRect(playerAnim.surface, honeyCycle, frame % SHEET_WIDTH * PLAYER_WIDTH,
                        direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
                else if (powerups & SMOKE)
                    DRAW_BltRect(playerAnim.surface, smokeCycle, frame % SHEET_WIDTH * PLAYER_WIDTH,
                        direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
                else
                    DRAW_BltRect(playerAnim.surface, walkCycle, frame % SHEET_WIDTH * PLAYER_WIDTH,
                        direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
            }
        } else if (now - lastFrameTime > FRAME_TIME) {
            lastFrameTime = now;
            frame++;
            if ((powerups & SMOKE) && (powerups & HONEY))
                DRAW_BltRect(playerAnim.surface, honeySmokeCycle, frame % SHEET_WIDTH * PLAYER_WIDTH,
                    direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
            else if (powerups & HONEY)
                DRAW_BltRect(playerAnim.surface, honeyCycle, frame % SHEET_WIDTH * PLAYER_WIDTH,
                    direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
            else if (powerups & SMOKE)
                DRAW_BltRect(playerAnim.surface, smokeCycle, frame % SHEET_WIDTH * PLAYER_WIDTH,
                    direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
            else
                DRAW_BltRect(playerAnim.surface, walkCycle, frame % SHEET_WIDTH * PLAYER_WIDTH,
                    direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
        }
    }
    SCENE_MoveAnim(&playerAnim, player.x + PLAYER_X, player.y + PLAYER_Y);
    playerCenter.x = playerAnim.x + playerAnim.width / 2;
    playerCenter.y = playerAnim.y + playerAnim.height / 2;
    beemaze_ClipPlayer();
}

static Point beemaze_StepPlayer(Point position, int step)
{
    int dx = target.x - position.x;
    int dy = target.y - position.y;
    int rest;
    int x;
    int y;

    if (powerups & MUSHROOM)
        animStep += 2;
    else
        animStep++;
    if ((abs(dx) < step) ^ (abs(dy) < step)) {
        if (!dx) {
            if (dy > 0)
                position.y += step;
            else
                position.y -= step;
            return position;
        }
        if (!dy) {
            if (dx > 0)
                position.x += step;
            else
                position.x -= step;
            return position;
        }
    } else {
        rest = step;
        if (!dy) {
            rest = step - abs(dx);
            position.x = target.x;
        }
        if (!dx) {
            rest = step - abs(dy);
            position.y = target.y;
        }
        x = target.x / CELL_SIZE;
        y = target.y / CELL_SIZE;
        beemaze_PickUp(x, y);
        switch (wanted) {
        case RIGHT:
            if (!beemaze_IsPlayerCell(x + 1, y)) {
                if (!beemaze_IsTunnel(x + 1, y, RIGHT)) {
                    wanted = NONE;
                    return position;
                }
                position.x -= WRAP_X;
                target.x -= WRAP_X;
            }
            target.x += CELL_SIZE;
            position.x += rest;
            beemaze_AddTrail(target.x / CELL_SIZE, target.y / CELL_SIZE);
            direction = RIGHT;
            return position;
        case DOWN:
            if (!beemaze_IsPlayerCell(x, y + 1)) {
                if (!beemaze_IsTunnel(x, y + 1, DOWN)) {
                    wanted = NONE;
                    return position;
                }
                position.y -= WRAP_Y;
                target.y -= WRAP_Y;
            }
            target.y += CELL_SIZE;
            position.y += rest;
            beemaze_AddTrail(target.x / CELL_SIZE, target.y / CELL_SIZE);
            direction = DOWN;
            return position;
        case LEFT:
            if (!beemaze_IsPlayerCell(x - 1, y)) {
                if (!beemaze_IsTunnel(x, y, LEFT)) {
                    wanted = NONE;
                    return position;
                }
                position.x += WRAP_X;
                target.x += WRAP_X;
            }
            target.x -= CELL_SIZE;
            position.x -= rest;
            beemaze_AddTrail(target.x / CELL_SIZE, target.y / CELL_SIZE);
            direction = LEFT;
            return position;
        case UP:
            if (!beemaze_IsPlayerCell(x, y - 1)) {
                if (!beemaze_IsTunnel(x, y, UP)) {
                    wanted = NONE;
                    return position;
                }
                position.y += WRAP_Y;
                target.y += WRAP_Y;
            }
            target.y -= CELL_SIZE;
            position.y -= rest;
            beemaze_AddTrail(target.x / CELL_SIZE, target.y / CELL_SIZE);
            direction = UP;
            return position;
        }
    }
    if (powerups & MUSHROOM)
        animStep -= 2;
    else
        animStep--;
    return position;
}

static int beemaze_IsTunnel(int x, int y, int direction)
{
    int maze = level % BEEMAZE_MAZE_COUNT;

    if (direction != DOWN && direction != UP) {
        if (direction == RIGHT || direction == LEFT) {
            if (x == 0) {
                if (BEEMAZE_mazes[maze][y][0] == CELL_TUNNEL)
                    return 1;
            } else if (x == BEEMAZE_WIDTH) {
                if (BEEMAZE_mazes[maze][y][BEEMAZE_WIDTH - 1] == CELL_TUNNEL)
                    return 1;
            }
        }
    } else {
        if (y == 0) {
            if (BEEMAZE_mazes[maze][0][x] == CELL_TUNNEL)
                return 1;
        } else if (y == BEEMAZE_HEIGHT) {
            if (BEEMAZE_mazes[maze][BEEMAZE_HEIGHT - 1][x] == CELL_TUNNEL)
                return 1;
        }
    }
    return 0;
}

static void beemaze_PickUp(int x, int y)
{
    int maze = level % BEEMAZE_MAZE_COUNT;

    if (BEEMAZE_mazes[maze][y][x] == CELL_ITEM || BEEMAZE_mazes[maze][y][x] == CELL_HONEY) {
        Anim *item = &items[y][x];

        if (SCENE_IsAdded(item)) {
            if (strcmp(item->name, "stick") == 0) {
                stickCount--;
                score += STICK_POINTS;
            }
            if (strcmp(item->name, "berries") == 0) {
                beemaze_PlaySound("berries", 1);
                berryCount--;
                score += BERRY_POINTS;
            }
            if (strcmp(item->name, "nut") == 0) {
                beemaze_PlaySound("nuts", 2);
                nutCount--;
                score += NUT_POINTS;
            }
            if (strcmp(item->name, "mush") == 0) {
                beemaze_PlaySound("mushroom", 1);
                if ((powerups & MUSHROOM) && mushroomTimer)
                    EVENT_RemoveTimer(mushroomTimer);
                mushroomCount--;
                powerups |= MUSHROOM;
                DEBUG_Log("BEEMAZE::pickups; powerups = %x added mushroom", powerups);
                mushroomTimer = EVENT_AddTimer(EVENT_GetTime() + EFFECT_TIME, 0, (intptr_t)&mushroomCount);
                score += MUSHROOM_POINTS;
            }
            if (strcmp(item->name, "gun") == 0) {
                beemaze_PlaySound("smoke", 1);
                if ((powerups & SMOKE) && smokeTimer)
                    EVENT_RemoveTimer(smokeTimer);
                if (powerups & FLASH) {
                    if (flashTimer)
                        EVENT_RemoveTimer(flashTimer);
                    powerups &= ~FLASH;
                    DEBUG_Log("BEEMAZE::pickups; powerups = %x removed smokeflash", powerups);
                }
                powerups |= SMOKE;
                DEBUG_Log("BEEMAZE::pickups; powerups = %x added smoke", powerups);
                if (!SCENE_IsAdded(&smokeAnim)) {
                    SCENE_AddAnim(&smokeAnim, player.x + PLAYER_X, player.y + PLAYER_Y, 202);
                    SCENE_StartAnim(&smokeAnim);
                }
                smokeTimer = EVENT_AddTimer(EVENT_GetTime() + EFFECT_TIME, 0, (intptr_t)&smokeAnim);
            }
            if (strcmp(item->name, "honey") == 0) {
                if (powerups & HONEY)
                    return;
                beemaze_PlaySound("honey", 1);
                honeyCount--;
                powerups |= HONEY;
                DEBUG_Log("BEEMAZE::pickups; powerups = %x added honey", powerups);
                SCENE_AddAnim(&arrowAnim, arrowPositions[level % BEEMAZE_MAZE_COUNT].x,
                    arrowPositions[level % BEEMAZE_MAZE_COUNT].y, 199);
                SCENE_StartAnim(&arrowAnim);
            }
            SCENE_RemoveAnim(item);
        }
    }
    if ((powerups & HONEY) && BEEMAZE_mazes[maze][y][x] == CELL_START) {
        powerups &= clearHoneyMask;
        DEBUG_Log("BEEMAZE::timer; powerups = %x removed honey", powerups);
        score += HONEY_POINTS;
        SCENE_RemoveAnim(&arrowAnim);
        SCENE_AddAnim(&pointsAnim, arrowPositions[level % BEEMAZE_MAZE_COUNT].x,
            arrowPositions[level % BEEMAZE_MAZE_COUNT].y, 199);
        SCENE_StartAnim(&pointsAnim);
    }
    if (shownScore != score) {
        beemaze_ShowScore();
        shownScore = score;
    }
}

static void beemaze_PlaySound(char *name, int count)
{
    sprintf(sound.name, "%s_%d", name, EVENT_Random(count) + 1);
    SCENE_PlayAnimClone(&sound);
}

static void beemaze_ShowScore(void)
{
    char text[16];

    sprintf(text, "%d", score);
    LABEL_Print(&scoreLabel, &smallFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void beemaze_AddTrail(int x, int y)
{
    int count;

    if (level > MAX_TRAIL)
        count = MAX_TRAIL;
    else if (level >= 1)
        count = level;
    else
        return;
    trail[trailIndex].x = x;
    trail[trailIndex].y = y;
    if (trailIndex == count - 1)
        trailIndex = 0;
    else
        trailIndex++;
}

static int beemaze_IsPlayerCell(int x, int y)
{
    if (x >= 0 && x <= BEEMAZE_WIDTH - 1 && y >= 0 && y <= BEEMAZE_HEIGHT - 1) {
        int cell = BEEMAZE_mazes[level % BEEMAZE_MAZE_COUNT][y][x];

        if (cell == CELL_TUNNEL)
            return 1;
        if (cell == CELL_START)
            return 1;
        if (cell == CELL_ITEM)
            return 1;
        return cell == CELL_HONEY;
    }
    return 0;
}

static void beemaze_ClipPlayer(void)
{
    SurfaceDesc desc;
    Rect rect;

    if (!DRAW_GetSurfaceDesc(playerAnim.surface, &desc))
        DEBUG_Warning("BEEMAZE:: DRAW_GetSurfaceDesc failed");
    if (playerAnim.x <= MAZE_LEFT) {
        if (!(MAZE_LEFT - playerAnim.x))
            return;
        rect.top = 0;
        rect.left = 0;
        rect.right = desc.width;
        if (MAZE_LEFT - playerAnim.x < desc.width)
            rect.right = MAZE_LEFT - playerAnim.x;
        rect.bottom = desc.height;
        WINDRAW_FillRect(playerAnim.surface, &rect, WINDRAW_GetCompatibleColor(playerAnim.surface, COLOR_KEY));
    }
    if (playerAnim.x + desc.width >= MAZE_RIGHT) {
        if (MAZE_RIGHT - playerAnim.x == desc.width)
            return;
        rect.top = 0;
        rect.left = MAZE_RIGHT - playerAnim.x;
        rect.right = desc.width;
        rect.bottom = desc.height;
        WINDRAW_FillRect(playerAnim.surface, &rect, WINDRAW_GetCompatibleColor(playerAnim.surface, COLOR_KEY));
    }
    if (playerAnim.y <= MAZE_TOP) {
        if (!(MAZE_TOP - playerAnim.y))
            return;
        rect.top = 0;
        rect.left = 0;
        rect.right = desc.width;
        rect.bottom = desc.height;
        if (MAZE_TOP - playerAnim.y < desc.height)
            rect.bottom = MAZE_TOP - playerAnim.y;
        WINDRAW_FillRect(playerAnim.surface, &rect, WINDRAW_GetCompatibleColor(playerAnim.surface, COLOR_KEY));
    }
    if (playerAnim.y + desc.height >= MAZE_BOTTOM) {
        if (MAZE_BOTTOM - playerAnim.y != desc.height) {
            rect.top = MAZE_BOTTOM - playerAnim.y;
            rect.left = 0;
            rect.right = desc.width;
            rect.bottom = desc.height;
            WINDRAW_FillRect(playerAnim.surface, &rect, WINDRAW_GetCompatibleColor(playerAnim.surface, COLOR_KEY));
        }
    }
}

static void beemaze_RestartLevel(void)
{
    int x;
    int y;
    int i;

    beemaze_RemoveFlowers();
    running = 0;
    wanted = NONE;
    for (x = 0; x < BEEMAZE_WIDTH; x++) {
        for (y = 0; y < BEEMAZE_HEIGHT; y++) {
            if (SCENE_IsAdded(&items[y][x]))
                SCENE_RemoveAnim(&items[y][x]);
        }
    }
    memset(items, 0, sizeof(items));
    if (SCENE_IsAdded(&smokeAnim))
        SCENE_RemoveAnim(&smokeAnim);
    for (i = 0; i < beeCount; i++) {
        if (SCENE_IsAdded(&bees[i]))
            SCENE_RemoveAnim(&bees[i]);
        if (SCENE_IsAdded(&sleepingBees[i]))
            SCENE_RemoveAnim(&sleepingBees[i]);
    }
    if (SCENE_IsAdded(&arrowAnim))
        SCENE_RemoveAnim(&arrowAnim);
    for (i = 0; i < MIN(level, MAX_TRAIL); i++) {
        if (SCENE_IsAdded(&trailAnims[i]))
            SCENE_RemoveAnim(&trailAnims[i]);
    }
    if (levelDone)
        level++;
    beemaze_StartLevel();
}

static void beemaze_RemoveFlowers(void)
{
    int i;
    int j;

    for (i = 0; i < BEEMAZE_MAZE_COUNT; i++) {
        Anim **list = flowers[i];

        for (j = 0; list[j]; j++) {
            Anim *anim = list[j];

            if (SCENE_IsAdded(anim))
                SCENE_RemoveAnim(anim);
        }
    }
}

static void beemaze_StartLevel(void)
{
    int count;
    int i;

    running = 0;
    EVENT_RemoveAllTimers();
    mushroomCount = 0;
    berryCount = 0;
    stickCount = 0;
    nutCount = 0;
    if (SCENE_IsAdded(&levelAnim))
        SCENE_RemoveAnim(&levelAnim);
    sprintf(levelAnim.name, "level%d", level % BEEMAZE_MAZE_COUNT + 1);
    SCENE_AddAnim(&levelAnim, -1, -1, 0);
    animStep = 0;
    direction = RIGHT;
    beemaze_PlaceGuns();
    beemaze_PlaceItems();
    beemaze_PlaceBees();
    powerups = 0;
    DEBUG_Log("BEEMAZE::startlevel; powerups = %x zero'd", powerups);
    EVENT_RemoveAllTimers();
    SCENE_AddAnim(&playerAnim, player.x + PLAYER_X, player.y + PLAYER_Y, 200);
    DRAW_BltRect(playerAnim.surface, walkCycle, (unsigned int)animStep % SHEET_WIDTH * PLAYER_WIDTH,
        direction * PLAYER_HEIGHT - PLAYER_HEIGHT, 0, 0, PLAYER_WIDTH, PLAYER_HEIGHT, 0);
    for (i = 0; i < LIFE_COUNT; i++) {
        if (SCENE_IsAdded(&lifeAnims[i]))
            SCENE_RemoveAnim(&lifeAnims[i]);
    }
    for (i = 0; i < lives; i++) {
        Anim *anim = &lifeAnims[i];

        strcpy(anim->name, "life");
        anim->animated = 0;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 0;
        anim->hotspot = HOTSPOT_NONE;
        SCENE_AddAnim(&lifeAnims[i], 78 + i * 36, 27, 150);
    }
    levelDone = 0;
    count = level;
    if (count > MAX_TRAIL)
        count = MAX_TRAIL;
    beemaze_FreeTrail();
    trailAnims = calloc(count, sizeof(Anim));
    trail = calloc(count, sizeof(Point));
    for (i = 0; i < count; i++) {
        trail[i].x = player.x / CELL_SIZE;
        trail[i].y = player.y / CELL_SIZE;
    }
    trailIndex = count - 1;
    for (i = 0; i < beeCount; i++)
        stunned[i] = 0;
    EVENT_AddTimer(EVENT_GetTime() + START_TIME, 0, (intptr_t)&running);
    beesReset = 1;
}

static void beemaze_PlaceBees(void)
{
    Point position;
    int i;
    int count;

    count = ANIMSEQ_Divide(level, BEEMAZE_MAZE_COUNT) + 2;
    if (count > MAX_BEES)
        count = MAX_BEES;
    beeCount = count;
    for (i = 0; i < beeCount; i++) {
        do {
            position.x = rand() % BEEMAZE_WIDTH * CELL_SIZE;
            position.y = rand() % BEEMAZE_HEIGHT * CELL_SIZE;
        } while (!beemaze_IsOpenArea(position) || !beemaze_IsFarFromPlayer(position));
        SCENE_AddAnim(&bees[i], position.x + BEE_X, position.y + BEE_Y, 201);
        SCENE_StartAnim(&bees[i]);
        beePositions[i] = position;
        beeCells[i].x = beePositions[i].x / CELL_SIZE;
        beeCells[i].y = beePositions[i].y / CELL_SIZE;
    }
}

static int beemaze_IsOpenArea(Point position)
{
    int maze = level % BEEMAZE_MAZE_COUNT;

    if (position.x >= 0 && position.y >= 0 && position.x <= 512 && position.y <= 704) {
        if (BEEMAZE_mazes[maze][(position.y + 8) / CELL_SIZE][(position.x + 8) / CELL_SIZE] != CELL_WALL
            && BEEMAZE_mazes[maze][(position.y + 8) / CELL_SIZE][(position.x + 24) / CELL_SIZE] != CELL_WALL
            && BEEMAZE_mazes[maze][(position.y + 24) / CELL_SIZE][(position.x + 8) / CELL_SIZE] != CELL_WALL
            && BEEMAZE_mazes[maze][(position.y + 24) / CELL_SIZE][(position.x + 24) / CELL_SIZE] != CELL_WALL
            && position.x + 8 >= 0 && position.x + 24 <= 704 && position.y + 8 >= 0 && position.y + 24 <= 512)
            return 1;
    }
    return 0;
}

static int beemaze_IsFarFromPlayer(Point position)
{
    int dx = position.x - player.x;
    int dy = position.y - player.y;

    if (dx <= -SAFE_DISTANCE || dx >= SAFE_DISTANCE || dy <= -SAFE_DISTANCE || dy >= SAFE_DISTANCE)
        return 1;
    return 0;
}

static void beemaze_PlaceGuns(void)
{
    int x;
    int y;
    int i;
    int count;

    count = level / BEEMAZE_MAZE_COUNT + 2;
    if (count > MAX_GUNS)
        count = MAX_GUNS;
    gunCount = count;
    for (i = 0; i < count; i++) {
        Anim *item;

        do {
            x = rand() % BEEMAZE_WIDTH;
            y = rand() % BEEMAZE_HEIGHT;
        } while (!beemaze_IsItemCell(x, y));
        item = &items[y][x];
        sprintf(item->name, "gun");
        item->animated = 0;
        item->visible = 1;
        item->transparent = 1;
        item->flags = 0;
        SCENE_AddAnim(item, x * CELL_SIZE + BEE_X, y * CELL_SIZE + BEE_Y, 101);
    }
}

static int beemaze_IsItemCell(int x, int y)
{
    return BEEMAZE_mazes[level % BEEMAZE_MAZE_COUNT][y][x] == CELL_ITEM;
}

static void beemaze_PlaceItems(void)
{
    int spots = 0;
    int maze = level % BEEMAZE_MAZE_COUNT;
    int x;
    int y;

    for (x = 0; x < BEEMAZE_WIDTH; x++) {
        for (y = 0; y < BEEMAZE_HEIGHT; y++) {
            if (BEEMAZE_mazes[maze][y][x] == CELL_ITEM && strcmp(items[y][x].name, "gun") != 0)
                beemaze_PlaceRandomItem(x, y);
            if (BEEMAZE_mazes[maze][y][x] == CELL_HONEY) {
                honeySpots[spots].x = x;
                honeySpots[spots].y = y;
                spots++;
            }
            if (BEEMAZE_mazes[maze][y][x] == CELL_START) {
                player.x = x * CELL_SIZE;
                player.y = y * CELL_SIZE;
                target = player;
            }
        }
    }
    beemaze_PlaceHoney();
    beemaze_StartFlowers();
}

static void beemaze_StartFlowers(void)
{
    Anim **list = flowers[level % BEEMAZE_MAZE_COUNT];
    int i;

    for (i = 0; list[i]; i++) {
        Anim *anim = list[i];

        if (anim->flags) {
            if (!SCENE_IsAdded(anim))
                SCENE_AddAnim(anim, -1, -1, 101);
            SCENE_StartAnim(anim);
        }
    }
    nextFlowerTime = EVENT_GetTime() + FLOWER_TIME;
}

static void beemaze_PlaceRandomItem(int x, int y)
{
    int choice = rand() % ITEM_KINDS;

    if (choice != ITEM_NONE) {
        Anim *item = &items[y][x];

        item->visible = 1;
        item->transparent = 1;
        item->animated = 0;
        item->flags = 0;
        switch (choice) {
        case ITEM_BERRIES:
            sprintf(item->name, "berries");
            SCENE_AddAnim(item, x * CELL_SIZE + BEE_X, y * CELL_SIZE + BEE_Y, 101);
            berryCount++;
            break;
        case ITEM_NUT:
            sprintf(item->name, "nut");
            SCENE_AddAnim(item, x * CELL_SIZE + BEE_X, y * CELL_SIZE + BEE_Y, 101);
            nutCount++;
            break;
        case ITEM_MUSHROOM:
            sprintf(item->name, "mush");
            SCENE_AddAnim(item, x * CELL_SIZE + BEE_X, y * CELL_SIZE + BEE_Y, 101);
            mushroomCount++;
            break;
        default:
            sprintf(item->name, "stick");
            SCENE_AddAnim(item, x * CELL_SIZE + BEE_X, y * CELL_SIZE + BEE_Y, 101);
            stickCount++;
            break;
        }
    }
}

static void beemaze_PlaceHoney(void)
{
    int i;

    honeyCount = level / BEEMAZE_MAZE_COUNT + 1;
    if (honeyCount > MAX_HONEY)
        honeyCount = MAX_HONEY;
    for (i = 0; i < honeyCount; i++) {
        Anim *item;
        int spot;

        do {
            spot = rand() % HONEY_SPOT_COUNT;
            item = &items[honeySpots[spot].y][honeySpots[spot].x];
        } while (strcmp(item->name, "honey") == 0);
        sprintf(item->name, "honey");
        item->animated = 0;
        item->visible = 1;
        item->transparent = 1;
        item->flags = 0;
        SCENE_AddAnim(item, honeySpots[spot].x * CELL_SIZE + BEE_X, honeySpots[spot].y * CELL_SIZE + BEE_Y, 101);
    }
}

static void beemaze_FreeTrail(void)
{
    if (trailAnims)
        free(trailAnims);
    if (trail)
        free(trail);
    trailAnims = NULL;
    trail = NULL;
}

static void beemaze_LoseLife(void)
{
    running = 0;
    SCENE_PlayAnimClone(&cry);
    lives--;
    SCENE_RemoveAnim(&lifeAnims[lives]);
    if (lives <= 0) {
        beemaze_GameOver();
    } else {
        EVENT_RemoveAllTimers();
        beemaze_RestartLevel();
    }
}

static void beemaze_GameOver(void)
{
    int x;
    int y;
    int i;

    GAME_SetInProgress(0);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("beemaze:GAMEOVER"), MSGDLG_OK);
    beemaze_RestartLevel();
    EVENT_RemoveAllTimers();
    running = 0;
    gameOver = 1;
    for (x = 0; x < BEEMAZE_WIDTH; x++) {
        for (y = 0; y < BEEMAZE_HEIGHT; y++) {
            if (SCENE_IsAdded(&items[y][x]))
                SCENE_RemoveAnim(&items[y][x]);
        }
    }
    for (i = 0; i < beeCount; i++) {
        if (SCENE_IsAdded(&bees[i]))
            SCENE_RemoveAnim(&bees[i]);
    }
    HISCORE_SubmitScore(NULL, score, (int *)limits, beemaze_ShowStart);
}

static void beemaze_ShowStart(int position)
{
    SCENE_AddAnim(&startIcon, -1, -1, 150);
}

static int beemaze_IsStung(void)
{
    int i;

    for (i = 0; i < beeCount; i++) {
        if (SCENE_IsPlaying(&bees[i]) && abs(player.x - beePositions[i].x) < TOUCH_DISTANCE
            && abs(player.y - beePositions[i].y) < TOUCH_DISTANCE)
            return 1;
    }
    return 0;
}

static void beemaze_Timer(int position, intptr_t data)
{
    int i;

    if (data == (intptr_t)&running)
        running = 1;
    else if (!running)
        return;
    if (data == (intptr_t)&flashCount) {
        flashCount++;
        if (SCENE_IsAdded(&smokeAnim)) {
            SCENE_RemoveAnim(&smokeAnim);
        } else {
            SCENE_AddAnim(&smokeAnim, smokePosition.x, smokePosition.y, 202);
            SCENE_StartAnim(&smokeAnim);
        }
        if (flashCount > FLASH_COUNT) {
            if (SCENE_IsAdded(&smokeAnim))
                SCENE_RemoveAnim(&smokeAnim);
            flashCount = 0;
            powerups &= ~(FLASH | SMOKE);
            DEBUG_Log("BEEMAZE::timer; powerups = %x removed smoke and smokeflash", powerups);
        } else {
            flashTimer = EVENT_AddTimer(EVENT_GetTime() + FLASH_TIME, 0, (intptr_t)&flashCount);
        }
    } else if (data == (intptr_t)&smokeAnim) {
        if (SCENE_IsAdded(&smokeAnim))
            SCENE_RemoveAnim(&smokeAnim);
        flashTimer = EVENT_AddTimer(EVENT_GetTime() + FLASH_TIME, 0, (intptr_t)&flashCount);
        powerups |= FLASH;
        flashCount = 0;
        DEBUG_Log("BEEMAZE::timer; powerups = %x added smokeflash", powerups);
    } else if (data == (intptr_t)&mushroomCount) {
        powerups &= ~MUSHROOM;
        DEBUG_Log("BEEMAZE::timer; powerups = %x removed mushroom", powerups);
    } else {
        for (i = 0; i < beeCount; i++) {
            if (data == (intptr_t)&stunned[i]) {
                if (SCENE_IsPlaying(&sleepingBees[i]))
                    SCENE_RemoveAnim(&sleepingBees[i]);
                SCENE_AddAnim(&bees[i], beePositions[i].x + BEE_X, beePositions[i].y + BEE_Y, 202);
                SCENE_StartAnim(&bees[i]);
                stunned[i] = 0;
            }
        }
    }
}

static void beemaze_MouseDown(int hotspot, int x, int y)
{
    if (hotspot == HOTSPOT_START) {
        beemaze_StartGame();
        SCENE_RemoveAnim(&startIcon);
    }
}

static void beemaze_StartGame(void)
{
    int playerLevel;

    GAME_SetInProgress(1);
    gameOver = 0;
    running = 1;
    lives = LIFE_COUNT;
    level = 0;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_GetPlayer(NULL, &playerLevel);
        lives = 1;
        level = playerLevel * TOURNAMENT_LEVELS;
    }
    beemaze_StartLevel();
    score = 0;
    beemaze_ShowScore();
}

static void beemaze_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    }
}

static void beemaze_AnimFinished(Anim *anim)
{
    if (anim == &pointsAnim)
        SCENE_RemoveAnim(&pointsAnim);
}

static void beemaze_Begin(intptr_t data)
{
    running = 0;
    animStep = 0;
    memset(items, 0, sizeof(items));
    clearHoneyMask = 0;
    walkCycle = SCENE_LoadSurface("walkcycle");
    honeyCycle = SCENE_LoadSurface("honeycycle");
    smokeCycle = SCENE_LoadSurface("smokecycle");
    honeySmokeCycle = SCENE_LoadSurface("honsmokecycle");
    playerAnim.surface = DRAW_CreateSurface(PLAYER_WIDTH, PLAYER_HEIGHT);
    beemaze_LoadFonts();
    LABEL_CreateText(&title, (Rect *)&titleRect, 151, &bigFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, 151);
    BUTTON_Init();
    BUTTON_Create(HOTSPOT_HELP, 2, 1, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 726, 2, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    MUSIC_Play("subgame4", 0);
    clearHoneyMask = ~HONEY;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        beemaze_StartGame();
    } else {
        SCENE_AddAnim(&startIcon, -1, -1, 150);
    }
    CHEAT_Add("SHROOMS", beemaze_CheatMushroom, NULL, 1);
    CHEAT_Add("VOJA", beemaze_CheatZoom, NULL, 1);
    CHEAT_Add("ALEX", beemaze_ZoomOut, NULL, 1);
}

static void beemaze_LoadFonts(void)
{
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&bigFont, "Amerigo BT_14_");
}

static void beemaze_CheatMushroom(void)
{
    powerups |= MUSHROOM;
}

static void beemaze_CheatZoom(void)
{
    WINDRAW_SetZoom(3, 2.5f, &playerCenter);
}

static void beemaze_ZoomOut(void)
{
    WINDRAW_SetZoom(0, 1.0f, NULL);
}

static void beemaze_End(void)
{
    beemaze_RemoveFlowers();
    SCENE_RemoveAllAnims();
    if (playerAnim.surface)
        WINDRAW_DestroySurface(playerAnim.surface);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&bigFont);
    LABEL_Destroy(&title);
    LABEL_Destroy(&scoreLabel);
    WINDRAW_DestroySurface(honeyCycle);
    WINDRAW_DestroySurface(walkCycle);
    WINDRAW_DestroySurface(smokeCycle);
    WINDRAW_DestroySurface(honeySmokeCycle);
    beemaze_FreeTrail();
    CHEAT_Remove("SHROOMS");
    CHEAT_Remove("VOJA");
    CHEAT_Remove("ALEX");
    beemaze_ZoomOut();
}

static void beemaze_HotspotEnter(int hotspot)
{
}
