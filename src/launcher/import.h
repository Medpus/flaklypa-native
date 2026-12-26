#pragma once

#include "launcher/gamefiles.h"

#define IMPORT_NAME_SIZE 256

/* Puts the files of the game in place. Those that are there already are compared with their checksums, unless nothing
   has changed since the last time, and the rest are copied from the places the user has chosen. Files that have been
   copied are kept, so the CDs can be given one at a time. */
typedef struct Import Import;

typedef enum {
    IMPORT_CHECKING,
    IMPORT_COPYING,
    IMPORT_DONE,
    IMPORT_CANCELLED,
    IMPORT_NOT_SAVED
} ImportState;

typedef struct {
    ImportState state;
    float progress;
    int hasFoundFiles;
    int missing[2];
    int verified[2];

    /* A file that could not be read, and one that is damaged or belongs to another edition of the game */
    const GameFile *unreadable;
    const GameFile *wrong;

    /* An archive, and an image that is not a CD, among what the user chose */
    char archive[IMPORT_NAME_SIZE];
    char brokenImage[IMPORT_NAME_SIZE];

    /* What the system said when a file could not be saved */
    char error[IMPORT_NAME_SIZE];
} ImportStatus;

/* Tells whether files are missing or have changed. The record is the file that remembers how they were. */
int IMPORT_IsNeeded(const char *directory, const char *record);

Import *IMPORT_Start(const char *const *paths, int count, const char *directory, const char *record);
void IMPORT_GetStatus(Import *import, ImportStatus *status);
void IMPORT_Cancel(Import *import);

/* Waits for the work to end and frees what it used. */
void IMPORT_Close(Import *import);

/* Every file was verified or came from an unchanged installation. */
int IMPORT_IsReady(const ImportStatus *status);

/* Tells whether something was wrong with what the user chose, or with saving it. */
int IMPORT_HasFailed(const ImportStatus *status);

/* Tells the user how it went. */
void IMPORT_Describe(const ImportStatus *status, const char *directory, char *text, size_t size);
