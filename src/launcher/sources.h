#pragma once

#include <SDL3/SDL.h>

#include "launcher/disc.h"
#include "launcher/gamefiles.h"

#define SOURCES_PROBLEM_SIZE 640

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

SDL_IOStream *SOURCES_OpenOnDisc(Disc *disc, const GameFile *file);

/* The caller unpacks archives after checking the space they need. */
const char *SOURCES_GetArchive(const Sources *sources, int index);
const char *SOURCES_GetProblem(const Sources *sources);
