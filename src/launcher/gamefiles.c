#include "launcher/gamefiles.h"

#include <SDL3/SDL.h>

#include "launcher/sha256.h"

#define LANGUAGE_PREFIX "Language"
#define LANGUAGE_CODE "no/"

/* Every official update replaced this file. */
#define UPDATED_PATH "Language3/no/mathlab.bin"
#define UPDATED_HASH "caf1cdd6d17bb1af736e76457e25653ce3813a7ba2ddbda410a6caca9e292d18"

static const char *const firstDisc[] = {"Data/", "Data1/", "Data2/", "Language/"};
static const char tunes[] = "Data/fence/tunes/";

int GAMEFILES_GetDisc(const GameFile *file)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(firstDisc); i++) {
        if (!SDL_strncmp(file->path, firstDisc[i], SDL_strlen(firstDisc[i])))
            return SDL_strncmp(file->path, tunes, sizeof(tunes) - 1) ? 1 : 2;
    }
    return 2;
}

void GAMEFILES_GetPathOnDisc(const GameFile *file, char path[GAMEFILES_PATH_SIZE])
{
    const char *number = file->path + sizeof(LANGUAGE_PREFIX) - 1;
    const char *name;

    if (SDL_strncmp(file->path, LANGUAGE_PREFIX, sizeof(LANGUAGE_PREFIX) - 1)) {
        SDL_strlcpy(path, file->path, GAMEFILES_PATH_SIZE);
        return;
    }
    name = SDL_strstr(number, LANGUAGE_CODE) + sizeof(LANGUAGE_CODE) - 1;
    SDL_snprintf(path, GAMEFILES_PATH_SIZE, "lang%.*s/%s", (int)(SDL_strchr(number, '/') - number), number, name);
}

int GAMEFILES_IsRight(const GameFile *file, const uint8_t *hash)
{
    char text[SHA256_TEXT_SIZE];

    SHA256_ToText(hash, text);
    return !SDL_strcmp(text, file->hash) || (!SDL_strcmp(file->path, UPDATED_PATH) && !SDL_strcmp(text, UPDATED_HASH));
}

int GAMEFILES_IsInstalled(const char *directory, const GameFile *file)
{
    char *path = NULL;
    SDL_PathInfo info;
    int isThere;

    if (SDL_asprintf(&path, "%s/%s", directory, file->path) < 0)
        return 0;
    isThere = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE && info.size == file->size;
    SDL_free(path);
    return isThere;
}

int GAMEFILES_CountMissing(const char *directory, int disc)
{
    int missing = 0;
    int i;

    for (i = 0; i < GAMEFILES_count; i++) {
        const GameFile *file = &GAMEFILES_list[i];

        if ((!disc || GAMEFILES_GetDisc(file) == disc) && !GAMEFILES_IsInstalled(directory, file))
            missing++;
    }
    return missing;
}
