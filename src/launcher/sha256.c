#include "launcher/sha256.h"

#include <stdio.h>
#include <string.h>

#define ROTATE(x, n) ((x) >> (n) | (x) << (32 - (n)))

static const uint32_t constants[64] = {0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7,
    0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
    0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c,
    0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

void SHA256_Start(Sha256 *hash)
{
    static const uint32_t start[8] = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

    memcpy(hash->state, start, sizeof(start));
    hash->length = 0;
}

static void sha256_AddBlock(uint32_t state[8], const uint8_t *block)
{
    uint32_t words[64];
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
    int i;

    for (i = 0; i < 16; i++, block += 4)
        words[i] = (uint32_t)block[0] << 24 | (uint32_t)block[1] << 16 | (uint32_t)block[2] << 8 | block[3];
    for (; i < 64; i++) {
        uint32_t x = words[i - 15], y = words[i - 2];

        words[i] = words[i - 16] + (ROTATE(x, 7) ^ ROTATE(x, 18) ^ x >> 3) + words[i - 7]
            + (ROTATE(y, 17) ^ ROTATE(y, 19) ^ y >> 10);
    }
    for (i = 0; i < 64; i++) {
        uint32_t first =
            h + (ROTATE(e, 6) ^ ROTATE(e, 11) ^ ROTATE(e, 25)) + ((e & f) ^ (~e & g)) + constants[i] + words[i];
        uint32_t second = (ROTATE(a, 2) ^ ROTATE(a, 13) ^ ROTATE(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));

        h = g;
        g = f;
        f = e;
        e = d + first;
        d = c;
        c = b;
        b = a;
        a = first + second;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

void SHA256_Add(Sha256 *hash, const void *data, size_t size)
{
    const uint8_t *bytes = data;
    size_t used = hash->length % sizeof(hash->block);

    hash->length += size;
    if (used) {
        size_t rest = sizeof(hash->block) - used;

        if (size < rest) {
            memcpy(hash->block + used, bytes, size);
            return;
        }
        memcpy(hash->block + used, bytes, rest);
        sha256_AddBlock(hash->state, hash->block);
        bytes += rest;
        size -= rest;
    }
    for (; size >= sizeof(hash->block); size -= sizeof(hash->block), bytes += sizeof(hash->block))
        sha256_AddBlock(hash->state, bytes);
    memcpy(hash->block, bytes, size);
}

void SHA256_Finish(Sha256 *hash, uint8_t result[SHA256_SIZE])
{
    static const uint8_t padding[64] = {0x80};
    uint64_t bits = hash->length * 8;
    uint8_t length[8];
    int i;

    for (i = 0; i < 8; i++)
        length[i] = (uint8_t)(bits >> (56 - 8 * i));
    SHA256_Add(hash, padding, 1 + (119 - hash->length % 64) % 64);
    SHA256_Add(hash, length, sizeof(length));
    for (i = 0; i < SHA256_SIZE; i++)
        result[i] = (uint8_t)(hash->state[i / 4] >> (24 - 8 * (i % 4)));
}

void SHA256_ToText(const uint8_t hash[SHA256_SIZE], char text[SHA256_TEXT_SIZE])
{
    int i;

    for (i = 0; i < SHA256_SIZE; i++)
        sprintf(text + i * 2, "%02x", hash[i]);
}
