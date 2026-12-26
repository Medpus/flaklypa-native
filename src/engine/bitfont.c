#include "engine/bitfont.h"

#include <stdio.h>
#include <string.h>

#include "engine/macros.h"
#include "engine/path.h"
#include "engine/windraw.h"

static int bitfont_FindGlyphs(Surface *surface, Rect *glyphs);

int BITFONT_Load(Font *font, char *name)
{
    char path[260];

    memset(font, 0, sizeof(*font));
    sprintf(path, "%s/common/fonts/%s.bmp", PATH_resources, name);
    font->surface = DRAW_LoadBitmap(path, MEMORY_SYSTEM);
    if (!font->surface)
        return 0;
    font->glyphCount = bitfont_FindGlyphs(font->surface, font->glyphs);
    if (font->glyphCount <= 0)
        return 0;
    font->colorKey = WINDRAW_GetPixel(font->surface, font->glyphs[0].left, font->glyphs[0].top);
    WINDRAW_SetColorKey(font->surface, font->colorKey);
    RECT_GetLargestSize(font->glyphs, font->glyphCount, &font->largestSize.x, &font->largestSize.y);
    RECT_GetAverageSize(font->glyphs, font->glyphCount, &font->averageSize.x, &font->averageSize.y);
    POINT_Set(&font->tabSize, font->averageSize.x * 8, font->largestSize.y);
    return 1;
}

static int bitfont_FindGlyphs(Surface *surface, Rect *glyphs)
{
    SurfaceDesc desc;
    char background[4];
    char *pixel;
    int count = 0;
    int inside = 0;
    int x, bytes;

    if (!DRAW_LockSurface(surface, &desc))
        return -1;
    pixel = desc.pixels;
    bytes = (desc.depth + 7) / 8;
    memcpy(background, pixel, bytes);
    for (x = 0; x < desc.width; x++) {
        int empty = memcmp(pixel, background, bytes) == 0;
        if (!empty && !inside) {
            glyphs[count].left = x;
            glyphs[count].top = 0;
            glyphs[count].bottom = desc.height;
            inside = 1;
        } else if (empty && inside) {
            glyphs[count].right = x;
            count++;
            inside = 0;
            if (count >= FONT_GLYPHS)
                break;
        }
        pixel += bytes;
    }
    WINDRAW_UnlockSurface(surface);
    return count;
}

void BITFONT_Unload(Font *font)
{
    if (font->surface)
        WINDRAW_DestroySurface(font->surface);
    font->surface = NULL;
}

int BITFONT_GetTextSize(Font *font, char *text, int length, int *width, int *height)
{
    Point total;
    int i;

    POINT_Set(&total, 0, 0);
    for (i = 0; i < length && text[i]; i++) {
        if (font->glyphCount > (unsigned char)text[i]) {
            Point size;

            RECT_GetSize(&font->glyphs[(unsigned char)text[i]], &size.x, &size.y);
            total.x += font->spacing.x + size.x;
            total.y = MAX(total.y, font->spacing.y + size.y);
        }
    }
    total.x -= font->spacing.x;
    total.y -= font->spacing.y;
    if (width)
        *width = total.x;
    if (height)
        *height = total.y;
    return 1;
}

int BITFONT_Print(Surface *surface, int x, int y, Font *font, char *text, int length)
{
    SurfaceDesc desc;
    Rect screen;
    int i;

    DRAW_GetSurfaceDesc(surface, &desc);
    RECT_Make(&screen, 0, 0, desc.width, desc.height);
    for (i = 0; i < length && text[i]; i++) {
        if (font->glyphCount > (unsigned char)text[i]) {
            Rect *glyph = &font->glyphs[(unsigned char)text[i]];
            Point size;
            Rect dest;

            RECT_GetSize(glyph, &size.x, &size.y);
            RECT_Make(&dest, x, y, size.x, size.y);
            if (RECT_Intersect(&dest, &screen, &dest)) {
                int sourceX = glyph->left - x + dest.left;
                int sourceY = glyph->top - y + dest.top;
                Point visible;

                RECT_GetSize(&dest, &visible.x, &visible.y);
                if (!DRAW_BltRect(surface, font->surface, sourceX, sourceY, dest.left, dest.top, visible.x, visible.y,
                        1))
                    return 0;
            }
            x += font->spacing.x + size.x;
        }
    }
    return 1;
}
