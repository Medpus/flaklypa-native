#include "dialogs/msgdlg.h"

#include <stddef.h>

#include "engine/bitfont.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/mouse.h"
#include "engine/path.h"
#include "engine/scene.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/tooltip.h"
#include "platform/touch.h"

#define HANDLER_PRIORITY 50

#define BOX_Z 500
#define BUTTON_Z (BOX_Z + 1)
#define SHADE_Z (BOX_Z - 1)

#define CHOICE_COUNT 5
#define FIRST_BUTTON_ID 500
#define BUTTON_SPACING 87
#define BUTTON_RIGHT 83
#define BUTTON_BOTTOM 15

#define TEXT_WIDTH 342
#define TITLE_TOP 9
#define TITLE_HEIGHT 31
#define TEXT_MARGIN 6
#define TEXT_PADDING 12

#define KEY_ENTER 13
#define KEY_ESCAPE 27

enum {
    SHORTCUT_ENTER = 1,
    SHORTCUT_ESCAPE
};

typedef struct {
    int button;
    char *text;
    int shortcut;
} Choice;

static const Point frameSize = {386, 564};
static const Rect margins = {16, 58, 364, 501};
static Anim box = {"", 0, 1, 1};
static Choice choices[CHOICE_COUNT] = {
    {MSGDLG_CLOSE, "interfaceh:CLOSE", SHORTCUT_ENTER},
    {MSGDLG_CANCEL, "interfaceh:CANCEL", SHORTCUT_ESCAPE},
    {MSGDLG_OK, "interfaceh:OK", SHORTCUT_ENTER},
    {MSGDLG_NO, "interfaceh:NO", SHORTCUT_ESCAPE},
    {MSGDLG_YES, "interfaceh:YES", SHORTCUT_ENTER},
};

static Surface *backdrop;
static Font textFont;
static Font titleFont;
static int shownButtons;
static int done;
static int result;

static void msgdlg_Tile(Surface *dest, Rect *destRect, Surface *tiles, const Rect *source);
static void msgdlg_DestroyButtons(void);
static void msgdlg_Open(int x, int y, char *title, char *text, int buttons);
static void msgdlg_CreateButtons(int x, int y, int width, int height, int buttons);
static int msgdlg_HandleEvent(Event *event);
static void msgdlg_ButtonClick(int hotspot, int x, int y);
static int msgdlg_IsButton(int hotspot);
static void msgdlg_Answer(int answer);
static void msgdlg_KeyPress(int key);
static int msgdlg_FindShortcut(int shortcut, int *button);
static void msgdlg_Cancel(void);

static void msgdlg_LoadBackdrop(void)
{
    backdrop =
        DRAW_LoadBitmap(PATH_Format("%s\\common\\dialogue\\msgbox\\backdrop.bmp", PATH_resources), MEMORY_SYSTEM);
}

static void msgdlg_FreeBackdrop(void)
{
    if (backdrop) {
        WINDRAW_DestroySurface(backdrop);
        backdrop = NULL;
    }
}

Surface *MSGDLG_CreateFrame(int width, int height, Surface *tiles, const Rect *margins)
{
    Surface *surface;
    SurfaceDesc desc;
    Rect inner, source, dest;

    surface = DRAW_CreateSurface(width, height);
    if (!surface)
        return surface;
    DRAW_GetSurfaceDesc(tiles, &desc);
    RECT_Set(&inner, margins->left, margins->top, width + margins->right - desc.width,
        height + margins->bottom - desc.height);
    RECT_Set(&source, 0, 0, margins->left, margins->top);
    RECT_Set(&dest, 0, 0, inner.left, inner.top);
    msgdlg_Tile(surface, &dest, tiles, &source);
    RECT_Set(&source, margins->left, 0, margins->right, margins->top);
    RECT_Set(&dest, inner.left, 0, inner.right, inner.top);
    msgdlg_Tile(surface, &dest, tiles, &source);
    RECT_Set(&source, margins->right, 0, desc.width, margins->top);
    RECT_Set(&dest, inner.right, 0, width, inner.top);
    msgdlg_Tile(surface, &dest, tiles, &source);
    RECT_Set(&source, 0, margins->top, margins->left, margins->bottom);
    RECT_Set(&dest, 0, inner.top, inner.left, inner.bottom);
    msgdlg_Tile(surface, &dest, tiles, &source);
    msgdlg_Tile(surface, &inner, tiles, margins);
    RECT_Set(&source, margins->right, margins->top, desc.width, margins->bottom);
    RECT_Set(&dest, inner.right, inner.top, width, inner.bottom);
    msgdlg_Tile(surface, &dest, tiles, &source);
    RECT_Set(&source, 0, margins->bottom, margins->left, desc.height);
    RECT_Set(&dest, 0, inner.bottom, inner.left, height);
    msgdlg_Tile(surface, &dest, tiles, &source);
    RECT_Set(&source, margins->left, margins->bottom, margins->right, desc.height);
    RECT_Set(&dest, inner.left, inner.bottom, inner.right, height);
    msgdlg_Tile(surface, &dest, tiles, &source);
    RECT_Set(&source, margins->right, margins->bottom, desc.width, desc.height);
    RECT_Set(&dest, inner.right, inner.bottom, width, height);
    msgdlg_Tile(surface, &dest, tiles, &source);
    return surface;
}

static void msgdlg_Tile(Surface *dest, Rect *destRect, Surface *tiles, const Rect *source)
{
    Point size, part, offset;
    Rect tile, clipped;
    int x, y;

    RECT_GetSize((Rect *)source, &size.x, &size.y);
    for (y = destRect->top; y < destRect->bottom; y += size.y) {
        for (x = destRect->left; x < destRect->right; x += size.x) {
            RECT_Make(&tile, x, y, size.x, size.y);
            RECT_Intersect(&clipped, &tile, destRect);
            RECT_GetSize(&clipped, &part.x, &part.y);
            offset.x = clipped.left - tile.left;
            offset.y = clipped.top - tile.top;
            DRAW_BltRect(dest, tiles, source->left + offset.x, source->top + offset.y, clipped.left, clipped.top,
                part.x, part.y, 0);
        }
    }
}

static void msgdlg_Close(void)
{
    if (SCENE_IsAdded(&box))
        SCENE_RemoveAnim(&box);
    if (box.surface) {
        WINDRAW_DestroySurface(box.surface);
        box.surface = NULL;
    }
    msgdlg_DestroyButtons();
    HANDLER_Remove(HANDLER_PRIORITY, msgdlg_HandleEvent);
}

static void msgdlg_DestroyButtons(void)
{
    int i;

    for (i = 0; i < CHOICE_COUNT; i++)
        BUTTON_Destroy(choices[i].button + FIRST_BUTTON_ID);
}

static int msgdlg_ShowAt(int x, int y, char *title, char *text, int buttons)
{
    Rect rect;
    int mode;

    GAME_Pause(1);
    HANDLER_Post(EVENT_DIALOG_OPEN, 0, 0, 0, 0, 0, 0, 0);
    TOUCH_SetDialog(1);
    BITFONT_Load(&textFont, "Comic Sans MS_10_");
    BITFONT_Load(&titleFont, "Amerigo BT_14_");
    msgdlg_LoadBackdrop();
    msgdlg_Open(x, y, title, text, buttons);
    msgdlg_FreeBackdrop();
    HANDLER_Add(HANDLER_PRIORITY, msgdlg_HandleEvent);
    SCENE_GetAnimRect(&box, &rect);
    DIALOG_ShowShade(&rect, SHADE_Z);
    TOOLTIP_Hide();
    done = 0;
    result = 0;
    mode = MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
    while (!done && GAME_Run())
        ;
    MOUSE_SetMode(mode);
    DIALOG_HideShade();
    DRAW_DestroyFont(&textFont);
    DRAW_DestroyFont(&titleFont);
    HANDLER_Post(EVENT_DIALOG_CLOSE, 0, 0, 0, 0, 0, 0, 0);
    TOUCH_SetDialog(0);
    GAME_Pause(0);
    return result;
}

static void msgdlg_Open(int x, int y, char *title, char *text, int buttons)
{
    SurfaceDesc screen;
    Rect rect;
    int height;

    height = DRAW_GetTextHeight(&textFont, text, TEXT_WIDTH - TEXT_PADDING) + TEXT_PADDING;
    DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &screen);
    if (x == -1)
        x = screen.width / 2 - (margins.left + TEXT_WIDTH + frameSize.x - margins.right) / 2;
    if (y == -1)
        y = screen.height / 2 - (margins.top + height + frameSize.y - margins.bottom) / 2;
    SCENE_AddAnim(&box, x, y, BOX_Z);
    SCENE_SetAnimHotspot(&box, HOTSPOT_RECT, 0, NULL);
    box.surface = MSGDLG_CreateFrame(margins.left + TEXT_WIDTH + frameSize.x - margins.right,
        margins.top + height + frameSize.y - margins.bottom, backdrop, &margins);
    SCENE_InvalidateAnim(&box, NULL);
    RECT_Make(&rect, margins.left, TITLE_TOP, TEXT_WIDTH, TITLE_HEIGHT);
    DRAW_PrintInRect(box.surface, &rect, ALIGN_CENTER | ALIGN_MIDDLE, &titleFont, 0, "%s", title);
    DRAW_DestroyFont(&titleFont);
    RECT_Make(&rect, margins.left + TEXT_MARGIN, margins.top + TEXT_MARGIN, TEXT_WIDTH - TEXT_PADDING, height);
    DRAW_PrintWrapped(box.surface, &rect, &textFont, 0, text);
    msgdlg_CreateButtons(x, y, TEXT_WIDTH, height, buttons);
}

static void msgdlg_CreateButtons(int x, int y, int width, int height, int buttons)
{
    Font *font = BUTTON_SetFont(DRAW_GetFont());
    int z = BUTTON_SetZ(BUTTON_Z);
    int i;

    x += margins.left + width - BUTTON_RIGHT;
    y += margins.top + height + BUTTON_BOTTOM;
    shownButtons = buttons;
    for (i = 0; i < CHOICE_COUNT; i++) {
        if (choices[i].button & buttons) {
            BUTTON_Create(choices[i].button + FIRST_BUTTON_ID, x, y, "..\\..\\common\\dialogue\\msgbox\\button_0",
                "..\\..\\common\\dialogue\\msgbox\\button_1", NULL, NULL, LANGUAGE_GetText(choices[i].text), NULL, 0);
            x -= BUTTON_SPACING;
        }
    }
    BUTTON_SetFont(font);
    BUTTON_SetZ(z);
}

int MSGDLG_Show(char *title, char *text, int buttons)
{
    return msgdlg_ShowAt(-1, -1, title, text, buttons);
}

int MSGDLG_IsOpen(void)
{
    return SCENE_IsAdded(&box);
}

static int msgdlg_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        msgdlg_Cancel();
        return 0;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_MOUSE_DOWN:
        BUTTON_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        msgdlg_KeyPress(event->position);
        break;
    case EVENT_BUTTON_CLICK:
        msgdlg_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        return 1;
    }
    return 1;
}

static void msgdlg_ButtonClick(int hotspot, int x, int y)
{
    if (msgdlg_IsButton(hotspot))
        msgdlg_Answer(hotspot - FIRST_BUTTON_ID);
}

static int msgdlg_IsButton(int hotspot)
{
    int i;

    for (i = 0; i < CHOICE_COUNT; i++)
        if (choices[i].button == hotspot - FIRST_BUTTON_ID)
            return 1;
    return 0;
}

static void msgdlg_Answer(int answer)
{
    msgdlg_Close();
    done = 1;
    result = answer;
}

static void msgdlg_KeyPress(int key)
{
    int button;

    switch (key) {
    case KEY_ENTER:
        if (msgdlg_FindShortcut(SHORTCUT_ENTER, &button))
            msgdlg_Answer(button);
        break;
    case KEY_ESCAPE:
        if (msgdlg_FindShortcut(SHORTCUT_ESCAPE, &button))
            msgdlg_Answer(button);
        break;
    }
}

static int msgdlg_FindShortcut(int shortcut, int *button)
{
    int i;

    for (i = 0; i < CHOICE_COUNT; i++) {
        Choice *choice = &choices[i];

        if ((choice->button & shownButtons) && choice->shortcut == shortcut) {
            *button = choice->button;
            return 1;
        }
    }
    return 0;
}

static void msgdlg_Cancel(void)
{
    msgdlg_Answer(MSGDLG_CANCEL);
}
