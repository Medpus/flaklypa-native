#include "platform/smackaudio.h"

#include <string.h>

#include "platform/smacktree.h"

#define MAX_TREES 4

typedef struct {
    int channels;
    int isWide;
    int treeCount;
    Tree trees[MAX_TREES];
    int levels[2];
} Deltas;

static int smackaudio_LoadTrees(Deltas *deltas, BitReader *bits)
{
    int count = deltas->channels * (deltas->isWide ? 2 : 1);

    while (deltas->treeCount < count) {
        if (!TREE_Load(&deltas->trees[deltas->treeCount++], bits))
            return 0;
    }
    return 1;
}

static void smackaudio_LoadLevels(Deltas *deltas, BitReader *bits)
{
    int channel;

    for (channel = deltas->channels - 1; channel >= 0; channel--) {
        deltas->levels[channel] = BITS_Read(bits, 8);
        if (deltas->isWide)
            deltas->levels[channel] = deltas->levels[channel] << 8 | BITS_Read(bits, 8);
    }
}

static int16_t smackaudio_GetLevel(const Deltas *deltas, int channel)
{
    if (deltas->isWide)
        return (int16_t)deltas->levels[channel];
    return (int16_t)(((deltas->levels[channel] & 0xff) - 128) * 256);
}

static void smackaudio_Advance(Deltas *deltas, BitReader *bits, int channel)
{
    if (deltas->isWide) {
        int change = TREE_Read(&deltas->trees[channel * 2], bits);

        change |= TREE_Read(&deltas->trees[channel * 2 + 1], bits) << 8;
        deltas->levels[channel] += change;
    } else {
        deltas->levels[channel] += TREE_Read(&deltas->trees[channel], bits);
    }
}

void SMACKAUDIO_Decode(const uint8_t *data, size_t size, int16_t *samples, int count)
{
    Deltas deltas = {0};
    BitReader bits;
    int i;

    memset(samples, 0, count * sizeof(*samples));
    BITS_Init(&bits, data, size);
    if (!BITS_Read(&bits, 1))
        return;
    deltas.channels = BITS_Read(&bits, 1) + 1;
    deltas.isWide = BITS_Read(&bits, 1);
    if (smackaudio_LoadTrees(&deltas, &bits)) {
        smackaudio_LoadLevels(&deltas, &bits);
        for (i = 0; i < count && !BITS_IsPastEnd(&bits); i++) {
            int channel = i % deltas.channels;

            if (i >= deltas.channels)
                smackaudio_Advance(&deltas, &bits, channel);
            samples[i] = smackaudio_GetLevel(&deltas, channel);
        }
    }
    for (i = 0; i < deltas.treeCount; i++)
        TREE_Free(&deltas.trees[i]);
}
