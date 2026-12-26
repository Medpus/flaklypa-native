#pragma once

#define ALIGN_LEFT 0x000
#define ALIGN_CENTER 0x100
#define ALIGN_RIGHT 0x200
#define ALIGN_TOP 0x00
#define ALIGN_MIDDLE 0x01
#define ALIGN_BOTTOM 0x02

typedef struct {
    int x;
    int y;
} Point;

typedef struct {
    int left;
    int top;
    int right;
    int bottom;
} Rect;

void POINT_Set(Point *point, int x, int y);
int POINT_IsNear(int x1, int y1, int distance, int x2, int y2);
void RECT_Make(Rect *rect, int x, int y, int width, int height);
void RECT_Set(Rect *rect, int left, int top, int right, int bottom);
void RECT_GetOrigin(Rect *rect, int *x, int *y);
void RECT_GetSize(Rect *rect, int *width, int *height);
void RECT_GetCenter(Rect *rect, int *x, int *y);
void RECT_MoveTo(Rect *source, int x, int y, Rect *dest);
int RECT_GetArea(Rect *rect);
int RECT_Contains(int x, int y, Rect *rect);
int RECT_IsInside(Rect *inner, Rect *outer);
int RECT_Overlaps(Rect *a, Rect *b);
int RECT_Intersect(Rect *dest, Rect *a, Rect *b);
int RECT_Union(Rect *dest, Rect *a, Rect *b);
int RECT_Merge(Rect *dest, Rect *a, Rect *b);
void RECT_Align(int *x, int *y, int width, int height, Rect *rect, int align);
void RECT_GetLargestSize(Rect *rects, int count, int *width, int *height);
void RECT_GetAverageSize(Rect *rects, int count, int *width, int *height);
