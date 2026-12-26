#pragma once

#include <stddef.h>
#include <stdio.h>

/* Back up valid profiles and restore or set aside damaged ones. Return zero if the game cannot safely read
 * the directory. On success text can still contain a warning about a recovery or a missing backup. */
int PROFILES_Check(const char *directory, char *text, size_t size);

/* Keep a removed profile without overwriting an earlier one with the same name. */
int PROFILES_Remove(const char *path);

/* Save all the changes for one game action together. Paths here are in the game's character set. */
FILE *PROFILES_BeginSave(const char *path);
int PROFILES_EndSave(const char *path, FILE *file, int complete);
