#include "racing/bitmap.h"

#include <stdlib.h>

#include "engine/debug.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/windraw.h"

#define BLEND_ALPHA 180
#define GREEN_MASK_565 0x07e0
#define HALF_MASK_565 0x7bef
#define HALF_MASK_555 0x3def

static void bitmap_ShadeColumn(char *pixel, int pitch, int width);
static void bitmap_ShadePixel(unsigned short *pixel);
static void bitmap_ShadeRow(char *pixel, int bytesPerPixel, int width);

static int halfMask = HALF_MASK_565;

Sprite *BITMAP_LoadSprite(char *path)
{
    Sprite *sprite;
    SurfaceDesc desc;

    sprite = malloc(sizeof(Sprite));
    if (!sprite) {
        DEBUG_Warning("BITMAP_LoadSprite(%s):\n\nUnable to allocate sprite memory!", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    sprite->surface = DRAW_LoadBitmap(path, MEMORY_SYSTEM);
    if (!sprite->surface) {
        DEBUG_Warning("BITMAP_LoadSprite(%s):\n\nFailed to load sprite bitmap!", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    WINDRAW_SetColorKey(sprite->surface, WINDRAW_GetPixel(sprite->surface, 0, 0));
    DRAW_GetSurfaceDesc(sprite->surface, &desc);
    sprite->width = desc.width;
    sprite->height = desc.height;
    sprite->pitch = desc.pitch / 2;
    return sprite;
}

void BITMAP_FreeSprite(Sprite *sprite)
{
    if (sprite) {
        WINDRAW_DestroySurface(sprite->surface);
        free(sprite);
    }
}

void BITMAP_DrawSprite(Surface *dest, int x, int y, Sprite *sprite, Rect *source, ClipRect *clip, int blend)
{
    Rect bounds;
    Rect target;
    Point size;
    int sourceX;
    int sourceY;

    RECT_Set(&bounds, clip->left, clip->top, clip->right, clip->bottom);
    RECT_GetSize(source, &size.x, &size.y);
    RECT_Make(&target, x, y, size.x, size.y);
    if (RECT_Intersect(&target, &target, &bounds)) {
        RECT_GetSize(&target, &size.x, &size.y);
        sourceX = source->left - x + target.left;
        sourceY = source->top - y + target.top;
        if (blend) {
            SurfaceDesc destDesc;
            SurfaceDesc spriteDesc;

            DRAW_LockSurface(dest, &destDesc);
            DRAW_LockSurface(sprite->surface, &spriteDesc);
            destDesc.pixels = (char *)destDesc.pixels + target.top * destDesc.pitch + target.left * 2;
            spriteDesc.pixels = (char *)spriteDesc.pixels + sourceY * spriteDesc.pitch + sourceX * 2;
            if (destDesc.greenMask == GREEN_MASK_565)
                DRAW_BlendBits565(destDesc.pixels, destDesc.pitch, size.x, size.y, spriteDesc.pixels, spriteDesc.pitch,
                    BLEND_ALPHA, destDesc.greenMask);
            else
                DRAW_BlendBits555(destDesc.pixels, destDesc.pitch, size.x, size.y, spriteDesc.pixels, spriteDesc.pitch,
                    BLEND_ALPHA, destDesc.greenMask);
            WINDRAW_UnlockSurface(dest);
            WINDRAW_UnlockSurface(sprite->surface);
        } else {
            DRAW_BltRect(dest, sprite->surface, sourceX, sourceY, target.left, target.top, size.x, size.y, 1);
        }
    }
}

void BITMAP_DrawWholeSprite(Surface *dest, int x, int y, Sprite *sprite, ClipRect *clip, int blend)
{
    Rect source;

    RECT_Make(&source, 0, 0, sprite->width, sprite->height);
    BITMAP_DrawSprite(dest, x, y, sprite, &source, clip, blend);
}

void BITMAP_InitShading(Surface *surface)
{
    SurfaceDesc desc;

    DRAW_GetSurfaceDesc(surface, &desc);
    halfMask = desc.greenMask == GREEN_MASK_565 ? HALF_MASK_565 : HALF_MASK_555;
}

void BITMAP_ShadeLine(void *pixels, int x1, int y1, int x2, int y2, int width, int bytesPerPixel, int pitch)
{
    char *pixel;
    int error;
    int dx;
    int dy;
    int stepX;
    int stepY;
    int i;

    pixel = (char *)pixels + y1 * pitch + x1 * bytesPerPixel;
    error = 0;
    dx = x2 - x1;
    dy = y2 - y1;
    if (dx >= 0) {
        stepX = bytesPerPixel;
    } else {
        stepX = -bytesPerPixel;
        dx = -dx;
    }
    if (dy >= 0) {
        stepY = pitch;
    } else {
        stepY = -pitch;
        dy = -dy;
    }
    if (dx > dy) {
        for (i = 0; i < dx; i++) {
            bitmap_ShadeColumn(pixel, pitch, width);
            error += dy;
            if (error > dy) {
                error -= dx;
                pixel += stepY;
            }
            pixel += stepX;
        }
    } else {
        for (i = 0; i < dy; i++) {
            bitmap_ShadeRow(pixel, bytesPerPixel, width);
            error += dx;
            if (error > 0) {
                error -= dy;
                pixel += stepX;
            }
            pixel += stepY;
        }
    }
}

static void bitmap_ShadeColumn(char *pixel, int pitch, int width)
{
    int i;

    pixel += -(width / 2) * pitch;
    for (i = 0; i < width; i++) {
        bitmap_ShadePixel((unsigned short *)pixel);
        pixel += pitch;
    }
}

static void bitmap_ShadePixel(unsigned short *pixel)
{
    unsigned int color = *pixel;

    *pixel = ((halfMask >> 1) & (color >> 2) & halfMask) + (halfMask & (color >> 1));
}

static void bitmap_ShadeRow(char *pixel, int bytesPerPixel, int width)
{
    int i;

    pixel += -(width / 2) * bytesPerPixel;
    for (i = 0; i < width; i++) {
        bitmap_ShadePixel((unsigned short *)pixel);
        pixel += bytesPerPixel;
    }
}
