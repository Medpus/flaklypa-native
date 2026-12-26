#include "launcher/instance.h"

#include <SDL3/SDL.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>
#endif

#define PATH_SIZE 4096
#define FILE_NAME "lock"

/* The file is held until the program ends, however it ends. */
int INSTANCE_Lock(const char *directory)
{
    char path[PATH_SIZE];

    if (SDL_snprintf(path, sizeof(path), "%s/%s", directory, FILE_NAME) >= (int)sizeof(path))
        return SDL_SetError("Stien til spillermappa er for lang.");
#ifdef _WIN32
    {
        wchar_t *widePath = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", path, SDL_strlen(path) + 1);
        HANDLE file;
        DWORD error;

        if (!widePath)
            return 0;
        file = CreateFileW(widePath, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
        error = GetLastError();
        SDL_free(widePath);
        if (file != INVALID_HANDLE_VALUE)
            return 1;
        if (error == ERROR_SHARING_VIOLATION)
            return SDL_SetError("Spillet kjører allerede.");
        return SDL_SetError("Kunne ikke låse mappa %s. (Windows-feil %u)", directory, (unsigned int)error);
    }
#else
    {
        int file = open(path, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        int error;

        if (file >= 0 && !flock(file, LOCK_EX | LOCK_NB))
            return 1;
        error = errno;
        if (file >= 0)
            close(file);
        if (error == EWOULDBLOCK)
            return SDL_SetError("Spillet kjører allerede.");
        return SDL_SetError("Kunne ikke låse mappa %s. (%s)", directory, strerror(error));
    }
#endif
}
