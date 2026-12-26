#pragma once

#include <SDL3/SDL.h>

#include "launcher/gamefiles.h"

/* Finds the files of the game in the places the user has chosen: the CDs, images of them, or directories that hold
   either of these or an installed game. */
typedef struct Sources Sources;

/* The search ends early when the flag is set. */
Sources *SOURCES_Create(SDL_AtomicInt *isCancelled);
void SOURCES_Destroy(Sources *sources);
void SOURCES_Add(Sources *sources, const char *path);
int SOURCES_GetCount(const Sources *sources);

/* Opens a file from one of the sources. Returns NULL if it is not there. */
SDL_IOStream *SOURCES_Open(const Sources *sources, int source, const GameFile *file);

/* The names of an archive and of an image that is not a CD among what the user chose, or empty */
const char *SOURCES_GetArchive(const Sources *sources);
const char *SOURCES_GetBrokenImage(const Sources *sources);
