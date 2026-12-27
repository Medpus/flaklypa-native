#include "launcher/import.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

#include "launcher/packed.h"
#include "launcher/sha256.h"

#define PATH_SIZE 4096
#define CHUNK_SIZE 0x40000
#define PACKAGE_HEADER 12
#define ENTRY_NAME 260
#define ENTRY_HEADER (ENTRY_NAME + sizeof(uint32_t))
#define MEGABYTE 1000000
#define DEFAULT_BLOCK_SIZE 4096
#define MAX_IMAGES 8
#define MAX_UNPACK_SIZE (UINT64_C(3) << 30)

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
    const GameEdition *edition;
    int editionIdentified;
    CopyResult *installed;
    uint8_t *chunk;
    double progress;
    double progressPerByte;
    SDL_Thread *thread;
    SDL_Mutex *lock;
    SDL_AtomicInt isCancelled;
    ImportStatus status;
};

/* Losing read access does not change a file's modification time. */
static const GameFile *import_MakeRecord(const char *directory, char record[SHA256_TEXT_SIZE])
{
    const GameEdition *edition = GAMEFILES_GetEdition(directory);
    char line[PATH_SIZE];
    uint8_t hash[SHA256_SIZE];
    Sha256 sha;
    int i;

    SHA256_Start(&sha);
    for (i = 0; i < edition->count; i++) {
        const GameFile *file = &edition->files[i];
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

/* Retrying a damaged file must not move the bar backwards or finish it early. */
static void import_Advance(Import *import, size_t bytes)
{
    import->progress += bytes * import->progressPerByte;
    SDL_LockMutex(import->lock);
    import->status.progress = SDL_clamp((float)import->progress, import->status.progress, 0.99f);
    SDL_UnlockMutex(import->lock);
}

static void import_SetState(Import *import, ImportState state)
{
    SDL_LockMutex(import->lock);
    import->status.state = state;
    if (IMPORT_IsReady(&import->status))
        import->status.progress = 1.0f;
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

static CopyResult import_Stream(Import *import, SDL_IOStream *in, SDL_IOStream *out, size_t left, Sha256 *sha)
{
    while (left) {
        size_t size = SDL_min(left, CHUNK_SIZE);

        if (SDL_GetAtomicInt(&import->isCancelled))
            return COPY_CANCELLED;
        if (SDL_ReadIO(in, import->chunk, size) < size)
            return COPY_UNREADABLE;
        if (out && !import_Write(out, import->chunk, size))
            return COPY_NOT_SAVED;
        if (sha)
            SHA256_Add(sha, import->chunk, size);
        import_Advance(import, size);
        left -= size;
    }
    return COPY_DONE;
}

/* The CD versions differ in the unused bytes after each name in a DATA package. The game reads
   only up to the first zero. Keep the original bytes on disk and clear the padding only for hashing. */
static CopyResult import_Package(Import *import, SDL_IOStream *in, SDL_IOStream *out, size_t left, Sha256 *sha)
{
    uint32_t count;
    CopyResult result;

    if (left < PACKAGE_HEADER)
        return COPY_WRONG;
    result = import_Stream(import, in, out, PACKAGE_HEADER, sha);
    if (result != COPY_DONE)
        return result;
    if (SDL_memcmp(import->chunk, "DATA", 4))
        return COPY_WRONG;
    SDL_memcpy(&count, import->chunk + 8, sizeof(count));
    count = SDL_Swap32LE(count);
    left -= PACKAGE_HEADER;
    if (count > left / ENTRY_HEADER)
        return COPY_WRONG;
    while (count) {
        uint32_t size;
        size_t length;

        if (left < ENTRY_HEADER)
            return COPY_WRONG;
        result = import_Stream(import, in, out, ENTRY_HEADER, NULL);
        if (result != COPY_DONE)
            return result;
        left -= ENTRY_HEADER;
        length = SDL_strnlen((const char *)import->chunk, ENTRY_NAME);
        if (length == ENTRY_NAME)
            return COPY_WRONG;
        SDL_memset(import->chunk + length, 0, ENTRY_NAME - length);
        SHA256_Add(sha, import->chunk, ENTRY_HEADER);
        SDL_memcpy(&size, import->chunk + ENTRY_NAME, sizeof(size));
        size = SDL_Swap32LE(size);
        if (size > left)
            return COPY_WRONG;
        result = import_Stream(import, in, out, size, sha);
        if (result != COPY_DONE)
            return result;
        left -= size;
        count--;
    }
    return left ? COPY_WRONG : COPY_DONE;
}

/* Read and verify a game file, optionally copying it on the way. */
static CopyResult import_Transfer(Import *import, SDL_IOStream *in, SDL_IOStream *out, const GameFile *file)
{
    uint8_t hash[SHA256_SIZE];
    Sha256 sha;
    CopyResult result;
    double before = import->progress;

    SHA256_Start(&sha);
    if (SDL_strstr(file->path, ".bin"))
        result = import_Package(import, in, out, file->size, &sha);
    else
        result = import_Stream(import, in, out, file->size, &sha);
    if (result == COPY_DONE) {
        SHA256_Finish(&sha, hash);
        if (!GAMEFILES_IsRight(file, hash))
            result = COPY_WRONG;
    }
    if (result != COPY_DONE)
        import->progress = before;
    return result;
}

static CopyResult import_FailToSave(Import *import)
{
    SDL_LockMutex(import->lock);
    SDL_strlcpy(import->status.error, SDL_GetError(), sizeof(import->status.error));
    SDL_UnlockMutex(import->lock);
    return COPY_NOT_SAVED;
}

static uint64_t import_FreeSpace(const char *directory, uint64_t *block)
{
#ifdef _WIN32
    wchar_t *wide = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", directory, SDL_strlen(directory) + 1);
    ULARGE_INTEGER bytes;
    int found = wide && GetDiskFreeSpaceExW(wide, &bytes, NULL, NULL);

    if (found) {
        wchar_t volume[PATH_SIZE];
        DWORD sectors, bytesPerSector, freeClusters, clusters;

        if (GetVolumePathNameW(wide, volume, SDL_arraysize(volume))
            && GetDiskFreeSpaceW(volume, &sectors, &bytesPerSector, &freeClusters, &clusters))
            *block = (uint64_t)sectors * bytesPerSector;
    }
    SDL_free(wide);
    if (found)
        return bytes.QuadPart;
#else
    struct statvfs info;

    if (!statvfs(directory, &info)) {
        *block = info.f_frsize ? info.f_frsize : info.f_bsize;
        return (uint64_t)info.f_bavail * *block;
    }
#endif
    /* Some filesystems cannot report available space. Still check every write. */
    return UINT64_MAX;
}

static int import_HasSpace(Import *import, uint64_t needed, int files)
{
    uint64_t block = DEFAULT_BLOCK_SIZE;
    uint64_t available;

    if (!needed)
        return 1;
    if (!SDL_CreateDirectory(import->directory)) {
        import_FailToSave(import);
        import_SetState(import, IMPORT_NOT_SAVED);
        return 0;
    }
    available = import_FreeSpace(import->directory, &block);
    /* Each file occupies whole blocks. Allow for the last block, directories and the record. */
    needed += (files + 2) * 2 * block;
    if (available >= needed)
        return 1;
    SDL_LockMutex(import->lock);
    SDL_snprintf(import->status.problem, sizeof(import->status.problem),
        "For lite plass. Du trenger %u MB og har %u MB ledig.", (unsigned int)((needed + MEGABYTE - 1) / MEGABYTE),
        (unsigned int)(available / MEGABYTE));
    import->status.state = IMPORT_NO_SPACE;
    SDL_UnlockMutex(import->lock);
    return 0;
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
        status->verified[GAMEFILES_GetDisc(import->edition, file) - 1]++;
    else if (result < COPY_DONE)
        status->missing[GAMEFILES_GetDisc(import->edition, file) - 1]++;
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

const GameFile *IMPORT_SaveRecord(const char *directory, const char *path)
{
    char record[SHA256_TEXT_SIZE];
    const GameFile *unreadable = import_MakeRecord(directory, record);

    if (!unreadable && path && !SDL_SaveFile(path, record, SDL_strlen(record)))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Kontrollen må gjentas neste gang. (%s)", SDL_GetError());
    return unreadable;
}

/* Keep the old file until a replacement has passed the check. */
static int import_Check(Import *import, uint64_t remainingImages)
{
    uint64_t total = remainingImages;
    int i;

    /* Each game file counts once, whether verified in place or copied from a CD. */
    for (i = 0; i < import->edition->count; i++)
        total += import->edition->files[i].size;
    import->progressPerByte = (1.0 - import->progress) / total;
    for (i = 0; i < import->edition->count; i++) {
        const GameFile *file = &import->edition->files[i];
        char path[PATH_SIZE];
        CopyResult result = COPY_UNREADABLE;
        SDL_IOStream *stream;

        import->installed[i] = COPY_NOT_FOUND;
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

static int import_IdentifyEntry(void *data, const PackedEntry *entry)
{
    if (entry->file)
        SOURCES_Match(data, entry->file, entry->size);
    return 1;
}

static void import_SetEdition(Import *import, const GameEdition *edition)
{
    import->edition = edition;
    SDL_LockMutex(import->lock);
    import->status.edition = edition;
    SDL_zeroa(import->status.verified);
    SDL_UnlockMutex(import->lock);
}

static void import_FindSources(Import *import)
{
    const GameEdition *edition;
    const char *path;
    int i;

    for (i = 0; i < import->pathCount; i++)
        SOURCES_Add(import->sources, import->paths[i]);
    for (i = 0; (path = SOURCES_GetArchive(import->sources, i)) != NULL; i++) {
        char problem[SOURCES_PROBLEM_SIZE] = {0};

        PACKED_Visit(path, &import->isCancelled, import_IdentifyEntry, import->sources, problem, sizeof(problem));
        if (SDL_GetAtomicInt(&import->isCancelled))
            break;
    }
    edition = SOURCES_GetEdition(import->sources);
    import->editionIdentified = edition != NULL;
    import_SetEdition(import, edition ? edition : GAMEFILES_GetEdition(import->directory));
    SDL_LockMutex(import->lock);
    import->status.hasFoundFiles = SOURCES_GetCount(import->sources) > 0;
    SDL_strlcpy(import->status.problem, SOURCES_GetProblem(import->sources), sizeof(import->status.problem));
    SDL_UnlockMutex(import->lock);
}

typedef struct {
    Import *import;
    uint64_t images;
    uint64_t loose;
    uint64_t largest;
    char temporary[PATH_SIZE];
    int imageCount;
    int tooLarge;
    int hasFiles;
    char problem[SOURCES_PROBLEM_SIZE];
} Unpack;

static const GameFile *import_GetEntry(const Import *import, const PackedEntry *entry)
{
    if (import->edition == &GAMEFILES_gold)
        return entry->file;
    return GAMEFILES_Find(import->edition, entry->file->path);
}

static int import_CountEntry(void *data, const PackedEntry *entry)
{
    Unpack *unpack = data;

    if (entry->file) {
        const GameFile *file = import_GetEntry(unpack->import, entry);

        if (!file)
            return 1;
        unpack->hasFiles = 1;
        if (unpack->import->installed[file - unpack->import->edition->files] != COPY_DONE)
            unpack->loose += file->size;
    } else {
        unpack->largest = SDL_max(unpack->largest, entry->size);
        unpack->images += entry->size;
        unpack->imageCount++;
    }
    if (unpack->images + unpack->loose > MAX_UNPACK_SIZE || unpack->imageCount > MAX_IMAGES) {
        unpack->tooLarge = 1;
        SDL_strlcpy(unpack->problem, "For mange filer. Velg bare CD-filene til spillet.", sizeof(unpack->problem));
        return 0;
    }
    return 1;
}

/* Install files as each CD arrives. The next CD can then use the same temporary space. */
static int import_InstallEntry(Unpack *unpack, const GameFile *file, SDL_IOStream *stream, uint64_t size)
{
    Import *import = unpack->import;
    int i = (int)(file - import->edition->files);
    CopyResult result;

    unpack->hasFiles = 1;
    if (import->installed[i] == COPY_DONE)
        return 1;
    result = size == file->size ? import_Copy(import, stream, file) : COPY_WRONG;
    import->installed[i] = SDL_max(import->installed[i], result);
    return result < COPY_DONE || import_AddResult(import, file, result);
}

static int import_ReadImage(Unpack *unpack, Disc *disc)
{
    Import *import = unpack->import;
    const GameEdition *edition = SOURCES_GetDiscEdition(disc);
    int i;

    if (edition && edition != import->edition) {
        uint64_t missing = 0;
        int files = 0;

        if (import->editionIdentified)
            return 1;
        /* A partial install or loose tunes alone cannot identify the selected edition. */
        import_SetEdition(import, edition);
        if (!import_Check(import, unpack->images))
            return 0;
        for (i = 0; i < edition->count; i++) {
            if (import->installed[i] != COPY_DONE) {
                missing += edition->files[i].size;
                files++;
            }
        }
        if (!import_HasSpace(import, missing, files))
            return 0;
    }
    if (edition)
        import->editionIdentified = 1;
    import_SetState(import, IMPORT_COPYING);
    for (i = 0; i < import->edition->count; i++) {
        const GameFile *file = &import->edition->files[i];
        SDL_IOStream *stream;
        int ok;

        if (SDL_GetAtomicInt(&import->isCancelled))
            return 0;
        if (unpack->hasFiles && import->installed[i] == COPY_DONE)
            continue;
        stream = SOURCES_OpenOnDisc(disc, file);
        if (!stream)
            continue;
        ok = import_InstallEntry(unpack, file, stream, SDL_GetIOSize(stream));
        SDL_CloseIO(stream);
        if (!ok)
            return 0;
    }
    import_SetState(import, IMPORT_UNPACKING);
    return 1;
}

static int import_UnpackEntry(void *data, const PackedEntry *entry)
{
    Unpack *unpack = data;
    Import *import = unpack->import;
    SDL_IOStream *image;
    Disc *disc;
    CopyResult result;
    int ok = 0;

    if (entry->file) {
        const GameFile *file = import_GetEntry(import, entry);

        return !file || import_InstallEntry(unpack, file, entry->stream, entry->size);
    }
    if (entry->size > unpack->largest || entry->size > unpack->images)
        return 0;
    unpack->images -= entry->size;
    image = SDL_IOFromFile(unpack->temporary, "w+bx");
    if (!image) {
        import_FailToSave(import);
        import_SetState(import, IMPORT_NOT_SAVED);
        return 0;
    }
#ifndef _WIN32
    /* The open stream stays usable, and closing it even on a crash frees all its space. */
    SDL_RemovePath(unpack->temporary);
#endif
    result = import_Stream(import, entry->stream, image, (size_t)entry->size, NULL);
    if (result == COPY_DONE && !SDL_FlushIO(image))
        result = COPY_NOT_SAVED;
    if (result == COPY_DONE) {
        disc = DISC_OpenStream(image);
        if (disc) {
            ok = import_ReadImage(unpack, disc);
            DISC_Close(disc);
        } else {
            SDL_snprintf(unpack->problem, sizeof(unpack->problem), "%s kan ikke leses som en CD. Prøv en annen kopi.",
                entry->name);
            ok = 1;
        }
    } else {
        if (result == COPY_NOT_SAVED) {
            import_FailToSave(import);
            import_SetState(import, IMPORT_NOT_SAVED);
        }
        SDL_CloseIO(image);
    }
#ifdef _WIN32
    SDL_RemovePath(unpack->temporary);
#endif
    return ok;
}

static int import_Prepare(Unpack *unpack, uint64_t missing, uint64_t direct, int files)
{
    Import *import = unpack->import;
    const char *path;
    int i;

    /* A complete set of loose files needs no archive unless one fails verification. */
    if (missing > direct) {
        for (i = 0; (path = SOURCES_GetArchive(import->sources, i)) != NULL; i++) {
            PACKED_Visit(path, &import->isCancelled, import_CountEntry, unpack, unpack->problem,
                sizeof(unpack->problem));
            if (SDL_GetAtomicInt(&import->isCancelled))
                return 0;
            if (unpack->tooLarge)
                break;
        }
    }
    if (unpack->tooLarge)
        return import_HasSpace(import, direct, files);
    return import_HasSpace(import, unpack->largest + SDL_min(missing, direct + unpack->images + unpack->loose), files);
}

static int import_Unpack(Unpack *unpack, uint64_t missing)
{
    Import *import = unpack->import;
    const char *path;
    int i;

    if (!unpack->tooLarge && (unpack->imageCount || unpack->loose)) {
        /* Share the remaining progress between unpacking the CDs and copying their files. */
        import->progressPerByte = (1.0 - import->progress) / (unpack->images + missing);
        import_SetState(import, IMPORT_UNPACKING);
        for (i = 0; (path = SOURCES_GetArchive(import->sources, i)) != NULL; i++) {
            PACKED_Visit(path, &import->isCancelled, import_UnpackEntry, unpack, unpack->problem,
                sizeof(unpack->problem));
            if (SDL_GetAtomicInt(&import->isCancelled) || import->status.state >= IMPORT_DONE)
                return 0;
        }
    }
    SDL_LockMutex(import->lock);
    if (unpack->hasFiles)
        import->status.hasFoundFiles = 1;
    if (!*import->status.problem)
        SDL_strlcpy(import->status.problem, unpack->problem, sizeof(import->status.problem));
    SDL_UnlockMutex(import->lock);
    return 1;
}

static int import_CopyMissing(Import *import)
{
    Unpack unpack = {0};
    uint64_t missing = 0;
    uint64_t direct = 0;
    uint64_t left;
    int files = 0;
    int i;

    unpack.import = import;
    SDL_snprintf(unpack.temporary, sizeof(unpack.temporary), "%s/.flaklypa-cd.part", import->directory);
#ifdef _WIN32
    /* A forced exit can leave the temporary image behind on Windows. */
    if (import->pathCount)
        SDL_RemovePath(unpack.temporary);
#endif
    for (i = 0; i < import->edition->count; i++) {
        const GameFile *file = &import->edition->files[i];

        if (SDL_GetAtomicInt(&import->isCancelled))
            return 0;
        if (import->installed[i] != COPY_DONE) {
            files++;
            missing += file->size;
            if (SOURCES_HasFile(import->sources, file))
                direct += file->size;
        }
    }
    if (!import_Prepare(&unpack, missing, direct, files))
        return 0;

    left = missing;
    if (direct) {
        import_SetState(import, IMPORT_COPYING);
        for (i = 0; i < import->edition->count; i++) {
            const GameFile *file = &import->edition->files[i];
            CopyResult result;

            if (import->installed[i] == COPY_DONE)
                continue;
            result = import_Fetch(import, file);
            import->installed[i] = SDL_max(result, import->installed[i]);
            if (result >= COPY_DONE) {
                if (!import_AddResult(import, file, result))
                    return 0;
                left -= file->size;
                files--;
            }
        }
    }
    if (left && SOURCES_GetArchive(import->sources, 0)) {
        if (direct == missing && !import_Prepare(&unpack, left, 0, files))
            return 0;
        if (!import_Unpack(&unpack, left))
            return 0;
    }
    for (i = 0; i < import->edition->count; i++) {
        if (import->installed[i] < COPY_DONE)
            import_AddResult(import, &import->edition->files[i], import->installed[i]);
    }
    return 1;
}

static int SDLCALL import_Run(void *data)
{
    Import *import = data;

    import_FindSources(import);
    if (!import_Check(import, 0))
        return 0;
    if (!import_CopyMissing(import)) {
        if (SDL_GetAtomicInt(&import->isCancelled))
            import_SetState(import, IMPORT_CANCELLED);
        return 0;
    }
    if (!import->status.missing[0] && !import->status.missing[1] && !SDL_GetAtomicInt(&import->isCancelled)) {
        const GameFile *unreadable = IMPORT_SaveRecord(import->directory, import->record);

        if (unreadable)
            import_AddResult(import, unreadable, COPY_UNREADABLE);
    }
    if (import->record && (import->status.missing[0] || import->status.missing[1]))
        SDL_RemovePath(import->record);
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
    if (record)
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
    if (import->directory && (!record || import->record) && import->installed && import->pathCount == count
        && import->chunk && import->sources && import->lock)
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

    if (status->edition == &GAMEFILES_original)
        SDL_snprintf(text, size, "Det mangler %d %s fra utgaven fra 2000.", first, first == 1 ? "fil" : "filer");
    else if (first && second)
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
    return !IMPORT_IsReady(status)
        && (status->state != IMPORT_DONE || status->unreadable || status->wrong || *status->problem
            || !status->hasFoundFiles);
}

void IMPORT_Describe(const ImportStatus *status, const char *directory, char *text, size_t size)
{
    if (status->state == IMPORT_NOT_SAVED)
        SDL_snprintf(text, size, "Filene kunne ikke lagres i %s. Sjekk skrivetilgang og ledig plass. (%s)", directory,
            status->error);
    else if (status->state == IMPORT_CANCELLED)
        SDL_strlcpy(text, "Avbrutt. Filene som er på plass, blir liggende.", size);
    else if (IMPORT_IsReady(status))
        SDL_strlcpy(text, "Alle spillfilene er på plass.", size);
    else if (status->unreadable)
        SDL_snprintf(text, size, "%s kunne ikke leses. Sjekk lesetilgangen, CD-en eller diskavbildningen.",
            status->unreadable->path);
    else if (status->wrong)
        SDL_snprintf(text, size, "%s er skadet eller fra en annen utgave. Velg en komplett kopi av spillet.",
            status->wrong->path);
    else if (*status->problem)
        SDL_strlcpy(text, status->problem, size);
    else if (status->hasFoundFiles)
        import_DescribeMissing(status, text, size);
    else
        SDL_strlcpy(text, "Fant ingen spillfiler der. Velg CD-ene eller mappa med spillet.", size);
}
