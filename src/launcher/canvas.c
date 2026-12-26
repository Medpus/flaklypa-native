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

static void canvas_Pixel(Uint32 *pixel, SDL_Color color, int alpha)
{
    int red = *pixel >> 16 & 0xff, green = *pixel >> 8 & 0xff, blue = *pixel & 0xff;

    red += (color.r - red) * alpha / 255;
    green += (color.g - green) * alpha / 255;
    blue += (color.b - blue) * alpha / 255;
    *pixel = (Uint32)(red << 16 | green << 8 | blue);
}

static void canvas_Edge(int x, int y, float coverage, SDL_Color color)
{
    Uint8 *row;

    if (coverage <= 0 || x < 0 || x >= surface->w || y < 0 || y >= surface->h)
        return;
    row = (Uint8 *)surface->pixels + y * surface->pitch;
    canvas_Pixel((Uint32 *)row + x, color, (int)(SDL_min(coverage, 1.0f) * 255));
}

void CANVAS_Box(float x, float y, float width, float height, float radius, SDL_Color color)
{
    int x1 = (int)SDL_roundf(left + x * scale);
    int y1 = (int)SDL_roundf(top + y * scale);
    int x2 = (int)SDL_roundf(left + (x + width) * scale);
    int y2 = (int)SDL_roundf(top + (y + height) * scale);
    int r = SDL_min((int)SDL_roundf(radius * scale), SDL_min(x2 - x1, y2 - y1) / 2);
    Uint32 fill = SDL_MapSurfaceRGB(surface, color.r, color.g, color.b);
    SDL_Rect rect = {x1, y1 + r, x2 - x1, y2 - y1 - 2 * r};
    int i, j;

    SDL_FillSurfaceRect(surface, &rect, fill);
    rect.h = 1;
    for (i = 0; i < r; i++) {
        float dy = r - i - 0.5f;
        float inset = r - SDL_sqrtf(r * r - dy * dy);
        int skip = (int)SDL_ceilf(inset);

        rect.x = x1 + skip;
        rect.w = x2 - x1 - 2 * skip;
        for (j = 0; j < 2; j++) {
            rect.y = j ? y2 - 1 - i : y1 + i;
            SDL_FillSurfaceRect(surface, &rect, fill);
            canvas_Edge(rect.x - 1, rect.y, skip - inset, color);
            canvas_Edge(rect.x + rect.w, rect.y, skip - inset, color);
        }
    }
}

/* The distance to the segment also gives the two caps their round edges. */
void CANVAS_Line(float x, float y, float endX, float endY, float thickness, SDL_Color color)
{
    float dx = (endX - x) * scale, dy = (endY - y) * scale;
    float length = dx * dx + dy * dy;
    float edge = (thickness * scale + 1) / 2;
    int i, j;

    x = left + x * scale - 0.5f;
    y = top + y * scale - 0.5f;
    for (j = (int)(y + SDL_min(0, dy) - edge); j <= y + SDL_max(0, dy) + edge; j++) {
        for (i = (int)(x + SDL_min(0, dx) - edge); i <= x + SDL_max(0, dx) + edge; i++) {
            float t = length ? SDL_clamp(((i - x) * dx + (j - y) * dy) / length, 0, 1) : 0;
            float u = i - x - t * dx, v = j - y - t * dy;

            canvas_Edge(i, j, edge - SDL_sqrtf(u * u + v * v), color);
        }
    }
}

/* The reflection changes colour with the angle around the disc. */
void CANVAS_DrawDisc(float x, float y)
{
    static const SDL_Color shades[] = {{135, 153, 174, 255}, {214, 226, 238, 255}, {244, 248, 249, 255},
        {148, 181, 201, 255}, {137, 202, 191, 255}, {166, 186, 222, 255}, {242, 229, 240, 255}, {251, 239, 199, 255},
        {200, 214, 222, 255}, {157, 174, 190, 255}, {198, 215, 219, 255}, {255, 255, 255, 255}, {186, 201, 216, 255}};
    static const SDL_Color rim = {130, 147, 163, 255};
    static const SDL_Color light = {237, 242, 246, 255};
    static const SDL_Color white = {255, 255, 255, 255};
    float cx = left + x * scale - 0.5f, cy = top + y * scale - 0.5f;
    const int count = SDL_arraysize(shades);
    float radius = 19 * scale;
    int i, j;

    CANVAS_Box(x - 21, y - 21, 42, 42, 21, rim);
    CANVAS_Box(x - 20, y - 20, 40, 40, 20, light);
    for (j = (int)(cy - radius); j <= cy + radius; j++) {
        for (i = (int)(cx - radius); i <= cx + radius; i++) {
            float dx = i - cx, dy = j - cy;
            float angle = SDL_atan2f(dy, dx) * count / (2 * SDL_PI_F);
            int index = (int)SDL_floorf(angle);
            const SDL_Color *a = &shades[(index + count) % count];
            const SDL_Color *b = &shades[(index + count + 1) % count];
            SDL_Color color;

            angle -= index;
            color.r = (Uint8)(a->r + (b->r - a->r) * angle);
            color.g = (Uint8)(a->g + (b->g - a->g) * angle);
            color.b = (Uint8)(a->b + (b->b - a->b) * angle);
            color.a = 255;
            canvas_Edge(i, j, radius + 0.5f - SDL_sqrtf(dx * dx + dy * dy), color);
        }
    }
    CANVAS_Box(x - 8, y - 8, 16, 16, 8, rim);
    CANVAS_Box(x - 7, y - 7, 14, 14, 7, light);
    CANVAS_Box(x - 4, y - 4, 8, 8, 4, rim);
    CANVAS_Box(x - 3, y - 3, 6, 6, 3, white);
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
            canvas_Pixel(target, color, bitmap->buffer[row * bitmap->pitch + column]);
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
