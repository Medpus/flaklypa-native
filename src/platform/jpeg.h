#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Writes 24-bit pixels in Windows order, the bottom row first, as a JPEG. */
int JPEG_Write(FILE *file, int width, int height, ptrdiff_t pitch, const uint8_t *bits, int quality);

int jpg_save(char *path, int width, int height, int widthBytes, void *bits, int quality);
