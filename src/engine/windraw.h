#pragma once

#include "engine/draw.h"
#include "engine/platform.h"

#include "platform/ddraw.h"

#define SCREEN_WINDOWED 1
#define SCREEN_FULLSCREEN 2

#define MEMORY_VIDEO 1
#define MEMORY_SYSTEM 2

#define BLT_TRANSPARENT 4

#define ZOOM_OFF 0
#define ZOOM_MOUSE 1
#define ZOOM_ANIM 2
#define ZOOM_POINT 3

int WINDRAW_UpdateClientRect(void);
int WINDRAW_GetSurfaceDesc(Surface *surface, DDSURFACEDESC *desc);
void WINDRAW_SetMemory(int memory);
int WINDRAW_GetMode(void);
int WINDRAW_SetMode(int width, int height, int depth, int refreshRate, int mode);
int WINDRAW_Init(void *window);
void WINDRAW_Exit(void);
Surface *WINDRAW_GetPrimary(void);
Surface *WINDRAW_GetBackBuffer(void);
int WINDRAW_LockSurface(Surface *surface, DDSURFACEDESC *desc);
int WINDRAW_UnlockSurface(Surface *surface);
int WINDRAW_Flip(void);
int WINDRAW_FlipToGDI(void);
int WINDRAW_CreateSurface(int width, int height, int memory, Surface **surface);
void WINDRAW_DestroySurface(Surface *surface);
int WINDRAW_RestoreSurface(Surface *surface);
int WINDRAW_IsLost(Surface *surface);
int WINDRAW_GetPixel(Surface *surface, int x, int y);
int WINDRAW_GetCompatibleColor(Surface *surface, int color);
int WINDRAW_SetColorKey(Surface *surface, int color);
int WINDRAW_FillRect(Surface *surface, Rect *rect, int color);
int WINDRAW_ScaleRect(Surface *dest, Rect *destRect, Surface *source, Rect *sourceRect, int flags);
int WINDRAW_Blt(Surface *dest, int x, int y, Surface *source, Rect *rect, int flags);
int WINDRAW_GetDC(Surface *surface, HDC *context);
int WINDRAW_ReleaseDC(Surface *surface, HDC context);
void WINDRAW_SetZoom(int mode, float scale, void *target);
