#include "engine/winload.h"

#include <stdlib.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/game.h"
#include "engine/package.h"
#include "engine/utils.h"
#include "engine/windraw.h"

#define BITMAP_TYPE 0x4d42
#define PALETTE_COLORS 256
#define COLOR_DEPTH 24
#define COLOR_BYTES (COLOR_DEPTH / 8)

static int smooth;

static void winload_FillBitmapInfo(BITMAPINFOHEADER *info, int width, int height, WORD depth);
static int winload_CopyBitmap(Surface *surface, HBITMAP bitmap, int x, int y, int width, int height);
static HBITMAP winload_ReadBitmap(char *path, BITMAPINFOHEADER *info);
static int winload_ReadPalettePixels(HDC dc, HBITMAP bitmap, BITMAPINFOHEADER *info, RGBQUAD *palette, int compression,
    File *file);
static int winload_ReadColorPixels(HDC dc, HBITMAP bitmap, BITMAPINFOHEADER *info, File *file);

int WINLOAD_SetSmooth(int value)
{
    int previous = smooth;

    smooth = value;
    return previous;
}

HBITMAP WINLOAD_GetBitmap(Surface *surface, Rect *rect, int depth)
{
    DDSURFACEDESC desc;
    BITMAPINFOHEADER info;
    Rect whole;
    Point size;
    HDC dc, surfaceDc;
    HBITMAP bitmap;
    void *bits;

    if (!rect) {
        if (WINDRAW_GetSurfaceDesc(surface, &desc) < 0) {
            DEBUG_Warning("WINLOAD_GetBitmap: WINDRAW_GetSurfaceDesc() failed");
            return NULL;
        }
        RECT_Make(&whole, 0, 0, desc.dwWidth, desc.dwHeight);
        rect = &whole;
    }
    RECT_GetSize(rect, &size.x, &size.y);
    dc = CreateCompatibleDC(NULL);
    if (!dc) {
        DEBUG_Warning("WINLOAD_CreateCompatibleBitmap: CreateCompatibleDC() failed");
        return NULL;
    }
    winload_FillBitmapInfo(&info, size.x, size.y, depth);
    bitmap = CreateDIBSection(dc, (BITMAPINFO *)&info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bitmap) {
        DEBUG_Warning("WINLOAD_CreateCompatibleBitmap: CreateDIBSection() failed");
        return NULL;
    }
    if (!SelectObject(dc, bitmap)) {
        DEBUG_Warning("WINLOAD_CreateCompatibleBitmap: SelectObject() failed");
        DeleteObject(bitmap);
        return NULL;
    }
    if (WINDRAW_GetDC(surface, &surfaceDc) < 0) {
        DEBUG_Warning("WINLOAD_CreateCompatibleBitmap: WINDRAW_GetDC() failed");
        DeleteObject(bitmap);
        return NULL;
    }
    if (!BitBlt(dc, 0, 0, size.x, size.y, surfaceDc, rect->left, rect->top, SRCCOPY)) {
        DEBUG_Warning("WINLOAD_CreateCompatibleBitmap: BitBlt() failed");
        DeleteObject(bitmap);
        return NULL;
    }
    if (WINDRAW_ReleaseDC(surface, surfaceDc) < 0)
        DEBUG_Warning("WINLOAD_CreateCompatibleBitmap: WINDRAW_ReleaseDC() failed");
    if (!DeleteDC(dc))
        DEBUG_Warning("WINLOAD_CreateCompatibleBitmap: DeleteDC() failed");
    return bitmap;
}

static void winload_FillBitmapInfo(BITMAPINFOHEADER *info, int width, int height, WORD depth)
{
    memset(info, 0, sizeof(*info));
    info->biSize = sizeof(*info);
    info->biWidth = width;
    info->biHeight = height;
    info->biPlanes = 1;
    info->biBitCount = depth;
    info->biCompression = BI_RGB;
}

int WINLOAD_LoadBitmap(char *path, int memory, Surface **surface)
{
    BITMAPINFOHEADER info;
    HBITMAP bitmap;
    HRESULT result;

    bitmap = winload_ReadBitmap(path, &info);
    if (!bitmap)
        return -1;
    result = WINDRAW_CreateSurface(info.biWidth, abs(info.biHeight), memory, surface);
    if (result < 0) {
        DEBUG_Warning("WINLOAD_LoadBitmap(%s): WINDRAW_CreateSurface failed", path);
        return result;
    }
    winload_CopyBitmap(*surface, bitmap, 0, 0, 0, 0);
    DeleteObject(bitmap);
    return result;
}

static int winload_CopyBitmap(Surface *surface, HBITMAP bitmap, int x, int y, int width, int height)
{
    BITMAP info;
    DDSURFACEDESC desc;
    HDC dc, surfaceDc;
    HRESULT result;
    int mode;

    GetObject(bitmap, sizeof(info), &info);
    if (!width)
        width = info.bmWidth;
    if (!height)
        height = info.bmHeight;
    dc = CreateCompatibleDC(NULL);
    if (!dc) {
        DEBUG_Warning("winload_CopyBitmap: CreateCompatibleDC failed");
        return 0;
    }
    SelectObject(dc, bitmap);
    if (!WINDRAW_GetSurfaceDesc(surface, &desc)) {
        DEBUG_Warning("winload_CopyBitmap: DRAW_GetSurfaceDesc failed");
        return 0;
    }
    result = WINDRAW_GetDC(surface, &surfaceDc);
    if (result < 0) {
        DEBUG_Warning("winload_CopyBitmap: DRAW_GetDC failed");
        return result;
    }
    if (smooth == 1)
        mode = SetStretchBltMode(surfaceDc, HALFTONE);
    if (!StretchBlt(surfaceDc, 0, 0, desc.dwWidth, desc.dwHeight, dc, x, y, width, height, SRCCOPY)) {
        DEBUG_Warning("winload_CopyBitmap: StretchBlt failed");
        return 0;
    }
    if (smooth == 1)
        SetStretchBltMode(surfaceDc, mode);
    result = WINDRAW_ReleaseDC(surface, surfaceDc);
    if (result < 0) {
        DEBUG_Warning("winload_CopyBitmap: DRAW_ReleaseDC failed");
        return result;
    }
    DeleteDC(dc);
    return result;
}

static HBITMAP winload_ReadBitmap(char *path, BITMAPINFOHEADER *info)
{
    BITMAPFILEHEADER fileHeader;
    BITMAPINFOHEADER header;
    RGBQUAD palette[PALETTE_COLORS];
    File *file;
    HDC dc;
    HBITMAP bitmap;
    void *bits;
    int result;

    file = GAME_OpenFile(path);
    if (!file) {
        DEBUG_Warning("WINLOAD_LoadBitmap: GAME_OpenFile(%s) failed", path);
        return NULL;
    }
    FILE_Read(&fileHeader, sizeof(fileHeader), 1, file);
    if (fileHeader.bfType != BITMAP_TYPE) {
        FILE_Close(file);
        DEBUG_Warning("WINLOAD_LoadBitmap(%s):\nNot a Windows bitmap file", path);
        return NULL;
    }
    FILE_Read(&header, sizeof(header), 1, file);
    if (header.biSize != sizeof(header)) {
        FILE_Close(file);
        DEBUG_Warning("WINLOAD_LoadBitmap(%s):\nInvalid file version (biSize = %d)", path, header.biSize);
        return NULL;
    }
    switch (header.biBitCount) {
    case 8:
        FILE_Read(palette, sizeof(palette[0]), PALETTE_COLORS, file);
        break;
    case COLOR_DEPTH:
        break;
    default:
        FILE_Close(file);
        DEBUG_Warning("WINLOAD_LoadBitmap(%s):\nUnsupported bit depth (%d)", path, header.biBitCount);
        return NULL;
    }
    FILE_Seek(file, fileHeader.bfOffBits, SEEK_SET);
    dc = CreateCompatibleDC(NULL);
    winload_FillBitmapInfo(info, header.biWidth, abs(header.biHeight), COLOR_DEPTH);
    bitmap = CreateDIBSection(dc, (BITMAPINFO *)info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bitmap) {
        FILE_Close(file);
        DeleteDC(dc);
        DEBUG_Warning("WINLOAD_LoadBitmap(%s):\nFailed to create device independant bitmap in memory", path);
        return NULL;
    }
    switch (header.biBitCount) {
    case 8:
        result = winload_ReadPalettePixels(dc, bitmap, info, palette, header.biCompression, file);
        break;
    case COLOR_DEPTH:
        result = winload_ReadColorPixels(dc, bitmap, info, file);
        break;
    }
    FILE_Close(file);
    DeleteDC(dc);
    if (result < 0) {
        DeleteObject(bitmap);
        return NULL;
    }
    return bitmap;
}

static int winload_ReadPalettePixels(HDC dc, HBITMAP bitmap, BITMAPINFOHEADER *info, RGBQUAD *palette, int compression,
    File *file)
{
    Bitmap source;
    BYTE *row;
    int x, y;

    source.width = info->biWidth;
    source.height = abs(info->biHeight);
    source.bytesPerPixel = 1;
    source.pixels = malloc(source.width * source.height);
    if (!source.pixels) {
        DEBUG_Warning("WINLOAD_LoadBitmap:\nFailed to allocate bitmap memory");
        return -1;
    }
    switch (compression) {
    case BI_RLE8:
        UTILS_ReadBitmapRLE(file->stream, &source);
        break;
    default:
        UTILS_ReadBitmapData(file->stream, &source);
        break;
    }
    row = malloc(source.width * COLOR_BYTES);
    for (y = 0; y < source.height; y++) {
        for (x = 0; x < source.width; x++) {
            BYTE index = source.pixels[y * source.width + x];

            row[x * COLOR_BYTES] = palette[index].rgbBlue;
            row[x * COLOR_BYTES + 1] = palette[index].rgbGreen;
            row[x * COLOR_BYTES + 2] = palette[index].rgbRed;
        }
        SetDIBits(dc, bitmap, y, 1, row, (BITMAPINFO *)info, DIB_RGB_COLORS);
    }
    free(row);
    free(source.pixels);
    return 0;
}

static int winload_ReadColorPixels(HDC dc, HBITMAP bitmap, BITMAPINFOHEADER *info, File *file)
{
    int height = abs(info->biHeight);
    BYTE *row = malloc(info->biWidth * COLOR_BYTES);
    char skipped[4];
    int y;

    if (!row)
        return -1;
    for (y = 0; y < height; y++) {
        BYTE excess;

        FILE_Read(row, info->biWidth, COLOR_BYTES, file);
        SetDIBits(dc, bitmap, y, 1, row, (BITMAPINFO *)info, DIB_RGB_COLORS);
        excess = (info->biWidth * COLOR_BYTES) & 3;
        if (excess)
            FILE_Read(skipped, 4 - excess, 1, file);
    }
    free(row);
    return 0;
}
