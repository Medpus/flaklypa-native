#include "platform/jpeg.h"

#include <stdlib.h>

#include "platform/crt.h"
#include "platform/files.h"
#include "platform/windows.h"

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

#define COLOR_BYTES 3
#define MAX_JPEG_SIZE 0xffff

typedef struct {
    FILE *file;
    int hasFailed;
} Output;

static void jpeg_Store(void *context, void *data, int size)
{
    Output *output = context;

    if (fwrite(data, 1, size, output->file) != (size_t)size)
        output->hasFailed = 1;
}

/* A negative pitch goes from the top row downwards in memory order. */
int JPEG_Write(FILE *file, int width, int height, ptrdiff_t pitch, const uint8_t *bits, int quality)
{
    Output output = {file, 0};
    uint8_t *pixels, *to;
    int x, y, isWritten;

    if (!file || !bits || width <= 0 || height <= 0 || width > MAX_JPEG_SIZE || height > MAX_JPEG_SIZE
        || (pitch > -width * COLOR_BYTES && pitch < width * COLOR_BYTES))
        return 0;
    pixels = malloc((size_t)width * height * COLOR_BYTES);
    if (!pixels)
        return 0;
    to = pixels;
    /* Top row first, and red before blue. */
    for (y = height - 1; y >= 0; y--) {
        const uint8_t *from = bits + y * pitch;

        for (x = 0; x < width; x++, from += COLOR_BYTES, to += COLOR_BYTES) {
            to[0] = from[2];
            to[1] = from[1];
            to[2] = from[0];
        }
    }
    isWritten = stbi_write_jpg_to_func(jpeg_Store, &output, width, height, COLOR_BYTES, pixels, quality);
    free(pixels);
    return isWritten && !output.hasFailed;
}

int jpg_save(char *path, int width, int height, int widthBytes, void *bits, int quality)
{
    char temporary[MAX_PATH];
    FILE *file;
    int isSaved;

    if (!bits || width <= 0 || height <= 0 || widthBytes / COLOR_BYTES < width
        || strlen(path) + sizeof(".tmp") > sizeof(temporary))
        return 0;
    sprintf(temporary, "%s.tmp", path);
    file = fopen(temporary, "wbx");
    if (!file)
        return 0;
    isSaved = JPEG_Write(file, width, height, widthBytes, bits, quality);
    if (!fclose(file) && isSaved && FILES_Replace(temporary, path))
        return 1;
    remove(temporary);
    return 0;
}
