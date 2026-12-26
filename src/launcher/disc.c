#include "launcher/disc.h"

#define SECTOR_SIZE 2048
#define FIRST_DESCRIPTOR 16
#define PRIMARY_DESCRIPTOR 1
#define PREGAP 150
#define ROOT_RECORD 156
#define DIRECTORY_FLAG 2
#define MAX_DIRECTORY_SIZE 0x100000
#define SHEET_SIZE 4096

/* The parts of a directory record */
enum {
    RECORD_LENGTH = 0,
    RECORD_SECTOR = 2,
    RECORD_SIZE = 10,
    RECORD_FLAGS = 25,
    RECORD_NAME_LENGTH = 32,
    RECORD_NAME = 33
};

/* An image can hold only the data of each sector, or also what surrounds it on the CD. */
typedef struct {
    int size;
    int header;
} SectorLayout;

typedef struct {
    uint32_t sector;
    uint32_t size;
    int isDirectory;
} Entry;

struct Disc {
    SDL_IOStream *image;
    SectorLayout layout;
    Sint64 start;
    Entry root;
};

typedef struct {
    Disc *disc;
    Entry entry;
    Sint64 position;
} DiscFile;

static const SectorLayout layouts[] = {{2048, 0}, {2352, 16}, {2352, 24}, {2448, 16}, {2448, 24}, {2336, 8}};
static const char *const imageExtensions[] = {".iso", ".bin", ".img", ".mdf", ".nrg", ".cue", ".ccd", ".mds"};

/* The files that describe an image, and the extension of the image itself */
static const char *const sheets[][2] = {{".cue", ".bin"}, {".ccd", ".img"}, {".mds", ".mdf"}};

static int disc_HasExtension(const char *path, const char *extension)
{
    size_t length = SDL_strlen(path);
    size_t size = SDL_strlen(extension);

    return length > size && !SDL_strcasecmp(path + length - size, extension);
}

int DISC_IsImageName(const char *path)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(imageExtensions); i++) {
        if (disc_HasExtension(path, imageExtensions[i]))
            return 1;
    }
    return 0;
}

/* A CUE file names its image: FILE "name.bin" BINARY */
static SDL_IOStream *disc_OpenFromSheet(const char *path)
{
    char text[SHEET_SIZE];
    char *image = NULL;
    char *name, *end;
    const char *slash = SDL_max(SDL_strrchr(path, '/'), SDL_strrchr(path, '\\'));
    SDL_IOStream *sheet = SDL_IOFromFile(path, "rb");
    SDL_IOStream *stream = NULL;

    if (!sheet)
        return NULL;
    text[SDL_ReadIO(sheet, text, sizeof(text) - 1)] = '\0';
    SDL_CloseIO(sheet);
    name = SDL_strstr(text, "FILE \"");
    end = name ? SDL_strchr(name + 6, '"') : NULL;
    if (end) {
        *end = '\0';
        SDL_asprintf(&image, "%.*s%s", slash ? (int)(slash - path + 1) : 0, path, name + 6);
        if (image)
            stream = SDL_IOFromFile(image, "rb");
        SDL_free(image);
    }
    return stream;
}

static SDL_IOStream *disc_OpenImage(const char *path)
{
    SDL_IOStream *stream = NULL;
    int i;

    for (i = 0; i < (int)SDL_arraysize(sheets); i++) {
        if (disc_HasExtension(path, sheets[i][0])) {
            char *image = SDL_strdup(path);

            stream = disc_OpenFromSheet(path);
            if (!stream && image) {
                SDL_memcpy(image + SDL_strlen(image) - 4, sheets[i][1], 4);
                stream = SDL_IOFromFile(image, "rb");
            }
            SDL_free(image);
            return stream;
        }
    }
    return SDL_IOFromFile(path, "rb");
}

static size_t disc_Read(Disc *disc, uint32_t sector, Sint64 position, void *buffer, size_t size)
{
    uint8_t *out = buffer;
    size_t done = 0;

    while (done < size) {
        size_t offset = (size_t)(position % SECTOR_SIZE);
        size_t part = SDL_min(size - done, SECTOR_SIZE - offset);
        Sint64 at = disc->start + (sector + position / SECTOR_SIZE) * disc->layout.size + disc->layout.header + offset;
        size_t count;

        if (disc->layout.size == SECTOR_SIZE)
            part = size - done;
        if (SDL_SeekIO(disc->image, at, SDL_IO_SEEK_SET) < 0)
            break;
        count = SDL_ReadIO(disc->image, out + done, part);
        done += count;
        position += count;
        if (count < part)
            break;
    }
    return done;
}

static uint32_t disc_GetNumber(const uint8_t *data)
{
    return data[0] | data[1] << 8 | data[2] << 16 | (uint32_t)data[3] << 24;
}

static Entry disc_GetEntry(const uint8_t *record)
{
    Entry entry;

    entry.sector = disc_GetNumber(record + RECORD_SECTOR);
    entry.size = disc_GetNumber(record + RECORD_SIZE);
    entry.isDirectory = (record[RECORD_FLAGS] & DIRECTORY_FLAG) != 0;
    return entry;
}

static int disc_FindLayout(Disc *disc)
{
    uint8_t descriptor[SECTOR_SIZE];
    int i, pregap;

    for (pregap = 0; pregap <= PREGAP; pregap += PREGAP) {
        for (i = 0; i < (int)SDL_arraysize(layouts); i++) {
            disc->layout = layouts[i];
            disc->start = (Sint64)pregap * layouts[i].size;
            if (disc_Read(disc, FIRST_DESCRIPTOR, 0, descriptor, sizeof(descriptor)) == sizeof(descriptor)
                && descriptor[0] == PRIMARY_DESCRIPTOR && !SDL_memcmp(descriptor + 1, "CD001", 5)) {
                disc->root = disc_GetEntry(descriptor + ROOT_RECORD);
                return 1;
            }
        }
    }
    return 0;
}

Disc *DISC_Open(const char *path)
{
    Disc *disc = SDL_calloc(1, sizeof(*disc));

    if (!disc)
        return NULL;
    disc->image = disc_OpenImage(path);
    if (!disc->image || !disc_FindLayout(disc)) {
        DISC_Close(disc);
        return NULL;
    }
    return disc;
}

void DISC_Close(Disc *disc)
{
    if (disc->image)
        SDL_CloseIO(disc->image);
    SDL_free(disc);
}

/* Names on a CD end with a version, as in YARD.BIN;1. */
static int disc_IsName(const uint8_t *record, const char *name, size_t length)
{
    size_t size = record[RECORD_NAME_LENGTH];

    if (size < length || (size > length && record[RECORD_NAME + length] != ';'))
        return 0;
    return !SDL_strncasecmp((const char *)record + RECORD_NAME, name, length);
}

static int disc_FindEntry(const uint8_t *directory, uint32_t size, const char *name, size_t length, Entry *result)
{
    uint32_t offset = 0;

    while (offset + RECORD_NAME < size) {
        const uint8_t *record = directory + offset;

        if (!record[RECORD_LENGTH]) {
            offset = (offset / SECTOR_SIZE + 1) * SECTOR_SIZE;
            continue;
        }
        if (record[RECORD_LENGTH] < RECORD_NAME + record[RECORD_NAME_LENGTH] || offset + record[RECORD_LENGTH] > size)
            return 0;
        if (disc_IsName(record, name, length)) {
            *result = disc_GetEntry(record);
            return 1;
        }
        offset += record[RECORD_LENGTH];
    }
    return 0;
}

static int disc_Enter(Disc *disc, Entry *entry, const char *name, size_t length)
{
    uint8_t *directory;
    int found;

    if (!entry->isDirectory || !entry->size || entry->size > MAX_DIRECTORY_SIZE)
        return 0;
    directory = SDL_malloc(entry->size);
    if (!directory)
        return 0;
    found = disc_Read(disc, entry->sector, 0, directory, entry->size) == entry->size
        && disc_FindEntry(directory, entry->size, name, length, entry);
    SDL_free(directory);
    return found;
}

static Sint64 SDLCALL disc_GetFileSize(void *data)
{
    return ((DiscFile *)data)->entry.size;
}

static Sint64 SDLCALL disc_SeekFile(void *data, Sint64 offset, SDL_IOWhence whence)
{
    DiscFile *file = data;

    if (whence == SDL_IO_SEEK_CUR)
        offset += file->position;
    else if (whence == SDL_IO_SEEK_END)
        offset += file->entry.size;
    file->position = SDL_clamp(offset, 0, (Sint64)file->entry.size);
    return file->position;
}

static size_t SDLCALL disc_ReadFile(void *data, void *buffer, size_t size, SDL_IOStatus *status)
{
    DiscFile *file = data;
    size_t wanted = (size_t)SDL_min((Uint64)size, (Uint64)(file->entry.size - file->position));
    size_t count = disc_Read(file->disc, file->entry.sector, file->position, buffer, wanted);

    file->position += count;
    if (count < wanted)
        *status = SDL_IO_STATUS_ERROR;
    else if (!count)
        *status = SDL_IO_STATUS_EOF;
    return count;
}

static bool SDLCALL disc_CloseFile(void *data)
{
    SDL_free(data);
    return true;
}

SDL_IOStream *DISC_OpenFile(Disc *disc, const char *name)
{
    SDL_IOStreamInterface functions;
    SDL_IOStream *stream;
    DiscFile *file;
    Entry entry = disc->root;

    while (*name) {
        const char *end = SDL_strchr(name, '/');
        size_t length = end ? (size_t)(end - name) : SDL_strlen(name);

        if (!disc_Enter(disc, &entry, name, length))
            return NULL;
        name += length + (name[length] != '\0');
    }
    if (entry.isDirectory)
        return NULL;
    file = SDL_malloc(sizeof(*file));
    if (!file)
        return NULL;
    file->disc = disc;
    file->entry = entry;
    file->position = 0;
    SDL_INIT_INTERFACE(&functions);
    functions.size = disc_GetFileSize;
    functions.seek = disc_SeekFile;
    functions.read = disc_ReadFile;
    functions.close = disc_CloseFile;
    stream = SDL_OpenIO(&functions, file);
    if (!stream)
        SDL_free(file);
    return stream;
}
