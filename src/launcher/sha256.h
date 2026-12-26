#pragma once

#include <stddef.h>
#include <stdint.h>

#define SHA256_SIZE 32
#define SHA256_TEXT_SIZE (SHA256_SIZE * 2 + 1)

typedef struct {
    uint32_t state[8];
    uint64_t length;
    uint8_t block[64];
} Sha256;

void SHA256_Start(Sha256 *hash);
void SHA256_Add(Sha256 *hash, const void *data, size_t size);
void SHA256_Finish(Sha256 *hash, uint8_t result[SHA256_SIZE]);
void SHA256_ToText(const uint8_t hash[SHA256_SIZE], char text[SHA256_TEXT_SIZE]);
