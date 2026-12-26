#include "activities/chess.h"

#include <float.h>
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
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/tooltip.h"

#define BOARD_SIZE 8
#define SIDE_COUNT 2
#define PIECE_COUNT 32
#define SIDE_PIECES (PIECE_COUNT / SIDE_COUNT)
#define PAWN_COUNT 8
#define HISTORY_SIZE 6
#define MODE_COUNT 3
#define STACK_SIZE 0x1000000
#define LAST_RANK (BOARD_SIZE - 1)
#define ANIM_LEFT 198
#define ANIM_TOP 104
#define DRAG_Z 15
#define TEXT_SIZE 64
#define MOVE_SPEED 0.001f
#define REPEAT_PENALTY 10000.0f
#define KING_SCORE 3.0e38f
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
    PAWN,
    BISHOP,
    KNIGHT,
    ROOK,
    QUEEN,
    KING,
    PIECE_TYPES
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
    Move best;
} Search;

typedef struct {
    int type;
    int side;
    int x;
    int y;
    Anim anim;
} Setup;

static int chess_HandleEvent(Event *event);
static void chess_Begin(intptr_t data);
static void chess_FlipBoard(void);
static void chess_SetMode(int mode);
static char *chess_GetModeName(int mode);
static void chess_SetLevel(int level);
static void chess_Reset(void);
static void chess_ResetCaptured(void);
static void chess_DrawCaptured(void);
static void chess_RemoveQueens(void);
static void chess_ResetLog(void);
static void chess_StopThinking(void);
static void chess_AddPiece(int index);
static void chess_SetPiece(int x, int y, Piece *piece);
static void chess_GetAnimPosition(int *x, int *y, int column, int row);
static void chess_GetSquarePosition(int *x, int *y, int column, int row);
static void chess_End(void);
static void chess_MouseDown(int hotspot, int x, int y);
static void chess_BoardMouseDown(int x, int y);
static void chess_PlayRandomSound(char *name, int count);
static void chess_PlaySound(char *name, int index);
static Piece *chess_GetPiece(int x, int y);
static void chess_GetSquare(int *column, int *row, int x, int y);
static void chess_KeyPress(int key);
static int chess_AbortThinking(void);
static int chess_Restart(void);
static void chess_Drop(int hotspot, int x, int y, Anim *anim, Piece *piece);
static void chess_EndTurn(void);
static int chess_IsGameOver(int *checked);
static void chess_ValidateBoard(void);
static int chess_IsAlive(Piece *piece);
static int chess_IsAttacked(Piece *target);
static int chess_CanCapture(Piece *piece, Piece *target);
static int chess_ForwardBy(int side, int y, int distance);
static int chess_IsInPath(Piece *piece, Piece *target, int steps, int count, const Point *directions);
static void chess_MakeMove(Move *move, int draw);
static void chess_PlayMoveSound(char *name, int count, int draw);
static void chess_CountCaptured(int side, int type, int draw);
static void chess_MovePiece(Piece *piece, int x, int y, int draw);
static int chess_GetRank(int side, int y);
static void chess_Capture(Piece *piece, int draw);
static void chess_Remember(Move *move);
static void chess_WriteMove(Move *move);
static float chess_Search(int depth, Move *best, int maximizing);
static float chess_Evaluate(void);
static Unrounded chess_ScorePiece(Piece *piece);
static float chess_GetValue(Piece *piece);
static Unrounded chess_ScorePawn(Piece *piece);
static void chess_SearchPiece(Search *search, Piece *piece);
static void chess_TryMove(Search *search, Piece *piece, int x, int y, Piece *captured);
static int chess_IsRepeated(Piece *piece, Move *move);
static int chess_IsCloseScore(float best, float score);
static void chess_SearchPath(Search *search, Piece *piece, int steps, int count, const Point *directions);
static void chess_GameOver(int winner, int checkmate);
static void chess_Award(int winner, int checkmate);
static int chess_IsHumanWinner(int winner);
static int chess_GetMode(void);
static void chess_Think(void);
static DWORD WINAPI chess_ThinkThread(LPVOID param);
static int chess_IsValidMove(Piece *piece, int x, int y, Piece *captured);
static int chess_IsPieceMove(Piece *piece, int x, int y, Piece *captured);
static int chess_IsForward(int side, int y, int from);
static void chess_ButtonClick(int hotspot, int x, int y);
static void chess_NextMode(void);
static void chess_Tick(void);
static void chess_PrepareMove(void);
static void chess_Animate(void);
static void chess_ResetPieceZ(Piece *piece);
static void chess_LogMove(Move *move);

static const Point bishopMoves[4] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
static const Point knightMoves[8] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
static const Point rookMoves[4] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
static const Point queenMoves[8] = {{0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}};
static const Point kingMoves[8] = {{0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}};

static const int boardLeft = 188;
static const int boardTop = 137;
static const int squareWidth = 54;
static const int squareHeight = 54;
static const int kingIndex[SIDE_COUNT] = {12, 28};
static const Rect whiteCapturedRect = {65, 128, 99, 463};
static const Rect blackCapturedRect = {697, 128, 731, 463};
static const Rect titleRect = {287, 26, 516, 85};
static const float pawnValues[BOARD_SIZE] = {1.0f, 1.1f, 1.2f, 1.3f, 1.3f, 1.2f, 1.1f, 1.0f};

static Setup setups[PIECE_COUNT] = {
    {PAWN, BLACK, 0, 1, {"w_pawn"}},
    {PAWN, BLACK, 1, 1, {"w_pawn"}},
    {PAWN, BLACK, 2, 1, {"w_pawn"}},
    {PAWN, BLACK, 3, 1, {"w_pawn"}},
    {PAWN, BLACK, 4, 1, {"w_pawn"}},
    {PAWN, BLACK, 5, 1, {"w_pawn"}},
    {PAWN, BLACK, 6, 1, {"w_pawn"}},
    {PAWN, BLACK, 7, 1, {"w_pawn"}},
    {ROOK, BLACK, 0, 0, {"w_rook"}},
    {KNIGHT, BLACK, 1, 0, {"w_knight"}},
    {BISHOP, BLACK, 2, 0, {"w_bishop"}},
    {QUEEN, BLACK, 3, 0, {"w_queen"}},
    {KING, BLACK, 4, 0, {"w_king"}},
    {BISHOP, BLACK, 5, 0, {"w_bishop"}},
    {KNIGHT, BLACK, 6, 0, {"w_knight"}},
    {ROOK, BLACK, 7, 0, {"w_rook"}},
    {PAWN, WHITE, 0, 6, {"b_pawn"}},
    {PAWN, WHITE, 1, 6, {"b_pawn"}},
    {PAWN, WHITE, 2, 6, {"b_pawn"}},
    {PAWN, WHITE, 3, 6, {"b_pawn"}},
    {PAWN, WHITE, 4, 6, {"b_pawn"}},
    {PAWN, WHITE, 5, 6, {"b_pawn"}},
    {PAWN, WHITE, 6, 6, {"b_pawn"}},
    {PAWN, WHITE, 7, 6, {"b_pawn"}},
    {ROOK, WHITE, 0, 7, {"b_rook"}},
    {KNIGHT, WHITE, 1, 7, {"b_knight"}},
    {BISHOP, WHITE, 2, 7, {"b_bishop"}},
    {QUEEN, WHITE, 3, 7, {"b_queen"}},
    {KING, WHITE, 4, 7, {"b_king"}},
    {BISHOP, WHITE, 5, 7, {"b_bishop"}},
    {KNIGHT, WHITE, 6, 7, {"b_knight"}},
    {ROOK, WHITE, 7, 7, {"b_rook"}},
};

static Anim queens[SIDE_COUNT][PAWN_COUNT] = {
    {{"w_queen"}, {"w_queen"}, {"w_queen"}, {"w_queen"}, {"w_queen"}, {"w_queen"}, {"w_queen"}, {"w_queen"}},
    {{"b_queen"}, {"b_queen"}, {"b_queen"}, {"b_queen"}, {"b_queen"}, {"b_queen"}, {"b_queen"}, {"b_queen"}}};
static Anim sound = {" ", 1};
static Tooltip tooltips[] = {
    {BUTTON_EASY, "chess:EASY"},
    {BUTTON_MEDIUM, "chess:MEDIUM"},
    {BUTTON_HARD, "chess:HARD"},
    {-1},
};
static int sideColors[SIDE_COUNT] = {BLACK, WHITE};
static int depth = 3;
static int minSide = WHITE;

Scene CHESS_scene = {SCENE_ACTIVITY, "chess", "intent", "chess:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    chess_HandleEvent, 0};

static Board board;
static PlayedMove history[HISTORY_SIZE];
static int captured[SIDE_COUNT][PIECE_TYPES];
static Move moving;
static Move thought;
static int historyNext;
static SHARED int state;
static DWORD threadId;
static SHARED HANDLE thread;
static Font smallFont;
static Font largeFont;
static Anim title;
static Anim whiteCaptured;
static Anim blackCaptured;
static int moveCount;
static int moveTime;
static FILE *logFile;
static int players[SIDE_COUNT];
static int turn;
static int maxSide;

static int chess_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        chess_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        chess_End();
        break;
    case EVENT_MOUSE_DOWN:
        chess_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        if (moveCount
            && (event->hotspot == BUTTON_EASY || event->hotspot == BUTTON_MEDIUM || event->hotspot == BUTTON_HARD))
            return 1;
        break;
    case EVENT_BUTTON_CLICK:
        chess_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DROP:
        chess_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, (Piece *)event->dragData);
        break;
    case EVENT_KEY_PRESS:
        chess_KeyPress(event->position);
        break;
    case EVENT_TICK:
        chess_Tick();
        break;
    }
    return 0;
}

static void chess_Begin(intptr_t data)
{
    MUSIC_Stop();
    chess_FlipBoard();
    TOOLTIP_Begin(tooltips);
    BITFONT_Load(&smallFont, "Amerigo BT_14_");
    BITFONT_Load(&largeFont, "Amerigo BT_18_");
    BUTTON_Init();
    BUTTON_SetFont(&smallFont);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_MODE, 12, 554, NULL, "button1_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_START, 699, 497, NULL, "button2_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_RESET, 700, 548, NULL, "button2_1", NULL, NULL, LANGUAGE_GetText("chess:RESET"), NULL, 0);
    BUTTON_CreateRadio(BUTTON_GROUP_LEVEL, BUTTON_EASY, 15, 502, NULL, "level_1", NULL, NULL,
        LANGUAGE_GetText("chess:LETTER_EASY"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(BUTTON_GROUP_LEVEL, BUTTON_MEDIUM, 48, 502, NULL, "level_1", NULL, NULL,
        LANGUAGE_GetText("chess:LETTER_MEDIUM"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(BUTTON_GROUP_LEVEL, BUTTON_HARD, 81, 502, NULL, "level_1", NULL, NULL,
        LANGUAGE_GetText("chess:LETTER_HARD"), NULL, BUTTON_TRANSPARENT);
    chess_SetMode(MODE_ONE_PLAYER);
    LABEL_CreateText(&title, (Rect *)&titleRect, 1, &largeFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&blackCaptured, (Rect *)&blackCapturedRect, 1);
    LABEL_CreateInRect(&whiteCaptured, (Rect *)&whiteCapturedRect, 1);
    chess_Reset();
    BUTTON_SetState(BUTTON_MEDIUM, BUTTON_PRESSED);
    chess_SetLevel(1);
}

static void chess_FlipBoard(void)
{
    Rect rect = {188, 138, 617, 568};
    Point size;
    Surface *part;
    Surface *flipped;

    RECT_GetSize(&rect, &size.x, &size.y);
    part = DRAW_CreateSurface(size.x + 1, size.y + 1);
    DRAW_BltRect(part, SCENE_GetBackdrop(), rect.left, rect.top, 0, 0, size.x, size.y, 0);
    flipped = DRAW_TransformSurface(part, 1);
    DRAW_BltRect(SCENE_GetBackdrop(), flipped, 0, 0, rect.left, rect.top, size.x, size.y, 0);
    WINDRAW_DestroySurface(part);
    WINDRAW_DestroySurface(flipped);
}

static void chess_SetMode(int mode)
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
    BUTTON_SetProperty(BUTTON_MODE, BUTTON_TEXT, chess_GetModeName(mode));
    BUTTON_SetProperty(BUTTON_START, BUTTON_TEXT,
        mode != MODE_DEMO ? LANGUAGE_GetText("chess:HINT") : LANGUAGE_GetText("chess:START"));
}

static char *chess_GetModeName(int mode)
{
    switch (mode) {
    case MODE_ONE_PLAYER:
        return LANGUAGE_GetText("chess:1PLAYER");
    case MODE_TWO_PLAYERS:
        return LANGUAGE_GetText("chess:2PLAYER");
    case MODE_DEMO:
        return LANGUAGE_GetText("chess:DEMO");
    default:
        return LANGUAGE_GetText("chess:UNKNOWN");
    }
}

static void chess_SetLevel(int level)
{
    depth = level + 2;
}

static void chess_Reset(void)
{
    int i;

    chess_StopThinking();
    memset(&board, 0, sizeof(board));
    memset(history, 0, sizeof(history));
    historyNext = 0;
    for (i = 0; i < PIECE_COUNT; i++)
        chess_AddPiece(i);
    chess_RemoveQueens();
    chess_ResetCaptured();
    chess_ResetLog();
    turn = WHITE;
    state = STATE_PLAYER;
    moveCount = 0;
}

static void chess_ResetCaptured(void)
{
    memset(captured, 0, sizeof(captured));
    chess_DrawCaptured();
}

static void chess_DrawCaptured(void)
{
    int rows[PIECE_TYPES] = {4, 1, 2, 3, 0, -1};
    int i;
    int j;

    for (i = 0; i < SIDE_COUNT; i++) {
        const Rect *rect;
        Anim *label;
        Point size;

        if (i == BLACK) {
            rect = &blackCapturedRect;
            label = &blackCaptured;
        } else {
            rect = &whiteCapturedRect;
            label = &whiteCaptured;
        }
        RECT_GetSize((Rect *)rect, &size.x, &size.y);
        size.y /= PIECE_TYPES - 1;
        LABEL_Clear(label);
        for (j = 0; j < PIECE_TYPES - 1; j++) {
            Rect cell;

            RECT_Make(&cell, 0, rows[j] * size.y, size.x, size.y);
            DRAW_PrintInRect(label->surface, &cell, ALIGN_CENTER | ALIGN_MIDDLE, &smallFont, 0, "%d", captured[i][j]);
        }
        LABEL_Invalidate(label);
    }
}

static void chess_RemoveQueens(void)
{
    int i;
    int j;

    for (i = 0; i < SIDE_COUNT; i++) {
        for (j = 0; j < PAWN_COUNT; j++) {
            if (SCENE_IsAdded(&queens[i][j]))
                SCENE_RemoveAnim(&queens[i][j]);
        }
    }
}

static void chess_ResetLog(void)
{
    int logging;

    if (logFile)
        fclose(logFile);
    logFile = NULL;
    if (CONFIG_GetInt("Debug Log", &logging) && logging) {
        logFile = fopen("c:/chess.log", "at");
        if (!logFile)
            DEBUG_Warning("chess_ResetLog: unable to create log file");
    }
    if (logFile)
        fprintf(logFile, "\nBegin game\n\n");
}

static void chess_StopThinking(void)
{
    if (thread) {
        TerminateThread(thread, 1);
        thread = NULL;
    }
}

static void chess_AddPiece(int index)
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
    chess_SetPiece(piece->x, piece->y, piece);
    chess_GetAnimPosition(&x, &y, piece->x, piece->y);
    SCENE_AddAnim(anim, x, y, piece->y);
}

static void chess_SetPiece(int x, int y, Piece *piece)
{
    if (x < 0 || x > BOARD_SIZE - 1 || y < 0 || y > BOARD_SIZE - 1) {
        DEBUG_Warning("chess::set_piece(%d,%d,...): index out of range", x, y);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    board.squares[y][x] = piece;
}

static void chess_GetAnimPosition(int *x, int *y, int column, int row)
{
    chess_GetSquarePosition(x, y, column, row);
    if (x)
        *x += ANIM_LEFT - boardLeft;
    if (y)
        *y += ANIM_TOP - boardTop;
}

static void chess_GetSquarePosition(int *x, int *y, int column, int row)
{
    if (x)
        *x = column * squareWidth + boardLeft;
    if (y)
        *y = row * squareHeight + boardTop;
}

static void chess_End(void)
{
    chess_StopThinking();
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

static void chess_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_BOARD:
        chess_BoardMouseDown(x, y);
        break;
    }
}

static void chess_BoardMouseDown(int x, int y)
{
    int column;
    int row;

    if (state != STATE_PLAYER) {
        SCENE_SetText(4, RED, "not your turn!");
        return;
    }
    chess_GetSquare(&column, &row, x, y);
    if (column >= 0 && column <= BOARD_SIZE - 1 && row >= 0 && row <= BOARD_SIZE - 1) {
        Piece *piece = chess_GetPiece(column, row);

        if (piece)
            SCENE_SetText(1, RED, "chess::mouse_down: square %d, %d, Piece: %s", column, row, piece->anim->name);
        else
            SCENE_SetText(1, RED, "chess::mouse_down: square %d, %d", column, row);
        if (!piece) {
            SCENE_SetText(3, MAGENTA, "no piece!");
        } else if (piece->side != sideColors[turn]) {
            SCENE_SetText(3, MAGENTA, "attempt to move opponent's piece!");
        } else {
            chess_PlayRandomSound("pickup", 2);
            SCENE_SetAnimZ(piece->anim, DRAG_Z);
            EVENT_BeginDrag(piece->anim, (intptr_t)piece);
        }
    } else {
        SCENE_SetText(3, MAGENTA, "outside board!");
    }
}

static void chess_PlayRandomSound(char *name, int count)
{
    chess_PlaySound(name, EVENT_Random(count));
}

static void chess_PlaySound(char *name, int index)
{
    sprintf(sound.name, "%s %d", name, index + 1);
    SCENE_PlayAnimClone(&sound);
}

static Piece *chess_GetPiece(int x, int y)
{
    if (x < 0 || x > BOARD_SIZE - 1 || y < 0 || y > BOARD_SIZE - 1) {
        DEBUG_Warning("chess::get_piece(%d,%d): index out of range", x, y);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    return board.squares[y][x];
}

static void chess_GetSquare(int *column, int *row, int x, int y)
{
    if (column)
        *column = (x - boardLeft) / squareWidth;
    if (row)
        *row = (y - boardTop) / squareHeight;
}

static void chess_KeyPress(int key)
{
    switch (key) {
    case VK_PAUSE:
    case VK_ESCAPE:
    case 'P':
    case VK_F5:
        break;
    default:
        chess_AbortThinking();
    }
}

static int chess_AbortThinking(void)
{
    if (MOUSE_GetMode() != CURSOR_MODE_WAIT)
        return 0;
    return chess_Restart();
}

static int chess_Restart(void)
{
    int mode = MOUSE_GetMode();

    MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
    if (state != STATE_OVER
        && MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("chess:ABORT"), MSGDLG_YES | MSGDLG_NO)
            != MSGDLG_YES) {
        MOUSE_SetMode(mode);
        return 0;
    }
    chess_Reset();
    return 1;
}

static void chess_Drop(int hotspot, int x, int y, Anim *anim, Piece *piece)
{
    int column;
    int row;
    Piece *target;

    if (hotspot != HOTSPOT_BOARD) {
        DEBUG_Log("chess::drag_end: outside board");
        SCENE_SetText(3, RED, "outside board!");
        EVENT_CancelDrop();
        chess_ResetPieceZ(piece);
        return;
    }
    chess_GetSquare(&column, &row, x, y);
    if (column == piece->x && row == piece->y) {
        EVENT_CancelDrop();
        chess_ResetPieceZ(piece);
        return;
    }
    DEBUG_Log("chess::drag_end: %d %d", column, row);
    if (column >= 0 && column <= BOARD_SIZE - 1 && row >= 0 && row <= BOARD_SIZE - 1) {
        target = chess_GetPiece(column, row);
        if (target)
            SCENE_SetText(1, RED, "chess::drag_end: square %d, %d, piece: %s", column, row, target->anim->name);
        else
            SCENE_SetText(1, RED, "chess::drag_end: square %d, %d", column, row);
        if (!chess_IsValidMove(piece, column, row, target)) {
            DEBUG_Log("chess::drag_end: invalid move");
            SCENE_SetText(3, MAGENTA, "invalid move!");
            EVENT_CancelDrop();
            chess_ResetPieceZ(piece);
            chess_PlayRandomSound("wrong", 1);
        } else {
            Move move;

            chess_ValidateBoard();
            move.piece = piece;
            move.x = column;
            move.y = row;
            move.captured = target;
            move.score = 0.0f;
            chess_LogMove(&move);
            chess_WriteMove(&move);
            chess_MakeMove(&move, 1);
            chess_ResetPieceZ(piece);
            chess_ValidateBoard();
            chess_EndTurn();
        }
    } else {
        DEBUG_Log("chess::drag_end: outside board");
        SCENE_SetText(3, MAGENTA, "outside board!");
        EVENT_CancelDrop();
        chess_ResetPieceZ(piece);
    }
}

static void chess_EndTurn(void)
{
    int mover = turn;
    int checked;

    moveCount++;
    turn = (turn + 1) % SIDE_COUNT;
    if (chess_IsGameOver(&checked)) {
        chess_GameOver(mover, checked);
        return;
    }
    if (checked) {
        switch (mover) {
        case BLACK:
            chess_PlayRandomSound("wcheck", 3);
            break;
        case WHITE:
            chess_PlayRandomSound("bcheck", 5);
            break;
        }
    }
    switch (players[turn]) {
    case PLAYER_HUMAN:
        state = STATE_PLAYER;
        break;
    case PLAYER_COMPUTER:
        chess_Think();
        break;
    }
}

static int chess_IsGameOver(int *checked)
{
    Move move;
    int maximizing = turn == BLACK;
    int color = sideColors[turn];

    *checked = chess_IsAttacked(&board.pieces[kingIndex[color]]);
    chess_ValidateBoard();
    chess_Search(1, &move, maximizing);
    chess_ValidateBoard();
    return !move.piece;
}

static void chess_ValidateBoard(void)
{
    int i;
    int x;
    int y;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece *piece = &board.pieces[i];

        if (chess_IsAlive(piece)) {
            Piece *other = chess_GetPiece(piece->x, piece->y);

            if (other != piece) {
                DEBUG_Warning("chess::validate_board: %s at %d %d but square contains %s", piece->anim->name, piece->x,
                    piece->y, other ? other->anim->name : "nothing");
                DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
            }
        }
    }
    for (y = 0; y < BOARD_SIZE; y++) {
        for (x = 0; x < BOARD_SIZE; x++) {
            Piece *piece = chess_GetPiece(x, y);

            if (piece && (piece->x != x || piece->y != y)) {
                DEBUG_Warning("chess::validate_board: %d %d contains %s but piece is at %d %d", x, y, piece->anim->name,
                    piece->x, piece->y);
                DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
            }
        }
    }
}

static int chess_IsAlive(Piece *piece)
{
    if (piece->x >= 0 && piece->y >= 0)
        return 1;
    return 0;
}

static int chess_IsAttacked(Piece *target)
{
    int i;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece *piece = &board.pieces[i];

        if (piece->side != target->side && chess_IsAlive(piece) && chess_CanCapture(piece, target))
            return 1;
    }
    return 0;
}

static int chess_CanCapture(Piece *piece, Piece *target)
{
    int x = piece->x;
    int y = piece->y;

    switch (piece->type) {
    case PAWN:
        if (y < 1 || y > LAST_RANK - 1) {
            DEBUG_Warning("chess::can_check: invalid rank for pawn: %d", y);
            DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
        }
        if (x > 0 && chess_GetPiece(x - 1, chess_ForwardBy(piece->side, y, 1)) == target)
            return 1;
        if (x < BOARD_SIZE - 1 && chess_GetPiece(x + 1, chess_ForwardBy(piece->side, y, 1)) == target)
            return 1;
        break;
    case BISHOP:
        return chess_IsInPath(piece, target, 8, 4, bishopMoves);
    case KNIGHT:
        return chess_IsInPath(piece, target, 1, 8, knightMoves);
    case ROOK:
        return chess_IsInPath(piece, target, 8, 4, rookMoves);
    case QUEEN:
        return chess_IsInPath(piece, target, 8, 8, queenMoves);
    case KING:
        return chess_IsInPath(piece, target, 1, 8, kingMoves);
    default:
        DEBUG_Warning("chess::can_check: invalid type: %d", piece->type);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    return 0;
}

static int chess_ForwardBy(int side, int y, int distance)
{
    switch (side) {
    case BLACK:
        distance = y + distance;
        break;
    case WHITE:
        distance = y - distance;
        break;
    default:
        DEBUG_Warning("chess::forward_by: invalid side: %d", side);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
        return 0;
    }
    return distance;
}

static int chess_IsInPath(Piece *piece, Piece *target, int steps, int count, const Point *directions)
{
    int x = piece->x;
    int y = piece->y;
    int i;
    int j;

    for (i = 0; i < count; i++) {
        for (j = 1; j <= steps; j++) {
            int column = j * directions[i].x + x;
            int row = j * directions[i].y + y;
            Piece *other;

            if (column < 0 || column > BOARD_SIZE - 1 || row < 0 || row > BOARD_SIZE - 1)
                break;
            other = chess_GetPiece(column, row);
            if (other) {
                if (other == target)
                    return 1;
                break;
            }
        }
    }
    return 0;
}

static void chess_MakeMove(Move *move, int draw)
{
    if (draw)
        chess_Remember(move);
    if (move->captured) {
        chess_Capture(move->captured, draw);
        chess_PlayMoveSound("fall", 4, draw);
        chess_CountCaptured(move->captured->side, move->captured->type, draw);
    } else {
        chess_PlayMoveSound("down", 3, draw);
    }
    chess_MovePiece(move->piece, move->x, move->y, draw);
}

static void chess_PlayMoveSound(char *name, int count, int draw)
{
    if (draw)
        chess_PlayRandomSound(name, count);
}

static void chess_CountCaptured(int side, int type, int draw)
{
    if (draw) {
        captured[side][type]++;
        chess_DrawCaptured();
    }
}

static void chess_MovePiece(Piece *piece, int x, int y, int draw)
{
    chess_SetPiece(piece->x, piece->y, NULL);
    piece->x = x;
    piece->y = y;
    if (piece->type == PAWN && chess_GetRank(piece->side, y) == LAST_RANK) {
        piece->type = QUEEN;
        if (draw) {
            Anim *queen = &queens[piece->side][piece - board.pieces - piece->side * SIDE_PIECES];

            SCENE_RemoveAnim(piece->anim);
            queen->visible = 1;
            queen->transparent = 1;
            piece->anim = queen;
            SCENE_AddAnim(queen, -1, -1, 0);
        }
    }
    chess_SetPiece(x, y, piece);
    if (draw) {
        int screenX;
        int screenY;

        chess_GetAnimPosition(&screenX, &screenY, x, y);
        SCENE_MoveAnim(piece->anim, screenX, screenY);
        SCENE_SetAnimZ(piece->anim, y);
    }
}

static int chess_GetRank(int side, int y)
{
    switch (side) {
    case BLACK:
        return y;
    case WHITE:
        return LAST_RANK - y;
    default:
        DEBUG_Warning("chess::y_rank: invalid side: %d", side);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
        return 0;
    }
}

static void chess_Capture(Piece *piece, int draw)
{
    chess_SetPiece(piece->x, piece->y, NULL);
    piece->x = -1;
    piece->y = -1;
    if (draw)
        SCENE_RemoveAnim(piece->anim);
}

static void chess_Remember(Move *move)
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

static void chess_WriteMove(Move *move)
{
    if (logFile)
        fprintf(logFile, "%s %d %d -> %d %d (%s)\n", move->piece->anim->name, move->piece->x, move->piece->y, move->x,
            move->y, move->captured ? move->captured->anim->name : "");
}

static float chess_Search(int depth, Move *best, int maximizing)
{
    int side = maximizing ? maxSide : minSide;
    Search search;
    int i;

    if (!depth)
        return chess_Evaluate();
    search.depth = depth;
    search.maximizing = maximizing;
    search.best.piece = NULL;
    search.best.x = -1;
    search.best.y = -1;
    search.best.captured = NULL;
    search.best.score = -FLT_MAX;
    if (!maximizing)
        search.best.score = FLT_MAX;
    for (i = 0; i < PIECE_COUNT; i++) {
        Piece *piece = &board.pieces[i];

        if (piece->side == side && chess_IsAlive(piece))
            chess_SearchPiece(&search, piece);
    }
    if (best)
        *best = search.best;
    return search.best.score;
}

static float chess_Evaluate(void)
{
    float score = 0.0f;
    int i;

    for (i = 0; i < PIECE_COUNT; i++)
        score += chess_ScorePiece(&board.pieces[i]);
    if (!chess_IsAlive(&board.pieces[kingIndex[minSide]]))
        return KING_SCORE;
    if (!chess_IsAlive(&board.pieces[kingIndex[maxSide]]))
        return -KING_SCORE;
    return score;
}

static Unrounded chess_ScorePiece(Piece *piece)
{
    Unrounded value;

    if (!chess_IsAlive(piece))
        return 0.0f;
    value = chess_GetValue(piece);
    value *= chess_GetRank(piece->side, piece->y) * 0.2f + 1.0f;
    if (piece->type == PAWN)
        value = (float)value + chess_ScorePawn(piece);
    if (piece->side == minSide)
        value = -value;
    return value;
}

static float chess_GetValue(Piece *piece)
{
    if (piece) {
        switch (piece->type) {
        case PAWN:
            return pawnValues[piece->x];
        case BISHOP:
        case KNIGHT:
            return 4.0f;
        case ROOK:
            return 5.0f;
        case QUEEN:
            return 9.9f;
        case KING:
            return 1.0f;
        default:
            DEBUG_Warning("chess::piece_value: invalid type: %d", piece->type);
            DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
        }
    }
    return 0.0f;
}

static Unrounded chess_ScorePawn(Piece *piece)
{
    int left = piece->x - 1;
    Unrounded score = 0.0f;
    int right = piece->x + 1;
    int y = chess_ForwardBy(piece->side, piece->y, 1);

    if (y >= 0 && y <= BOARD_SIZE - 1) {
        if (left >= 0)
            score = chess_GetValue(chess_GetPiece(left, y));
        if (right <= BOARD_SIZE - 1)
            score += chess_GetValue(chess_GetPiece(right, y));
        return score;
    }
    return 0.0f;
}

static void chess_SearchPiece(Search *search, Piece *piece)
{
    int side = piece->side;
    int x = piece->x;
    int y = piece->y;
    int rank = chess_GetRank(side, y);
    int ahead = chess_ForwardBy(side, y, 1);
    int twoAhead = chess_ForwardBy(side, y, 2);

    switch (piece->type) {
    case PAWN:
        if (y >= 1 && y <= LAST_RANK - 1) {
            if (!chess_GetPiece(x, ahead))
                chess_TryMove(search, piece, x, ahead, NULL);
            if (rank == 1 && !chess_GetPiece(x, ahead) && !chess_GetPiece(x, twoAhead))
                chess_TryMove(search, piece, x, twoAhead, NULL);
            if (x > 0 && chess_GetPiece(x - 1, ahead) && chess_GetPiece(x - 1, ahead)->side != side)
                chess_TryMove(search, piece, x - 1, ahead, chess_GetPiece(x - 1, ahead));
            if (x < BOARD_SIZE - 1 && chess_GetPiece(x + 1, ahead) && chess_GetPiece(x + 1, ahead)->side != side)
                chess_TryMove(search, piece, x + 1, ahead, chess_GetPiece(x + 1, ahead));
        } else {
            DEBUG_Warning("chess::all_valid_moves: invalid rank for pawn: %d", y);
        }
        break;
    case BISHOP:
        chess_SearchPath(search, piece, 8, 4, bishopMoves);
        break;
    case KNIGHT:
        chess_SearchPath(search, piece, 1, 8, knightMoves);
        break;
    case ROOK:
        chess_SearchPath(search, piece, 8, 4, rookMoves);
        break;
    case QUEEN:
        chess_SearchPath(search, piece, 8, 8, queenMoves);
        break;
    case KING:
        chess_SearchPath(search, piece, 1, 8, kingMoves);
        break;
    default:
        DEBUG_Warning("chess::all_valid_moves: invalid type: %d", piece->type);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
}

static void chess_TryMove(Search *search, Piece *piece, int x, int y, Piece *captured)
{
    Piece *king = &board.pieces[kingIndex[piece->side]];
    Piece original = *piece;
    Move move;
    Board saved;

    move.piece = piece;
    move.x = x;
    saved = board;
    move.y = y;
    move.captured = captured;
    chess_MakeMove(&move, 0);
    if (!chess_IsAttacked(king)) {
        move.score = chess_Search(search->depth - 1, NULL, !search->maximizing);
        if (chess_IsRepeated(&original, &move))
            move.score += search->maximizing ? -REPEAT_PENALTY : REPEAT_PENALTY;
        if ((search->maximizing ? search->best.score < move.score : search->best.score > move.score)
            || chess_IsCloseScore(search->best.score, move.score))
            search->best = move;
    }
    board = saved;
}

static int chess_IsRepeated(Piece *piece, Move *move)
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

static int chess_IsCloseScore(float best, float score)
{
    if (best - SCORE_MARGIN < score && best + SCORE_MARGIN > score)
        return !EVENT_Random(TIE_CHANCE);
    return 0;
}

static void chess_SearchPath(Search *search, Piece *piece, int steps, int count, const Point *directions)
{
    Point from;
    int i;
    int j;

    from.x = piece->x;
    from.y = piece->y;
    for (i = 0; i < count; i++) {
        for (j = 1; j <= steps; j++) {
            int column = j * directions[i].x + from.x;
            int row = j * directions[i].y + from.y;
            Piece *other;

            if (column < 0 || column > BOARD_SIZE - 1 || row < 0 || row > BOARD_SIZE - 1)
                break;
            other = chess_GetPiece(column, row);
            if (!other) {
                chess_TryMove(search, piece, column, row, NULL);
            } else {
                if (other->side != piece->side)
                    chess_TryMove(search, piece, column, row, other);
                break;
            }
        }
    }
}

static void chess_GameOver(int winner, int checkmate)
{
    char text[TEXT_SIZE];
    char *name;

    name = winner == BLACK ? LANGUAGE_GetText("chess:BLACK") : LANGUAGE_GetText("chess:WHITE");
    sprintf(text, checkmate ? LANGUAGE_GetText("chess:CHECKMATE") : LANGUAGE_GetText("chess:STALEMATE"), name);
    SCENE_SetText(5, RED, "%s", text);
    if (logFile)
        fprintf(logFile, "%s\n", text);
    EVENT_SetCursor(NULL);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), text, MSGDLG_OK);
    chess_Award(winner, checkmate);
    state = STATE_OVER;
}

static void chess_Award(int winner, int checkmate)
{
    int won = 0;

    if (checkmate && chess_IsHumanWinner(winner)) {
        int level;

        PROFILE_GetSectionData(0, &won, sizeof(won));
        level = depth - 1;
        if (level > won) {
            AWARDDLG_ShowGameWon(level - 1, level - won);
            PROFILE_SetSectionData(0, &level, sizeof(level));
        }
    }
}

static int chess_IsHumanWinner(int winner)
{
    if (chess_GetMode() != MODE_ONE_PLAYER)
        return 0;
    return players[winner] == PLAYER_HUMAN;
}

static int chess_GetMode(void)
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

static void chess_Think(void)
{
    state = STATE_THINKING;
    EVENT_SetCursor(CURSOR_wait);
    thread = CreateThread(NULL, STACK_SIZE, chess_ThinkThread, NULL, 0, &threadId);
    if (!thread)
        chess_ThinkThread(NULL);
}

static DWORD WINAPI chess_ThinkThread(LPVOID param)
{
    Board saved = board;
    int maximizing = turn == BLACK;

    chess_ValidateBoard();
    chess_Search(depth, &thought, maximizing);
    chess_ValidateBoard();
    board = saved;
    state = STATE_THOUGHT;
    return 0;
}

static int chess_IsValidMove(Piece *piece, int x, int y, Piece *captured)
{
    Piece *king = &board.pieces[kingIndex[piece->side]];
    Board saved;
    int attacked;

    if (captured) {
        if (captured->side == sideColors[turn]) {
            SCENE_SetText(3, MAGENTA, "attempt to take own piece: %s", captured->anim->name);
            return 0;
        }
        if (captured->type == KING) {
            SCENE_SetText(3, MAGENTA, "attempt to take king!");
            return 0;
        }
    }
    if (!chess_IsPieceMove(piece, x, y, captured))
        return 0;
    saved = board;
    if (captured)
        chess_Capture(captured, 0);
    chess_MovePiece(piece, x, y, 0);
    chess_ValidateBoard();
    attacked = chess_IsAttacked(king);
    board = saved;
    return !attacked;
}

static int chess_IsPieceMove(Piece *piece, int x, int y, Piece *captured)
{
    int side = piece->side;
    int fromX = piece->x;
    int fromY = piece->y;
    int rank = chess_GetRank(side, fromY);
    int ahead = chess_ForwardBy(side, fromY, 1);
    int twoAhead = chess_ForwardBy(side, fromY, 2);

    switch (piece->type) {
    case PAWN:
        if (!chess_IsForward(side, y, fromY))
            return 0;
        if (chess_IsForward(side, y, twoAhead))
            return 0;
        if (rank != 1 && chess_IsForward(side, y, ahead))
            return 0;
        if (y == twoAhead && chess_GetPiece(x, ahead))
            return 0;
        if (captured)
            return abs(x - fromX) == 1 && y == ahead;
        return x == fromX;
    case BISHOP: {
        int stepX;
        int stepY;

        if (abs(x - fromX) != abs(y - fromY))
            return 0;
        stepX = SIGN(x - fromX);
        stepY = SIGN(y - fromY);
        for (;;) {
            fromX += stepX;
            fromY += stepY;
            if (fromX == x && fromY == y)
                return 1;
            if (chess_GetPiece(fromX, fromY))
                return 0;
        }
    }
    case KNIGHT:
        if ((abs(x - fromX) == 2 && abs(y - fromY) == 1) || (abs(x - fromX) == 1 && abs(y - fromY) == 2))
            return 1;
        break;
    case ROOK:
        if (x == fromX) {
            int step = SIGN(y - fromY);

            for (fromY += step; fromY != y; fromY += step) {
                if (chess_GetPiece(x, fromY))
                    return 0;
            }
            return 1;
        }
        if (y == fromY) {
            int step = SIGN(x - fromX);

            for (fromX += step; fromX != x; fromX += step) {
                if (chess_GetPiece(fromX, y))
                    return 0;
            }
            return 1;
        }
        break;
    case QUEEN: {
        int stepX;
        int stepY;

        if (x != fromX && y != fromY && abs(x - fromX) != abs(y - fromY))
            return 0;
        stepX = SIGN(x - fromX);
        stepY = SIGN(y - fromY);
        for (fromX += stepX, fromY += stepY; fromX != x || fromY != y; fromX += stepX, fromY += stepY) {
            if (chess_GetPiece(fromX, fromY))
                return 0;
        }
        return 1;
    }
    case KING:
        if (abs(x - fromX) > 1 || abs(y - fromY) > 1)
            return 0;
        return 1;
    default:
        DEBUG_Warning("chess::is_valid_move_1: invalid type: %d", piece->type);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    return 0;
}

static int chess_IsForward(int side, int y, int from)
{
    switch (side) {
    case BLACK:
        return y > from;
    case WHITE:
        return y < from;
    default:
        DEBUG_Warning("chess::forward_of: invalid side: %d", side);
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
        return 0;
    }
}

static void chess_ButtonClick(int hotspot, int x, int y)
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
            chess_NextMode();
        break;
    case BUTTON_START:
        if (state == STATE_PLAYER)
            chess_Think();
        break;
    case BUTTON_RESET:
        chess_Restart();
        break;
    case BUTTON_EASY:
    case BUTTON_MEDIUM:
    case BUTTON_HARD:
        chess_PlayRandomSound("click", 1);
        chess_SetLevel(hotspot - BUTTON_EASY);
        break;
    }
}

static void chess_NextMode(void)
{
    chess_SetMode((chess_GetMode() + 1) % MODE_COUNT);
}

static void chess_Tick(void)
{
    switch ((int)state) {
    case STATE_THOUGHT:
        /* Only the main thread clears the handle so a restart can always wait for the search. */
        chess_StopThinking();
        chess_PrepareMove();
        SCENE_SetAnimZ(moving.piece->anim, DRAG_Z);
        chess_PlayRandomSound("pickup", 2);
        moveTime = EVENT_GetTime();
        state = STATE_MOVING;
        break;
    case STATE_MOVING:
        chess_Animate();
        break;
    }
}

static void chess_PrepareMove(void)
{
    Board saved = board;

    if (!thought.piece) {
        chess_ValidateBoard();
        chess_Search(1, &thought, turn == BLACK);
        chess_ValidateBoard();
        DEBUG_Log("last_move.piece == NULL; needed to reevaluate move with 1 level (score %.2f)", thought.score);
    }
    chess_LogMove(&thought);
    chess_ValidateBoard();
    chess_WriteMove(&thought);
    chess_MakeMove(&thought, 0);
    chess_ValidateBoard();
    board = saved;
    moving = thought;
}

static void chess_Animate(void)
{
    Piece *piece = moving.piece;
    Point from;
    Point to;
    int width;
    int height;
    float progress;
    Point position;

    chess_GetAnimPosition(&from.x, &from.y, piece->x, piece->y);
    chess_GetAnimPosition(&to.x, &to.y, moving.x, moving.y);
    width = to.x - from.x;
    height = to.y - from.y;
    progress = (EVENT_GetTime() - moveTime) * MOVE_SPEED;
    position.x = (int)(width * progress) + from.x;
    position.y = (int)(height * progress) + from.y;
    SCENE_MoveAnim(piece->anim, position.x, position.y);
    if (progress >= 1.0f) {
        chess_ValidateBoard();
        chess_MakeMove(&moving, 1);
        chess_ValidateBoard();
        EVENT_SetCursor(NULL);
        chess_ResetPieceZ(piece);
        chess_EndTurn();
    }
}

static void chess_ResetPieceZ(Piece *piece)
{
    SCENE_SetAnimZ(piece->anim, piece->y);
}

static void chess_LogMove(Move *move)
{
    DEBUG_Log("%.3f\t%s %d %d -> %d %d (%s)", move->score, move->piece->anim->name, move->piece->x, move->piece->y,
        move->x, move->y, move->captured ? move->captured->anim->name : "");
}
