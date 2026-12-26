#include "gui/listbox.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "engine/array.h"
#include "engine/macros.h"
#include "engine/platform.h"
#include "engine/windraw.h"

#define GROWTH 32
#define COLOR_KEY 0xff00
#define TEXT_COLOR 0x9fece8
#define HIGHLIGHT_COLOR 0x3e5167

static Font *font;
static int depth;
static int defaultRows = LISTBOX_ROWS;

static void listbox_Redraw(Listbox *list);
static void listbox_ShowHighlight(Listbox *list);
static void listbox_HideHighlight(Listbox *list);
static void listbox_DrawRows(Listbox *list, int first, int count);
static int listbox_ClipRows(int first, int count, int otherFirst, int otherCount, int *start, int *length);
static int listbox_RowsOverlap(int first, int count, int otherFirst, int otherCount);
static void listbox_CreateHighlight(Listbox *list);
static void listbox_DestroyHighlight(Listbox *list);
static int listbox_GetRowAt(Listbox *list, int x, int y);
static int listbox_Insert(Listbox *list, int index, Surface *surface, intptr_t value);
static int listbox_Grow(Listbox *list);
static int listbox_Layout(Listbox *list);
static int listbox_Remove(Listbox *list, int index);
static void listbox_HideRows(Listbox *list, int first, int count);
static void listbox_FreeItems(Listbox *list);
static void listbox_HideAll(Listbox *list);
static void listbox_MeasureText(char *text, const Point *minimum, const Point *maximum, Point *size);
static Surface *listbox_DrawText(char *text, const Point *size);
static int listbox_Alloc(Listbox *list, int count);
static void listbox_InitRows(Listbox *list);
static void listbox_DrawTexts(char **texts, Surface **surfaces, int count, const Point *maximum);

static void listbox_MoveSelection(Listbox *list, int delta)
{
    if (list->count > 0) {
        int index = CLAMP(list->selected + delta, 0, list->count - 1);

        if (index != list->selected)
            LISTBOX_Select(list, index);
    }
}

void LISTBOX_SetTop(Listbox *list, int top)
{
    if (list->count > 0) {
        int excess;

        top = CLAMP(top, 0, list->count - 1);
        excess = list->count - list->visibleRows - top;
        if (excess < 0)
            top += excess;
        top = MAX(top, 0);
        if (list->top != top) {
            list->top = top;
            listbox_Redraw(list);
        }
    }
}

static void listbox_Redraw(Listbox *list)
{
    listbox_DrawRows(list, list->top, list->visibleRows);
    listbox_ShowHighlight(list);
}

static void listbox_ShowHighlight(Listbox *list)
{
    if (list->count > 0 && list->top <= list->selected && list->selected < list->top + list->visibleRows) {
        int y = (list->selected - list->top) * list->rowHeight + list->rect.top;
        Anim *highlight = &list->highlight;

        if (SCENE_IsAdded(highlight))
            SCENE_MoveAnim(highlight, list->rect.left, y);
        else
            SCENE_AddAnim(highlight, list->rect.left, y, list->z);
    } else {
        listbox_HideHighlight(list);
    }
}

static void listbox_HideHighlight(Listbox *list)
{
    if (SCENE_IsAdded(&list->highlight))
        SCENE_RemoveAnim(&list->highlight);
}

static void listbox_DrawRows(Listbox *list, int first, int count)
{
    int row, y;

    if (!listbox_ClipRows(list->top, list->visibleRows, first, count, &first, &count))
        return;
    first -= list->top;
    y = first * list->rowHeight + list->rect.top;
    for (row = first; row < first + count; row++) {
        Anim *anim = &list->rows[row];

        if (list->count <= list->top + row)
            break;
        if (SCENE_IsAdded(anim))
            SCENE_RemoveAnim(anim);
        anim->surface = list->items[list->top + row].surface;
        SCENE_AddAnim(anim, list->rect.left, y, list->z + 1);
        y += list->rowHeight;
    }
}

static int listbox_ClipRows(int first, int count, int otherFirst, int otherCount, int *start, int *length)
{
    if (!listbox_RowsOverlap(first, count, otherFirst, otherCount))
        return 0;
    *start = MAX(first, otherFirst);
    *length = MIN(first + count, otherFirst + otherCount);
    *length -= *start;
    return 1;
}

static int listbox_RowsOverlap(int first, int count, int otherFirst, int otherCount)
{
    return first + count > otherFirst && otherFirst + otherCount > first;
}

void LISTBOX_Scroll(Listbox *list, int delta)
{
    LISTBOX_SetTop(list, list->top + delta);
}

void LISTBOX_SetHighlightColor(Listbox *list, int color)
{
    list->highlightColor = color;
    listbox_CreateHighlight(list);
}

static void listbox_CreateHighlight(Listbox *list)
{
    listbox_DestroyHighlight(list);
    if (list->count > 0) {
        Anim *highlight = &list->highlight;

        highlight->animated = 0;
        highlight->visible = 1;
        highlight->transparent = 0;
        highlight->flags = 0;
        highlight->hotspot = 0;
        highlight->surface = DRAW_CreateSurface(list->rowWidth, list->rowHeight);
        WINDRAW_FillRect(highlight->surface, NULL,
            WINDRAW_GetCompatibleColor(highlight->surface, list->highlightColor));
    }
}

static void listbox_DestroyHighlight(Listbox *list)
{
    Anim *highlight = &list->highlight;

    if (SCENE_IsAdded(highlight))
        SCENE_RemoveAnim(highlight);
    if (highlight->surface)
        WINDRAW_DestroySurface(highlight->surface);
    highlight->surface = NULL;
}

void LISTBOX_Select(Listbox *list, int index)
{
    index = CLAMP(index, 0, list->count - 1);
    list->selected = index;
    if (list->top <= index && index < list->top + list->visibleRows) {
        listbox_ShowHighlight(list);
        return;
    }
    if (list->top < index)
        index = index - list->visibleRows + 1;
    LISTBOX_SetTop(list, index);
}

int LISTBOX_Click(Listbox *list, int x, int y)
{
    int row = listbox_GetRowAt(list, x, y);

    if (row >= 0 && row < list->count) {
        if (list->selected != row)
            LISTBOX_Select(list, row);
        return row;
    }
    return -1;
}

static int listbox_GetRowAt(Listbox *list, int x, int y)
{
    if (RECT_Contains(x, y, &list->rect) && list->count > 0) {
        Point size;
        int row;

        RECT_GetSize(&list->rect, &size.x, &size.y);
        row = (y - list->rect.top) / list->rowHeight + list->top;
        if (row >= 0 && row < list->count)
            return row;
    }
    return -1;
}

int LISTBOX_KeyPress(Listbox *list, int key)
{
    if (list->count > 0) {
        switch (key) {
        case VK_UP:
            listbox_MoveSelection(list, -1);
            return list->selected;
        case VK_DOWN:
            listbox_MoveSelection(list, 1);
            return list->selected;
        case VK_PRIOR:
            LISTBOX_Scroll(list, -list->visibleRows);
            return list->selected;
        case VK_NEXT:
            LISTBOX_Scroll(list, list->visibleRows);
            return list->selected;
        case VK_HOME:
            LISTBOX_Select(list, 0);
            return list->selected;
        case VK_END:
            LISTBOX_Select(list, list->count - 1);
            return list->selected;
        }
    }
    return -1;
}

int LISTBOX_Add(Listbox *list, Surface *surface, intptr_t value)
{
    int index = list->count > 0 ? list->selected + 1 : 0;

    if (!listbox_Insert(list, index, surface, value))
        return 0;
    LISTBOX_Select(list, index);
    return 1;
}

static int listbox_Insert(Listbox *list, int index, Surface *surface, intptr_t value)
{
    ListItem item;

    if (list->capacity <= list->count && !listbox_Grow(list))
        return 0;
    index = CLAMP(index, 0, list->count);
    item.surface = surface;
    item.value = value;
    list->count = ARRAY_Insert(list->items, list->count, sizeof(*list->items), index, &item);
    if (list->count == 1) {
        listbox_Layout(list);
        listbox_CreateHighlight(list);
    }
    listbox_DrawRows(list, index, list->visibleRows);
    return 1;
}

static int listbox_Grow(Listbox *list)
{
    ListItem *items;

    if (!list->items)
        items = malloc(GROWTH * sizeof(*items));
    else
        items = realloc(list->items, (list->capacity + GROWTH) * sizeof(*items));
    if (!items)
        return 0;
    list->items = items;
    list->capacity += GROWTH;
    return 1;
}

static int listbox_Layout(Listbox *list)
{
    SurfaceDesc desc;
    Point size;

    if (list->count <= 0)
        return 0;
    DRAW_GetSurfaceDesc(list->items[0].surface, &desc);
    if (desc.height <= 0)
        return 0;
    RECT_GetSize(&list->rect, &size.x, &size.y);
    list->rowWidth = size.x;
    list->rowHeight = desc.height;
    list->visibleRows = MIN(size.y / desc.height, LISTBOX_ROWS);
    return 1;
}

int LISTBOX_RemoveSelected(Listbox *list)
{
    if (!listbox_Remove(list, list->selected))
        return 0;
    if (list->count <= list->selected)
        LISTBOX_Select(list, list->count - 1);
    return 1;
}

static int listbox_Remove(Listbox *list, int index)
{
    if (index >= 0 && index < list->count) {
        Surface *surface = list->items[index].surface;

        list->count = ARRAY_Remove(list->items, list->count, sizeof(*list->items), index);
        if (!(list->flags & LISTBOX_SHARED_SURFACES))
            WINDRAW_DestroySurface(surface);
        listbox_HideRows(list, index, list->visibleRows);
        listbox_DrawRows(list, index, list->visibleRows);
        if (list->count <= 0)
            listbox_HideHighlight(list);
        return 1;
    }
    return 0;
}

static void listbox_HideRows(Listbox *list, int first, int count)
{
    int row;

    if (!listbox_ClipRows(list->top, list->visibleRows, first, count, &first, &count))
        return;
    first -= list->top;
    for (row = first; row < first + count; row++) {
        Anim *anim = &list->rows[row];

        if (SCENE_IsAdded(anim))
            SCENE_RemoveAnim(anim);
    }
}

void LISTBOX_MoveSelected(Listbox *list, int delta)
{
    if (list->count > 0) {
        int index = CLAMP(list->selected + delta, 0, list->count - 1);

        if (index != list->selected) {
            ListItem item = list->items[list->selected];

            ARRAY_Remove(list->items, list->count, sizeof(*list->items), list->selected);
            ARRAY_Insert(list->items, list->count - 1, sizeof(*list->items), index, &item);
            listbox_DrawRows(list, list->selected, 1);
            listbox_DrawRows(list, index, 1);
            LISTBOX_Select(list, index);
        }
    }
}

void LISTBOX_Clear(Listbox *list)
{
    int i;

    listbox_HideAll(list);
    if (!(list->flags & LISTBOX_SHARED_SURFACES))
        for (i = 0; i < list->count; i++)
            WINDRAW_DestroySurface(list->items[i].surface);
    list->count = 0;
    list->selected = 0;
    list->top = 0;
    listbox_FreeItems(list);
}

static void listbox_FreeItems(Listbox *list)
{
    if (list->items)
        free(list->items);
    list->items = NULL;
    list->capacity = 0;
}

static void listbox_HideAll(Listbox *list)
{
    listbox_HideRows(list, list->top, list->visibleRows);
    listbox_HideHighlight(list);
}

Surface *LISTBOX_CreateTextSurface(char *text, Point *size)
{
    Point measured;

    if (!size) {
        listbox_MeasureText(text, NULL, NULL, &measured);
        size = &measured;
    }
    return listbox_DrawText(text, size);
}

static void listbox_MeasureText(char *text, const Point *minimum, const Point *maximum, Point *size)
{
    DRAW_GetTextExtent(font, text, strlen(text), &size->x, &size->y);
    if (minimum) {
        size->x = MAX(size->x, minimum->x);
        size->y = MAX(size->y, minimum->y);
    }
    if (maximum) {
        size->x = MIN(size->x, maximum->x);
        size->y = MIN(size->y, maximum->y);
    }
}

static Surface *listbox_DrawText(char *text, const Point *size)
{
    Surface *surface = DRAW_CreateSurface(size->x, size->y);

    if (!surface)
        return NULL;
    WINDRAW_FillRect(surface, NULL, WINDRAW_GetCompatibleColor(surface, COLOR_KEY));
    WINDRAW_SetColorKey(surface, WINDRAW_GetPixel(surface, 0, 0));
    DRAW_Print(surface, 0, 0, font, TEXT_COLOR, "%s", text);
    return surface;
}

int LISTBOX_Create(Listbox *list, Rect *rect, Surface **surfaces, intptr_t *values, int count, int flags)
{
    int i;

    memset(list, 0, sizeof(*list));
    listbox_InitRows(list);
    list->active = 1;
    list->rect = *rect;
    list->visibleRows = defaultRows;
    list->highlightColor = HIGHLIGHT_COLOR;
    list->z = depth;
    list->flags = flags;
    if (count > 0) {
        if (!listbox_Alloc(list, count))
            return 0;
        for (i = 0; i < count; i++) {
            ListItem *item = &list->items[i];

            item->surface = surfaces[i];
            item->value = values ? values[i] : 0;
        }
        list->count = count;
        listbox_Layout(list);
        listbox_CreateHighlight(list);
        listbox_Redraw(list);
    }
    return 1;
}

static int listbox_Alloc(Listbox *list, int count)
{
    listbox_FreeItems(list);
    list->items = malloc(count * sizeof(*list->items));
    if (!list->items)
        return 0;
    list->capacity = count;
    return 1;
}

static void listbox_InitRows(Listbox *list)
{
    int i;

    for (i = 0; i < LISTBOX_ROWS; i++) {
        Anim *anim = &list->rows[i];

        anim->animated = 0;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 0;
        anim->hotspot = 0;
    }
}

void LISTBOX_Destroy(Listbox *list)
{
    LISTBOX_Clear(list);
    listbox_DestroyHighlight(list);
    list->active = 0;
}

int LISTBOX_CreateText(Listbox *list, Rect *rect, char **texts, intptr_t *values, int count)
{
    Point size;
    Surface **surfaces = malloc(count * sizeof(*surfaces));

    if (!surfaces)
        return 0;
    if (!values)
        values = (intptr_t *)texts;
    RECT_GetSize(rect, &size.x, &size.y);
    listbox_DrawTexts(texts, surfaces, count, &size);
    LISTBOX_Create(list, rect, surfaces, values, count, 0);
    free(surfaces);
    return 1;
}

static void listbox_DrawTexts(char **texts, Surface **surfaces, int count, const Point *maximum)
{
    int i;

    for (i = 0; i < count; i++) {
        Point size;

        listbox_MeasureText(texts[i], NULL, maximum, &size);
        surfaces[i] = listbox_DrawText(texts[i], &size);
    }
}

int LISTBOX_AddText(Listbox *list, char *text, intptr_t value)
{
    Point size;
    Point textSize;
    Surface *surface;

    RECT_GetSize(&list->rect, &size.x, &size.y);
    listbox_MeasureText(text, NULL, &size, &textSize);
    surface = listbox_DrawText(text, &textSize);
    if (!surface)
        return 0;
    return LISTBOX_Add(list, surface, value);
}

int LISTBOX_GetSelected(Listbox *list)
{
    if (list->selected >= 0 && list->selected < list->count)
        return list->selected;
    return -1;
}

int LISTBOX_GetValues(Listbox *list, intptr_t *values, int count)
{
    int i;

    if (!values)
        return list->count;
    for (i = 0; i < list->count && i < count; i++)
        values[i] = list->items[i].value;
    return list->count;
}

int LISTBOX_GetItem(Listbox *list, int index, Surface **surface, intptr_t *value)
{
    if (surface)
        *surface = NULL;
    if (value)
        *value = 0;
    if (index >= 0 && index < list->count) {
        ListItem *item = &list->items[index];

        if (value)
            *value = item->value;
        if (surface && list->flags & LISTBOX_SHARED_SURFACES)
            *surface = item->surface;
        return 1;
    }
    return 0;
}

int LISTBOX_SetItem(Listbox *list, int index, Surface *surface, intptr_t value)
{
    if (index >= 0 && index < list->count) {
        ListItem *item = &list->items[index];

        item->value = value;
        if (!(list->flags & LISTBOX_SHARED_SURFACES))
            return 1;
        item->surface = surface;
        listbox_DrawRows(list, index, 1);
        return 1;
    }
    return 0;
}

int LISTBOX_SetZ(int z)
{
    int previous = depth;

    depth = z;
    return previous;
}

Font *LISTBOX_SetFont(Font *newFont)
{
    Font *previous = font;

    font = newFont;
    return previous;
}
