#pragma once

#include <stddef.h>
#include <stdint.h>

#define GAMEFILES_PATH_SIZE 64

/* One of the files that the game reads. The directories are named as the installer of the game named them. */
typedef struct {
    const char *path;
    uint32_t size;
    const char *hash;
} GameFile;

extern const GameFile GAMEFILES_list[];
extern const int GAMEFILES_count;

typedef struct {
    const GameFile *files;
    int count;
    int discs;
} GameEdition;

extern const GameEdition GAMEFILES_gold;
extern const GameEdition GAMEFILES_original;

const GameEdition *GAMEFILES_GetEdition(const char *directory);
const GameFile *GAMEFILES_Find(const GameEdition *edition, const char *path);

/* The disc that holds the file, 1 or 2 */
int GAMEFILES_GetDisc(const GameEdition *edition, const GameFile *file);

/* The files are in other directories on the discs, such as lang1/chess.bin for Language1/no/chess.bin. */
void GAMEFILES_GetPathOnDisc(const GameFile *file, char path[GAMEFILES_PATH_SIZE]);

/* Compares a SHA-256 checksum with the ones the file can have. */
int GAMEFILES_IsRight(const GameFile *file, const uint8_t *hash);

/* Whether a directory holds the file, going by its size */
int GAMEFILES_IsInstalled(const char *directory, const GameFile *file);

/* The number of files that are missing from a disc, or from both when the disc is 0 */
int GAMEFILES_CountMissing(const GameEdition *edition, const char *directory, int disc);
