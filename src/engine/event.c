#include "engine/event.h"

#include <stdlib.h>
#include <time.h>

#include "engine/debug.h"
#include "engine/mouse.h"
#include "engine/oldscene.h"
#include "engine/platform.h"

#define MAX_TIMERS 100

struct Timer {
    int used;
    int time;
    int interval;
    intptr_t data;
};

static int lastTimer = -1;
static int stoppedTime;
static int timeRunning;
static int mouseY;
static int mouseX;
static void (*mouseHook)(int x, int y);
static int dragX;
static int dragY;
static intptr_t dragData;
static int dragStartX;
static int dragStartY;
static int stopTime;
static Timer timers[MAX_TIMERS];
static int currentHotspot;
static OldScene *oldScene;
static void (*charHook)(int c);
static Scene *currentScene;
static void (*keyHook)(int key);
static Anim *dragged;
static Anim *dropped;

static int event_HandleHooks(Event *event);
static int event_HandleOldScene(Event *event);
static void event_SetHotspot(int hotspot);
static void event_MoveDragged(int x, int y);
static void event_FreeTimer(Timer *timer);
static Timer *event_AllocTimer(void);
static void event_ResetTimers(void);

void EVENT_SkipTimers(void)
{
    int now = EVENT_GetTime();
    int i;

    for (i = 0; i <= lastTimer; i++) {
        Timer *timer = &timers[i];

        if (timer->time <= now) {
            if (!timer->interval)
                event_FreeTimer(timer);
            else
                while (now >= timer->time)
                    timer->time += timer->interval;
        }
    }
}

static void event_FreeTimer(Timer *timer)
{
    timer->used = 0;
    if ((intptr_t)timer == (intptr_t)timers + lastTimer * (int)sizeof(*timers))
        lastTimer--;
}

static void event_RunTimers(void)
{
    int now = EVENT_GetTime();
    int i;

    for (i = 0; i <= lastTimer; i++) {
        Timer *timer = &timers[i];

        if (timer->used && timer->time <= now) {
            HANDLER_Post(EVENT_TIMER, now, 0, 0, 0, 0, timer->data, 0);
            if (timer->interval)
                timer->time += timer->interval;
            else
                event_FreeTimer(timer);
        }
    }
}

void EVENT_Init(void)
{
    srand(time(NULL));
    MOUSE_Init();
}

void EVENT_SetScene(Scene *scene)
{
    currentScene = scene;
    if (scene->type) {
        HANDLER_Add(0, scene->handler);
        MOUSE_SetCursors(currentScene->cursors);
    } else {
        oldScene = (OldScene *)scene;
        HANDLER_Add(50, event_HandleHooks);
        HANDLER_Add(0, event_HandleOldScene);
        MOUSE_SetCursors(oldScene->cursors);
    }
    MOUSE_SetBlocking(1);
    EVENT_SetMousePosition(mouseX, mouseY);
}

static int event_HandleHooks(Event *event)
{
    switch (event->type) {
    case EVENT_KEY_PRESS:
        if (keyHook) {
            keyHook(event->position);
            return 1;
        }
        break;
    case EVENT_ENTER_CHAR:
        if (charHook) {
            charHook(event->position);
            return 1;
        }
        break;
    case EVENT_MOUSE_DOWN:
    case EVENT_RIGHT_MOUSE_DOWN:
        if (mouseHook) {
            mouseHook(EVENT_X(event), EVENT_Y(event));
            return 1;
        }
        break;
    }
    return 0;
}

static int event_HandleOldScene(Event *event)
{
    return OLDSCENE_HandleEvent(event, oldScene);
}

int EVENT_SetMousePosition(int x, int y)
{
    int hotspot = EVENT_IsDragging() ? dragged->hotspot : 0;

    mouseX = x;
    mouseY = y;
    hotspot = SCENE_GetHotspot(x, y, hotspot);
    event_SetHotspot(hotspot);
    return hotspot;
}

static void event_SetHotspot(int hotspot)
{
    Point mouse;

    if (currentHotspot != hotspot) {
        EVENT_GetMousePosition(&mouse.x, &mouse.y);
        HANDLER_Post(EVENT_HOTSPOT_LEAVE, EVENT_POSITION(mouse.x, mouse.y), currentHotspot, 0, 0, 0, 0, 0);
        currentHotspot = hotspot;
        HANDLER_Post(EVENT_HOTSPOT_ENTER, EVENT_POSITION(mouse.x, mouse.y), hotspot, 0, 0, 0, 0, 0);
    }
}

void EVENT_BeginDrag(Anim *anim, intptr_t data)
{
    dragged = anim;
    dragData = data;
    dropped = NULL;
    dragX = mouseX;
    dragY = mouseY;
    dragStartX = anim->x;
    dragStartY = anim->y;
}

void EVENT_CancelDrop(void)
{
    SCENE_MoveAnim(dropped, dragStartX, dragStartY);
}

void EVENT_Drop(void)
{
    int x = mouseX;
    int y = mouseY;
    int ignored = dragged->hotspot;
    int hotspot = SCENE_GetHotspot(x, y, ignored);

    event_MoveDragged(mouseX, mouseY);
    dropped = dragged;
    dragged = NULL;
    SCENE_SetText(0, 0xff, hotspot ? "Hotspot %d" : "No hotspot", hotspot);
    HANDLER_Post(EVENT_DROP, EVENT_POSITION(x, y), hotspot, 0, 0, 0, (intptr_t)dropped, dragData);
}

static void event_MoveDragged(int x, int y)
{
    int dx = x - dragX;
    int dy = y - dragY;

    dragX = x;
    dragY = y;
    SCENE_MoveAnim(dragged, dragged->x + dx, dragged->y + dy);
}

int EVENT_IsDragging(void)
{
    return dragged != NULL;
}

void EVENT_RefreshCursor(int unused)
{
    MOUSE_Refresh();
}

void EVENT_SetCursor(const char *name)
{
    int mode;

    if (name == CURSOR_none)
        mode = CURSOR_MODE_HIDDEN;
    else if (name == CURSOR_wait)
        mode = CURSOR_MODE_WAIT;
    else
        mode = CURSOR_MODE_HOTSPOT;
    MOUSE_SetMode(mode);
}

time_t EVENT_GetDate(time_t *seconds, struct tm *date)
{
    time_t now = time(NULL);

    if (seconds)
        *seconds = now;
    if (date)
        *date = *localtime(&now);
    return now;
}

static int event_GetSystemTime(void)
{
    return timeGetTime();
}

void EVENT_StopTime(void)
{
    if (timeRunning) {
        stopTime = event_GetSystemTime();
        timeRunning = 0;
    }
}

void EVENT_StartTime(void)
{
    if (!timeRunning) {
        stoppedTime += event_GetSystemTime() - stopTime;
        timeRunning = 1;
    }
}

int EVENT_GetTime(void)
{
    if (timeRunning)
        return event_GetSystemTime() - stoppedTime;
    return stopTime - stoppedTime;
}

Timer *EVENT_AddTimer(int time, int interval, intptr_t data)
{
    Timer *timer = event_AllocTimer();

    if (!timer) {
        DEBUG_Warning("EVENT_AddTimer: unable to allocate timer");
        return NULL;
    }
    timer->time = time;
    timer->interval = interval;
    timer->data = data;
    return timer;
}

static Timer *event_AllocTimer(void)
{
    Timer *timer;
    int i;

    for (i = 0; i <= lastTimer; i++) {
        timer = &timers[i];
        if (!timer->used) {
            timer->used = 1;
            return timer;
        }
    }
    if (lastTimer >= MAX_TIMERS - 1) {
        DEBUG_Warning("event_AllocTimer: unable to allocate timer");
        return NULL;
    }
    timer = &timers[++lastTimer];
    timer->used = 1;
    return timer;
}

void EVENT_RemoveTimer(Timer *timer)
{
    event_FreeTimer(timer);
}

void EVENT_RemoveAllTimers(void)
{
    event_ResetTimers();
}

static void event_ResetTimers(void)
{
    lastTimer = -1;
}

int EVENT_Random(int count)
{
    return count ? rand() % count : 0;
}

int EVENT_RandomRange(int first, int end)
{
    return EVENT_Random(end - first) + first;
}

int EVENT_OneIn(int count)
{
    return EVENT_Random(count) == 0;
}

void EVENT_MouseDown(int x, int y)
{
    int hotspot = EVENT_SetMousePosition(x, y);

    DEBUG_Log("EVENT_MouseDown: %d, %d [%d]", x, y, hotspot);
    SCENE_SetText(0, 0xff, hotspot ? "Hotspot %d" : "No hotspot", hotspot);
    HANDLER_Post(EVENT_MOUSE_DOWN, EVENT_POSITION(x, y), hotspot, 0, 0, 0, 0, 0);
}

void EVENT_DoubleClick(int x, int y)
{
    int hotspot = EVENT_SetMousePosition(x, y);

    HANDLER_Post(EVENT_DOUBLE_CLICK, EVENT_POSITION(x, y), hotspot, 0, 0, 0, 0, 0);
}

void EVENT_RightMouseDown(int x, int y)
{
    int hotspot = EVENT_SetMousePosition(x, y);

    DEBUG_Log("EVENT_RightMouseDown: %d, %d [%d]", x, y, hotspot);
    SCENE_SetText(0, 0xff, hotspot ? "Hotspot %d" : "No hotspot", hotspot);
    HANDLER_Post(EVENT_RIGHT_MOUSE_DOWN, EVENT_POSITION(x, y), hotspot, 0, 0, 0, 0, 0);
}

void EVENT_MouseMove(int x, int y)
{
    int hotspot = EVENT_SetMousePosition(x, y);

    HANDLER_Post(EVENT_MOUSE_MOVE, EVENT_POSITION(x, y), hotspot, 0, 0, 0, 0, 0);
}

void EVENT_MouseDrag(int x, int y)
{
    int hotspot = EVENT_SetMousePosition(x, y);
    int position = EVENT_POSITION(x, y);

    HANDLER_Post(EVENT_MOUSE_DRAG, position, hotspot, 0, 0, 0, 0, 0);
    if (EVENT_IsDragging()) {
        event_MoveDragged(x, y);
        HANDLER_Post(EVENT_DRAG, position, hotspot, 0, 0, 0, (intptr_t)dragged, dragData);
    }
}

void EVENT_MouseUp(int x, int y)
{
    int hotspot;

    DEBUG_Log("EVENT_MouseUp: %d, %d", x, y);
    hotspot = EVENT_SetMousePosition(x, y);
    HANDLER_Post(EVENT_MOUSE_UP, EVENT_POSITION(x, y), hotspot, 0, 0, 0, 0, 0);
    if (EVENT_IsDragging())
        EVENT_Drop();
}

void EVENT_KeyPress(int key)
{
    DEBUG_Log("EVENT_KeyPress: %d", key);
    HANDLER_Post(EVENT_KEY_PRESS, key, 0, 0, 0, 0, 0, 0);
}

void EVENT_EnterChar(int c)
{
    DEBUG_Log("EVENT_EnterChar: %d", c);
    HANDLER_Post(EVENT_ENTER_CHAR, c, 0, 0, 0, 0, 0, 0);
}

void EVENT_KeyRelease(int key)
{
    DEBUG_Log("EVENT_KeyRelease: %d", key);
    HANDLER_Post(EVENT_KEY_RELEASE, key, 0, 0, 0, 0, 0, 0);
}

void EVENT_AnimStarted(Anim *anim)
{
    DEBUG_Log("EVENT_AnimStarted: Anim = %s", anim->name);
    SCENE_SetText(0, 0xff, "AnimStart %s", anim->name);
    HANDLER_Post(EVENT_ANIM_STARTED, 0, 0, 0, 0, 0, (intptr_t)anim, 0);
}

void EVENT_AnimFinished(Anim *anim)
{
    DEBUG_Log("EVENT_AnimFinished: Anim = %s", anim->name);
    SCENE_SetText(0, 0xff, "AnimEnd %s", anim->name);
    HANDLER_Post(EVENT_ANIM_FINISHED, 0, 0, 0, 0, 0, (intptr_t)anim, 0);
}

void EVENT_BeginScene(intptr_t data)
{
    time_t seconds;
    struct tm date;

    DEBUG_Log("EVENT_BeginScene");
    EVENT_RefreshCursor(0);
    EVENT_GetDate(&seconds, &date);
    HANDLER_Post(EVENT_BEGIN_SCENE, 0, 0, 0, 0, 0, data, 0);
}

void EVENT_EndScene(void)
{
    DEBUG_Log("EVENT_EndScene");
    EVENT_SetCursor(NULL);
    event_ResetTimers();
    HANDLER_Post(EVENT_END_SCENE, 0, 0, 0, 0, 0, 0, 0);
    if (currentScene->type) {
        HANDLER_Remove(0, currentScene->handler);
        currentScene = NULL;
    } else {
        HANDLER_Remove(50, event_HandleHooks);
        HANDLER_Remove(0, event_HandleOldScene);
        oldScene = NULL;
        currentScene = NULL;
    }
}

void EVENT_Tick(void)
{
    event_RunTimers();
    HANDLER_Post(EVENT_TICK, 0, 0, 0, 0, 0, 0, 0);
}

void EVENT_FrameDrawn(void)
{
    HANDLER_Post(EVENT_FRAME_DRAWN, 0, 0, 0, 0, 0, 0, 0);
}

void EVENT_GetMousePosition(int *x, int *y)
{
    if (x)
        *x = mouseX;
    if (y)
        *y = mouseY;
}

void EVENT_GetHotspot(int *hotspot)
{
    if (hotspot)
        *hotspot = currentHotspot;
}

int EVENT_IsKeyDown(int key)
{
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}
