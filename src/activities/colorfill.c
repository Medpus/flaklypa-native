#include "activities/colorfill.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "activities/activity.h"
#include "activities/jigsaw.h"
#include "dialogs/help.h"
#include "dialogs/listdlg.h"
#include "dialogs/msgdlg.h"
#include "engine/array.h"
#include "engine/bitfont.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/print.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "engine/winload.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/listbox.h"
#include "gui/slider.h"
#include "gui/tooltip.h"

#define CANVAS_SIZE 490
#define CANVAS_LEFT 32
#define CANVAS_TOP 93
#define LIGHT_HEIGHT 0.6f
#define NORMAL_MAX 127
#define NORMAL_BITS 7
#define GREEN_565 0x7e0
#define RED_SHIFT_565 11
#define RED_SHIFT_555 10
#define FIVE_BITS 0x1f
#define SIX_BITS 0x3f
#define CHANNEL_BITS 8
#define BLUE_BITS 5
#define DISCARD_BITS (CHANNEL_BITS - BLUE_BITS)
#define CHANNEL_MAX 255
#define CHANNELS 3
#define COLOR_COUNT 65536
#define WHITE 0xffffff
#define BLACK 0
#define TRANSPARENT_GREEN 0xff00
#define HIGHLIGHT_COLOR 0x23234b
#define CROSS_RADIUS 7
#define QUEUE_CAPACITY 30000
#define BRUSH_STEPS 8
#define NAME_SIZE 256
#define REPEAT_FLAG 0x80
#define RUN_LIMIT 127
#define ROW_WIDTH 238
#define ROW_HEIGHT 68
#define PREVIEW_MARGIN 2
#define TEXT_LEFT 72
#define BRUSH_SIZE 36
#define TOOL_GROUP 1
#define TOOL_Y 91
#define BRUSH_X 563
#define BUCKET_X 608
#define ERASER_X 653
#define PICKER_X 699
#define LIGHT_X 744
#define BUTTON_X 561
#define CLEAR_X 677
#define ACTIVITY_X 678
#define UNDO_Y 509
#define CANVAS_Y 547
#define EXIT_X 728
#define SLIDER_X 773
#define SLIDER_Y 191
#define SLIDER_WIDTH 14
#define SLIDER_HEIGHT 261
#define UP_Y 161
#define DOWN_Y 467
#define CANVAS_Z 10
#define BUTTON_Z 1

enum {
    HOT_CANVAS = 1,
    HOT_COLOR,
    BTN_BRUSH,
    BTN_BUCKET,
    BTN_ERASER,
    BTN_PICKER,
    BTN_LIGHT,
    BTN_CANVAS = 20,
    BTN_CLEAR,
    BTN_ACTIVITY,
    BTN_UNDO,
    SLIDER_BRUSH = 30,
    BTN_HELP = 98,
    BTN_EXIT
};

enum {
    BRUSH = 1,
    BUCKET,
    ERASER,
    PICKER,
    LIGHT
};

typedef struct {
    short x, y;
} PixelPoint;

typedef struct {
    signed char x, y, z;
} Normal;

typedef struct {
    Point light;
    Point cross;
    char canvas[NAME_SIZE];
    char brush[NAME_SIZE];
    int size;
    int unused;
} Settings;

static int colorfill_HandleEvent(Event *event);
static void colorfill_SliderChange(int id, int value);
static void colorfill_ButtonClick(int id, int x, int y);
static void colorfill_ConfirmClear(void);
static void colorfill_Clear(Surface *surface);
static void colorfill_Undo(void);
static void colorfill_ChooseCanvas(void);
static int colorfill_LoadCanvas(char *name, int draw);
static void colorfill_LoadNormals(char *name);
static void colorfill_SetLight(int px, int py);
static Bitmap *colorfill_LoadBitmap(char *name);
static void colorfill_MakeLines(Surface *surface);
static unsigned int colorfill_ExpandColor(unsigned short pixel, SurfaceDesc *desc);
static void colorfill_FreeCanvas(void);
static void colorfill_SendPicture(void);
static void colorfill_Redraw(void);
static void colorfill_Shade(Surface *dest, Surface *source, Rect *rect);
static unsigned int colorfill_ShadeColor(unsigned int rgb, unsigned char value);
static void colorfill_MouseMove(int hotspot, int x, int y);
static void colorfill_SetCursor(int hotspot);
static void colorfill_MouseDown(int hotspot, int x, int y);
static void colorfill_UpdateColor(void);
static void colorfill_PickColor(int x, int y);
static void colorfill_Paint(int x, int y, unsigned short pixel);
static int colorfill_FloodFill(int x, int y, unsigned short pixel, unsigned short *pixels, int pitch);
static int colorfill_FillPixel(PixelPoint *point, int x, int y, unsigned short pixel, unsigned short old,
    unsigned short *pixels, int pitch);
static void colorfill_SelectBrush(int index);
static void colorfill_LoadBrush(char *name);
static void colorfill_FreeBrush(void);
static void colorfill_MouseDrag(int hotspot, int x, int y);
static void colorfill_GrowRect(Rect *rect, Rect *other);
static void colorfill_Begin(intptr_t data);
static int colorfill_Load(void);
static void colorfill_InitPalette(void);
static void colorfill_InitFill(void);
static void colorfill_InitBrushList(void);
static int colorfill_Decode(unsigned char *dest, const unsigned char *src, int size);
static void colorfill_KeyPress(int key);
static void colorfill_FrameDrawn(void);
static void colorfill_DrawCursor(int x, int y, Bitmap *bitmap);
static void colorfill_DrawTool(int x, int y);
static void colorfill_End(void);
static void colorfill_Save(void);
static void colorfill_FreeFill(void);
static int colorfill_Encode(unsigned char *dest, unsigned char *src, int size);

static const Rect titleRect = {205, 23, 581, 73};
static const Rect paletteRect = {564, 200, 716, 484};
static const Rect brushListRect = {729, 160, 765, 484};
static Anim canvas = {"canvas", 0, 0, 0, 0, HOT_CANVAS, CANVAS_LEFT, CANVAS_TOP};
static Anim swatch = {"color", 0, 0, 0, 0, 0, 566, 161};
static Anim cross = {"cross", 0, 0, 1, 0, 0, 563, 310};
static unsigned short color = 1;
static int tool = BRUSH;
static Tooltip tips[] = {{BTN_BRUSH, "colorfill:TIP_BRUSH"}, {BTN_BUCKET, "colorfill:TIP_PAINT"},
    {BTN_ERASER, "colorfill:TIP_ERASER"}, {BTN_PICKER, "colorfill:TIP_PICKUP"}, {BTN_LIGHT, "colorfill:TIP_LIGHT"},
    {BTN_CANVAS, "colorfill:TIP_CANVAS"}, {BTN_CLEAR, "colorfill:TIP_CLEAR"}, {BTN_ACTIVITY, "colorfill:TIP_ACTIVITY"},
    {BTN_UNDO, "colorfill:TIP_UNDO"}, {HOT_COLOR, "colorfill:TIP_COLOR"}, {-1, NULL}};
Scene COLORFILL_scene = {SCENE_ACTIVITY, "colorfill", "desk", "colorfill:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, colorfill_HandleEvent, SCENE_SHOWS_LOADING};

static Point light;
static Anim title;
static char canvasName[NAME_SIZE];
static Bitmap *bucket;
static PixelPoint *fillQueue, *nextQueue;
static Rect fillRect, brushRect;
static ActivityArgs activity;
static int size;
static Ini *brushes, *canvases;
static char brushName[NAME_SIZE];
static Font font, titleFont;
static Listbox brushList;
static PixelPoint *palette;
static Bitmap *picker, *sun;
static Point last;
static Surface *undo, *painting;
static Normal *normals;
static unsigned char *lines, *lighting;
static Bitmap *mask, *outline;
static int shaded;
static Bitmap *brush, *brushOutline;

static int colorfill_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        colorfill_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        colorfill_End();
        break;
    case EVENT_MOUSE_DRAG:
        colorfill_MouseDrag(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        colorfill_KeyPress(event->position);
        break;
    case EVENT_MOUSE_DOWN:
        colorfill_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        colorfill_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_MOVE:
        colorfill_MouseMove(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_FRAME_DRAWN:
        colorfill_FrameDrawn();
        break;
    case EVENT_SLIDER_CHANGE:
        colorfill_SliderChange(event->position, event->hotspot);
        break;
    }
    return 0;
}

static void colorfill_SliderChange(int id, int value)
{
    LISTBOX_SetTop(&brushList, value);
}

static void colorfill_ButtonClick(int id, int x, int y)
{
    switch (id) {
    case BTN_EXIT:
        GAME_GoBack();
        break;
    case BTN_HELP:
        HELP_Show();
        break;
    case BTN_BRUSH:
        tool = BRUSH;
        break;
    case BTN_BUCKET:
        tool = BUCKET;
        break;
    case BTN_ERASER:
        tool = ERASER;
        break;
    case BTN_PICKER:
        tool = PICKER;
        break;
    case BTN_LIGHT:
        tool = LIGHT;
        break;
    case BTN_CANVAS:
        colorfill_ChooseCanvas();
        break;
    case BTN_CLEAR:
        colorfill_ConfirmClear();
        break;
    case BTN_UNDO:
        colorfill_Undo();
        break;
    case BTN_ACTIVITY:
        colorfill_SendPicture();
        break;
    }
}

static void colorfill_ConfirmClear(void)
{
    if (MSGDLG_Show(LANGUAGE_GetText("colorfill:CLEAR_TITLE"), LANGUAGE_GetText("colorfill:CLEAR_TEXT"),
            MSGDLG_YES | MSGDLG_NO)
        == MSGDLG_YES) {
        WINDRAW_Blt(undo, 0, 0, painting, NULL, 0);
        colorfill_Clear(painting);
        colorfill_Redraw();
    }
}

static void colorfill_Clear(Surface *surface)
{
    SurfaceDesc desc;
    unsigned short white = (unsigned short)WINDRAW_GetCompatibleColor(surface, WHITE);
    unsigned short *pixels;
    int x, y;

    DRAW_LockSurface(surface, &desc);
    pixels = desc.pixels;
    for (y = 0; y < size; y++)
        for (x = 0; x < size; x++) {
            int i = y * (desc.pitch / (int)sizeof(*pixels)) + x;
            if (lines[y * size + x] == 1)
                pixels[i] = BLACK;
            else
                pixels[i] = white;
        }
    WINDRAW_UnlockSurface(surface);
}

static void colorfill_Undo(void)
{
    WINDRAW_Blt(painting, 0, 0, undo, NULL, 0);
    colorfill_Redraw();
}

static void colorfill_ChooseCanvas(void)
{
    char name[MAX_PATH];
    int count = INI_GetSectionCount(canvases);
    Surface **items = malloc(count * sizeof(*items));
    intptr_t *values = malloc(count * sizeof(*values));
    int i, selected;

    for (i = 0; i < count; i++) {
        Rect rect = {TEXT_LEFT, PREVIEW_MARGIN, ROW_WIDTH, ROW_HEIGHT - PREVIEW_MARGIN};
        Surface *row = DRAW_CreateSurface(ROW_WIDTH, ROW_HEIGHT);
        Surface *preview;
        WINDRAW_FillRect(row, NULL, WINDRAW_GetCompatibleColor(row, TRANSPARENT_GREEN));
        WINDRAW_SetColorKey(row, WINDRAW_GetPixel(row, 0, 0));
        INI_GetSectionName(canvases, i, name);
        INI_SetSection(canvases, name);
        INI_CopyString(canvases, canvases->section, "preview", name, "blank");
        preview = SCENE_LoadSurface(name);
        WINDRAW_Blt(row, PREVIEW_MARGIN, PREVIEW_MARGIN, preview, NULL, 0);
        WINDRAW_DestroySurface(preview);
        INI_GetSectionName(canvases, i, name);
        DRAW_PrintInRect(row, &rect, ALIGN_MIDDLE, &font, BLACK, LANGUAGE_GetText(name));
        items[i] = row;
        values[i] = i;
    }
    selected = LISTDLG_Show(LANGUAGE_GetText("colorfill:CANVAS_DIALOG"), items, values, count, LISTDLG_CANCEL, NULL);
    for (i = 0; i < count; i++)
        WINDRAW_DestroySurface(items[i]);
    free(items);
    free(values);
    if (selected != -1) {
        INI_GetSectionName(canvases, selected, name);
        colorfill_LoadCanvas(name, 1);
    }
}

static int colorfill_LoadCanvas(char *name, int draw)
{
    char file[MAX_PATH];

    if (INI_SetSection(canvases, name) == -1)
        return 0;
    strcpy(canvasName, name);
    colorfill_FreeCanvas();
    INI_CopyString(canvases, canvases->section, "outline", file, "blank");
    painting = SCENE_LoadSurface(file);
    outline = colorfill_LoadBitmap(file);
    colorfill_MakeLines(painting);
    INI_CopyString(canvases, canvases->section, "mask", file, "blank");
    mask = colorfill_LoadBitmap(file);
    INI_CopyString(canvases, canvases->section, "normals", file, "blank");
    colorfill_LoadNormals(file);
    WINDRAW_Blt(undo, 0, 0, painting, NULL, 0);
    if (draw) {
        int x = INI_GetInt(canvases, canvases->section, "light_x", size / 2);
        int y = INI_GetInt(canvases, canvases->section, "light_y", size / 2);

        colorfill_SetLight(x, y);
        colorfill_Redraw();
    }
    return 1;
}

static void colorfill_LoadNormals(char *name)
{
    SurfaceDesc desc;
    int smooth = WINLOAD_SetSmooth(1);
    Surface *surface = SCENE_LoadSurface(name);
    unsigned short *pixels;
    int x, y;

    WINLOAD_SetSmooth(smooth);
    DRAW_LockSurface(surface, &desc);
    pixels = desc.pixels;
    for (y = 0; y < desc.height; y++)
        for (x = 0; x < desc.width; x++) {
            unsigned int rgb = colorfill_ExpandColor(pixels[y * desc.pitch / (int)sizeof(*pixels) + x], &desc);
            int nx = ((rgb >> (2 * CHANNEL_BITS)) & CHANNEL_MAX) - NORMAL_MAX;
            int ny = ((rgb >> CHANNEL_BITS) & CHANNEL_MAX) - NORMAL_MAX;
            int nz = (rgb & CHANNEL_MAX) - NORMAL_MAX;
            if (nx < -NORMAL_MAX)
                nx = -NORMAL_MAX;
            else if (nx > NORMAL_MAX)
                nx = NORMAL_MAX;
            if (ny < -NORMAL_MAX)
                ny = -NORMAL_MAX;
            else if (ny > NORMAL_MAX)
                ny = NORMAL_MAX;
            if (nz < -NORMAL_MAX)
                nz = -NORMAL_MAX;
            else if (nz > NORMAL_MAX)
                nz = NORMAL_MAX;
            normals[y * size + x].x = (signed char)nx;
            normals[y * size + x].y = (signed char)ny;
            normals[y * size + x].z = (signed char)nz;
        }
    WINDRAW_UnlockSurface(surface);
    WINDRAW_DestroySurface(surface);
}

static void colorfill_SetLight(int px, int py)
{
    unsigned char *map = mask->pixels;
    float dx, dy, dz, scale;
    int x, y, lx, ly, lz, i;

    light.x = px;
    light.y = py;
    dx = (px - CANVAS_SIZE / 2) / (CANVAS_SIZE / 2.0f);
    dy = (py - CANVAS_SIZE / 2) / (CANVAS_SIZE / 2.0f);
    dz = LIGHT_HEIGHT;
    scale = 1.0f / (float)sqrt(dx * dx + dy * dy + dz * dz);
    lx = (int)(dx * scale * NORMAL_MAX);
    ly = (int)(dy * scale * NORMAL_MAX);
    dz *= scale;
    lz = (int)(dz * NORMAL_MAX);

    i = 0;
    for (y = 0; y < size; y++)
        for (x = 0; x < size; x++) {
            int value;
            if (!map[i]) {
                int v = ((normals[i].x * lx >> NORMAL_BITS) + (normals[i].y * ly >> NORMAL_BITS)
                            + (normals[i].z * lz >> NORMAL_BITS))
                    * 2;

                if (v > CHANNEL_MAX)
                    v = CHANNEL_MAX;
                else if (v < 0)
                    v = 0;
                value = (unsigned char)v;
            } else
                value = CHANNEL_MAX;
            lighting[y * size + x] = value;
            i++;
        }
}

static Bitmap *colorfill_LoadBitmap(char *name)
{
    char path[MAX_PATH];

    strcpy(path, PATH_Format("%s/colorfill/bitmap/%s.bmp", PATH_resources, name));
    return UTILS_LoadBitmap(path);
}

static void colorfill_MakeLines(Surface *surface)
{
    SurfaceDesc desc;
    unsigned short white = (unsigned short)WINDRAW_GetCompatibleColor(surface, WHITE);
    unsigned short *pixels;
    int x, y;

    memset(lines, 0, size * size);
    DRAW_LockSurface(surface, &desc);
    pixels = desc.pixels;
    for (y = 0; y < size; y++)
        for (x = 0; x < size; x++) {
            int i = y * UTILS_Divide(desc.pitch, sizeof(*pixels)) + x;
            if (pixels[i] == BLACK) {
                pixels[i] = BLACK;
                lines[y * size + x] = 1;
            } else
                pixels[i] = white;
        }
    WINDRAW_UnlockSurface(surface);
}

static unsigned int colorfill_ExpandColor(unsigned short pixel, SurfaceDesc *desc)
{
    unsigned int p = pixel;
    Unrounded r;
    float g, b;

    if (desc->greenMask == GREEN_565) {
        r = ((p >> RED_SHIFT_565) & FIVE_BITS) * INVERSE(FIVE_BITS);
        g = ((p >> BLUE_BITS) & SIX_BITS) * INVERSE(SIX_BITS);
        b = (p & FIVE_BITS) * INVERSE(FIVE_BITS);
    } else {
        r = ((p >> RED_SHIFT_555) & FIVE_BITS) * INVERSE(FIVE_BITS);
        g = ((p >> BLUE_BITS) & FIVE_BITS) * INVERSE(FIVE_BITS);
        b = (p & FIVE_BITS) * INVERSE(FIVE_BITS);
    }
    return ((((int)(r * CHANNEL_MAX) << CHANNEL_BITS) | (int)(g * CHANNEL_MAX)) << CHANNEL_BITS)
        | (int)(b * CHANNEL_MAX);
}

static void colorfill_FreeCanvas(void)
{
    if (painting)
        WINDRAW_DestroySurface(painting);
    if (mask)
        UTILS_FreeBitmap(mask);
    if (outline)
        UTILS_FreeBitmap(outline);
    painting = NULL;
    mask = NULL;
    outline = NULL;
}

static void colorfill_SendPicture(void)
{
    if (MSGDLG_Show(LANGUAGE_GetText("colorfill:ACTIVITY_TITLE"), LANGUAGE_GetText("colorfill:ACTIVITY_TEXT"),
            MSGDLG_YES | MSGDLG_NO)
        == MSGDLG_YES) {
        Surface *picture = DRAW_CreateSurface(size, size);
        WINDRAW_Blt(picture, 0, 0, canvas.surface, NULL, 0);
        activity.data = 0;
        activity.scene = "colorfill";
        activity.picture = picture;
        GAME_SetScene("activity", (intptr_t)&activity);
    }
}

static void colorfill_Redraw(void)
{
    colorfill_Shade(canvas.surface, painting, NULL);
    SCENE_InvalidateAnim(&canvas, NULL);
}

static void colorfill_Shade(Surface *dest, Surface *source, Rect *rect)
{
    SurfaceDesc src, dst;
    unsigned short *in, *out;
    int x, y;
    Rect full = {0, 0, size, size};

    DRAW_LockSurface(dest, &dst);
    DRAW_LockSurface(source, &src);
    out = dst.pixels;
    in = src.pixels;
    if (!rect)
        rect = &full;
    if (rect->left < 0)
        rect->left = 0;
    if (rect->right > size)
        rect->right = size;
    if (rect->top < 0)
        rect->top = 0;
    if (rect->bottom > size)
        rect->bottom = size;
    if (shaded) {
        unsigned char *gray = outline->pixels, *map = mask->pixels;

        for (y = rect->top; y < rect->bottom; y++) {
            int to = y * ARRAY_Divide(dst.pitch, sizeof(*out));
            int from = y * src.pitch / (int)sizeof(*in);
            for (x = rect->left; x < rect->right; x++) {
                unsigned short pixel = in[from + x];

                if (!map[y * size + x]) {
                    unsigned int rgb = COLORFILL_UnpackColor(pixel, &src);
                    unsigned int v = lighting[y * size + x];

                    rgb = colorfill_ShadeColor(rgb,
                        (unsigned char)((unsigned int)gray[y * size + x] * v >> CHANNEL_BITS));
                    out[to + x] = JIGSAW_PackColor(rgb, &dst);
                } else
                    out[to + x] = pixel;
            }
        }
    } else {
        for (y = rect->top; y < rect->bottom; y++)
            for (x = rect->left; x < rect->right; x++)
                out[y * (dst.pitch / (int)sizeof(*out)) + x] = in[y * (src.pitch / (int)sizeof(*in)) + x];
    }
    WINDRAW_UnlockSurface(dest);
    WINDRAW_UnlockSurface(source);
}

unsigned int COLORFILL_UnpackColor(unsigned short pixel, SurfaceDesc *desc)
{
    int redShift, greenShift, greenMask;
    unsigned int p = pixel;

    if (desc->greenMask == GREEN_565) {
        redShift = RED_SHIFT_565;
        greenShift = CHANNEL_BITS + 2;
        greenMask = SIX_BITS;
    } else {
        redShift = RED_SHIFT_555;
        greenShift = CHANNEL_BITS + DISCARD_BITS;
        greenMask = FIVE_BITS;
    }
    return (((p >> redShift) & FIVE_BITS) << (2 * CHANNEL_BITS + DISCARD_BITS))
        | (((p >> BLUE_BITS) & greenMask) << greenShift) | ((p & FIVE_BITS) << DISCARD_BITS);
}

static unsigned int colorfill_ShadeColor(unsigned int rgb, unsigned char value)
{
    int r = (rgb >> (2 * CHANNEL_BITS)) & CHANNEL_MAX;
    int g = (rgb >> CHANNEL_BITS) & CHANNEL_MAX;
    int b = rgb & CHANNEL_MAX;

    r = r * value >> CHANNEL_BITS;
    g = g * value >> CHANNEL_BITS;
    b = b * value >> CHANNEL_BITS;
    return (((r << CHANNEL_BITS) + g) << CHANNEL_BITS) + b;
}

static void colorfill_MouseMove(int hotspot, int x, int y)
{
    colorfill_SetCursor(hotspot);
}

static void colorfill_SetCursor(int hotspot)
{
    if (hotspot == HOT_CANVAS)
        MOUSE_SetMode(CURSOR_MODE_OFF);
    else
        MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
}

static void colorfill_MouseDown(int hotspot, int x, int y)
{
    int selected;

    SLIDER_MouseDown(hotspot, x, y);
    selected = LISTBOX_Click(&brushList, x, y);
    if (selected >= 0)
        colorfill_SelectBrush(selected);
    switch (hotspot) {
    case HOT_CANVAS:
        x -= canvas.defaultX;
        y -= canvas.defaultY;
        switch (tool) {
        case BRUSH:
            WINDRAW_Blt(undo, 0, 0, painting, NULL, 0);
            last.x = x;
            last.y = y;
            colorfill_Paint(x, y, color);
            colorfill_Shade(canvas.surface, painting, &brushRect);
            SCENE_InvalidateAnim(&canvas, &brushRect);
            break;
        case ERASER:
            WINDRAW_Blt(undo, 0, 0, painting, NULL, 0);
            last.x = x;
            last.y = y;
            colorfill_Paint(x, y, (unsigned short)WINDRAW_GetCompatibleColor(painting, WHITE));
            colorfill_Shade(canvas.surface, painting, &brushRect);
            SCENE_InvalidateAnim(&canvas, &brushRect);
            break;
        case BUCKET: {
            SurfaceDesc desc;

            WINDRAW_Blt(undo, 0, 0, painting, NULL, 0);
            DRAW_LockSurface(painting, &desc);
            if (colorfill_FloodFill(x, y, color, desc.pixels, desc.pitch / (int)sizeof(unsigned short))) {
                WINDRAW_UnlockSurface(painting);
                colorfill_Shade(canvas.surface, painting, &fillRect);
                SCENE_InvalidateAnim(&canvas, &fillRect);
            } else
                WINDRAW_UnlockSurface(painting);
            break;
        }
        case PICKER:
            color = (unsigned short)WINDRAW_GetPixel(painting, x, y);
            SCENE_MoveAnim(&cross, palette[color].x - CROSS_RADIUS, palette[color].y - CROSS_RADIUS);
            colorfill_UpdateColor();
            break;
        case LIGHT:
            colorfill_SetLight(x, y);
            colorfill_Redraw();
            break;
        }
        break;
    case HOT_COLOR:
        colorfill_PickColor(x, y);
        break;
    }
}

static void colorfill_UpdateColor(void)
{
    WINDRAW_FillRect(swatch.surface, NULL, color);
    SCENE_InvalidateAnim(&swatch, NULL);
}

static void colorfill_PickColor(int x, int y)
{
    color = (unsigned short)WINDRAW_GetPixel(SCENE_GetBackdrop(), x, y);
    SCENE_MoveAnim(&cross, x - CROSS_RADIUS, y - CROSS_RADIUS);
    colorfill_UpdateColor();
}

static void colorfill_Paint(int x, int y, unsigned short pixel)
{
    SurfaceDesc desc;
    unsigned short *pixels;
    unsigned char *pattern;
    int i, j;

    DRAW_LockSurface(painting, &desc);
    pixels = desc.pixels;
    pattern = brush->pixels;
    x += 1 - brush->width / 2;
    y += 1 - PRINT_Divide(brush->height, 2);
    for (i = 0; i < brush->width; i++) {
        if (y + i >= size)
            break;
        if (y + i < 0)
            continue;
        for (j = 0; j < brush->height; j++) {
            int px = x + j;
            if (px >= size)
                break;
            if (px < 0)
                continue;
            if (!lines[(y + i) * size + px] && !pattern[i * brush->width + j])
                pixels[(y + i) * (desc.pitch / (int)sizeof(*pixels)) + px] = pixel;
        }
    }
    WINDRAW_UnlockSurface(painting);
    brushRect.left = x;
    brushRect.right = x + brush->width;
    brushRect.top = y;
    brushRect.bottom = y + brush->height;
}

static int colorfill_FloodFill(int x, int y, unsigned short pixel, unsigned short *pixels, int pitch)
{
    PixelPoint *queue = fillQueue, *next = nextQueue;
    unsigned short old;
    int count;

    fillRect.left = fillRect.top = size + 1;
    fillRect.right = fillRect.bottom = -1;
    if (lines[y * size + x])
        return 0;
    old = pixels[y * pitch + x];
    if (pixel == old)
        return 0;
    if (!colorfill_FillPixel(queue, x, y, pixel, old, pixels, pitch))
        return 0;
    count = 1;
    do {
        PixelPoint *swap;
        int i, n = 0;

        for (i = 0; i < count; i++) {
            if (colorfill_FillPixel(&next[n], queue[i].x - 1, queue[i].y, pixel, old, pixels, pitch))
                n++;
            if (colorfill_FillPixel(&next[n], queue[i].x + 1, queue[i].y, pixel, old, pixels, pitch))
                n++;
            if (colorfill_FillPixel(&next[n], queue[i].x, queue[i].y - 1, pixel, old, pixels, pitch))
                n++;
            if (colorfill_FillPixel(&next[n], queue[i].x, queue[i].y + 1, pixel, old, pixels, pitch))
                n++;
        }
        swap = queue;
        queue = next;
        next = swap;
        count = n;
    } while (count);
    fillRect.right++;
    fillRect.bottom++;
    return 1;
}

static int colorfill_FillPixel(PixelPoint *point, int x, int y, unsigned short pixel, unsigned short old,
    unsigned short *pixels, int pitch)
{
    if (x >= size || x < 0 || y >= size || y < 0 || pixels[y * pitch + x] != old || lines[y * size + x])
        return 0;
    if (x < fillRect.left)
        fillRect.left = x;
    if (x > fillRect.right)
        fillRect.right = x;
    if (y < fillRect.top)
        fillRect.top = y;
    if (y > fillRect.bottom)
        fillRect.bottom = y;
    pixels[y * pitch + x] = pixel;
    point->x = (short)x;
    point->y = (short)y;
    return 1;
}

static void colorfill_SelectBrush(int index)
{
    char name[MAX_PATH];

    INI_GetSectionName(brushes, index, name);
    colorfill_LoadBrush(name);
}

static void colorfill_LoadBrush(char *name)
{
    char file[MAX_PATH];

    if (INI_SetSection(brushes, name) == -1)
        return;
    colorfill_FreeBrush();
    strcpy(brushName, name);
    INI_CopyString(brushes, brushes->section, "brush", file, "blank");
    brush = colorfill_LoadBitmap(file);
    INI_CopyString(brushes, brushes->section, "outline", file, "blank");
    brushOutline = colorfill_LoadBitmap(file);
}

static void colorfill_FreeBrush(void)
{
    if (brush)
        UTILS_FreeBitmap(brush);
    if (brushOutline)
        UTILS_FreeBitmap(brushOutline);
    brush = NULL;
    brushOutline = NULL;
}

static void colorfill_MouseDrag(int hotspot, int x, int y)
{
    colorfill_SetCursor(hotspot);
    x -= canvas.defaultX;
    y -= canvas.defaultY;
    if (hotspot == HOT_CANVAS) {
        if (tool == BRUSH || tool == ERASER) {
            Rect rect;
            int distance, step;
            unsigned short pixel;
            rect.left = size + 1;
            rect.top = size + 1;
            rect.right = -1;
            rect.bottom = -1;
            if (tool == BRUSH)
                pixel = color;
            else
                pixel = (unsigned short)WINDRAW_GetCompatibleColor(painting, WHITE);
            distance = (int)sqrt((double)((x - last.x) * (x - last.x) + (y - last.y) * (y - last.y)));
            step = brush->width / BRUSH_STEPS;
            if (step < 1)
                step = 1;
            if (distance > step) {
                int n = distance / step, i;

                for (i = 0; i < n; i++) {
                    Unrounded t = i / (float)n;

                    colorfill_Paint((int)(last.x + (x - last.x) * t), (int)(last.y + (y - last.y) * t), pixel);
                    colorfill_GrowRect(&rect, &brushRect);
                }
            }
            colorfill_Paint(x, y, pixel);
            colorfill_GrowRect(&rect, &brushRect);
            colorfill_Shade(canvas.surface, painting, &rect);
            SCENE_InvalidateAnim(&canvas, &rect);
            last.x = x;
            last.y = y;
        }
    } else {
        last.x = x;
        last.y = y;
    }
}

static void colorfill_GrowRect(Rect *rect, Rect *other)
{
    if (other->left < rect->left)
        rect->left = other->left;
    if (other->right > rect->right)
        rect->right = other->right;
    if (other->top < rect->top)
        rect->top = other->top;
    if (other->bottom > rect->bottom)
        rect->bottom = other->bottom;
}

static void colorfill_Begin(intptr_t data)
{
    MUSIC_Stop();
    canvases = INI_Load(SCENE_GetPath("canvas.ini"));
    brushes = INI_Load(SCENE_GetPath("brush.ini"));
    size = 0;

    BITFONT_Load(&font, "Amerigo BT_14_");
    BITFONT_Load(&titleFont, "Amerigo BT_18_");
    SCENE_AddAnim(&canvas, -1, -1, CANVAS_Z);
    SCENE_AddAnim(&swatch, -1, -1, CANVAS_Z);
    SCENE_AddAnim(&cross, -1, -1, CANVAS_Z);
    color = (unsigned short)WINDRAW_GetCompatibleColor(swatch.surface, WHITE);
    size = CANVAS_SIZE;
    shaded = 1;
    normals = malloc(size * size * sizeof(*normals));
    lines = malloc(size * size);
    lighting = malloc(size * size);
    painting = NULL;
    mask = NULL;
    outline = NULL;
    brush = NULL;
    brushOutline = NULL;
    undo = DRAW_CreateSurface(size, size);
    picker = colorfill_LoadBitmap("picker");
    sun = colorfill_LoadBitmap("sun");
    bucket = colorfill_LoadBitmap("bucket");
    colorfill_InitFill();
    if (!colorfill_Load()) {
        colorfill_LoadCanvas("colorfill:I1", 1);
        colorfill_LoadBrush("square4");
    }

    BUTTON_Init();
    BUTTON_SetFont(&font);
    BUTTON_SetZ(BUTTON_Z);
    BUTTON_CreateRadio(TOOL_GROUP, BTN_BRUSH, BRUSH_X, TOOL_Y, "pen_off", "pen_on", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(TOOL_GROUP, BTN_BUCKET, BUCKET_X, TOOL_Y, "buck_off", "buck_on", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(TOOL_GROUP, BTN_ERASER, ERASER_X, TOOL_Y, "erase_off", "erase_on", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(TOOL_GROUP, BTN_PICKER, PICKER_X, TOOL_Y, "pick_off", "pick_on", NULL, NULL, NULL, NULL, 0);
    BUTTON_CreateRadio(TOOL_GROUP, BTN_LIGHT, LIGHT_X, TOOL_Y, "light_off", "light_on", NULL, NULL, NULL, NULL, 0);
    BUTTON_SetGroupState(TOOL_GROUP, BUTTON_NORMAL);
    BUTTON_SetState(BTN_BRUSH, BUTTON_PRESSED);
    BUTTON_Create(BTN_CANVAS, BUTTON_X, CANVAS_Y, "canvas_0", "canvas_1", NULL, NULL,
        LANGUAGE_GetText("colorfill:CANVAS"), NULL, 0);
    BUTTON_Create(BTN_CLEAR, CLEAR_X, UNDO_Y, "clear_0", "clear_1", NULL, NULL, LANGUAGE_GetText("colorfill:CLEAR"),
        NULL, 0);
    BUTTON_Create(BTN_ACTIVITY, ACTIVITY_X, CANVAS_Y, "activity_0", "activity_1", NULL, NULL,
        LANGUAGE_GetText("colorfill:ACTIVITY"), NULL, 0);
    BUTTON_Create(BTN_UNDO, BUTTON_X, UNDO_Y, "undo_0", "undo_1", NULL, NULL, LANGUAGE_GetText("colorfill:UNDO"), NULL,
        0);
    tool = BRUSH;
    colorfill_InitBrushList();
    colorfill_InitPalette();
    TOOLTIP_Begin(tips);
    LABEL_CreateText(&title, (Rect *)&titleRect, CANVAS_Z, &titleFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    BUTTON_Create(BTN_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BTN_EXIT, EXIT_X, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    WINDRAW_Blt(undo, 0, 0, painting, NULL, 0);
    MUSIC_Play("track21", 0);
}

static int colorfill_HasValidSettings(const Settings *settings)
{
    return settings->size > 0 && settings->size <= CANVAS_SIZE * CANVAS_SIZE * (CHANNELS + 1) && settings->cross.x >= 0
        && settings->cross.x < SCENE_WIDTH && settings->cross.y >= 0 && settings->cross.y < SCENE_HEIGHT
        && memchr(settings->canvas, 0, INI_NAME_SIZE) && memchr(settings->brush, 0, INI_NAME_SIZE);
}

int COLORFILL_IsValid(const void *data, int length, const unsigned char *packed, int bytes)
{
    Settings settings;

    if (length != sizeof(settings) || !packed)
        return 0;
    memcpy(&settings, data, sizeof(settings));
    return settings.size == bytes && colorfill_HasValidSettings(&settings)
        && colorfill_Decode(NULL, packed, bytes) == CANVAS_SIZE * CANVAS_SIZE * CHANNELS;
}

static int colorfill_Load(void)
{
    Settings settings;
    SurfaceDesc desc;
    unsigned short *pixels;
    unsigned char *packed, *rgb;
    int x, y, i;

    if (!PROFILE_GetSectionData(COLORFILL_SETTINGS, &settings, sizeof(settings)))
        return 0;
    if (!colorfill_HasValidSettings(&settings) || INI_SetSection(brushes, settings.brush) == -1)
        return 0;
    if (!colorfill_LoadCanvas(settings.canvas, 0))
        return 0;
    colorfill_LoadBrush(settings.brush);
    colorfill_PickColor(settings.cross.x, settings.cross.y);
    packed = malloc(settings.size);
    rgb = malloc(size * size * CHANNELS);
    if (!packed || !rgb || !PROFILE_GetSectionData(COLORFILL_COLORS, packed, settings.size)
        || colorfill_Decode(rgb, packed, settings.size) != size * size * CHANNELS) {
        free(packed);
        free(rgb);
        return 0;
    }
    DRAW_LockSurface(painting, &desc);
    pixels = desc.pixels;

    i = 0;
    for (y = 0; y < size; y++)
        for (x = 0; x < size; x++) {
            unsigned int c =
                (((rgb[i + 2 * size * size] << CHANNEL_BITS) + rgb[i + size * size]) << CHANNEL_BITS) + rgb[i];
            pixels[y * desc.pitch / (int)sizeof(*pixels) + x] = JIGSAW_PackColor(c, &desc);
            i++;
        }
    WINDRAW_UnlockSurface(painting);
    free(packed);
    free(rgb);
    colorfill_SetLight(settings.light.x, settings.light.y);
    colorfill_Redraw();
    return 1;
}

static void colorfill_InitPalette(void)
{
    int width = paletteRect.right - paletteRect.left;
    int height = paletteRect.bottom - paletteRect.top;
    int x, y, i;
    unsigned char *map = malloc(width * height);

    i = 0;
    for (y = paletteRect.top; y < paletteRect.bottom; y++)
        for (x = paletteRect.left; x < paletteRect.right; x++) {
            if (SCENE_GetHotspot(x, y, 0) == HOT_COLOR)
                map[i] = 1;
            else
                map[i] = 0;
            i++;
        }
    palette = malloc(COLOR_COUNT * sizeof(*palette));
    for (i = 0; i < COLOR_COUNT; i++) {
        palette[i].x = (short)(cross.defaultX + CROSS_RADIUS);
        palette[i].y = (short)(cross.defaultY + CROSS_RADIUS);
    }
    i = 0;
    for (y = paletteRect.top; y < paletteRect.bottom; y++)
        for (x = paletteRect.left; x < paletteRect.right; x++) {
            if (map[i]) {
                int pixel = WINDRAW_GetPixel(SCENE_GetBackdrop(), x, y);

                palette[pixel].x = (short)x;
                palette[pixel].y = (short)y;
            }
            i++;
        }
    free(map);
}

static void colorfill_InitFill(void)
{
    fillQueue = malloc(QUEUE_CAPACITY * sizeof(*fillQueue));
    nextQueue = malloc(QUEUE_CAPACITY * sizeof(*nextQueue));
}

static void colorfill_InitBrushList(void)
{
    char name[MAX_PATH];
    int selected = 0;
    int count = INI_GetSectionCount(brushes);
    Surface **items = malloc(count * sizeof(*items));
    intptr_t *values = malloc(count * sizeof(*values));
    int i;

    for (i = 0; i < count; i++) {
        Surface *row = DRAW_CreateSurface(BRUSH_SIZE, BRUSH_SIZE);
        Surface *preview;
        WINDRAW_FillRect(row, NULL, WINDRAW_GetCompatibleColor(row, TRANSPARENT_GREEN));
        WINDRAW_SetColorKey(row, WINDRAW_GetPixel(row, 0, 0));
        INI_GetSectionName(brushes, i, name);
        INI_SetSection(brushes, name);
        if (!strcmp(name, brushName))
            selected = i;
        INI_CopyString(brushes, brushes->section, "preview", name, "blank");
        preview = SCENE_LoadSurface(name);
        WINDRAW_SetColorKey(preview, WINDRAW_GetPixel(preview, 0, 0));
        WINDRAW_Blt(row, PREVIEW_MARGIN, PREVIEW_MARGIN, preview, NULL, BLT_TRANSPARENT);
        WINDRAW_DestroySurface(preview);
        items[i] = row;
        values[i] = i;
    }
    LISTBOX_Create(&brushList, (Rect *)&brushListRect, items, values, count, 0);
    free(items);
    free(values);
    LISTBOX_SetHighlightColor(&brushList, HIGHLIGHT_COLOR);

    SLIDER_Init();
    SLIDER_SetZ(BUTTON_Z);
    SLIDER_Create(SLIDER_BRUSH, SLIDER_X, SLIDER_Y, SLIDER_WIDTH, SLIDER_HEIGHT, "scrolltab", SLIDER_VERTICAL);
    SLIDER_AddButton(SLIDER_BRUSH, SLIDER_X, UP_Y, "up_0", "up_1", SLIDER_DECREASE);
    SLIDER_AddButton(SLIDER_BRUSH, SLIDER_X, DOWN_Y, "down_0", "down_1", SLIDER_INCREASE);
    SLIDER_SetStep(SLIDER_BRUSH, 1);
    SLIDER_SetRange(SLIDER_BRUSH, 0, brushList.count - brushList.visibleRows);
    SLIDER_SetValue(SLIDER_BRUSH, selected);
    LISTBOX_Select(&brushList, selected);
}

static int colorfill_Decode(unsigned char *dest, const unsigned char *src, int size)
{
    int i = 0, n = 0;

    while (i < size) {
        unsigned char count = src[i++];

        int length = count & RUN_LIMIT;
        int bytes = count & REPEAT_FLAG ? 1 : length;

        if (!length || bytes > size - i || length > CANVAS_SIZE * CANVAS_SIZE * CHANNELS - n)
            return 0;
        if (!dest) {
            i += bytes;
            n += length;
            continue;
        }
        if (count & REPEAT_FLAG) {
            unsigned char value = src[i++];

            memset(dest + n, value, count & RUN_LIMIT);
        } else {
            memcpy(dest + n, src + i, count);
            i += count;
        }
        n += count & RUN_LIMIT;
    }
    return n;
}

static void colorfill_KeyPress(int key)
{
    int i = LISTBOX_KeyPress(&brushList, key);

    if (i >= 0) {
        SLIDER_SetValue(SLIDER_BRUSH, brushList.top);
        colorfill_SelectBrush(i);
    }
}

static void colorfill_FrameDrawn(void)
{
    int hotspot, x, y;

    EVENT_GetHotspot(&hotspot);
    EVENT_GetMousePosition(&x, &y);
    if (tool == LIGHT && (x != light.x + canvas.defaultX || y != light.y + canvas.defaultY))
        colorfill_DrawCursor(light.x + canvas.defaultX, light.y + canvas.defaultY, sun);
    if (hotspot == HOT_CANVAS)
        colorfill_DrawTool(x, y);
}

static void colorfill_DrawCursor(int x, int y, Bitmap *bitmap)
{
    SurfaceDesc desc;
    unsigned short *pixels;
    unsigned char *pattern;
    int i, j;

    if (!bitmap)
        return;
    DRAW_LockSurface(WINDRAW_GetBackBuffer(), &desc);
    pixels = desc.pixels;
    pattern = bitmap->pixels;
    x += 1 - bitmap->width / 2;
    y += 1 - bitmap->height / 2;
    for (i = 0; i < bitmap->width; i++) {
        if (y + i >= CANVAS_TOP + size)
            break;
        if (y + i < CANVAS_TOP)
            continue;
        for (j = 0; j < bitmap->height; j++) {
            int px = x + j;
            if (px >= CANVAS_LEFT + size)
                break;
            if (px < CANVAS_LEFT)
                continue;
            if (!pattern[i * bitmap->width + j])
                pixels[(y + i) * (desc.pitch / (int)sizeof(*pixels)) + px] ^= USHRT_MAX;
        }
    }
    WINDRAW_UnlockSurface(WINDRAW_GetBackBuffer());
    DRAW_Invalidate(x, y, x + bitmap->width, y + bitmap->height);
}

static void colorfill_DrawTool(int x, int y)
{
    Bitmap *cursor = NULL;

    switch (tool) {
    case BUCKET:
        cursor = bucket;
        break;
    case LIGHT:
        cursor = sun;
        break;
    case PICKER:
        cursor = picker;
        break;
    case BRUSH:
    case ERASER:
        cursor = brushOutline;
        break;
    }
    colorfill_DrawCursor(x, y, cursor);
}

static void colorfill_End(void)
{
    colorfill_Save();
    LISTBOX_Destroy(&brushList);
    INI_Free(canvases);
    INI_Free(brushes);
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&titleFont);
    free(normals);
    free(lighting);
    free(lines);
    colorfill_FreeCanvas();
    colorfill_FreeBrush();
    colorfill_FreeFill();
    UTILS_FreeBitmap(sun);
    UTILS_FreeBitmap(picker);
    UTILS_FreeBitmap(bucket);
    WINDRAW_DestroySurface(undo);
    free(palette);
}

static void colorfill_Save(void)
{
    Settings settings;
    SurfaceDesc desc;
    Rect rect;
    unsigned char *rgb = malloc(size * size * CHANNELS);
    unsigned char *packed = malloc(size * size * (CHANNELS + 1));
    unsigned short *pixels;
    int i, x, y;

    DRAW_LockSurface(painting, &desc);
    pixels = desc.pixels;

    i = 0;
    for (y = 0; y < size; y++)
        for (x = 0; x < size; x++) {
            unsigned short p = pixels[y * desc.pitch / (int)sizeof(*pixels) + x];
            unsigned int c = COLORFILL_UnpackColor(p, &desc);
            rgb[i] = (unsigned char)c;
            rgb[size * size + i] = (unsigned char)(c >> CHANNEL_BITS);
            rgb[2 * size * size + i] = (unsigned char)(c >> (2 * CHANNEL_BITS));
            i++;
        }
    WINDRAW_UnlockSurface(painting);
    memset(&settings, 0, sizeof(settings));
    strcpy(settings.canvas, canvasName);
    strcpy(settings.brush, brushName);
    settings.light = light;
    SCENE_GetAnimRect(&cross, &rect);
    settings.cross.x = rect.left + CROSS_RADIUS;
    settings.cross.y = rect.top + CROSS_RADIUS;
    settings.size = colorfill_Encode(packed, rgb, size * size * CHANNELS);
    PROFILE_SetSectionDataPair(COLORFILL_SETTINGS, &settings, sizeof(settings), COLORFILL_COLORS, packed,
        settings.size);
    free(rgb);
    free(packed);
}

static void colorfill_FreeFill(void)
{
    free(fillQueue);
    free(nextQueue);
}

static int colorfill_Encode(unsigned char *dest, unsigned char *src, int size)
{
    int i = 0, n = 0;

    while (i < size) {
        int count = 0, repeat;
        unsigned char value;

        if (i == size - 1) {
            count = 1;
            repeat = 0;
        } else {
            value = src[i];
            if (value == src[i + 1]) {
                repeat = 1;
                do {
                    count++;
                } while (count < RUN_LIMIT && i + count < size && src[i + count] == value);
            } else {
                repeat = 0;
                do {
                    value = src[i + count];
                    count++;
                } while (count < RUN_LIMIT && i + count < size && src[i + count] != value);
            }
        }
        if (count > 0) {
            if (repeat) {
                dest[n++] = (unsigned char)(count | REPEAT_FLAG);
                dest[n++] = value;
            } else {
                dest[n++] = (unsigned char)count;
                memcpy(dest + n, src + i, count);
                n += count;
            }
            i += count;
        }
    }
    return n;
}
