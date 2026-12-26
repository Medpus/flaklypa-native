#pragma once

#include <SDL3/SDL.h>

#include "launcher/gamefiles.h"

/* A known game file, or an image of a CD when file is NULL. Names from the archive are for display only. */
typedef struct {
    const GameFile *file;
    const char *name;
    uint64_t size;
    SDL_IOStream *stream;
} PackedEntry;

typedef int (*PackedVisitor)(void *data, const PackedEntry *entry);

/* The visitor may read the current entry or leave it untouched to just count its size. */
void PACKED_Visit(const char *path, SDL_AtomicInt *isCancelled, PackedVisitor visit, void *data, char *problem,
    size_t size);
