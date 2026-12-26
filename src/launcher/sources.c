#include "launcher/sources.h"

#include "launcher/disc.h"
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
    char archive[NAME_SIZE];
    char brokenImage[NAME_SIZE];
};

typedef struct {
    Sources *sources;
    int depth;
    int holdsGame;
} Visit;

static const char *const gameDirectories[] = {"data", "data1", "data2", "data3", "lang", "lang1", "lang2", "lang3",
    "language", "language1", "language2", "language3"};
static const char *const archiveExtensions[] = {".zip", ".7z", ".rar", ".tar", ".gz", ".xz", ".bz2", ".zst"};

static void sources_VisitDirectory(Sources *sources, const char *path, int depth);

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

static int sources_IsArchive(const char *name)
{
    const char *extension = SDL_strrchr(name, '.');
    int i;

    for (i = 0; extension && i < (int)SDL_arraysize(archiveExtensions); i++) {
        if (!SDL_strcasecmp(extension, archiveExtensions[i]))
            return 1;
    }
    return 0;
}

static SDL_IOStream *sources_OpenPath(const Source *source, const char *path)
{
    char real[PATH_SIZE];

    if (source->disc)
        return DISC_OpenFile(source->disc, path);
    return FILES_Find(source->directory, path, real, sizeof(real)) ? SDL_IOFromFile(real, "rb") : NULL;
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

static int sources_HoldsGame(const Source *source)
{
    int i;

    for (i = 0; i < GAMEFILES_count; i++) {
        SDL_IOStream *stream = sources_OpenFile(source, &GAMEFILES_list[i]);

        if (stream) {
            SDL_CloseIO(stream);
            return 1;
        }
    }
    return 0;
}

static void sources_Close(Source *source)
{
    if (source->disc)
        DISC_Close(source->disc);
    SDL_free(source->directory);
}

static void sources_AddSource(Sources *sources, const char *directory, Disc *disc)
{
    Source source;

    source.directory = directory ? SDL_strdup(directory) : NULL;
    source.disc = disc;
    if (sources->count < MAX_SOURCES && (disc || source.directory) && sources_HoldsGame(&source))
        sources->list[sources->count++] = source;
    else
        sources_Close(&source);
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
        if (sources_IsGameDirectory(name))
            visit->holdsGame = 1;
        else if (visit->depth < MAX_DEPTH)
            sources_VisitDirectory(visit->sources, path, visit->depth + 1);
    } else if (DISC_IsImageName(name)) {
        Disc *disc = DISC_Open(path);

        if (disc)
            sources_AddSource(visit->sources, NULL, disc);
    }
    return SDL_ENUM_CONTINUE;
}

static void sources_VisitDirectory(Sources *sources, const char *path, int depth)
{
    Visit visit;

    visit.sources = sources;
    visit.depth = depth;
    visit.holdsGame = 0;
    SDL_EnumerateDirectory(path, sources_VisitEntry, &visit);
    if (visit.holdsGame)
        sources_AddSource(sources, path, NULL);
}

/* The user may have picked one of the directories of the game instead of the one that holds them all. */
static void sources_AddDirectory(Sources *sources, char path[PATH_SIZE])
{
    if (sources_IsGameDirectory(sources_GetName(path)))
        sources_GoUp(path);
    sources_VisitDirectory(sources, path, 0);
}

static void sources_AddFile(Sources *sources, char path[PATH_SIZE])
{
    const char *name = sources_GetName(path);
    Disc *disc = DISC_IsImageName(name) ? DISC_Open(path) : NULL;

    if (disc) {
        sources_AddSource(sources, NULL, disc);
    } else if (sources_IsArchive(name)) {
        SDL_strlcpy(sources->archive, name, sizeof(sources->archive));
    } else {
        int i;

        for (i = 0; i < GAMEFILES_count; i++) {
            if (!SDL_strcasecmp(name, sources_GetName(GAMEFILES_list[i].path))) {
                sources_GoUp(path);
                if (sources_IsGameDirectory(sources_GetName(path)))
                    sources_GoUp(path);
                sources_AddSource(sources, path, NULL);
                return;
            }
        }
        if (DISC_IsImageName(name))
            SDL_strlcpy(sources->brokenImage, name, sizeof(sources->brokenImage));
    }
}

Sources *SOURCES_Create(SDL_AtomicInt *isCancelled)
{
    Sources *sources = SDL_calloc(1, sizeof(*sources));

    if (sources)
        sources->isCancelled = isCancelled;
    return sources;
}

void SOURCES_Destroy(Sources *sources)
{
    int i;

    for (i = 0; i < sources->count; i++)
        sources_Close(&sources->list[i]);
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
        sources_AddFile(sources, trimmed);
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

const char *SOURCES_GetArchive(const Sources *sources)
{
    return sources->archive;
}

const char *SOURCES_GetBrokenImage(const Sources *sources)
{
    return sources->brokenImage;
}
