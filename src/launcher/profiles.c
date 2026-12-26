#include "launcher/profiles.h"

#include <SDL3/SDL.h>

#include "activities/bouquet.h"
#include "activities/colorfill.h"
#include "platform/crt.h"
#include "platform/files.h"

#define PATH_SIZE 4096
#define LINE_SIZE 1024
#define DATE_SIZE 32

#define SIGNATURE 0xface01
#define OLDEST_VERSION 0x101
#define VERSION 0x102
#define NAME_SIZE 28
#define AWARD_COUNT 8
#define COUNTED_AWARD 3
#define COUNTED_AWARD_MAX 31
#define SECTION_NAME_SIZE 36
#define SECTION_COUNT 64
#define HISCORE_COUNT 10
#define MEDAL_COUNT 4
#define LANGUAGE_SIZE 8
#define OPTIONS_SECTION "options"
#define OPTIONS_VOLUME 0
#define OPTIONS_LANGUAGE 1
#define RACE_VOLUME 666
#define FLOAT_ONE 0x3f800000

enum {
    CHUNK_INFO = 0x100,
    CHUNK_SECTIONS = 0x200,
    CHUNK_TIME = 0x300,
    CHUNK_AWARDS = 0x301,
    CHUNK_VISIT = 0x400,
    CHUNK_HISCORES = 0x401,
    CHUNK_DATA = 0x402
};

typedef struct {
    int32_t type;
    int32_t id;
    int32_t size;
} Chunk;

/* The places of the numbers in the data for the car that is built. */
enum {
    CAR_PARTS_WON,
    CAR_PARTS_BUILT,
    CAR_STAGE,
    CAR_FINISHED_STAGES
};

/* The places of the numbers in the settings for the race. */
enum {
    RACE_MODE = 3,
    RACE_LAPS,
    RACE_OPPONENTS,
    RACE_DEVICE1 = 33,
    RACE_DEVICE2 = 58
};

typedef struct {
    char name[NAME_SIZE];
    int32_t month;
    int32_t day;
} Info;

typedef struct {
    char name[SECTION_NAME_SIZE];
    int32_t offset;
    int32_t size;
} Section;

/* Every profile starts with this. */
typedef struct {
    Chunk header;
    Chunk infoHeader;
    Info info;
    Chunk timeHeader;
    int32_t time;
    Chunk awardsHeader;
    int32_t awards[AWARD_COUNT];
    Chunk sectionsHeader;
    Section sections[SECTION_COUNT];
} Root;

typedef struct {
    int32_t count;
    int32_t time;
} Visit;

typedef struct {
    int32_t level;
    int32_t count;
    int32_t entries[HISCORE_COUNT][2];
} Hiscores;

typedef struct {
    int32_t subtitles;
    char subtitleLanguage[LANGUAGE_SIZE];
    char language[LANGUAGE_SIZE];
} LanguageOptions;

typedef struct {
    const char *section;
    int32_t id;
    int width;
    int first;
    int count;
    int highest;
} Limit;

/* The game uses these numbers as they are, so they have to be from 0 to the highest. Volumes are floats from 0 to 1,
   which are in the same order as their bits. */
static const Limit limits[] = {
    {OPTIONS_SECTION, OPTIONS_VOLUME, sizeof(int32_t), 0, 3, FLOAT_ONE},
    {"racing", RACE_VOLUME, sizeof(int32_t), 0, 3, FLOAT_ONE},
    {"buildacar", 0, sizeof(int32_t), CAR_PARTS_WON, 2, 62},
    {"buildacar", 0, sizeof(int32_t), CAR_STAGE, 1, 4},
    {"buildacar", 0, sizeof(int32_t), CAR_FINISHED_STAGES, 1, 5},
    {"racemenu", 0, sizeof(int32_t), RACE_MODE, 2, 2},
    {"racemenu", 0, sizeof(int32_t), RACE_OPPONENTS, 1, 3},
    {"racemenu", 0, sizeof(int32_t), RACE_DEVICE1, 1, 2},
    {"racemenu", 0, sizeof(int32_t), RACE_DEVICE2, 1, 2},
    {"movieplayer", 1, sizeof(uint16_t), 0, 2, 8},
    {"chess", 0, sizeof(int32_t), 0, 1, 3},
    {"draughts", 0, sizeof(int32_t), 0, 1, 3},
};

static int profiles_IsText(const char *text, size_t size)
{
    return SDL_strnlen(text, size) < size;
}

static int profiles_IsChunk(const Chunk *chunk, int type, size_t size)
{
    return chunk->type == type && chunk->size == (int32_t)size;
}

/* The oldest profiles have a count where the later ones have a bit for each award. */
static int profiles_AreAwardsGood(const Root *root)
{
    return root->header.id != OLDEST_VERSION
        || (root->awards[COUNTED_AWARD] >= 0 && root->awards[COUNTED_AWARD] <= COUNTED_AWARD_MAX);
}

static int profiles_IsRootGood(const Root *root)
{
    return profiles_IsChunk(&root->header, SIGNATURE, sizeof(*root) - sizeof(root->header))
        && root->header.id >= OLDEST_VERSION && root->header.id <= VERSION
        && profiles_IsChunk(&root->infoHeader, CHUNK_INFO, sizeof(root->info))
        && profiles_IsChunk(&root->timeHeader, CHUNK_TIME, sizeof(root->time))
        && profiles_IsChunk(&root->awardsHeader, CHUNK_AWARDS, sizeof(root->awards))
        && profiles_IsChunk(&root->sectionsHeader, CHUNK_SECTIONS, sizeof(root->sections))
        && profiles_IsText(root->info.name, sizeof(root->info.name)) && root->info.name[0]
        && profiles_AreAwardsGood(root);
}

static int profiles_AreHiscoresGood(const uint8_t *data)
{
    Hiscores hiscores;

    SDL_memcpy(&hiscores, data, sizeof(hiscores));
    return hiscores.count >= 0 && hiscores.count <= HISCORE_COUNT && hiscores.level >= 0
        && hiscores.level <= MEDAL_COUNT;
}

static int profiles_AreOptionsGood(const uint8_t *data)
{
    LanguageOptions options;

    SDL_memcpy(&options, data, sizeof(options));
    return profiles_IsText(options.subtitleLanguage, sizeof(options.subtitleLanguage))
        && profiles_IsText(options.language, sizeof(options.language));
}

static int profiles_IsWithinLimit(const Limit *limit, const uint8_t *data, int size)
{
    int i;

    for (i = limit->first; i < limit->first + limit->count && (i + 1) * limit->width <= size; i++) {
        int32_t value = 0;

        SDL_memcpy(&value, data + i * limit->width, limit->width);
        if (value < 0 || value > limit->highest)
            return 0;
    }
    return 1;
}

static int profiles_AreNumbersGood(const char *section, const Chunk *chunk, const uint8_t *data)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(limits); i++) {
        if (chunk->id == limits[i].id && !SDL_strcasecmp(section, limits[i].section)
            && !profiles_IsWithinLimit(&limits[i], data, chunk->size))
            return 0;
    }
    return 1;
}

static int profiles_IsDataGood(const char *section, const Chunk *chunk, const uint8_t *data)
{
    switch (chunk->type) {
    case CHUNK_VISIT:
        return chunk->size == sizeof(Visit);
    case CHUNK_HISCORES:
        return chunk->size == sizeof(Hiscores) && profiles_AreHiscoresGood(data);
    case CHUNK_DATA:
        if (!SDL_strcasecmp(section, OPTIONS_SECTION) && chunk->id == OPTIONS_LANGUAGE)
            return chunk->size == sizeof(LanguageOptions) && profiles_AreOptionsGood(data);
        if (!SDL_strcasecmp(section, "bouquet") && chunk->id == BOUQUET_DATA)
            return BOUQUET_IsValid(data, chunk->size);
        return profiles_AreNumbersGood(section, chunk, data);
    default:
        return 0;
    }
}

/* The chunks have to fill the section exactly. */
static int profiles_IsSectionGood(const Section *section, const uint8_t *data)
{
    int32_t left = section->size;
    const uint8_t *settings = NULL, *colors = NULL;
    int settingsSize = 0, colorsSize = 0;
    int drawing = !SDL_strcasecmp(section->name, "colorfill");

    while (left) {
        Chunk chunk;

        if (left < (int32_t)sizeof(chunk))
            return 0;
        SDL_memcpy(&chunk, data, sizeof(chunk));
        left -= sizeof(chunk);
        data += sizeof(chunk);
        if (chunk.size < 0 || chunk.size > left || !profiles_IsDataGood(section->name, &chunk, data))
            return 0;
        if (drawing && chunk.type == CHUNK_DATA) {
            if (chunk.id == COLORFILL_SETTINGS) {
                if (settings)
                    return 0;
                settings = data;
                settingsSize = chunk.size;
            } else if (chunk.id == COLORFILL_COLORS) {
                if (colors)
                    return 0;
                colors = data;
                colorsSize = chunk.size;
            }
        }
        left -= chunk.size;
        data += chunk.size;
    }
    return (!settings && !colors) || COLORFILL_IsValid(settings, settingsSize, colors, colorsSize);
}

/* There may be old data between the sections and after them, since the game never makes a profile smaller. */
static int profiles_IsGood(const uint8_t *data, size_t size)
{
    Root root;
    size_t end = sizeof(root);
    int i;

    if (size < sizeof(root) || size > SDL_MAX_SINT32)
        return 0;
    SDL_memcpy(&root, data, sizeof(root));
    if (!profiles_IsRootGood(&root))
        return 0;
    for (i = 0; i < SECTION_COUNT && root.sections[i].name[0]; i++) {
        const Section *section = &root.sections[i];

        if (!profiles_IsText(section->name, sizeof(section->name)) || section->offset < (int64_t)end
            || section->size <= 0 || (int64_t)section->offset + section->size > (int64_t)size
            || !profiles_IsSectionGood(section, data + section->offset))
            return 0;
        end = section->offset + section->size;
    }
    for (; i < SECTION_COUNT; i++) {
        if (root.sections[i].name[0])
            return 0;
    }
    return 1;
}

static void profiles_SetExtension(const char *path, const char *extension, char changed[PATH_SIZE])
{
    SDL_strlcpy(changed, path, PATH_SIZE);
    *SDL_strrchr(changed, '.') = '\0';
    SDL_strlcat(changed, extension, PATH_SIZE);
}

/* A short read does not tell us whether the file itself is damaged. */
static uint8_t *profiles_Read(const char *path, size_t *size)
{
    SDL_PathInfo info;
    uint8_t *data;

    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size > SDL_MAX_SINT32)
        return NULL;
    data = SDL_LoadFile(path, size);
    if (data && *size != info.size) {
        SDL_free(data);
        return NULL;
    }
    return data;
}

/* The old copy is there until the new one is complete. */
static int profiles_Copy(const char *to, const uint8_t *data, size_t size)
{
    char temporary[PATH_SIZE];
    SDL_PathInfo info;

    profiles_SetExtension(to, ".tmp", temporary);
    if (SDL_GetPathInfo(temporary, &info) && (info.type != SDL_PATHTYPE_FILE || !SDL_RemovePath(temporary)))
        return 0;
    if (SDL_SaveFile(temporary, data, size) && SDL_GetPathInfo(temporary, &info) && info.size == size
        && SDL_RenamePath(temporary, to))
        return 1;
    SDL_RemovePath(temporary);
    return 0;
}

static void profiles_GetDate(const char *path, char date[DATE_SIZE])
{
    SDL_PathInfo info = {0};
    SDL_DateTime time = {0};

    SDL_GetPathInfo(path, &info);
    SDL_TimeToDateTime(info.modify_time, &time, true);
    SDL_snprintf(date, DATE_SIZE, "%d.%d.%d kl. %02d.%02d", time.day, time.month, time.year, time.hour, time.minute);
}

static int profiles_UnusedName(const char *path, const char *extension, char target[PATH_SIZE])
{
    int length = (int)(SDL_strrchr(path, '.') - path);
    int number = 1;
    SDL_PathInfo info;

    profiles_SetExtension(path, extension, target);
    while (SDL_GetPathInfo(target, &info)) {
        if (info.type != SDL_PATHTYPE_FILE
            || (size_t)SDL_snprintf(target, PATH_SIZE, "%.*s.%d%s", length, path, number++, extension) >= PATH_SIZE)
            return 0;
    }
    return 1;
}

int PROFILES_Remove(const char *path)
{
    char source[PATH_SIZE];
    char target[PATH_SIZE];

    return FILES_Resolve(path, source, sizeof(source)) && profiles_UnusedName(source, ".rem", target)
        && SDL_RenamePath(source, target);
}

static int profiles_CheckFile(const char *path, const char *name, char *text, size_t size)
{
    int length = (int)(SDL_strrchr(name, '.') - name);
    char backup[PATH_SIZE];
    char damaged[PATH_SIZE];
    char date[DATE_SIZE];
    size_t bytes, savedSize;
    uint8_t *data = profiles_Read(path, &bytes);
    uint8_t *saved = NULL;
    int ready = 1;

    if (!data) {
        SDL_snprintf(text, size, "Kunne ikke lese profilen %.*s. Sjekk tilgangen til %s.", length, name, path);
        return 0;
    }
    profiles_SetExtension(path, ".bak", backup);
    if (profiles_IsGood(data, bytes)) {
        if (!profiles_Copy(backup, data, bytes))
            SDL_snprintf(text, size,
                "Kunne ikke ta sikkerhetskopi av profilen %.*s. Sjekk tilgangen til %s og at det er plass på disken.",
                length, name, backup);
        SDL_free(data);
        return 1;
    }
    if (!profiles_UnusedName(path, ".bad", damaged)) {
        SDL_snprintf(text, size, "Profilen %.*s er skadet. Kunne ikke legge den til side som %s.", length, name,
            damaged);
        ready = 0;
    } else if (SDL_GetPathInfo(backup, NULL) && !(saved = profiles_Read(backup, &savedSize))) {
        SDL_snprintf(text, size, "Profilen %.*s er skadet. Kunne ikke lese sikkerhetskopien %s.", length, name, backup);
        ready = 0;
    } else if (saved && profiles_IsGood(saved, savedSize)) {
        if (profiles_Copy(damaged, data, bytes) && profiles_Copy(path, saved, savedSize)) {
            profiles_GetDate(backup, date);
            SDL_snprintf(text, size,
                "Profilen %.*s var skadet. Den er satt tilbake til slik den var da spillet ble startet %s.", length,
                name, date);
        } else {
            SDL_snprintf(text, size,
                "Profilen %.*s er skadet. Kunne ikke gjenopprette den. Sikkerhetskopien ligger i %s.", length, name,
                backup);
            ready = 0;
        }
    } else if (!SDL_RenamePath(path, damaged)) {
        SDL_snprintf(text, size, "Profilen %.*s er skadet, og fila kan ikke flyttes. (%s)", length, name,
            SDL_GetError());
        ready = 0;
    } else {
        SDL_snprintf(text, size, "Profilen %.*s er skadet og kan ikke brukes. Fila er tatt vare på som %s.", length,
            name, damaged);
    }
    SDL_free(saved);
    SDL_free(data);
    return ready;
}

int PROFILES_Check(const char *directory, char *text, size_t size)
{
    int count;
    char **names = SDL_GlobDirectory(directory, "*.pfl", SDL_GLOB_CASEINSENSITIVE, &count);
    char path[PATH_SIZE];
    char line[LINE_SIZE];
    int ready = 1;
    int i;

    *text = '\0';
    if (!names) {
        SDL_snprintf(text, size, "Kunne ikke lese profilmappen %s. (%s)", directory, SDL_GetError());
        return 0;
    }
    for (i = 0; i < count; i++) {
        if ((size_t)SDL_snprintf(path, sizeof(path), "%s/%s", directory, names[i]) >= sizeof(path)) {
            SDL_snprintf(text, size, "Filnavnet er for langt. (%s)", names[i]);
            ready = 0;
            break;
        }
        *line = '\0';
        if (!profiles_CheckFile(path, names[i], line, sizeof(line))) {
            SDL_strlcpy(text, line, size);
            ready = 0;
            break;
        }
        if (*line) {
            SDL_strlcat(text, *text ? "\n\n" : "", size);
            SDL_strlcat(text, line, size);
        }
    }
    SDL_free(names);
    return ready;
}

static uint8_t *profiles_ReadValid(FILE *file, size_t *size)
{
    int64_t length = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
    uint8_t *data;

    if (length <= 0 || length > SDL_MAX_SINT32 || fseek(file, 0, SEEK_SET))
        return NULL;
    *size = (size_t)length;
    data = SDL_malloc(*size);
    if (data && (!fread(data, *size, 1, file) || !profiles_IsGood(data, *size))) {
        SDL_free(data);
        return NULL;
    }
    return data;
}

/* A section may move the rest of the file. Work on a copy until both the directory and the data are in place. */
FILE *PROFILES_BeginSave(const char *path)
{
    char temporary[PATH_SIZE];
    FILE *source = fopen(path, "r+b");
    FILE *copy = NULL;
    uint8_t *data;
    size_t size;

    if (!source)
        return NULL;
    data = profiles_ReadValid(source, &size);
    fclose(source);
    if (data) {
        profiles_SetExtension(path, ".tmp", temporary);
        copy = fopen(temporary, "w+bx");
        if (copy && (!fwrite(data, size, 1, copy) || fseek(copy, 0, SEEK_SET))) {
            fclose(copy);
            remove(temporary);
            copy = NULL;
        }
    }
    SDL_free(data);
    return copy;
}

int PROFILES_EndSave(const char *path, FILE *file, int complete)
{
    char temporary[PATH_SIZE];
    size_t size;
    uint8_t *data = complete && !ferror(file) ? profiles_ReadValid(file, &size) : NULL;
    int valid = data != NULL;

    SDL_free(data);
    profiles_SetExtension(path, ".tmp", temporary);
    if (!fclose(file) && valid && FILES_Replace(temporary, path))
        return 1;
    remove(temporary);
    return 0;
}
