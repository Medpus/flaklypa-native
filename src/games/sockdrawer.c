#include "games/sockdrawer.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/animseq.h"
#include "engine/array.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define DRAWER_COUNT 20
#define DRAWER_COLUMNS 5
#define DRAWER_LEFT 189
#define DRAWER_TOP 118
#define DRAWER_WIDTH 114
#define DRAWER_HEIGHT 114
#define DRAWER_STYLES 1
#define SOCK_COUNT 24
#define LEVEL_COUNT 15
#define RANDOM_TRIES 100

#define TIMER_FRAMES 30
#define COMPARE_TIME 400
#define PAIR_POINTS 25
#define LEVEL_POINTS 200
#define TOURNAMENT_LEVELS 5

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_START,
    HOTSPOT_DRAWER = 101
};

enum {
    STATE_IDLE,
    STATE_CLOSING,
    STATE_OPENING,
    STATE_PLAYING
};

typedef struct {
    int used;
    int closed;
    int style;
    Anim anim;
    int sock;
    Anim sockAnim;
} Drawer;

typedef struct {
    int drawers;
    int kinds;
    int time;
} Level;

static int sockdrawer_HandleEvent(Event *event);
static void sockdrawer_Begin(intptr_t data);
static void sockdrawer_InitDrawers(void);
static void sockdrawer_SetDrawerName(char *name, int closed, int style);
static void sockdrawer_ResetTimer(void);
static void sockdrawer_SetBottomName(char *name, int frame);
static void sockdrawer_ResetScore(void);
static void sockdrawer_ShowScore(int points);
static void sockdrawer_CloseDrawers(void);
static void sockdrawer_CloseAll(void);
static void sockdrawer_PlaySound(char *name);
static void sockdrawer_CloseDrawer(int index);
static void sockdrawer_CheckDrawers(void);
static int sockdrawer_DrawersIdle(void);
static int sockdrawer_IsDrawerMoving(int index);
static void sockdrawer_RotateTimer(void);
static void sockdrawer_Deal(void);
static void sockdrawer_RemoveSocks(void);
static void sockdrawer_RemoveSock(int index);
static void sockdrawer_PlaceSocks(void);
static void sockdrawer_PlacePair(void);
static int sockdrawer_PickSock(void);
static int sockdrawer_IsSockUsed(int sock);
static int sockdrawer_FindUnusedSock(void);
static int sockdrawer_PickDrawer(void);
static int sockdrawer_FindFreeDrawer(void);
static void sockdrawer_PlaceSock(int index, int sock);
static void sockdrawer_SetSockName(char *name, int sock);
static void sockdrawer_OpenEmpty(void);
static void sockdrawer_OpenDrawer(int index);
static void sockdrawer_CheckOpened(void);
static int sockdrawer_FindOpen(int *indices);
static void sockdrawer_AddScore(int points);
static void sockdrawer_End(void);
static void sockdrawer_MouseDown(int hotspot, int x, int y);
static void sockdrawer_ClickDrawer(int index);
static void sockdrawer_ButtonClick(int hotspot, int x, int y);
static void sockdrawer_AnimFinished(Anim *anim);
static int sockdrawer_FindDrawer(Anim *anim);
static void sockdrawer_StartTimer(void);
static void sockdrawer_SetTimerFrame(int frame);
static void sockdrawer_SetTopName(char *name, int frame);
static void sockdrawer_RunTimer(void);
static void sockdrawer_GameOver(void);
static void sockdrawer_ScoreSubmitted(int place);
static void sockdrawer_Timer(int position, intptr_t data);
static void sockdrawer_CheckPair(void);
static void sockdrawer_NextLevel(void);
static int sockdrawer_AllEmpty(void);
static void sockdrawer_Tick(void);
static void sockdrawer_TimeUp(void);
static int sockdrawer_UpdateTimer(void);

static const Level levels[LEVEL_COUNT] = {{4, 3, 20000}, {6, 4, 35000}, {8, 5, 50000}, {10, 6, 75000}, {12, 7, 950000},
    {14, 8, 110000}, {16, 9, 110000}, {18, 10, 90000}, {20, 12, 80000}, {20, 14, 70000}, {20, 16, 60000},
    {20, 18, 60000}, {20, 20, 50000}, {20, 22, 50000}, {20, 24, 40000}};
static const int sockImages[SOCK_COUNT] = {
    0, 1, 2, 6, 7, 9, 10, 13, 16, 18, 5, 8, 11, 12, 14, 17, 3, 4, 15, 19, 20, 21, 22, 23};
static const Rect titleRect = {335, 44, 601, 86};
static const Rect pointsRect = {55, 192, 122, 216};
static const int limits[HISCORE_LEVELS] = {2500, 5000, 10000, 20000};

static Anim timerTop = {" ", 0, 1, 0, 0, 0, 45, 359};
static Anim timerBottom = {" ", 0, 1, 1, 0, 0, 46, 473};
static Anim timerRotate = {"timerrotate", 1, 1, 1, 0, 0, 0, 335};
static Anim timerStart = {"timermiddlestart", 1, 1, 0, 0, 0, 72, 410};
static Anim timerRunning = {"timermiddlerunning", 1, 1, 0, 1, 0, 78, 412};
static Anim timerEnd = {"timermiddleend", 1, 1, 0, 0, 0, 72, 404};
static Anim start = {"start", 1, 1, 0, 0, HOTSPOT_START, 33, 172};
static Anim points = {"points", 1, 1, 0, 0, HOTSPOT_START, 33, 172};
static Anim sound = {" ", 1};

Scene SOCKDRAWER_scene = {SCENE_SUBGAME, "sockdrawer", "desk", "sockdrawer:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, sockdrawer_HandleEvent, 0};

static int startTime;
static int timerFrame;
static Anim pointsLabel;
static int drawerLeft;
static Font bigFont;
static Anim title;
static int score;
static int level;
static int state;
static Drawer drawers[DRAWER_COUNT];
static Timer *timer;
static Font pointsFont;

static int sockdrawer_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        sockdrawer_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        sockdrawer_End();
        break;
    case EVENT_MOUSE_DOWN:
        sockdrawer_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        sockdrawer_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        sockdrawer_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        sockdrawer_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        sockdrawer_Tick();
        break;
    }
    return 0;
}

static void sockdrawer_Begin(intptr_t data)
{
    int playerLevel;

    drawerLeft = 0;
    BITFONT_Load(&pointsFont, "Amerigo BT_14_");
    BITFONT_Load(&bigFont, "Amerigo BT_18_");
    LABEL_CreateText(&title, (Rect *)&titleRect, -20, &bigFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&pointsLabel, (Rect *)&pointsRect, -20);
    BUTTON_Init();
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    SCENE_AddAnim(&start, -1, -1, -10);
    SCENE_AddAnim(&points, -1, -1, -21);
    drawerLeft = DRAWER_LEFT;
    timer = NULL;
    sockdrawer_InitDrawers();
    sockdrawer_ResetScore();
    sockdrawer_ResetTimer();
    MUSIC_Play("subgame3", 0);
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        sockdrawer_ResetScore();
        TOURNAMENT_GetPlayer(NULL, &playerLevel);
        level = playerLevel * TOURNAMENT_LEVELS;
        sockdrawer_CloseDrawers();
        SCENE_StartAnim(&start);
    }
}

static void sockdrawer_InitDrawers(void)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        Drawer *drawer = &drawers[i];
        Anim *anim = &drawer->anim;

        drawer->used = 0;
        drawer->closed = 1;
        drawer->style = EVENT_Random(DRAWER_STYLES);
        sockdrawer_SetDrawerName(anim->name, !drawer->closed, drawer->style);
        anim->animated = 1;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 0;
        anim->hotspot = HOTSPOT_NONE;
        anim->defaultX = i % DRAWER_COLUMNS * DRAWER_WIDTH + drawerLeft;
        anim->defaultY = ARRAY_Divide(i, DRAWER_COLUMNS) * DRAWER_HEIGHT + DRAWER_TOP;
        SCENE_AddAnim(anim, -1, -1, 10);
        drawer->sockAnim.name[0] = '\0';
        drawer->sockAnim.animated = 0;
        drawer->sockAnim.visible = 1;
        drawer->sockAnim.transparent = 1;
        drawer->sockAnim.flags = 0;
        drawer->sockAnim.hotspot = HOTSPOT_NONE;
        drawer->sockAnim.defaultX = anim->defaultX + 15;
        drawer->sockAnim.defaultY = anim->defaultY + 13;
    }
}

static void sockdrawer_SetDrawerName(char *name, int closed, int style)
{
    sprintf(name, "drawer%d%s", style + 1, closed ? "close" : "open");
}

static void sockdrawer_ResetTimer(void)
{
    if (SCENE_IsAdded(&timerTop))
        SCENE_RemoveAnim(&timerTop);
    if (SCENE_IsAdded(&timerBottom))
        SCENE_RemoveAnim(&timerBottom);
    if (SCENE_IsAdded(&timerRunning))
        SCENE_RemoveAnim(&timerRunning);
    sockdrawer_SetBottomName(timerBottom.name, TIMER_FRAMES);
    SCENE_AddAnim(&timerBottom, -1, -1, -20);
    timerFrame = TIMER_FRAMES + 1;
}

static void sockdrawer_SetBottomName(char *name, int frame)
{
    sprintf(name, "timerbottom%02d", frame + 2);
}

static void sockdrawer_ResetScore(void)
{
    level = 0;
    score = 0;
    state = STATE_IDLE;
    sockdrawer_ShowScore(0);
}

static void sockdrawer_ShowScore(int points)
{
    char text[12];

    sprintf(text, "%d", points);
    LABEL_Print(&pointsLabel, &pointsFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void sockdrawer_CloseDrawers(void)
{
    sockdrawer_CloseAll();
    state = STATE_CLOSING;
    sockdrawer_CheckDrawers();
}

static void sockdrawer_CloseAll(void)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (!drawers[i].closed)
            sockdrawer_CloseDrawer(i);
    }
    sockdrawer_PlaySound("allclose");
}

static void sockdrawer_PlaySound(char *name)
{
    strcpy(sound.name, name);
    SCENE_PlayAnimClone(&sound);
}

static void sockdrawer_CloseDrawer(int index)
{
    Drawer *drawer = &drawers[index];

    SCENE_RemoveAnim(&drawer->anim);
    drawer->closed = 1;
    sockdrawer_SetDrawerName(drawer->anim.name, 1, drawer->style);
    SCENE_AddAnim(&drawer->anim, -1, -1, 10);
    SCENE_StartAnim(&drawer->anim);
}

static void sockdrawer_CheckDrawers(void)
{
    switch (state) {
    case STATE_CLOSING:
        if (sockdrawer_DrawersIdle())
            sockdrawer_Deal();
        break;
    case STATE_OPENING:
        if (sockdrawer_DrawersIdle())
            sockdrawer_RotateTimer();
        break;
    case STATE_PLAYING:
        sockdrawer_CheckOpened();
        break;
    }
}

static int sockdrawer_DrawersIdle(void)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (sockdrawer_IsDrawerMoving(i))
            return 0;
    }
    return 1;
}

static int sockdrawer_IsDrawerMoving(int index)
{
    return SCENE_IsPlaying(&drawers[index].anim) != 0;
}

static void sockdrawer_RotateTimer(void)
{
    if (SCENE_IsAdded(&timerTop))
        SCENE_RemoveAnim(&timerTop);
    if (SCENE_IsAdded(&timerRunning))
        SCENE_RemoveAnim(&timerRunning);
    if (SCENE_IsAdded(&timerBottom))
        SCENE_RemoveAnim(&timerBottom);
    SCENE_AddAnim(&timerRotate, -1, -1, -20);
    SCENE_StartAnim(&timerRotate);
}

static void sockdrawer_Deal(void)
{
    sockdrawer_RemoveSocks();
    sockdrawer_PlaceSocks();
    sockdrawer_OpenEmpty();
    state = STATE_OPENING;
    sockdrawer_CheckDrawers();
}

static void sockdrawer_RemoveSocks(void)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (drawers[i].used)
            sockdrawer_RemoveSock(i);
    }
}

static void sockdrawer_RemoveSock(int index)
{
    Drawer *drawer = &drawers[index];

    SCENE_RemoveAnim(&drawer->sockAnim);
    drawer->used = 0;
}

static void sockdrawer_PlaceSocks(void)
{
    const Level *current = &levels[level];
    int i;

    for (i = 0; i < ANIMSEQ_Divide(current->drawers, 2); i++)
        sockdrawer_PlacePair();
}

static void sockdrawer_PlacePair(void)
{
    int sock = sockdrawer_PickSock();
    int index = sockdrawer_PickDrawer();

    sockdrawer_PlaceSock(index, sock);
    index = sockdrawer_PickDrawer();
    sockdrawer_PlaceSock(index, sock);
}

static int sockdrawer_PickSock(void)
{
    const Level *current = &levels[level];
    int i;

    for (i = 0; i < RANDOM_TRIES; i++) {
        int sock = sockImages[EVENT_Random(current->kinds)];

        if (!sockdrawer_IsSockUsed(sock))
            return sock;
    }
    return sockdrawer_FindUnusedSock();
}

static int sockdrawer_IsSockUsed(int sock)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (drawers[i].used && drawers[i].sock == sock)
            return 1;
    }
    return 0;
}

static int sockdrawer_FindUnusedSock(void)
{
    const Level *current = &levels[level];
    int i;

    for (i = 0; i < current->kinds; i++) {
        int sock = sockImages[i];

        if (!sockdrawer_IsSockUsed(sock))
            return sock;
    }
    return -1;
}

static int sockdrawer_PickDrawer(void)
{
    int i;

    for (i = 0; i < RANDOM_TRIES; i++) {
        int index = EVENT_Random(DRAWER_COUNT);

        if (!drawers[index].used)
            return index;
    }
    return sockdrawer_FindFreeDrawer();
}

static int sockdrawer_FindFreeDrawer(void)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (!drawers[i].used)
            return i;
    }
    return -1;
}

static void sockdrawer_PlaceSock(int index, int sock)
{
    Drawer *drawer = &drawers[index];

    sockdrawer_SetSockName(drawer->sockAnim.name, sock);
    SCENE_AddAnim(&drawer->sockAnim, -1, -1, 0);
    drawer->sock = sock;
    drawer->used = 1;
}

static void sockdrawer_SetSockName(char *name, int sock)
{
    sprintf(name, "sock%02d", sock + 1);
}

static void sockdrawer_OpenEmpty(void)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (!drawers[i].used)
            sockdrawer_OpenDrawer(i);
    }
    sockdrawer_PlaySound("allopen");
}

static void sockdrawer_OpenDrawer(int index)
{
    Drawer *drawer = &drawers[index];

    SCENE_RemoveAnim(&drawer->anim);
    drawer->closed = 0;
    sockdrawer_SetDrawerName(drawer->anim.name, 0, drawer->style);
    SCENE_AddAnim(&drawer->anim, -1, -1, 10);
    SCENE_StartAnim(&drawer->anim);
}

static void sockdrawer_CheckOpened(void)
{
    int open[2];

    if (state != STATE_IDLE && sockdrawer_FindOpen(open) == 2) {
        if (timer) {
            EVENT_RemoveTimer(timer);
            timer = NULL;
        }
        timer = EVENT_AddTimer(EVENT_GetTime() + COMPARE_TIME, 0, 0);
        if (drawers[open[0]].sock == drawers[open[1]].sock)
            sockdrawer_AddScore(PAIR_POINTS);
    }
}

static int sockdrawer_FindOpen(int *indices)
{
    int found = 0;
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (drawers[i].used && !drawers[i].closed) {
            if (indices)
                indices[found] = i;
            found++;
        }
    }
    return found;
}

static void sockdrawer_AddScore(int added)
{
    score += added;
    SCENE_StartAnim(&points);
    sockdrawer_ShowScore(score);
}

static void sockdrawer_End(void)
{
    LABEL_Destroy(&title);
    LABEL_Destroy(&pointsLabel);
    DRAW_DestroyFont(&pointsFont);
    DRAW_DestroyFont(&bigFont);
}

static void sockdrawer_MouseDown(int hotspot, int x, int y)
{
    if (hotspot != HOTSPOT_START) {
        if (hotspot >= HOTSPOT_DRAWER && hotspot < HOTSPOT_DRAWER + DRAWER_COUNT)
            sockdrawer_ClickDrawer(hotspot - HOTSPOT_DRAWER);
    } else if (state == STATE_IDLE) {
        GAME_SetInProgress(1);
        sockdrawer_ResetScore();
        sockdrawer_CloseDrawers();
        SCENE_StartAnim(&start);
    }
}

static void sockdrawer_ClickDrawer(int index)
{
    if (state == STATE_PLAYING && drawers[index].closed && !sockdrawer_IsDrawerMoving(index)
        && sockdrawer_FindOpen(NULL) < 2) {
        sockdrawer_OpenDrawer(index);
        sockdrawer_PlaySound("oneopen");
    }
}

static void sockdrawer_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    }
}

static void sockdrawer_AnimFinished(Anim *anim)
{
    if (sockdrawer_FindDrawer(anim) != -1) {
        sockdrawer_CheckDrawers();
    } else if (anim == &start) {
        SCENE_RemoveAnim(anim);
    } else if (anim == &timerStart) {
        sockdrawer_RunTimer();
    } else if (anim == &timerEnd) {
        SCENE_RemoveAnim(anim);
        sockdrawer_GameOver();
    } else if (anim == &timerRotate) {
        sockdrawer_StartTimer();
    }
}

static int sockdrawer_FindDrawer(Anim *anim)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (&drawers[i].anim == anim)
            return i;
    }
    return -1;
}

static void sockdrawer_StartTimer(void)
{
    if (SCENE_IsAdded(&timerRotate))
        SCENE_RemoveAnim(&timerRotate);
    sockdrawer_SetTimerFrame(0);
    SCENE_AddAnim(&timerStart, -1, -1, -21);
    SCENE_StartAnim(&timerStart);
    startTime = EVENT_GetTime();
    state = STATE_PLAYING;
}

static void sockdrawer_SetTimerFrame(int frame)
{
    if (SCENE_IsAdded(&timerTop))
        SCENE_RemoveAnim(&timerTop);
    if (SCENE_IsAdded(&timerBottom))
        SCENE_RemoveAnim(&timerBottom);
    sockdrawer_SetTopName(timerTop.name, frame);
    sockdrawer_SetBottomName(timerBottom.name, frame);
    SCENE_AddAnim(&timerTop, -1, -1, -20);
    SCENE_AddAnim(&timerBottom, -1, -1, -20);
    timerFrame = frame;
}

static void sockdrawer_SetTopName(char *name, int frame)
{
    sprintf(name, "timertop%02d", frame);
}

static void sockdrawer_RunTimer(void)
{
    if (SCENE_IsAdded(&timerStart))
        SCENE_RemoveAnim(&timerStart);
    SCENE_AddAnim(&timerRunning, -1, -1, -21);
    SCENE_StartAnim(&timerRunning);
}

static void sockdrawer_GameOver(void)
{
    GAME_SetInProgress(0);
    state = STATE_IDLE;
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("sockdrawer:ENDMESSAGE"), MSGDLG_OK);
    HISCORE_SubmitScore(NULL, score, (int *)limits, sockdrawer_ScoreSubmitted);
}

static void sockdrawer_ScoreSubmitted(int place)
{
    sockdrawer_CloseAll();
    SCENE_AddAnim(&start, -1, -1, -10);
}

static void sockdrawer_Timer(int position, intptr_t data)
{
    sockdrawer_CheckPair();
}

static void sockdrawer_CheckPair(void)
{
    int open[2];

    if (timer) {
        EVENT_RemoveTimer(timer);
        timer = NULL;
    }
    if (state != STATE_IDLE && sockdrawer_FindOpen(open) == 2) {
        if (drawers[open[0]].sock != drawers[open[1]].sock) {
            sockdrawer_CloseDrawer(open[0]);
            sockdrawer_CloseDrawer(open[1]);
            sockdrawer_PlaySound("oneclose");
        } else {
            sockdrawer_RemoveSock(open[0]);
            sockdrawer_RemoveSock(open[1]);
            if (sockdrawer_AllEmpty()) {
                int time = levels[level].time;
                int remaining = startTime + time - EVENT_GetTime();

                sockdrawer_AddScore((int)((double)(level * LEVEL_POINTS) * remaining / time));
                sockdrawer_NextLevel();
                sockdrawer_CloseDrawers();
            }
        }
    }
}

static void sockdrawer_NextLevel(void)
{
    if (level < LENGTH(levels) - 1)
        level++;
}

static int sockdrawer_AllEmpty(void)
{
    int i;

    for (i = 0; i < DRAWER_COUNT; i++) {
        if (drawers[i].used)
            return 0;
    }
    return 1;
}

static void sockdrawer_Tick(void)
{
    if (state == STATE_PLAYING && !sockdrawer_UpdateTimer())
        sockdrawer_TimeUp();
}

static void sockdrawer_TimeUp(void)
{
    if (SCENE_IsAdded(&timerRunning))
        SCENE_RemoveAnim(&timerRunning);
    sockdrawer_ResetTimer();
    SCENE_AddAnim(&timerEnd, -1, -1, -21);
    SCENE_StartAnim(&timerEnd);
    state = STATE_IDLE;
}

static int sockdrawer_UpdateTimer(void)
{
    const Level *current = &levels[level];
    int elapsed = EVENT_GetTime() - startTime;
    int frame;

    if (current->time < elapsed)
        return 0;
    frame = (int)((float)TIMER_FRAMES / current->time * elapsed);
    if (frame != timerFrame)
        sockdrawer_SetTimerFrame(frame);
    return 1;
}
