#include "activities/activity.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/colordlg.h"
#include "dialogs/editbox.h"
#include "dialogs/help.h"
#include "dialogs/inputdlg.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/config.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/print.h"
#include "engine/rect.h"
#include "engine/utils.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/listbox.h"
#include "gui/slider.h"
#include "gui/tooltip.h"

#define ITEM_COUNT 32
#define ITEM_Z -400
#define PAPER_Z -500
#define SELECTION_Z 50
#define HANDLE_Z (SELECTION_Z + 1)
#define FRAME_Z 200
#define LOGO_Z 201
#define LIST_Z 201
#define TITLE_Z 202
#define CONTROL_Z 250
#define COLOR_Z 251

#define FONT_COUNT 128
#define PICTURE_COUNT 128
#define SHAPE_COUNT 5
#define POLYGON_COUNT 3
#define POINT_COUNT 16
#define PREVIEW_PICTURE 0x80

#define TEXT_LENGTH 64
#define FILE_NAME_LENGTH 24
#define NAME_CHARACTERS (EDITBOX_ALPHANUMERIC | EDITBOX_DIGITS | EDITBOX_SPACES)
#define TEXT_CHARACTERS (NAME_CHARACTERS | EDITBOX_PUNCTUATION)
#define SHORT_PATH_SIZE 64
#define LONG_PATH_SIZE 1024
#define NUMBER_SIZE 16

#define PAPER_MARGIN_WIDTH 5
#define PAPER_MARGIN_HEIGHT 6
#define PAPER_RATIO 0.77746165f
#define SELECTION_BORDER 3
#define HANDLE_SIZE 16

#define ICON_WIDTH 200
#define ICON_HEIGHT 34
#define ICON_TEXT_X 40
#define ICON_TEXT_Y 8
#define COLOR_KEY 0xff00
#define HIGHLIGHT_COLOR 0x23234b
#define DEFAULT_COLOR 0xff0000
#define WHITE 0xffffff
#define FONT_LIST_SIZE 10
#define PREVIEW_SCALE 490.0f

#define SIZE_STEP 5
#define DEFAULT_SIZE 200
#define TEXT_MIN_SIZE 6
#define TEXT_MAX_SIZE 42
#define SHAPE_MIN_SIZE 20
#define SHAPE_MAX_SIZE 360
#define PICTURE_MIN_SIZE 40
#define PICTURE_MAX_SIZE 240

#define SPINNER_MIN 8
#define SPINNER_MAX 72
#define SPINNER_STEP 2
#define SPINNER_PIXELS 6

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_TEXT = 10,
    HOTSPOT_SHAPE,
    HOTSPOT_PICTURE,
    HOTSPOT_LIST_SLIDER = 20,
    HOTSPOT_COLOR = 50,
    HOTSPOT_UNUSED,
    HOTSPOT_LARGER = 52,
    HOTSPOT_SMALLER,
    HOTSPOT_EDIT,
    HOTSPOT_BOLD,
    HOTSPOT_ITALIC,
    HOTSPOT_UNDERLINE,
    HOTSPOT_ADD = 60,
    HOTSPOT_REMOVE,
    HOTSPOT_CLEAR,
    HOTSPOT_LAYOUT = 70,
    HOTSPOT_SAVE,
    HOTSPOT_PRINT,
    HOTSPOT_CLOSE = 100,
    HOTSPOT_RESIZE
};

enum {
    TOOL_GROUP = 1
};

enum {
    LAYOUT_PORTRAIT = 1,
    LAYOUT_LANDSCAPE
};

enum {
    SHAPE_RECTANGLE,
    SHAPE_ELLIPSE,
    SHAPE_DIAMOND,
    SHAPE_STAR5,
    SHAPE_STAR6
};

enum {
    STYLE_BOLD = 1,
    STYLE_ITALIC = 2,
    STYLE_UNDERLINE = 4
};

typedef struct {
    intptr_t font;
    int size;
    int color;
    int style;
    char string[TEXT_LENGTH + 1];
} TextItem;

typedef struct {
    int kind;
    int color;
    int width;
    int height;
} ShapeItem;

typedef struct {
    intptr_t picture;
    Surface *surface;
    float scaleX;
    float scaleY;
} PictureItem;

typedef struct {
    int used;
    int type;
    int z;
    Anim anim;
    union {
        TextItem text;
        ShapeItem shape;
        PictureItem picture;
    } data;
} Item;

typedef struct {
    int count;
    Item *items[ITEM_COUNT];
} ItemList;

typedef struct {
    int dragging;
    int x;
    int y;
    Rect rect;
    Anim label;
    int min;
    int max;
    int step;
    int pixels;
    int delta;
    int value;
} Spinner;

typedef struct {
    float x;
    float y;
} Vertex;

static int activity_AddText(void);
static void activity_Raise(Item *item);
static int activity_FindFreeItem(void);
static int activity_EditText(Item *item);
static int activity_ShowText(Item *item);
static int activity_GetStyle(void);
static int activity_AddShape(void);
static void activity_ShowShape(ShapeItem *shape, Anim *anim, int z);
static int activity_AddSelectedPicture(void);
static int activity_AddPicture(intptr_t picture);
static void activity_LoadPicture(PictureItem *picture, Anim *anim, int z);
static void activity_ShowPicture(PictureItem *picture, Anim *anim, int z);
static void activity_DrawPicture(HDC context, PictureItem *picture, Rect *rect);
static void activity_DrawShape(HDC context, ShapeItem *shape, Rect *rect);
static int activity_HandleEvent(Event *event);
static void activity_Begin(intptr_t data);
static void activity_InitSpinner(Spinner *spinner, const Rect *rect, int value);
static void activity_PrintSpinner(Spinner *spinner, int value);
static void activity_SelectTool(int tool);
static void activity_SetSpinnerRange(Spinner *spinner, int min, int max);
static int activity_GetSpinnerValue(Spinner *spinner);
static void activity_SetSpinnerValue(Spinner *spinner, int value);
static void activity_LoadFonts(void);
static int CALLBACK activity_AddFont(const LOGFONT *font, const TEXTMETRIC *metric, DWORD type, LPARAM param);
static int activity_CompareFonts(const void *first, const void *second);
static void activity_CreateShapeList(void);
static void activity_CreatePictureList(void);
static void activity_SetPaletteColor(int color);
static void activity_CreateButtons(void);
static void activity_End(void);
static void activity_Clear(void);
static void activity_Remove(int index);
static void activity_Deselect(void);
static void activity_MouseDown(int hotspot, int x, int y);
static void activity_SpinnerMouseDown(Spinner *spinner, int hotspot, int x, int y);
static void activity_RemoveSelected(void);
static void activity_ApplyRow(int row);
static void activity_ShowSelection(void);
static int activity_FindItem(int x, int y);
static int activity_IsItemAt(Item *item, int x, int y);
static void activity_ButtonClick(int hotspot, int x, int y);
static void activity_StepSpinner(Spinner *spinner, int delta);
static void activity_SetSelectedColor(int color);
static void activity_ResizeSelected(int width, int height);
static void activity_SortItems(ItemList *list);
static int activity_CompareZ(const void *first, const void *second);
static void CALLBACK activity_PrintPage(HDC context, void *data);
static void activity_DrawPage(HDC context, int width, int height, ItemList *list);
static void activity_DrawItem(HDC context, Item *item);
static void activity_DrawText(HDC context, TextItem *text, Rect *rect);
static void activity_SaveLayout(char *path);
static void activity_RightClick(int hotspot, int x, int y);
static void activity_Select(Item *item);
static void activity_SetStyleButtons(unsigned int style);
static void activity_UpdateSpinner(Item *item);
static int activity_FindRow(Listbox *list, intptr_t value);
static void activity_MouseUp(int hotspot, int x, int y);
static int activity_SpinnerMouseUp(Spinner *spinner, int hotspot, int x, int y);
static void activity_MouseDrag(int hotspot, int x, int y);
static void activity_SpinnerDrag(Spinner *spinner, int hotspot, int x, int y);
static void activity_Drag(int hotspot, int x, int y, Anim *anim, intptr_t data);
static void activity_MoveSelection(void);
static void activity_KeyPress(int key);
static void activity_Drop(int hotspot, int x, int y, Anim *anim, intptr_t data);
static void activity_SliderChange(int slider, int value);

static const Rect titleRect = {205, 23, 581, 73};
static const Rect paperRect = {10, 90, 543, 585};
static const Rect spinnerRect = {606, 392, 639, 427};
static const Rect listRect = {566, 138, 768, 376};
static const Rect colorRect = {566, 397, 594, 421};

static Tooltip tooltips[] = {
    {HOTSPOT_TEXT, "activity:TEXT"},
    {HOTSPOT_SHAPE, "activity:SHAPE"},
    {HOTSPOT_PICTURE, "activity:IMAGE"},
    {HOTSPOT_COLOR, "activity:COLOR"},
    {HOTSPOT_EDIT, "activity:EDIT"},
    {HOTSPOT_BOLD, "activity:BOLD"},
    {HOTSPOT_ITALIC, "activity:ITALIC"},
    {HOTSPOT_UNDERLINE, "activity:UNDERLINE"},
    {HOTSPOT_LAYOUT, "activity:LAYOUT"},
    {-1, NULL},
};
static char *shapeNames[SHAPE_COUNT] = {
    "activity:RECTANGLE", "activity:ELLIPSE", "activity:DIAMOND", "activity:STAR5", "activity:STAR6"};
static Vertex diamond[] = {{0.0f, 0.5f}, {0.5f, 0.0f}, {1.0f, 0.5f}, {0.5f, 1.0f}};
static Vertex star5[] = {{0.0f, 0.25f}, {0.375f, 0.25f}, {0.5f, 0.0f}, {0.625f, 0.25f}, {1.0f, 0.25f}, {0.75f, 0.5f},
    {0.875f, 1.0f}, {0.5f, 0.75f}, {0.125f, 1.0f}, {0.25f, 0.5f}};
static Vertex star6[] = {{0.0f, 0.25f}, {0.33f, 0.25f}, {0.5f, 0.0f}, {0.66f, 0.25f}, {1.0f, 0.25f}, {0.83f, 0.5f},
    {1.0f, 0.75f}, {0.66f, 0.75f}, {0.5f, 1.0f}, {0.33f, 0.75f}, {0.0f, 0.75f}, {0.17f, 0.5f}};
static Vertex *polygons[POLYGON_COUNT] = {diamond, star5, star6};
static int polygonSizes[POLYGON_COUNT] = {LENGTH(diamond), LENGTH(star5), LENGTH(star6)};
static int nextZ = ITEM_Z;
static Anim logo = {"logo", 0, 1, 1, 0, 0, 206, 29};
static Anim resizeHandle = {"resize", 0, 1, 0, 0, HOTSPOT_RESIZE};
static Anim closeButton = {"close", 0, 1, 0, 0, HOTSPOT_CLOSE};
static Anim paper = {"", 0, 1, 1};
static Anim topFrame = {"top", 0, 1};
static Anim leftFrame = {"left", 0, 1, 0, 0, 0, 0, 90};
static Anim rightFrame = {"right", 0, 1, 0, 0, 0, 544, 90};
static Anim bottomLeftFrame = {"bottomleft", 0, 1, 0, 0, 0, 0, 554};
static Anim bottomFrame = {"bottom", 0, 1, 0, 0, 0, 50, 586};

Scene ACTIVITY_scene = {SCENE_ACTIVITY, "activity", "sceneindex", "activity:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, activity_HandleEvent, SCENE_SHOWS_LOADING};

static Listbox list;
static ItemList sortedItems;
static Anim selectionFrame;
static int pictureCount;
static Anim titleLabel;
static Font mediumFont;
static Item *selected;
static int paperZ;
static char *fontNames[FONT_COUNT];
static Item items[ITEM_COUNT];
static Spinner spinner;
static int fontCount;
static int fontSmoothing;
static Surface *fontSurfaces[FONT_COUNT];
static int currentTool;
static int currentColor;
static Surface *pictureSurfaces[PICTURE_COUNT];
static Font smallFont;
static Anim colorLabel;
static LOGFONT fonts[FONT_COUNT];
static intptr_t fontValues[FONT_COUNT];
static intptr_t pictureValues[PICTURE_COUNT];
static ActivityArgs args;
static Surface *shapeSurfaces[SHAPE_COUNT];
static Font largeFont;

static void activity_GetPrintRect(Rect *rect)
{
    SCENE_GetAnimRect(&paper, rect);
    rect->left++;
    rect->top++;
    rect->right -= 4;
    rect->bottom -= 5;
}

static int activity_GetLayout(void)
{
    return BUTTON_GetState(HOTSPOT_LAYOUT) == BUTTON_PRESSED ? LAYOUT_LANDSCAPE : LAYOUT_PORTRAIT;
}

static void activity_CreatePaper(int layout)
{
    Rect margins = {17, 16, 81, 80};
    Point size;
    Point position;
    Surface *tiles;

    LABEL_Destroy(&paper);
    RECT_GetSize((Rect *)&paperRect, &size.x, &size.y);
    switch (layout) {
    case LAYOUT_PORTRAIT:
        size.x = ROUNDF(size.y * PAPER_RATIO);
        break;
    case LAYOUT_LANDSCAPE:
        size.y = ROUNDF(size.x * PAPER_RATIO);
        break;
    }
    tiles = SCENE_LoadSurface("paper");
    RECT_Align(&position.x, &position.y, size.x, size.y, (Rect *)&paperRect, ALIGN_CENTER | ALIGN_MIDDLE);
    position.x--;
    position.y--;
    size.x += PAPER_MARGIN_WIDTH;
    size.y += PAPER_MARGIN_HEIGHT;
    paper.surface = MSGDLG_CreateFrame(size.x, size.y, tiles, &margins);
    SCENE_AddAnim(&paper, position.x, position.y, paperZ);
    WINDRAW_DestroySurface(tiles);
}

static void activity_Add(void)
{
    int added;

    switch (currentTool) {
    case HOTSPOT_TEXT:
        added = activity_AddText();
        break;
    case HOTSPOT_SHAPE:
        added = activity_AddShape();
        break;
    case HOTSPOT_PICTURE:
        added = activity_AddSelectedPicture();
        break;
    }
    if (!added)
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("activity:OBJECTSMAX"), MSGDLG_OK);
}

static int activity_AddText(void)
{
    Item *item;
    int index;
    int row;

    index = activity_FindFreeItem();
    if (index < 0)
        return 0;
    item = &items[index];
    memset(item, 0, sizeof(*item));
    item->data.text.color = currentColor;
    item->data.text.size = spinner.value;
    item->data.text.style = activity_GetStyle();
    row = LISTBOX_GetSelected(&list);
    if (row >= 0) {
        LISTBOX_GetItem(&list, row, NULL, &item->data.text.font);
        if (activity_EditText(item) == 1) {
            item->used = 1;
            item->type = HOTSPOT_TEXT;
            activity_Raise(item);
        }
    }
    return 1;
}

static void activity_Raise(Item *item)
{
    if (nextZ < ITEM_Z || nextZ >= ITEM_Z + ITEM_COUNT) {
        int i;

        for (i = 0; i < ITEM_COUNT; i++) {
            if (items[i].used) {
                items[i].z -= ITEM_COUNT;
                SCENE_SetAnimZ(&items[i].anim, items[i].z);
            }
        }
        nextZ = ITEM_Z;
    }
    item->z = nextZ;
    nextZ++;
    SCENE_SetAnimZ(&item->anim, item->z);
}

static int activity_FindFreeItem(void)
{
    int i;

    for (i = 0; i < ITEM_COUNT; i++) {
        if (!items[i].used)
            return i;
    }
    return -1;
}

static int activity_EditText(Item *item)
{
    if (INPUTDLG_Show(245, 243, LANGUAGE_GetText("activity:EDITTEXT"), item->data.text.string, TEXT_LENGTH,
            TEXT_CHARACTERS, item->data.text.string)
        != INPUTDLG_OK)
        return 0;
    return activity_ShowText(item);
}

static int activity_ShowText(Item *item)
{
    Rect rect = paperRect;
    Font font;
    int color;
    TextItem *text;

    if (!strlen(item->data.text.string))
        return 2;
    text = &item->data.text;
    if (SCENE_IsAdded(&item->anim)) {
        SCENE_GetAnimRect(&item->anim, &rect);
        LABEL_Destroy(&item->anim);
    }
    DRAW_CreateFont(&font, ((LOGFONT *)text->font)->lfFaceName, text->size,
        text->style & STYLE_BOLD ? FONT_BOLD : FONT_NORMAL, text->style & STYLE_ITALIC, text->style & STYLE_UNDERLINE);
    color = LABEL_SetColor(text->color);
    LABEL_CreateText(&item->anim, &rect, item->z, &font, text->string, ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_SetColor(color);
    DRAW_DestroyFont(&font);
    return 1;
}

static int activity_GetStyle(void)
{
    int style = BUTTON_GetState(HOTSPOT_BOLD) == BUTTON_PRESSED;

    style |= BUTTON_GetState(HOTSPOT_ITALIC) == BUTTON_PRESSED ? STYLE_ITALIC : 0;
    style |= BUTTON_GetState(HOTSPOT_UNDERLINE) == BUTTON_PRESSED ? STYLE_UNDERLINE : 0;
    return style;
}

static int activity_AddShape(void)
{
    Item *item;
    ShapeItem *shape;
    int index;
    int kind;

    index = activity_FindFreeItem();
    if (index < 0)
        return 0;
    item = &items[index];
    memset(item, 0, sizeof(*item));
    shape = &item->data.shape;
    kind = LISTBOX_GetSelected(&list);
    if (kind >= 0) {
        shape->kind = kind;
        shape->color = currentColor;
        shape->height = spinner.value;
        shape->width = spinner.value;
        activity_ShowShape(shape, &item->anim, 0);
        item->used = 1;
        item->type = HOTSPOT_SHAPE;
        activity_Raise(item);
    }
    return 1;
}

static void activity_ShowShape(ShapeItem *shape, Anim *anim, int z)
{
    Rect rect = paperRect;
    Point position;
    HDC context;
    int opaque;

    if (SCENE_IsAdded(anim)) {
        SCENE_GetAnimRect(anim, &rect);
        LABEL_Destroy(anim);
    }
    RECT_Align(&position.x, &position.y, shape->width, shape->height, &rect, ALIGN_CENTER | ALIGN_MIDDLE);
    RECT_Make(&rect, position.x, position.y, shape->width, shape->height);
    opaque = shape->kind == SHAPE_RECTANGLE;
    opaque = LABEL_SetOpaque(opaque);
    LABEL_CreateInRect(anim, &rect, z);
    LABEL_SetOpaque(opaque);
    RECT_MoveTo(&rect, 0, 0, &rect);
    WINDRAW_GetDC(anim->surface, &context);
    activity_DrawShape(context, shape, &rect);
    WINDRAW_ReleaseDC(anim->surface, context);
    LABEL_Invalidate(anim);
}

static int activity_AddSelectedPicture(void)
{
    intptr_t picture;

    picture = LISTBOX_GetSelected(&list);
    if (picture < 0)
        return 1;
    LISTBOX_GetItem(&list, picture, NULL, &picture);
    return activity_AddPicture(picture);
}

static int activity_AddPicture(intptr_t picture)
{
    Item *item;
    PictureItem *data;
    int index;

    index = activity_FindFreeItem();
    if (index < 0)
        return 0;
    item = &items[index];
    memset(item, 0, sizeof(*item));
    data = &item->data.picture;
    data->picture = picture;
    data->scaleY = data->scaleX = spinner.value / PREVIEW_SCALE;
    activity_LoadPicture(data, &item->anim, 0);
    item->used = 1;
    item->type = HOTSPOT_PICTURE;
    activity_Raise(item);
    return 1;
}

static void activity_LoadPicture(PictureItem *picture, Anim *anim, int z)
{
    SurfaceDesc desc;
    char path[SHORT_PATH_SIZE];
    char file[LONG_PATH_SIZE];

    if (picture->surface) {
        WINDRAW_DestroySurface(picture->surface);
        picture->surface = NULL;
    }
    if (picture->picture < PREVIEW_PICTURE) {
        AWARDDLG_GetPictureFile(picture->picture, file);
        sprintf(path, "..\\..\\common\\bitmap\\large\\%s", file);
        picture->surface = SCENE_LoadSurface(path);
        DRAW_GetSurfaceDesc(picture->surface, &desc);
    } else {
        DRAW_GetSurfaceDesc(args.picture, &desc);
        picture->surface = DRAW_CreateSurface(desc.width, desc.height);
        WINDRAW_Blt(picture->surface, 0, 0, args.picture, NULL, 0);
    }
    activity_ShowPicture(picture, anim, z);
}

static void activity_ShowPicture(PictureItem *picture, Anim *anim, int z)
{
    Rect rect = paperRect;
    SurfaceDesc desc;
    Point position;
    HDC context;
    int width;
    int height;
    int opaque;

    if (SCENE_IsAdded(anim)) {
        SCENE_GetAnimRect(anim, &rect);
        LABEL_Destroy(anim);
    }
    DRAW_GetSurfaceDesc(picture->surface, &desc);
    width = ROUNDF(desc.width * picture->scaleX);
    height = ROUNDF(desc.height * picture->scaleY);
    RECT_Align(&position.x, &position.y, width, height, &rect, ALIGN_CENTER | ALIGN_MIDDLE);
    RECT_Make(&rect, position.x, position.y, width, height);
    opaque = LABEL_SetOpaque(1);
    LABEL_CreateInRect(anim, &rect, z);
    LABEL_SetOpaque(opaque);
    RECT_MoveTo(&rect, 0, 0, &rect);
    WINDRAW_GetDC(anim->surface, &context);
    activity_DrawPicture(context, picture, &rect);
    WINDRAW_ReleaseDC(anim->surface, context);
}

static void activity_DrawPicture(HDC context, PictureItem *picture, Rect *rect)
{
    SurfaceDesc desc;
    Point size;
    HDC source;
    int mode;

    RECT_GetSize(rect, &size.x, &size.y);
    DRAW_GetSurfaceDesc(picture->surface, &desc);
    WINDRAW_GetDC(picture->surface, &source);
    mode = SetStretchBltMode(context, HALFTONE);
    StretchBlt(context, rect->left, rect->top, size.x, size.y, source, 0, 0, desc.width, desc.height, SRCCOPY);
    SetStretchBltMode(context, mode);
    WINDRAW_ReleaseDC(picture->surface, source);
}

static void activity_DrawShape(HDC context, ShapeItem *shape, Rect *rect)
{
    POINT points[POINT_COUNT];
    Point size;
    HBRUSH brush;
    HGDIOBJ previous;

    brush = CreateSolidBrush(shape->color);
    previous = SelectObject(context, brush);
    switch (shape->kind) {
    case SHAPE_RECTANGLE:
        Rectangle(context, rect->left, rect->top, rect->right, rect->bottom);
        break;
    case SHAPE_ELLIPSE:
        Ellipse(context, rect->left, rect->top, rect->right, rect->bottom);
        break;
    case SHAPE_DIAMOND:
    case SHAPE_STAR5:
    case SHAPE_STAR6: {
        Vertex *vertices;
        int count;
        int i;

        RECT_GetSize(rect, &size.x, &size.y);
        count = polygonSizes[shape->kind - SHAPE_DIAMOND];
        vertices = polygons[shape->kind - SHAPE_DIAMOND];
        for (i = 0; i < count; i++) {
            points[i].x = rect->left + ROUNDF(size.x * vertices[i].x);
            points[i].y = rect->top + ROUNDF(size.y * vertices[i].y);
        }
        Polygon(context, points, count);
        break;
    }
    }
    SelectObject(context, previous);
    DeleteObject(brush);
}

static int activity_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        activity_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        activity_End();
        break;
    case EVENT_MOUSE_DOWN:
        activity_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
    case EVENT_DOUBLE_CLICK:
        activity_RightClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        activity_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_DRAG:
        activity_MouseDrag(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        activity_KeyPress(event->position);
        if (event->position == VK_ESCAPE && args.scene) {
            GAME_SetScene(args.scene, args.data);
            return 1;
        }
        break;
    case EVENT_BUTTON_CLICK:
        activity_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DRAG:
        activity_Drag(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
        break;
    case EVENT_DROP:
        activity_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
        break;
    case EVENT_SLIDER_CHANGE:
        activity_SliderChange(event->position, event->hotspot);
        break;
    }
    return 0;
}

static void activity_Begin(intptr_t data)
{
    int opaque;

    SystemParametersInfo(SPI_GETFONTSMOOTHING, 0, &fontSmoothing, 0);
    SystemParametersInfo(SPI_SETFONTSMOOTHING, 0, NULL, 0);
    memset(&args, 0, sizeof(args));
    if (data)
        args = *(ActivityArgs *)data;
    paperZ = 0;
    selected = NULL;
    currentTool = 0;
    memset(items, 0, sizeof(items));
    TOOLTIP_Begin(tooltips);
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&mediumFont, "Amerigo BT_14_");
    BITFONT_Load(&largeFont, "Amerigo BT_18_");
    activity_LoadFonts();
    activity_CreateShapeList();
    activity_CreatePictureList();
    paperZ = PAPER_Z;
    SCENE_AddAnim(&logo, -1, -1, LOGO_Z);
    LABEL_CreateText(&titleLabel, (Rect *)&titleRect, TITLE_Z, &largeFont, GAME_GetTitle(),
        ALIGN_CENTER | ALIGN_MIDDLE);
    SCENE_AddAnim(&topFrame, -1, -1, FRAME_Z);
    SCENE_AddAnim(&leftFrame, -1, -1, FRAME_Z);
    SCENE_AddAnim(&rightFrame, -1, -1, FRAME_Z);
    SCENE_AddAnim(&bottomLeftFrame, -1, -1, FRAME_Z);
    SCENE_AddAnim(&bottomFrame, -1, -1, FRAME_Z);
    activity_CreateButtons();
    opaque = LABEL_SetOpaque(1);
    LABEL_CreateInRect(&colorLabel, (Rect *)&colorRect, COLOR_Z);
    LABEL_SetOpaque(opaque);
    activity_SetPaletteColor(DEFAULT_COLOR);
    activity_InitSpinner(&spinner, &spinnerRect, DEFAULT_SIZE);
    activity_CreatePaper(LAYOUT_PORTRAIT);
    BUTTON_SetState(HOTSPOT_PICTURE, BUTTON_PRESSED);
    activity_SelectTool(HOTSPOT_PICTURE);
    if (args.picture)
        activity_AddPicture(PREVIEW_PICTURE);
    if (!GAME_isOriginal)
        MUSIC_Play("subgame21", 0);
}

static void activity_InitSpinner(Spinner *spinner, const Rect *rect, int value)
{
    spinner->value = value;
    spinner->dragging = 0;
    spinner->min = SPINNER_MIN;
    spinner->max = SPINNER_MAX;
    spinner->pixels = SPINNER_PIXELS;
    spinner->step = SPINNER_STEP;
    spinner->rect = *rect;
    LABEL_CreateInRect(&spinner->label, &spinner->rect, CONTROL_Z);
    activity_PrintSpinner(spinner, spinner->value);
}

static void activity_PrintSpinner(Spinner *spinner, int value)
{
    char text[NUMBER_SIZE];

    sprintf(text, "%d", value);
    LABEL_Print(&spinner->label, &mediumFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void activity_SelectTool(int tool)
{
    Font *font;
    int z;

    if (currentTool != tool) {
        LISTBOX_Destroy(&list);
        font = LISTBOX_SetFont(&smallFont);
        z = LISTBOX_SetZ(LIST_Z);
        switch (tool) {
        case HOTSPOT_TEXT:
            LISTBOX_Create(&list, (Rect *)&listRect, fontSurfaces, fontValues, fontCount, LISTBOX_SHARED_SURFACES);
            activity_SetSpinnerRange(&spinner, TEXT_MIN_SIZE, TEXT_MAX_SIZE);
            break;
        case HOTSPOT_SHAPE:
            LISTBOX_Create(&list, (Rect *)&listRect, shapeSurfaces, NULL, SHAPE_COUNT, LISTBOX_SHARED_SURFACES);
            activity_SetSpinnerRange(&spinner, SHAPE_MIN_SIZE, SHAPE_MAX_SIZE);
            break;
        case HOTSPOT_PICTURE:
            LISTBOX_Create(&list, (Rect *)&listRect, pictureSurfaces, pictureValues, pictureCount,
                LISTBOX_SHARED_SURFACES);
            activity_SetSpinnerRange(&spinner, PICTURE_MIN_SIZE, PICTURE_MAX_SIZE);
            break;
        }
        LISTBOX_SetHighlightColor(&list, HIGHLIGHT_COLOR);
        LISTBOX_Select(&list, 0);
        LISTBOX_SetFont(font);
        LISTBOX_SetZ(z);
        SLIDER_SetRange(HOTSPOT_LIST_SLIDER, 0, list.count - list.visibleRows);
        SLIDER_SetValue(HOTSPOT_LIST_SLIDER, 0);
        currentTool = tool;
    }
}

static void activity_SetSpinnerRange(Spinner *spinner, int min, int max)
{
    int value = activity_GetSpinnerValue(spinner);

    spinner->min = min;
    spinner->max = max;
    activity_SetSpinnerValue(spinner, value);
}

static int activity_GetSpinnerValue(Spinner *spinner)
{
    return spinner->value;
}

static void activity_SetSpinnerValue(Spinner *spinner, int value)
{
    value = CLAMP(value, spinner->min, spinner->max);
    if (value != spinner->value) {
        spinner->value = value;
        activity_PrintSpinner(spinner, value);
    }
}

static void activity_LoadFonts(void)
{
    Point size = {200, 20};
    Font font;
    HDC context;
    Font *previous;
    int i;

    fontCount = 0;
    WINDRAW_GetDC(WINDRAW_GetBackBuffer(), &context);
    EnumFontFamilies(context, NULL, activity_AddFont, 0);
    WINDRAW_ReleaseDC(WINDRAW_GetBackBuffer(), context);
    qsort(fonts, fontCount, sizeof(fonts[0]), activity_CompareFonts);
    previous = LISTBOX_SetFont(NULL);
    for (i = 0; i < fontCount; i++) {
        fontNames[i] = fonts[i].lfFaceName;
        fontValues[i] = (intptr_t)&fonts[i];
        DRAW_CreateFont(&font, fonts[i].lfFaceName, FONT_LIST_SIZE, FONT_NORMAL, 0, 0);
        LISTBOX_SetFont(&font);
        fontSurfaces[i] = LISTBOX_CreateTextSurface(fontNames[i], &size);
        DRAW_DestroyFont(&font);
    }
    CONFIG_SetUserString(GAME_activityKey, "0000F756E815BD2900000044");
    LISTBOX_SetFont(previous);
}

static int CALLBACK activity_AddFont(const LOGFONT *font, const TEXTMETRIC *metric, DWORD type, LPARAM param)
{
    if (!(type & TRUETYPE_FONTTYPE))
        return 1;
    if (font->lfCharSet != ANSI_CHARSET)
        return 1;
    if (fontCount >= FONT_COUNT)
        return 0;
    fonts[fontCount] = *font;
    fontCount++;
    return 1;
}

static int activity_CompareFonts(const void *first, const void *second)
{
    return _strcmpi(((const LOGFONT *)first)->lfFaceName, ((const LOGFONT *)second)->lfFaceName);
}

static void activity_CreateShapeList(void)
{
    Surface *surface;
    Surface *icon;
    int i;

    for (i = 0; i < SHAPE_COUNT; i++) {
        surface = DRAW_CreateSurface(ICON_WIDTH, ICON_HEIGHT);
        WINDRAW_FillRect(surface, NULL, WINDRAW_GetCompatibleColor(surface, COLOR_KEY));
        WINDRAW_SetColorKey(surface, WINDRAW_GetPixel(surface, 0, 0));
        icon = SCENE_LoadSurface(PATH_Format("figure_%d", i + 1));
        WINDRAW_Blt(surface, 1, 1, icon, NULL, 0);
        WINDRAW_DestroySurface(icon);
        DRAW_Print(surface, ICON_TEXT_X, ICON_TEXT_Y, &smallFont, 0, LANGUAGE_GetText(shapeNames[i]));
        shapeSurfaces[i] = surface;
    }
}

static void activity_CreatePictureList(void)
{
    char file[LONG_PATH_SIZE];
    Surface *surface;
    Surface *icon;
    int i;

    pictureCount = 0;
    if (args.picture) {
        surface = DRAW_CreateSurface(ICON_WIDTH, ICON_HEIGHT);
        WINDRAW_FillRect(surface, NULL, WINDRAW_GetCompatibleColor(surface, COLOR_KEY));
        WINDRAW_SetColorKey(surface, WINDRAW_GetPixel(surface, 0, 0));
        icon = SCENE_LoadSurface("activity_1");
        WINDRAW_Blt(surface, 1, 1, icon, NULL, 0);
        WINDRAW_DestroySurface(icon);
        DRAW_Print(surface, ICON_TEXT_X, ICON_TEXT_Y, &smallFont, 0, GAME_GetSceneTitle(args.scene));
        pictureSurfaces[pictureCount] = surface;
        pictureValues[pictureCount] = PREVIEW_PICTURE;
        pictureCount++;
    }
    for (i = 0; i < AWARDDLG_GetPictureCount(); i++) {
        if (AWARDDLG_IsPictureUnlocked(i)) {
            surface = DRAW_CreateSurface(ICON_WIDTH, ICON_HEIGHT);
            WINDRAW_FillRect(surface, NULL, WINDRAW_GetCompatibleColor(surface, COLOR_KEY));
            WINDRAW_SetColorKey(surface, WINDRAW_GetPixel(surface, 0, 0));
            AWARDDLG_GetPictureFile(i, file);
            icon = SCENE_LoadSurface(PATH_Format("..\\..\\common\\bitmap\\small\\%s", file));
            WINDRAW_Blt(surface, 1, 1, icon, NULL, 0);
            WINDRAW_DestroySurface(icon);
            DRAW_Print(surface, ICON_TEXT_X, ICON_TEXT_Y, &smallFont, 0, AWARDDLG_GetPictureTitle(i));
            pictureSurfaces[pictureCount] = surface;
            pictureValues[pictureCount] = i;
            pictureCount++;
        }
    }
}

static void activity_SetPaletteColor(int color)
{
    Surface *surface = colorLabel.surface;

    WINDRAW_FillRect(surface, NULL, WINDRAW_GetCompatibleColor(surface, color));
    LABEL_Invalidate(&colorLabel);
    currentColor = color;
}

static void activity_CreateButtons(void)
{
    BUTTON_Init();
    BUTTON_SetZ(CONTROL_Z);
    BUTTON_SetFont(&mediumFont);
    CONFIG_GetUserHex(GAME_activityKey);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(TOOL_GROUP, HOTSPOT_TEXT, 562, 87, NULL, "text_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(TOOL_GROUP, HOTSPOT_SHAPE, 636, 87, NULL, "shape_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(TOOL_GROUP, HOTSPOT_PICTURE, 712, 87, NULL, "image_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(HOTSPOT_COLOR, 560, 389, NULL, "color_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(HOTSPOT_LARGER, 639, 391, NULL, "sizeinc_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(HOTSPOT_SMALLER, 639, 410, NULL, "sizedec_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(HOTSPOT_EDIT, 666, 389, NULL, "edit_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateToggle(HOTSPOT_BOLD, 718, 393, NULL, "bold_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateToggle(HOTSPOT_ITALIC, 742, 393, NULL, "italic_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateToggle(HOTSPOT_UNDERLINE, 766, 393, NULL, "underline_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(HOTSPOT_ADD, 605, 442, NULL, "add_1", NULL, NULL, LANGUAGE_GetText("activity:ADD"), NULL, 0);
    BUTTON_Create(HOTSPOT_REMOVE, 605, 476, NULL, "remove_1", NULL, NULL, LANGUAGE_GetText("activity:REMOVE"), NULL, 0);
    BUTTON_Create(HOTSPOT_CLEAR, 605, 510, NULL, "clear_1", NULL, NULL, LANGUAGE_GetText("activity:CLEAR"), NULL, 0);
    BUTTON_CreateToggle(HOTSPOT_LAYOUT, 9, 561, NULL, "layout_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(HOTSPOT_PRINT, 562, 553, NULL, "print_1", NULL, NULL, LANGUAGE_GetText("activity:PRINT"), NULL, 0);
    BUTTON_Create(HOTSPOT_SAVE, 677, 553, NULL, "save_1", NULL, NULL, LANGUAGE_GetText("activity:SAVE"), NULL, 0);
    SLIDER_Init();
    SLIDER_SetZ(CONTROL_Z);
    SLIDER_Create(HOTSPOT_LIST_SLIDER, 775, 171, 14, 171, "scrolltab", SLIDER_VERTICAL);
    SLIDER_AddButton(HOTSPOT_LIST_SLIDER, 775, 141, "up_0", "up_1", SLIDER_DECREASE);
    SLIDER_AddButton(HOTSPOT_LIST_SLIDER, 775, 357, "down_0", "down_1", SLIDER_INCREASE);
    SLIDER_SetStep(HOTSPOT_LIST_SLIDER, 1);
}

static void activity_End(void)
{
    int i;

    LISTBOX_Destroy(&list);
    for (i = 0; i < FONT_COUNT; i++) {
        if (fontSurfaces[i]) {
            WINDRAW_DestroySurface(fontSurfaces[i]);
            fontSurfaces[i] = NULL;
        }
    }
    for (i = 0; i < SHAPE_COUNT; i++) {
        if (shapeSurfaces[i]) {
            WINDRAW_DestroySurface(shapeSurfaces[i]);
            shapeSurfaces[i] = NULL;
        }
    }
    for (i = 0; i < PICTURE_COUNT; i++) {
        if (pictureSurfaces[i]) {
            WINDRAW_DestroySurface(pictureSurfaces[i]);
            pictureSurfaces[i] = NULL;
        }
    }
    LABEL_Destroy(&paper);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&spinner.label);
    LABEL_Destroy(&colorLabel);
    activity_Deselect();
    activity_Clear();
    CONFIG_DeleteUserKey(GAME_activityKey);
    if (args.picture) {
        WINDRAW_DestroySurface(args.picture);
        args.picture = NULL;
    }
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&mediumFont);
    DRAW_DestroyFont(&largeFont);
    SystemParametersInfo(SPI_SETFONTSMOOTHING, fontSmoothing, NULL, 0);
}

static void activity_Clear(void)
{
    int i;

    for (i = 0; i < ITEM_COUNT; i++) {
        if (items[i].used)
            activity_Remove(i);
    }
}

static void activity_Remove(int index)
{
    Item *item = &items[index];

    if (SCENE_IsAdded(&item->anim)) {
        switch (item->type) {
        case HOTSPOT_TEXT:
        case HOTSPOT_SHAPE:
            LABEL_Destroy(&item->anim);
            break;
        case HOTSPOT_PICTURE:
            WINDRAW_DestroySurface(item->data.picture.surface);
            item->data.picture.surface = NULL;
            LABEL_Destroy(&item->anim);
            break;
        }
    }
    if (selected == item)
        activity_Deselect();
    item->used = 0;
}

static void activity_Deselect(void)
{
    if (SCENE_IsAdded(&selectionFrame))
        LABEL_Destroy(&selectionFrame);
    if (SCENE_IsAdded(&closeButton))
        SCENE_RemoveAnim(&closeButton);
    if (SCENE_IsAdded(&resizeHandle))
        SCENE_RemoveAnim(&resizeHandle);
    selected = NULL;
}

static void activity_MouseDown(int hotspot, int x, int y)
{
    int row;

    SLIDER_MouseDown(hotspot, x, y);
    row = LISTBOX_Click(&list, x, y);
    if (row >= 0) {
        activity_ApplyRow(row);
        return;
    }
    activity_SpinnerMouseDown(&spinner, hotspot, x, y);
    switch (hotspot) {
    case HOTSPOT_LIST_SLIDER:
    case HOTSPOT_COLOR:
    case HOTSPOT_UNUSED:
    case HOTSPOT_LARGER:
    case HOTSPOT_SMALLER:
    case HOTSPOT_EDIT:
    case HOTSPOT_BOLD:
    case HOTSPOT_ITALIC:
    case HOTSPOT_UNDERLINE:
    case HOTSPOT_REMOVE:
        break;
    case HOTSPOT_CLOSE:
        activity_RemoveSelected();
        break;
    case HOTSPOT_RESIZE:
        EVENT_BeginDrag(&resizeHandle, 0);
        break;
    default: {
        int index;

        activity_Deselect();
        index = activity_FindItem(x, y);
        if (index >= 0) {
            Item *item = &items[index];

            EVENT_BeginDrag(&item->anim, (intptr_t)item);
        }
        break;
    }
    }
}

static void activity_SpinnerMouseDown(Spinner *spinner, int hotspot, int x, int y)
{
    if (RECT_Contains(x, y, &spinner->rect)) {
        spinner->dragging = 1;
        spinner->x = x;
        spinner->y = y;
        spinner->delta = 0;
    }
}

static void activity_RemoveSelected(void)
{
    if (selected)
        activity_Remove(selected - items);
}

static void activity_ApplyRow(int row)
{
    Item *item = selected;

    if (item && item->type == currentTool) {
        switch (item->type) {
        case HOTSPOT_TEXT:
            LISTBOX_GetItem(&list, row, NULL, &item->data.text.font);
            activity_ShowText(item);
            break;
        case HOTSPOT_SHAPE:
            item->data.shape.kind = row;
            activity_ShowShape(&item->data.shape, &item->anim, item->z);
            break;
        case HOTSPOT_PICTURE:
            LISTBOX_GetItem(&list, row, NULL, &item->data.picture.picture);
            activity_LoadPicture(&item->data.picture, &item->anim, item->z);
            break;
        }
        activity_ShowSelection();
    }
}

static void activity_ShowSelection(void)
{
    if (selected) {
        Item *item = selected;
        Surface *surface;
        Rect rect;

        if (SCENE_IsAdded(&selectionFrame))
            LABEL_Destroy(&selectionFrame);
        SCENE_GetAnimRect(&item->anim, &rect);
        COLORDLG_GrowRect(&rect, SELECTION_BORDER, &rect);
        LABEL_CreateInRect(&selectionFrame, &rect, SELECTION_Z);
        if (SCENE_IsAdded(&closeButton))
            SCENE_MoveAnim(&closeButton, rect.left, rect.top);
        else
            SCENE_AddAnim(&closeButton, rect.left, rect.top, HANDLE_Z);
        if (item->type != HOTSPOT_TEXT) {
            if (SCENE_IsAdded(&resizeHandle))
                SCENE_MoveAnim(&resizeHandle, rect.right - HANDLE_SIZE, rect.bottom - HANDLE_SIZE);
            else
                SCENE_AddAnim(&resizeHandle, rect.right - HANDLE_SIZE, rect.bottom - HANDLE_SIZE, HANDLE_Z);
        }
        RECT_MoveTo(&rect, 0, 0, &rect);
        COLORDLG_GrowRect(&rect, -1, &rect);
        surface = selectionFrame.surface;
        WINDRAW_FillRect(surface, &rect, WINDRAW_GetCompatibleColor(surface, 0));
        COLORDLG_GrowRect(&rect, -1, &rect);
        WINDRAW_FillRect(surface, &rect, WINDRAW_GetCompatibleColor(surface, COLOR_KEY));
    }
}

static int activity_FindItem(int x, int y)
{
    int top = INT_MIN;
    int found = -1;
    int i;

    for (i = 0; i < ITEM_COUNT; i++) {
        Item *item = &items[i];

        if (item->used && top < item->z && activity_IsItemAt(item, x, y)) {
            top = item->z;
            found = i;
        }
    }
    return found;
}

static int activity_IsItemAt(Item *item, int x, int y)
{
    Rect rect;

    if (!SCENE_IsAdded(&item->anim))
        return 0;
    SCENE_GetAnimRect(&item->anim, &rect);
    return RECT_Contains(x, y, &rect);
}

static void activity_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        if (args.scene)
            GAME_SetScene(args.scene, args.data);
        else
            GAME_GoBack();
        break;
    case HOTSPOT_TEXT:
    case HOTSPOT_SHAPE:
    case HOTSPOT_PICTURE:
        activity_Deselect();
        activity_SelectTool(hotspot);
        break;
    case HOTSPOT_EDIT:
        if (selected && selected->type == HOTSPOT_TEXT) {
            activity_EditText(selected);
            activity_ShowSelection();
        }
        break;
    case HOTSPOT_SMALLER:
        activity_StepSpinner(&spinner, -SIZE_STEP);
        activity_ResizeSelected(spinner.value, spinner.value);
        break;
    case HOTSPOT_LARGER:
        activity_StepSpinner(&spinner, SIZE_STEP);
        activity_ResizeSelected(spinner.value, spinner.value);
        break;
    case HOTSPOT_COLOR: {
        int color = currentColor;

        if (COLORDLG_Show(&color) == COLORDLG_OK)
            activity_SetSelectedColor(color);
        break;
    }
    case HOTSPOT_BOLD:
    case HOTSPOT_ITALIC:
    case HOTSPOT_UNDERLINE: {
        if (selected) {
            Item *item = selected;

            if (item->type == HOTSPOT_TEXT) {
                item->data.text.style = activity_GetStyle();
                activity_ShowText(item);
                activity_ShowSelection();
            }
        }
        break;
    }
    case HOTSPOT_ADD:
        activity_Add();
        break;
    case HOTSPOT_REMOVE:
        activity_RemoveSelected();
        break;
    case HOTSPOT_CLEAR:
        if (MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("activity:DOCLEAR"),
                MSGDLG_YES | MSGDLG_NO)
            == MSGDLG_YES)
            activity_Clear();
        break;
    case HOTSPOT_PRINT:
        if (MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("activity:DOPRINT"),
                MSGDLG_YES | MSGDLG_NO)
            == MSGDLG_YES) {
            activity_SortItems(&sortedItems);
            PRINT_Print(activity_PrintPage, &sortedItems, activity_GetLayout() == LAYOUT_LANDSCAPE);
        }
        break;
    case HOTSPOT_SAVE: {
        char name[FILE_NAME_LENGTH + 1] = {0};

        if (INPUTDLG_Show(245, 243, LANGUAGE_GetText("activity:SAVEPATH"), NULL, FILE_NAME_LENGTH, NAME_CHARACTERS,
                name)
                == INPUTDLG_OK
            && name[0])
            activity_SaveLayout(PATH_Format("%s\\%s.jpg", PATH_layouts, name));
        break;
    }
    case HOTSPOT_LAYOUT:
        activity_CreatePaper(activity_GetLayout());
        break;
    }
}

static void activity_StepSpinner(Spinner *spinner, int delta)
{
    int value = activity_GetSpinnerValue(spinner);

    activity_SetSpinnerValue(spinner, value + delta);
}

static void activity_SetSelectedColor(int color)
{
    Item *item;

    activity_SetPaletteColor(color);
    item = selected;
    if (item) {
        switch (item->type) {
        case HOTSPOT_TEXT:
            item->data.text.color = color;
            activity_ShowText(item);
            break;
        case HOTSPOT_SHAPE:
            item->data.shape.color = color;
            activity_ShowShape(&item->data.shape, &item->anim, item->z);
            break;
        }
    }
}

static void activity_ResizeSelected(int width, int height)
{
    Item *item = selected;
    SurfaceDesc desc;

    if (item) {
        switch (item->type) {
        case HOTSPOT_TEXT:
            item->data.text.size = height;
            activity_ShowText(item);
            break;
        case HOTSPOT_SHAPE:
            item->data.shape.width = width;
            item->data.shape.height = height;
            activity_ShowShape(&item->data.shape, &item->anim, item->z);
            break;
        case HOTSPOT_PICTURE:
            DRAW_GetSurfaceDesc(item->data.picture.surface, &desc);
            item->data.picture.scaleX = (float)width / desc.width;
            item->data.picture.scaleY = (float)height / desc.height;
            activity_ShowPicture(&item->data.picture, &item->anim, item->z);
            break;
        }
        activity_ShowSelection();
    }
}

static void activity_SortItems(ItemList *sorted)
{
    int i;

    sorted->count = 0;
    for (i = 0; i < ITEM_COUNT; i++) {
        if (items[i].used)
            sorted->items[sorted->count++] = &items[i];
    }
    qsort(sorted->items, sorted->count, sizeof(sorted->items[0]), activity_CompareZ);
}

static int activity_CompareZ(const void *first, const void *second)
{
    return (*(Item *const *)first)->anim.z - (*(Item *const *)second)->anim.z;
}

static void CALLBACK activity_PrintPage(HDC context, void *data)
{
    activity_DrawPage(context, GetDeviceCaps(context, HORZRES), GetDeviceCaps(context, VERTRES), (ItemList *)data);
}

static void activity_DrawPage(HDC context, int width, int height, ItemList *sorted)
{
    Rect rect;
    Point size;
    Point offset;
    int i;

    activity_GetPrintRect(&rect);
    RECT_GetSize(&rect, &size.x, &size.y);
    offset.x = ROUNDF((float)(rect.left * width) / size.x);
    offset.y = ROUNDF((float)(rect.top * height) / size.y);
    SaveDC(context);
    SetMapMode(context, MM_ISOTROPIC);
    SetWindowExtEx(context, size.x, size.y, NULL);
    SetViewportExtEx(context, width, height, NULL);
    SetViewportOrgEx(context, -offset.x, -offset.y, NULL);
    for (i = 0; i < sorted->count; i++)
        activity_DrawItem(context, sorted->items[i]);
    RestoreDC(context, -1);
}

static void activity_DrawItem(HDC context, Item *item)
{
    Rect rect;

    SCENE_GetAnimRect(&item->anim, &rect);
    switch (item->type) {
    case HOTSPOT_TEXT:
        activity_DrawText(context, &item->data.text, &rect);
        break;
    case HOTSPOT_SHAPE:
        activity_DrawShape(context, &item->data.shape, &rect);
        break;
    case HOTSPOT_PICTURE:
        activity_DrawPicture(context, &item->data.picture, &rect);
        break;
    }
}

static void activity_DrawText(HDC context, TextItem *text, Rect *rect)
{
    Font font;
    HGDIOBJ previous;

    DRAW_CreateFont(&font, ((LOGFONT *)text->font)->lfFaceName, text->size,
        text->style & STYLE_BOLD ? FONT_BOLD : FONT_NORMAL, text->style & STYLE_ITALIC, text->style & STYLE_UNDERLINE);
    previous = SelectObject(context, font.handle);
    SetTextColor(context, text->color);
    SetBkMode(context, TRANSPARENT);
    TextOut(context, rect->left, rect->top, text->string, strlen(text->string));
    SelectObject(context, previous);
    DRAW_DestroyFont(&font);
}

static void activity_SaveLayout(char *path)
{
    Rect rect;
    Point size;
    Surface *surface;
    HDC context;

    activity_GetPrintRect(&rect);
    RECT_GetSize(&rect, &size.x, &size.y);
    surface = DRAW_CreateSurface(size.x, size.y);
    if (surface) {
        SystemParametersInfo(SPI_SETFONTSMOOTHING, 1, NULL, 0);
        activity_SortItems(&sortedItems);
        WINDRAW_FillRect(surface, NULL, WINDRAW_GetCompatibleColor(surface, WHITE));
        WINDRAW_GetDC(surface, &context);
        activity_DrawPage(context, size.x, size.y, &sortedItems);
        WINDRAW_ReleaseDC(surface, context);
        PRINT_SaveSurface(path, surface);
        WINDRAW_DestroySurface(surface);
        SystemParametersInfo(SPI_SETFONTSMOOTHING, 0, NULL, 0);
    }
}

static void activity_RightClick(int hotspot, int x, int y)
{
    int index = activity_FindItem(x, y);

    if (index >= 0)
        activity_Select(&items[index]);
}

static void activity_Select(Item *item)
{
    activity_Deselect();
    selected = item;
    activity_Raise(item);
    activity_ShowSelection();
    BUTTON_SetGroupState(TOOL_GROUP, BUTTON_NORMAL);
    BUTTON_SetState(item->type, BUTTON_PRESSED);
    activity_SelectTool(item->type);
    activity_UpdateSpinner(item);
    switch (item->type) {
    case HOTSPOT_TEXT:
        activity_SetPaletteColor(item->data.text.color);
        activity_SetSpinnerValue(&spinner, item->data.text.size);
        activity_SetStyleButtons(item->data.text.style);
        LISTBOX_Select(&list, (LOGFONT *)item->data.text.font - fonts);
        break;
    case HOTSPOT_SHAPE:
        activity_SetPaletteColor(item->data.shape.color);
        activity_SetSpinnerValue(&spinner, item->data.shape.width);
        LISTBOX_Select(&list, item->data.shape.kind);
        break;
    case HOTSPOT_PICTURE:
        LISTBOX_Select(&list, activity_FindRow(&list, item->data.picture.picture));
        break;
    }
    SLIDER_SetValue(HOTSPOT_LIST_SLIDER, list.top);
}

static void activity_SetStyleButtons(unsigned int style)
{
    BUTTON_SetState(HOTSPOT_BOLD, style & 1);
    BUTTON_SetState(HOTSPOT_ITALIC, style >> 1 & 1);
    BUTTON_SetState(HOTSPOT_UNDERLINE, style >> 2 & 1);
}

static void activity_UpdateSpinner(Item *item)
{
    Rect rect;

    if (item) {
        switch (item->type) {
        case HOTSPOT_TEXT:
            activity_SetSpinnerValue(&spinner, item->data.text.size);
            break;
        case HOTSPOT_SHAPE:
            activity_SetSpinnerValue(&spinner, item->data.shape.width);
            break;
        case HOTSPOT_PICTURE:
            SCENE_GetAnimRect(&item->anim, &rect);
            activity_SetSpinnerValue(&spinner, rect.right - rect.left);
            break;
        }
    }
}

static int activity_FindRow(Listbox *rows, intptr_t value)
{
    int i;

    for (i = 0; i < rows->count; i++) {
        intptr_t other;

        LISTBOX_GetItem(rows, i, NULL, &other);
        if (value == other)
            return i;
    }
    return -1;
}

static void activity_MouseUp(int hotspot, int x, int y)
{
    if (activity_SpinnerMouseUp(&spinner, hotspot, x, y))
        activity_ResizeSelected(spinner.value, spinner.value);
}

static int activity_SpinnerMouseUp(Spinner *spinner, int hotspot, int x, int y)
{
    if (!spinner->dragging)
        return 0;
    spinner->dragging = 0;
    spinner->value += spinner->delta;
    return 1;
}

static void activity_MouseDrag(int hotspot, int x, int y)
{
    activity_SpinnerDrag(&spinner, hotspot, x, y);
}

static void activity_SpinnerDrag(Spinner *spinner, int hotspot, int x, int y)
{
    if (spinner->dragging) {
        int steps = UTILS_Divide(spinner->y - y, spinner->pixels);
        int delta = CLAMP(spinner->value + spinner->step * steps, spinner->min, spinner->max) - spinner->value;

        if (delta != spinner->delta) {
            spinner->delta = delta;
            activity_PrintSpinner(spinner, spinner->value + delta);
        }
    }
}

static void activity_Drag(int hotspot, int x, int y, Anim *anim, intptr_t data)
{
    Rect rect;

    if (selected) {
        if (!data && anim == &resizeHandle) {
            int width;
            int height;

            SCENE_GetAnimRect(&selected->anim, &rect);
            width = x - rect.left;
            height = y - rect.top;
            width = CLAMP(width, spinner.min, spinner.max);
            height = CLAMP(height, spinner.min, spinner.max);
            SCENE_CenterAnim(anim, width + rect.left, height + rect.top);
        } else if (data == (intptr_t)selected) {
            activity_MoveSelection();
        }
    }
}

static void activity_MoveSelection(void)
{
    Rect rect;

    if (selected) {
        SCENE_GetAnimRect(&selected->anim, &rect);
        COLORDLG_GrowRect(&rect, SELECTION_BORDER, &rect);
        if (SCENE_IsAdded(&selectionFrame))
            SCENE_MoveAnim(&selectionFrame, rect.left, rect.top);
        if (SCENE_IsAdded(&closeButton))
            SCENE_MoveAnim(&closeButton, rect.left, rect.top);
        if (SCENE_IsAdded(&resizeHandle))
            SCENE_MoveAnim(&resizeHandle, rect.right - HANDLE_SIZE, rect.bottom - HANDLE_SIZE);
    }
}

static void activity_KeyPress(int key)
{
    if (LISTBOX_KeyPress(&list, key) >= 0)
        SLIDER_SetValue(HOTSPOT_LIST_SLIDER, list.top);
    switch (key) {
    case VK_RETURN:
        activity_Add();
        break;
    case VK_DELETE:
        activity_RemoveSelected();
        break;
    }
}

static void activity_Drop(int hotspot, int x, int y, Anim *anim, intptr_t data)
{
    Rect rect;
    Point position;
    int width;
    int height;

    if (data == HOTSPOT_LIST_SLIDER)
        return;
    if (!data) {
        if (selected && anim == &resizeHandle) {
            Item *item = selected;

            SCENE_GetAnimRect(&item->anim, &rect);
            width = CLAMP(x - rect.left, spinner.min, spinner.max);
            height = CLAMP(y - rect.top, spinner.min, spinner.max);
            RECT_Align(&position.x, &position.y, width, height, &rect, ALIGN_CENTER | ALIGN_MIDDLE);
            rect.left = rect.left * 2 - position.x;
            rect.top = rect.top * 2 - position.y;
            SCENE_MoveAnim(&item->anim, rect.left, rect.top);
            activity_ResizeSelected(width, height);
            activity_UpdateSpinner(item);
        }
    } else {
        Item *item = (Item *)data;

        SCENE_GetAnimRect(&item->anim, &rect);
        if (!RECT_Overlaps((Rect *)&paperRect, &rect))
            activity_Remove(item - items);
    }
}

static void activity_SliderChange(int slider, int value)
{
    LISTBOX_SetTop(&list, value);
}
