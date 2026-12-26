#include "gui/label.h"

#include <stddef.h>
#include <string.h>

#include "engine/rect.h"
#include "engine/windraw.h"

#define COLOR_KEY 0xff00

static int textColor;
static int opaque;

int LABEL_SetColor(int color)
{
    int previous = textColor;

    textColor = color;
    return previous;
}

int LABEL_SetOpaque(int newOpaque)
{
    int previous = opaque;

    opaque = newOpaque;
    return previous;
}

void LABEL_Destroy(Anim *label)
{
    if (SCENE_IsAdded(label))
        SCENE_RemoveAnim(label);
    if (label->surface) {
        WINDRAW_DestroySurface(label->surface);
        label->surface = NULL;
    }
}

void LABEL_Clear(Anim *label)
{
    WINDRAW_FillRect(label->surface, NULL, WINDRAW_GetCompatibleColor(label->surface, COLOR_KEY));
}

void LABEL_Invalidate(Anim *label)
{
    SCENE_InvalidateAnim(label, NULL);
}

void LABEL_Create(Anim *label, int x, int y, int width, int height, int z)
{
    LABEL_Destroy(label);
    memset(label, 0, sizeof(*label));
    label->surface = DRAW_CreateSurface(width, height);
    LABEL_Clear(label);
    label->animated = 0;
    label->visible = 1;
    label->transparent = !opaque;
    label->flags = 0;
    label->hotspot = 0;
    SCENE_AddAnim(label, x, y, z);
}

void LABEL_CreateInRect(Anim *label, Rect *rect, int z)
{
    Point size;

    RECT_GetSize(rect, &size.x, &size.y);
    LABEL_Create(label, rect->left, rect->top, size.x, size.y, z);
}

static void label_PrintInRect(Anim *label, Font *font, char *text, int align, Rect *rect)
{
    LABEL_Clear(label);
    DRAW_PrintInRect(label->surface, rect, align, font, textColor, "%s", text);
    LABEL_Invalidate(label);
}

void LABEL_Print(Anim *label, Font *font, char *text, int align)
{
    Rect rect;

    SCENE_GetAnimRect(label, &rect);
    RECT_MoveTo(&rect, 0, 0, &rect);
    label_PrintInRect(label, font, text, align, &rect);
}

void LABEL_SetText(Anim *label, Font *font, char *text)
{
    LABEL_Print(label, font, text, ALIGN_LEFT | ALIGN_TOP);
}

void LABEL_CreateText(Anim *label, Rect *rect, int z, Font *font, char *text, int align)
{
    Point position;
    Point size;

    DRAW_GetTextSize(&size.x, &size.y, font, "%s", text);
    RECT_Align(&position.x, &position.y, size.x, size.y, rect, align);
    LABEL_Create(label, position.x, position.y, size.x, size.y, z);
    LABEL_SetText(label, font, text);
}

void LABEL_Init(void)
{
}
