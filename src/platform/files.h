#pragma once

#include <stddef.h>

/* Chess and draughts use C: for their logs. It maps to the same directory as U:. */
#define FILES_GAME_DRIVE "G:"
#define FILES_USER_DRIVE "U:"

/* The directories are in UTF-8. */
void FILES_SetDirectories(const char *game, const char *user);

/* Joins a path to a directory, both in UTF-8. Files are found no matter how their letters are cased. */
int FILES_Find(const char *directory, const char *path, char *result, size_t size);

/* Turns a path the game uses into a real one. */
int FILES_Resolve(const char *path, char *result, size_t size);

int FILES_SaveSettings(const char *path, const char *text);

/* Publish a complete temporary file, replacing a previous save if there is one. */
int FILES_Replace(const char *from, const char *to);
