#include "launcher/disc.h"

#include "platform/files.h"

#define SECTOR_SIZE 2048
#define FIRST_DESCRIPTOR 16
#define PRIMARY_DESCRIPTOR 1
#define SUPPLEMENTARY_DESCRIPTOR 2
#define END_DESCRIPTOR 255
#define MAX_DESCRIPTORS 16
#define ESCAPE_SEQUENCES 88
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
    Entry joliet;
};

typedef struct {
    Disc *disc;
    Entry entry;
    Sint64 position;
} DiscFile;

static const SectorLayout layouts[] = {{2048, 0}, {2352, 16}, {2352, 24}, {2448, 16}, {2448, 24}, {2336, 8}};
static const char *const imageExtensions[] = {".iso", ".bin", ".img", ".mdf", ".nrg"};

/* The files that describe an image, and the extension of the image itself */
static const char *const sheets[][2] = {{".cue", ".bin"}, {".ccd", ".img"}, {".mds", ".mdf"}};

static int disc_HasExtension(const char *path, const char *extension)
{
    size_t length = SDL_strlen(path);
    size_t size = SDL_strlen(extension);

    return length > size && !SDL_strcasecmp(path + length - size, extension);
}

int DISC_IsDataName(const char *path)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(imageExtensions); i++) {
        if (disc_HasExtension(path, imageExtensions[i]))
            return 1;
    }
    return 0;
}

int DISC_IsImageName(const char *path)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(sheets); i++) {
        if (disc_HasExtension(path, sheets[i][0]))
            return 1;
    }
    return DISC_IsDataName(path);
}

int DISC_IsInstallerLayout(const char *name, Uint64 size)
{
    return size < SECTOR_SIZE && !SDL_strcasecmp(name, "layout.bin");
}

/* A CUE file can point to an image with a different name. */
static char *disc_ReadCue(const char *path, char text[SHEET_SIZE])
{
    SDL_IOStream *sheet = SDL_IOFromFile(path, "rb");
    char *name, *end;

    if (!sheet)
        return NULL;
    text[SDL_ReadIO(sheet, text, SHEET_SIZE - 1)] = '\0';
    SDL_CloseIO(sheet);
    name = SDL_strcasestr(text, "FILE");
    if (!name || !SDL_isspace(name[4]))
        return NULL;
    name += 4;
    while (SDL_isspace(*name))
        name++;
    if (*name == '"') {
        name++;
        end = SDL_strchr(name, '"');
    } else {
        end = name + strcspn(name, " \t\r\n");
    }
    if (!end || end == name)
        return NULL;
    *end = '\0';
    return name;
}

static SDL_IOStream *disc_OpenCompanion(const char *path, const char *extension, char *missing, size_t size)
{
    char text[SHEET_SIZE];
    char directory[SHEET_SIZE];
    char image[SHEET_SIZE];
    char fallback[SHEET_SIZE];
    const char *name = path + SDL_strlen(path);
    const char *given = disc_HasExtension(path, ".cue") ? disc_ReadCue(path, text) : NULL;
    SDL_IOStream *stream = NULL;

    while (name > path && name[-1] != '/' && name[-1] != '\\')
        name--;
    if (name == path)
        SDL_strlcpy(directory, ".", sizeof(directory));
    else
        SDL_snprintf(directory, sizeof(directory), "%.*s", (int)(name - path), path);
    SDL_snprintf(fallback, sizeof(fallback), "%.*s%s", (int)SDL_strlen(name) - 4, name, extension);
    if (given && FILES_Find(directory, given, image, sizeof(image)))
        stream = SDL_IOFromFile(image, "rb");
    if (!stream && FILES_Find(directory, fallback, image, sizeof(image)))
        stream = SDL_IOFromFile(image, "rb");
    if (!stream)
        SDL_strlcpy(missing, given ? given : fallback, size);
    return stream;
}

static SDL_IOStream *disc_OpenImage(const char *path, char *missing, size_t size)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(sheets); i++) {
        if (disc_HasExtension(path, sheets[i][0]))
            return disc_OpenCompanion(path, sheets[i][1], missing, size);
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

/* Some pressings use short ISO names and keep the full names in a second, Joliet directory tree. */
static void disc_FindJoliet(Disc *disc)
{
    uint8_t descriptor[SECTOR_SIZE];
    const uint8_t *escape = descriptor + ESCAPE_SEQUENCES;
    int i;

    for (i = 1; i < MAX_DESCRIPTORS; i++) {
        if (disc_Read(disc, FIRST_DESCRIPTOR + i, 0, descriptor, sizeof(descriptor)) != sizeof(descriptor)
            || SDL_memcmp(descriptor + 1, "CD001", 5) || descriptor[0] == END_DESCRIPTOR)
            return;
        if (descriptor[0] == SUPPLEMENTARY_DESCRIPTOR && escape[0] == '%' && escape[1] == '/'
            && (escape[2] == '@' || escape[2] == 'C' || escape[2] == 'E')) {
            disc->joliet = disc_GetEntry(descriptor + ROOT_RECORD);
            return;
        }
    }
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
                disc_FindJoliet(disc);
                return 1;
            }
        }
    }
    return 0;
}

Disc *DISC_Open(const char *path, char *missing, size_t size)
{
    *missing = '\0';
    return DISC_OpenStream(disc_OpenImage(path, missing, size));
}

Disc *DISC_OpenStream(SDL_IOStream *image)
{
    Disc *disc;

    if (!image)
        return NULL;
    disc = SDL_calloc(1, sizeof(*disc));
    if (!disc) {
        SDL_CloseIO(image);
        return NULL;
    }
    disc->image = image;
    if (!disc_FindLayout(disc)) {
        DISC_Close(disc);
        return NULL;
    }
    return disc;
}

void DISC_Close(Disc *disc)
{
    SDL_CloseIO(disc->image);
    SDL_free(disc);
}

/* The game only needs ASCII names. Joliet stores each letter as two bytes, high byte first. */
static int disc_IsName(const uint8_t *record, const char *name, size_t length, int joliet)
{
    const uint8_t *text = record + RECORD_NAME;
    size_t size = record[RECORD_NAME_LENGTH];
    size_t step = joliet ? 2 : 1;
    size_t i;

    if (size % step || size / step < length)
        return 0;
    for (i = 0; i < length; i++, text += step) {
        if ((joliet && *text) || SDL_tolower(text[step - 1]) != SDL_tolower(name[i]))
            return 0;
    }
    return size / step == length || ((!joliet || !*text) && text[step - 1] == ';');
}

static int disc_FindEntry(const uint8_t *directory, uint32_t size, const char *name, size_t length, int joliet,
    Entry *result)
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
        if (disc_IsName(record, name, length, joliet)) {
            *result = disc_GetEntry(record);
            return 1;
        }
        offset += record[RECORD_LENGTH];
    }
    return 0;
}

static int disc_Enter(Disc *disc, Entry *entry, const char *name, size_t length, int joliet)
{
    uint8_t *directory;
    int found;

    if (!entry->isDirectory || !entry->size || entry->size > MAX_DIRECTORY_SIZE)
        return 0;
    directory = SDL_malloc(entry->size);
    if (!directory)
        return 0;
    found = disc_Read(disc, entry->sector, 0, directory, entry->size) == entry->size
        && disc_FindEntry(directory, entry->size, name, length, joliet, entry);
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

static int disc_FindFile(Disc *disc, const char *name, int joliet, Entry *entry)
{
    *entry = joliet ? disc->joliet : disc->root;
    while (*name) {
        const char *end = SDL_strchr(name, '/');
        size_t length = end ? (size_t)(end - name) : SDL_strlen(name);

        if (!disc_Enter(disc, entry, name, length, joliet))
            return 0;
        name += length + (name[length] != '\0');
    }
    return !entry->isDirectory;
}

SDL_IOStream *DISC_OpenFile(Disc *disc, const char *name)
{
    SDL_IOStreamInterface functions;
    SDL_IOStream *stream;
    DiscFile *file;
    Entry entry;

    if (!(disc->joliet.isDirectory && disc_FindFile(disc, name, 1, &entry)) && !disc_FindFile(disc, name, 0, &entry))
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
