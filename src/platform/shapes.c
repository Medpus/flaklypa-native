/* Rectangle, Ellipse and Polygon, pixel for pixel as Windows draws them with a pen one pixel wide. */
#include "platform/gdi.h"

#include <SDL3/SDL.h>
#include <limits.h>
#include <stdlib.h>

#define MAX_ELLIPSE_SIZE 0x4000

typedef struct {
    int left;
    int top;
    int right;
    int bottom;
} Box;

/* The corners in device coordinates, in order. */
static Box shapes_GetBox(HDC context, int left, int top, int right, int bottom)
{
    int x1 = GDI_ToDeviceX(context, left);
    int y1 = GDI_ToDeviceY(context, top);
    int x2 = GDI_ToDeviceX(context, right);
    int y2 = GDI_ToDeviceY(context, bottom);
    Box box;

    box.left = SDL_min(x1, x2);
    box.top = SDL_min(y1, y2);
    box.right = SDL_max(x1, x2);
    box.bottom = SDL_max(y1, y2);
    return box;
}

static void shapes_FillBrush(HDC context, int left, int top, int right, int bottom)
{
    if (!context->state.brush->isNull)
        GDI_Fill(&context->state.raster, left, top, right, bottom, context->state.brush->color);
}

static void shapes_FillPen(HDC context, int left, int top, int right, int bottom)
{
    if (!context->state.pen->isNull)
        GDI_Fill(&context->state.raster, left, top, right, bottom, context->state.pen->color);
}

BOOL Rectangle(HDC context, int left, int top, int right, int bottom)
{
    Box box = shapes_GetBox(context, left, top, right, bottom);

    if (box.left == box.right || box.top == box.bottom)
        return TRUE;
    shapes_FillBrush(context, box.left + 1, box.top + 1, box.right - 1, box.bottom - 1);
    shapes_FillPen(context, box.left, box.top, box.right, box.top + 1);
    shapes_FillPen(context, box.left, box.bottom - 1, box.right, box.bottom);
    shapes_FillPen(context, box.left, box.top, box.left + 1, box.bottom);
    shapes_FillPen(context, box.right - 1, box.top, box.right, box.bottom);
    return TRUE;
}

/* Walks a quarter of the ellipse and notes the leftmost pixel of the outline in each row of the upper half. */
static void shapes_TraceEllipse(int width, int height, int *leftmost)
{
    int64_t across = width - 1;
    int64_t down = height - 1;
    int64_t odd = down & 1;
    int64_t stepX = 4 * (1 - across) * down * down;
    int64_t stepY = 4 * (odd + 1) * across * across;
    int64_t error = stepX + stepY + odd * across * across;
    int64_t changeX = 8 * down * down;
    int64_t changeY = 8 * across * across;
    int x = 0;
    int y = (int)(height / 2);
    int i;

    for (i = 0; i < (height + 1) / 2; i++)
        leftmost[i] = INT_MAX;
    while (x <= width - 1 - x) {
        int row = SDL_min(y, height - 1 - y);
        int64_t twice = 2 * error;

        if (row >= 0)
            leftmost[row] = SDL_min(leftmost[row], x);
        if (twice <= stepY) {
            y++;
            stepY += changeY;
            error += stepY;
        }
        if (twice >= stepX) {
            x++;
            stepX += changeX;
            error += stepX;
        }
    }
}

BOOL Ellipse(HDC context, int left, int top, int right, int bottom)
{
    Box box = shapes_GetBox(context, left, top, right, bottom);
    int width = box.right - box.left;
    int height = box.bottom - box.top;
    int previous;
    int *leftmost;
    int row;

    if (!width || !height || (width == 1 && height == 1))
        return TRUE;
    if (width > MAX_ELLIPSE_SIZE || height > MAX_ELLIPSE_SIZE)
        return FALSE;
    /* Too narrow to have an inside. */
    if (width <= 2) {
        shapes_FillPen(context, box.left, box.top, box.right, box.bottom);
        return TRUE;
    }
    leftmost = malloc((height + 1) / 2 * sizeof(*leftmost));
    if (!leftmost)
        return FALSE;
    shapes_TraceEllipse(width, height, leftmost);
    previous = (width - 1) / 2 + 1;
    for (row = 0; row < (height + 1) / 2; row++) {
        int start = leftmost[row];
        int end, i;

        if (start == INT_MAX)
            continue;
        /* The outline reaches from here to the pixel before the row above starts. */
        end = previous > (width - 1) / 2 ? (width - 1) / 2 : SDL_max(start, previous - 1);
        for (i = 0; i < 2; i++) {
            int y = i ? box.bottom - 1 - row : box.top + row;

            shapes_FillBrush(context, box.left + end + 1, y, box.right - end - 1, y + 1);
            shapes_FillPen(context, box.left + start, y, box.left + end + 1, y + 1);
            shapes_FillPen(context, box.right - end - 1, y, box.right - start, y + 1);
        }
        previous = start;
    }
    free(leftmost);
    return TRUE;
}

/* A line without its last point. Halfway between two pixels, the one with the lower coordinate is taken. */
static void shapes_Line(HDC context, POINT from, POINT to)
{
    const Raster *raster = &context->state.raster;
    int64_t across = llabs((int64_t)to.x - from.x);
    int64_t down = llabs((int64_t)to.y - from.y);
    int stepX = to.x > from.x ? 1 : -1;
    int stepY = to.y > from.y ? 1 : -1;
    int isWide = across > down;
    int64_t length = isWide ? across : down;
    int64_t rise = isWide ? down : across;
    int start = isWide ? from.x : from.y;
    int step = isWide ? stepX : stepY;
    int size = isWide ? raster->width : raster->height;
    int64_t bias = (isWide ? stepY : stepX) > 0;
    /* Only the steps inside the picture, however long the line is. */
    int64_t first = SDL_max(step > 0 ? -(int64_t)start : (int64_t)start - size + 1, 0);
    int64_t last = SDL_min(step > 0 ? (int64_t)size - start : (int64_t)start + 1, length);
    int64_t i;

    for (i = first; i < last; i++) {
        int minor = (int)((2 * i * rise + length - bias) / (2 * length));
        int x = from.x + stepX * (isWide ? (int)i : minor);
        int y = from.y + stepY * (isWide ? minor : (int)i);

        if (GDI_Contains(raster, x, y))
            GDI_Write(raster, x, y, context->state.pen->color);
    }
}

static int64_t shapes_DivideUp(int64_t value, int64_t divisor)
{
    return value / divisor + (value % divisor > 0);
}

static int shapes_Compare(const void *a, const void *b)
{
    return (*(const int *)a > *(const int *)b) - (*(const int *)a < *(const int *)b);
}

/* Fills every other span between the edges. */
static void shapes_FillPolygon(HDC context, const POINT *points, int count, int *edges)
{
    int top = INT_MAX;
    int bottom = INT_MIN;
    int i, y;

    for (i = 0; i < count; i++) {
        top = SDL_min(top, points[i].y);
        bottom = SDL_max(bottom, points[i].y);
    }
    top = SDL_max(top, 0);
    bottom = SDL_min(bottom, context->state.raster.height);
    for (y = top; y < bottom; y++) {
        int crossings = 0;

        for (i = 0; i < count; i++) {
            POINT a = points[i];
            POINT b = points[(i + 1) % count];

            if (a.y > b.y) {
                POINT swapped = a;

                a = b;
                b = swapped;
            }
            if (y >= a.y && y < b.y)
                edges[crossings++] = (int)(a.x + shapes_DivideUp((int64_t)(y - a.y) * (b.x - a.x), b.y - a.y));
        }
        qsort(edges, crossings, sizeof(*edges), shapes_Compare);
        for (i = 0; i + 1 < crossings; i += 2)
            shapes_FillBrush(context, edges[i], y, edges[i + 1], y + 1);
    }
}

BOOL Polygon(HDC context, const POINT *points, int count)
{
    POINT *device;
    int *edges;
    int i;

    if (count < 2 || count > INT_MAX / (int)sizeof(*device))
        return FALSE;
    device = malloc(count * sizeof(*device));
    edges = malloc(count * sizeof(*edges));
    if (device && edges) {
        for (i = 0; i < count; i++) {
            device[i].x = GDI_ToDeviceX(context, points[i].x);
            device[i].y = GDI_ToDeviceY(context, points[i].y);
        }
        shapes_FillPolygon(context, device, count, edges);
        if (!context->state.pen->isNull) {
            for (i = 0; i < count; i++)
                shapes_Line(context, device[i], device[(i + 1) % count]);
        }
    }
    free(edges);
    free(device);
    return device && edges;
}
