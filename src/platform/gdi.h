#pragma once

#include "platform/windows.h"

/* Pixels in memory. The first row is the topmost, and the pitch is negative when the rows are stored from the bottom.
 */
typedef struct {
    uint8_t *pixels;
    intptr_t pitch;
    int width;
    int height;
    int depth;
} Raster;

typedef enum {
    OBJECT_NONE,
    OBJECT_BITMAP,
    OBJECT_BRUSH,
    OBJECT_PEN,
    OBJECT_FONT
} ObjectType;

/* Every GDI object starts with this. */
typedef struct {
    ObjectType type;
    int isStock;
} Object;

struct PLATFORM_Bitmap {
    Object object;
    Raster raster;
    void *bits;
};

struct PLATFORM_Brush {
    Object object;
    COLORREF color;
    int isNull;
};

struct PLATFORM_Pen {
    Object object;
    COLORREF color;
    int isNull;
};

struct PLATFORM_Font {
    Object object;
    LOGFONT logFont;
};

typedef struct {
    int horizontalSize;
    int verticalSize;
    int width;
    int height;
    int dpi;
    int isPage;
} Device;

/* What SaveDC remembers. */
typedef struct {
    Raster raster;
    HBITMAP bitmap;
    HBRUSH brush;
    HPEN pen;
    HFONT font;
    COLORREF textColor;
    int bkMode;
    int stretchMode;
    int graphicsMode;
    int mapMode;
    POINT windowOrigin;
    POINT viewportOrigin;
    SIZE windowExtent;
    SIZE viewportExtent;
} State;

struct PLATFORM_Context {
    State state;
    State *saved;
    int savedCount;
    Device device;
    void *owner;
    void (*dispose)(void *owner);
};

/* A context that draws straight to pixels someone else owns. */
HDC GDI_CreateContext(const Raster *raster);

/* Logical coordinates to device coordinates, limited so that they can be added and multiplied safely. */
int GDI_ToDeviceX(HDC context, int x);
int GDI_ToDeviceY(HDC context, int y);

COLORREF GDI_Read(const Raster *raster, int x, int y);
void GDI_Write(const Raster *raster, int x, int y, COLORREF color);
int GDI_Contains(const Raster *raster, int x, int y);
/* Fills the part of the rectangle that is inside the picture. The right and bottom edges are left out. */
void GDI_Fill(const Raster *raster, int left, int top, int right, int bottom, COLORREF color);
