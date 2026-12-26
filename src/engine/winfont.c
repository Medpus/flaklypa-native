#include "engine/winfont.h"

#include <math.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/platform.h"
#include "engine/windraw.h"

#define POINTS_PER_INCH 72.0f

static void winfont_FillLogFont(HDC dc, char *name, float size, int style, LOGFONT *logFont);
static void winfont_PointsToPixels(HDC dc, float x, float y, POINT *pixels);
static int winfont_GetGlyphSizes(HFONT handle, Rect *glyphs, int count);
static int winfont_GetTextSize(HFONT handle, char *text, int length, int *width, int *height);

int WINFONT_Create(Font *font, char *name, int size, int style)
{
    Surface *surface = WINDRAW_GetBackBuffer();
    LOGFONT logFont;
    HDC dc;
    HRESULT result;

    result = IDirectDrawSurface2_GetDC(surface, &dc);
    if (result < 0) {
        DEBUG_Warning("WINFONT_Create: GetDC() failed");
        return result;
    }
    winfont_FillLogFont(dc, name, (float)size, style, &logFont);
    result = IDirectDrawSurface2_ReleaseDC(surface, dc);
    if (result < 0) {
        DEBUG_Warning("WINFONT_Create: ReleaseDC() failed");
        return result;
    }
    memset(font, 0, sizeof(*font));
    font->handle = CreateFontIndirect(&logFont);
    font->glyphCount = FONT_GLYPHS;
    winfont_GetGlyphSizes(font->handle, font->glyphs, FONT_GLYPHS);
    RECT_GetLargestSize(font->glyphs, font->glyphCount, &font->largestSize.x, &font->largestSize.y);
    RECT_GetAverageSize(font->glyphs, font->glyphCount, &font->averageSize.x, &font->averageSize.y);
    POINT_Set(&font->spacing, 0, 0);
    POINT_Set(&font->tabSize, font->averageSize.x * 8, font->largestSize.y);
    return result;
}

static void winfont_FillLogFont(HDC dc, char *name, float size, int style, LOGFONT *logFont)
{
    POINT pixels;

    winfont_PointsToPixels(dc, 0.0f, size, &pixels);
    memset(logFont, 0, sizeof(*logFont));
    logFont->lfHeight = -pixels.y;
    logFont->lfWeight = style & FONTSTYLE_BOLD ? FW_BOLD : FW_DONTCARE;
    logFont->lfItalic = (style & FONTSTYLE_ITALIC) != 0;
    logFont->lfUnderline = (style & FONTSTYLE_UNDERLINE) != 0;
    logFont->lfStrikeOut = (style & FONTSTYLE_STRIKEOUT) != 0;
    strcpy(logFont->lfFaceName, name);
}

static void winfont_PointsToPixels(HDC dc, float x, float y, POINT *pixels)
{
    float dpiX, dpiY;

    SaveDC(dc);
    SetGraphicsMode(dc, GM_ADVANCED);
    ModifyWorldTransform(dc, NULL, MWT_IDENTITY);
    SetViewportOrgEx(dc, 0, 0, NULL);
    SetWindowOrgEx(dc, 0, 0, NULL);
    dpiX = (float)GetDeviceCaps(dc, LOGPIXELSX);
    dpiY = (float)GetDeviceCaps(dc, LOGPIXELSY);
    pixels->x = (int)(fabs(x * dpiX / POINTS_PER_INCH) + 0.5);
    pixels->y = (int)(fabs(y * dpiY / POINTS_PER_INCH) + 0.5);
    DPtoLP(dc, pixels, 1);
    RestoreDC(dc, -1);
}

static int winfont_GetGlyphSizes(HFONT handle, Rect *glyphs, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        char c = i;
        Point size;

        winfont_GetTextSize(handle, &c, 1, &size.x, &size.y);
        RECT_Make(&glyphs[i], 0, 0, size.x, size.y);
    }
    return count;
}

static int winfont_GetTextSize(HFONT handle, char *text, int length, int *width, int *height)
{
    Surface *surface = WINDRAW_GetBackBuffer();
    HDC dc;
    SIZE size;
    HRESULT result;

    result = IDirectDrawSurface2_GetDC(surface, &dc);
    if (result < 0) {
        DEBUG_Warning("DRAW_GetTextExtent: DRAW_GetDC failed");
        return result;
    }
    SelectObject(dc, handle);
    if (!GetTextExtentPoint32(dc, text, length, &size)) {
        DEBUG_Warning("DRAW_GetTextExtent: GetTextExtent32 failed");
        return -1;
    }
    if (width)
        *width = size.cx;
    if (height)
        *height = size.cy;
    result = IDirectDrawSurface2_ReleaseDC(surface, dc);
    if (result < 0)
        DEBUG_Warning("DRAW_GetTextExtent: DRAW_ReleaseDC failed");
    return result;
}

void WINFONT_Destroy(Font *font)
{
    if (font->handle) {
        DeleteObject(font->handle);
        font->handle = NULL;
    }
}

int WINFONT_GetTextSize(Font *font, char *text, int length, int *width, int *height)
{
    return winfont_GetTextSize(font->handle, text, length, width, height);
}

int WINFONT_Print(Surface *surface, int x, int y, Font *font, int color, char *text, int length)
{
    HDC dc;
    HRESULT result;

    result = IDirectDrawSurface2_GetDC(surface, &dc);
    if (result < 0) {
        DEBUG_Warning("WINFONT_Print: GetDC() failed");
        return result;
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    SelectObject(dc, font->handle);
    if (!TextOut(dc, x, y, text, length))
        DEBUG_Warning("WINFONT_Print: TextOut() failed");
    result = IDirectDrawSurface2_ReleaseDC(surface, dc);
    if (result < 0)
        DEBUG_Warning("WINFONT_Print: ReleaseDC() failed");
    return result;
}
