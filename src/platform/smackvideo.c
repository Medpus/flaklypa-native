#include "platform/smackvideo.h"

#include <stdlib.h>
#include <string.h>

#define PALETTE_SKIP 0x80
#define PALETTE_COPY 0x40
#define PALETTE_VALUE 0x3f

enum {
    BLOCK_TWO_COLORS,
    BLOCK_FULL,
    BLOCK_UNCHANGED,
    BLOCK_ONE_COLOR
};

enum {
    FULL_EVERY_PIXEL,
    FULL_DOUBLE_PIXELS,
    FULL_DOUBLE_ROWS
};

static const int runLengths[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
    25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53,
    54, 55, 56, 57, 58, 59, 128, 256, 512, 1024, 2048};

int VIDEO_Init(Video *video, int width, int height, int version, const uint8_t *trees, size_t treesSize)
{
    BitReader bits;

    memset(video, 0, sizeof(*video));
    video->blocksWide = (width + VIDEO_BLOCK_SIZE - 1) / VIDEO_BLOCK_SIZE;
    video->blocksHigh = (height + VIDEO_BLOCK_SIZE - 1) / VIDEO_BLOCK_SIZE;
    video->width = video->blocksWide * VIDEO_BLOCK_SIZE;
    video->height = video->blocksHigh * VIDEO_BLOCK_SIZE;
    video->version = version;
    video->pixels = calloc(video->width, video->height);
    video->changed = calloc(video->blocksWide, video->blocksHigh);
    BITS_Init(&bits, trees, treesSize);
    if (video->pixels && video->changed && TREE_LoadLarge(&video->masks, &bits) && TREE_LoadLarge(&video->colors, &bits)
        && TREE_LoadLarge(&video->pixelPairs, &bits) && TREE_LoadLarge(&video->types, &bits))
        return 1;
    VIDEO_Free(video);
    return 0;
}

void VIDEO_Free(Video *video)
{
    TREE_Free(&video->masks.tree);
    TREE_Free(&video->colors.tree);
    TREE_Free(&video->pixelPairs.tree);
    TREE_Free(&video->types.tree);
    free(video->pixels);
    free(video->changed);
    memset(video, 0, sizeof(*video));
}

void VIDEO_ClearPalette(Video *video)
{
    memset(video->palette, 0, sizeof(video->palette));
}

static uint8_t video_WidenColor(uint8_t value)
{
    value &= PALETTE_VALUE;
    return value << 2 | value >> 4;
}

void VIDEO_LoadPalette(Video *video, const uint8_t *data, size_t size)
{
    VideoColor previous[VIDEO_COLORS];
    const uint8_t *end = data + size;
    int color = 0;

    memcpy(previous, video->palette, sizeof(previous));
    while (color < VIDEO_COLORS && data < end) {
        int code = *data++;

        if (code & PALETTE_SKIP) {
            color += (code & ~PALETTE_SKIP) + 1;
        } else if (code & PALETTE_COPY) {
            int count = (code & PALETTE_VALUE) + 1;
            int source = data < end ? *data++ : 0;

            while (count-- && color < VIDEO_COLORS && source < VIDEO_COLORS)
                video->palette[color++] = previous[source++];
        } else {
            if (end - data < 2)
                break;
            video->palette[color].red = video_WidenColor(code);
            video->palette[color].green = video_WidenColor(data[0]);
            video->palette[color].blue = video_WidenColor(data[1]);
            data += 2;
            color++;
        }
    }
}

static void video_DrawTwoColors(Video *video, uint8_t *row, BitReader *bits)
{
    int colors = TREE_ReadLarge(&video->colors, bits);
    int mask = TREE_ReadLarge(&video->masks, bits);
    int x, y;

    for (y = 0; y < VIDEO_BLOCK_SIZE; y++) {
        for (x = 0; x < VIDEO_BLOCK_SIZE; x++) {
            row[x] = mask & 1 ? colors >> 8 : colors;
            mask >>= 1;
        }
        row += video->width;
    }
}

static void video_WritePair(uint8_t *pixels, int pair)
{
    pixels[0] = pair;
    pixels[1] = pair >> 8;
}

static void video_DrawFull(Video *video, uint8_t *row, BitReader *bits, int mode)
{
    int pair = 0;
    int left = 0;
    int y;

    for (y = 0; y < VIDEO_BLOCK_SIZE; y++) {
        int isRepeated = y % 2 && mode != FULL_EVERY_PIXEL;

        if (!isRepeated)
            pair = TREE_ReadLarge(&video->pixelPairs, bits);
        if (mode == FULL_DOUBLE_PIXELS) {
            row[0] = row[1] = pair;
            row[2] = row[3] = pair >> 8;
        } else {
            if (!isRepeated)
                left = TREE_ReadLarge(&video->pixelPairs, bits);
            video_WritePair(row, left);
            video_WritePair(row + 2, pair);
        }
        row += video->width;
    }
}

static void video_DrawOneColor(Video *video, uint8_t *row, int color)
{
    int y;

    for (y = 0; y < VIDEO_BLOCK_SIZE; y++) {
        memset(row, color, VIDEO_BLOCK_SIZE);
        row += video->width;
    }
}

static int video_ReadFullMode(Video *video, BitReader *bits)
{
    if (video->version < 4)
        return FULL_EVERY_PIXEL;
    if (BITS_Read(bits, 1))
        return FULL_DOUBLE_PIXELS;
    return BITS_Read(bits, 1) ? FULL_DOUBLE_ROWS : FULL_EVERY_PIXEL;
}

void VIDEO_Decode(Video *video, const uint8_t *data, size_t size)
{
    BitReader bits;
    int count = video->blocksWide * video->blocksHigh;
    int block = 0;

    BITS_Init(&bits, data, size);
    TREE_ForgetRecent(&video->masks);
    TREE_ForgetRecent(&video->colors);
    TREE_ForgetRecent(&video->pixelPairs);
    TREE_ForgetRecent(&video->types);
    while (block < count && !BITS_IsPastEnd(&bits)) {
        int code = TREE_ReadLarge(&video->types, &bits);
        int type = code & 3;
        int end = block + runLengths[code >> 2 & 0x3f];
        int mode = type == BLOCK_FULL ? video_ReadFullMode(video, &bits) : 0;

        if (end > count)
            end = count;
        if (type != BLOCK_UNCHANGED)
            memset(video->changed + block, 1, end - block);
        else
            block = end;
        for (; block < end; block++) {
            int x = block % video->blocksWide * VIDEO_BLOCK_SIZE;
            int y = block / video->blocksWide * VIDEO_BLOCK_SIZE;
            uint8_t *row = video->pixels + y * video->width + x;

            switch (type) {
            case BLOCK_TWO_COLORS:
                video_DrawTwoColors(video, row, &bits);
                break;
            case BLOCK_FULL:
                video_DrawFull(video, row, &bits, mode);
                break;
            case BLOCK_ONE_COLOR:
                video_DrawOneColor(video, row, code >> 8);
                break;
            }
        }
    }
}
