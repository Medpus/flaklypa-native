#pragma once

#include "platform/smacktree.h"

#define VIDEO_BLOCK_SIZE 4
#define VIDEO_COLORS 256

typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} VideoColor;

typedef struct {
    int width;
    int height;
    int blocksWide;
    int blocksHigh;
    int version;
    uint8_t *pixels;
    uint8_t *changed;
    VideoColor palette[VIDEO_COLORS];
    LargeTree masks;
    LargeTree colors;
    LargeTree pixelPairs;
    LargeTree types;
} Video;

int VIDEO_Init(Video *video, int width, int height, int version, const uint8_t *trees, size_t treesSize);
void VIDEO_Free(Video *video);
void VIDEO_ClearPalette(Video *video);
void VIDEO_LoadPalette(Video *video, const uint8_t *data, size_t size);
void VIDEO_Decode(Video *video, const uint8_t *data, size_t size);
