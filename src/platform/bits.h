#pragma once

#include <stddef.h>
#include <stdint.h>

/* Reads bits from the lowest to the highest in every byte. Past the end of the data all bits are zero. */
typedef struct {
    const uint8_t *next;
    const uint8_t *end;
    uint64_t cache;
    int cached;
    int missing;
} BitReader;

static inline void BITS_Init(BitReader *reader, const uint8_t *data, size_t size)
{
    reader->next = data;
    reader->end = data + size;
    reader->cache = 0;
    reader->cached = 0;
    reader->missing = 0;
}

static inline uint32_t BITS_Read(BitReader *reader, int count)
{
    uint32_t value;

    while (reader->cached < count) {
        if (reader->next < reader->end)
            reader->cache |= (uint64_t)*reader->next++ << reader->cached;
        else
            reader->missing += 8;
        reader->cached += 8;
    }
    value = (uint32_t)(reader->cache & (((uint64_t)1 << count) - 1));
    reader->cache >>= count;
    reader->cached -= count;
    return value;
}

static inline int BITS_IsPastEnd(const BitReader *reader)
{
    return reader->missing > reader->cached;
}

static inline size_t BITS_CountLeft(const BitReader *reader)
{
    return (size_t)(reader->end - reader->next) * 8
        + (reader->cached > reader->missing ? reader->cached - reader->missing : 0);
}
