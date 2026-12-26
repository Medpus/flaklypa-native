#include "dialogs/colordlg.h"

#include <stddef.h>

#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"

#define OK_BUTTON 500
#define CANCEL_BUTTON 501
#define COLORDLG_Z 500
#define HOTSPOT_PALETTE 200
#define HANDLER_PRIORITY 50

static Dialog dialog = {"colordlg", 1};
static const Rect titleRect = {14, 9, 257, 39};
static const Rect previewRect = {125, 164, 145, 188};

static int done;
static Font font;
static int selected;
static Anim preview;
static int result;
static Anim title;
static Font titleFont;

static void colordlg_Open(void);
static void colordlg_SetColor(int color);
static int colordlg_HandleEvent(Event *event);
static void colordlg_Pick(int hotspot, int x, int y);
static int colordlg_GetColor(int x, int y);
static void colordlg_MouseDown(int hotspot, int x, int y);
static void colordlg_ButtonClick(int hotspot, int x, int y);
static void colordlg_Finish(int choice);
static void colordlg_Close(void);
static void colordlg_KeyPress(int key);
static void colordlg_EndScene(void);

int COLORDLG_Show(int *color)
{
    GAME_Pause(1);
    colordlg_Open();
    colordlg_SetColor(*color);
    done = 0;
    do {
    } while (GAME_Run() && !done);
    if (result == COLORDLG_OK)
        *color = selected;
    GAME_Pause(0);
    return result;
}

static void colordlg_SetColor(int color)
{
    Rect rect;
    Surface *surface;

    selected = color;
    COLORDLG_GrowRect(&previewRect, -1, &rect);
    RECT_MoveTo(&rect, 1, 1, &rect);
    surface = preview.surface;
    WINDRAW_FillRect(surface, &rect, WINDRAW_GetCompatibleColor(surface, color));
    LABEL_Invalidate(&preview);
}

void COLORDLG_GrowRect(const Rect *rect, int amount, Rect *grown)
{
    grown->left = rect->left - amount;
    grown->top = rect->top - amount;
    grown->right = rect->right + amount;
    grown->bottom = rect->bottom + amount;
}

static void colordlg_Open(void)
{
    Font *previousFont;
    int previousZ;
    Point size;

    BITFONT_Load(&font, "Amerigo BT_10_");
    BITFONT_Load(&titleFont, "Amerigo BT_14_");
    previousFont = BUTTON_SetFont(&font);
    previousZ = BUTTON_SetZ(COLORDLG_Z + 1);
    DIALOG_Open(&dialog, 260, 194, COLORDLG_Z);
    DIALOG_AddText(&dialog, &title, &titleRect, COLORDLG_Z + 1, &titleFont, LANGUAGE_GetText("colordlg:TITLE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddButton(&dialog, OK_BUTTON, 22, 164, "button_0", "button_1", 0, 0, LANGUAGE_GetText("interfaceh:OK"), 0,
        0);
    DIALOG_AddButton(&dialog, CANCEL_BUTTON, 168, 164, "button_0", "button_1", 0, 0,
        LANGUAGE_GetText("interfaceh:CANCEL"), 0, 0);
    RECT_GetSize((Rect *)&previewRect, &size.x, &size.y);
    DIALOG_AddLabel(&dialog, &preview, previewRect.left, previewRect.top, size.x, size.y, COLORDLG_Z + 1);
    HANDLER_Add(HANDLER_PRIORITY, colordlg_HandleEvent);
    BUTTON_SetFont(previousFont);
    BUTTON_SetZ(previousZ);
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&titleFont);
}

static int colordlg_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_MOUSE_DOWN:
        colordlg_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_DRAG:
        colordlg_Pick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_BUTTON_CLICK:
        colordlg_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_KEY_PRESS:
        colordlg_KeyPress(event->position);
        return 1;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_END_SCENE:
        colordlg_EndScene();
        return 0;
    }
    return 1;
}

static void colordlg_Pick(int hotspot, int x, int y)
{
    if (hotspot == HOTSPOT_PALETTE)
        colordlg_SetColor(colordlg_GetColor(x, y));
}

static int colordlg_GetColor(int x, int y)
{
    Surface *surface;
    HDC context;
    int color;

    if (!RECT_Contains(x, y, &dialog.rect))
        return 0;
    x -= dialog.rect.left;
    y -= dialog.rect.top;
    surface = dialog.backdrop.surface;
    WINDRAW_GetDC(surface, &context);
    color = GetPixel(context, x, y);
    WINDRAW_ReleaseDC(surface, context);
    return color;
}

static void colordlg_MouseDown(int hotspot, int x, int y)
{
    BUTTON_MouseDown(hotspot, x, y);
    colordlg_Pick(hotspot, x, y);
}

static void colordlg_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case OK_BUTTON:
        colordlg_Finish(COLORDLG_OK);
        break;
    case CANCEL_BUTTON:
        colordlg_Finish(COLORDLG_CANCEL);
        break;
    }
}

static void colordlg_Finish(int choice)
{
    colordlg_Close();
    done = 1;
    result = choice;
}

static void colordlg_Close(void)
{
    BUTTON_Destroy(OK_BUTTON);
    BUTTON_Destroy(CANCEL_BUTTON);
    LABEL_Destroy(&title);
    LABEL_Destroy(&preview);
    HANDLER_Remove(HANDLER_PRIORITY, colordlg_HandleEvent);
    DIALOG_Close(&dialog);
}

static void colordlg_KeyPress(int key)
{
    switch (key) {
    case VK_RETURN:
        colordlg_Finish(COLORDLG_OK);
        break;
    case VK_ESCAPE:
        colordlg_Finish(COLORDLG_CANCEL);
        break;
    }
}

static void colordlg_EndScene(void)
{
    colordlg_Finish(COLORDLG_CANCEL);
}
