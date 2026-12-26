#include "gui/tooltip.h"

#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/scene.h"
#include "engine/windraw.h"

#define HANDLER_PRIORITY -10
#define TOOLTIP_Z 1500
#define PADDING_X 12
#define PADDING_Y 18

static int startTime;
static int delay;
static int hotspot;
static Tooltip *tooltips;
static int shownHotspot;

static Anim bubble = {"", 0, 1, 1};

static const Rect margins = {6, 11, 38, 15};

static Surface *tooltip_CreateBubble(char *text);
static void tooltip_DrawPointer(Surface *surface, int x, int y, Rect *rect);
static int tooltip_HandleEvent(Event *event);
static void tooltip_ShowForHotspot(int number);
static char *tooltip_FindKey(int number);
static void tooltip_End(void);

static int tooltip_GetSystemTime(void)
{
    return timeGetTime();
}

void TOOLTIP_Begin(Tooltip *tips)
{
    EVENT_GetHotspot(&shownHotspot);
    hotspot = -1;
    delay = TOOLTIP_DELAY;
    startTime = tooltip_GetSystemTime();
    tooltips = tips;
    HANDLER_Add(HANDLER_PRIORITY, tooltip_HandleEvent);
}

void TOOLTIP_SetDelay(int milliseconds)
{
    if (milliseconds < 0)
        milliseconds = TOOLTIP_DELAY;
    delay = milliseconds;
}

void TOOLTIP_Hide(void)
{
    if (SCENE_IsAdded(&bubble))
        SCENE_RemoveAnim(&bubble);
    if (bubble.surface) {
        WINDRAW_DestroySurface(bubble.surface);
        bubble.surface = NULL;
    }
}

void TOOLTIP_Show(char *text)
{
    SurfaceDesc desc;
    Rect cursor;
    Rect rect;
    int x;
    int y;

    if (!text || !*text)
        return;
    TOOLTIP_Hide();
    bubble.surface = tooltip_CreateBubble(text);
    if (!bubble.surface)
        return;
    SCENE_GetCursorRect(&cursor);
    DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
    RECT_Make(&rect, 0, 0, desc.width, desc.height);
    DRAW_GetSurfaceDesc(bubble.surface, &desc);
    x = cursor.left;
    if (x + desc.width > rect.right)
        x = rect.right - desc.width;
    y = cursor.bottom;
    if (y + desc.height > rect.bottom)
        y = cursor.top - desc.height;
    RECT_Make(&rect, x, y, desc.width, desc.height);
    tooltip_DrawPointer(bubble.surface, cursor.left, cursor.top, &rect);
    SCENE_AddAnim(&bubble, x, y, TOOLTIP_Z);
}

static Surface *tooltip_CreateBubble(char *text)
{
    Font font;
    Surface *tiles;
    Surface *surface;
    int width;
    int height;

    BITFONT_Load(&font, "Small Fonts_07_");
    DRAW_GetTextSize(&width, &height, &font, "%s", text);
    tiles = DRAW_LoadBitmap(PATH_Format("%s\\common\\bitmap\\tooltip.bmp", PATH_resources), MEMORY_SYSTEM);
    surface = MSGDLG_CreateFrame(width + PADDING_X, height + PADDING_Y, tiles, &margins);
    if (!surface)
        return NULL;
    DRAW_PrintInRect(surface, NULL, ALIGN_CENTER | ALIGN_MIDDLE, &font, 0, "%s", text);
    DRAW_DestroyFont(&font);
    WINDRAW_DestroySurface(tiles);
    return surface;
}

static void tooltip_DrawPointer(Surface *surface, int x, int y, Rect *rect)
{
    SurfaceDesc desc;
    Surface *dot;

    dot = DRAW_LoadBitmap(PATH_Format("%s\\common\\bitmap\\tooldot.bmp", PATH_resources), MEMORY_SYSTEM);
    if (dot) {
        WINDRAW_SetColorKey(dot, WINDRAW_GetPixel(dot, 0, 0));
        DRAW_GetSurfaceDesc(dot, &desc);
        x = CLAMP(x, rect->left, rect->right - desc.width);
        y = CLAMP(y, rect->top, rect->bottom - desc.height);
        WINDRAW_Blt(surface, x - rect->left, y - rect->top, dot, NULL, BLT_TRANSPARENT);
        WINDRAW_DestroySurface(dot);
    }
}

void TOOLTIP_Enter(int number)
{
    TOOLTIP_Hide();
    shownHotspot = hotspot;
    hotspot = number;
    startTime = tooltip_GetSystemTime();
}

void TOOLTIP_MouseDown(int number, int x, int y)
{
    TOOLTIP_Hide();
}

void TOOLTIP_Update(void)
{
    if (hotspot != shownHotspot && tooltip_GetSystemTime() >= startTime + delay) {
        shownHotspot = hotspot;
        HANDLER_Post(EVENT_TOOLTIP, hotspot, 0, 0, 0, 0, 0, 0);
    }
}

static int tooltip_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        tooltip_End();
        break;
    case EVENT_MOUSE_DOWN:
    case EVENT_RIGHT_MOUSE_DOWN:
        TOOLTIP_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_TOOLTIP:
        tooltip_ShowForHotspot(event->position);
        break;
    case EVENT_HOTSPOT_ENTER:
        TOOLTIP_Enter(event->hotspot);
        break;
    case EVENT_TICK:
        TOOLTIP_Update();
        break;
    }
    return 0;
}

static void tooltip_ShowForHotspot(int number)
{
    char *key = tooltip_FindKey(number);

    if (key)
        TOOLTIP_Show(LANGUAGE_GetText(key));
}

static char *tooltip_FindKey(int number)
{
    int i;

    if (tooltips) {
        for (i = 0; tooltips[i].hotspot >= 0; i++) {
            if (tooltips[i].hotspot == number)
                return tooltips[i].key;
        }
    }
    return NULL;
}

static void tooltip_End(void)
{
    TOOLTIP_Hide();
    tooltips = NULL;
    HANDLER_Remove(HANDLER_PRIORITY, tooltip_HandleEvent);
}
