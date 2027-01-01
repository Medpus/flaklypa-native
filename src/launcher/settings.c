#include "launcher/settings.h"

#include <SDL3/SDL.h>

#include "platform/files.h"

void SETTINGS_Load(const char *path, LauncherSettings *settings)
{
    size_t size;
    char *data;
    const char *line;

    settings->fixes = 1;
    data = SDL_LoadFile(path, &size);
    if (!data)
        return;
    line = data;
    while (*line) {
        const char *end = SDL_strchr(line, '\n');
        size_t length = end ? (size_t)(end - line) : SDL_strlen(line);

        if (length >= 7 && !SDL_strncmp(line, "fixes=", 6))
            settings->fixes = line[6] != '0';
        if (!end)
            break;
        line = end + 1;
    }
    SDL_free(data);
}

int SETTINGS_Save(const char *path, const LauncherSettings *settings)
{
    char text[32];

    SDL_snprintf(text, sizeof(text), "fixes=%d\n", settings->fixes != 0);
    return FILES_SaveSettings(path, text);
}
