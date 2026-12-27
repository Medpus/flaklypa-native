#include "games/hopscotch.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/animseq.h"
#include "engine/bag.h"
#include "engine/bitfont.h"
#include "engine/debug.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/print.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define GRIDS 4
#define SQUARES 15
#define SEQUENCE_LENGTH 25
#define SQUARE_SIZE 75
#define SPRITE_WIDTH 152
#define SPRITE_HEIGHT 152
#define FEET_Y 76
#define JUMP_MILLISECONDS 500
#define LEVELS_PER_PLAYER_LEVEL 3
#define POINTS_PER_SQUARE 5
#define POINTS_PER_ROUND 100
#define POINTS_PER_SECOND 5
#define TITLE_ALIGN 0x101
#define LABEL_Z (-10)
#define TIMER_Z (-10)
#define SQUARE_Z 2
#define SPRITE_Z 5

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_START = 10
};

enum {
    STATE_IDLE,
    STATE_SHOWING,
    STATE_SHOWING_HINT,
    STATE_JUMPING
};

enum {
    FIGURE_LUD,
    FIGURE_SOL,
    FIGURES
};

enum {
    MOVE_JUMP,
    MOVE_FALL,
    MOVE_START
};

typedef struct {
    const Point *squares;
    int count;
} Grid;

typedef struct {
    int length;
    int rounds;
    int grid;
    int squares;
    int time;
    int symbols;
} Level;

typedef struct {
    int character;
    int x;
    int y;
    int targetX;
    int targetY;
    int direction;
    int step;
    int startTime;
    float directionX;
    float directionY;
    float distance;
    Anim anim;
    int unused;
} Figure;

typedef struct {
    int score;
    int level;
    int round;
    int timerStart;
    int state;
} Game;

static int hopscotch_HandleEvent(Event *event);
static void hopscotch_Begin(intptr_t data);
static void hopscotch_ResetTimer(void);
static void hopscotch_InitFigure(Figure *figure, int character);
static void hopscotch_SetGrid(int grid, int symbols);
static void hopscotch_ResetFigure(Figure *figure);
static int hopscotch_GetDirectionToGrid(int x, int y);
static int hs_GetDeltaDirection(float x, float y);
static void hopscotch_GetSpritePosition(int x, int y, int *spriteX, int *spriteY);
static void hopscotch_SetFigure(Figure *figure, int move, int x, int y, int direction);
static void hopscotch_SetSprite(Anim *anim, int character, int move, int x, int y, int direction);
static void hopscotch_CreateSquares(int symbols);
static void hopscotch_GetSquarePosition(int square, Point *position);
static void hopscotch_NameSquares(int symbols);
static void hopscotch_RemoveSquares(void);
static void hopscotch_StartGame(void);
static void hopscotch_ResetScore(void);
static void hopscotch_PrintScore(void);
static void hopscotch_StartLevel(int number);
static const Level *hopscotch_GetLevel(void);
static void hopscotch_DrawSequence(int count);
static void hopscotch_StartRound(void);
static void hopscotch_SetState(int newState);
static void hopscotch_StartShow(void);
static void hopscotch_ShowNext(void);
static int hopscotch_GetLength(void);
static void hopscotch_Jump(Figure *figure, int move, int x, int y);
static void hopscotch_SetTarget(Figure *figure, int x, int y);
static void hopscotch_EndShow(void);
static void hopscotch_StartTimer(void);
static void hopscotch_End(void);
static void hopscotch_MouseDown(int hotspot, int x, int y);
static void hopscotch_ClickSquare(int x, int y);
static int hopscotch_GetSquareAt(int x, int y);
static void hopscotch_ButtonClick(int hotspot, int x, int y);
static void hopscotch_Replay(void);
static void hopscotch_AnimFinished(Anim *anim);
static int hopscotch_Land(Figure *figure);
static void hopscotch_PlaySquareSound(int square);
static void hopscotch_PlaySound(char *name);
static void hopscotch_NextRound(void);
static int hopscotch_GetTimeBonus(void);
static void hopscotch_Tick(void);
static int hopscotch_UpdateTimer(int time);
static int hopscotch_MoveFigure(Figure *figure, int time);
static void hopscotch_GameOver(void);

static const Point ludStarts[GRIDS] = {{410, 432}, {287, 372}, {137, 381}, {422, 456}};
static const Point solStarts[GRIDS] = {{413, 151}, {283, 216}, {135, 219}, {427, 134}};
static const Point gridPositions[GRIDS] = {{320, 192}, {373, 200}, {206, 220}, {251, 195}};
static const Point grid1Squares[] = {{14, 102}, {97, 54}, {96, 133}, {180, 10}, {179, 88}, {177, 169}};
static const Point grid2Squares[] = {
    {11, 14}, {94, 12}, {175, 10}, {11, 93}, {95, 89}, {176, 89}, {12, 171}, {95, 170}, {177, 169}};
static const Point grid3Squares[] = {
    {11, 78}, {82, 77}, {154, 78}, {228, 24}, {230, 126}, {306, 77}, {385, 20}, {385, 125}, {463, 75}};
static const Point grid4Squares[] = {{10, 66}, {11, 145}, {92, 11}, {95, 90}, {95, 170}, {176, 54}, {176, 134},
    {261, 23}, {259, 104}, {257, 184}, {344, 62}, {341, 143}};
static const Grid grids[GRIDS] = {{grid1Squares, LENGTH(grid1Squares)}, {grid2Squares, LENGTH(grid2Squares)},
    {grid3Squares, LENGTH(grid3Squares)}, {grid4Squares, LENGTH(grid4Squares)}};
static const Level levels[] = {{3, 3, 0, 4, 25000, 0}, {3, 4, 0, 5, 24000, 1}, {3, 5, 0, 6, 24000, 0},
    {4, 4, 1, 7, 23000, 0}, {4, 5, 1, 8, 23000, 1}, {4, 6, 1, 9, 22000, 0}, {5, 5, 2, 7, 23000, 0},
    {5, 6, 2, 8, 24000, 1}, {5, 7, 2, 9, 25000, 0}, {6, 8, 3, 10, 26000, 0}, {6, 10, 3, 11, 27000, 1},
    {6, 12, 3, 12, 28000, 0}, {8, 3, 0, 12, 28000, 0}, {10, 3, 1, 12, 27000, 1}, {12, 3, 2, 12, 26000, 0},
    {14, 3, 3, 12, 25000, 1}};
static const Rect titleRect = {315, 2, 506, 31};
static const int limits[HISCORE_LEVELS] = {3000, 5000, 7000, 10000};

static const Point *startPositions[FIGURES] = {ludStarts, solStarts};
static Anim timer = {"timer", 1, 1, 1, 0, 0, 731, 514};
static Anim rotate = {"rotate", 1, 1, 1, 0, 0, 717, 495};
static Anim bird = {"bird", 1, 1, 1, 0, 0, 533, 80};
static Anim gridAnim = {" ", 0, 1, 1};
static Anim sound = {" ", 1};

Scene HOPSCOTCH_scene = {SCENE_SUBGAME, "hopscotch", "house", "hopscotch:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, hopscotch_HandleEvent, 0};

static Anim squares[SQUARES];
static int sequence[SEQUENCE_LENGTH];
static Font font;
static int currentGrid;
static int spriteWidth;
static Anim titleLabel;
static Game game;
static Figure player;
static Figure teacher;
static Font titleFont;

static int hopscotch_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        hopscotch_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        hopscotch_End();
        break;
    case EVENT_MOUSE_DOWN:
        hopscotch_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        hopscotch_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        hopscotch_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TICK:
        hopscotch_Tick();
        break;
    }
    return 0;
}

static void hopscotch_Begin(intptr_t data)
{
    MUSIC_Stop();
    MUSIC_StartAmbient();
    spriteWidth = 0;
    BITFONT_Load(&font, "Amerigo BT_14_");
    BITFONT_Load(&titleFont, "Amerigo BT_10_");
    LABEL_CreateInRect(&titleLabel, (Rect *)&titleRect, LABEL_Z);
    LABEL_Print(&titleLabel, &titleFont, GAME_GetTitle(), TITLE_ALIGN);
    BUTTON_Init();
    BUTTON_SetFont(&font);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_START, 13, 497, NULL, "start_1", "start_2", NULL, LANGUAGE_GetText("hopscotch:START"), NULL,
        0);
    spriteWidth = SPRITE_WIDTH;
    hopscotch_InitFigure(&player, FIGURE_LUD);
    hopscotch_InitFigure(&teacher, FIGURE_SOL);
    hopscotch_ResetTimer();
    memset(&game, 0, sizeof(game));
    hopscotch_SetGrid(0, 0);
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        hopscotch_StartGame();
    }
}

static void hopscotch_ResetTimer(void)
{
    Player *frames;

    if (!SCENE_IsAdded(&timer))
        SCENE_AddAnim(&timer, -1, -1, TIMER_Z);
    frames = timer.player;
    PLAYER_ShowFrame(frames, PLAYER_GetFrameCount(frames) - 1);
    SCENE_InvalidateAnim(&timer, NULL);
}

static void hopscotch_InitFigure(Figure *figure, int character)
{
    figure->character = character;
    figure->anim.animated = 1;
    figure->anim.visible = 1;
    figure->anim.transparent = 1;
    figure->anim.flags = 0;
    figure->anim.hotspot = 0;
}

static void hopscotch_SetGrid(int grid, int symbols)
{
    currentGrid = grid;
    if (SCENE_IsAdded(&gridAnim))
        SCENE_RemoveAnim(&gridAnim);
    sprintf(gridAnim.name, "grid%d", grid + 1);
    SCENE_AddAnim(&gridAnim, gridPositions[grid].x, gridPositions[grid].y, 0);
    hopscotch_CreateSquares(symbols);
    hopscotch_ResetFigure(&player);
    hopscotch_ResetFigure(&teacher);
}

static void hopscotch_ResetFigure(Figure *figure)
{
    const Point *start = &startPositions[figure->character][currentGrid];
    int x;
    int y;

    if (SCENE_IsPlaying(&figure->anim))
        SCENE_StopAnim(&figure->anim);
    hopscotch_GetSpritePosition(start->x, start->y, &x, &y);
    hopscotch_SetFigure(figure, MOVE_START, x, y, hopscotch_GetDirectionToGrid(start->x, start->y));
}

static int hopscotch_GetDirectionToGrid(int x, int y)
{
    Rect rect;
    Point center;
    float deltaX;
    float deltaY;

    SCENE_GetAnimRect(&gridAnim, &rect);
    RECT_GetCenter(&rect, &center.x, &center.y);
    deltaX = (float)(center.x - x);
    deltaY = (float)(center.y - y);
    return hs_GetDeltaDirection(deltaX, deltaY);
}

static int hs_GetDeltaDirection(float x, float y)
{
    float length = (float)sqrt(x * x + y * y);

    x /= length;
    y /= length;
    if (y < -0.5f) {
        if (x < -0.5f)
            return 315;
        if (0.5f < x)
            return 45;
    } else if (0.5f < y) {
        if (x < -0.5f)
            return 225;
        if (0.5f < x)
            return 135;
        return 180;
    } else {
        if (x < -0.5f)
            return 270;
        if (0.5f < x)
            return 90;
        DEBUG_Warning("hopscotch::hs_GetDeltaDirection: cannot determine angle");
    }
    return 0;
}

static void hopscotch_GetSpritePosition(int x, int y, int *spriteX, int *spriteY)
{
    int offsetX = ANIMSEQ_Divide(SQUARE_SIZE - spriteWidth, 2);
    int offsetY = PRINT_Divide(SQUARE_SIZE - SPRITE_HEIGHT, 2);

    if (spriteX)
        *spriteX = x + offsetX;
    if (spriteY)
        *spriteY = y + offsetY;
}

static void hopscotch_SetFigure(Figure *figure, int move, int x, int y, int direction)
{
    hopscotch_SetSprite(&figure->anim, figure->character, move, x, y, direction);
    figure->direction = direction;
    figure->x = x;
    figure->y = y;
}

static void hopscotch_SetSprite(Anim *anim, int character, int move, int x, int y, int direction)
{
    const char *characterName;
    const char *moveName;

    if (SCENE_IsAdded(anim))
        SCENE_RemoveAnim(anim);
    switch (character) {
    case FIGURE_LUD:
        characterName = "lud";
        break;
    case FIGURE_SOL:
        characterName = "sol";
        break;
    }
    switch (move) {
    case MOVE_JUMP:
        moveName = "jump";
        break;
    case MOVE_FALL:
        moveName = "fall";
        break;
    case MOVE_START:
        moveName = "start";
        break;
    }
    sprintf(anim->name, "%s%s%03d", characterName, moveName, direction);
    SCENE_AddAnim(anim, x, y, SPRITE_Z);
}

static void hopscotch_CreateSquares(int symbols)
{
    Point position;
    int i;

    hopscotch_RemoveSquares();
    hopscotch_NameSquares(symbols);
    for (i = 0; i < grids[currentGrid].count; i++) {
        hopscotch_GetSquarePosition(i, &position);
        SCENE_AddAnim(&squares[i], position.x, position.y, SQUARE_Z);
    }
}

static void hopscotch_GetSquarePosition(int square, Point *position)
{
    const Point *origin = &gridPositions[currentGrid];
    const Point *offset = &grids[currentGrid].squares[square];

    position->x = offset->x + origin->x;
    position->y = offset->y + origin->y;
}

static void hopscotch_NameSquares(int symbols)
{
    const char *prefixes[] = {"number", "symbol"};
    const char *prefix = prefixes[symbols];
    int i;

    for (i = 0; i < SQUARES; i++) {
        Anim *anim = &squares[i];

        sprintf(anim->name, "%s%02d", prefix, i + 1);
        anim->animated = 0;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 0;
        anim->hotspot = 0;
    }
}

static void hopscotch_RemoveSquares(void)
{
    int i;

    for (i = 0; i < SQUARES; i++) {
        if (SCENE_IsAdded(&squares[i]))
            SCENE_RemoveAnim(&squares[i]);
    }
}

static void hopscotch_StartGame(void)
{
    int number = 0;

    if (game.state != STATE_IDLE)
        return;
    GAME_SetInProgress(1);
    hopscotch_ResetScore();
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_GetPlayer(NULL, &number);
        number *= LEVELS_PER_PLAYER_LEVEL;
    }
    hopscotch_StartLevel(number);
}

static void hopscotch_ResetScore(void)
{
    game.score = 0;
    hopscotch_PrintScore();
}

static void hopscotch_PrintScore(void)
{
    char text[8];

    sprintf(text, "%d", game.score);
    LABEL_Print(&titleLabel, &font, text, TITLE_ALIGN);
}

static void hopscotch_StartLevel(int number)
{
    const Level *current;
    int count;

    game.level = CLAMP(number, 0, (int)LENGTH(levels) - 1);
    game.round = 0;
    current = hopscotch_GetLevel();
    hopscotch_SetGrid(current->grid, current->symbols);
    count = current->rounds + current->length;
    hopscotch_DrawSequence(CLAMP(count, 1, SEQUENCE_LENGTH));
    hopscotch_StartRound();
}

static const Level *hopscotch_GetLevel(void)
{
    return &levels[CLAMP(game.level, 0, (int)LENGTH(levels) - 1)];
}

static void hopscotch_DrawSequence(int count)
{
    int drawn = 0;
    const Level *current = hopscotch_GetLevel();
    int size = MIN(current->squares, grids[currentGrid].count);
    int remaining = size;
    int i;

    for (i = 0; i < count; i++)
        sequence[i] = BAG_Draw(&remaining, &drawn, size);
}

static void hopscotch_StartRound(void)
{
    player.step = 0;
    hopscotch_ResetFigure(&player);
    hopscotch_ResetFigure(&teacher);
    hopscotch_SetState(STATE_SHOWING);
    hopscotch_StartShow();
}

static void hopscotch_SetState(int newState)
{
    game.state = newState;
    switch (newState) {
    case STATE_IDLE:
        BUTTON_SetProperty(HOTSPOT_START, BUTTON_TEXT, LANGUAGE_GetText("hopscotch:START"));
    case STATE_JUMPING:
        BUTTON_SetState(HOTSPOT_START, BUTTON_NORMAL);
        break;
    case STATE_SHOWING:
        BUTTON_SetProperty(HOTSPOT_START, BUTTON_TEXT, LANGUAGE_GetText("hopscotch:HINT"));
    case STATE_SHOWING_HINT:
    case 4:
        BUTTON_SetState(HOTSPOT_START, BUTTON_DISABLED);
        break;
    }
}

static void hopscotch_StartShow(void)
{
    teacher.step = 0;
    hopscotch_ShowNext();
}

static void hopscotch_ShowNext(void)
{
    Point position;

    hopscotch_GetLevel();
    if (teacher.step >= hopscotch_GetLength()) {
        hopscotch_EndShow();
        return;
    }
    hopscotch_GetSquarePosition(sequence[teacher.step], &position);
    hopscotch_Jump(&teacher, MOVE_JUMP, position.x, position.y);
    teacher.step++;
}

static int hopscotch_GetLength(void)
{
    const Level *current = hopscotch_GetLevel();

    return CLAMP(game.round + current->length, current->length, current->length + current->rounds - 1);
}

static void hopscotch_Jump(Figure *figure, int move, int x, int y)
{
    float directionX;
    int direction;

    hopscotch_GetSpritePosition(x, y, &x, &y);
    hopscotch_SetTarget(figure, x, y);
    directionX = figure->directionX;
    if (directionX == 0.0f && figure->directionY == 0.0f)
        direction = figure->direction;
    else
        direction = hs_GetDeltaDirection(directionX, figure->directionY);
    hopscotch_SetFigure(figure, move, figure->x, figure->y, direction);
    SCENE_StartAnim(&figure->anim);
}

static void hopscotch_SetTarget(Figure *figure, int x, int y)
{
    float distance;

    figure->targetX = x;
    figure->targetY = y;
    figure->directionX = (float)x - figure->x;
    figure->directionY = (float)y - figure->y;
    distance = (float)sqrt(figure->directionX * figure->directionX + figure->directionY * figure->directionY);
    figure->distance = distance;
    if (distance < 0.001f) {
        figure->directionX = 0.0f;
        figure->directionY = 0.0f;
    } else {
        figure->directionX /= distance;
        figure->directionY /= distance;
    }
    figure->startTime = EVENT_GetTime();
}

static void hopscotch_EndShow(void)
{
    hopscotch_ResetFigure(&teacher);
    if (game.state == STATE_SHOWING) {
        hopscotch_StartTimer();
    } else {
        hopscotch_SetState(STATE_JUMPING);
    }
}

static void hopscotch_StartTimer(void)
{
    if (SCENE_IsAdded(&timer))
        SCENE_RemoveAnim(&timer);
    SCENE_PlayAnim(&rotate);
}

static void hopscotch_End(void)
{
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&titleFont);
    LABEL_Destroy(&titleLabel);
}

static void hopscotch_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        break;
    case HOTSPOT_EXIT:
        break;
    case HOTSPOT_START:
        break;
    default:
        hopscotch_ClickSquare(x, y);
        break;
    }
}

static void hopscotch_ClickSquare(int x, int y)
{
    int square;
    int move;
    Point position;

    if (game.state != STATE_JUMPING || SCENE_IsPlaying(&bird) || SCENE_IsPlaying(&player.anim))
        return;
    square = hopscotch_GetSquareAt(x, y);
    if (square >= 0) {
        move = MOVE_JUMP;
        if (sequence[player.step] != square)
            move = MOVE_FALL;
        hopscotch_GetSquarePosition(square, &position);
        hopscotch_Jump(&player, move, position.x, position.y);
    }
}

static int hopscotch_GetSquareAt(int x, int y)
{
    Rect rect;
    Point position;
    const Grid *grid = &grids[currentGrid];
    int i;

    for (i = 0; i < grid->count; i++) {
        hopscotch_GetSquarePosition(i, &position);
        RECT_Make(&rect, position.x, position.y, SQUARE_SIZE, SQUARE_SIZE);
        if (RECT_Contains(x, y, &rect))
            return i;
    }
    return -1;
}

static void hopscotch_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    case HOTSPOT_START:
        switch (game.state) {
        case STATE_IDLE:
            hopscotch_StartGame();
            break;
        case STATE_JUMPING:
            hopscotch_Replay();
            break;
        }
        break;
    }
}

static void hopscotch_Replay(void)
{
    if (game.state == STATE_JUMPING) {
        player.step = 0;
        hopscotch_ResetFigure(&player);
        hopscotch_SetState(STATE_SHOWING_HINT);
        hopscotch_StartShow();
    }
}

static void hopscotch_AnimFinished(Anim *anim)
{
    if (anim == &rotate) {
        SCENE_RemoveAnim(anim);
        SCENE_AddAnim(&timer, -1, -1, TIMER_Z);
        game.timerStart = EVENT_GetTime();
        hopscotch_SetState(STATE_JUMPING);
    } else if (anim == &teacher.anim) {
        hopscotch_Land(&teacher);
        hopscotch_ShowNext();
    } else if (anim == &player.anim) {
        if (hopscotch_Land(&player) != sequence[player.step]) {
            player.step = 0;
            hopscotch_ResetFigure(&player);
        } else {
            player.step++;
            if (player.step >= hopscotch_GetLength()) {
                game.score += POINTS_PER_ROUND;
                game.score += hopscotch_GetTimeBonus();
                hopscotch_PrintScore();
                SCENE_PlayAnim(&bird);
            } else {
                game.score += POINTS_PER_SQUARE;
                hopscotch_PrintScore();
            }
        }
    } else if (anim == &bird) {
        SCENE_RemoveAnim(anim);
        hopscotch_NextRound();
    }
}

static int hopscotch_Land(Figure *figure)
{
    int square;

    hopscotch_SetFigure(figure, MOVE_JUMP, figure->targetX, figure->targetY, figure->direction);
    square = hopscotch_GetSquareAt(spriteWidth / 2 + figure->targetX, figure->targetY + FEET_Y);
    if (square >= 0)
        hopscotch_PlaySquareSound(square);
    return square;
}

static void hopscotch_PlaySquareSound(int square)
{
    const char *prefixes[GRIDS] = {"", "B", "C", "D"};
    char name[8];
    const Level *current;

    current = hopscotch_GetLevel();
    sprintf(name, "%s%d", GAME_isOriginal ? "" : prefixes[current->grid], square + 1);
    hopscotch_PlaySound(name);
}

static void hopscotch_PlaySound(char *name)
{
    strcpy(sound.name, name);
    SCENE_PlayAnimClone(&sound);
}

static void hopscotch_NextRound(void)
{
    game.round++;
    if (game.round < hopscotch_GetLevel()->rounds)
        hopscotch_StartRound();
    else
        hopscotch_StartLevel(game.level + 1);
}

static int hopscotch_GetTimeBonus(void)
{
    const Level *current = hopscotch_GetLevel();

    return (current->time + game.timerStart - EVENT_GetTime()) / 1000 * POINTS_PER_SECOND;
}

static void hopscotch_Tick(void)
{
    int time = EVENT_GetTime();

    if (SCENE_IsPlaying(&teacher.anim))
        hopscotch_MoveFigure(&teacher, time);
    if (SCENE_IsPlaying(&player.anim))
        hopscotch_MoveFigure(&player, time);
    if (game.state >= STATE_SHOWING_HINT && game.state <= STATE_JUMPING && !SCENE_IsPlaying(&bird)
        && !hopscotch_UpdateTimer(time))
        hopscotch_GameOver();
}

static int hopscotch_UpdateTimer(int time)
{
    Player *frames = timer.player;
    const Level *current = hopscotch_GetLevel();
    int count = PLAYER_GetFrameCount(frames) - 1;
    int frame = ROUNDF((float)count / current->time * (time - game.timerStart));

    if (count < frame)
        return 0;
    if (frame != PLAYER_GetFrame(frames)) {
        PLAYER_ShowFrame(frames, frame);
        SCENE_InvalidateAnim(&timer, NULL);
    }
    return 1;
}

static int hopscotch_MoveFigure(Figure *figure, int time)
{
    int elapsed = CLAMP(time - figure->startTime, 0, JUMP_MILLISECONDS);
    Unrounded distance = elapsed * (figure->distance * ((float)(1.0f / JUMP_MILLISECONDS)));
    int x = figure->x + ROUNDF(distance * figure->directionX);
    int y = figure->y + ROUNDF(distance * figure->directionY);

    SCENE_MoveAnim(&figure->anim, x, y);
    return elapsed < JUMP_MILLISECONDS;
}

static void hopscotch_GameOver(void)
{
    GAME_SetInProgress(0);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("hopscotch:GAMEOVER"), MSGDLG_OK);
    hopscotch_ResetTimer();
    hopscotch_SetState(STATE_IDLE);
    hopscotch_ResetFigure(&player);
    hopscotch_ResetFigure(&teacher);
    HISCORE_SubmitScore(NULL, game.score, (int *)limits, NULL);
    if (!TOURNAMENT_IsActive())
        LABEL_Print(&titleLabel, &titleFont, GAME_GetTitle(), TITLE_ALIGN);
}
