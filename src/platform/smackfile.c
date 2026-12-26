#include "platform/smackfile.h"

#include <stdlib.h>
#include <string.h>

#define HEADER_SIZE 104
#define MAX_SIZE 4096
#define MAX_FRAMES 0x100000
#define MAX_TREES 0x1000000
#define MAX_PACKET 0x1000000
#define MAX_OFFSET 0x7fffffff
#define SIZE_MASK (~3u)

#define FLAG_RING 1
#define FLAG_INTERLACED 2

#define CONTENTS_PALETTE 1
#define CONTENTS_TRACK 2

#define TRACK_PACKED 0x80
#define TRACK_PRESENT 0x40
#define TRACK_WIDE 0x20
#define TRACK_STEREO 0x10
#define TRACK_SPECTRUM 0x0c
#define RATE_MASK 0xffffff

#define NANOSECONDS_PER_UNIT 10000
#define UNITS_PER_MS 100
#define DEFAULT_UNITS 10000

enum {
    HEADER_SIGNATURE,
    HEADER_WIDTH,
    HEADER_HEIGHT,
    HEADER_FRAMES,
    HEADER_RATE,
    HEADER_FLAGS,
    HEADER_TREES_SIZE = HEADER_FLAGS + SMACKFILE_TRACKS + 1,
    HEADER_TRACK_RATES = HEADER_TREES_SIZE + 5,
    HEADER_COUNT = HEADER_SIZE / 4
};

static uint32_t smackfile_GetNumber(const uint8_t *data)
{
    return data[0] | data[1] << 8 | data[2] << 16 | (uint32_t)data[3] << 24;
}

static int64_t smackfile_GetFrameTime(int32_t rate)
{
    int64_t units = rate > 0 ? (int64_t)rate * UNITS_PER_MS : -(int64_t)rate;

    return (units ? units : DEFAULT_UNITS) * NANOSECONDS_PER_UNIT;
}

static void smackfile_LoadTrack(SmackTrack *track, uint32_t format)
{
    int flags = format >> 24;

    memset(track, 0, sizeof(*track));
    if (!(flags & TRACK_PRESENT) || !(flags & TRACK_PACKED))
        return;
    track->rate = format & RATE_MASK;
    track->channels = flags & TRACK_STEREO ? 2 : 1;
    track->isWide = (flags & TRACK_WIDE) != 0;
    track->isSpectrum = (flags & TRACK_SPECTRUM) != 0;
}

static int smackfile_LoadHeader(SmackFile *file, const uint8_t *data)
{
    uint32_t header[HEADER_COUNT];
    int i;

    for (i = 0; i < HEADER_COUNT; i++)
        header[i] = smackfile_GetNumber(data + i * 4);
    if (memcmp(data, "SMK2", 4) && memcmp(data, "SMK4", 4))
        return 0;
    if (header[HEADER_WIDTH] - 1 >= MAX_SIZE || header[HEADER_HEIGHT] - 1 >= MAX_SIZE
        || header[HEADER_FRAMES] - 1 >= MAX_FRAMES || header[HEADER_TREES_SIZE] > MAX_TREES)
        return 0;
    file->version = data[3] - '0';
    file->width = header[HEADER_WIDTH];
    file->height = header[HEADER_HEIGHT];
    file->isInterlaced = (header[HEADER_FLAGS] & FLAG_INTERLACED) != 0;
    file->frameCount = header[HEADER_FRAMES];
    file->hasRing = header[HEADER_FLAGS] & FLAG_RING;
    file->frameTime = smackfile_GetFrameTime((int32_t)header[HEADER_RATE]);
    file->trees.size = header[HEADER_TREES_SIZE];
    for (i = 0; i < SMACKFILE_TRACKS; i++)
        smackfile_LoadTrack(&file->tracks[i], header[HEADER_TRACK_RATES + i]);
    return 1;
}

static int smackfile_LoadEntries(SmackFile *file, int64_t offset)
{
    int count = file->frameCount + file->hasRing;
    size_t size = (size_t)count * 5;
    uint8_t *table = malloc(size);
    int loaded = 0;
    int i;

    file->entries = calloc(count, sizeof(*file->entries));
    if (table && file->entries && fread(table, 1, size, file->stream) == size) {
        offset += HEADER_SIZE + size + file->trees.size;
        for (i = 0; i < count; i++) {
            SmackEntry *entry = &file->entries[i];

            entry->offset = (long)offset;
            entry->size = smackfile_GetNumber(table + i * 4) & SIZE_MASK;
            entry->contents = table[count * 4 + i];
            offset += entry->size;
            if (entry->size > MAX_PACKET || offset > MAX_OFFSET)
                break;
            if (entry->size > file->bufferSize)
                file->bufferSize = entry->size;
        }
        loaded = i == count;
    }
    free(table);
    return loaded;
}

int SMACKFILE_Open(SmackFile *file, FILE *stream)
{
    uint8_t header[HEADER_SIZE];
    long start = ftell(stream);
    uint8_t *trees = NULL;

    memset(file, 0, sizeof(*file));
    file->stream = stream;
    if (start >= 0 && fread(header, 1, sizeof(header), stream) == sizeof(header) && smackfile_LoadHeader(file, header)
        && smackfile_LoadEntries(file, start)) {
        trees = malloc(file->trees.size + 1);
        file->buffer = malloc(file->bufferSize + 1);
        file->trees.data = trees;
    }
    if (trees && file->buffer && fread(trees, 1, file->trees.size, stream) == file->trees.size)
        return 1;
    SMACKFILE_Close(file);
    return 0;
}

void SMACKFILE_Close(SmackFile *file)
{
    free((void *)file->trees.data);
    free(file->entries);
    free(file->buffer);
    memset(file, 0, sizeof(*file));
}

static SmackData smackfile_Take(SmackData *rest, size_t size)
{
    SmackData taken = {rest->data, size < rest->size ? size : rest->size};

    rest->data += taken.size;
    rest->size -= taken.size;
    return taken;
}

/* The size of a palette or a sound is stored first and counts itself. */
static SmackData smackfile_TakeSized(SmackData *rest, size_t size, size_t prefix)
{
    SmackData taken;

    if (size < prefix)
        size = prefix;
    smackfile_Take(rest, prefix);
    taken = smackfile_Take(rest, size - prefix);
    return taken;
}

static void smackfile_TakeSound(SmackData *rest, const SmackTrack *track, SmackSound *sound)
{
    SmackData packet = smackfile_TakeSized(rest, smackfile_GetNumber(rest->data), 4);

    if (packet.size > 4) {
        uint32_t size = smackfile_GetNumber(packet.data);

        smackfile_Take(&packet, 4);
        sound->packet = packet;
        sound->count = (int)(size > MAX_PACKET ? 0 : track->isWide ? size / 2 : size);
    }
}

void SMACKFILE_ReadFrame(SmackFile *file, int index, SmackFrame *frame)
{
    SmackEntry *entry = &file->entries[index];
    SmackData rest = {file->buffer, 0};
    int i;

    memset(frame, 0, sizeof(*frame));
    if (!fseek(file->stream, entry->offset, SEEK_SET)
        && fread(file->buffer, 1, entry->size, file->stream) == entry->size)
        rest.size = entry->size;
    if (entry->contents & CONTENTS_PALETTE && rest.size >= 1)
        frame->palette = smackfile_TakeSized(&rest, rest.data[0] * 4, 1);
    for (i = 0; i < SMACKFILE_TRACKS; i++) {
        if (entry->contents & CONTENTS_TRACK << i && rest.size >= 4)
            smackfile_TakeSound(&rest, &file->tracks[i], &frame->sounds[i]);
    }
    frame->video = rest;
}
