#include "launcher/drives.h"

#include <SDL3/SDL.h>

#include "platform/files.h"

#ifdef _WIN32
#include <windows.h>
#endif

typedef struct {
    char (*paths)[DRIVES_PATH_SIZE];
    int count;
} Search;

/* Both CDs have a file that tells which one they are. */
static void drives_Add(Search *search, const char *path)
{
    static const char *const labels[] = {"FGPGULL1.NFO", "FGPGULL2.NFO"};
    char label[DRIVES_PATH_SIZE];
    int i;

    for (i = 0; i < (int)SDL_arraysize(labels) && search->count < DRIVES_MAX; i++) {
        if (FILES_Find(path, labels[i], label, sizeof(label)) && SDL_GetPathInfo(label, NULL)) {
            SDL_strlcpy(search->paths[search->count++], path, DRIVES_PATH_SIZE);
            return;
        }
    }
}

#ifdef _WIN32

int DRIVES_Find(char paths[DRIVES_MAX][DRIVES_PATH_SIZE])
{
    Search search = {paths, 0};
    char path[] = "A:/";
    UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS);

    for (; *path <= 'Z'; ++*path) {
        if (GetDriveTypeA(path) == DRIVE_CDROM)
            drives_Add(&search, path);
    }
    SetErrorMode(mode);
    return search.count;
}

#else

static SDL_EnumerationResult SDLCALL drives_Visit(void *data, const char *directory, const char *name)
{
    char path[DRIVES_PATH_SIZE];

    SDL_snprintf(path, sizeof(path), "%s%s", directory, name);
    drives_Add(data, path);
    return SDL_ENUM_CONTINUE;
}

int DRIVES_Find(char paths[DRIVES_MAX][DRIVES_PATH_SIZE])
{
    static const char *const places[] = {"/Volumes", "/media", "/mnt", "/run/media"};
    Search search = {paths, 0};
    const char *user = SDL_getenv("USER");
    char path[DRIVES_PATH_SIZE];
    int i;

    for (i = 0; i < (int)SDL_arraysize(places); i++) {
        SDL_EnumerateDirectory(places[i], drives_Visit, &search);
        SDL_snprintf(path, sizeof(path), "%s/%s", places[i], user ? user : "");
        if (user)
            SDL_EnumerateDirectory(path, drives_Visit, &search);
    }
    return search.count;
}

#endif
