#include "launcher/canvas.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include "platform/fontdata.h"

#define ASCENT 1.07f

static FT_Library library;
static FT_Face faces[CANVAS_FONTS];
static SDL_Surface *surface;
static float scale;
static float left;
static float top;

int CANVAS_Open(void)
{
    if (FT_Init_FreeType(&library))
        return 0;
    return !FT_New_Memory_Face(library, FONTDATA_regular, FONTDATA_regularSize, 0, &faces[CANVAS_REGULAR])
        && !FT_New_Memory_Face(library, FONTDATA_bold, FONTDATA_boldSize, 0, &faces[CANVAS_BOLD]);
}

void CANVAS_Close(void)
{
    FT_Done_FreeType(library);
    SDL_DestroySurface(surface);
    surface = NULL;
}

int CANVAS_Begin(SDL_Renderer *renderer, SDL_Color color)
{
    int width, height;

    if (!SDL_GetRenderOutputSize(renderer, &width, &height))
        return 0;
    if (!surface || surface->w != width || surface->h != height) {
        SDL_DestroySurface(surface);
        surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_XRGB8888);
    }
    if (!surface)
        return 0;
    scale = SDL_min((float)width / CANVAS_WIDTH, (float)height / CANVAS_HEIGHT);
    left = (width - CANVAS_WIDTH * scale) / 2;
    top = (height - CANVAS_HEIGHT * scale) / 2;
    return SDL_FillSurfaceRect(surface, NULL, SDL_MapSurfaceRGB(surface, color.r, color.g, color.b));
}

void CANVAS_End(SDL_Renderer *renderer)
{
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);

    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
    SDL_DestroyTexture(texture);
}

void CANVAS_Fill(float x, float y, float width, float height, SDL_Color color)
{
    SDL_Rect rect;

    rect.x = (int)SDL_roundf(left + x * scale);
    rect.y = (int)SDL_roundf(top + y * scale);
    rect.w = (int)SDL_roundf(left + (x + width) * scale) - rect.x;
    rect.h = (int)SDL_roundf(top + (y + height) * scale) - rect.y;
    SDL_FillSurfaceRect(surface, &rect, SDL_MapSurfaceRGB(surface, color.r, color.g, color.b));
}

void CANVAS_Frame(float x, float y, float width, float height, float thickness, SDL_Color color)
{
    CANVAS_Fill(x, y, width, thickness, color);
    CANVAS_Fill(x, y + height - thickness, width, thickness, color);
    CANVAS_Fill(x, y, thickness, height, color);
    CANVAS_Fill(x + width - thickness, y, thickness, height, color);
}

static float canvas_Measure(const char *text, size_t length, CanvasFont font, float size)
{
    FT_Face face = faces[font];
    float width = 0;

    while (length) {
        Uint32 letter = SDL_StepUTF8(&text, &length);

        if (!FT_Load_Char(face, letter, FT_LOAD_NO_SCALE))
            width += (float)face->glyph->advance.x / face->units_per_EM * size;
    }
    return width;
}

static void canvas_Blend(const FT_Bitmap *bitmap, int x, int y, SDL_Color color)
{
    int row, column;

    for (row = SDL_max(0, -y); row < (int)bitmap->rows && y + row < surface->h; row++) {
        Uint8 *pixel = (Uint8 *)surface->pixels + (y + row) * surface->pitch;

        for (column = SDL_max(0, -x); column < (int)bitmap->width && x + column < surface->w; column++) {
            Uint32 *target = (Uint32 *)pixel + x + column;
            int alpha = bitmap->buffer[row * bitmap->pitch + column];
            int red = *target >> 16 & 0xff, green = *target >> 8 & 0xff, blue = *target & 0xff;

            red += (color.r - red) * alpha / 255;
            green += (color.g - green) * alpha / 255;
            blue += (color.b - blue) * alpha / 255;
            *target = (Uint32)(red << 16 | green << 8 | blue);
        }
    }
}

static void canvas_WritePart(const char *text, size_t length, float x, float y, CanvasFont font, float size,
    SDL_Color color)
{
    FT_Face face = faces[font];
    float position = left + x * scale;
    int baseline = (int)SDL_roundf(top + (y + size * ASCENT) * scale);

    if (FT_Set_Char_Size(face, 0, (FT_F26Dot6)(size * scale * 64), 72, 72))
        return;
    while (length) {
        Uint32 letter = SDL_StepUTF8(&text, &length);

        if (FT_Load_Char(face, letter, FT_LOAD_RENDER | FT_LOAD_NO_HINTING))
            continue;
        canvas_Blend(&face->glyph->bitmap, (int)SDL_roundf(position) + face->glyph->bitmap_left,
            baseline - face->glyph->bitmap_top, color);
        position += face->glyph->linearHoriAdvance / 65536.0f;
    }
}

float CANVAS_GetTextWidth(const char *text, CanvasFont font, float size)
{
    return canvas_Measure(text, SDL_strlen(text), font, size);
}

void CANVAS_Write(const char *text, float x, float y, CanvasFont font, float size, SDL_Color color)
{
    canvas_WritePart(text, SDL_strlen(text), x, y, font, size, color);
}

/* The number of bytes that fit on a line. A word that is too long for one is cut where the line ends. */
static size_t canvas_FindBreak(const char *text, float width, CanvasFont font, float size)
{
    size_t end = 0;
    size_t length = 0;

    while (text[length] && text[length] != '\n') {
        size_t rest = SDL_strlen(text + length);
        const char *next = text + length;

        SDL_StepUTF8(&next, &rest);
        if (canvas_Measure(text, next - text, font, size) > width)
            return end ? end : SDL_max(length, 1);
        if (text[length] == ' ')
            end = length;
        length = next - text;
    }
    return length;
}

float CANVAS_WriteLines(const char *text, float x, float y, float width, CanvasFont font, float size, SDL_Color color)
{
    while (*text) {
        size_t length = canvas_FindBreak(text, width, font, size);

        canvas_WritePart(text, length, x, y, font, size, color);
        text += length;
        if (*text == ' ' || *text == '\n')
            text++;
        y += size * CANVAS_LINE_HEIGHT;
    }
    return y;
}

SDL_FPoint CANVAS_GetPosition(SDL_Renderer *renderer, float x, float y)
{
    SDL_FPoint point = {-1, -1};

    if (scale > 0 && SDL_RenderCoordinatesFromWindow(renderer, x, y, &point.x, &point.y)) {
        point.x = (point.x - left) / scale;
        point.y = (point.y - top) / scale;
    }
    return point;
}
