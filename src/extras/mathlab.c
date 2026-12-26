#include "extras/mathlab.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/array.h"
#include "engine/bitfont.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/progress.h"
#include "menus/tournament.h"

#define TANK_COUNT 5
#define FILL_QUEUE_SIZE 10
#define BALL_COUNT 7
#define BALL_ANIMS 30
#define BALL_NUMBERS 20
#define NUMBER_COUNT 3
#define NUMBER_DIGITS 2
#define RESULT_DIGITS 4
#define DISPLAY_Z 15
#define DRAG_Z 112
#define BALL_RADIUS 20
#define BALL_SPACING 5
#define FEED_START_DELAY 36
#define FEED_END_DELAY 42
#define FEED_DELAY 30
#define BALL_SOUND_FRAME 5
#define STOP_FRAME 36
#define EXIT_FRAME 50
#define BALL_FRAME_TIME 66
#define TAP_FRAME_TIME 50
#define DIGIT_WIDTH 14
#define DIGIT_HEIGHT 17
#define DIGIT_TIME 4
#define FAN_VOLUME 0.4f
#define BALL_VOLUME 0.65f
#define SECOND 1000
#define DROP_PENALTY 2
#define OVERFLOW_PENALTY 10
#define TIMEOUT_PENALTY 20
#define FULL_TANK_BONUS 10
#define FLASH_TIME 300
#define FLASH_COUNT 10
#define GROUP_FIRST 1
#define GROUP_SECOND 2
#define THIRD_NUMBER_LEVEL 2
#define NO_HANDLE (TANK_COUNT + 1)

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_START,
    HOTSPOT_TANK = 20,
    HOTSPOT_NUMBER = 30,
    HOTSPOT_HANDLE = 50,
    HOTSPOT_PLUS1 = 100,
    HOTSPOT_MINUS1,
    HOTSPOT_MULTIPLY1,
    HOTSPOT_PLUS2,
    HOTSPOT_MINUS2,
    HOTSPOT_MULTIPLY2,
    HOTSPOT_OK = 140,
    HOTSPOT_BALL = 200
};

enum {
    STATE_IDLE,
    STATE_PLAYING,
    STATE_ENDING
};

enum {
    TAP_IDLE,
    TAP_MOVING,
    TAP_FILLING
};

enum {
    ADD,
    SUBTRACT,
    MULTIPLY
};

typedef struct {
    int targets[TANK_COUNT];
    int variation;
    int maxNumber;
    int multiplier;
    int seconds;
} Level;

typedef struct {
    int number;
    int active;
    int frame;
    int stop;
    int unused;
    int time;
    Anim *anim;
    int release;
    int sounds;
} Ball;

typedef struct {
    int active;
    int digits;
    Anim *labels;
    int value;
    int start;
    int target;
    int time;
} Counter;

typedef struct {
    int hotspot;
    int x;
    int y;
    int unused[2];
    Anim anim;
} Handle;

typedef struct {
    int tank;
    int amount;
} Fill;

static int mathlab_HandleEvent(Event *event);
static void mathlab_Begin(intptr_t data);
static void mathlab_StartGame(int difficulty);
static int mathlab_AddBall(void);
static Anim *mathlab_AcquireBallAnim(void);
static int mathlab_RejectNumber(int number);
static void mathlab_SortBalls(void);
static int mathlab_CompareBalls(const void *left, const void *right);
static void mathlab_PlaySound(char *name);
static void mathlab_SetCounter(Counter *counter, int value);
static void mathlab_StartLevel(int first);
static void mathlab_ReleaseBalls(void);
static void mathlab_PrintNumber(Anim *label, int value);
static void mathlab_PrintNumberInFont(Font *font, Anim *label, int value);
static void mathlab_ClearTank(int tank);
static void mathlab_UpdateTank(int tank);
static void mathlab_UpdateScore(void);
static void mathlab_ResetCalculation(void);
static void mathlab_Load(void);
static void mathlab_ClearBalls(void);
static void mathlab_InitBallAnims(void);
static void mathlab_InitCounter(Counter *counter, Anim *digits, int count, int value);
static void mathlab_UpdateCounter(Counter *counter);
static void mathlab_ResetTap(void);
static void mathlab_ClearTankLabels(void);
static void mathlab_End(void);
static void mathlab_Unload(void);
static void mathlab_AnimFinished(Anim *anim);
static void mathlab_ButtonClick(int hotspot, int x, int y);
static void mathlab_CheckLevel(void);
static void mathlab_Flush(void);
static void mathlab_MouseDown(int hotspot, int x, int y);
static Ball *mathlab_FindBall(int hotspot);
static void mathlab_RemoveBall(int hotspot);
static void mathlab_FreeBallAnim(Anim *anim);
static int mathlab_IsTankHandle(int hotspot);
static void mathlab_QueueFill(int tank, int amount);
static int mathlab_Calculate(void);
static void mathlab_UpdateResult(void);
static void mathlab_Drop(int hotspot, int x, int y, Anim *anim, int number);
static int mathlab_IsNumberSlot(int hotspot);
static void mathlab_Penalize(int seconds);
static void mathlab_Tick(void);
static void mathlab_UpdateBalls(void);
static void mathlab_PlayBallSound(void);
static void mathlab_PlayExitSound(void);
static void mathlab_UpdateTap(void);
static void mathlab_FlashOverflow(void);
static void mathlab_ScoreTanks(void);
static void mathlab_ScoreTank(int tank, int single);
static int mathlab_GameOver(void);
static void mathlab_Timer(int position, Anim *anim);
static void mathlab_MouseDrag(int hotspot, int x, int y);
static void mathlab_UpdateEffects(void);

static int releasing = 1;
static Level levels[] = {
    {{12, 16, 14, 11, 15}, 2, 4, 1, 80},
    {{17, 15, 16, 13, 18}, 3, 5, 1, 60},
    {{13, 16, 49, 21, 37}, 3, 6, 2, 60},
    {{21, 39, 22, 51, 22}, 5, 6, 2, 50},
    {{44, 60, 35, 79, 41}, 5, 8, 2, 50},
    {{48, 82, 62, 108, 38}, 10, 10, 3, 40},
    {{91, 91, 77, 109, 45}, 10, 12, 3, 40},
    {{97, 89, 112, 61, 146}, 10, 14, 3, 40},
    {{121, 58, 72, 99, 154}, 20, 16, 4, 30},
    {{155, 99, 87, 129, 71}, 20, 18, 4, 30},
    {{269, 201, 117, 87, 143}, 30, 20, 4, 30},
    {{258, 193, 283, 69, 111}, 30, 20, 4, 30},
    {{332, 129, 476, 259, 79}, 40, 20, 5, 20},
    {{387, 156, 112, 258, 236}, 40, 20, 5, 20},
    {{425, 109, 225, 128, 254}, 45, 20, 5, 20},
    {{565, 517, 345, 258, 323}, 50, 20, 5, 20},
    {{474, 494, 373, 392, 418}, 50, 20, 5, 10},
    {{634, 667, 386, 599, 376}, 60, 20, 6, 10},
    {{416, 763, 456, 632, 445}, 70, 20, 6, 10},
    {{683, 1067, 456, 777, 189}, 80, 20, 6, 5},
    {{776, 1229, 245, 1059, 579}, 90, 20, 6, 5},
    {{1156, 1629, 676, 1201, 434}, 100, 20, 6, 5},
    {{1320, 2129, 479, 1559, 1257}, 100, 20, 6, 5},
};

static Handle handles[TANK_COUNT] = {{HOTSPOT_HANDLE, 100, 30}, {HOTSPOT_HANDLE + 1, 200, 30},
    {HOTSPOT_HANDLE + 2, 300, 30}, {HOTSPOT_HANDLE + 3, 400, 30}, {HOTSPOT_HANDLE + 4, 500, 30}};
static float bonusFactors[TANK_COUNT + 1] = {1.0f, 1.0f, 1.2f, 1.5f, 2.0f, 3.0f};
static Anim soundAnim = {" ", 1};
static int thirdDisabled = 1;
static Anim draggedBall = {"ball_0", 0, 0, 1};
static Anim labels = {"labels", 0, 0, 1, 0, 0, 161, 445};
static Anim disable = {"disable2", 0, 0, 1, 0, 0, 389, 170};
static Anim start = {"start", 0, 0, 1, 0, HOTSPOT_START, 307, 37};
static Anim fan = {"fan", 1, 1, 1, 1, 0, 60, 355};
static Anim fanSound = {"new fan long1", 1, 0, 1, 1};
static Anim fanFade = {"fan fade LONG", 1};
static Anim pump = {"new_pump", 1, 1, 1, 0, 0, 714, 461};
static Anim opener = {"ballopener", 1, 1, 1, 0, 0, 182, 24};
static Anim closer = {"ballcloser", 1, 1, 1, 0, 0, 182, 24};
static Anim ballTemplate = {"", 1, 1, 1, 0, 0, 166, 55};
static Anim light = {"lightbulb", 1, 1, 1, 0, 0, 532, 3};
static Anim dumpBall = {"dumpball", 1, 1, 1, 0, 0, 150, 126};
static Anim flush = {"flush", 1, 1, 1, 0, 0, 390, 517};
static Anim overflow = {"overflow", 1, 1, 1, 0, 0, 185, 520};
static Anim feed = {"balls", 1, 1, 1, 0, 0, 0, 128};
static Anim feedStart = {"startballs", 1, 1, 1, 0, 0, 0, 127};
static Anim feedEnd = {"endballs", 1, 1, 1, 0, 0, 0, 127};
static Anim newBall = {"newball", 1, 1, 1, 0, 0, 42, 87};
static Anim feedSound = {"balls1", 1, 0, 1, 1};
static Anim feedEndSound = {"endball1", 1, 0, 1};
static int tapFrames[TANK_COUNT] = {20, 15, 11, 7, 0};
static Anim tap = {"tap", 1, 1, 1, 0, 0, 188, 345};
static Anim water[TANK_COUNT] = {{"water5", 1, 1, 1, 0, 0, 191, 408}, {"water4", 1, 1, 1, 0, 0, 269, 445},
    {"water3", 1, 1, 1, 0, 0, 359, 453}, {"water2", 1, 1, 1, 0, 0, 452, 441}, {"water1", 1, 1, 1, 0, 0, 528, 409}};

Scene MATHLAB_scene = {SCENE_SUBGAME, "mathlab", "sceneindex", "mathlab:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, mathlab_HandleEvent, 0};

static const float fillFactors[] = {1.0f, 1.5f, 1.25f, 1.0f};
static const int scoreLimits[HISCORE_LEVELS] = {2500, 5000, 15000, 30000};
static const Rect scoreRect = {698, 212, 765, 229};
static const Rect bonusRect = {699, 207, 768, 229};
static const Rect levelRect = {723, 189, 746, 204};
static const Rect amountRects[TANK_COUNT] = {
    {160, 448, 208, 466}, {240, 481, 289, 504}, {328, 491, 381, 513}, {460, 486, 511, 506}, {545, 438, 590, 458}};
static const Rect targetRects[TANK_COUNT] = {
    {161, 479, 208, 497}, {239, 517, 290, 539}, {328, 526, 381, 547}, {458, 516, 510, 537}, {543, 469, 588, 488}};
static const Rect timeRect = {318, 33, 407, 65};
static const int numberX[NUMBER_COUNT][NUMBER_DIGITS] = {{212, 240}, {338, 365}, {486, 512}};
static const int resultX[RESULT_DIGITS] = {323, 349, 375, 403};

static int fills[TANK_COUNT];
static int pendingBalls;
static int initialDeadline;
static Progress *tankBars[TANK_COUNT];
static int penalties;
static int releaseNumber;
static int displayedScore;
static int levelPoints;
static Anim bonusLabel;
static int bonusTime;
static Anim ballAnims[BALL_ANIMS];
static Anim numberAnims[BALL_NUMBERS];
static int tapState;
static Font green;
static Font yellow;
static Font black;
static Font largeRed;
static int numbers[NUMBER_COUNT];
static Anim levelLabel;
static int state;
static Progress *levelBar;
static Anim resultLabels[RESULT_DIGITS];
static int score;
static int draggedHandle;
static int inUse[BALL_ANIMS];
static int amounts[TANK_COUNT];
static Font red;
static Counter result;
static int targets[TANK_COUNT];
static int goal;
static Anim timeLabel;
static Anim amountLabels[TANK_COUNT];
static int deadline;
static int levelTime;
static Anim numberLabels[NUMBER_COUNT][NUMBER_DIGITS];
static Anim targetLabels[TANK_COUNT];
static int queueSize;
static int tapStart;
static int tapFrame;
static Fill queue[FILL_QUEUE_SIZE];
static int bonus;
static int operators[NUMBER_COUNT - 1];
static int overflowAmounts[TANK_COUNT];
static int overflowTimes[TANK_COUNT];
static Counter counters[NUMBER_COUNT];
static int tapTime;
static int level;
static Anim scoreLabel;
static int flushing;
static Ball balls[BALL_COUNT];

static int mathlab_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        mathlab_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        mathlab_End();
        break;
    case EVENT_TICK:
        mathlab_Tick();
        break;
    case EVENT_MOUSE_DOWN:
        mathlab_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        mathlab_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DROP:
        mathlab_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, (int)event->dragData);
        break;
    case EVENT_MOUSE_DRAG:
        mathlab_MouseDrag(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        mathlab_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        mathlab_Timer(event->position, (Anim *)event->data);
        break;
    }
    return 0;
}

static void mathlab_Begin(intptr_t data)
{
    int difficulty;

    MUSIC_Play("subgame20", 0);
    state = STATE_IDLE;
    score = 0;
    mathlab_Load();
    releaseNumber = 1;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        TOURNAMENT_GetPlayer(NULL, &difficulty);
        mathlab_StartGame(difficulty);
    }
}

static void mathlab_StartGame(int difficulty)
{
    int i;

    penalties = 0;
    draggedHandle = NO_HANDLE;
    score = 0;
    displayedScore = 0;
    level = difficulty;
    initialDeadline = EVENT_GetTime();
    thirdDisabled = 1;
    switch (difficulty) {
    case 0:
        initialDeadline += 100 * SECOND;
        break;
    case 1:
        initialDeadline += 60 * SECOND;
        break;
    case 2:
        initialDeadline += 30 * SECOND;
        break;
    }
    deadline = initialDeadline;
    mathlab_StartLevel(1);
    if (thirdDisabled == !SCENE_IsAdded(&disable))
        SCENE_AddAnim(&disable, -1, -1, 1);
    mathlab_UpdateScore();
    mathlab_SetCounter(&result, 0);
    mathlab_ResetCalculation();
    GAME_SetInProgress(1);
    mathlab_ResetCalculation();
    state = STATE_PLAYING;
    levelTime = EVENT_GetTime();
    BUTTON_Create(HOTSPOT_OK, 639, 507, NULL, "ok_button", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(GROUP_FIRST, HOTSPOT_PLUS1, 292, 191, NULL, "plus_1", NULL, NULL, NULL, NULL,
        BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(GROUP_FIRST, HOTSPOT_MINUS1, 292, 215, NULL, "minus_1", NULL, NULL, NULL, NULL,
        BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(GROUP_FIRST, HOTSPOT_MULTIPLY1, 292, 238, NULL, "multiply_1", NULL, NULL, NULL, NULL,
        BUTTON_TRANSPARENT);
    BUTTON_SetGroupState(GROUP_FIRST, BUTTON_NORMAL);
    BUTTON_SetState(HOTSPOT_PLUS1, BUTTON_PRESSED);
    for (i = 0; i < BALL_COUNT; i++)
        balls[i].active = 0;
    for (i = 0; i < BALL_COUNT; i++)
        mathlab_AddBall();
}

static int mathlab_AddBall(void)
{
    int stop = STOP_FRAME;
    int i, ending, starting, feeding, frame, number;

    for (i = 0; i < BALL_COUNT; i++) {
        if (!balls[i].active)
            break;
    }
    if (i == BALL_COUNT)
        return 0;
    ending = SCENE_IsAdded(&feedEnd);
    starting = SCENE_IsPlaying(&feedStart);
    feeding = SCENE_IsAdded(&feed);
    SCENE_IsAdded(&newBall);
    if (!starting && !ending && !feeding) {
        SCENE_PlayAnim(&feedStart);
        SCENE_StartAnim(&fan);
        SCENE_PlayAnim(&fanFade);
        PLAYER_SetVolume(fanFade.player, MUSIC_GetSoundVolume() * FAN_VOLUME, 0);
        SCENE_PlayAnim(&feedSound);
    }
    if (feeding && !SCENE_IsAdded(&newBall)) {
        SCENE_PlayAnim(&newBall);
        mathlab_PlaySound("newball1");
    } else {
        pendingBalls++;
    }
    frame = ending ? -FEED_END_DELAY : starting ? -FEED_START_DELAY : -FEED_DELAY;
    for (i = 0; i < BALL_COUNT; i++) {
        if (balls[i].active) {
            if (balls[i].frame - BALL_SPACING < stop)
                stop = balls[i].frame - BALL_SPACING;
            if (balls[i].frame - BALL_SPACING < frame)
                frame = balls[i].frame - BALL_SPACING;
        }
    }
    for (i = 0; i < BALL_COUNT; i++) {
        if (!balls[i].active) {
            do {
                number = EVENT_Random(levels[level].maxNumber) + 1;
            } while (mathlab_RejectNumber(number));
            balls[i].number = number;
            balls[i].time = EVENT_GetTime();
            balls[i].active = 1;
            balls[i].frame = frame;
            balls[i].stop = stop;
            balls[i].anim = mathlab_AcquireBallAnim();
            sprintf(balls[i].anim->name, "ball%02d", number);
            SCENE_AddAnim(balls[i].anim, -1, -1, -1);
            if (stop >= 0) {
                PLAYER_ShowFrame(balls[i].anim->player, 0);
                SCENE_InvalidateAnim(balls[i].anim, NULL);
            }
            balls[i].release = 0;
            balls[i].sounds = 0;
            break;
        }
    }
    mathlab_SortBalls();
    return 1;
}

static Anim *mathlab_AcquireBallAnim(void)
{
    int i;

    for (i = 0; i < BALL_ANIMS; i++) {
        if (!inUse[i]) {
            inUse[i] = 1;
            return &ballAnims[i];
        }
    }
    return NULL;
}

static int mathlab_RejectNumber(int number)
{
    int i;
    int matches = 0;

    if (levels[level].maxNumber > 10) {
        int large = 0;

        for (i = 0; i < BALL_COUNT; i++)
            if (balls[i].active && balls[i].number >= 10)
                large++;
        if (large > 3 && number > 10)
            return 1;
    }
    for (i = 0; i < BALL_COUNT; i++)
        if (balls[i].active && balls[i].number == number)
            matches++;
    return matches > 2;
}

static void mathlab_SortBalls(void)
{
    qsort(balls, LENGTH(balls), sizeof(Ball), mathlab_CompareBalls);
}

static int mathlab_CompareBalls(const void *left, const void *right)
{
    const Ball *a = left;
    const Ball *b = right;

    if (!a->active && !b->active)
        return 0;
    if (!a->active && b->active)
        return 1;
    if (a->active && !b->active)
        return -1;
    if (a->frame < b->frame)
        return 1;
    if (a->frame > b->frame)
        return -1;
    return 0;
}

static void mathlab_PlaySound(char *name)
{
    strcpy(soundAnim.name, name);
    SCENE_PlayAnimClone(&soundAnim);
}

static void mathlab_SetCounter(Counter *counter, int value)
{
    counter->start = counter->value;
    counter->target = value;
    counter->active = 1;
    counter->time = EVENT_GetTime();
}

static void mathlab_StartLevel(int first)
{
    int i;

    if (!first) {
        level++;
        if (level >= LENGTH(levels))
            level = LENGTH(levels) - 1;
        mathlab_ReleaseBalls();
        if (!SCENE_IsAdded(&light)) {
            SCENE_PlayAnim(&light);
            mathlab_PlaySound("light_bulb");
        }
    } else {
        releasing = 0;
    }
    if (level >= THIRD_NUMBER_LEVEL && thirdDisabled) {
        BUTTON_CreateRadio(GROUP_SECOND, HOTSPOT_PLUS2, 417, 192, NULL, "plus_2", NULL, NULL, NULL, NULL,
            BUTTON_TRANSPARENT);
        BUTTON_CreateRadio(GROUP_SECOND, HOTSPOT_MINUS2, 416, 215, NULL, "minus_2", NULL, NULL, NULL, NULL,
            BUTTON_TRANSPARENT);
        BUTTON_CreateRadio(GROUP_SECOND, HOTSPOT_MULTIPLY2, 415, 238, NULL, "multiply_2", NULL, NULL, NULL, NULL,
            BUTTON_TRANSPARENT);
        BUTTON_SetGroupState(GROUP_SECOND, BUTTON_NORMAL);
        BUTTON_SetState(HOTSPOT_PLUS2, BUTTON_PRESSED);
        mathlab_PlaySound("3 shows up");
        if (SCENE_IsAdded(&disable))
            SCENE_RemoveAnim(&disable);
        thirdDisabled = 0;
    }
    pendingBalls = 0;
    flushing = 0;
    deadline += levels[level].seconds * SECOND;
    PROGRESS_SetValue(levelBar, 0);
    mathlab_PrintNumber(&levelLabel, level + 1);
    for (i = 0; i < TANK_COUNT; i++) {
        targets[i] = EVENT_Random(levels[level].variation) + levels[level].targets[i];
        mathlab_ClearTank(i);
    }
    goal = 0;
    levelPoints = 0;
    for (i = 0; i < TANK_COUNT; i++)
        goal += levels[level].targets[i] * levels[level].multiplier;
    levelTime = EVENT_GetTime();
}

static void mathlab_ReleaseBalls(void)
{
    int i;

    if (!releasing) {
        releasing = 1;
        if (!SCENE_IsAdded(&opener))
            SCENE_AddAnim(&opener, -1, -1, 1);
        SCENE_StartAnim(&opener);
        mathlab_PlaySound("openerp");
        for (i = 0; i < BALL_COUNT; i++) {
            if (balls[i].active && balls[i].frame >= 0)
                balls[i].release = releaseNumber;
        }
        releaseNumber++;
    }
}

static void mathlab_PrintNumber(Anim *label, int value)
{
    mathlab_PrintNumberInFont(&red, label, value);
}

static void mathlab_PrintNumberInFont(Font *font, Anim *label, int value)
{
    char text[32];

    sprintf(text, "%d", value);
    LABEL_Print(label, font, text, ALIGN_RIGHT | ALIGN_MIDDLE);
}

static void mathlab_ClearTank(int tank)
{
    PROGRESS_SetValue(tankBars[tank], 0);
    amounts[tank] = 0;
    fills[tank] = 0;
    mathlab_UpdateTank(tank);
}

static void mathlab_UpdateTank(int tank)
{
    PROGRESS_SetValue(tankBars[tank], (float)amounts[tank] / targets[tank]);
    mathlab_PrintNumber(&targetLabels[tank], targets[tank]);
    if (amounts[tank] < targets[tank])
        mathlab_PrintNumberInFont(&yellow, &amountLabels[tank], amounts[tank]);
    else if (amounts[tank] == targets[tank])
        mathlab_PrintNumberInFont(&green, &amountLabels[tank], amounts[tank]);
    else
        mathlab_PrintNumberInFont(&largeRed, &amountLabels[tank], amounts[tank]);
}

static void mathlab_UpdateScore(void)
{
    displayedScore = score;
    mathlab_PrintNumber(&scoreLabel, score);
    PROGRESS_SetValue(levelBar, (float)levelPoints / goal);
}

static void mathlab_ResetCalculation(void)
{
    int i;

    operators[0] = ADD;
    operators[1] = ADD;
    for (i = 0; i < NUMBER_COUNT; i++) {
        numbers[i] = 0;
        mathlab_SetCounter(&counters[i], 0);
    }
    BUTTON_SetGroupState(GROUP_FIRST, BUTTON_NORMAL);
    BUTTON_SetState(HOTSPOT_PLUS1, BUTTON_PRESSED);
    BUTTON_SetGroupState(GROUP_SECOND, BUTTON_NORMAL);
    BUTTON_SetState(HOTSPOT_PLUS2, BUTTON_PRESSED);
    mathlab_UpdateResult();
    if (state == STATE_PLAYING)
        mathlab_PlaySound("click2");
}

static void mathlab_Load(void)
{
    int i, j;
    Rect rect;

    BITFONT_Load(&red, "Amerigo BT_14_red");
    BITFONT_Load(&largeRed, "Amerigo BT_16_red");
    BITFONT_Load(&black, "Amerigo BT_16_black");
    BITFONT_Load(&yellow, "Amerigo BT_14_yellow");
    BITFONT_Load(&green, "Amerigo BT_14_green");
    mathlab_InitBallAnims();
    mathlab_ClearBalls();
    for (i = 1; i <= BALL_NUMBERS; i++) {
        numberAnims[i - 1] = ballTemplate;
        sprintf(numberAnims[i - 1].name, "ball%02d", i);
    }
    levelBar = PROGRESS_Create(673, 108, DISPLAY_Z, "tank_fluidindicator", 0, PROGRESS_VERTICAL);
    tankBars[0] = PROGRESS_Create(217, 448, DISPLAY_Z, "fluid_0", 0, PROGRESS_VERTICAL);
    tankBars[1] = PROGRESS_Create(301, 475, DISPLAY_Z, "fluid_1", 0, PROGRESS_VERTICAL);
    tankBars[2] = PROGRESS_Create(394, 486, DISPLAY_Z, "fluid_2", 0, PROGRESS_VERTICAL);
    tankBars[3] = PROGRESS_Create(440, 481, DISPLAY_Z, "fluid_3", 0, PROGRESS_VERTICAL);
    tankBars[4] = PROGRESS_Create(529, 436, DISPLAY_Z, "fluid_4", 0, PROGRESS_VERTICAL);
    BUTTON_Init();
    BUTTON_SetFont(&red);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    if (!TOURNAMENT_IsActive())
        SCENE_AddAnim(&start, -1, -1, 1);
    SCENE_AddAnim(&labels, -1, -1, 1);
    SCENE_AddAnim(&opener, -1, -1, 1);
    SCENE_AddAnim(&tap, -1, -1, 1);
    mathlab_ResetTap();
    SCENE_AddAnim(&fan, -1, -1, 1);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, DISPLAY_Z);
    LABEL_CreateInRect(&levelLabel, (Rect *)&levelRect, DISPLAY_Z);
    LABEL_CreateInRect(&bonusLabel, (Rect *)&bonusRect, DISPLAY_Z);
    LABEL_CreateInRect(&timeLabel, (Rect *)&timeRect, DISPLAY_Z);
    for (i = 0; i < TANK_COUNT; i++) {
        LABEL_CreateInRect(&targetLabels[i], (Rect *)&targetRects[i], DISPLAY_Z);
        LABEL_CreateInRect(&amountLabels[i], (Rect *)&amountRects[i], DISPLAY_Z);
    }
    for (i = 0; i < NUMBER_COUNT; i++) {
        for (j = 0; j < NUMBER_DIGITS; j++) {
            rect.left = numberX[i][j];
            rect.top = 215;
            rect.right = rect.left + DIGIT_WIDTH;
            rect.bottom = rect.top + DIGIT_HEIGHT;
            LABEL_CreateInRect(&numberLabels[i][j], &rect, DISPLAY_Z);
        }
        mathlab_InitCounter(&counters[i], numberLabels[i], NUMBER_DIGITS, 0);
    }
    for (i = 0; i < RESULT_DIGITS; i++) {
        rect.left = resultX[i];
        rect.top = 321;
        rect.right = rect.left + DIGIT_WIDTH;
        rect.bottom = rect.top + DIGIT_HEIGHT;
        LABEL_CreateInRect(&resultLabels[i], &rect, DISPLAY_Z);
    }
    mathlab_InitCounter(&result, resultLabels, RESULT_DIGITS, 0);
    mathlab_ClearTankLabels();
    mathlab_ResetCalculation();
}

static void mathlab_ClearBalls(void)
{
    int i;

    for (i = 0; i < BALL_COUNT; i++)
        balls[i].active = 0;
}

static void mathlab_InitBallAnims(void)
{
    int i;

    for (i = 0; i < BALL_ANIMS; i++) {
        inUse[i] = 0;
        ballAnims[i] = ballTemplate;
        ballAnims[i].hotspot = HOTSPOT_BALL + i;
    }
}

static void mathlab_InitCounter(Counter *counter, Anim *digits, int count, int value)
{
    counter->value = value;
    counter->digits = count;
    counter->labels = digits;
    mathlab_SetCounter(counter, value);
    mathlab_UpdateCounter(counter);
}

static void mathlab_UpdateCounter(Counter *counter)
{
    int step, value, i;

    if (!counter->active)
        return;
    step = (EVENT_GetTime() - counter->time) / DIGIT_TIME;
    if (counter->target > counter->start) {
        counter->value = counter->start + step;
        if (counter->value > counter->target) {
            counter->value = counter->target;
            counter->active = 0;
        }
    } else {
        counter->value = counter->start - step;
        if (counter->value < counter->target) {
            counter->value = counter->target;
            counter->active = 0;
        }
    }
    value = abs(counter->value);
    for (i = counter->digits - 1; i >= 0; i--) {
        mathlab_PrintNumberInFont(counter->value < 0 ? &largeRed : &black, &counter->labels[i], value % 10);
        value /= 10;
    }
    if (counter->value < 0)
        LABEL_Print(&counter->labels[0], &largeRed, "-", ALIGN_RIGHT | ALIGN_MIDDLE);
}

static void mathlab_ResetTap(void)
{
    tapFrame = tapFrames[2];
    PLAYER_ShowFrame(tap.player, tapFrame);
    SCENE_InvalidateAnim(&tap, NULL);
    queueSize = 0;
    tapState = TAP_IDLE;
}

static void mathlab_ClearTankLabels(void)
{
    int i;

    for (i = 0; i < TANK_COUNT; i++) {
        LABEL_SetText(&targetLabels[i], &yellow, "");
        LABEL_SetText(&amountLabels[i], &yellow, "");
    }
}

static void mathlab_End(void)
{
    mathlab_Unload();
}

static void mathlab_Unload(void)
{
    int i, j;

    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&levelLabel);
    LABEL_Destroy(&bonusLabel);
    for (i = 0; i < NUMBER_COUNT; i++)
        for (j = 0; j < NUMBER_DIGITS; j++)
            LABEL_Destroy(&numberLabels[i][j]);
    for (i = 0; i < RESULT_DIGITS; i++)
        LABEL_Destroy(&resultLabels[i]);
    for (i = 0; i < TANK_COUNT; i++) {
        LABEL_Destroy(&targetLabels[i]);
        LABEL_Destroy(&amountLabels[i]);
    }
    DRAW_DestroyFont(&red);
    DRAW_DestroyFont(&largeRed);
    DRAW_DestroyFont(&black);
    DRAW_DestroyFont(&yellow);
    DRAW_DestroyFont(&green);
    PROGRESS_Destroy(levelBar);
    for (i = 0; i < TANK_COUNT; i++)
        PROGRESS_Destroy(tankBars[i]);
}

static void mathlab_AnimFinished(Anim *anim)
{
    int i;

    if (anim == &closer) {
        SCENE_RemoveAnim(&closer);
        if (SCENE_IsAdded(&opener))
            SCENE_RemoveAnim(&opener);
        SCENE_AddAnim(&opener, -1, -1, 1);
        return;
    }
    if (anim == &overflow) {
        SCENE_RemoveAnim(&overflow);
        return;
    }
    if (anim == &flush) {
        SCENE_RemoveAnim(&flush);
        return;
    }
    if (anim == &pump) {
        SCENE_RemoveAnim(&pump);
        return;
    }
    if (anim == &dumpBall) {
        SCENE_RemoveAnim(&dumpBall);
        return;
    }
    if (anim == &light) {
        SCENE_RemoveAnim(&light);
        return;
    }
    for (i = 0; i < TANK_COUNT; i++) {
        if (anim == &water[i]) {
            SCENE_RemoveAnim(anim);
            tapState = TAP_IDLE;
            return;
        }
    }
    if (anim == &feedStart) {
        SCENE_RemoveAnim(anim);
        SCENE_PlayAnim(&feed);
        if (pendingBalls && !SCENE_IsAdded(&newBall)) {
            SCENE_PlayAnim(&newBall);
            mathlab_PlaySound("newball1");
            pendingBalls--;
        }
    } else if (anim == &feed) {
        SCENE_RemoveAnim(&feed);
        if (SCENE_IsAdded(&feedSound))
            SCENE_RemoveAnim(&feedSound);
        if (!pendingBalls) {
            SCENE_PlayAnim(&feedEnd);
            SCENE_PlayAnim(&feedEndSound);
            PLAYER_SetVolume(feedEndSound.player, MUSIC_GetSoundVolume() * BALL_VOLUME, 0);
        } else {
            SCENE_PlayAnim(&feed);
            SCENE_PlayAnim(&feedSound);
        }
    } else if (anim == &feedEnd) {
        SCENE_RemoveAnim(anim);
        if (!pendingBalls) {
            if (SCENE_IsAdded(&fan)) {
                SCENE_StopAnim(&fan);
                if (SCENE_IsAdded(&fanSound))
                    SCENE_RemoveAnim(&fanSound);
                if (SCENE_IsAdded(&fanFade))
                    SCENE_RemoveAnim(&fanFade);
            }
        } else {
            SCENE_PlayAnim(&feedStart);
        }
    } else if (anim == &newBall) {
        SCENE_RemoveAnim(anim);
        if (pendingBalls) {
            SCENE_PlayAnim(&newBall);
            mathlab_PlaySound("newball1");
            pendingBalls--;
        }
    } else if (anim == &fanFade) {
        SCENE_RemoveAnim(&fanFade);
        SCENE_PlayAnim(&fanSound);
        PLAYER_SetVolume(fanSound.player, MUSIC_GetSoundVolume() * FAN_VOLUME, 0);
    } else if (anim == &feedEndSound) {
        SCENE_RemoveAnim(&feedEndSound);
    }
}

static void mathlab_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    }
    if (state == STATE_IDLE)
        return;
    if (state == STATE_PLAYING) {
        switch (hotspot) {
        case HOTSPOT_PLUS1:
            operators[0] = ADD;
            break;
        case HOTSPOT_MINUS1:
            operators[0] = SUBTRACT;
            break;
        case HOTSPOT_MULTIPLY1:
            operators[0] = MULTIPLY;
            break;
        case HOTSPOT_PLUS2:
            operators[1] = ADD;
            break;
        case HOTSPOT_MINUS2:
            operators[1] = SUBTRACT;
            break;
        case HOTSPOT_MULTIPLY2:
            operators[1] = MULTIPLY;
            break;
        case HOTSPOT_OK:
            mathlab_Flush();
            break;
        }
        mathlab_CheckLevel();
        if (hotspot >= HOTSPOT_PLUS1 && hotspot < HOTSPOT_MULTIPLY2 + 1) {
            mathlab_UpdateResult();
            mathlab_PlaySound("operator_click");
        }
    }
}

static void mathlab_CheckLevel(void)
{
    if (levelPoints >= goal)
        mathlab_StartLevel(0);
}

static void mathlab_Flush(void)
{
    int i;

    if (flushing)
        return;
    for (i = 0; i < TANK_COUNT; i++) {
        if (amounts[i])
            break;
    }
    if (i == TANK_COUNT)
        return;
    flushing = 1;
    mathlab_PlaySound("Flush in2P");
    if (!SCENE_IsPlaying(&pump))
        SCENE_PlayAnim(&pump);
    if (!SCENE_IsAdded(&flush))
        SCENE_PlayAnim(&flush);
}

static void mathlab_MouseDown(int hotspot, int x, int y)
{
    if (state == STATE_IDLE) {
        if (hotspot == HOTSPOT_START) {
            SCENE_RemoveAnim(&start);
            mathlab_StartGame(0);
        }
        return;
    }
    if (state == STATE_ENDING)
        return;
    if (hotspot >= HOTSPOT_BALL && hotspot < HOTSPOT_BALL + BALL_ANIMS) {
        Ball *ball = mathlab_FindBall(hotspot);

        if (ball && ball->frame <= STOP_FRAME) {
            EVENT_BeginDrag(&draggedBall, ball->number);
            if (!SCENE_IsAdded(&draggedBall)) {
                sprintf(draggedBall.name, "ball_%02d", ball->number);
                SCENE_AddAnim(&draggedBall, x - BALL_RADIUS, y - BALL_RADIUS, DRAG_Z);
            }
            mathlab_RemoveBall(hotspot);
            mathlab_AddBall();
        }
    } else if (mathlab_IsTankHandle(hotspot)) {
        Anim *anim;

        draggedHandle = hotspot - HOTSPOT_HANDLE;
        anim = &handles[draggedHandle].anim;
        EVENT_BeginDrag(anim, (intptr_t)&handles[draggedHandle]);
        SCENE_SetAnimZ(anim, DRAG_Z);
    } else if (hotspot >= HOTSPOT_TANK && hotspot < HOTSPOT_TANK + TANK_COUNT) {
        int tank = hotspot - HOTSPOT_TANK;
        int amount = mathlab_Calculate();
        int count = 0;
        int i;

        for (i = 0; i < NUMBER_COUNT; i++)
            if (numbers[i])
                count++;
        if (amount > 0 && count >= 2) {
            mathlab_QueueFill(tank, amount);
            mathlab_ResetCalculation();
        } else {
            mathlab_PlaySound("negative");
        }
    }
}

static Ball *mathlab_FindBall(int hotspot)
{
    int i;

    for (i = 0; i < BALL_COUNT; i++)
        if (balls[i].active && balls[i].anim->hotspot == hotspot)
            return &balls[i];
    return NULL;
}

static void mathlab_RemoveBall(int hotspot)
{
    int i;

    for (i = 0; i < BALL_COUNT; i++) {
        if (balls[i].active && balls[i].anim->hotspot == hotspot) {
            SCENE_RemoveAnim(balls[i].anim);
            mathlab_FreeBallAnim(balls[i].anim);
            balls[i].active = 0;
            mathlab_SortBalls();
            return;
        }
    }
}

static void mathlab_FreeBallAnim(Anim *anim)
{
    int i;

    for (i = 0; i < BALL_ANIMS; i++)
        if (&ballAnims[i] == anim)
            inUse[i] = 0;
}

static int mathlab_IsTankHandle(int hotspot)
{
    hotspot -= HOTSPOT_HANDLE;
    if (hotspot < 0 || hotspot >= LENGTH(handles))
        return 0;
    return 1;
}

static void mathlab_QueueFill(int tank, int amount)
{
    Fill fill;

    fill.tank = tank;
    fill.amount = amount;
    queueSize = ARRAY_Insert(queue, queueSize, sizeof(Fill), queueSize, &fill);
}

static int mathlab_Calculate(void)
{
    int value = numbers[0];
    int i;

    for (i = 0; i < NUMBER_COUNT - 1; i++) {
        switch (operators[i]) {
        case ADD:
            value += numbers[i + 1];
            break;
        case SUBTRACT:
            value -= numbers[i + 1];
            break;
        case MULTIPLY:
            value *= numbers[i + 1];
            break;
        }
    }
    return value;
}

static void mathlab_UpdateResult(void)
{
    mathlab_SetCounter(&result, mathlab_Calculate());
}

static void mathlab_Drop(int hotspot, int x, int y, Anim *anim, int number)
{
    if (anim == &draggedBall) {
        SCENE_RemoveAnim(anim);
        if (state == STATE_PLAYING) {
            if (mathlab_IsNumberSlot(hotspot)) {
                int index = hotspot - HOTSPOT_NUMBER;

                if (!thirdDisabled || index < NUMBER_COUNT - 1) {
                    mathlab_PlaySound("click2");
                    numbers[index] = number;
                    mathlab_SetCounter(&counters[index], number);
                    mathlab_UpdateResult();
                }
            } else {
                mathlab_Penalize(DROP_PENALTY);
                if (!SCENE_IsAdded(&dumpBall))
                    SCENE_PlayAnim(&dumpBall);
            }
        }
    }
}

static int mathlab_IsNumberSlot(int hotspot)
{
    hotspot -= HOTSPOT_NUMBER;
    if (hotspot < 0 || hotspot >= NUMBER_COUNT)
        return 0;
    return 1;
}

static void mathlab_Penalize(int seconds)
{
    int now = EVENT_GetTime();

    if (state != STATE_ENDING) {
        penalties += seconds;
        if (penalties < 0)
            penalties = 0;
        deadline -= seconds * SECOND;
        if (deadline < now - initialDeadline) {
            state = STATE_ENDING;
            mathlab_ReleaseBalls();
        }
    }
}

static void mathlab_Tick(void)
{
    int i, j, remaining, minutes, seconds, hundredths;
    char text[16];

    for (i = 0; i < NUMBER_COUNT; i++) {
        if (thirdDisabled && i == NUMBER_COUNT - 1) {
            for (j = 0; j < counters[i].digits; j++)
                LABEL_Clear(&counters[i].labels[j]);
            break;
        }
        mathlab_UpdateCounter(&counters[i]);
    }
    mathlab_UpdateCounter(&result);
    if (state == STATE_IDLE)
        return;
    if (state != STATE_ENDING)
        mathlab_AddBall();
    mathlab_UpdateTap();
    mathlab_UpdateEffects();
    mathlab_UpdateBalls();
    mathlab_UpdateEffects();
    mathlab_FlashOverflow();
    remaining = deadline - EVENT_GetTime();
    HISCORE_SplitTime(MAX(remaining, 0), NULL, &minutes, &seconds, &hundredths);
    sprintf(text, "%02d:%02d:%02d", minutes, seconds, hundredths);
    LABEL_Print(&timeLabel, &red, text, ALIGN_CENTER | ALIGN_MIDDLE);
    if (remaining < 0)
        mathlab_Penalize(TIMEOUT_PENALTY);
    if (tapState == TAP_IDLE && flushing && !queueSize) {
        mathlab_ScoreTanks();
        mathlab_CheckLevel();
        flushing = 0;
    }
    if (state == STATE_ENDING && tapState == TAP_IDLE && !queueSize && !releasing)
        mathlab_GameOver();
}

static void mathlab_UpdateBalls(void)
{
    int i, now;

    if (!balls[0].active)
        return;
    if (balls[0].stop < STOP_FRAME)
        balls[0].stop = STOP_FRAME;
    if (releasing)
        balls[0].stop = EXIT_FRAME;
    for (i = 1; i < BALL_COUNT; i++) {
        if (balls[i].active) {
            if (balls[i].stop < balls[i - 1].stop - BALL_SPACING)
                balls[i].stop = balls[i - 1].stop - BALL_SPACING;
            if (!balls[i].release && balls[i].stop > STOP_FRAME)
                balls[i].stop = STOP_FRAME;
        }
    }
    now = EVENT_GetTime();
    for (i = 0; i < BALL_COUNT; i++) {
        Ball *ball = &balls[i];

        if (SCENE_IsAdded(ball->anim)) {
            if (ball->frame > BALL_SOUND_FRAME && !ball->sounds) {
                mathlab_PlayBallSound();
                ball->sounds++;
            } else if (ball->frame > STOP_FRAME && ball->sounds == 1) {
                mathlab_PlayExitSound();
                ball->sounds++;
            }
        }
        if (ball->active && (!releasing || ball->release)) {
            int elapsed = now - ball->time;
            int frame = ball->frame;

            while (elapsed > BALL_FRAME_TIME) {
                frame++;
                elapsed -= BALL_FRAME_TIME;
            }
            if (ball->frame != frame) {
                if (frame > ball->stop)
                    frame = ball->stop;
                ball->frame = frame;
                ball->time = now - elapsed;
                if (frame >= 0) {
                    PLAYER_ShowFrame(ball->anim->player, frame);
                    SCENE_InvalidateAnim(ball->anim, NULL);
                    if (frame == EXIT_FRAME)
                        mathlab_RemoveBall(ball->anim->hotspot);
                }
            }
        }
    }
    if (releasing) {
        int count = 0;

        for (i = 0; i < BALL_COUNT; i++)
            if (balls[i].active && balls[i].release)
                count++;
        if (!count) {
            for (i = 0; i < BALL_COUNT; i++)
                if (balls[i].active && !balls[i].release)
                    balls[i].time = now;
            SCENE_RemoveAnim(&opener);
            SCENE_PlayAnim(&closer);
            if (state != STATE_ENDING)
                mathlab_PlaySound("closerP");
            releasing = 0;
            if (state != STATE_ENDING)
                for (i = 0; i < BALL_COUNT; i++)
                    mathlab_AddBall();
        }
    }
}

static void mathlab_PlayBallSound(void)
{
    int index = EVENT_Random(30);

    if (index < 10)
        mathlab_PlaySound("ball1");
    else if (index < 20)
        mathlab_PlaySound("ball2");
    else
        mathlab_PlaySound("ball3");
}

static void mathlab_PlayExitSound(void)
{
    int index = EVENT_Random(20);

    if (index < 10)
        mathlab_PlaySound("balls out new1");
    else
        mathlab_PlaySound("balls out new2");
}

static void mathlab_UpdateTap(void)
{
    int target, frame, done, i;

    if (queueSize <= 0 || tapState == TAP_FILLING)
        return;
    if (tapState == TAP_IDLE) {
        mathlab_PlaySound("pipe squeek1");
        tapStart = tapFrame;
        tapTime = EVENT_GetTime();
        tapState = TAP_MOVING;
    }
    target = tapFrames[queue[0].tank];
    frame = (EVENT_GetTime() - tapTime) / TAP_FRAME_TIME;
    if (target < tapStart) {
        frame = tapStart - frame;
        done = frame <= target;
    } else {
        frame += tapStart;
        done = frame >= target;
    }
    if (done) {
        amounts[queue[0].tank] += queue[0].amount;
        fills[queue[0].tank]++;
        if (amounts[queue[0].tank] > targets[queue[0].tank]) {
            overflowAmounts[queue[0].tank] = amounts[queue[0].tank];
            overflowTimes[queue[0].tank] = EVENT_GetTime();
            mathlab_Penalize(OVERFLOW_PENALTY);
            for (i = 0; i < TANK_COUNT; i++)
                mathlab_ClearTank(i);
            mathlab_PlaySound("flush out1P");
            if (!SCENE_IsAdded(&overflow))
                SCENE_PlayAnim(&overflow);
        } else {
            mathlab_UpdateTank(queue[0].tank);
        }
        frame = target;
        SCENE_PlayAnim(&water[queue[0].tank]);
        mathlab_PlaySound("ball in fluid");
        queueSize = ARRAY_Remove(queue, queueSize, sizeof(Fill), 0);
        tapState = TAP_FILLING;
    }
    tapFrame = frame;
    PLAYER_ShowFrame(tap.player, frame);
    SCENE_InvalidateAnim(&tap, NULL);
}

static void mathlab_FlashOverflow(void)
{
    int i;

    for (i = 0; i < TANK_COUNT; i++) {
        if (overflowAmounts[i]) {
            int step = (EVENT_GetTime() - overflowTimes[i]) / FLASH_TIME;
            if (step < FLASH_COUNT) {
                if ((step & 1) == 1)
                    mathlab_PrintNumberInFont(&red, &amountLabels[i], overflowAmounts[i]);
                else
                    LABEL_SetText(&amountLabels[i], &red, "");
            } else {
                overflowAmounts[i] = 0;
                mathlab_UpdateTank(i);
            }
        }
    }
}

static void mathlab_ScoreTanks(void)
{
    int i;
    int full = 0;

    bonus = 0;
    for (i = 0; i < TANK_COUNT; i++)
        if (amounts[i] == targets[i])
            full++;
    for (i = 0; i < TANK_COUNT; i++)
        mathlab_ScoreTank(i, 0);
    if (bonus > 0) {
        bonus = (int)(bonus * bonusFactors[full]);
        score += bonus;
        bonusTime = EVENT_GetTime();
    }
    mathlab_UpdateScore();
}

static void mathlab_ScoreTank(int tank, int single)
{
    if (single)
        bonus = 0;
    if (amounts[tank] > 0 && amounts[tank] <= targets[tank]) {
        int points, index;

        if (amounts[tank] == targets[tank]) {
            mathlab_Penalize(-FULL_TANK_BONUS);
            bonus += targets[tank];
        }
        mathlab_Penalize(0);
        points = amounts[tank];
        score += points;
        levelPoints += points;
        index = fills[tank];
        if (index >= (int)LENGTH(fillFactors))
            index = LENGTH(fillFactors) - 1;
        score += (int)(points * fillFactors[index]);
    }
    if (single) {
        if (bonus) {
            bonusTime = EVENT_GetTime();
            score += bonus;
        }
        mathlab_UpdateScore();
    }
    mathlab_ClearTank(tank);
}

static int mathlab_GameOver(void)
{
    int i;

    BUTTON_Destroy(HOTSPOT_PLUS1);
    BUTTON_Destroy(HOTSPOT_MINUS1);
    BUTTON_Destroy(HOTSPOT_MULTIPLY1);
    if (!thirdDisabled) {
        BUTTON_Destroy(HOTSPOT_PLUS2);
        BUTTON_Destroy(HOTSPOT_MINUS2);
        BUTTON_Destroy(HOTSPOT_MULTIPLY2);
    }
    GAME_SetInProgress(0);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("whackamole:GAMEOVER"), MSGDLG_OK);
    HISCORE_SubmitQuizScore(NULL, displayedScore, (int *)scoreLimits);
    if (TOURNAMENT_IsActive())
        return 1;
    mathlab_ClearTankLabels();
    LABEL_SetText(&scoreLabel, &red, "");
    LABEL_SetText(&levelLabel, &red, "");
    LABEL_SetText(&bonusLabel, &red, "");
    LABEL_SetText(&timeLabel, &red, "");
    mathlab_ResetCalculation();
    for (i = 0; i < TANK_COUNT; i++)
        PROGRESS_SetValue(tankBars[i], 0);
    PROGRESS_SetValue(levelBar, 0);
    BUTTON_Destroy(HOTSPOT_OK);
    SCENE_AddAnim(&start, -1, -1, 1);
    state = STATE_IDLE;
    mathlab_ResetTap();
    return 0;
}

static void mathlab_Timer(int position, Anim *anim)
{
    SCENE_RemoveAnim(anim);
}

static void mathlab_MouseDrag(int hotspot, int x, int y)
{
}

static void mathlab_UpdateEffects(void)
{
}
