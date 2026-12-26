#include "engine/mouse.h"

#include "engine/event.h"
#include "engine/handler.h"
#include "gui/tooltip.h"

#define IDLE_TIME 5000

#define AUTO_HIDE 1

const char CURSOR_none[] = "";
const char CURSOR_default[] = "default";
const char CURSOR_wait[] = "wait";
const char CURSOR_character[] = "character";
const char CURSOR_factopedia[] = "factopedia";
const char CURSOR_activity[] = "activity";
const char CURSOR_subgame[] = "subgame";
const char CURSOR_sound[] = "sound";
const char CURSOR_cycle[] = "cycle";
const char CURSOR_raceStart[] = "race_start";
const char CURSOR_handUp[] = "hand_up";
const char CURSOR_handDown[] = "hand_down";
const char CURSOR_handLeft[] = "hand_left";
const char CURSOR_handRight[] = "hand_right";
const char CURSOR_storyPage[] = "storypage";
const char CURSOR_storyGame[] = "actngame";

static const char *cursorName;
static HotspotCursor *hotspotCursors;
static int moveTime;
static int hidden;
static int options;
static int cursorMode;
static int blocking = 1;

static int mouse_HandleEvent(Event *event);
static const char *mouse_GetCursor(int hotspot);
static void mouse_Show(int shown);
static void mouse_SetCursor(const char *name);
static int mouse_IsBlocked(int type);
static void mouse_BeginScene(intptr_t data);
static void mouse_EndScene(void);
static void mouse_EnterHotspot(int hotspot);
static void mouse_LeaveHotspot(int hotspot);
static void mouse_Move(void);
static void mouse_KeyPress(void);
static void mouse_Tick(void);

void MOUSE_Init(void)
{
    HANDLER_Add(100, mouse_HandleEvent);
}

void MOUSE_SetCursors(HotspotCursor *cursors)
{
    hotspotCursors = cursors;
}

int MOUSE_SetMode(int mode)
{
    int previous, hotspot;

    switch (mode) {
    case CURSOR_MODE_HIDDEN:
    case CURSOR_MODE_OFF:
        mouse_SetCursor(CURSOR_none);
        break;
    case CURSOR_MODE_WAIT:
        mouse_SetCursor(CURSOR_wait);
        break;
    case CURSOR_MODE_IDLE:
        if ((options & AUTO_HIDE) && !hidden && cursorMode == CURSOR_MODE_HOTSPOT)
            mouse_Show(0);
        return cursorMode;
    case CURSOR_MODE_HOTSPOT:
        EVENT_GetHotspot(&hotspot);
        mouse_SetCursor(mouse_GetCursor(hotspot));
        break;
    }
    previous = cursorMode;
    if (cursorMode != mode) {
        cursorMode = mode;
        moveTime = EVENT_GetTime();
        mouse_Show(1);
    }
    return previous;
}

static const char *mouse_GetCursor(int hotspot)
{
    HotspotCursor *entry = hotspotCursors;

    if (entry) {
        while (entry->hotspot >= 0 && entry->cursor) {
            if (entry->hotspot == hotspot)
                return entry->cursor;
            entry++;
        }
    }
    return CURSOR_default;
}

static void mouse_Show(int shown)
{
    hidden = !shown;
    SCENE_SetCursor(shown ? cursorName : CURSOR_none);
    if (!shown)
        TOOLTIP_Hide();
}

static void mouse_SetCursor(const char *name)
{
    if (cursorName != name) {
        cursorName = name;
        if (!hidden)
            SCENE_SetCursor(name);
    }
}

int MOUSE_GetMode(void)
{
    return cursorMode;
}

void MOUSE_Refresh(void)
{
    MOUSE_SetMode(cursorMode);
}

void MOUSE_SetAutoHide(int enabled)
{
    if (enabled)
        options |= AUTO_HIDE;
    else
        options &= ~AUTO_HIDE;
}

int MOUSE_SetBlocking(int enabled)
{
    int previous = blocking;

    blocking = enabled;
    return previous;
}

static int mouse_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        mouse_BeginScene(event->data);
        break;
    case EVENT_END_SCENE:
        mouse_EndScene();
        break;
    case EVENT_MOUSE_DOWN:
    case EVENT_MOUSE_UP:
    case EVENT_RIGHT_MOUSE_DOWN:
    case EVENT_MOUSE_MOVE:
    case EVENT_MOUSE_DRAG:
        mouse_Move();
        if (mouse_IsBlocked(event->type))
            return 1;
        break;
    case EVENT_KEY_PRESS:
        mouse_KeyPress();
        break;
    case EVENT_HOTSPOT_ENTER:
        mouse_EnterHotspot(event->hotspot);
        break;
    case EVENT_HOTSPOT_LEAVE:
        mouse_LeaveHotspot(event->hotspot);
        break;
    case EVENT_TICK:
        mouse_Tick();
        break;
    }
    return 0;
}

static int mouse_IsBlocked(int type)
{
    if (!blocking)
        return 0;
    return cursorMode == CURSOR_MODE_HIDDEN || cursorMode == CURSOR_MODE_WAIT;
}

static void mouse_BeginScene(intptr_t data)
{
    MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
}

static void mouse_EndScene(void)
{
}

static void mouse_EnterHotspot(int hotspot)
{
    if (cursorMode == CURSOR_MODE_HOTSPOT)
        mouse_SetCursor(mouse_GetCursor(hotspot));
}

static void mouse_LeaveHotspot(int hotspot)
{
}

static void mouse_Move(void)
{
    moveTime = EVENT_GetTime();
    if (hidden)
        mouse_Show(1);
}

static void mouse_KeyPress(void)
{
    if ((options & AUTO_HIDE) && !hidden && cursorMode == CURSOR_MODE_HOTSPOT)
        mouse_Show(0);
}

static void mouse_Tick(void)
{
    if ((options & AUTO_HIDE) && !hidden && cursorMode == CURSOR_MODE_HOTSPOT && moveTime + IDLE_TIME < EVENT_GetTime())
        mouse_Show(0);
}
