#pragma once

#include <SDL3/SDL.h>

/* A copy of a CD in a file: ISO, BIN, IMG or MDF. The CUE, CCD or MDS file next to one will also do. */
typedef struct Disc Disc;

int DISC_IsDataName(const char *path);
int DISC_IsImageName(const char *path);
int DISC_IsInstallerLayout(const char *name, Uint64 size);
/* If the companion of a sheet is missing, returns its name in missing. */
Disc *DISC_Open(const char *path, char *missing, size_t size);
/* Takes ownership of the stream even if it is not a CD. */
Disc *DISC_OpenStream(SDL_IOStream *image);
void DISC_Close(Disc *disc);

/* Opens a file on the disc, such as "data/yard.bin". Letters can be cased in any way. Returns NULL if it is not there.
 */
SDL_IOStream *DISC_OpenFile(Disc *disc, const char *name);
