#include "platform/gdi.h"

#include <SDL3/SDL.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define LONG_SIZE 4
#define MAX_SIZE 0x7fff
#define MAX_COORDINATE 0x3ffffff

/* The screen the game expects: 800 x 600 at 96 dots per inch with square pixels. */
#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 600
#define SCREEN_HORIZONTAL_SIZE 212
#define SCREEN_VERTICAL_SIZE 159
#define SCREEN_DPI 96

static struct PLATFORM_Bitmap stockBitmap = {{OBJECT_BITMAP, 1}};
static struct PLATFORM_Brush whiteBrush = {{OBJECT_BRUSH, 1}, RGB(255, 255, 255)};
static struct PLATFORM_Brush blackBrush = {{OBJECT_BRUSH, 1}, RGB(0, 0, 0)};
static struct PLATFORM_Brush nullBrush = {{OBJECT_BRUSH, 1}, 0, 1};
static struct PLATFORM_Pen whitePen = {{OBJECT_PEN, 1}, RGB(255, 255, 255)};
static struct PLATFORM_Pen blackPen = {{OBJECT_PEN, 1}, RGB(0, 0, 0)};
static struct PLATFORM_Pen nullPen = {{OBJECT_PEN, 1}, 0, 1};
static struct PLATFORM_Font stockFont = {{OBJECT_FONT, 1}};

HDC GDI_CreateContext(const Raster *raster)
{
    HDC context = calloc(1, sizeof(*context));
    State *state;

    if (!context)
        return NULL;
    state = &context->state;
    if (raster)
        state->raster = *raster;
    state->bitmap = &stockBitmap;
    state->brush = &whiteBrush;
    state->pen = &blackPen;
    state->font = &stockFont;
    state->bkMode = OPAQUE;
    state->stretchMode = BLACKONWHITE;
    state->graphicsMode = GM_COMPATIBLE;
    state->mapMode = MM_TEXT;
    state->windowExtent.cx = state->windowExtent.cy = 1;
    state->viewportExtent = state->windowExtent;
    context->device.horizontalSize = SCREEN_HORIZONTAL_SIZE;
    context->device.verticalSize = SCREEN_VERTICAL_SIZE;
    context->device.width = SCREEN_WIDTH;
    context->device.height = SCREEN_HEIGHT;
    context->device.dpi = SCREEN_DPI;
    return context;
}

HDC CreateCompatibleDC(HDC context)
{
    return GDI_CreateContext(NULL);
}

BOOL DeleteDC(HDC context)
{
    if (!context)
        return FALSE;
    if (context->dispose)
        context->dispose(context->owner);
    free(context->saved);
    free(context);
    return TRUE;
}

int SaveDC(HDC context)
{
    State *saved = realloc(context->saved, (context->savedCount + 1) * sizeof(*saved));

    if (!saved)
        return 0;
    context->saved = saved;
    saved[context->savedCount] = context->state;
    return ++context->savedCount;
}

/* A negative number counts back from the last saved state. */
BOOL RestoreDC(HDC context, int state)
{
    int index = state < 0 ? context->savedCount + state : state - 1;

    if (!state || index < 0 || index >= context->savedCount)
        return FALSE;
    context->state = context->saved[index];
    context->savedCount = index;
    return TRUE;
}

static int gdi_IsSupported(const BITMAPINFOHEADER *header)
{
    return header->biWidth > 0 && header->biWidth <= MAX_SIZE && header->biHeight && header->biHeight >= -MAX_SIZE
        && header->biHeight <= MAX_SIZE
        && (header->biBitCount == 16 || header->biBitCount == 24 || header->biBitCount == 32);
}

static int gdi_GetPitch(int width, int depth)
{
    return (width * depth / 8 + LONG_SIZE - 1) / LONG_SIZE * LONG_SIZE;
}

HBITMAP CreateDIBSection(HDC context, const BITMAPINFO *info, UINT usage, void **bits, HANDLE section, DWORD offset)
{
    HBITMAP bitmap;
    Raster *raster;
    int pitch;

    if (!gdi_IsSupported(&info->bmiHeader))
        return NULL;
    bitmap = calloc(1, sizeof(*bitmap));
    if (!bitmap)
        return NULL;
    bitmap->object.type = OBJECT_BITMAP;
    raster = &bitmap->raster;
    raster->width = info->bmiHeader.biWidth;
    raster->height = abs(info->bmiHeader.biHeight);
    raster->depth = info->bmiHeader.biBitCount;
    pitch = gdi_GetPitch(raster->width, raster->depth);
    bitmap->bits = calloc(raster->height, pitch);
    if (!bitmap->bits) {
        free(bitmap);
        return NULL;
    }
    raster->pixels = bitmap->bits;
    raster->pitch = pitch;
    if (info->bmiHeader.biHeight > 0) {
        raster->pixels += (raster->height - 1) * raster->pitch;
        raster->pitch = -raster->pitch;
    }
    *bits = bitmap->bits;
    return bitmap;
}

HBRUSH CreateSolidBrush(COLORREF color)
{
    HBRUSH brush = calloc(1, sizeof(*brush));

    if (brush) {
        brush->object.type = OBJECT_BRUSH;
        brush->color = color;
    }
    return brush;
}

BOOL DeleteObject(HGDIOBJ handle)
{
    Object *object = handle;

    if (!object)
        return FALSE;
    if (object->isStock)
        return TRUE;
    if (object->type == OBJECT_BITMAP)
        free(((HBITMAP)object)->bits);
    free(object);
    return TRUE;
}

HGDIOBJ GetStockObject(int index)
{
    switch (index) {
    case WHITE_BRUSH:
        return &whiteBrush;
    case BLACK_BRUSH:
        return &blackBrush;
    case NULL_BRUSH:
        return &nullBrush;
    case WHITE_PEN:
        return &whitePen;
    case BLACK_PEN:
        return &blackPen;
    case NULL_PEN:
        return &nullPen;
    }
    return NULL;
}

HGDIOBJ SelectObject(HDC context, HGDIOBJ handle)
{
    Object *object = handle;
    State *state = &context->state;
    HGDIOBJ previous = NULL;

    if (!object)
        return NULL;
    switch (object->type) {
    case OBJECT_BITMAP:
        previous = state->bitmap;
        state->bitmap = handle;
        state->raster = state->bitmap->raster;
        break;
    case OBJECT_BRUSH:
        previous = state->brush;
        state->brush = handle;
        break;
    case OBJECT_PEN:
        previous = state->pen;
        state->pen = handle;
        break;
    case OBJECT_FONT:
        previous = state->font;
        state->font = handle;
        break;
    default:
        break;
    }
    return previous;
}

int GetObject(HGDIOBJ handle, int size, void *buffer)
{
    HBITMAP bitmap = handle;
    BITMAP *info = buffer;

    if (!bitmap || bitmap->object.type != OBJECT_BITMAP || size < (int)sizeof(*info))
        return 0;
    memset(info, 0, sizeof(*info));
    info->bmWidth = bitmap->raster.width;
    info->bmHeight = bitmap->raster.height;
    info->bmWidthBytes = abs((int)bitmap->raster.pitch);
    info->bmPlanes = 1;
    info->bmBitsPixel = bitmap->raster.depth;
    info->bmBits = bitmap->bits;
    return sizeof(*info);
}

COLORREF SetTextColor(HDC context, COLORREF color)
{
    COLORREF previous = context->state.textColor;

    context->state.textColor = color;
    return previous;
}

int SetBkMode(HDC context, int mode)
{
    int previous = context->state.bkMode;

    context->state.bkMode = mode;
    return previous;
}

int SetStretchBltMode(HDC context, int mode)
{
    int previous = context->state.stretchMode;

    context->state.stretchMode = mode;
    return previous;
}

int SetGraphicsMode(HDC context, int mode)
{
    int previous = context->state.graphicsMode;

    context->state.graphicsMode = mode;
    return previous;
}

/* The game only ever resets the transform. */
BOOL ModifyWorldTransform(HDC context, const XFORM *transform, DWORD mode)
{
    return mode == MWT_IDENTITY;
}

int GetDeviceCaps(HDC context, int index)
{
    const Device *device = &context->device;

    switch (index) {
    case HORZSIZE:
        return device->horizontalSize;
    case VERTSIZE:
        return device->verticalSize;
    case HORZRES:
        return device->width;
    case VERTRES:
        return device->height;
    case LOGPIXELSX:
    case LOGPIXELSY:
        return device->dpi;
    case PHYSICALWIDTH:
        return device->isPage ? device->width : 0;
    case PHYSICALHEIGHT:
        return device->isPage ? device->height : 0;
    }
    return 0;
}

static int gdi_Round(double value)
{
    if (!(value > -MAX_COORDINATE))
        return -MAX_COORDINATE;
    if (value > MAX_COORDINATE)
        return MAX_COORDINATE;
    return (int)floor(value + 0.5);
}

/* Single precision, so that halves round as they do in Wine. */
static int gdi_ToDevice(int value, int windowOrigin, int windowExtent, int viewportOrigin, int viewportExtent)
{
    float scale = (float)viewportExtent / (float)windowExtent;
    float offset = (float)viewportOrigin - scale * (float)windowOrigin;

    return gdi_Round((double)value * scale + offset);
}

int GDI_ToDeviceX(HDC context, int x)
{
    const State *state = &context->state;

    return gdi_ToDevice(x, state->windowOrigin.x, state->windowExtent.cx, state->viewportOrigin.x,
        state->viewportExtent.cx);
}

int GDI_ToDeviceY(HDC context, int y)
{
    const State *state = &context->state;

    return gdi_ToDevice(y, state->windowOrigin.y, state->windowExtent.cy, state->viewportOrigin.y,
        state->viewportExtent.cy);
}

BOOL DPtoLP(HDC context, POINT *points, int count)
{
    const State *state = &context->state;
    int i;

    for (i = 0; i < count; i++) {
        points[i].x = gdi_Round(((double)points[i].x - state->viewportOrigin.x) * state->windowExtent.cx
                / state->viewportExtent.cx
            + state->windowOrigin.x);
        points[i].y = gdi_Round(((double)points[i].y - state->viewportOrigin.y) * state->windowExtent.cy
                / state->viewportExtent.cy
            + state->windowOrigin.y);
    }
    return TRUE;
}

static int gdi_Shrink(int extent, double factor)
{
    int result = gdi_Round(abs(extent) * factor);

    if (!result)
        result = 1;
    return extent < 0 ? -result : result;
}

/* In MM_ISOTROPIC, Windows shrinks one side of the viewport until a unit is as long both ways. */
static void gdi_KeepProportions(HDC context)
{
    State *state = &context->state;
    const Device *device = &context->device;
    double x, y;

    if (state->mapMode != MM_ISOTROPIC)
        return;
    x = fabs((double)state->viewportExtent.cx * device->horizontalSize
        / ((double)device->width * state->windowExtent.cx));
    y = fabs((double)state->viewportExtent.cy * device->verticalSize
        / ((double)device->height * state->windowExtent.cy));
    if (x > y)
        state->viewportExtent.cx = gdi_Shrink(state->viewportExtent.cx, y / x);
    else if (y > x)
        state->viewportExtent.cy = gdi_Shrink(state->viewportExtent.cy, x / y);
}

int SetMapMode(HDC context, int mode)
{
    State *state = &context->state;
    int previous = state->mapMode;

    if (mode != MM_TEXT && mode != MM_ISOTROPIC && mode != MM_ANISOTROPIC)
        return 0;
    state->mapMode = mode;
    if (mode == MM_TEXT) {
        state->windowExtent.cx = state->windowExtent.cy = 1;
        state->viewportExtent = state->windowExtent;
    } else if (mode == MM_ISOTROPIC) {
        state->windowExtent.cx = context->device.horizontalSize * 10;
        state->windowExtent.cy = context->device.verticalSize * 10;
        state->viewportExtent.cx = context->device.width;
        state->viewportExtent.cy = -context->device.height;
        gdi_KeepProportions(context);
    }
    return previous;
}

static BOOL gdi_SetExtent(HDC context, SIZE *extent, int width, int height, SIZE *previous)
{
    if (previous)
        *previous = *extent;
    if (context->state.mapMode == MM_TEXT)
        return TRUE;
    if (!width || !height || abs(width) > MAX_COORDINATE || abs(height) > MAX_COORDINATE)
        return FALSE;
    extent->cx = width;
    extent->cy = height;
    gdi_KeepProportions(context);
    return TRUE;
}

BOOL SetWindowExtEx(HDC context, int width, int height, SIZE *previous)
{
    return gdi_SetExtent(context, &context->state.windowExtent, width, height, previous);
}

BOOL SetViewportExtEx(HDC context, int width, int height, SIZE *previous)
{
    return gdi_SetExtent(context, &context->state.viewportExtent, width, height, previous);
}

static BOOL gdi_SetOrigin(POINT *origin, int x, int y, POINT *previous)
{
    if (previous)
        *previous = *origin;
    origin->x = x;
    origin->y = y;
    return TRUE;
}

BOOL SetWindowOrgEx(HDC context, int x, int y, POINT *previous)
{
    return gdi_SetOrigin(&context->state.windowOrigin, x, y, previous);
}

BOOL SetViewportOrgEx(HDC context, int x, int y, POINT *previous)
{
    return gdi_SetOrigin(&context->state.viewportOrigin, x, y, previous);
}

static uint8_t *gdi_GetAddress(const Raster *raster, int x, int y)
{
    return raster->pixels + y * raster->pitch + x * (raster->depth / 8);
}

COLORREF GDI_Read(const Raster *raster, int x, int y)
{
    const uint8_t *from = gdi_GetAddress(raster, x, y);

    if (raster->depth == 16) {
        int color = *(const uint16_t *)from;
        int red = color >> 11;
        int green = color >> 5 & 0x3f;
        int blue = color & 0x1f;

        return RGB(red << 3 | red >> 2, green << 2 | green >> 4, blue << 3 | blue >> 2);
    }
    return RGB(from[2], from[1], from[0]);
}

void GDI_Write(const Raster *raster, int x, int y, COLORREF color)
{
    uint8_t *to = gdi_GetAddress(raster, x, y);

    if (raster->depth == 16) {
        *(uint16_t *)to = GetRValue(color) >> 3 << 11 | GetGValue(color) >> 2 << 5 | GetBValue(color) >> 3;
    } else {
        to[0] = GetBValue(color);
        to[1] = GetGValue(color);
        to[2] = GetRValue(color);
    }
}

int GDI_Contains(const Raster *raster, int x, int y)
{
    return x >= 0 && y >= 0 && x < raster->width && y < raster->height;
}

void GDI_Fill(const Raster *raster, int left, int top, int right, int bottom, COLORREF color)
{
    int x, y;

    left = SDL_max(left, 0);
    top = SDL_max(top, 0);
    right = SDL_min(right, raster->width);
    bottom = SDL_min(bottom, raster->height);
    for (y = top; y < bottom; y++) {
        for (x = left; x < right; x++)
            GDI_Write(raster, x, y, color);
    }
}

COLORREF GetPixel(HDC context, int x, int y)
{
    const Raster *raster = &context->state.raster;

    x = GDI_ToDeviceX(context, x);
    y = GDI_ToDeviceY(context, y);
    return GDI_Contains(raster, x, y) ? GDI_Read(raster, x, y) : (COLORREF)-1;
}

COLORREF SetPixel(HDC context, int x, int y, COLORREF color)
{
    const Raster *raster = &context->state.raster;

    x = GDI_ToDeviceX(context, x);
    y = GDI_ToDeviceY(context, y);
    if (!GDI_Contains(raster, x, y))
        return (COLORREF)-1;
    GDI_Write(raster, x, y, color);
    return GDI_Read(raster, x, y);
}

int SetDIBits(HDC context, HBITMAP bitmap, UINT start, UINT lines, const void *bits, const BITMAPINFO *info, UINT usage)
{
    const Raster *raster = &bitmap->raster;
    Raster source;
    size_t pitch;
    UINT row;
    int x;

    if (!gdi_IsSupported(&info->bmiHeader))
        return 0;
    pitch = gdi_GetPitch(info->bmiHeader.biWidth, info->bmiHeader.biBitCount);
    source.width = info->bmiHeader.biWidth;
    source.depth = info->bmiHeader.biBitCount;
    for (row = 0; row < lines; row++) {
        int y = start + row;

        if (info->bmiHeader.biHeight > 0)
            y = info->bmiHeader.biHeight - 1 - y;
        if (y < 0 || y >= raster->height)
            continue;
        source.pixels = (uint8_t *)bits + row * pitch;
        if (source.depth == raster->depth) {
            memcpy(gdi_GetAddress(raster, 0, y), source.pixels,
                SDL_min(source.width, raster->width) * source.depth / 8);
            continue;
        }
        source.pitch = 0;
        for (x = 0; x < SDL_min(source.width, raster->width); x++)
            GDI_Write(raster, x, y, GDI_Read(&source, x, 0));
    }
    return lines;
}

/* The part of an axis that StretchBlt draws, and what it is drawn from. */
typedef struct {
    int to;
    int size;
    int from;
    int sourceSize;
} Span;

static int gdi_Add(int a, int b)
{
    return (int)SDL_clamp((int64_t)a + b, INT_MIN, INT_MAX);
}

/* Picks one pixel, as Windows does without HALFTONE. Rows and columns are not rounded alike when shrinking. */
static int gdi_Pick(int i, int size, int sourceSize, int isColumn)
{
    int64_t offset = size >= sourceSize ? (sourceSize - 1) / 2 : isColumn ? sourceSize - (size + 1) / 2 : size / 2;

    return (int)SDL_min(((int64_t)i * sourceSize + offset) / size, sourceSize - 1);
}

/* HALFTONE as Wine does it: when a side of either picture cuts the area, both areas are cut down first, with a pixel
 * to spare, and what is left of the one is stretched onto what is left of the other. */
static int gdi_Clip(Span *span, int limit, int sourceLimit)
{
    int low = SDL_max(span->to, 0);
    int high = (int)SDL_min((int64_t)span->to + span->size, limit);
    int from = span->from;
    int end = span->from + span->sourceSize;

    if (low >= high)
        return 0;
    if (high - low != span->size) {
        from = span->from + (int)((int64_t)(low - span->to) * span->sourceSize / span->size) - 1;
        end = span->from + (int)((int64_t)(high - span->to) * span->sourceSize / span->size) + 1;
        from = SDL_max(from, span->from);
        end = SDL_min(end, span->from + span->sourceSize);
    }
    if (from < 0 || end > sourceLimit) {
        int newLow = low;
        int newHigh = high;

        if (from < 0) {
            newLow = span->to + (int)((int64_t)-span->from * span->size / span->sourceSize) - 1;
            from = 0;
        }
        if (end > sourceLimit) {
            newHigh = span->to + (int)((int64_t)(sourceLimit - span->from) * span->size / span->sourceSize) + 1;
            end = sourceLimit;
        }
        low = SDL_max(low, newLow);
        high = SDL_min(high, newHigh);
    }
    if (low >= high || from >= end)
        return 0;
    span->to = low;
    span->size = high - low;
    span->from = from;
    span->sourceSize = end - from;
    return 1;
}

/* A color as the dest can hold it. */
static COLORREF gdi_Reduce(COLORREF color, int depth)
{
    int red = GetRValue(color) >> 3;
    int green = GetGValue(color) >> 2;
    int blue = GetBValue(color) >> 3;

    if (depth != 16)
        return color;
    return RGB(red << 3 | red >> 2, green << 2 | green >> 4, blue << 3 | blue >> 2);
}

/* The color part of the way from one to another, in parts of 2^32. */
static COLORREF gdi_Blend(COLORREF a, COLORREF b, uint32_t part)
{
    uint64_t rest = ((uint64_t)1 << 32) - part;
    uint64_t half = (uint64_t)1 << 31;

    return RGB((GetRValue(a) * rest + (uint64_t)GetRValue(b) * part + half) >> 32,
        (GetGValue(a) * rest + (uint64_t)GetGValue(b) * part + half) >> 32,
        (GetBValue(a) * rest + (uint64_t)GetBValue(b) * part + half) >> 32);
}

/* Blends the four pixels around the point in the source, also when shrinking. */
static void gdi_StretchSmooth(const Raster *to, const Raster *from, Span x, Span y)
{
    uint64_t stepX, stepY;
    int column, row;

    if (!gdi_Clip(&x, to->width, from->width) || !gdi_Clip(&y, to->height, from->height))
        return;
    stepX = ((uint64_t)x.sourceSize << 32) / x.size;
    stepY = ((uint64_t)y.sourceSize << 32) / y.size;
    for (row = 0; row < y.size; row++) {
        uint64_t atY = row * stepY;
        int above = y.from + (int)(atY >> 32);
        int below = SDL_min(above + 1, y.from + y.sourceSize - 1);

        for (column = 0; column < x.size; column++) {
            uint64_t atX = column * stepX;
            int left = x.from + (int)(atX >> 32);
            int right = SDL_min(left + 1, x.from + x.sourceSize - 1);
            COLORREF top = gdi_Blend(gdi_Reduce(GDI_Read(from, left, above), to->depth),
                gdi_Reduce(GDI_Read(from, right, above), to->depth), (uint32_t)atX);
            COLORREF bottom = gdi_Blend(gdi_Reduce(GDI_Read(from, left, below), to->depth),
                gdi_Reduce(GDI_Read(from, right, below), to->depth), (uint32_t)atX);

            GDI_Write(to, x.to + column, y.to + row, gdi_Blend(top, bottom, (uint32_t)atY));
        }
    }
}

static void gdi_StretchPlain(const Raster *to, const Raster *from, Span x, Span y)
{
    int first = SDL_max(-x.to, 0);
    int last = SDL_min(x.size, to->width - x.to);
    int column, row;

    for (row = SDL_max(-y.to, 0); row < SDL_min(y.size, to->height - y.to); row++) {
        int sourceRow = y.from + gdi_Pick(row, y.size, y.sourceSize, 0);

        for (column = first; column < last; column++) {
            int sourceColumn = x.from + gdi_Pick(column, x.size, x.sourceSize, 1);

            if (GDI_Contains(from, sourceColumn, sourceRow))
                GDI_Write(to, x.to + column, y.to + row, GDI_Read(from, sourceColumn, sourceRow));
        }
    }
}

/* Mirroring is not supported, the game has no use for it. */
BOOL StretchBlt(HDC dest, int x, int y, int width, int height, HDC source, int sourceX, int sourceY, int sourceWidth,
    int sourceHeight, DWORD operation)
{
    Span across, down;

    if (!source)
        return FALSE;
    across.to = GDI_ToDeviceX(dest, x);
    down.to = GDI_ToDeviceY(dest, y);
    across.size = GDI_ToDeviceX(dest, gdi_Add(x, width)) - across.to;
    down.size = GDI_ToDeviceY(dest, gdi_Add(y, height)) - down.to;
    across.from = GDI_ToDeviceX(source, sourceX);
    down.from = GDI_ToDeviceY(source, sourceY);
    across.sourceSize = GDI_ToDeviceX(source, gdi_Add(sourceX, sourceWidth)) - across.from;
    down.sourceSize = GDI_ToDeviceY(source, gdi_Add(sourceY, sourceHeight)) - down.from;
    if (across.size <= 0 || down.size <= 0 || across.sourceSize <= 0 || down.sourceSize <= 0)
        return TRUE;
    if (dest->state.stretchMode == HALFTONE)
        gdi_StretchSmooth(&dest->state.raster, &source->state.raster, across, down);
    else
        gdi_StretchPlain(&dest->state.raster, &source->state.raster, across, down);
    return TRUE;
}

BOOL BitBlt(HDC dest, int x, int y, int width, int height, HDC source, int sourceX, int sourceY, DWORD operation)
{
    return StretchBlt(dest, x, y, width, height, source, sourceX, sourceY, width, height, operation);
}
