#pragma once

#include "engine/draw.h"
#include "engine/rect.h"
#include "engine/scene.h"
#include "engine/types.h"

#define LISTBOX_ROWS 32

#define LISTBOX_SHARED_SURFACES 1

typedef struct {
    Surface *surface;
    intptr_t value;
} ListItem;

typedef struct {
    int active;
    int unused;
    Rect rect;
    int selected;
    int count;
    int top;
    int visibleRows;
    int rowWidth;
    int rowHeight;
    Anim highlight;
    int highlightColor;
    Anim rows[LISTBOX_ROWS];
    ListItem *items;
    int capacity;
    int z;
    int flags;
} Listbox;

int LISTBOX_Create(Listbox *list, Rect *rect, Surface **surfaces, intptr_t *values, int count, int flags);
int LISTBOX_CreateText(Listbox *list, Rect *rect, char **texts, intptr_t *values, int count);
void LISTBOX_Destroy(Listbox *list);
int LISTBOX_Add(Listbox *list, Surface *surface, intptr_t value);
int LISTBOX_AddText(Listbox *list, char *text, intptr_t value);
int LISTBOX_RemoveSelected(Listbox *list);
void LISTBOX_Clear(Listbox *list);
int LISTBOX_GetSelected(Listbox *list);
int LISTBOX_GetValues(Listbox *list, intptr_t *values, int count);
int LISTBOX_GetItem(Listbox *list, int index, Surface **surface, intptr_t *value);
int LISTBOX_SetItem(Listbox *list, int index, Surface *surface, intptr_t value);
void LISTBOX_Select(Listbox *list, int index);
void LISTBOX_MoveSelected(Listbox *list, int delta);
void LISTBOX_SetTop(Listbox *list, int top);
void LISTBOX_Scroll(Listbox *list, int delta);
int LISTBOX_Click(Listbox *list, int x, int y);
int LISTBOX_KeyPress(Listbox *list, int key);
void LISTBOX_SetHighlightColor(Listbox *list, int color);
Surface *LISTBOX_CreateTextSurface(char *text, Point *size);
int LISTBOX_SetZ(int z);
Font *LISTBOX_SetFont(Font *font);
