/* Text the way Windows draws it, with the TrueType fonts installed on the machine. */
#include "platform/fonts.h"

#include <SDL3/SDL.h>
#include <ft2build.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include FT_FREETYPE_H
#include FT_ADVANCES_H
#include FT_FONT_FORMATS_H
#include FT_GASP_H
#include FT_OUTLINE_H
#include FT_SFNT_NAMES_H
#include FT_TRUETYPE_IDS_H
#include FT_TRUETYPE_TABLES_H

#include "platform/fontdata.h"
#include "platform/gdi.h"
#include "platform/text.h"

#define PATH_SIZE 4096
#define NAME_SIZE 256
#define MAX_DEPTH 8
#define MAX_PIXEL_SIZE 2048
#define DEFAULT_PIXEL_SIZE 16
#define ENUM_PIXEL_SIZE 32
#define OPEN_FACES 16
#define BOLD_WEIGHT_LIMIT 550
/* One pixel to the right for every four up. */
#define SLANT 0x4000
#define NORMAL_WIDTH_CLASS 5
#define NONANTIALIASED 3
/* Bold letters are made this part of the letter size thicker. */
#define BOLD_PART 24
#define SHADES 16
#define GAMMA 2.3
#define SELECTION_ITALIC 0x01
#define SELECTION_BOLD 0x20
#define PANOSE_SERIFS 1
#define FIRST_SERIF 2
#define LAST_SERIF 10

enum {
    STYLE_REGULAR,
    STYLE_BOLD,
    STYLE_ITALIC,
    STYLE_BOLD_ITALIC,
    STYLE_COUNT
};

typedef struct {
    char *path;
    /* Or in memory, for the font that comes with the program. */
    const unsigned char *data;
    unsigned int dataSize;
    int index;
    /* Lower is a better regular or bold. */
    int score;
    int unitsPerEm;
    int ascent;
    int descent;
    int averageWidth;
    int maxAdvance;
    int weight;
    BYTE pitchAndFamily;
} FontFile;

typedef struct {
    char name[LF_FACESIZE];
    FontFile files[STYLE_COUNT];
} Family;

typedef struct {
    const FontFile *file;
    FT_Face face;
    unsigned int used;
} OpenFace;

/* A font at the size a context gives it. */
typedef struct {
    FT_Face face;
    const FontFile *file;
    int size;
    int ascent;
    int descent;
    int isEmbolded;
    int isSlanted;
    int isSmooth;
} SizedFont;

typedef struct {
    int depth;
} Walk;

/* The game shows only the first 128 families, so the ones people know come first. */
static const char *const favorites[] = {"Arial", "Comic Sans MS", "Courier New", "Georgia", "Impact", "Times New Roman",
    "Trebuchet MS", "Verdana", "Arial Black", "Tahoma", "Calibri", "Cambria", "Helvetica", "Liberation Sans",
    "Liberation Serif", "Liberation Mono", "DejaVu Sans", "DejaVu Serif", "DejaVu Sans Mono", "Carlito", "Caladea",
    "Noto Sans"};

/* What to use for a font that is not installed. */
static const struct {
    const char *wanted;
    const char *used;
} substitutes[] = {{"Arial", "Liberation Sans"}, {"Helvetica", "Arial"}, {"MS Sans Serif", "Arial"},
    {"Times New Roman", "Liberation Serif"}, {"Courier New", "Liberation Mono"}};
static const char *const fallbacks[] = {"Arial", "Liberation Sans", "DejaVu Sans", "Noto Sans"};

/* Every font must have these, in Windows-1252. */
static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz\xc6\xd8\xc5\xe6\xf8\xe5";

static FT_Library library;
static Family *families;
static int familyCount;
static int familyCapacity;
static int isScanned;
static int smoothing = 1;
static OpenFace openFaces[OPEN_FACES];
static unsigned int useCount;

static unsigned long fonts_Read(FT_Stream stream, unsigned long offset, unsigned char *buffer, unsigned long count)
{
    SDL_IOStream *file = stream->descriptor.pointer;

    if (SDL_SeekIO(file, offset, SDL_IO_SEEK_SET) < 0)
        return count ? 0 : 1;
    return count ? (unsigned long)SDL_ReadIO(file, buffer, count) : 0;
}

static void fonts_CloseStream(FT_Stream stream)
{
    SDL_CloseIO(stream->descriptor.pointer);
    free(stream);
}

/* FreeType opens files by itself only with paths in the local code page, so SDL reads them. */
static FT_Face fonts_OpenFile(const char *path, int index)
{
    FT_Open_Args arguments;
    FT_Stream stream = calloc(1, sizeof(*stream));
    SDL_IOStream *file = stream ? SDL_IOFromFile(path, "rb") : NULL;
    Sint64 size = file ? SDL_GetIOSize(file) : -1;
    FT_Face face;

    if (size <= 0) {
        if (file)
            SDL_CloseIO(file);
        free(stream);
        return NULL;
    }
    stream->size = (unsigned long)size;
    stream->descriptor.pointer = file;
    stream->read = fonts_Read;
    stream->close = fonts_CloseStream;
    memset(&arguments, 0, sizeof(arguments));
    arguments.flags = FT_OPEN_STREAM;
    arguments.stream = stream;
    /* The stream is closed on failure too. */
    return FT_Open_Face(library, &arguments, index, &face) ? NULL : face;
}

/* The family name Windows shows: the one without the newer, wider grouping. */
static void fonts_GetFamilyName(FT_Face face, char *result, size_t size)
{
    FT_UInt count = FT_Get_Sfnt_Name_Count(face);
    FT_UInt i;
    int best = 0;

    result[0] = '\0';
    for (i = 0; i < count; i++) {
        FT_SfntName entry;
        char name[NAME_SIZE];
        char *converted;
        int rank;

        if (FT_Get_Sfnt_Name(face, i, &entry) || entry.name_id != TT_NAME_ID_FONT_FAMILY
            || entry.platform_id != TT_PLATFORM_MICROSOFT
            || (entry.encoding_id != TT_MS_ID_UNICODE_CS && entry.encoding_id != TT_MS_ID_SYMBOL_CS))
            continue;
        rank = entry.language_id == TT_MS_LANGID_ENGLISH_UNITED_STATES ? 2 : 1;
        if (rank <= best)
            continue;
        converted = SDL_iconv_string("UTF-8", "UTF-16BE", (const char *)entry.string, entry.string_len);
        if (!converted)
            continue;
        SDL_strlcpy(name, converted, sizeof(name));
        SDL_free(converted);
        TEXT_FromUtf8(name, result, size);
        best = rank;
    }
    if (!best && face->family_name)
        TEXT_FromUtf8(face->family_name, result, size);
}

static int fonts_HasLetters(FT_Face face)
{
    const char *letter;

    for (letter = letters; *letter; letter++) {
        if (!FT_Get_Char_Index(face, TEXT_ToUnicode((uint8_t)*letter)))
            return 0;
    }
    return 1;
}

static Family *fonts_FindFamily(const char *name)
{
    int i;

    for (i = 0; i < familyCount; i++) {
        if (!SDL_strcasecmp(families[i].name, name))
            return &families[i];
    }
    return NULL;
}

static Family *fonts_AddFamily(const char *name)
{
    Family *family = fonts_FindFamily(name);

    if (family)
        return family;
    if (familyCount == familyCapacity) {
        int capacity = familyCapacity ? familyCapacity * 2 : 64;
        Family *grown = realloc(families, capacity * sizeof(*grown));

        if (!grown)
            return NULL;
        families = grown;
        familyCapacity = capacity;
    }
    family = &families[familyCount++];
    memset(family, 0, sizeof(*family));
    SDL_strlcpy(family->name, name, sizeof(family->name));
    return family;
}

static BYTE fonts_GetPitchAndFamily(FT_Face face, const TT_OS2 *os2)
{
    if (FT_IS_FIXED_WIDTH(face))
        return 0x31;
    if (os2->panose[PANOSE_SERIFS] >= FIRST_SERIF && os2->panose[PANOSE_SERIFS] <= LAST_SERIF)
        return 0x12;
    return 0x22;
}

static int fonts_IsPresent(const FontFile *file)
{
    return file->path || file->data;
}

static FT_Face fonts_Open(const FontFile *file)
{
    FT_Face face;

    if (!file->data)
        return fonts_OpenFile(file->path, file->index);
    return FT_New_Memory_Face(library, file->data, file->dataSize, 0, &face) ? NULL : face;
}

/* The path is NULL for the font in memory. */
static void fonts_AddFace(FT_Face face, const char *path, int index, const unsigned char *data, unsigned int dataSize)
{
    const char *format = FT_Get_Font_Format(face);
    const TT_OS2 *os2 = FT_Get_Sfnt_Table(face, FT_SFNT_OS2);
    const TT_HoriHeader *horizontal = FT_Get_Sfnt_Table(face, FT_SFNT_HHEA);
    char name[NAME_SIZE];
    Family *family;
    FontFile *file;
    FontFile found;
    int isBold, isItalic, score, target;

    if (!FT_IS_SCALABLE(face) || !format || strcmp(format, "TrueType") || !os2 || !horizontal || !face->units_per_EM
        || FT_Select_Charmap(face, FT_ENCODING_UNICODE) || !fonts_HasLetters(face))
        return;
    fonts_GetFamilyName(face, name, sizeof(name));
    /* Hidden fonts start with a dot, and names in other scripts cannot be written in Windows-1252. */
    if (!name[0] || name[0] == '.' || name[0] == '@' || strchr(name, '?'))
        return;
    /* A LOGFONT has room for no more, so names that start the same are one family. */
    name[LF_FACESIZE - 1] = '\0';
    family = fonts_AddFamily(name);
    if (!family)
        return;
    isBold = (os2->fsSelection & SELECTION_BOLD) || (face->style_flags & FT_STYLE_FLAG_BOLD);
    isItalic = (os2->fsSelection & SELECTION_ITALIC) || (face->style_flags & FT_STYLE_FLAG_ITALIC);
    target = isBold ? FW_BOLD : FW_NORMAL;
    score = abs((int)os2->usWeightClass - target) + 100 * abs((int)os2->usWidthClass - NORMAL_WIDTH_CLASS);
    file = &family->files[(isBold ? STYLE_BOLD : 0) + (isItalic ? STYLE_ITALIC : 0)];
    /* The order the directories are read in must not matter. */
    if (fonts_IsPresent(file)
        && (!path || score > file->score || (score == file->score && strcmp(path, file->path) >= 0)))
        return;
    memset(&found, 0, sizeof(found));
    found.path = path ? SDL_strdup(path) : NULL;
    found.data = data;
    found.dataSize = dataSize;
    if (path && !found.path)
        return;
    found.index = index;
    found.score = score;
    found.unitsPerEm = face->units_per_EM;
    found.ascent = os2->usWinAscent;
    found.descent = os2->usWinDescent;
    if (!found.ascent && !found.descent) {
        found.ascent = horizontal->Ascender;
        found.descent = -horizontal->Descender;
    }
    found.averageWidth = os2->xAvgCharWidth;
    found.maxAdvance = horizontal->advance_Width_Max;
    found.weight = os2->usWeightClass;
    found.pitchAndFamily = fonts_GetPitchAndFamily(face, os2);
    SDL_free(file->path);
    *file = found;
}

static void fonts_AddFontFile(const char *path)
{
    const char *extension = strrchr(path, '.');
    int count = 1;
    int i;

    if (!extension
        || (SDL_strcasecmp(extension, ".ttf") && SDL_strcasecmp(extension, ".ttc")
            && SDL_strcasecmp(extension, ".otf")))
        return;
    for (i = 0; i < count; i++) {
        FT_Face face = fonts_OpenFile(path, i);

        if (!face)
            return;
        count = (int)face->num_faces;
        fonts_AddFace(face, path, i, NULL, 0);
        FT_Done_Face(face);
    }
}

static void fonts_ScanDirectory(const char *path, int depth);

static SDL_EnumerationResult SDLCALL fonts_AddEntry(void *data, const char *directory, const char *name)
{
    const Walk *walk = data;
    char path[PATH_SIZE];
    SDL_PathInfo info;
    size_t length = strlen(directory);
    const char *separator = length && (directory[length - 1] == '/' || directory[length - 1] == '\\') ? "" : "/";

    if ((size_t)SDL_snprintf(path, sizeof(path), "%s%s%s", directory, separator, name) >= sizeof(path)
        || !SDL_GetPathInfo(path, &info))
        return SDL_ENUM_CONTINUE;
    if (info.type == SDL_PATHTYPE_DIRECTORY)
        fonts_ScanDirectory(path, walk->depth + 1);
    else if (info.type == SDL_PATHTYPE_FILE)
        fonts_AddFontFile(path);
    return SDL_ENUM_CONTINUE;
}

static void fonts_ScanDirectory(const char *path, int depth)
{
    Walk walk;

    walk.depth = depth;
    if (depth < MAX_DEPTH)
        SDL_EnumerateDirectory(path, fonts_AddEntry, &walk);
}

static void fonts_ScanBelow(const char *base, const char *path)
{
    char full[PATH_SIZE];

    if (base && *base && (size_t)SDL_snprintf(full, sizeof(full), "%s%s", base, path) < sizeof(full))
        fonts_ScanDirectory(full, 0);
}

static void fonts_ScanDirectories(void)
{
    SDL_Environment *environment = SDL_GetEnvironment();
    const char *wanted = SDL_GetEnvironmentVariable(environment, "FGP_FONTS");

    if (wanted) {
#ifdef _WIN32
        const char separator = ';';
#else
        const char separator = ':';
#endif
        while (*wanted) {
            const char *end = strchr(wanted, separator);
            size_t length = end ? (size_t)(end - wanted) : strlen(wanted);
            char path[PATH_SIZE];

            if (length && length < sizeof(path)) {
                memcpy(path, wanted, length);
                path[length] = '\0';
                fonts_ScanDirectory(path, 0);
            }
            wanted += length + (end != NULL);
        }
        return;
    }
#ifdef _WIN32
    fonts_ScanBelow(SDL_GetEnvironmentVariable(environment, "WINDIR"), "\\Fonts");
    fonts_ScanBelow(SDL_GetEnvironmentVariable(environment, "LOCALAPPDATA"), "\\Microsoft\\Windows\\Fonts");
#elif defined(__APPLE__)
    fonts_ScanDirectory("/System/Library/Fonts", 0);
    fonts_ScanDirectory("/Library/Fonts", 0);
    fonts_ScanBelow(SDL_GetUserFolder(SDL_FOLDER_HOME), "Library/Fonts");
#else
    fonts_ScanDirectory("/usr/share/fonts", 0);
    fonts_ScanDirectory("/usr/local/share/fonts", 0);
    fonts_ScanBelow(SDL_GetUserFolder(SDL_FOLDER_HOME), ".local/share/fonts");
    fonts_ScanBelow(SDL_GetUserFolder(SDL_FOLDER_HOME), ".fonts");
#endif
}

static int fonts_Rank(const char *name)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(favorites); i++) {
        if (!SDL_strcasecmp(favorites[i], name))
            return i;
    }
    return (int)SDL_arraysize(favorites);
}

static int fonts_Compare(const void *a, const void *b)
{
    const char *first = ((const Family *)a)->name;
    const char *second = ((const Family *)b)->name;
    int difference = fonts_Rank(first) - fonts_Rank(second);

    return difference ? difference : SDL_strcasecmp(first, second);
}

/* So there is a font on a machine without any. An installed one of the same name is used instead. */
static void fonts_AddBuiltIn(const unsigned char *data, unsigned int size)
{
    FT_Face face;

    if (FT_New_Memory_Face(library, data, size, 0, &face))
        return;
    fonts_AddFace(face, NULL, 0, data, size);
    FT_Done_Face(face);
}

/* The fonts are only looked for once, and only when something asks for them. */
static void fonts_Scan(void)
{
    if (isScanned)
        return;
    isScanned = 1;
    if (!library && FT_Init_FreeType(&library))
        return;
    fonts_ScanDirectories();
    fonts_AddBuiltIn(FONTDATA_regular, FONTDATA_regularSize);
    fonts_AddBuiltIn(FONTDATA_bold, FONTDATA_boldSize);
    if (familyCount)
        qsort(families, familyCount, sizeof(*families), fonts_Compare);
}

void FONTS_Close(void)
{
    int i, style;

    for (i = 0; i < OPEN_FACES; i++) {
        if (openFaces[i].face)
            FT_Done_Face(openFaces[i].face);
    }
    memset(openFaces, 0, sizeof(openFaces));
    for (i = 0; i < familyCount; i++) {
        for (style = 0; style < STYLE_COUNT; style++)
            SDL_free(families[i].files[style].path);
    }
    free(families);
    families = NULL;
    familyCount = familyCapacity = 0;
    if (library)
        FT_Done_FreeType(library);
    library = NULL;
    isScanned = 0;
}

static const Family *fonts_Choose(const char *name)
{
    const Family *family = fonts_FindFamily(name);
    int i;

    for (i = 0; !family && i < (int)SDL_arraysize(substitutes); i++) {
        if (!SDL_strcasecmp(substitutes[i].wanted, name))
            family = fonts_FindFamily(substitutes[i].used);
    }
    for (i = 0; !family && i < (int)SDL_arraysize(fallbacks); i++)
        family = fonts_FindFamily(fallbacks[i]);
    return family || !familyCount ? family : &families[0];
}

/* The files opened last are kept open. */
static FT_Face fonts_GetFace(const FontFile *file)
{
    OpenFace *slot = &openFaces[0];
    int i;

    for (i = 0; i < OPEN_FACES; i++) {
        if (openFaces[i].file == file && openFaces[i].face) {
            openFaces[i].used = ++useCount;
            return openFaces[i].face;
        }
        if (openFaces[i].used < slot->used)
            slot = &openFaces[i];
    }
    if (slot->face)
        FT_Done_Face(slot->face);
    slot->face = fonts_Open(file);
    slot->file = file;
    slot->used = ++useCount;
    if (slot->face)
        FT_Select_Charmap(slot->face, FT_ENCODING_UNICODE);
    return slot->face;
}

static int fonts_Scale(int value, int size, int unitsPerEm)
{
    return (int)(((int64_t)value * size + unitsPerEm / 2) / unitsPerEm);
}

/* A negative height is the size of the letters, a positive one the height of the line. */
static int fonts_GetPixelSize(const FontFile *file, int height)
{
    int size;

    if (!height)
        return DEFAULT_PIXEL_SIZE;
    if (height < 0)
        return SDL_min(-height, MAX_PIXEL_SIZE);
    height = SDL_min(height, 2 * MAX_PIXEL_SIZE);
    size = fonts_Scale(height, file->unitsPerEm, SDL_max(file->ascent + file->descent, 1));
    size = SDL_clamp(size, 1, MAX_PIXEL_SIZE);
    return size;
}

static double fonts_GetScale(int windowExtent, int viewportExtent)
{
    double scale = (double)viewportExtent / windowExtent;

    return scale < 0 ? -scale : scale;
}

/* The font itself says at which sizes gray makes it better. */
static int fonts_AllowsGray(const SizedFont *sized)
{
    FT_Int flags = FT_Get_Gasp(sized->face, sized->size);

    return flags == FT_GASP_NO_TABLE || (flags & FT_GASP_DO_GRAY);
}

/* Gives 0 when there is no font to use. */
static int fonts_Realize(HDC context, SizedFont *sized)
{
    const LOGFONT *wanted = &context->state.font->logFont;
    const Family *family;
    const FontFile *file = NULL;
    double height;
    int isBold = wanted->lfWeight > BOLD_WEIGHT_LIMIT;
    int isItalic = wanted->lfItalic != 0;
    int i, style;

    fonts_Scan();
    family = fonts_Choose(wanted->lfFaceName);
    if (!family)
        return 0;
    /* The closest style the family has, the exact one first. */
    for (i = 0; !file && i < STYLE_COUNT; i++) {
        static const int changes[STYLE_COUNT] = {0, STYLE_BOLD, STYLE_ITALIC, STYLE_BOLD_ITALIC};

        style = (isBold ? STYLE_BOLD : 0) + (isItalic ? STYLE_ITALIC : 0);
        style ^= changes[i];
        if (fonts_IsPresent(&family->files[style]))
            file = &family->files[style];
    }
    if (!file)
        return 0;
    sized->file = file;
    height = wanted->lfHeight * fonts_GetScale(context->state.windowExtent.cy, context->state.viewportExtent.cy);
    height = SDL_clamp(height, -2.0 * MAX_PIXEL_SIZE, 2.0 * MAX_PIXEL_SIZE);
    sized->size = fonts_GetPixelSize(file, (int)height);
    sized->face = fonts_GetFace(file);
    if (!sized->face || FT_Set_Pixel_Sizes(sized->face, 0, sized->size))
        return 0;
    sized->ascent = fonts_Scale(file->ascent, sized->size, file->unitsPerEm);
    sized->descent = fonts_Scale(file->descent, sized->size, file->unitsPerEm);
    style = (int)(file - family->files);
    sized->isEmbolded = isBold && !(style & STYLE_BOLD) && file->weight <= BOLD_WEIGHT_LIMIT;
    sized->isSlanted = isItalic && !(style & STYLE_ITALIC);
    sized->isSmooth = smoothing && wanted->lfQuality != NONANTIALIASED
        && (sized->isEmbolded || sized->isSlanted || fonts_AllowsGray(sized));
    return 1;
}

/* The distance to the next letter as the font was designed, rounded to whole pixels, or a negative number. */
static int fonts_GetAdvance(const SizedFont *sized, FT_UInt glyph)
{
    FT_Fixed units;

    if (FT_Get_Advance(sized->face, glyph, FT_LOAD_NO_SCALE, &units))
        return -1;
    return (int)((FT_MulFix(units, sized->face->size->metrics.x_scale) + 32) >> 6) + sized->isEmbolded;
}

/* Loads the glyph of a letter in Windows-1252 and gives the distance to the next one, or a negative number. Without
 * smoothing it is the hinted one, in whole pixels, and with it the one the font was designed with. */
static int fonts_LoadGlyph(const SizedFont *sized, uint8_t letter)
{
    FT_Matrix slant = {0x10000, SLANT, 0, 0x10000};
    FT_UInt glyph = FT_Get_Char_Index(sized->face, TEXT_ToUnicode(letter));
    int advance = fonts_GetAdvance(sized, glyph);

    if (advance < 0 || FT_Load_Glyph(sized->face, glyph, sized->isSmooth ? FT_LOAD_TARGET_NORMAL : FT_LOAD_TARGET_MONO))
        return -1;
    if (!sized->isSmooth)
        advance = (int)((sized->face->glyph->metrics.horiAdvance + 32) >> 6) + sized->isEmbolded;
    if (sized->isEmbolded) {
        FT_Pos thicker = FT_MulFix(sized->face->units_per_EM, sized->face->size->metrics.y_scale) / BOLD_PART;

        FT_Outline_EmboldenXY(&sized->face->glyph->outline, thicker, thicker);
    }
    if (sized->isSlanted)
        FT_Outline_Transform(&sized->face->glyph->outline, &slant);
    return advance;
}

HFONT CreateFontIndirect(const LOGFONT *logFont)
{
    HFONT font = calloc(1, sizeof(*font));

    if (font) {
        font->object.type = OBJECT_FONT;
        font->logFont = *logFont;
        font->logFont.lfFaceName[LF_FACESIZE - 1] = '\0';
    }
    return font;
}

static int fonts_ToLogical(int value, double scale)
{
    return (int)SDL_lround(value / scale);
}

/* Never fails, because the game does not give the screen back when it does. The width is that of the font as designed,
 * also when the letters are drawn without smoothing and take up whole pixels: the pictures of the original are compared
 * with Wine, which measures this way. */
BOOL GetTextExtentPoint32(HDC context, LPCSTR text, int length, SIZE *size)
{
    double scaleX = fonts_GetScale(context->state.windowExtent.cx, context->state.viewportExtent.cx);
    double scaleY = fonts_GetScale(context->state.windowExtent.cy, context->state.viewportExtent.cy);
    SizedFont sized;
    int width = 0;
    int height;
    int i;

    if (fonts_Realize(context, &sized)) {
        for (i = 0; i < length; i++) {
            FT_UInt glyph = FT_Get_Char_Index(sized.face, TEXT_ToUnicode((uint8_t)text[i]));

            width += SDL_max(fonts_GetAdvance(&sized, glyph), 0);
        }
        height = sized.ascent + sized.descent;
    } else {
        height = DEFAULT_PIXEL_SIZE;
        width = SDL_max(length, 0) * (DEFAULT_PIXEL_SIZE / 2);
    }
    size->cx = fonts_ToLogical(width, scaleX);
    size->cy = fonts_ToLogical(height, scaleY);
    return TRUE;
}

/* Mixes one channel as light and not as numbers, which makes the edges as thin as in Windows. */
static int fonts_Mix(int under, int over, double amount)
{
    double light = (1 - amount) * SDL_pow(under / 255.0, GAMMA) + amount * SDL_pow(over / 255.0, GAMMA);

    return (int)(255 * SDL_pow(light, 1 / GAMMA) + 0.5);
}

/* Windows has 17 shades of gray. */
static void fonts_Blend(const Raster *raster, int x, int y, COLORREF color, int cover)
{
    int shade = (cover * SHADES + 127) / 255;
    double amount = (double)shade / SHADES;
    COLORREF under;

    if (!shade)
        return;
    if (shade == SHADES) {
        GDI_Write(raster, x, y, color);
        return;
    }
    under = GDI_Read(raster, x, y);
    GDI_Write(raster, x, y,
        RGB(fonts_Mix(GetRValue(under), GetRValue(color), amount),
            fonts_Mix(GetGValue(under), GetGValue(color), amount),
            fonts_Mix(GetBValue(under), GetBValue(color), amount)));
}

static int fonts_GetCover(const FT_Bitmap *bitmap, int x, int y)
{
    const unsigned char *row;

    row = bitmap->buffer + (ptrdiff_t)y * bitmap->pitch;
    if (bitmap->pixel_mode == FT_PIXEL_MODE_MONO)
        return row[x / 8] & (0x80 >> (x % 8)) ? 255 : 0;
    return bitmap->pixel_mode == FT_PIXEL_MODE_GRAY ? row[x] : 0;
}

static void fonts_DrawGlyph(const Raster *raster, const SizedFont *sized, int x, int y, COLORREF color)
{
    FT_GlyphSlot slot = sized->face->glyph;
    const FT_Bitmap *bitmap = &slot->bitmap;
    int left, top, row, column;

    if (FT_Render_Glyph(slot, sized->isSmooth ? FT_RENDER_MODE_NORMAL : FT_RENDER_MODE_MONO))
        return;
    left = x + slot->bitmap_left;
    top = y - slot->bitmap_top;
    for (row = SDL_max(-top, 0); row < (int)bitmap->rows && top + row < raster->height; row++) {
        for (column = 0; column < (int)bitmap->width; column++) {
            int cover = fonts_GetCover(bitmap, column, row);

            if (cover && GDI_Contains(raster, left + column, top + row))
                fonts_Blend(raster, left + column, top + row, color, cover);
        }
    }
}

static void fonts_DrawUnderline(const Raster *raster, const SizedFont *sized, int x, int y, int width, COLORREF color)
{
    const TT_Postscript *table = FT_Get_Sfnt_Table(sized->face, FT_SFNT_POST);
    int thickness;

    if (!table)
        return;
    thickness = SDL_max(fonts_Scale(table->underlineThickness, sized->size, sized->file->unitsPerEm), 1);
    y += fonts_Scale(-table->underlinePosition, sized->size, sized->file->unitsPerEm) - thickness / 2;
    GDI_Fill(raster, x, y, x + width, y + thickness, color);
}

BOOL TextOut(HDC context, int x, int y, LPCSTR text, int length)
{
    const Raster *raster = &context->state.raster;
    COLORREF color = context->state.textColor;
    SizedFont sized;
    int left, pen, baseline, i;
    int width = 0;
    double scaleY;

    if (length < 0)
        return FALSE;
    if (!fonts_Realize(context, &sized))
        return TRUE;
    left = GDI_ToDeviceX(context, x);
    pen = left;
    /* Windows finds the baseline in logical units before it is mapped to the picture. */
    scaleY = fonts_GetScale(context->state.windowExtent.cy, context->state.viewportExtent.cy);
    baseline =
        GDI_ToDeviceY(context, (int)SDL_min((int64_t)y + fonts_ToLogical(sized.ascent, scaleY), (int64_t)INT_MAX));
    /* Nothing further to the right or below can be seen. */
    for (i = 0; i < length && pen - sized.size < raster->width; i++) {
        int advance = fonts_LoadGlyph(&sized, (uint8_t)text[i]);

        if (advance < 0)
            continue;
        if (baseline - 2 * sized.size < raster->height && baseline + 2 * sized.size > 0)
            fonts_DrawGlyph(raster, &sized, pen, baseline, color);
        pen += advance;
        width += SDL_max(fonts_GetAdvance(&sized, FT_Get_Char_Index(sized.face, TEXT_ToUnicode((uint8_t)text[i]))), 0);
    }
    if (context->state.font->logFont.lfUnderline)
        fonts_DrawUnderline(raster, &sized, left, baseline, width, color);
    return TRUE;
}

static void fonts_Describe(const Family *family, LOGFONT *logFont, TEXTMETRIC *metric)
{
    const FontFile *file = NULL;
    int i;

    for (i = 0; !file && i < STYLE_COUNT; i++) {
        if (fonts_IsPresent(&family->files[i]))
            file = &family->files[i];
    }
    memset(logFont, 0, sizeof(*logFont));
    memset(metric, 0, sizeof(*metric));
    SDL_strlcpy(logFont->lfFaceName, family->name, sizeof(logFont->lfFaceName));
    logFont->lfCharSet = ANSI_CHARSET;
    if (!file)
        return;
    metric->tmAscent = fonts_Scale(file->ascent, ENUM_PIXEL_SIZE, file->unitsPerEm);
    metric->tmDescent = fonts_Scale(file->descent, ENUM_PIXEL_SIZE, file->unitsPerEm);
    metric->tmHeight = metric->tmAscent + metric->tmDescent;
    metric->tmInternalLeading = metric->tmHeight - ENUM_PIXEL_SIZE;
    metric->tmAveCharWidth = fonts_Scale(file->averageWidth, ENUM_PIXEL_SIZE, file->unitsPerEm);
    metric->tmMaxCharWidth = fonts_Scale(file->maxAdvance, ENUM_PIXEL_SIZE, file->unitsPerEm);
    metric->tmWeight = file->weight;
    metric->tmPitchAndFamily = (BYTE)((file->pitchAndFamily & 0xf0) | 0x06);
    metric->tmFirstChar = 32;
    metric->tmLastChar = 255;
    metric->tmDefaultChar = 31;
    metric->tmBreakChar = 32;
    logFont->lfHeight = metric->tmHeight;
    logFont->lfWidth = metric->tmAveCharWidth;
    logFont->lfWeight = metric->tmWeight;
    logFont->lfPitchAndFamily = file->pitchAndFamily;
    logFont->lfOutPrecision = 3;
    logFont->lfClipPrecision = 2;
    logFont->lfQuality = 1;
}

/* One entry for each family, or for the one that is asked for. */
int EnumFontFamilies(HDC context, LPCSTR name, FONTENUMPROC callback, LPARAM param)
{
    int result = 1;
    int i;

    fonts_Scan();
    for (i = 0; result && i < familyCount; i++) {
        LOGFONT logFont;
        TEXTMETRIC metric;

        if (name && SDL_strcasecmp(families[i].name, name))
            continue;
        fonts_Describe(&families[i], &logFont, &metric);
        result = callback(&logFont, &metric, TRUETYPE_FONTTYPE, param);
    }
    return result;
}

BOOL SystemParametersInfo(UINT action, UINT param, void *data, UINT flags)
{
    switch (action) {
    case SPI_GETFONTSMOOTHING:
        *(BOOL *)data = smoothing;
        return TRUE;
    case SPI_SETFONTSMOOTHING:
        smoothing = param != 0;
        return TRUE;
    }
    return FALSE;
}
