#include "activities/sliding.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "activities/activity.h"
#include "activities/jigsaw.h"
#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/listdlg.h"
#include "engine/animseq.h"
#include "engine/array.h"
#include "engine/bitfont.h"
#include "engine/debug.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"

#define MAX_SIZE 5
#define MIN_SIZE 3
#define MAX_FIXED 2
#define FIRST_FIXED_PICTURE 6
#define SECOND_FIXED_PICTURE 12
#define SLIDE_SOUNDS 4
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
#define AWARD_INTERVAL 5
#define TIMER_INTERVAL 500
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
#define PRINT_Y 512
#define BUTTON_X 15
#define START_Y 102
#define HISCORE_Y 155
#define BOARD_LEFT 155
#define BOARD_TOP 55
#define CLOCK_Z 1
#define MARKER_Z 1
#define PICTURE_Z 2

enum {
    BUTTON_HELP,
    BUTTON_EXIT,
    BUTTON_PRINT,
    BUTTON_HISCORE,
    BUTTON_START = 5,
    FIRST_PIECE = 7
};

enum {
    UNPLAYED,
    STARTED = 2,
    SOLVED
};

typedef struct {
    int picture;
    char title[TITLE_SIZE];
    int large;
    int columns;
    int rows;
    int fixedCount;
    Point fixed[MAX_FIXED];
    int timeLimit;
    int status;
} Puzzle;

typedef struct {
    Point home;
    Point position;
    int fixed;
    Anim anim;
} Piece;

static int sliding_HandleEvent(Event *event);
static void sliding_Begin(intptr_t data);
static void sliding_Start(void);
static void sliding_CreatePieces(void);
static void sliding_Shuffle(void);
static int sliding_MakeMove(int x, int y);
static void sliding_MovePiece(Piece *piece, int x, int y);
static Piece *sliding_GetPiece(int x, int y);
static void sliding_ShowTime(int time);
static void sliding_Clear(void);
static int sliding_ChoosePicture(void);
static int sliding_GetSize(int index);
static void sliding_Setup(int index);
static void sliding_End(void);
static void sliding_MouseDown(int hotspot, int x, int y);
static void sliding_SelectPiece(int index);
static int sliding_IsSolved(void);
static void sliding_Win(void);
static void sliding_PlaySound(void);
static void sliding_Tick(void);
static void sliding_Timer(int time, intptr_t data);
static void sliding_ButtonClick(int hotspot, int x, int y);
static void sliding_Print(void);

static const int shuffleMoves = 1000;
static Anim slideSound = {" ", 1};
static Anim preview = {" ", 0, 1, 0, 0, 0, PREVIEW_LEFT, PREVIEW_TOP};
static Anim picture = {" ", 0, 1, 0, 0, 0, BOARD_LEFT, BOARD_TOP};

Scene SLIDING_scene = {SCENE_ACTIVITY, "sliding", "garage", "sliding:GAMENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    sliding_HandleEvent, 0};

static int elapsed;
static Piece *board[MAX_SIZE][MAX_SIZE];
static Point origin;
static Point empty;
static int countdown;
static Point size;
static int startTime;
static Anim markers[MAX_FIXED];
static HiscoreEntry entry;
static Font clockFont;
static Puzzle *current;
static Puzzle puzzle;
static Piece pieces[MAX_SIZE][MAX_SIZE];
static Anim clockLabel;
static int stopped;
static Timer *timer;
static Font smallFont;
static Font largeFont;
static int positions[SCORE_TABLES];

static int sliding_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        sliding_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        sliding_End();
        break;
    case EVENT_MOUSE_DOWN:
        sliding_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        sliding_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_TIMER:
        sliding_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        sliding_Tick();
        break;
    }
    return 0;
}

static void sliding_Begin(intptr_t data)
{
    LABEL_Create(&clockLabel, CLOCK_X, CLOCK_Y, CLOCK_WIDTH, CLOCK_HEIGHT, CLOCK_Z);
    BITFONT_Load(&clockFont, "LCD_14_");
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&largeFont, "Amerigo BT_18_");
    BUTTON_Init();
    BUTTON_SetFont(&smallFont);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, EXIT_X, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_PRINT, PRINT_X, PRINT_Y, "print_0", "print_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_START, BUTTON_X, START_Y, "button_0", "button_1", NULL, NULL,
        LANGUAGE_GetText("sliding:START"), NULL, 0);
    BUTTON_Create(BUTTON_HISCORE, BUTTON_X, HISCORE_Y, "button_0", "button_1", "button_0", NULL,
        LANGUAGE_GetText("sliding:HISCORE"), NULL, 0);
    BUTTON_SetState(BUTTON_PRINT, BUTTON_ALTERNATE);
    BUTTON_SetState(BUTTON_HISCORE, BUTTON_DISABLED);
    stopped = 0;
    MUSIC_Play("activity9", 0);
    sliding_Start();
}

static void sliding_Start(void)
{
    char file[PATH_SIZE];
    int index = sliding_ChoosePicture();

    if (index == -1)
        return;
    sliding_Clear();
    sliding_Setup(index);
    current = &puzzle;
    if (puzzle.status != SOLVED)
        puzzle.status = STARTED;
    BUTTON_SetState(BUTTON_PRINT, BUTTON_ALTERNATE);
    BUTTON_SetState(BUTTON_HISCORE, BUTTON_NORMAL);
    GAME_ShowLoading();
    sliding_CreatePieces();
    sliding_Shuffle();
    if (SCENE_IsAdded(&preview))
        SCENE_RemoveAnim(&preview);
    AWARDDLG_GetPictureFile(current->picture, file);
    sprintf(preview.name, "..\\..\\common\\bitmap\\medium\\%s", file);
    SCENE_AddAnim(&preview, -1, -1, 0);
    MUSIC_Resume();
    startTime = EVENT_GetTime();
    timer = EVENT_AddTimer(startTime + TIMER_INTERVAL, TIMER_INTERVAL, 0);
    sliding_ShowTime(startTime);
}

static void sliding_CreatePieces(void)
{
    char file[PATH_SIZE];
    Surface *image;
    SurfaceDesc desc;
    unsigned char *map, *temp;
    int x, y, i;

    AWARDDLG_GetPictureFile(current->picture, file);
    sprintf(picture.name, "..\\..\\common\\bitmap\\large\\%s", file);
    image = SCENE_LoadSurface(picture.name);
    DRAW_GetSurfaceDesc(image, &desc);
    size.x = desc.width / current->columns;
    size.y = ARRAY_Divide(desc.height, current->rows);
    map = malloc(JIGSAW_MAP_SIZE);
    temp = malloc(JIGSAW_MAP_SIZE);
    memset(map, JIGSAW_FLAT_HEIGHT, JIGSAW_MAP_SIZE);
    memset(temp, JIGSAW_FLAT_HEIGHT, JIGSAW_MAP_SIZE);
    for (x = 0; x < current->columns + 1; x++)
        for (y = 0; y < JIGSAW_MAP_SIZE; y += SCENE_WIDTH) {
            i = size.x * x + y;
            map[i] = JIGSAW_GROOVE_HEIGHT;
            map[i + 1] = JIGSAW_GROOVE_HEIGHT;
        }
    for (y = 0; y < current->rows + 1; y++)
        for (x = 0; x < SCENE_WIDTH; x++) {
            i = size.y * y * SCENE_WIDTH + x;
            map[i] = JIGSAW_GROOVE_HEIGHT;
            map[i + SCENE_WIDTH] = JIGSAW_GROOVE_HEIGHT;
        }
    JIGSAW_Blur(temp, map);
    JIGSAW_Blur(map, temp);
    JIGSAW_Blur(temp, map);
    JIGSAW_Blur(map, temp);
    JIGSAW_ShadeSurface(image, map, JIGSAW_LIGHT_CORNER);
    origin.x = (SCENE_WIDTH - current->columns * size.x) / 2;
    origin.y = (SCENE_HEIGHT - current->rows * size.y) / 2;
    empty.x = empty.y = 0;
    for (y = 0; y < current->rows; y++)
        for (x = 0; x < current->columns; x++) {
            Piece *piece = &pieces[y][x];
            Anim *anim = &piece->anim;
            piece->position.x = x;
            piece->position.y = y;
            piece->home.x = x;
            piece->home.y = y;
            piece->fixed = (current->fixedCount >= 1 && current->fixed[0].x == x && current->fixed[0].y == y)
                || (current->fixedCount >= 2 && current->fixed[1].x == x && current->fixed[1].y == y);
            strcpy(anim->name, "");
            anim->surface = DRAW_CreateSurface(size.x, size.y);
            DRAW_BltRect(anim->surface, image, size.x * x, size.y * y, 0, 0, size.x, size.y, 0);
            anim->defaultX = size.x * x + origin.x;
            anim->defaultY = size.y * y + origin.y;
            anim->visible = 1;
            anim->transparent = 0;
            anim->defaultZ = 0;
            anim->hotspot = current->columns * y + x + FIRST_PIECE;
            DRAW_PrintInRect(anim->surface, NULL, ALIGN_RIGHT, &smallFont, 0, " %2d ", current->columns * y + x + 1);
            if (!x && !y)
                board[0][0] = NULL;
            else {
                board[y][x] = piece;
                SCENE_AddAnim(anim, -1, -1, 0);
            }
        }
    WINDRAW_DestroySurface(image);
    free(map);
    free(temp);
    for (i = 0; i < MAX_FIXED; i++)
        if (SCENE_IsAdded(&markers[i]))
            SCENE_RemoveAnim(&markers[i]);
    for (i = 0; i < current->fixedCount; i++) {
        Anim *anim = &markers[i];
        sprintf(anim->name, "fixed-%d", current->columns);
        anim->visible = 1;
        anim->transparent = 1;
        anim->defaultX = current->fixed[i].x * size.x + origin.x;
        anim->defaultY = current->fixed[i].y * size.y + origin.y;
        anim->defaultZ = MARKER_Z;
        anim->hotspot = 0;
        SCENE_AddAnim(anim, -1, -1, MARKER_Z);
    }
    stopped = 1;
}

static void sliding_Shuffle(void)
{
    int i, x, y;

    for (i = 0; i < shuffleMoves; i++) {
        if (EVENT_OneIn(2)) {
            x = empty.x;
            y = (EVENT_Random(current->rows - 1) + empty.y + 1) % current->rows;
        } else {
            x = (EVENT_Random(current->columns - 1) + empty.x + 1) % current->columns;
            y = empty.y;
        }
        sliding_MakeMove(x, y);
    }
    stopped = 0;
}

static int sliding_MakeMove(int x, int y)
{
    int i;

    if (x == empty.x) {
        if (y == empty.y) {
            DEBUG_Warning("sliding::make_move: invalid move");
            return 0;
        }
        if (y > empty.y) {
            for (i = empty.y; i < y; i++)
                if (sliding_GetPiece(empty.x, i + 1)->fixed)
                    return 0;
            for (i = empty.y; i < y; i++)
                sliding_MovePiece(sliding_GetPiece(empty.x, i + 1), empty.x, i);
        } else {
            for (i = empty.y; i > y; i--)
                if (sliding_GetPiece(empty.x, i - 1)->fixed)
                    return 0;
            for (i = empty.y; i > y; i--)
                sliding_MovePiece(sliding_GetPiece(empty.x, i - 1), empty.x, i);
        }
    } else if (y == empty.y) {
        if (x > empty.x) {
            for (i = empty.x; i < x; i++)
                if (sliding_GetPiece(i + 1, empty.y)->fixed)
                    return 0;
            for (i = empty.x; i < x; i++)
                sliding_MovePiece(sliding_GetPiece(i + 1, empty.y), i, empty.y);
        } else {
            for (i = empty.x; i > x; i--)
                if (sliding_GetPiece(i - 1, empty.y)->fixed)
                    return 0;
            for (i = empty.x; i > x; i--)
                sliding_MovePiece(sliding_GetPiece(i - 1, empty.y), i, empty.y);
        }
    } else
        DEBUG_Warning("sliding::make_move: invalid move");
    return 1;
}

static void sliding_MovePiece(Piece *piece, int x, int y)
{
    Piece *dest = board[y][x];

    if (!piece)
        DEBUG_Warning("sliding::move_piece(%d,%d): invalid move (src is empty)", x, y);
    if (dest)
        DEBUG_Warning("sliding::move_piece(%d,%d): invalid move (dst is not empty)", x, y);
    if (piece->position.x != x && piece->position.y != y)
        DEBUG_Warning("sliding::move_piece(%d,%d): invalid move (diagonal)", x, y);
    if (abs(piece->position.x - x) > 1 || abs(piece->position.y - y) > 1)
        DEBUG_Warning("sliding::move_piece(%d,%d): invalid move (more than one square)", x, y);
    empty.x = piece->position.x;
    empty.y = piece->position.y;
    board[empty.y][empty.x] = NULL;
    piece->position.x = x;
    piece->position.y = y;
    board[y][x] = piece;
    SCENE_MoveAnim(&piece->anim, size.x * piece->position.x + origin.x, size.y * piece->position.y + origin.y);
}

static Piece *sliding_GetPiece(int x, int y)
{
    return board[y][x];
}

static void sliding_ShowTime(int time)
{
    char text[CLOCK_TEXT_SIZE];
    int passed = (time - startTime) / MS_PER_SECOND;
    int seconds = countdown ? current->timeLimit - passed : passed;

    sprintf(text, "%c%02d:%02d", seconds < 0 ? '-' : ' ', abs(seconds) / SECONDS_PER_MINUTE,
        abs(seconds) % SECONDS_PER_MINUTE);
    LABEL_Print(&clockLabel, &clockFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void sliding_Clear(void)
{
    int x, y;

    if (SCENE_IsAdded(&picture))
        SCENE_RemoveAnim(&picture);
    if (current) {
        for (y = 0; y < current->rows; y++)
            for (x = 0; x < current->columns; x++) {
                Anim *anim = &pieces[y][x].anim;
                if (SCENE_IsAdded(anim))
                    SCENE_RemoveAnim(anim);
                if (anim->surface) {
                    WINDRAW_DestroySurface(anim->surface);
                    anim->surface = NULL;
                }
            }
        current = NULL;
    }
}

static int sliding_ChoosePicture(void)
{
    Surface *items[PICTURE_COUNT], *check, *cross;
    intptr_t values[PICTURE_COUNT], selected;
    int count = 0, i, result;
    char file[PATH_SIZE], text[ROW_TEXT_SIZE];

    HiscoreTable scores;

    check = SCENE_LoadSurface("check");
    cross = SCENE_LoadSurface("cross");
    WINDRAW_SetColorKey(check, WINDRAW_GetPixel(check, 0, 0));
    WINDRAW_SetColorKey(cross, WINDRAW_GetPixel(cross, 0, 0));
    for (i = 0; i < AWARDDLG_GetPictureCount(); i++) {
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
        HISCORE_Load("sliding", i, &scores, NULL, NULL, SCORE_ORDER);
        if (scores.count > 0)
            seconds = ANIMSEQ_Divide(scores.entries[0].score, MS_PER_SECOND);
        sprintf(text, "%02d:%02d", seconds / SECONDS_PER_MINUTE, seconds % SECONDS_PER_MINUTE);
        DRAW_Print(row, TITLE_X, TIME_Y, &smallFont, 0, text);
        sprintf(text, "%dx%d", sliding_GetSize(i), sliding_GetSize(i));
        DRAW_Print(row, SIZE_X, TITLE_Y, &largeFont, 0, text);
        items[count] = row;
        values[count] = i;
        count++;
    }
    WINDRAW_DestroySurface(check);
    WINDRAW_DestroySurface(cross);
    result = LISTDLG_Show(LANGUAGE_GetText("sliding:CHOOSE"), items, values, count, LISTDLG_CANCEL, &selected);
    for (i = 0; i < count; i++)
        WINDRAW_DestroySurface(items[i]);
    if (result >= 0)
        return (int)selected;
    return -1;
}

static int sliding_GetSize(int index)
{
    return index % (MAX_SIZE - MIN_SIZE + 1) + MIN_SIZE;
}

static void sliding_Setup(int index)
{
    memset(&puzzle, 0, sizeof(puzzle));
    puzzle.columns = puzzle.rows = sliding_GetSize(index);
    puzzle.large = puzzle.columns > MIN_SIZE;
    puzzle.picture = index;
    strcpy(puzzle.title, AWARDDLG_GetPictureTitle(index));
    puzzle.status = UNPLAYED;
    PROFILE_GetSectionData(index, &puzzle.status, sizeof(puzzle.status));
    if (!puzzle.status) {
        puzzle.status = STARTED;
        PROFILE_SetSectionData(index, &puzzle.status, sizeof(puzzle.status));
    }
    if (puzzle.columns > MIN_SIZE && index > FIRST_FIXED_PICTURE - 1) {
        puzzle.fixedCount = 1;
        puzzle.fixed[0].x = EVENT_Random(puzzle.columns - 2) + 1;
        puzzle.fixed[0].y = EVENT_Random(puzzle.rows - 2) + 1;
    }
    if (puzzle.columns > MIN_SIZE + 1 && index > SECOND_FIXED_PICTURE - 1) {
        puzzle.fixedCount = 2;
        puzzle.fixed[1].x = EVENT_Random(puzzle.columns - 2) + 1;
        puzzle.fixed[1].y = EVENT_Random(puzzle.rows - 2) + 1;
    }
}

static void sliding_End(void)
{
    sliding_Clear();
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&largeFont);
    DRAW_DestroyFont(&clockFont);
}

static void sliding_MouseDown(int hotspot, int x, int y)
{
    sliding_SelectPiece(hotspot - FIRST_PIECE);
}

static void sliding_SelectPiece(int index)
{
    Piece *piece;

    if (stopped || index < 0 || index >= current->columns * current->rows)
        return;
    piece = &pieces[index / current->columns][index % current->columns];
    if (!piece)
        return;
    if (piece->position.x == empty.x) {
        if (piece->position.y != empty.y)
            goto move;
        return;
    }
    if (piece->position.y != empty.y)
        return;
move:
    if (sliding_MakeMove(piece->position.x, piece->position.y))
        sliding_PlaySound();
    if (sliding_IsSolved())
        sliding_Win();
}

static int sliding_IsSolved(void)
{
    int x, y;

    if (empty.x || empty.y)
        return 0;
    for (y = 0; y < current->rows; y++)
        for (x = 0; x < current->columns; x++) {
            Piece *piece = board[y][x];
            if (!piece) {
                if (x || y)
                    return 0;
            } else if (piece->position.x != piece->home.x || piece->position.y != piece->home.y)
                return 0;
        }
    return 1;
}

static void sliding_Win(void)
{
    int i;

    stopped = 1;
    SCENE_AddAnim(&picture, -1, -1, PICTURE_Z);
    SCENE_AddAnim(&pieces[0][0].anim, -1, -1, 0);
    BUTTON_SetState(BUTTON_PRINT, BUTTON_NORMAL);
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
    EVENT_RemoveTimer(timer);
}

static void sliding_PlaySound(void)
{
    sprintf(slideSound.name, "slide %d", EVENT_Random(SLIDE_SOUNDS) + 1);
    SCENE_PlayAnimClone(&slideSound);
}

static void sliding_Tick(void)
{
    if (!stopped)
        elapsed = EVENT_GetTime() - startTime;
}

static void sliding_Timer(int time, intptr_t data)
{
    if (!stopped)
        sliding_ShowTime(time);
}

static void sliding_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_START:
        sliding_Start();
        break;
    case BUTTON_PRINT:
        sliding_Print();
        break;
    case BUTTON_HISCORE:
        HISCORE_Show(NULL, current->picture, stopped ? &entry : NULL, stopped ? positions : NULL, SCORE_ORDER);
        break;
    }
}

static void sliding_Print(void)
{
    ActivityArgs args;
    char date[PRINT_TEXT_SIZE], score[PRINT_TEXT_SIZE];
    int x, y;
    int width = current->columns * size.x;
    int height = current->rows * size.y;
    Surface *surface = DRAW_CreateSurface(width, height);

    if (!surface) {
        DEBUG_Warning("sliding::print_it: DRAW_CreateSurface failed");
        DEBUG_Error(LANGUAGE_GetText("gameh:DIRECTDRAW"));
    }
    WINDRAW_FillRect(surface, NULL, TRANSPARENT_GREEN);
    for (y = 0; y < current->rows; y++)
        for (x = 0; x < current->columns; x++)
            WINDRAW_Blt(surface, size.x * x, size.y * y, pieces[y][x].anim.surface, NULL, 0);
    HISCORE_FormatDate(time(NULL), date, sizeof(date));
    HISCORE_FormatScore(elapsed, SCORE_ORDER, score, sizeof(score));
    DRAW_PrintInRect(surface, NULL, ALIGN_RIGHT | ALIGN_BOTTOM, &smallFont, 0, "%s   %s   %s", PROFILE_GetName(), date,
        score);
    args.scene = "sliding";
    args.data = (intptr_t)current;
    args.picture = surface;
    GAME_SetScene("activity", (intptr_t)&args);
}
