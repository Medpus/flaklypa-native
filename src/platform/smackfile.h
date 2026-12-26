#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define SMACKFILE_TRACKS 7

typedef struct {
    const uint8_t *data;
    size_t size;
} SmackData;

typedef struct {
    int rate;
    int channels;
    int isWide;
    int isSpectrum;
} SmackTrack;

typedef struct {
    long offset;
    uint32_t size;
    uint8_t contents;
} SmackEntry;

typedef struct {
    SmackData packet;
    int count;
} SmackSound;

typedef struct {
    SmackData palette;
    SmackSound sounds[SMACKFILE_TRACKS];
    SmackData video;
} SmackFrame;

typedef struct {
    FILE *stream;
    int version;
    int width;
    int height;
    int isInterlaced;
    int frameCount;
    int hasRing;
    int64_t frameTime;
    SmackTrack tracks[SMACKFILE_TRACKS];
    SmackData trees;
    SmackEntry *entries;
    uint8_t *buffer;
    size_t bufferSize;
} SmackFile;

/* Reads the header of a film that starts at the current position of the stream. */
int SMACKFILE_Open(SmackFile *file, FILE *stream);
void SMACKFILE_Close(SmackFile *file);

/* The frame is valid until the next one is read. A damaged frame comes out as empty. */
void SMACKFILE_ReadFrame(SmackFile *file, int index, SmackFrame *frame);
