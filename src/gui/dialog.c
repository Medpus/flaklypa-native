#include "gui/dialog.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "engine/handler.h"
#include "engine/mouse.h"
#include "engine/path.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/slider.h"
#include "gui/tooltip.h"
#include "platform/touch.h"

#define SHADE_COLOR 0x402020
#define COLOR_KEY 0xff00

enum {
    DIALOG_BUTTON = 1,
    DIALOG_RADIO
};

static int cursorMode;
static Surface *shadeSurface;
static Anim shade = {"", 0, 1, 1};

static void dialog_GetScreenSize(int *width, int *height);
static void dialog_CreateShade(void);
static void dialog_DestroyShade(void);
static void dialog_AddButton(Dialog *dialog, int type, int group, int id, int x, int y, char *normal, char *pressed,
    char *disabled, char *alternate, char *text, char *hint, int flags);

int DIALOG_IsOpen(Dialog *dialog)
{
    return SCENE_IsAdded(&dialog->backdrop) != 0;
}

void DIALOG_Center(int *x, int *y, int width, int height, int align)
{
    Point size;
    Rect screen;

    dialog_GetScreenSize(&size.x, &size.y);
    RECT_Make(&screen, 0, 0, size.x, size.y);
    RECT_Align(x, y, width, height, &screen, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void dialog_GetScreenSize(int *width, int *height)
{
    SurfaceDesc desc;

    DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
    if (width)
        *width = desc.width;
    if (height)
        *height = desc.height;
}

void DIALOG_ShowShade(Rect *viewport, int z)
{
    if (!shadeSurface)
        dialog_CreateShade();
    if (!SCENE_IsAdded(&shade))
        SCENE_AddAnim(&shade, -1, -1, z);
    SCENE_SetViewport(viewport);
}

static void dialog_CreateShade(void)
{
    Surface *surface;
    SurfaceDesc desc;
    unsigned short colors[2];
    unsigned short *line;
    int x, y;

    if (!shadeSurface) {
        surface = DRAW_CreateSurface(SCENE_WIDTH, SCENE_HEIGHT);
        colors[0] = WINDRAW_GetCompatibleColor(surface, COLOR_KEY);
        colors[1] = WINDRAW_GetCompatibleColor(surface, SHADE_COLOR);
        DRAW_LockSurface(surface, &desc);
        line = desc.pixels;
        for (y = 0; y < SCENE_HEIGHT; y++) {
            for (x = 0; x < SCENE_WIDTH; x++)
                line[x] = colors[(x + y) % 2];
            line = (unsigned short *)((char *)line + desc.pitch);
        }
        WINDRAW_UnlockSurface(surface);
        shadeSurface = surface;
        shade.surface = surface;
    }
}

void DIALOG_HideShade(void)
{
    if (SCENE_IsAdded(&shade))
        SCENE_RemoveAnim(&shade);
    SCENE_SetViewport(NULL);
}

void DIALOG_Exit(void)
{
    dialog_DestroyShade();
}

static void dialog_DestroyShade(void)
{
    if (SCENE_IsAdded(&shade))
        SCENE_RemoveAnim(&shade);
    if (shadeSurface)
        WINDRAW_DestroySurface(shadeSurface);
    shadeSurface = NULL;
}

void DIALOG_Open(Dialog *dialog, int x, int y, int z)
{
    Anim *backdrop;

    HANDLER_Post(EVENT_DIALOG_OPEN, 0, 0, 0, 0, 0, 0, 0);
    TOUCH_SetDialog(1);
    backdrop = &dialog->backdrop;
    memset(backdrop, 0, sizeof(*backdrop));
    sprintf(backdrop->name, "../../common/dialogue/%s/backdrop", dialog->name);
    backdrop->animated = 0;
    backdrop->visible = 1;
    backdrop->transparent = 1;
    backdrop->flags = 0;
    backdrop->hotspot = 0;
    dialog->unused = 0;
    cursorMode = MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
    TOOLTIP_Hide();
    SCENE_AddAnim(backdrop, x, y, z);
    SCENE_SetAnimHotspot(backdrop, HOTSPOT_BITMAP, 0,
        PATH_Format("%s/common/dialogue/%s/hotspot.bmp", PATH_resources, dialog->name));
    SCENE_GetAnimRect(backdrop, &dialog->rect);
    if (dialog->shaded)
        DIALOG_ShowShade(&dialog->rect, z - 1);
}

void DIALOG_Close(Dialog *dialog)
{
    MOUSE_SetMode(cursorMode);
    SCENE_RemoveAnim(&dialog->backdrop);
    SCENE_SetViewport(NULL);
    DIALOG_HideShade();
    HANDLER_Post(EVENT_DIALOG_CLOSE, 0, 0, 0, 0, 0, 0, 0);
    TOUCH_SetDialog(0);
}

void DIALOG_AddButton(Dialog *dialog, int id, int x, int y, char *normal, char *pressed, char *disabled,
    char *alternate, char *text, char *hint, int flags)
{
    dialog_AddButton(dialog, DIALOG_BUTTON, 0, id, x, y, normal, pressed, disabled, alternate, text, hint, flags);
}

static void dialog_AddButton(Dialog *dialog, int type, int group, int id, int x, int y, char *normal, char *pressed,
    char *disabled, char *alternate, char *text, char *hint, int flags)
{
    char normalPath[PATH_SIZE] = "";
    char pressedPath[PATH_SIZE] = "";
    char disabledPath[PATH_SIZE] = "";
    char alternatePath[PATH_SIZE] = "";

    if (normal) {
        sprintf(normalPath, "../../common/dialogue/%s/%s", dialog->name, normal);
        normal = normalPath;
    }
    if (pressed) {
        sprintf(pressedPath, "../../common/dialogue/%s/%s", dialog->name, pressed);
        pressed = pressedPath;
    }
    if (disabled) {
        sprintf(disabledPath, "../../common/dialogue/%s/%s", dialog->name, disabled);
        disabled = disabledPath;
    }
    if (alternate) {
        sprintf(alternatePath, "../../common/dialogue/%s/%s", dialog->name, alternate);
        alternate = alternatePath;
    }
    switch (type) {
    case DIALOG_BUTTON:
        BUTTON_Create(id, x + dialog->rect.left, y + dialog->rect.top, normal, pressed, disabled, alternate, text, hint,
            flags);
        break;
    case DIALOG_RADIO:
        BUTTON_CreateRadio(group, id, x + dialog->rect.left, y + dialog->rect.top, normal, pressed, disabled, alternate,
            text, hint, flags);
        break;
    }
}

void DIALOG_AddRadioButton(Dialog *dialog, int group, int id, int x, int y, char *normal, char *pressed, char *disabled,
    char *alternate, char *text, char *hint, int flags)
{
    dialog_AddButton(dialog, DIALOG_RADIO, group, id, x, y, normal, pressed, disabled, alternate, text, hint, flags);
}

void DIALOG_AddLabel(Dialog *dialog, Anim *label, int x, int y, int width, int height, int z)
{
    LABEL_Create(label, x + dialog->rect.left, y + dialog->rect.top, width, height, z);
}

void DIALOG_AddText(Dialog *dialog, Anim *label, const Rect *rect, int z, Font *font, char *text, int align)
{
    Rect moved;

    moved.top = rect->top + dialog->rect.top;
    moved.left = rect->left + dialog->rect.left;
    moved.bottom = rect->bottom + dialog->rect.top;
    moved.right = rect->right + dialog->rect.left;
    LABEL_CreateText(label, &moved, z, font, text, align);
}

void DIALOG_AddSlider(Dialog *dialog, int id, int x, int y, int width, int height, char *thumb, int flags)
{
    char thumbPath[PATH_SIZE] = "";

    if (thumb) {
        sprintf(thumbPath, "../../common/dialogue/%s/%s", dialog->name, thumb);
        thumb = thumbPath;
    }
    SLIDER_Create(id, x + dialog->rect.left, y + dialog->rect.top, width, height, thumb, flags);
}

void DIALOG_AddScrollButton(Dialog *dialog, int slider, int x, int y, char *normal, char *pressed, int flags)
{
    char normalPath[PATH_SIZE] = "";
    char pressedPath[PATH_SIZE] = "";

    if (normal) {
        sprintf(normalPath, "../../common/dialogue/%s/%s", dialog->name, normal);
        normal = normalPath;
    }
    if (pressed) {
        sprintf(pressedPath, "../../common/dialogue/%s/%s", dialog->name, pressed);
        pressed = pressedPath;
    }
    SLIDER_AddButton(slider, x + dialog->rect.left, y + dialog->rect.top, normal, pressed, flags);
}
