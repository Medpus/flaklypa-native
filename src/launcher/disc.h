#pragma once

#include <SDL3/SDL.h>

/* A copy of a CD in a file: ISO, BIN, IMG or MDF. The CUE, CCD or MDS file next to one will also do. */
typedef struct Disc Disc;

int DISC_IsImageName(const char *path);
Disc *DISC_Open(const char *path);
void DISC_Close(Disc *disc);

/* Opens a file on the disc, such as "data/yard.bin". Letters can be cased in any way. Returns NULL if it is not there.
 */
SDL_IOStream *DISC_OpenFile(Disc *disc, const char *name);
