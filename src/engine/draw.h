#pragma once

#include "engine/rect.h"

#define FONT_GLYPHS 256
#define FONT_NORMAL 0
#define FONT_BOLD 700

#define TRANSFORM_COUNT 8

typedef struct IDirectDrawSurface2 Surface;

typedef struct {
    int width;
    int height;
    int depth;
    int pitch;
    void *pixels;
    int greenMask;
} SurfaceDesc;

typedef struct {
    void *handle;
    Surface *surface;
    int colorKey;
    int glyphCount;
    Rect glyphs[FONT_GLYPHS];
    Point averageSize;
    Point largestSize;
    Point spacing;
    Point tabSize;
} Font;

void DRAW_InitBlending(void);
void DRAW_BlendBits555(void *dest, int destPitch, int width, int height, void *source, int sourcePitch, int alpha,
    int colorKey);
void DRAW_BlendBits565(void *dest, int destPitch, int width, int height, void *source, int sourcePitch, int alpha,
    int colorKey);
Font *DRAW_GetFont(void);
Font *DRAW_GetDebugFont(void);
int DRAW_IsReady(void);
int DRAW_Suspend(void);
int DRAW_Resume(void);
int DRAW_SetMode(int width, int height);
int DRAW_GetScreenSize(int *width, int *height);
int DRAW_ScanSurface(Surface *surface);
int DRAW_Init(void *window, int width, int height);
int DRAW_GetSurfaceDesc(Surface *surface, SurfaceDesc *desc);
int DRAW_LockSurface(Surface *surface, SurfaceDesc *desc);
Surface *DRAW_CreateSurface(int width, int height);
Surface *DRAW_CreateVideoSurface(int width, int height);
Surface *DRAW_LoadBitmap(char *path, int memory);
void DRAW_Invalidate(int left, int top, int right, int bottom);
void DRAW_SetClipRect(Rect *rect);
int DRAW_BltRectClipped(Surface *dest, Surface *source, int sourceX, int sourceY, int x, int y, int width, int height,
    int transparent);
int DRAW_BltClipped(Surface *dest, int x, int y, Surface *source, int transparent);
int DRAW_BltRect(Surface *dest, Surface *source, int sourceX, int sourceY, int x, int y, int width, int height,
    int transparent);
int DRAW_CreateFont(Font *font, char *name, int size, int weight, int italic, int underline);
int DRAW_GetTextSize(int *width, int *height, Font *font, char *format, ...);
int DRAW_Print(Surface *surface, int x, int y, Font *font, int color, char *format, ...);
int DRAW_PrintInRect(Surface *surface, Rect *rect, int align, Font *font, int color, char *format, ...);
int DRAW_RestoreSurfaces(void);
int DRAW_IsLost(Surface *surface);
Surface *DRAW_TransformSurface(Surface *surface, int transform);
void DRAW_DestroyFont(Font *font);
int DRAW_GetTextExtent(Font *font, char *text, int length, int *width, int *height);
int DRAW_GetTextLine(Font *font, char *text, int width, int start, int *length, int *next);
int DRAW_GetTextHeight(Font *font, char *text, int width);
int DRAW_PrintText(Surface *surface, int x, int y, Font *font, int color, char *text, int length);
int DRAW_PrintWrapped(Surface *surface, Rect *rect, Font *font, int color, char *text);
int DRAW_PrintWrappedAligned(Surface *surface, Rect *rect, Font *font, int color, char *text, int align);
