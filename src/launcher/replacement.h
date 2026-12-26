#pragma once

#define REPLACEMENT_PATH_SIZE 4096

/* The old game stays playable while the new CDs are being copied and checked. */
typedef struct {
    const char *game;
    char incoming[REPLACEMENT_PATH_SIZE];
    char previous[REPLACEMENT_PATH_SIZE];
    char marker[REPLACEMENT_PATH_SIZE];
} Replacement;

/* Call after locking the data directory, even for a command-line import. */
int REPLACEMENT_Recover(Replacement *files, const char *game);
int REPLACEMENT_Begin(Replacement *files);
int REPLACEMENT_Commit(Replacement *files, const char *record);
void REPLACEMENT_Discard(Replacement *files);
