#include "launcher/sources.h"

#include "launcher/packed.h"
#include "launcher/picker.h"
#include "platform/files.h"

#define MAX_DEPTH 3
#define MAX_SOURCES 64
#define PATH_SIZE 4096
#define NAME_SIZE 256

/* Either a directory or a disc image */
typedef struct {
    char *directory;
    Disc *disc;
} Source;

struct Sources {
    Source list[MAX_SOURCES];
    int count;
    SDL_AtomicInt *isCancelled;
    char *archives[MAX_SOURCES];
    int archiveCount;
    int hasTorrent;
    int findingOtherDisc;
    Uint8 *matches;
    char problem[SOURCES_PROBLEM_SIZE];
};

typedef struct {
    Sources *sources;
    int depth;
    int holdsGame;
} Visit;

static const char *const gameDirectories[] = {"data", "data1", "data2", "data3", "lang", "lang1", "lang2", "lang3",
    "language", "language1", "language2", "language3"};
static const char *const archiveExtensions[] = {".tar", ".gz", ".xz", ".bz2", ".zst"};
static const char *const partialExtensions[] = {".part", ".!qb", ".!ut", ".!bt", ".crdownload", ".download"};

static void sources_VisitDirectory(Sources *sources, const char *path, int depth, int holdsGame);

static int sources_IsSeparator(char c)
{
    return c == '/' || c == '\\';
}

static const char *sources_GetName(const char *path)
{
    const char *name = path + SDL_strlen(path);

    while (name > path && !sources_IsSeparator(name[-1]))
        name--;
    return name;
}

/* Keeps the separator that makes a path the root of a drive. */
static void sources_TrimSeparators(char *path)
{
    size_t length = SDL_strlen(path);

    while (length > 1 && sources_IsSeparator(path[length - 1]) && path[length - 2] != ':')
        path[--length] = '\0';
}

/* Turns the path of a file or directory into the path of the directory that holds it. */
static void sources_GoUp(char path[PATH_SIZE])
{
    path[sources_GetName(path) - path] = '\0';
    sources_TrimSeparators(path);
    if (!*path)
        SDL_strlcpy(path, ".", PATH_SIZE);
}

static int sources_IsGameDirectory(const char *name)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(gameDirectories); i++) {
        if (!SDL_strcasecmp(name, gameDirectories[i]))
            return 1;
    }
    return 0;
}

static int sources_HasExtension(const char *name, const char *const *extensions, size_t count)
{
    const char *extension = SDL_strrchr(name, '.');
    int i;

    for (i = 0; extension && i < (int)count; i++) {
        if (!SDL_strcasecmp(extension, extensions[i]))
            return 1;
    }
    return 0;
}

static SDL_IOStream *sources_OpenPath(const Source *source, const char *path)
{
    char real[PATH_SIZE];

    if (source->disc)
        return DISC_OpenFile(source->disc, path);
    return FILES_Find(source->directory, path, real, sizeof(real)) ? PICKER_Open(real) : NULL;
}

/* The CDs and an installed game have the files in different directories. */
static SDL_IOStream *sources_OpenFile(const Source *source, const GameFile *file)
{
    char path[GAMEFILES_PATH_SIZE];
    SDL_IOStream *stream;

    GAMEFILES_GetPathOnDisc(file, path);
    stream = sources_OpenPath(source, path);
    return stream ? stream : sources_OpenPath(source, file->path);
}

enum {
    MATCH_ORIGINAL = 1,
    MATCH_GOLD = 2,
    MATCH_DIRECT = 4
};

/* All paths in the 2000 edition also occur in the Gold Edition. Count each path only once,
   even when a folder contains both an archive and the files extracted from it. */
void SOURCES_Match(Sources *sources, const GameFile *file, Uint64 size)
{
    const GameFile *original = GAMEFILES_Find(&GAMEFILES_original, file->path);
    Uint8 *matches = &sources->matches[file - GAMEFILES_list];

    if (original && original->size == size)
        *matches |= MATCH_ORIGINAL;
    if (file->size == size)
        *matches |= MATCH_GOLD;
}

static int sources_HoldsGame(Sources *sources, const Source *source)
{
    int found = 0;
    int i;

    for (i = 0; i < GAMEFILES_count && !SDL_GetAtomicInt(sources->isCancelled); i++) {
        const GameFile *file = &GAMEFILES_list[i];
        SDL_IOStream *stream = sources_OpenFile(source, file);

        if (stream) {
            sources->matches[i] |= MATCH_DIRECT;
            SOURCES_Match(sources, file, SDL_GetIOSize(stream));
            SDL_CloseIO(stream);
            found = 1;
        }
    }
    return found;
}

int SOURCES_HasFile(const Sources *sources, const GameFile *file)
{
    const GameFile *entry = GAMEFILES_Find(&GAMEFILES_gold, file->path);

    return entry && (sources->matches[entry - GAMEFILES_list] & MATCH_DIRECT);
}

static const GameEdition *sources_GetSourceEdition(const Source *source)
{
    int i;

    for (i = 0; i < GAMEFILES_count; i++) {
        const GameFile *file = &GAMEFILES_list[i];
        const GameFile *original;
        SDL_IOStream *stream;
        Sint64 size;

        if (!SDL_strstr(file->path, ".bin"))
            continue;
        stream = sources_OpenFile(source, file);
        if (!stream)
            continue;
        size = SDL_GetIOSize(stream);
        SDL_CloseIO(stream);
        if (size == file->size)
            return &GAMEFILES_gold;
        original = GAMEFILES_Find(&GAMEFILES_original, file->path);
        if (original && size == original->size)
            return &GAMEFILES_original;
    }
    return NULL;
}

const GameEdition *SOURCES_GetDiscEdition(Disc *disc)
{
    Source source = {NULL, disc};

    return sources_GetSourceEdition(&source);
}

const GameEdition *SOURCES_GetEdition(const Sources *sources)
{
    int original = 0;
    int gold = 0;
    int packages = 0;
    int i;

    for (i = 0; i < GAMEFILES_count; i++) {
        int matches = sources->matches[i];

        if (matches & MATCH_ORIGINAL)
            original++;
        if (matches & MATCH_GOLD)
            gold++;
        if (SDL_strstr(GAMEFILES_list[i].path, ".bin"))
            packages |= matches;
    }
    /* Tunes share sizes. Prefer the most complete set of files, with Gold winning a tie. */
    if (!(packages & MATCH_ORIGINAL))
        return (packages & MATCH_GOLD) ? &GAMEFILES_gold : NULL;
    if (!(packages & MATCH_GOLD) || original * GAMEFILES_gold.count > gold * GAMEFILES_original.count)
        return &GAMEFILES_original;
    return &GAMEFILES_gold;
}

static void sources_Close(Source *source)
{
    if (source->disc)
        DISC_Close(source->disc);
    SDL_free(source->directory);
}

static int sources_AddSource(Sources *sources, const char *directory, Disc *disc)
{
    Source source;

    source.directory = directory ? SDL_strdup(directory) : NULL;
    source.disc = disc;
    if (sources->findingOtherDisc && (disc || source.directory)) {
        const GameEdition *edition = sources_GetSourceEdition(&source);

        if (edition != &GAMEFILES_gold) {
            /* Skip a different edition's Data folder so its .bin files aren't opened as CD images. */
            sources_Close(&source);
            return edition != NULL;
        }
    }
    if (sources->count < MAX_SOURCES && (disc || source.directory) && sources_HoldsGame(sources, &source)) {
        sources->list[sources->count++] = source;
        return 1;
    }
    sources_Close(&source);
    return 0;
}

static void sources_AddImage(Sources *sources, const char *path, const char *name)
{
    char missing[NAME_SIZE];
    Disc *disc = DISC_Open(path, missing, sizeof(missing));

    if (!disc && !sources->findingOtherDisc && !*sources->problem) {
        if (*missing)
            SDL_snprintf(sources->problem, sizeof(sources->problem), "Fant ikke %s. Legg den i samme mappe som %s.",
                missing, name);
        else
            SDL_snprintf(sources->problem, sizeof(sources->problem), "%s kan ikke leses som en CD. Prøv en annen kopi.",
                name);
    }
    sources_AddSource(sources, NULL, disc);
}

static int sources_FindGoldEntry(void *data, const PackedEntry *entry)
{
    int *found = data;

    *found = !entry->file || (entry->size == entry->file->size && SDL_strstr(entry->file->path, ".bin"));
    return !*found;
}

static void sources_AddArchive(Sources *sources, const char *path)
{
    int i;

    for (i = 0; i < sources->archiveCount; i++) {
        if (!SDL_strcmp(sources->archives[i], path))
            return;
    }
    if (i < MAX_SOURCES) {
        if (sources->findingOtherDisc) {
            char problem[SOURCES_PROBLEM_SIZE] = {0};
            int found = 0;

            PACKED_Visit(path, sources->isCancelled, sources_FindGoldEntry, &found, problem, sizeof(problem));
            if (!found)
                return;
        }
        sources->archives[i] = SDL_strdup(path);
        if (sources->archives[i])
            sources->archiveCount++;
    }
}

static int sources_CanUnpack(const char *name)
{
    static const char *const supported[] = {".zip", ".7z", ".rar"};

    return sources_HasExtension(name, supported, SDL_arraysize(supported));
}

static void sources_CheckDownload(Sources *sources, const char *name)
{
    const char *extension = SDL_strrchr(name, '.');
    char file[NAME_SIZE];

    if (!extension)
        return;
    if (!SDL_strcasecmp(extension, ".torrent"))
        sources->hasTorrent = 1;
    if (!sources_HasExtension(name, partialExtensions, SDL_arraysize(partialExtensions)))
        return;
    SDL_snprintf(file, sizeof(file), "%.*s", (int)(extension - name), name);
    if (DISC_IsImageName(file) || sources_CanUnpack(file))
        SDL_snprintf(sources->problem, sizeof(sources->problem),
            "Nedlastingen av %s er ikke ferdig. Vent til den er fullført og velg mappa på nytt.", file);
}

static SDL_EnumerationResult SDLCALL sources_VisitEntry(void *data, const char *directory, const char *name)
{
    Visit *visit = data;
    char path[PATH_SIZE];
    SDL_PathInfo info;

    if (SDL_GetAtomicInt(visit->sources->isCancelled))
        return SDL_ENUM_SUCCESS;
    SDL_snprintf(path, sizeof(path), "%s%s", directory, name);
    if (*name == '.' || !SDL_GetPathInfo(path, &info))
        return SDL_ENUM_CONTINUE;
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        /* A directory named Data may itself contain an archive or a complete CD. */
        if (sources_IsGameDirectory(name)) {
            if (visit->holdsGame < 0)
                visit->holdsGame = sources_AddSource(visit->sources, directory, NULL);
            if (visit->holdsGame)
                return SDL_ENUM_CONTINUE;
        }
        if (visit->depth < MAX_DEPTH)
            sources_VisitDirectory(visit->sources, path, visit->depth + 1, -1);
    } else if (DISC_IsImageName(name) && !DISC_IsInstallerLayout(name, info.size)) {
        sources_AddImage(visit->sources, path, name);
    } else if (sources_CanUnpack(name)) {
        sources_AddArchive(visit->sources, path);
    } else {
        sources_CheckDownload(visit->sources, name);
    }
    return SDL_ENUM_CONTINUE;
}

static void sources_VisitDirectory(Sources *sources, const char *path, int depth, int holdsGame)
{
    Visit visit;

    visit.sources = sources;
    visit.depth = depth;
    visit.holdsGame = holdsGame;
    SDL_EnumerateDirectory(path, sources_VisitEntry, &visit);
}

/* Accept a selection inside Language/no or Data/fence/tunes without walking up unrelated directories. */
static void sources_FindRoot(char path[PATH_SIZE])
{
    char parent[PATH_SIZE];
    const char *name = sources_GetName(path);

    if (sources_IsGameDirectory(name)) {
        sources_GoUp(path);
        return;
    }
    SDL_strlcpy(parent, path, sizeof(parent));
    if (!SDL_strcasecmp(name, "tunes")) {
        sources_GoUp(parent);
        if (SDL_strcasecmp(sources_GetName(parent), "fence"))
            return;
        name = sources_GetName(parent);
    }
    if (!SDL_strcasecmp(name, "fence")) {
        sources_GoUp(parent);
        if (SDL_strcasecmp(sources_GetName(parent), "data"))
            return;
    } else if (!SDL_strcasecmp(name, "no")) {
        sources_GoUp(parent);
        name = sources_GetName(parent);
        if (SDL_strncasecmp(name, "language", sizeof("language") - 1) || !sources_IsGameDirectory(name))
            return;
    } else {
        return;
    }
    sources_GoUp(parent);
    SDL_strlcpy(path, parent, PATH_SIZE);
}

static void sources_AddDirectory(Sources *sources, const char *path)
{
    char root[PATH_SIZE];
    int i;

    SDL_strlcpy(root, path, sizeof(root));
    sources_FindRoot(root);
    if (!SDL_strcmp(root, path) || !sources_AddSource(sources, root, NULL)) {
        sources_VisitDirectory(sources, path, 0, -1);
        return;
    }
    /* Look for the other Gold CD beside Data without switching to a nearby 2000 copy. */
    if (sources->count != 1 || sources->archiveCount || SOURCES_GetEdition(sources) != &GAMEFILES_gold)
        return;
    for (i = 0; i < GAMEFILES_count; i++) {
        if (!(sources->matches[i] & MATCH_GOLD)) {
            sources->findingOtherDisc = 1;
            sources_VisitDirectory(sources, root, 0, 1);
            sources->findingOtherDisc = 0;
            break;
        }
    }
}

static void sources_AddFile(Sources *sources, char path[PATH_SIZE], Uint64 size)
{
    const char *name = sources_GetName(path);
    int i;

    if (DISC_IsInstallerLayout(name, size)) {
        sources_GoUp(path);
        sources_AddSource(sources, path, NULL);
        return;
    }
    for (i = 0; i < GAMEFILES_count; i++) {
        if (!SDL_strcasecmp(name, sources_GetName(GAMEFILES_list[i].path))) {
            sources_GoUp(path);
            sources_FindRoot(path);
            sources_AddSource(sources, path, NULL);
            return;
        }
    }
    if (DISC_IsImageName(name))
        sources_AddImage(sources, path, name);
    else if (sources_CanUnpack(name))
        sources_AddArchive(sources, path);
    else if (sources_HasExtension(name, archiveExtensions, SDL_arraysize(archiveExtensions)))
        SDL_snprintf(sources->problem, sizeof(sources->problem),
            "Pakk ut %s og velg mappa. ZIP, 7z og RAR kan åpnes direkte.", name);
    else
        sources_CheckDownload(sources, name);
}

Sources *SOURCES_Create(SDL_AtomicInt *isCancelled)
{
    Sources *sources = SDL_calloc(1, sizeof(*sources));

    if (sources) {
        sources->matches = SDL_calloc(GAMEFILES_count, sizeof(*sources->matches));
        if (!sources->matches) {
            SDL_free(sources);
            return NULL;
        }
        sources->isCancelled = isCancelled;
    }
    return sources;
}

void SOURCES_Destroy(Sources *sources)
{
    int i;

    for (i = 0; i < sources->count; i++)
        sources_Close(&sources->list[i]);
    for (i = 0; i < sources->archiveCount; i++)
        SDL_free(sources->archives[i]);
    SDL_free(sources->matches);
    SDL_free(sources);
}

void SOURCES_Add(Sources *sources, const char *path)
{
    char trimmed[PATH_SIZE];
    SDL_PathInfo info;

    SDL_strlcpy(trimmed, path, sizeof(trimmed));
    sources_TrimSeparators(trimmed);
    if (!SDL_GetPathInfo(trimmed, &info))
        return;
    if (info.type == SDL_PATHTYPE_FILE)
        sources_AddFile(sources, trimmed, info.size);
    else
        sources_AddDirectory(sources, trimmed);
}

int SOURCES_GetCount(const Sources *sources)
{
    return sources->count;
}

SDL_IOStream *SOURCES_Open(const Sources *sources, int source, const GameFile *file)
{
    return sources_OpenFile(&sources->list[source], file);
}

SDL_IOStream *SOURCES_OpenOnDisc(Disc *disc, const GameFile *file)
{
    Source source = {NULL, disc};

    return sources_OpenFile(&source, file);
}

const char *SOURCES_GetArchive(const Sources *sources, int index)
{
    return index < sources->archiveCount ? sources->archives[index] : NULL;
}

const char *SOURCES_GetProblem(const Sources *sources)
{
    if (sources->hasTorrent && !sources->count && !sources->archiveCount && !*sources->problem)
        return "Dette er en .torrent-fil. Bruk «Velg mappe» når nedlastingen er ferdig.";
    return sources->problem;
}
