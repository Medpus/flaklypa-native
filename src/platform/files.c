#include "platform/files.h"

#include <SDL3/SDL.h>

#include "platform/crt.h"
#include "platform/text.h"
#include "platform/windows.h"

#define REAL_PATH_SIZE 4096
#define NAME_SIZE 1024
#define DIRECTORY_ATTRIBUTE 0x10

typedef struct {
    char name[MAX_PATH];
    uint32_t size;
    uint32_t attributes;
} FoundFile;

typedef struct {
    char directory[REAL_PATH_SIZE];
    char pattern[MAX_PATH];
    FoundFile *files;
    int count;
    int capacity;
    int next;
} Search;

typedef struct {
    const char *wanted;
    char *found;
    size_t size;
} Match;

static char gameDirectory[REAL_PATH_SIZE];
static char userDirectory[REAL_PATH_SIZE];

void FILES_SetDirectories(const char *game, const char *user)
{
    SDL_strlcpy(gameDirectory, game, sizeof(gameDirectory));
    SDL_strlcpy(userDirectory, user, sizeof(userDirectory));
}

static SDL_EnumerationResult SDLCALL files_MatchName(void *data, const char *directory, const char *name)
{
    Match *match = data;

    if (SDL_strcasecmp(match->wanted, name))
        return SDL_ENUM_CONTINUE;
    SDL_strlcpy(match->found, name, match->size);
    return SDL_ENUM_SUCCESS;
}

static int files_Append(char *path, size_t size, const char *name)
{
    size_t length = SDL_strlen(path);

    if (length && path[length - 1] != '/' && path[length - 1] != '\\')
        length = SDL_strlcat(path, "/", size);
    return length + SDL_strlen(name) < size && SDL_strlcat(path, name, size) < size;
}

static int files_AppendExisting(char *path, size_t size, const char *name)
{
    size_t length = SDL_strlen(path);
    char actual[NAME_SIZE];
    Match match;

    if (!files_Append(path, size, name))
        return 0;
    if (SDL_GetPathInfo(path, NULL))
        return 1;
    path[length] = '\0';
    SDL_strlcpy(actual, name, sizeof(actual));
    match.wanted = name;
    match.found = actual;
    match.size = sizeof(actual);
    SDL_EnumerateDirectory(path, files_MatchName, &match);
    return files_Append(path, size, actual);
}

int FILES_Find(const char *directory, const char *path, char *result, size_t size)
{
    if (SDL_strlcpy(result, directory, size) >= size)
        return 0;
    while (*path) {
        char name[NAME_SIZE];
        size_t length = strcspn(path, "\\/");

        if (length >= sizeof(name))
            return 0;
        SDL_memcpy(name, path, length);
        name[length] = '\0';
        path += length + (path[length] != '\0');
        if (!strcmp(name, "..") || strchr(name, ':'))
            return 0;
        if (*name && strcmp(name, ".") && !files_AppendExisting(result, size, name))
            return 0;
    }
    return 1;
}

int FILES_Resolve(const char *path, char *result, size_t size)
{
    const char *drive = userDirectory;
    char converted[NAME_SIZE];

    if (!SDL_strncasecmp(path, FILES_GAME_DRIVE, 2)) {
        drive = gameDirectory;
        path += 2;
    } else if (!SDL_strncasecmp(path, FILES_USER_DRIVE, 2) || !SDL_strncasecmp(path, "C:", 2)) {
        path += 2;
    }
    if (!*drive || strlen(path) >= MAX_PATH)
        return 0;
    TEXT_ToUtf8(path, converted, sizeof(converted));
    return FILES_Find(drive, converted, result, size);
}

#undef fopen

FILE *PLATFORM_OpenFile(const char *path, const char *mode)
{
    char real[REAL_PATH_SIZE];
    FILE *file = NULL;

    if (!FILES_Resolve(path, real, sizeof(real)))
        return NULL;
#ifdef _WIN32
    {
        wchar_t *wide = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", real, SDL_strlen(real) + 1);
        wchar_t *wideMode = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", mode, SDL_strlen(mode) + 1);

        if (wide && wideMode)
            file = _wfopen(wide, wideMode);
        SDL_free(wideMode);
        SDL_free(wide);
    }
#else
    file = fopen(real, mode);
#endif
    return file;
}

int PLATFORM_DeleteFile(const char *path)
{
    char real[REAL_PATH_SIZE];

    return FILES_Resolve(path, real, sizeof(real)) && SDL_RemovePath(real) ? 0 : -1;
}

static int files_Rename(const char *from, const char *to, int replace)
{
    char source[REAL_PATH_SIZE];
    char dest[REAL_PATH_SIZE];

    if (!FILES_Resolve(from, source, sizeof(source)) || !FILES_Resolve(to, dest, sizeof(dest)))
        return 0;
    if (!replace && SDL_GetPathInfo(dest, NULL))
        return 0;
    return SDL_RenamePath(source, dest);
}

int PLATFORM_RenameFile(const char *from, const char *to)
{
    return files_Rename(from, to, 0) ? 0 : -1;
}

int FILES_SaveSettings(const char *path, const char *text)
{
    char temporary[REAL_PATH_SIZE];
    SDL_PathInfo info;
    SDL_IOStream *stream;
    int written;
    size_t size = SDL_strlen(text);
    int length = SDL_snprintf(temporary, sizeof(temporary), "%s.tmp", path);

    if (length < 0 || (size_t)length >= sizeof(temporary))
        return 0;
    if (SDL_GetPathInfo(temporary, &info) && (info.type != SDL_PATHTYPE_FILE || !SDL_RemovePath(temporary)))
        return 0;
    stream = SDL_IOFromFile(temporary, "wb");
    if (!stream)
        return 0;
    written = SDL_WriteIO(stream, text, size) == size;
    if (SDL_CloseIO(stream) && written && SDL_GetPathInfo(temporary, &info) && info.size == size
        && SDL_RenamePath(temporary, path))
        return 1;
    SDL_RemovePath(temporary);
    return 0;
}

int FILES_Replace(const char *from, const char *to)
{
    return files_Rename(from, to, 1);
}

int PLATFORM_CreateDirectory(const char *path)
{
    char real[REAL_PATH_SIZE];

    return FILES_Resolve(path, real, sizeof(real)) && SDL_CreateDirectory(real) ? 0 : -1;
}

int PLATFORM_Stat(const char *path, struct PLATFORM_Stat *status)
{
    char real[REAL_PATH_SIZE];
    SDL_PathInfo info;

    if (!FILES_Resolve(path, real, sizeof(real)) || !SDL_GetPathInfo(real, &info))
        return -1;
    SDL_memset(status, 0, sizeof(*status));
    status->st_size = (uint32_t)info.size;
    status->st_mtime = (uint32_t)(info.modify_time / SDL_NS_PER_SECOND);
    return 0;
}

static int files_FitsPattern(const char *pattern, const char *name)
{
    for (; *pattern; pattern++) {
        if (*pattern == '*') {
            do {
                if (files_FitsPattern(pattern + 1, name))
                    return 1;
            } while (*name++);
            return 0;
        }
        if (!*name || (*pattern != '?' && tolower((unsigned char)*pattern) != tolower((unsigned char)*name)))
            return 0;
        name++;
    }
    return !*name;
}

static int files_CompareFound(const void *a, const void *b)
{
    return _strcmpi(((const FoundFile *)a)->name, ((const FoundFile *)b)->name);
}

static SDL_EnumerationResult SDLCALL files_AddFound(void *data, const char *directory, const char *name)
{
    Search *search = data;
    FoundFile *file;
    SDL_PathInfo info;
    char path[REAL_PATH_SIZE];
    char converted[MAX_PATH];

    TEXT_FromUtf8(name, converted, sizeof(converted));
    if (!files_FitsPattern(search->pattern, converted))
        return SDL_ENUM_CONTINUE;
    SDL_strlcpy(path, search->directory, sizeof(path));
    if (!files_Append(path, sizeof(path), name) || !SDL_GetPathInfo(path, &info))
        return SDL_ENUM_CONTINUE;
    if (search->count == search->capacity) {
        int capacity = search->capacity ? search->capacity * 2 : 16;
        FoundFile *files = realloc(search->files, capacity * sizeof(*files));

        if (!files)
            return SDL_ENUM_FAILURE;
        search->files = files;
        search->capacity = capacity;
    }
    file = &search->files[search->count++];
    SDL_strlcpy(file->name, converted, sizeof(file->name));
    file->size = (uint32_t)info.size;
    file->attributes = info.type == SDL_PATHTYPE_DIRECTORY ? DIRECTORY_ATTRIBUTE : 0;
    return SDL_ENUM_CONTINUE;
}

static void files_CloseSearch(Search *search)
{
    free(search->files);
    free(search);
}

static const char *files_FindLastSeparator(const char *path)
{
    const char *found = NULL;

    for (; *path; path++) {
        if (*path == '/' || *path == '\\')
            found = path;
    }
    return found;
}

/* Windows lists the files of a directory by name. */
static Search *files_OpenSearch(const char *path)
{
    char directory[MAX_PATH];
    const char *pattern = files_FindLastSeparator(path);
    Search *search = calloc(1, sizeof(*search));

    if (!pattern || pattern - path >= (int)sizeof(directory) || !search) {
        free(search);
        return NULL;
    }
    SDL_strlcpy(directory, path, pattern - path + 1);
    SDL_strlcpy(search->pattern, pattern + 1, sizeof(search->pattern));
    if (FILES_Resolve(directory, search->directory, sizeof(search->directory)))
        SDL_EnumerateDirectory(search->directory, files_AddFound, search);
    if (!search->count) {
        files_CloseSearch(search);
        return NULL;
    }
    qsort(search->files, search->count, sizeof(*search->files), files_CompareFound);
    return search;
}

static const FoundFile *files_Next(Search *search)
{
    return search->next < search->count ? &search->files[search->next++] : NULL;
}

int PLATFORM_FindNext(intptr_t handle, struct PLATFORM_FoundFile *data)
{
    const FoundFile *file = files_Next((Search *)handle);

    if (!file)
        return -1;
    SDL_memset(data, 0, sizeof(*data));
    data->attrib = file->attributes;
    data->size = file->size;
    SDL_strlcpy(data->name, file->name, sizeof(data->name));
    return 0;
}

intptr_t PLATFORM_FindFirst(const char *pattern, struct PLATFORM_FoundFile *data)
{
    Search *search = files_OpenSearch(pattern);

    if (!search)
        return -1;
    PLATFORM_FindNext((intptr_t)search, data);
    return (intptr_t)search;
}

int PLATFORM_CloseFind(intptr_t handle)
{
    files_CloseSearch((Search *)handle);
    return 0;
}

BOOL FindNextFile(HANDLE find, WIN32_FIND_DATA *data)
{
    const FoundFile *file = files_Next(find);

    if (!file)
        return FALSE;
    SDL_memset(data, 0, sizeof(*data));
    data->dwFileAttributes = file->attributes;
    data->nFileSizeLow = file->size;
    SDL_strlcpy(data->cFileName, file->name, sizeof(data->cFileName));
    return TRUE;
}

HANDLE FindFirstFile(LPCSTR pattern, WIN32_FIND_DATA *data)
{
    Search *search = files_OpenSearch(pattern);

    if (!search)
        return INVALID_HANDLE_VALUE;
    FindNextFile(search, data);
    return search;
}

BOOL FindClose(HANDLE find)
{
    files_CloseSearch(find);
    return TRUE;
}

HANDLE CreateFile(LPCSTR name, DWORD access, DWORD share, void *security, DWORD disposition, DWORD flags,
    HANDLE template)
{
    return INVALID_HANDLE_VALUE;
}

DWORD GetLogicalDrives(void)
{
    return 0;
}

UINT GetDriveType(LPCSTR root)
{
    return 0;
}

BOOL GetVolumeInformation(LPCSTR root, LPSTR name, DWORD nameSize, DWORD *serial, DWORD *maxLength, DWORD *flags,
    LPSTR fileSystem, DWORD fileSystemSize)
{
    return FALSE;
}

UINT SetErrorMode(UINT mode)
{
    return mode;
}
