#include "launcher/replacement.h"

#include <SDL3/SDL.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "launcher/import.h"

#define MARKER "Flaklypa replacement 1"

/* Never clean up through a directory link, including Windows junctions. */
static int replacement_IsDirectory(const char *path)
{
#ifdef _WIN32
    wchar_t *name = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", path, SDL_strlen(path) + 1);
    DWORD attributes = name ? GetFileAttributesW(name) : INVALID_FILE_ATTRIBUTES;

    SDL_free(name);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY)
        && !(attributes & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat info;

    return !lstat(path, &info) && S_ISDIR(info.st_mode);
#endif
}

static void replacement_Remove(const char *directory)
{
    char path[REPLACEMENT_PATH_SIZE];
    char *name;
    size_t length = SDL_strlen(directory);
    int i;

    if (!replacement_IsDirectory(directory))
        return;
    SDL_snprintf(path, sizeof(path), "%s/.flaklypa-cd.part", directory);
    SDL_RemovePath(path);
    for (i = 0; i < GAMEFILES_count; i++) {
        SDL_snprintf(path, sizeof(path), "%s/%s", directory, GAMEFILES_list[i].path);
        name = path + length + 1;
        while ((name = SDL_strchr(name, '/')) != NULL) {
            *name = '\0';
            if (!replacement_IsDirectory(path))
                break;
            *name++ = '/';
        }
        if (name)
            continue;
        SDL_strlcat(path, ".part", sizeof(path));
        SDL_RemovePath(path);
        *SDL_strrchr(path, '.') = '\0';
        SDL_RemovePath(path);
        while ((name = SDL_strrchr(path, '/')) != NULL && name > path + length) {
            *name = '\0';
            if (!SDL_RemovePath(path))
                break;
        }
    }
    SDL_RemovePath(directory);
}

void REPLACEMENT_Discard(Replacement *files)
{
    replacement_Remove(files->incoming);
    if (!SDL_GetPathInfo(files->incoming, NULL) && !SDL_GetPathInfo(files->previous, NULL))
        SDL_RemovePath(files->marker);
}

static int replacement_Restore(Replacement *files, int installed)
{
    if ((installed && !SDL_RenamePath(files->game, files->incoming)) || !SDL_RenamePath(files->previous, files->game))
        return SDL_SetError("De gamle spillfilene ligger i %s. Åpne programmet på nytt.", files->previous);
    return 1;
}

int REPLACEMENT_Recover(Replacement *files, const char *game)
{
    char marker[sizeof(MARKER)];
    SDL_IOStream *stream;
    size_t size;

    files->game = game;
    SDL_snprintf(files->incoming, sizeof(files->incoming), "%s.incoming", game);
    SDL_snprintf(files->previous, sizeof(files->previous), "%s.previous", game);
    SDL_snprintf(files->marker, sizeof(files->marker), "%s.replacing", game);
    stream = SDL_IOFromFile(files->marker, "rb");
    if (!stream)
        return 1;
    size = SDL_ReadIO(stream, marker, sizeof(marker));
    SDL_CloseIO(stream);
    if (size != sizeof(MARKER) - 1 || SDL_memcmp(marker, MARKER, size))
        return 1;

    /* A crash can leave the old installation under its temporary name. */
    if (replacement_IsDirectory(files->previous)) {
        if (!SDL_GetPathInfo(game, NULL)) {
            if (!replacement_Restore(files, 0))
                return 0;
        } else if (replacement_IsDirectory(game)) {
            if (!IMPORT_SaveRecord(game, NULL))
                replacement_Remove(files->previous);
            else if (!IMPORT_SaveRecord(files->previous, NULL) && !replacement_Restore(files, 1))
                return 0;
        }
    }
    REPLACEMENT_Discard(files);
    return 1;
}

int REPLACEMENT_Begin(Replacement *files)
{
    SDL_IOStream *stream;
    int saved;

    if (!replacement_IsDirectory(files->game) || SDL_GetPathInfo(files->incoming, NULL)
        || SDL_GetPathInfo(files->previous, NULL))
        return SDL_SetError("Kan ikke bytte spillfiler i denne mappa. De gamle filene er beholdt.");
    stream = SDL_IOFromFile(files->marker, "wbx");
    if (!stream)
        return 0;
    saved = SDL_WriteIO(stream, MARKER, sizeof(MARKER) - 1) == sizeof(MARKER) - 1;
    if (!SDL_CloseIO(stream) || !saved) {
        SDL_RemovePath(files->marker);
        return 0;
    }
    return 1;
}

int REPLACEMENT_Commit(Replacement *files, const char *record)
{
    const GameFile *unreadable;

    if (SDL_GetPathInfo(files->previous, NULL))
        return SDL_SetError("Mappa %s er allerede i bruk.", files->previous);
    if (!SDL_RenamePath(files->game, files->previous))
        return 0;
    if (!SDL_RenamePath(files->incoming, files->game)) {
        if (replacement_Restore(files, 0))
            SDL_SetError("Kunne ikke flytte de nye spillfilene. De gamle filene er beholdt.");
        return 0;
    }
    unreadable = IMPORT_SaveRecord(files->game, record);
    if (unreadable) {
        if (replacement_Restore(files, 1))
            SDL_SetError("Kunne ikke lese %s. De gamle spillfilene er beholdt.", unreadable->path);
        return 0;
    }
    replacement_Remove(files->previous);
    if (!SDL_GetPathInfo(files->previous, NULL))
        SDL_RemovePath(files->marker);
    return 1;
}
