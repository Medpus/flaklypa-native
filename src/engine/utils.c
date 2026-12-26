#include "engine/utils.h"

#include <stdlib.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/game.h"

#define JPG_QUALITY 100

int jpg_save(char *path, int width, int height, int widthBytes, void *bits, int quality);

static WORD bitmapType = 0x4d42;

static Bitmap *utils_ReadBitmap(File *file);
static void utils_FlipBitmap(Bitmap *bitmap);

Bitmap *UTILS_ReadBitmapRLE(FILE *file, Bitmap *bitmap)
{
    int y;

    memset(bitmap->pixels, 0, bitmap->width * bitmap->height);
    for (y = 0; y < bitmap->height; y++) {
        int x = 0;
        BYTE *row;

    moved:
        row = bitmap->pixels + y * bitmap->width + x;
        for (;;) {
            int count = fgetc(file);
            int value = fgetc(file);

            if (count) {
                memset(row + x, value, count);
                x += count;
                continue;
            }
            switch (value) {
            default:
                fread(row + x, 1, value, file);
                x += value;
                if (value & 1)
                    fread(&count, 1, 1, file);
                continue;
            case 2:
                count = fgetc(file);
                value = fgetc(file);
                x += count;
                y += value;
                goto moved;
            case 0:
                break;
            case 1:
                goto done;
            }
            break;
        }
    }
done:
    return bitmap;
}

Bitmap *UTILS_ReadBitmapData(FILE *file, Bitmap *bitmap)
{
    int rowSize = bitmap->width * bitmap->bytesPerPixel;
    int padding = -(rowSize & 3) & 3;
    char skipped[4];
    int y;
    BYTE *row;

    for (y = 0; y < bitmap->height; y++) {
        row = bitmap->pixels + y * rowSize;
        if (fread(row, rowSize, 1, file) != 1) {
            DEBUG_Warning("utils_ReadBitmap: Error reading bitmap data");
            return NULL;
        }
        if (padding && fread(skipped, padding, 1, file) != 1) {
            DEBUG_Warning("utils_ReadBitmap: Error reading bitmap padding");
            return NULL;
        }
    }
    return bitmap;
}

Bitmap *UTILS_LoadBitmap(char *path)
{
    File *file = GAME_OpenFile(path);
    Bitmap *bitmap;

    if (!file) {
        DEBUG_Warning("UTILS_LoadBitmap(%s): GAME_OpenFile() failed", path);
        return NULL;
    }
    bitmap = utils_ReadBitmap(file);
    if (!bitmap)
        DEBUG_Warning("UTILS_LoadBitmap(%s): utils_ReadBitmap() failed", path);
    FILE_Close(file);
    return bitmap;
}

static Bitmap *utils_ReadBitmap(File *file)
{
    BITMAPFILEHEADER header;
    BITMAPINFOHEADER info;
    Bitmap *bitmap;
    Bitmap *result;

    if (FILE_Read(&header, sizeof(header), 1, file) != 1) {
        DEBUG_Warning("utils_ReadBitmap: Unable to read BITMAPFILEHEADER");
        return NULL;
    }
    if (header.bfType != bitmapType) {
        DEBUG_Warning("utils_ReadBitmap: Not a valid BMP file");
        return NULL;
    }
    if (FILE_Read(&info, sizeof(info), 1, file) != 1) {
        DEBUG_Warning("utils_ReadBitmap: Unable to read BITMAPINFOHEADER");
        return NULL;
    }
    if (info.biSize != sizeof(info)) {
        DEBUG_Warning("utils_ReadBitmap: Invalid header size: %d", info.biSize);
        return NULL;
    }
    if (info.biPlanes != 1) {
        DEBUG_Warning("utils_ReadBitmap: Invalid plane count: %d", info.biPlanes);
        return NULL;
    }
    switch (info.biBitCount) {
    case 8:
    case 16:
    case 32:
        break;
    default:
        DEBUG_Warning("utils_ReadBitmap: Invalid bit count: %d", info.biBitCount);
        return NULL;
    }
    bitmap = malloc(sizeof(*bitmap));
    if (!bitmap) {
        DEBUG_Warning("utils_ReadBitmap: Unable to allocate memory");
        return NULL;
    }
    bitmap->width = info.biWidth;
    bitmap->height = abs(info.biHeight);
    bitmap->bytesPerPixel = info.biBitCount >> 3;
    bitmap->pixels = malloc(abs(info.biHeight) * (info.biBitCount >> 3) * info.biWidth);
    FILE_Seek(file, header.bfOffBits, SEEK_SET);
    switch (info.biCompression) {
    case BI_RLE8:
        result = UTILS_ReadBitmapRLE(file->stream, bitmap);
        break;
    case BI_RGB:
        result = UTILS_ReadBitmapData(file->stream, bitmap);
        break;
    default:
        DEBUG_Warning("utils_ReadBitmap: Invalid compression type: %d", info.biCompression);
        result = NULL;
        break;
    }
    if (!result) {
        DEBUG_Warning("utils_ReadBitmap: Read error");
        free(bitmap);
        return NULL;
    }
    if (info.biHeight > 0)
        utils_FlipBitmap(result);
    return result;
}

static void utils_FlipBitmap(Bitmap *bitmap)
{
    int rowSize = bitmap->width * bitmap->bytesPerPixel;
    BYTE *row = _alloca(rowSize);
    int y;

    for (y = 0; y <= (bitmap->height - 1) / 2; y++) {
        BYTE *top = bitmap->pixels + y * rowSize;
        BYTE *bottom = bitmap->pixels + (bitmap->height - y - 1) * rowSize;

        memcpy(row, top, rowSize);
        memcpy(top, bottom, rowSize);
        memcpy(bottom, row, rowSize);
    }
}

void UTILS_FreeBitmap(Bitmap *bitmap)
{
    free(bitmap->pixels);
    free(bitmap);
}

int UTILS_GetPixel(Bitmap *bitmap, int x, int y)
{
    if (!bitmap) {
        DEBUG_Warning("UTILS_GetPixel: Null bitmap");
        return 0;
    }
    if (x >= 0 && x < bitmap->width && y >= 0 && y < bitmap->height) {
        int index = y * bitmap->width + x;

        switch (bitmap->bytesPerPixel) {
        case 1:
            return bitmap->pixels[index];
        case 2:
            return ((WORD *)bitmap->pixels)[index];
        case 4:
            return ((int *)bitmap->pixels)[index];
        default:
            DEBUG_Warning("UTILS_GetPixel: Invalid depth: %d", bitmap->bytesPerPixel);
            return 0;
        }
    }
    DEBUG_Warning("UTILS_GetPixel: Invalid coordinates: (%d, %d); bitmap is %d x %d", x, y, bitmap->width,
        bitmap->height);
    return 0;
}

int UTILS_SaveBitmapJPG(HBITMAP bitmap, char *path)
{
    BITMAP info;

    if (!GetObject(bitmap, sizeof(info), &info)) {
        DEBUG_Warning("UTILS_SaveBitmapJPG(%s): GetObject failed", path);
        return 0;
    }
    if (!jpg_save(path, info.bmWidth, info.bmHeight, info.bmWidthBytes, info.bmBits, JPG_QUALITY)) {
        DEBUG_Warning("UTILS_SaveBitmapJPG(%s): jpg_save failed", path);
        return 0;
    }
    return 1;
}

int UTILS_Divide(int64_t dividend, int divisor)
{
    return (int)(dividend / divisor);
}
