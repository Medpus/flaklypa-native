#include "engine/rect.h"

#include <math.h>

#include "engine/macros.h"

void POINT_Set(Point *point, int x, int y)
{
    point->x = x;
    point->y = y;
}

int POINT_IsNear(int x1, int y1, int distance, int x2, int y2)
{
    x1 -= x2;
    y1 -= y2;
    return ROUND(sqrt(x1 * x1 + y1 * y1)) <= distance;
}

void RECT_Make(Rect *rect, int x, int y, int width, int height)
{
    rect->left = x;
    rect->top = y;
    rect->right = x + width;
    rect->bottom = y + height;
}

void RECT_Set(Rect *rect, int left, int top, int right, int bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

void RECT_GetOrigin(Rect *rect, int *x, int *y)
{
    *x = rect->left;
    *y = rect->top;
}

void RECT_GetSize(Rect *rect, int *width, int *height)
{
    *width = rect->right - rect->left;
    *height = rect->bottom - rect->top;
}

void RECT_GetCenter(Rect *rect, int *x, int *y)
{
    Point size;

    RECT_GetSize(rect, &size.x, &size.y);
    RECT_GetOrigin(rect, x, y);
    *x += size.x / 2;
    *y += size.y / 2;
}

void RECT_MoveTo(Rect *source, int x, int y, Rect *dest)
{
    dest->right = x + source->right - source->left;
    dest->bottom = y + source->bottom - source->top;
    dest->left = x;
    dest->top = y;
}

int RECT_GetArea(Rect *rect)
{
    Point size;

    RECT_GetSize(rect, &size.x, &size.y);
    return size.x * size.y;
}

int RECT_Contains(int x, int y, Rect *rect)
{
    return rect->left <= x && x < rect->right && rect->top <= y && y < rect->bottom;
}

int RECT_IsInside(Rect *inner, Rect *outer)
{
    return outer->left <= inner->left && outer->top <= inner->top && inner->right <= outer->right
        && inner->bottom <= outer->bottom;
}

int RECT_Overlaps(Rect *a, Rect *b)
{
    return b->right > a->left && b->bottom > a->top && a->right > b->left && a->bottom > b->top;
}

int RECT_Intersect(Rect *dest, Rect *a, Rect *b)
{
    if (!RECT_Overlaps(a, b))
        return 0;
    if (dest) {
        dest->left = MAX(a->left, b->left);
        dest->top = MAX(a->top, b->top);
        dest->right = MIN(a->right, b->right);
        dest->bottom = MIN(a->bottom, b->bottom);
    }
    return 1;
}

int RECT_Union(Rect *dest, Rect *a, Rect *b)
{
    dest->left = MIN(a->left, b->left);
    dest->top = MIN(a->top, b->top);
    dest->right = MAX(a->right, b->right);
    dest->bottom = MAX(a->bottom, b->bottom);
    return 1;
}

int RECT_Merge(Rect *dest, Rect *a, Rect *b)
{
    if (!RECT_Overlaps(a, b))
        return 0;
    RECT_Union(dest, a, b);
    return RECT_GetArea(a) + RECT_GetArea(b) >= RECT_GetArea(dest);
}

void RECT_Align(int *x, int *y, int width, int height, Rect *rect, int align)
{
    Point point;

    RECT_GetSize(rect, &point.x, &point.y);
    switch (align & 0xff00) {
    case ALIGN_LEFT:
        point.x = rect->left;
        break;
    case ALIGN_CENTER:
        point.x = rect->left + (point.x - width) / 2;
        break;
    case ALIGN_RIGHT:
        point.x = rect->right - width;
        break;
    }
    switch (align & 0xff) {
    case ALIGN_TOP:
        point.y = rect->top;
        break;
    case ALIGN_MIDDLE:
        point.y = rect->top + (point.y - height) / 2;
        break;
    case ALIGN_BOTTOM:
        point.y = rect->bottom - height;
        break;
    }
    if (x)
        *x = point.x;
    if (y)
        *y = point.y;
}

void RECT_GetLargestSize(Rect *rects, int count, int *width, int *height)
{
    Point largest;
    int i;

    POINT_Set(&largest, 0, 0);
    for (i = 0; i < count; i++) {
        Point size;

        RECT_GetSize(&rects[i], &size.x, &size.y);
        largest.x = MAX(largest.x, size.x);
        largest.y = MAX(largest.y, size.y);
    }
    *width = largest.x;
    *height = largest.y;
}

void RECT_GetAverageSize(Rect *rects, int count, int *width, int *height)
{
    Point total;
    float average;
    int i;

    POINT_Set(&total, 0, 0);
    for (i = 0; i < count; i++) {
        Point size;

        RECT_GetSize(&rects[i], &size.x, &size.y);
        total.x += size.x;
        total.y += size.y;
    }
    average = (float)total.x / count;
    *width = ROUNDF(average);
    average = (float)total.y / count;
    *height = ROUNDF(average);
}
