#include "launcher/import.h"

#include <SDL3/SDL.h>

#include "launcher/sha256.h"
#include "launcher/sources.h"

#define PATH_SIZE 4096
#define CHUNK_SIZE 0x40000

/* Another source can make up for the results before COPY_DONE. */
typedef enum {
    COPY_NOT_FOUND,
    COPY_WRONG,
    COPY_UNREADABLE,
    COPY_DONE,
    COPY_NOT_SAVED,
    COPY_CANCELLED
} CopyResult;

struct Import {
    char *directory;
    char *record;
    char **paths;
    int pathCount;
    Sources *sources;
    CopyResult *installed;
    uint8_t *chunk;
    uint64_t size;
    uint64_t done;
    SDL_Thread *thread;
    SDL_Mutex *lock;
    SDL_AtomicInt isCancelled;
    ImportStatus status;
};

/* Losing read access does not change a file's modification time. */
static const GameFile *import_MakeRecord(const char *directory, char record[SHA256_TEXT_SIZE])
{
    char line[PATH_SIZE];
    uint8_t hash[SHA256_SIZE];
    Sha256 sha;
    int i;

    SHA256_Start(&sha);
    for (i = 0; i < GAMEFILES_count; i++) {
        const GameFile *file = &GAMEFILES_list[i];
        SDL_PathInfo info;
        SDL_IOStream *stream;

        SDL_snprintf(line, sizeof(line), "%s/%s", directory, file->path);
        if (!SDL_GetPathInfo(line, &info) || info.type != SDL_PATHTYPE_FILE || info.size != file->size)
            return file;
        stream = SDL_IOFromFile(line, "rb");
        if (!stream)
            return file;
        SDL_CloseIO(stream);
        SHA256_Add(&sha, line, SDL_strlen(line) + 1);
        SHA256_Add(&sha, &info.size, sizeof(info.size));
        SHA256_Add(&sha, &info.create_time, sizeof(info.create_time));
        SHA256_Add(&sha, &info.modify_time, sizeof(info.modify_time));
    }
    SHA256_Finish(&sha, hash);
    SHA256_ToText(hash, record);
    return NULL;
}

int IMPORT_IsNeeded(const char *directory, const char *record)
{
    char expected[SHA256_TEXT_SIZE];
    size_t size;
    SDL_PathInfo info;
    char *found;
    int isEqual;

    if (!SDL_GetPathInfo(record, &info) || info.type != SDL_PATHTYPE_FILE || info.size != sizeof(expected) - 1)
        return 1;
    found = SDL_LoadFile(record, &size);
    isEqual = found && size == sizeof(expected) - 1 && !import_MakeRecord(directory, expected)
        && !SDL_strcmp(found, expected);
    SDL_free(found);
    return !isEqual;
}

static void import_SetDone(Import *import, uint64_t done)
{
    SDL_LockMutex(import->lock);
    import->done = done;
    import->status.progress = import->size ? (float)import->done / import->size : 0;
    SDL_UnlockMutex(import->lock);
}

static void import_SetState(Import *import, ImportState state)
{
    SDL_LockMutex(import->lock);
    import->status.state = state;
    SDL_UnlockMutex(import->lock);
}

static int import_Write(SDL_IOStream *out, const uint8_t *data, size_t size)
{
    while (size) {
        size_t count = SDL_WriteIO(out, data, size);

        if (!count)
            return 0;
        data += count;
        size -= count;
    }
    return 1;
}

/* Reads a file and compares it with its checksum, and copies it on the way unless there is nowhere to put it. */
static CopyResult import_Transfer(Import *import, SDL_IOStream *in, SDL_IOStream *out, const GameFile *file)
{
    uint8_t hash[SHA256_SIZE];
    size_t left = file->size;
    Sha256 sha;

    SHA256_Start(&sha);
    while (left) {
        size_t size = SDL_min(left, CHUNK_SIZE);

        if (SDL_GetAtomicInt(&import->isCancelled))
            return COPY_CANCELLED;
        if (SDL_ReadIO(in, import->chunk, size) < size)
            return COPY_UNREADABLE;
        if (out && !import_Write(out, import->chunk, size))
            return COPY_NOT_SAVED;
        SHA256_Add(&sha, import->chunk, size);
        import_SetDone(import, import->done + size);
        left -= size;
    }
    SHA256_Finish(&sha, hash);
    return GAMEFILES_IsRight(file, hash) ? COPY_DONE : COPY_WRONG;
}

static CopyResult import_FailToSave(Import *import)
{
    SDL_LockMutex(import->lock);
    SDL_strlcpy(import->status.error, SDL_GetError(), sizeof(import->status.error));
    SDL_UnlockMutex(import->lock);
    return COPY_NOT_SAVED;
}

/* The file gets its right name when all of it is in place, so an interrupted copy is never taken for a whole one. */
static CopyResult import_Copy(Import *import, SDL_IOStream *in, const GameFile *file)
{
    char path[PATH_SIZE];
    char partial[PATH_SIZE];
    SDL_IOStream *out;
    CopyResult result;

    SDL_snprintf(path, sizeof(path), "%s/%s", import->directory, file->path);
    *SDL_strrchr(path, '/') = '\0';
    if (!SDL_CreateDirectory(path))
        return import_FailToSave(import);
    SDL_snprintf(path, sizeof(path), "%s/%s", import->directory, file->path);
    SDL_snprintf(partial, sizeof(partial), "%s.part", path);
    out = SDL_IOFromFile(partial, "wb");
    if (!out)
        return import_FailToSave(import);
    result = import_Transfer(import, in, out, file);
    if (result == COPY_NOT_SAVED)
        import_FailToSave(import);
    if (!SDL_CloseIO(out) && result == COPY_DONE)
        result = import_FailToSave(import);
    if (result == COPY_DONE && !SDL_RenamePath(partial, path))
        result = import_FailToSave(import);
    if (result != COPY_DONE)
        SDL_RemovePath(partial);
    return result;
}

/* Tries every source until one has the file in good condition. */
static CopyResult import_Fetch(Import *import, const GameFile *file)
{
    uint64_t done = import->done;
    CopyResult best = COPY_NOT_FOUND;
    int i;

    for (i = 0; i < SOURCES_GetCount(import->sources) && best < COPY_DONE; i++) {
        SDL_IOStream *stream = SOURCES_Open(import->sources, i, file);
        CopyResult result = COPY_WRONG;

        if (!stream)
            continue;
        if (SDL_GetIOSize(stream) == file->size)
            result = import_Copy(import, stream, file);
        SDL_CloseIO(stream);
        if (result != COPY_DONE)
            import_SetDone(import, done);
        best = SDL_max(best, result);
    }
    return best;
}

/* Remembers what went wrong. Returns whether to go on with the next file. */
static int import_AddResult(Import *import, const GameFile *file, CopyResult result)
{
    ImportStatus *status = &import->status;

    SDL_LockMutex(import->lock);
    if (result == COPY_DONE)
        status->verified[GAMEFILES_GetDisc(file) - 1]++;
    else if (result < COPY_DONE)
        status->missing[GAMEFILES_GetDisc(file) - 1]++;
    if (result == COPY_WRONG)
        status->wrong = file;
    else if (result == COPY_UNREADABLE)
        status->unreadable = file;
    else if (result == COPY_NOT_SAVED)
        status->state = IMPORT_NOT_SAVED;
    else if (result == COPY_CANCELLED)
        status->state = IMPORT_CANCELLED;
    SDL_UnlockMutex(import->lock);
    return result <= COPY_DONE;
}

static void import_WriteRecord(Import *import)
{
    char record[SHA256_TEXT_SIZE];
    const GameFile *unreadable = import_MakeRecord(import->directory, record);

    if (unreadable)
        import_AddResult(import, unreadable, COPY_UNREADABLE);
    else if (!SDL_SaveFile(import->record, record, SDL_strlen(record)))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Kontrollen må gjentas neste gang. (%s)", SDL_GetError());
}

/* Keep the old file until a replacement has passed the check. */
static int import_Check(Import *import)
{
    int i;

    import->size = 0;
    for (i = 0; i < GAMEFILES_count; i++) {
        if (GAMEFILES_IsInstalled(import->directory, &GAMEFILES_list[i]))
            import->size += GAMEFILES_list[i].size;
    }
    for (i = 0; i < GAMEFILES_count; i++) {
        const GameFile *file = &GAMEFILES_list[i];
        char path[PATH_SIZE];
        CopyResult result = COPY_UNREADABLE;
        SDL_IOStream *stream;

        if (!GAMEFILES_IsInstalled(import->directory, file))
            continue;
        SDL_snprintf(path, sizeof(path), "%s/%s", import->directory, file->path);
        stream = SDL_IOFromFile(path, "rb");
        if (stream) {
            result = import_Transfer(import, stream, NULL, file);
            SDL_CloseIO(stream);
        }
        if (result == COPY_DONE || result == COPY_CANCELLED) {
            if (!import_AddResult(import, file, result))
                return 0;
        }
        import->installed[i] = result;
    }
    return 1;
}

static void import_FindSources(Import *import)
{
    int i;

    for (i = 0; i < import->pathCount; i++)
        SOURCES_Add(import->sources, import->paths[i]);
    SDL_LockMutex(import->lock);
    import->status.hasFoundFiles = SOURCES_GetCount(import->sources) > 0;
    SDL_strlcpy(import->status.archive, SOURCES_GetArchive(import->sources), IMPORT_NAME_SIZE);
    SDL_strlcpy(import->status.brokenImage, SOURCES_GetBrokenImage(import->sources), IMPORT_NAME_SIZE);
    SDL_UnlockMutex(import->lock);
}

static int import_IsAvailable(const Import *import, const GameFile *file)
{
    SDL_IOStream *stream = NULL;
    int i;

    for (i = 0; i < SOURCES_GetCount(import->sources) && !stream; i++)
        stream = SOURCES_Open(import->sources, i, file);
    if (!stream)
        return 0;
    SDL_CloseIO(stream);
    return 1;
}

static int import_CopyMissing(Import *import)
{
    int i;

    import->size = 0;
    for (i = 0; i < GAMEFILES_count; i++) {
        const GameFile *file = &GAMEFILES_list[i];

        if (import->installed[i] != COPY_DONE && import_IsAvailable(import, file))
            import->size += file->size;
    }
    import_SetDone(import, 0);
    for (i = 0; i < GAMEFILES_count; i++) {
        const GameFile *file = &GAMEFILES_list[i];
        CopyResult result;

        if (import->installed[i] == COPY_DONE)
            continue;
        result = import_Fetch(import, file);
        if (!import_AddResult(import, file, SDL_max(result, import->installed[i])))
            return 0;
    }
    return 1;
}

static int SDLCALL import_Run(void *data)
{
    Import *import = data;

    if (IMPORT_IsNeeded(import->directory, import->record)) {
        if (!import_Check(import))
            return 0;
        import_SetState(import, IMPORT_COPYING);
        import_FindSources(import);
        if (!import_CopyMissing(import))
            return 0;
        if (!import->status.missing[0] && !import->status.missing[1] && !SDL_GetAtomicInt(&import->isCancelled))
            import_WriteRecord(import);
    }
    import_SetState(import, SDL_GetAtomicInt(&import->isCancelled) ? IMPORT_CANCELLED : IMPORT_DONE);
    return 0;
}

Import *IMPORT_Start(const char *const *paths, int count, const char *directory, const char *record)
{
    Import *import = SDL_calloc(1, sizeof(*import));
    int i;

    if (!import)
        return NULL;
    import->directory = SDL_strdup(directory);
    import->record = SDL_strdup(record);
    import->installed = SDL_calloc(GAMEFILES_count, sizeof(*import->installed));
    import->paths = SDL_calloc(count + 1, sizeof(*import->paths));
    import->chunk = SDL_malloc(CHUNK_SIZE);
    import->sources = SOURCES_Create(&import->isCancelled);
    import->lock = SDL_CreateMutex();
    for (i = 0; import->paths && i < count; i++) {
        import->paths[i] = SDL_strdup(paths[i]);
        if (!import->paths[i])
            break;
        import->pathCount++;
    }
    if (import->directory && import->record && import->installed && import->pathCount == count && import->chunk
        && import->sources && import->lock)
        import->thread = SDL_CreateThread(import_Run, "import", import);
    if (!import->thread) {
        IMPORT_Close(import);
        return NULL;
    }
    return import;
}

void IMPORT_GetStatus(Import *import, ImportStatus *status)
{
    SDL_LockMutex(import->lock);
    *status = import->status;
    SDL_UnlockMutex(import->lock);
}

void IMPORT_Cancel(Import *import)
{
    SDL_SetAtomicInt(&import->isCancelled, 1);
}

void IMPORT_Close(Import *import)
{
    int i;

    if (import->thread)
        SDL_WaitThread(import->thread, NULL);
    if (import->sources)
        SOURCES_Destroy(import->sources);
    for (i = 0; i < import->pathCount; i++)
        SDL_free(import->paths[i]);
    SDL_free(import->paths);
    SDL_free(import->installed);
    SDL_free(import->directory);
    SDL_free(import->record);
    SDL_free(import->chunk);
    SDL_DestroyMutex(import->lock);
    SDL_free(import);
}

static void import_DescribeMissing(const ImportStatus *status, char *text, size_t size)
{
    int first = status->missing[0];
    int second = status->missing[1];

    if (first && second)
        SDL_snprintf(text, size, "Det mangler fortsatt %d filer fra CD 1 og %d fra CD 2.", first, second);
    else
        SDL_snprintf(text, size, "CD %d er på plass. Nå mangler bare CD %d.", first ? 2 : 1, first ? 1 : 2);
}

int IMPORT_IsReady(const ImportStatus *status)
{
    return status->state == IMPORT_DONE && !status->missing[0] && !status->missing[1];
}

int IMPORT_HasFailed(const ImportStatus *status)
{
    return status->state != IMPORT_DONE || status->unreadable || status->wrong || !status->hasFoundFiles;
}

void IMPORT_Describe(const ImportStatus *status, const char *directory, char *text, size_t size)
{
    if (status->state == IMPORT_NOT_SAVED)
        SDL_snprintf(text, size, "Filene kunne ikke lagres i %s. Sjekk skrivetilgang og ledig plass (1,1 GB). (%s)",
            directory, status->error);
    else if (status->state == IMPORT_CANCELLED)
        SDL_strlcpy(text, "Avbrutt. Filene som er på plass, blir liggende.", size);
    else if (IMPORT_IsReady(status))
        SDL_strlcpy(text, "Alle spillfilene er på plass.", size);
    else if (status->unreadable)
        SDL_snprintf(text, size, "%s kunne ikke leses. Sjekk lesetilgangen, CD-en eller diskavbildningen.",
            status->unreadable->path);
    else if (status->wrong)
        SDL_snprintf(text, size,
            "%s er skadet eller fra en annen utgave. Programmet trenger den norske gullutgaven fra 2002.",
            status->wrong->path);
    else if (status->hasFoundFiles)
        import_DescribeMissing(status, text, size);
    else if (*status->archive)
        SDL_snprintf(text, size, "%s er pakket. Pakk den ut, og velg mappa du pakket den ut i.", status->archive);
    else if (*status->brokenImage)
        SDL_snprintf(text, size, "%s kan ikke leses som en CD. Den er kanskje ikke lastet helt ned.",
            status->brokenImage);
    else
        SDL_strlcpy(text, "Fant ingen spillfiler der.", size);
}
