#include "activities/draughts.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/config.h"
#include "engine/debug.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/tooltip.h"

#define BOARD_SIZE 8
#define SIDE_COUNT 2
#define PIECE_COUNT 24
#define SIDE_PIECES (PIECE_COUNT / SIDE_COUNT)
#define PIECE_TYPES 2
#define DIRECTION_COUNT 4
#define HISTORY_SIZE 32
#define THOUGHT_SIZE 12
#define MODE_COUNT 3
#define STACK_SIZE 0x1000000
#define LAST_RANK (BOARD_SIZE - 1)
#define ANIM_LEFT 193
#define ANIM_TOP 134
#define DRAG_Z 15
#define TEXT_SIZE 32
#define COUNT_SIZE 4
#define REPEAT_PENALTY 10000.0f
#define SCORE_MARGIN 0.075f
#define TIE_CHANCE 8
#define SIGN(x) ((x) > 0 ? 1 : (x) < 0 ? -1 : 0)

#define RED 0xff
#define MAGENTA 0xff00ff

enum {
    BLACK,
    WHITE
};

enum {
    MAN,
    KING
};

enum {
    PLAYER_HUMAN,
    PLAYER_COMPUTER
};

enum {
    MODE_ONE_PLAYER,
    MODE_TWO_PLAYERS,
    MODE_DEMO
};

enum {
    STATE_PLAYER = 0,
    STATE_THINKING = 2,
    STATE_THOUGHT,
    STATE_MOVING,
    STATE_OVER
};

enum {
    HOTSPOT_BOARD = 1,
    BUTTON_EASY,
    BUTTON_MEDIUM,
    BUTTON_HARD,
    BUTTON_MODE,
    BUTTON_START,
    BUTTON_RESET,
    BUTTON_GROUP_LEVEL = 10,
    BUTTON_EXIT = 10,
    BUTTON_HELP
};

typedef struct {
    int type;
    int side;
    int x;
    int y;
    Anim *anim;
} Piece;

typedef struct {
    Piece pieces[PIECE_COUNT];
    Piece *squares[BOARD_SIZE][BOARD_SIZE];
} Board;

typedef struct {
    Piece *piece;
    int x;
    int y;
    Piece *captured;
    float score;
} Move;

typedef struct {
    Piece *piece;
    int x;
    int y;
    int fromX;
    int fromY;
    Piece *captured;
} PlayedMove;

typedef struct {
    int depth;
    int maximizing;
    int jumpsOnly;
    Move best;
} Search;

typedef struct {
    int type;
    int side;
    int x;
    int y;
    Anim anim;
} Setup;

static int draughts_HandleEvent(Event *event);
static void draughts_Begin(intptr_t data);
static void draughts_SetMode(int mode);
static char *draughts_GetModeName(int mode);
static void draughts_SetLevel(int level);
static void draughts_Reset(void);
static void draughts_DrawCaptured(int draw);
static int draughts_CountPieces(int side);
static void draughts_RemoveKings(void);
static void draughts_ResetLog(void);
static void draughts_StopThinking(void);
static void draughts_AddPiece(int index);
static void draughts_SetPiece(int x, int y, Piece *piece);
static void draughts_GetAnimPosition(int *x, int *y, int column, int row);
static void draughts_GetSquarePosition(int *x, int *y, int column, int row);
static void draughts_End(void);
static void draughts_MouseDown(int hotspot, int x, int y);
static void draughts_BoardMouseDown(int x, int y);
static void draughts_PlayRandomSound(char *name, int count);
static Piece *draughts_GetPiece(int x, int y);
static void draughts_GetSquare(int *column, int *row, int x, int y);
static void draughts_KeyPress(int key);
static int draughts_AbortThinking(void);
static int draughts_Restart(void);
static void draughts_Drop(int hotspot, int x, int y, Anim *anim, Piece *piece);
static void draughts_EndTurn(void);
static int draughts_MakeMove(Move *move, int draw);
static void draughts_PlayMoveSound(char *name, int count, int draw);
static int draughts_MovePiece(Piece *piece, int x, int y, int draw);
static int draughts_GetRank(Piece *piece);
static void draughts_Capture(Piece *piece, int draw);
static void draughts_Remember(Move *move);
static void draughts_WriteMove(Move *move);
static void draughts_GameOver(int loser, int pieces);
static void draughts_Award(int loser);
static int draughts_IsHumanWinner(int loser);
static int draughts_GetMode(void);
static void draughts_Think(void);
static DWORD WINAPI draughts_ThinkThread(LPVOID param);
static void draughts_ValidateBoard(void);
static int draughts_HasJump(int maximizing);
static int draughts_CanPieceJump(Piece *piece);
static float draughts_Search(int depth, Move *best, int only, int maximizing);
static float draughts_Evaluate(void);
static float draughts_ScorePiece(Piece *piece);
static void draughts_SearchPiece(Search *search, Piece *piece);
static void draughts_TryMove(Search *search, Piece *piece, int x, int y, Piece *captured);
static int draughts_IsRepeated(Piece *piece, Move *move);
static int draughts_IsValidMove(Piece **captured, Piece *piece, int x, int y);
static int draughts_IsBackwards(int side, int dy);
static int draughts_CountMovable(int side);
static int draughts_CanMove(Piece *piece);
static int draughts_CanMoveFrom(Piece *piece, int jumpsOnly);
static void draughts_ResetPieceZ(Piece *piece);
static int draughts_CanJumpAgain(void);
static void draughts_ButtonClick(int hotspot, int x, int y);
static void draughts_NextMode(void);
static void draughts_Tick(void);
static void draughts_PrepareMove(void);
static void draughts_LogMove(Move *move);
static void draughts_Animate(void);
static int draughts_IsAlive(Piece *piece);
static int draughts_IsCloseScore(float best, float score);

static const Point moveDirections[SIDE_COUNT][PIECE_TYPES][DIRECTION_COUNT] = {
    {{{-1, 1}, {1, 1}}, {{-1, 1}, {1, 1}, {-1, -1}, {1, -1}}},
    {{{-1, -1}, {1, -1}}, {{-1, 1}, {1, 1}, {-1, -1}, {1, -1}}}};
static const Point jumpDirections[SIDE_COUNT][PIECE_TYPES][DIRECTION_COUNT] = {
    {{{-1, 1}, {1, 1}}, {{-1, 1}, {1, 1}, {-1, -1}, {1, -1}}},
    {{{-1, -1}, {1, -1}}, {{-1, 1}, {1, 1}, {-1, -1}, {1, -1}}}};

static const int boardLeft = 188;
static const int boardTop = 137;
static const float squareWidth = 53.5f;
static const int squareHeight = 54;
static const int moveSteps = 50;
static const Rect titleRect = {246, 8, 579, 55};
static const Rect blackCapturedRect = {29, 231, 87, 273};
static const Rect whiteCapturedRect = {722, 231, 780, 273};
static const int sideColors[SIDE_COUNT] = {BLACK, WHITE};

static Setup setups[PIECE_COUNT] = {
    {MAN, BLACK, 0, 1, {"w_pawn"}},
    {MAN, BLACK, 1, 0, {"w_pawn"}},
    {MAN, BLACK, 1, 2, {"w_pawn"}},
    {MAN, BLACK, 2, 1, {"w_pawn"}},
    {MAN, BLACK, 3, 0, {"w_pawn"}},
    {MAN, BLACK, 3, 2, {"w_pawn"}},
    {MAN, BLACK, 4, 1, {"w_pawn"}},
    {MAN, BLACK, 5, 0, {"w_pawn"}},
    {MAN, BLACK, 5, 2, {"w_pawn"}},
    {MAN, BLACK, 6, 1, {"w_pawn"}},
    {MAN, BLACK, 7, 0, {"w_pawn"}},
    {MAN, BLACK, 7, 2, {"w_pawn"}},
    {MAN, WHITE, 0, 5, {"b_pawn"}},
    {MAN, WHITE, 0, 7, {"b_pawn"}},
    {MAN, WHITE, 1, 6, {"b_pawn"}},
    {MAN, WHITE, 2, 5, {"b_pawn"}},
    {MAN, WHITE, 2, 7, {"b_pawn"}},
    {MAN, WHITE, 3, 6, {"b_pawn"}},
    {MAN, WHITE, 4, 5, {"b_pawn"}},
    {MAN, WHITE, 4, 7, {"b_pawn"}},
    {MAN, WHITE, 5, 6, {"b_pawn"}},
    {MAN, WHITE, 6, 5, {"b_pawn"}},
    {MAN, WHITE, 6, 7, {"b_pawn"}},
    {MAN, WHITE, 7, 6, {"b_pawn"}},
};

static Anim kings[SIDE_COUNT][SIDE_PIECES] = {
    {{"w_king"}, {"w_king"}, {"w_king"}, {"w_king"}, {"w_king"}, {"w_king"}, {"w_king"}, {"w_king"}, {"w_king"},
        {"w_king"}, {"w_king"}, {"w_king"}},
    {{"b_king"}, {"b_king"}, {"b_king"}, {"b_king"}, {"b_king"}, {"b_king"}, {"b_king"}, {"b_king"}, {"b_king"},
        {"b_king"}, {"b_king"}, {"b_king"}}};
static Anim sound = {" ", 1};
static Tooltip tooltips[] = {
    {BUTTON_EASY, "draughts:EASY"},
    {BUTTON_MEDIUM, "draughts:MEDIUM"},
    {BUTTON_HARD, "draughts:HARD"},
    {-1},
};
static int depth = 5;
static int minSide = WHITE;

Scene DRAUGHTS_scene = {SCENE_ACTIVITY, "draughts", "tvroom", "draughts:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, draughts_HandleEvent, 0};

static Board board;
static PlayedMove history[HISTORY_SIZE];
static Move thought[THOUGHT_SIZE];
static int thoughtCount;
static int historyNext;
static SHARED int state;
static DWORD threadId;
static SHARED HANDLE thread;
static Font smallFont;
static Font largeFont;
static Anim title;
static Anim blackCaptured;
static Anim whiteCaptured;
static int moveCount;
static int moveStep;
static int unusedTime;
static int jumper;
static FILE *logFile;
static int players[SIDE_COUNT];
static int turn;
static int maxSide;

static int draughts_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        draughts_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        draughts_End();
        break;
    case EVENT_MOUSE_DOWN:
        draughts_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        if (moveCount
            && (event->hotspot == BUTTON_EASY || event->hotspot == BUTTON_MEDIUM || event->hotspot == BUTTON_HARD))
            return 1;
        break;
    case EVENT_BUTTON_CLICK:
        draughts_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DROP:
        draughts_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, (Piece *)event->dragData);
        break;
    case EVENT_KEY_PRESS:
        draughts_KeyPress(event->position);
        break;
    case EVENT_TICK:
        draughts_Tick();
        break;
    }
    return 0;
}

static void draughts_Begin(intptr_t data)
{
    MUSIC_Stop();
    TOOLTIP_Begin(tooltips);
    BITFONT_Load(&smallFont, "Amerigo BT_14_");
    BITFONT_Load(&largeFont, "Amerigo BT_18_");
    players[BLACK] = PLAYER_HUMAN;
    players[WHITE] = PLAYER_COMPUTER;
    BUTTON_Init();
    BUTTON_SetFont(&smallFont);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_MODE, 12, 554, NULL, "button1_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_START, 699, 497, NULL, "button2_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_RESET, 700, 548, NULL, "button2_1", NULL, NULL, LANGUAGE_GetText("draughts:RESET"), NULL, 0);
    BUTTON_CreateRadio(BUTTON_GROUP_LEVEL, BUTTON_EASY, 15, 502, NULL, "level_1", NULL, NULL,
        LANGUAGE_GetText("draughts:LETTER_EASY"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(BUTTON_GROUP_LEVEL, BUTTON_MEDIUM, 48, 502, NULL, "level_1", NULL, NULL,
        LANGUAGE_GetText("draughts:LETTER_MEDIUM"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(BUTTON_GROUP_LEVEL, BUTTON_HARD, 81, 502, NULL, "level_1", NULL, NULL,
        LANGUAGE_GetText("draughts:LETTER_HARD"), NULL, BUTTON_TRANSPARENT);
    draughts_SetMode(MODE_ONE_PLAYER);
    LABEL_CreateText(&title, (Rect *)&titleRect, 0, &largeFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&blackCaptured, (Rect *)&blackCapturedRect, 0);
    LABEL_CreateInRect(&whiteCaptured, (Rect *)&whiteCapturedRect, 0);
    draughts_Reset();
    BUTTON_SetState(BUTTON_MEDIUM, BUTTON_PRESSED);
    draughts_SetLevel(1);
}

static void draughts_SetMode(int mode)
{
    switch (mode) {
    case MODE_ONE_PLAYER:
        players[BLACK] = PLAYER_COMPUTER;
        players[WHITE] = PLAYER_HUMAN;
        break;
    case MODE_TWO_PLAYERS:
        players[BLACK] = PLAYER_HUMAN;
        players[WHITE] = PLAYER_HUMAN;
        break;
    case MODE_DEMO:
        players[BLACK] = PLAYER_COMPUTER;
        players[WHITE] = PLAYER_COMPUTER;
        break;
    }
    BUTTON_SetProperty(BUTTON_MODE, BUTTON_TEXT, draughts_GetModeName(mode));
    BUTTON_SetProperty(BUTTON_START, BUTTON_TEXT,
        mode != MODE_DEMO ? LANGUAGE_GetText("draughts:HINT") : LANGUAGE_GetText("draughts:START"));
}

static char *draughts_GetModeName(int mode)
{
    switch (mode) {
    case MODE_ONE_PLAYER:
        return LANGUAGE_GetText("draughts:1PLAYER");
    case MODE_TWO_PLAYERS:
        return LANGUAGE_GetText("draughts:2PLAYER");
    case MODE_DEMO:
        return LANGUAGE_GetText("draughts:DEMO");
    default:
        return LANGUAGE_GetText("draughts:UNKNOWN");
    }
}

static void draughts_SetLevel(int level)
{
    depth = level * 2 + 3;
}

static void draughts_Reset(void)
{
    int i;

    draughts_StopThinking();
    memset(&board, 0, sizeof(board));
    for (i = 0; i < PIECE_COUNT; i++)
        draughts_AddPiece(i);
    draughts_RemoveKings();
    draughts_ResetLog();
    draughts_DrawCaptured(1);
    moveCount = 0;
    turn = WHITE;
    state = STATE_PLAYER;
    thoughtCount = 0;
    unusedTime = 0;
    jumper = -1;
}

static void draughts_DrawCaptured(int draw)
{
    char text[COUNT_SIZE];

    if (draw) {
        sprintf(text, "%d", SIDE_PIECES - draughts_CountPieces(BLACK));
        LABEL_Print(&blackCaptured, &smallFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
        sprintf(text, "%d", SIDE_PIECES - draughts_CountPieces(WHITE));
        LABEL_Print(&whiteCaptured, &smallFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
    }
}

static int draughts_CountPieces(int side)
{
    int count = 0;
    int i;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece *piece = &board.pieces[i];

        if (piece->side == side && draughts_IsAlive(piece))
            count++;
    }
    return count;
}

static void draughts_RemoveKings(void)
{
    int i;
    int j;

    for (i = 0; i < SIDE_COUNT; i++) {
        for (j = 0; j < SIDE_PIECES; j++) {
            if (SCENE_IsAdded(&kings[i][j]))
                SCENE_RemoveAnim(&kings[i][j]);
        }
    }
}

static void draughts_ResetLog(void)
{
    int logging;

    if (logFile)
        fclose(logFile);
    logFile = NULL;
    if (CONFIG_GetInt("Debug Log", &logging) && logging) {
        logFile = fopen("c:/draughts.log", "at");
        if (!logFile)
            DEBUG_Warning("draughts_ResetLog: unable to create log file");
    }
    if (logFile)
        fprintf(logFile, "\nBegin game\n\n");
}

static void draughts_StopThinking(void)
{
    if (thread) {
        TerminateThread(thread, 1);
        thread = NULL;
    }
}

static void draughts_AddPiece(int index)
{
    Setup *setup = &setups[index];
    Piece *piece = &board.pieces[index];
    Anim *anim = &setup->anim;
    int x;
    int y;

    if (SCENE_IsAdded(anim))
        SCENE_RemoveAnim(anim);
    anim->animated = 0;
    anim->visible = 1;
    anim->transparent = 1;
    anim->flags = 0;
    anim->hotspot = HOTSPOT_NONE;
    piece->type = setup->type;
    piece->side = setup->side;
    piece->x = setup->x;
    piece->y = setup->y;
    piece->anim = anim;
    draughts_SetPiece(piece->x, piece->y, piece);
    draughts_GetAnimPosition(&x, &y, piece->x, piece->y);
    SCENE_AddAnim(anim, x, y, 0);
}

static void draughts_SetPiece(int x, int y, Piece *piece)
{
    if (x < 0 || x > BOARD_SIZE - 1 || y < 0 || y > BOARD_SIZE - 1) {
        DEBUG_Warning("draughts::set_piece(%d,%d,...): index out of range", x, y);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    board.squares[y][x] = piece;
}

static void draughts_GetAnimPosition(int *x, int *y, int column, int row)
{
    draughts_GetSquarePosition(x, y, column, row);
    if (x)
        *x += ANIM_LEFT - boardLeft;
    if (y)
        *y += ANIM_TOP - boardTop;
}

static void draughts_GetSquarePosition(int *x, int *y, int column, int row)
{
    if (x)
        *x = (int)(column * squareWidth + boardLeft);
    if (y)
        *y = row * squareHeight + boardTop;
}

static void draughts_End(void)
{
    draughts_StopThinking();
    LABEL_Destroy(&title);
    LABEL_Destroy(&blackCaptured);
    LABEL_Destroy(&whiteCaptured);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&largeFont);
    if (logFile) {
        fclose(logFile);
        logFile = NULL;
    }
}

static void draughts_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_BOARD:
        draughts_BoardMouseDown(x, y);
        break;
    }
}

static void draughts_BoardMouseDown(int x, int y)
{
    int column;
    int row;

    if (state != STATE_PLAYER) {
        SCENE_SetText(4, RED, "not your turn!");
        return;
    }
    draughts_GetSquare(&column, &row, x, y);
    if (column >= 0 && column <= BOARD_SIZE - 1 && row >= 0 && row <= BOARD_SIZE - 1) {
        Piece *piece = draughts_GetPiece(column, row);

        if (piece)
            SCENE_SetText(1, RED, "draughts::mouse_down: square %d, %d, Piece: %s", column, row, piece->anim->name);
        else
            SCENE_SetText(1, RED, "draughts::mouse_down: square %d, %d", column, row);
        if (!piece) {
            SCENE_SetText(4, MAGENTA, "no piece!");
        } else if (piece->side != sideColors[turn]) {
            SCENE_SetText(4, MAGENTA, "attempt to move opponent's piece!");
        } else if (jumper >= 0 && piece != &board.pieces[jumper]) {
            SCENE_SetText(4, MAGENTA, "attempt to move the wrong piece!");
        } else {
            draughts_PlayRandomSound("pickup", 2);
            SCENE_SetAnimZ(piece->anim, DRAG_Z);
            EVENT_BeginDrag(piece->anim, (intptr_t)piece);
        }
    } else {
        SCENE_SetText(4, MAGENTA, "outside board!");
    }
}

static void draughts_PlayRandomSound(char *name, int count)
{
    sprintf(sound.name, "%s %d", name, EVENT_Random(count) + 1);
    SCENE_PlayAnimClone(&sound);
}

static Piece *draughts_GetPiece(int x, int y)
{
    if (x < 0 || x > BOARD_SIZE - 1 || y < 0 || y > BOARD_SIZE - 1) {
        DEBUG_Warning("draughts::get_piece(%d,%d): index out of range", x, y);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    return board.squares[y][x];
}

static void draughts_GetSquare(int *column, int *row, int x, int y)
{
    if (column)
        *column = (int)((x - boardLeft) / squareWidth);
    if (row)
        *row = (y - boardTop) / squareHeight;
}

static void draughts_KeyPress(int key)
{
    switch (key) {
    case VK_PAUSE:
    case VK_ESCAPE:
    case 'P':
    case VK_F5:
        break;
    default:
        draughts_AbortThinking();
    }
}

static int draughts_AbortThinking(void)
{
    if (MOUSE_GetMode() != CURSOR_MODE_WAIT)
        return 0;
    return draughts_Restart();
}

static int draughts_Restart(void)
{
    int mode = MOUSE_GetMode();

    MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
    if (state != STATE_OVER
        && MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("draughts:ABORT"),
               MSGDLG_YES | MSGDLG_NO)
            != MSGDLG_YES) {
        MOUSE_SetMode(mode);
        return 0;
    }
    draughts_Reset();
    return 1;
}

static void draughts_Drop(int hotspot, int x, int y, Anim *anim, Piece *piece)
{
    int column;
    int row;
    Piece *captured;

    if (hotspot != HOTSPOT_BOARD) {
        DEBUG_Log("draughts::drag_end: outside board");
        SCENE_SetText(3, RED, "outside board!");
        EVENT_CancelDrop();
        draughts_ResetPieceZ(piece);
        return;
    }
    draughts_GetSquare(&column, &row, x, y);
    if (column == piece->x && row == piece->y) {
        EVENT_CancelDrop();
        draughts_ResetPieceZ(piece);
        return;
    }
    DEBUG_Log("draughts::drag_end: %d %d", column, row);
    if (column >= 0 && column <= BOARD_SIZE - 1 && row >= 0 && row <= BOARD_SIZE - 1) {
        SCENE_SetText(1, RED, "draughts::drag_end: square %d, %d", column, row);
        if (!draughts_IsValidMove(&captured, piece, column, row)) {
            DEBUG_Log("draughts::drag_end: invalid move");
            SCENE_SetText(3, MAGENTA, "invalid move!");
            EVENT_CancelDrop();
            draughts_ResetPieceZ(piece);
            draughts_PlayRandomSound("wrong", 1);
        } else {
            Move move;
            int canContinue;

            move.piece = piece;
            move.x = column;
            move.y = row;
            move.captured = captured;
            draughts_WriteMove(&move);
            canContinue = draughts_MakeMove(&move, 1);
            draughts_ResetPieceZ(piece);
            jumper = piece - board.pieces;
            if (!move.captured || !draughts_CanJumpAgain() || !canContinue)
                draughts_EndTurn();
        }
    } else {
        DEBUG_Log("draughts::drag_end: outside board");
        SCENE_SetText(3, MAGENTA, "outside board!");
        EVENT_CancelDrop();
        draughts_ResetPieceZ(piece);
    }
}

static void draughts_EndTurn(void)
{
    int color;

    moveCount++;
    moveStep = 0;
    thoughtCount = 0;
    unusedTime = 0;
    jumper = -1;
    turn = (turn + 1) % SIDE_COUNT;
    color = sideColors[turn];
    if (!draughts_CountMovable(color)) {
        draughts_GameOver(color, draughts_CountPieces(color));
        return;
    }
    switch (players[turn]) {
    case PLAYER_HUMAN:
        state = STATE_PLAYER;
        break;
    case PLAYER_COMPUTER:
        draughts_Think();
        break;
    }
}

static int draughts_MakeMove(Move *move, int draw)
{
    if (draw)
        draughts_Remember(move);
    if (move->captured) {
        draughts_Capture(move->captured, draw);
        draughts_DrawCaptured(draw);
        draughts_PlayMoveSound("fall", 4, draw);
    } else {
        draughts_PlayMoveSound("down", 3, draw);
    }
    return draughts_MovePiece(move->piece, move->x, move->y, draw);
}

static void draughts_PlayMoveSound(char *name, int count, int draw)
{
    if (draw)
        draughts_PlayRandomSound(name, count);
}

static int draughts_MovePiece(Piece *piece, int x, int y, int draw)
{
    int canContinue = 1;

    draughts_SetPiece(piece->x, piece->y, NULL);
    piece->x = x;
    piece->y = y;
    if (piece->type == MAN && draughts_GetRank(piece) == LAST_RANK) {
        canContinue = 0;
        piece->type = KING;
        if (draw) {
            Anim *king = &kings[piece->side][piece - board.pieces - piece->side * SIDE_PIECES];

            SCENE_RemoveAnim(piece->anim);
            king->visible = 1;
            king->transparent = 1;
            piece->anim = king;
            SCENE_AddAnim(king, -1, -1, 0);
        }
    }
    draughts_SetPiece(x, y, piece);
    if (draw) {
        int screenX;
        int screenY;

        draughts_GetAnimPosition(&screenX, &screenY, x, y);
        SCENE_MoveAnim(piece->anim, screenX, screenY);
    }
    return canContinue;
}

static int draughts_GetRank(Piece *piece)
{
    switch (piece->side) {
    case BLACK:
        return piece->y;
    case WHITE:
        return LAST_RANK - piece->y;
    default:
        DEBUG_Warning("draughts::piece_rank: invalid side: %d", piece->side);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
        return 0;
    }
}

static void draughts_Capture(Piece *piece, int draw)
{
    draughts_SetPiece(piece->x, piece->y, NULL);
    piece->x = -1;
    piece->y = -1;
    if (draw)
        SCENE_RemoveAnim(piece->anim);
}

static void draughts_Remember(Move *move)
{
    PlayedMove *played = &history[historyNext];

    played->fromX = move->piece->x;
    played->fromY = move->piece->y;
    played->x = move->x;
    played->y = move->y;
    played->piece = move->piece;
    played->captured = move->captured;
    historyNext = (historyNext + 1) % HISTORY_SIZE;
}

static void draughts_WriteMove(Move *move)
{
    if (logFile)
        fprintf(logFile, "%s %d %d -> %d %d (%s)\n", move->piece->anim->name, move->piece->x, move->piece->y, move->x,
            move->y, move->captured ? move->captured->anim->name : "");
}

static void draughts_GameOver(int loser, int pieces)
{
    char text[TEXT_SIZE];

    sprintf(text, LANGUAGE_GetText("draughts:ENDMESSAGE"),
        loser == BLACK ? LANGUAGE_GetText("draughts:WHITE") : LANGUAGE_GetText("draughts:BLACK"));
    SCENE_SetText(5, RED, "%s", text);
    if (logFile)
        fprintf(logFile, "%s\n", text);
    EVENT_SetCursor(NULL);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), text, MSGDLG_OK);
    draughts_Award(loser);
    state = STATE_OVER;
}

static void draughts_Award(int loser)
{
    int won = 0;

    if (draughts_IsHumanWinner(loser)) {
        int level;

        PROFILE_GetSectionData(0, &won, sizeof(won));
        level = (depth - 3) / 2 + 1;
        if (level > won) {
            AWARDDLG_ShowGameWon(level - 1, level - won);
            PROFILE_SetSectionData(0, &level, sizeof(level));
        }
    }
}

static int draughts_IsHumanWinner(int loser)
{
    if (draughts_GetMode() != MODE_ONE_PLAYER)
        return 0;
    return loser == BLACK;
}

static int draughts_GetMode(void)
{
    if (players[BLACK] != players[WHITE])
        return MODE_ONE_PLAYER;
    switch (players[BLACK]) {
    case PLAYER_HUMAN:
        return MODE_TWO_PLAYERS;
    case PLAYER_COMPUTER:
        return MODE_DEMO;
    default:
        return -1;
    }
}

static void draughts_Think(void)
{
    state = STATE_THINKING;
    EVENT_SetCursor(CURSOR_wait);
    thread = CreateThread(NULL, STACK_SIZE, draughts_ThinkThread, NULL, 0, &threadId);
    if (!thread)
        draughts_ThinkThread(NULL);
}

static DWORD WINAPI draughts_ThinkThread(LPVOID param)
{
    Board saved = board;
    int maximizing = turn == BLACK;
    Move move;
    float score;
    int only;

    draughts_ValidateBoard();
    only = draughts_HasJump(maximizing) ? PIECE_COUNT : -1;
    score = draughts_Search(depth, &move, only, maximizing);
    draughts_ValidateBoard();
    if (fabs(score) == FLT_MAX)
        DEBUG_Log("facs (score) == FLT_MAX; needed to reevaluate move with 1 level (score %.2f)",
            draughts_Search(1, &move, only, maximizing));
    draughts_MakeMove(&move, 0);
    draughts_ValidateBoard();
    thought[thoughtCount++] = move;
    while (move.captured) {
        int canContinue;

        if (fabs(draughts_Search(depth, &move, move.piece - board.pieces, maximizing)) == FLT_MAX)
            break;
        draughts_ValidateBoard();
        canContinue = draughts_MakeMove(&move, 0);
        draughts_ValidateBoard();
        thought[thoughtCount++] = move;
        if (!canContinue)
            break;
    }
    board = saved;
    state = STATE_THOUGHT;
    return 0;
}

static void draughts_ValidateBoard(void)
{
    int i;
    int x;
    int y;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece *piece = &board.pieces[i];

        if (draughts_IsAlive(piece)) {
            Piece *other;

            if ((piece->x + piece->y) % 2 != 1) {
                DEBUG_Warning("draughts::validate_board: piece on black square: %d %d", piece->x, piece->y);
                DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
            }
            other = draughts_GetPiece(piece->x, piece->y);
            if (other != piece) {
                DEBUG_Warning("draughts::validate_board: %s at %d %d but square contains %s", piece->anim->name,
                    piece->x, piece->y, other ? other->anim->name : "nothing");
                DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
            }
        }
    }
    for (y = 0; y < BOARD_SIZE; y++) {
        for (x = 0; x < BOARD_SIZE; x++) {
            Piece *piece = draughts_GetPiece(x, y);

            if (piece) {
                if ((x + y) % 2 != 1) {
                    DEBUG_Warning("draughts::validate_board: piece on black square: %d %d", x, y);
                    DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
                }
                if (piece->x != x || piece->y != y) {
                    DEBUG_Warning("draughts::validate_board: %d %d contains %s but piece is at %d %d", x, y,
                        piece->anim->name, piece->x, piece->y);
                    DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
                }
            }
        }
    }
}

static int draughts_HasJump(int maximizing)
{
    int side = maximizing ? maxSide : minSide;
    int i;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece *piece = &board.pieces[i];

        if (piece->side == side && draughts_IsAlive(piece) && draughts_CanPieceJump(piece))
            return 1;
    }
    return 0;
}

static int draughts_CanPieceJump(Piece *piece)
{
    const Point *directions = moveDirections[piece->side][piece->type];
    int count = piece->type * 2 + 2;
    int i;

    for (i = 0; i < count; i++) {
        int column = directions[i].x + piece->x;
        int row = directions[i].y + piece->y;

        if (column >= 0 && column <= BOARD_SIZE - 1 && row >= 0 && row <= BOARD_SIZE - 1) {
            Piece *other = draughts_GetPiece(column, row);

            if (other && other->side != piece->side) {
                column = piece->x + directions[i].x * 2;
                row = piece->y + directions[i].y * 2;
                if (column >= 0 && column <= BOARD_SIZE - 1 && row >= 0 && row <= BOARD_SIZE - 1
                    && !draughts_GetPiece(column, row))
                    return 1;
            }
        }
    }
    return 0;
}

static float draughts_Search(int depth, Move *best, int only, int maximizing)
{
    int side = maximizing ? maxSide : minSide;
    Search search;
    int i;

    if (!depth)
        return draughts_Evaluate();
    search.depth = depth;
    search.maximizing = maximizing;
    search.jumpsOnly = only >= 0;
    search.best.piece = NULL;
    search.best.x = -1;
    search.best.y = -1;
    search.best.captured = NULL;
    search.best.score = -FLT_MAX;
    if (!maximizing)
        search.best.score = FLT_MAX;
    for (i = 0; i < PIECE_COUNT; i++) {
        Piece *piece = &board.pieces[i];

        if (piece->side == side && draughts_IsAlive(piece) && (only < 0 || only == i || only == PIECE_COUNT))
            draughts_SearchPiece(&search, piece);
    }
    if (best)
        *best = search.best;
    return search.best.score;
}

static float draughts_Evaluate(void)
{
    float score = 0.0f;
    int i;

    for (i = 0; i < PIECE_COUNT; i++)
        score += draughts_ScorePiece(&board.pieces[i]);
    return score;
}

static float draughts_ScorePiece(Piece *piece)
{
    float value;

    if (!draughts_IsAlive(piece))
        return 0.0f;
    switch (piece->type) {
    case MAN:
        value = 1.0f;
        break;
    case KING:
        value = 5.0f;
        break;
    default:
        DEBUG_Warning("draughts::score_piece: invalid type: %d", piece->type);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    switch (piece->side) {
    case BLACK:
        value *= piece->y + 11;
        break;
    case WHITE:
        value *= 18 - piece->y;
        break;
    default:
        DEBUG_Warning("draughts::score_piece: invalid side: %d", piece->side);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    if (piece->side == minSide)
        value = -value;
    return value;
}

static void draughts_SearchPiece(Search *search, Piece *piece)
{
    int x = piece->x;
    int y = piece->y;
    int count = piece->type * 2 + 2;
    const Point *directions = jumpDirections[piece->side][piece->type];
    int i;

    for (i = 0; i < count; i++) {
        int column = directions[i].x + x;
        int row = directions[i].y + y;

        if (column >= 0 && column <= BOARD_SIZE - 1 && row >= 0 && row <= BOARD_SIZE - 1) {
            Piece *other = draughts_GetPiece(column, row);

            if (!other) {
                if (!search->jumpsOnly)
                    draughts_TryMove(search, piece, column, row, other);
            } else if (other->side != piece->side) {
                column = x + directions[i].x * 2;
                row = y + directions[i].y * 2;
                if (column >= 0 && column <= BOARD_SIZE - 1 && row >= 0 && row <= BOARD_SIZE - 1
                    && !draughts_GetPiece(column, row))
                    draughts_TryMove(search, piece, column, row, other);
            }
        }
    }
}

static void draughts_TryMove(Search *search, Piece *piece, int x, int y, Piece *captured)
{
    Move move;
    Piece original;
    Board saved;

    move.piece = piece;
    saved = board;
    original = *piece;
    move.x = x;
    move.y = y;
    move.captured = captured;
    draughts_MakeMove(&move, 0);
    move.score = -FLT_MAX;
    if (!search->maximizing)
        move.score = FLT_MAX;
    if (move.captured)
        move.score = draughts_Search(search->depth, NULL, move.piece - board.pieces, search->maximizing);
    if (fabs(move.score) == FLT_MAX) {
        int only = draughts_HasJump(!search->maximizing) ? PIECE_COUNT : -1;

        move.score = draughts_Search(search->depth - 1, NULL, only, !search->maximizing);
    }
    if (draughts_IsRepeated(&original, &move))
        move.score += search->maximizing ? -REPEAT_PENALTY : REPEAT_PENALTY;
    if ((search->maximizing ? search->best.score < move.score : search->best.score > move.score)
        || draughts_IsCloseScore(search->best.score, move.score))
        search->best = move;
    board = saved;
}

static int draughts_IsRepeated(Piece *piece, Move *move)
{
    int i;

    for (i = 0; i < HISTORY_SIZE; i++) {
        PlayedMove *played = &history[i];

        if (played->piece && played->piece == move->piece && !played->captured && !move->captured
            && played->x == move->x && played->y == move->y && played->fromX == piece->x && played->fromY == piece->y)
            return 1;
    }
    return 0;
}

static int draughts_IsValidMove(Piece **captured, Piece *piece, int x, int y)
{
    int dx = x - piece->x;
    int dy = y - piece->y;
    int middleX = piece->x + dx / 2;
    int middleY = piece->y + dy / 2;

    if (x >= 0 && x <= BOARD_SIZE - 1 && y >= 0 && y <= BOARD_SIZE - 1) {
        int distance = abs(dx);

        if (distance != abs(dy)) {
            SCENE_SetText(5, 0, "not diagonal: %d, %d", dx, dy);
            return 0;
        }
        if (draughts_GetPiece(x, y)) {
            SCENE_SetText(5, 0, "square not empty: %d, %d", x, y);
            return 0;
        }
        if (piece->type == MAN && draughts_IsBackwards(piece->side, dy)) {
            SCENE_SetText(5, 0, "backwards move: %d, %d", dx, dy);
            return 0;
        }
        switch (distance) {
        case 1:
            *captured = NULL;
            return !draughts_HasJump(piece->side == maxSide);
        case 2: {
            Piece *middle = draughts_GetPiece(middleX, middleY);

            if (!middle) {
                SCENE_SetText(5, 0, "no piece");
                return 0;
            }
            if (middle->side == piece->side) {
                SCENE_SetText(5, 0, "own piece");
                return 0;
            }
            *captured = middle;
            return 1;
        }
        default:
            SCENE_SetText(5, 0, "too far");
            return 0;
        }
    }
    SCENE_SetText(5, 0, "outside board: %d, %d", x, y);
    return 0;
}

static int draughts_IsBackwards(int side, int dy)
{
    switch (side) {
    case BLACK:
        return dy < 0;
    case WHITE:
        return dy > 0;
    default:
        DEBUG_Warning("draughts::is_backwards: invalid side: %d", side);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
        return 0;
    }
}

static int draughts_CountMovable(int side)
{
    int count = 0;
    int i;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece *piece = &board.pieces[i];

        if (piece->side == side && draughts_IsAlive(piece) && draughts_CanMove(piece))
            count++;
    }
    return count;
}

static int draughts_CanMove(Piece *piece)
{
    return draughts_CanMoveFrom(piece, 0);
}

static int draughts_CanMoveFrom(Piece *piece, int jumpsOnly)
{
    int x = piece->x;
    int y = piece->y;
    int forward = piece->side ? -1 : 1;

    if (!jumpsOnly) {
        if (x > 0 && draughts_GetRank(piece) < LAST_RANK && !draughts_GetPiece(x - 1, y + forward))
            return 1;
        if (x < LAST_RANK && draughts_GetRank(piece) < LAST_RANK && !draughts_GetPiece(x + 1, y + forward))
            return 1;
    }
    if (x > 1 && draughts_GetRank(piece) < LAST_RANK - 1 && !draughts_GetPiece(x - 2, y + forward * 2)
        && draughts_GetPiece(x - 1, y + forward) && draughts_GetPiece(x - 1, y + forward)->side != piece->side)
        return 1;
    if (x < LAST_RANK - 1 && draughts_GetRank(piece) < LAST_RANK - 1 && !draughts_GetPiece(x + 2, y + forward * 2)
        && draughts_GetPiece(x + 1, y + forward) && draughts_GetPiece(x + 1, y + forward)->side != piece->side)
        return 1;
    if (piece->type == KING) {
        if (!jumpsOnly) {
            if (x > 0 && draughts_GetRank(piece) > 0 && !draughts_GetPiece(x - 1, y - forward))
                return 1;
            if (x < LAST_RANK && draughts_GetRank(piece) > 0 && !draughts_GetPiece(x + 1, y - forward))
                return 1;
        }
        if (x > 1 && draughts_GetRank(piece) > 1 && !draughts_GetPiece(x - 2, y - forward * 2)
            && draughts_GetPiece(x - 1, y - forward) && draughts_GetPiece(x - 1, y - forward)->side != piece->side)
            return 1;
        if (x < LAST_RANK - 1 && draughts_GetRank(piece) > 1 && !draughts_GetPiece(x + 2, y - forward * 2)
            && draughts_GetPiece(x + 1, y - forward) && draughts_GetPiece(x + 1, y - forward)->side != piece->side)
            return 1;
    }
    return 0;
}

static void draughts_ResetPieceZ(Piece *piece)
{
    SCENE_SetAnimZ(piece->anim, piece->y);
}

static int draughts_CanJumpAgain(void)
{
    Piece *piece = &board.pieces[jumper];

    return draughts_CanMoveFrom(piece, 1);
}

static void draughts_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_MODE:
        if (!moveCount)
            draughts_NextMode();
        break;
    case BUTTON_START:
        if (state == STATE_PLAYER)
            draughts_Think();
        break;
    case BUTTON_RESET:
        draughts_Restart();
        break;
    case BUTTON_EASY:
    case BUTTON_MEDIUM:
    case BUTTON_HARD:
        draughts_PlayRandomSound("click", 1);
        draughts_SetLevel(hotspot - BUTTON_EASY);
        break;
    }
}

static void draughts_NextMode(void)
{
    draughts_SetMode((draughts_GetMode() + 1) % MODE_COUNT);
}

static void draughts_Tick(void)
{
    switch ((int)state) {
    case STATE_THOUGHT:
        /* Only the main thread clears the handle so a restart can always wait for the search. */
        draughts_StopThinking();
        draughts_PrepareMove();
        SCENE_SetAnimZ(thought[0].piece->anim, DRAG_Z);
        draughts_PlayRandomSound("pickup", 2);
        moveStep = 0;
        state = STATE_MOVING;
        break;
    case STATE_MOVING:
        draughts_Animate();
        break;
    }
}

static void draughts_PrepareMove(void)
{
    Board saved = board;
    int i;

    for (i = 0; i < thoughtCount; i++) {
        Move *move = &thought[i];

        draughts_LogMove(move);
        draughts_ValidateBoard();
        draughts_WriteMove(move);
        draughts_MakeMove(move, 0);
        draughts_ValidateBoard();
    }
    board = saved;
}

static void draughts_LogMove(Move *move)
{
    DEBUG_Log("%.3f\t%s %d %d -> %d %d (%s)", move->score, move->piece->anim->name, move->piece->x, move->piece->y,
        move->x, move->y, move->captured ? move->captured->anim->name : "");
}

static void draughts_Animate(void)
{
    int index = moveStep / moveSteps;
    int step = moveStep % moveSteps;

    if (thoughtCount > 0) {
        Piece *piece;

        if (index >= thoughtCount) {
            piece = thought[thoughtCount - 1].piece;
        } else {
            Move *move = &thought[index];
            int x;
            int y;

            piece = move->piece;
            draughts_GetAnimPosition(&x, &y, piece->x, piece->y);
            SCENE_MoveAnim(piece->anim, (move->x - piece->x) * step + x, (move->y - piece->y) * step + y);
            if (step != moveSteps - 1 || draughts_MakeMove(move, 1)) {
                moveStep++;
                return;
            }
        }
        EVENT_SetCursor(NULL);
        draughts_ResetPieceZ(piece);
        draughts_EndTurn();
    }
}

static int draughts_IsAlive(Piece *piece)
{
    if (piece->x >= 0 && piece->y >= 0)
        return 1;
    return 0;
}

static int draughts_IsCloseScore(float best, float score)
{
    if (best - SCORE_MARGIN < score && best + SCORE_MARGIN > score)
        return !EVENT_Random(TIE_CHANCE);
    return 0;
}
