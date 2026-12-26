#include "engine/draw.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "engine/bitfont.h"
#include "engine/config.h"
#include "engine/debug.h"
#include "engine/imgupdt.h"
#include "engine/macros.h"
#include "engine/player.h"
#include "engine/scene.h"
#include "engine/windraw.h"
#include "engine/winfont.h"
#include "engine/winload.h"
#include "gui/dialog.h"

#define LEVELS 256
#define FULL (LEVELS - 1)

static Rect clipRect = {0, 0, SCENE_WIDTH, SCENE_HEIGHT};
static int blend6[LEVELS][64];
static int blend5[LEVELS][32];
static int ready;
static Font normalFont;
static Font debugFont;
static int suspendCount;

static Surface *draw_TransformSurfaceSW(Surface *dest, Surface *source, int transform);

void DRAW_InitBlending(void)
{
    int level, value;

    for (level = 0; level < LEVELS; level++) {
        float scale = level / 256.0f;

        for (value = 0; value < 32; value++)
            blend5[level][value] = ROUNDF(value * scale);
    }
    for (level = 0; level < LEVELS; level++) {
        float scale = level / 256.0f;

        for (value = 0; value < 64; value++)
            blend6[level][value] = ROUNDF(value * scale);
    }
}

static unsigned short draw_Blend555(unsigned short a, unsigned short b, int alpha)
{
    int *from = blend5[alpha];
    int *to = blend5[FULL - alpha];
    int red = from[(a >> 10) & 0x1f] + to[(b >> 10) & 0x1f];
    int green = from[(a >> 5) & 0x1f] + to[(b >> 5) & 0x1f];
    int blue = from[a & 0x1f] + to[b & 0x1f];

    return ((red & 0x1f) << 10) | ((green & 0x1f) << 5) | (blue & 0x1f);
}

static unsigned short draw_Blend565(unsigned short a, unsigned short b, int alpha)
{
    int *from = blend5[alpha];
    int *to = blend6[FULL - alpha];
    int red = from[(a >> 11) & 0x1f] + to[(b >> 11) & 0x1f];
    int green = blend6[alpha][(a >> 5) & 0x3f] + blend6[FULL - alpha][(b >> 5) & 0x3f];
    int blue = from[a & 0x1f] + to[b & 0x1f];

    return ((red & 0x1f) << 11) | ((green & 0x3f) << 5) | (blue & 0x1f);
}

void DRAW_BlendBits555(void *dest, int destPitch, int width, int height, void *source, int sourcePitch, int alpha,
    int colorKey)
{
    int x, y;

    for (y = 0; y < height; y++) {
        unsigned short *to = dest;
        unsigned short *from = source;

        for (x = 0; x < width; x++) {
            if (colorKey != from[x])
                to[x] = draw_Blend555(to[x], from[x], alpha);
        }
        dest = (char *)dest + destPitch;
        source = (char *)source + sourcePitch;
    }
}

void DRAW_BlendBits565(void *dest, int destPitch, int width, int height, void *source, int sourcePitch, int alpha,
    int colorKey)
{
    int x, y;

    for (y = 0; y < height; y++) {
        unsigned short *to = dest;
        unsigned short *from = source;

        for (x = 0; x < width; x++) {
            if (colorKey != from[x])
                to[x] = draw_Blend565(to[x], from[x], alpha);
        }
        dest = (char *)dest + destPitch;
        source = (char *)source + sourcePitch;
    }
}

Font *DRAW_GetFont(void)
{
    return &normalFont;
}

Font *DRAW_GetDebugFont(void)
{
    return &debugFont;
}

int DRAW_IsReady(void)
{
    return ready;
}

int DRAW_Suspend(void)
{
    if (suspendCount++ == 0) {
        ready = 0;
        if (WINDRAW_GetMode() != SCREEN_WINDOWED)
            WINDRAW_FlipToGDI();
        ShowCursor(TRUE);
        SetCursor(LoadCursor(NULL, IDC_ARROW));
    }
    return 1;
}

int DRAW_Resume(void)
{
    if (--suspendCount == 0) {
        ready = 1;
        if (WINDRAW_GetMode() != SCREEN_WINDOWED)
            WINDRAW_Flip();
        ShowCursor(FALSE);
    }
    return 1;
}

int DRAW_SetMode(int width, int height)
{
    Rect rect;

    if (WINDRAW_SetMode(width, height, 16, 0, WINDRAW_GetMode()) < 0)
        return 0;
    RECT_Make(&rect, 0, 0, width, height);
    IMGUPDT_SetScreenRect(&rect);
    PLAYER_SetBufferFormat();
    DIALOG_Exit();
    return 1;
}

int DRAW_GetScreenSize(int *width, int *height)
{
    SurfaceDesc desc;

    if (!DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc))
        return 0;
    *width = desc.width;
    *height = desc.height;
    return 1;
}

int DRAW_ScanSurface(Surface *surface)
{
    SurfaceDesc desc;
    char *row;
    int x, y;

    if (!DRAW_LockSurface(surface, &desc))
        return 0;
    row = desc.pixels;
    for (y = 0; y < desc.height; y++) {
        unsigned short *pixels = (unsigned short *)row;

        for (x = 0; x < desc.width; x++) {
            pixels[x] = pixels[x];
        }
        row += desc.pitch;
    }
    WINDRAW_UnlockSurface(surface);
    return 1;
}

int DRAW_Init(void *window, int width, int height)
{
    int memory, mode;

    WINDRAW_Init(window);
    ready = 1;
    CONFIG_GetInt("SysMem", &memory);
    CONFIG_GetInt("Windowed", &mode);
    memory = memory ? MEMORY_SYSTEM : 0;
    mode = mode ? SCREEN_WINDOWED : SCREEN_FULLSCREEN;
    IMGUPDT_SetBufferCount(mode != SCREEN_WINDOWED ? 2 : 1);
    WINDRAW_SetMemory(memory);
    if (WINDRAW_SetMode(width, height, 16, 0, mode) < 0)
        return 0;
    BITFONT_Load(&normalFont, "Amerigo BT_10_");
    BITFONT_Load(&debugFont, "Amerigo BT_10_");
    return 1;
}

static void draw_ConvertDesc(SurfaceDesc *dest, DDSURFACEDESC *source)
{
    dest->width = source->dwWidth;
    dest->height = source->dwHeight;
    dest->depth = source->ddpfPixelFormat.dwRGBBitCount;
    dest->pixels = source->lpSurface;
    dest->pitch = source->lPitch;
    dest->greenMask = source->ddpfPixelFormat.dwGBitMask;
}

int DRAW_GetSurfaceDesc(Surface *surface, SurfaceDesc *desc)
{
    DDSURFACEDESC windowsDesc;

    if (WINDRAW_GetSurfaceDesc(surface, &windowsDesc) < 0)
        return 0;
    draw_ConvertDesc(desc, &windowsDesc);
    return 1;
}

int DRAW_LockSurface(Surface *surface, SurfaceDesc *desc)
{
    DDSURFACEDESC windowsDesc;

    if (WINDRAW_LockSurface(surface, &windowsDesc) < 0)
        return 0;
    draw_ConvertDesc(desc, &windowsDesc);
    return 1;
}

Surface *DRAW_CreateSurface(int width, int height)
{
    Surface *surface;

    return WINDRAW_CreateSurface(width, height, MEMORY_SYSTEM, &surface) < 0 ? NULL : surface;
}

Surface *DRAW_CreateVideoSurface(int width, int height)
{
    Surface *surface;

    return WINDRAW_CreateSurface(width, height, MEMORY_VIDEO, &surface) < 0 ? NULL : surface;
}

Surface *DRAW_LoadBitmap(char *path, int memory)
{
    Surface *surface;

    return WINLOAD_LoadBitmap(path, memory, &surface) < 0 ? NULL : surface;
}

void DRAW_Invalidate(int left, int top, int right, int bottom)
{
    Rect rect;

    RECT_Set(&rect, left, top, right, bottom);
    IMGUPDT_AddRect(&rect);
}

void DRAW_SetClipRect(Rect *rect)
{
    if (!rect)
        RECT_Make(&clipRect, 0, 0, SCENE_WIDTH, SCENE_HEIGHT);
    else
        clipRect = *rect;
}

int DRAW_BltRectClipped(Surface *dest, Surface *source, int sourceX, int sourceY, int x, int y, int width, int height,
    int transparent)
{
    Rect destRect, sourceRect;
    Point size;
    int left, top;

    RECT_Make(&destRect, x, y, width, height);
    if (!RECT_Intersect(&destRect, &destRect, &clipRect))
        return 1;
    left = destRect.left - x + sourceX;
    top = destRect.top - y + sourceY;
    RECT_GetSize(&destRect, &size.x, &size.y);
    RECT_Make(&sourceRect, left, top, size.x, size.y);
    return WINDRAW_Blt(dest, destRect.left, destRect.top, source, &sourceRect, transparent ? BLT_TRANSPARENT : 0) >= 0;
}

int DRAW_BltClipped(Surface *dest, int x, int y, Surface *source, int transparent)
{
    SurfaceDesc desc;

    DRAW_GetSurfaceDesc(source, &desc);
    return DRAW_BltRectClipped(dest, source, 0, 0, x, y, desc.width, desc.height, transparent);
}

int DRAW_BltRect(Surface *dest, Surface *source, int sourceX, int sourceY, int x, int y, int width, int height,
    int transparent)
{
    Rect sourceRect;

    RECT_Make(&sourceRect, sourceX, sourceY, width, height);
    return WINDRAW_Blt(dest, x, y, source, &sourceRect, transparent ? BLT_TRANSPARENT : 0) >= 0;
}

int DRAW_CreateFont(Font *font, char *name, int size, int weight, int italic, int underline)
{
    int style = 0;

    if (weight == FONT_BOLD)
        style |= FONTSTYLE_BOLD;
    if (italic)
        style |= FONTSTYLE_ITALIC;
    if (underline)
        style |= FONTSTYLE_UNDERLINE;
    return WINFONT_Create(font, name, size, style) >= 0;
}

int DRAW_GetTextSize(int *width, int *height, Font *font, char *format, ...)
{
    char text[256];
    va_list arguments;

    va_start(arguments, format);
    vsprintf(text, format, arguments);
    va_end(arguments);
    return DRAW_GetTextExtent(font, text, strlen(text), width, height);
}

int DRAW_Print(Surface *surface, int x, int y, Font *font, int color, char *format, ...)
{
    char text[256];
    va_list arguments;

    va_start(arguments, format);
    vsprintf(text, format, arguments);
    va_end(arguments);
    return DRAW_PrintText(surface, x, y, font, color, text, strlen(text));
}

int DRAW_PrintInRect(Surface *surface, Rect *rect, int align, Font *font, int color, char *format, ...)
{
    char text[256];
    Rect whole;
    Point position, size;
    va_list arguments;

    va_start(arguments, format);
    vsprintf(text, format, arguments);
    va_end(arguments);
    if (!rect) {
        SurfaceDesc desc;

        DRAW_GetSurfaceDesc(surface, &desc);
        RECT_Make(&whole, 0, 0, desc.width, desc.height);
        rect = &whole;
    }
    DRAW_GetTextExtent(font, text, strlen(text), &size.x, &size.y);
    RECT_Align(&position.x, &position.y, size.x, size.y, rect, align);
    return DRAW_PrintText(surface, position.x, position.y, font, color, text, strlen(text));
}

int DRAW_RestoreSurfaces(void)
{
    if (WINDRAW_GetPrimary())
        WINDRAW_RestoreSurface(WINDRAW_GetPrimary());
    if (WINDRAW_GetBackBuffer())
        WINDRAW_RestoreSurface(WINDRAW_GetBackBuffer());
    return 1;
}

int DRAW_IsLost(Surface *surface)
{
    return WINDRAW_IsLost(surface) == DDERR_SURFACELOST;
}

Surface *DRAW_TransformSurface(Surface *surface, int transform)
{
    SurfaceDesc desc;
    Surface *result;
    int width, height;

    if (!DRAW_GetSurfaceDesc(surface, &desc)) {
        DEBUG_Warning("DRAW_TransformSurface: DRAW_GetSurfaceDesc(src) failed");
        return NULL;
    }
    switch (transform) {
    case 0:
    case 2:
    case 4:
    case 6:
        width = desc.width;
        height = desc.height;
        break;
    case 1:
    case 3:
    case 5:
    case 7:
        width = desc.height;
        height = desc.width;
        break;
    default:
        DEBUG_Warning("DRAW_TransformSurface: invalid transform: %d", transform);
        return NULL;
    }
    result = DRAW_CreateSurface(width, height);
    if (!result) {
        DEBUG_Warning("DRAW_TransformSurface: DRAW_CreateSurface failed");
        return NULL;
    }
    switch (transform) {
    case 0:
    case 2:
    case 4:
    case 6:
        return draw_TransformSurfaceSW(result, surface, transform);
    case 1:
    case 3:
    case 5:
    case 7:
        return draw_TransformSurfaceSW(result, surface, transform);
    default:
        DEBUG_Warning("DRAW_TransformSurface: invalid transform: %d", transform);
        return NULL;
    }
}

static Surface *draw_TransformSurfaceSW(Surface *dest, Surface *source, int transform)
{
    SurfaceDesc sourceDesc, destDesc;
    unsigned short *from, *to;
    int width, height, sourcePitch, destWidth, destHeight, destPitch;
    int x, y;

    if (!DRAW_LockSurface(source, &sourceDesc)) {
        DEBUG_Warning("draw_TransformSurfaceSW: DRAW_LockSurface(src) failed");
        return NULL;
    }
    width = sourceDesc.width;
    height = sourceDesc.height;
    from = sourceDesc.pixels;
    sourcePitch = sourceDesc.pitch / 2;
    if (!DRAW_LockSurface(dest, &destDesc)) {
        DEBUG_Warning("draw_TransformSurfaceSW: DRAW_LockSurface(dst) failed");
        WINDRAW_UnlockSurface(source);
        return dest;
    }
    destWidth = destDesc.width;
    destHeight = destDesc.height;
    to = destDesc.pixels;
    destPitch = destDesc.pitch / 2;
    switch (transform) {
    case 0:
        for (x = 0; x < width; x++) {
            for (y = 0; y < height; y++)
                to[y * destPitch + x] = from[y * sourcePitch + x];
        }
        break;
    case 1:
        for (x = 0; x < width; x++) {
            for (y = 0; y < height; y++)
                to[x * destPitch + destWidth - y - 1] = from[y * sourcePitch + x];
        }
        break;
    case 2:
        for (x = 0; x < width; x++) {
            for (y = 0; y < height; y++)
                to[(destHeight - y - 1) * destPitch + destWidth - x - 1] = from[y * sourcePitch + x];
        }
        break;
    case 3:
        for (x = 0; x < width; x++) {
            for (y = 0; y < height; y++)
                to[(destHeight - x - 1) * destPitch + y] = from[y * sourcePitch + x];
        }
        break;
    case 4:
        for (x = 0; x < width; x++) {
            for (y = 0; y < height; y++)
                to[y * destPitch + destWidth - x - 1] = from[y * sourcePitch + x];
        }
        break;
    case 5:
        for (x = 0; x < width; x++) {
            for (y = 0; y < height; y++)
                to[(destHeight - x - 1) * destPitch + destWidth - y - 1] = from[y * sourcePitch + x];
        }
        break;
    case 6:
        for (x = 0; x < width; x++) {
            for (y = 0; y < height; y++)
                to[(destHeight - y - 1) * destPitch + x] = from[y * sourcePitch + x];
        }
        break;
    case 7:
        for (x = 0; x < width; x++) {
            for (y = 0; y < height; y++)
                to[x * destPitch + y] = from[y * sourcePitch + x];
        }
        break;
    }
    if (WINDRAW_UnlockSurface(dest) < 0)
        DEBUG_Warning("draw_TransformSurfaceSW: DRAW_UnlockSurface(dst) failed");
    if (WINDRAW_UnlockSurface(source) < 0)
        DEBUG_Warning("draw_TransformSurfaceSW: DRAW_UnlockSurface(src) failed");
    return dest;
}

void DRAW_DestroyFont(Font *font)
{
    if (font->handle)
        WINFONT_Destroy(font);
    else if (font->surface)
        BITFONT_Unload(font);
}

int DRAW_GetTextExtent(Font *font, char *text, int length, int *width, int *height)
{
    if (font->handle)
        return WINFONT_GetTextSize(font, text, length, width, height) >= 0;
    if (font->surface)
        return BITFONT_GetTextSize(font, text, length, width, height);
    return 0;
}

static int draw_IsSpace(int c);

int DRAW_GetTextLine(Font *font, char *text, int width, int start, int *length, int *next)
{
    Point size = {0, 0};
    int end = 0;
    int inWord, used, i;

    text += start;
    *length = 0;
    *next = start;
    inWord = !draw_IsSpace(*text);
    if (!*text)
        return 0;
    for (i = 0; text[i]; i++) {
        if (inWord) {
            if (draw_IsSpace(text[i])) {
                end = i;
                inWord = 0;
            }
        } else if (!draw_IsSpace(text[i])) {
            inWord = 1;
        }
        DRAW_GetTextExtent(font, text, i + 1, &size.x, &size.y);
        if (width <= size.x || text[i] == '\n')
            break;
    }
    if (text[i])
        i = end;
    used = i;
    if (draw_IsSpace(text[i]))
        used = i + 1;
    *length = i;
    *next = start + used;
    return used;
}

static int draw_IsSpace(int c)
{
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
        return 1;
    return 0;
}

int DRAW_GetTextHeight(Font *font, char *text, int width)
{
    int height = 0;
    int start = 0;
    int length;

    while (DRAW_GetTextLine(font, text, width, start, &length, &start))
        height += font->largestSize.y + font->spacing.y;
    return height;
}

int DRAW_PrintText(Surface *surface, int x, int y, Font *font, int color, char *text, int length)
{
    if (font->handle)
        return WINFONT_Print(surface, x, y, font, color, text, length) >= 0;
    if (font->surface)
        return BITFONT_Print(surface, x, y, font, text, length);
    return 0;
}

int DRAW_PrintWrapped(Surface *surface, Rect *rect, Font *font, int color, char *text)
{
    Point position, size;
    int start = 0;
    int length, next;

    RECT_GetOrigin(rect, &position.x, &position.y);
    RECT_GetSize(rect, &size.x, &size.y);
    while (DRAW_GetTextLine(font, text, size.x, start, &length, &next)) {
        if (!DRAW_PrintText(surface, position.x, position.y, font, color, text + start, length))
            return 0;
        position.y += font->largestSize.y + font->spacing.y;
        start = next;
    }
    return 1;
}

int DRAW_PrintWrappedAligned(Surface *surface, Rect *rect, Font *font, int color, char *text, int align)
{
    Point origin, size;
    int start = 0;
    int length, next;

    RECT_GetOrigin(rect, &origin.x, &origin.y);
    RECT_GetSize(rect, &size.x, &size.y);
    size.y = font->largestSize.y + font->spacing.y;
    while (DRAW_GetTextLine(font, text, size.x, start, &length, &next)) {
        Rect line;
        Point position, textSize;

        DRAW_GetTextExtent(font, text + start, length, &textSize.x, &textSize.y);
        RECT_Make(&line, origin.x, origin.y, size.x, size.y);
        RECT_Align(&position.x, &position.y, textSize.x, size.y, &line, align);
        if (!DRAW_PrintText(surface, position.x, position.y, font, color, text + start, length))
            return 0;
        origin.y += size.y;
        start = next;
    }
    return 1;
}
