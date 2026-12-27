#include "engine/profile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "engine/language.h"
#include "engine/macros.h"
#include "engine/path.h"
#include "launcher/profiles.h"

#define EXTENSION "pfl"
#define REMOVED_EXTENSION "rem"
#define SIGNATURE 0xface01
#define VERSION_COUNTED_AWARDS 0x101
#define VERSION 0x102
#define NAME_LENGTH 24
#define SECTION_NAME_SIZE 32
#define SECTION_COUNT 64
#define COUNTED_AWARD 3
#define ROOT_OFFSET sizeof(ProfileChunk)
#define ROOT_SIZE \
    (4 * sizeof(ProfileChunk) + sizeof(ProfileInfo) + sizeof(int) + PROFILE_AWARDS * sizeof(int) \
        + SECTION_COUNT * sizeof(ProfileSection))

enum {
    CHUNK_INFO = 0x100,
    CHUNK_SECTIONS = 0x200,
    CHUNK_TIME = 0x300,
    CHUNK_AWARDS = 0x301,
    CHUNK_VISIT = 0x400,
    CHUNK_HISCORES = 0x401,
    CHUNK_DATA = 0x402
};

/* In the file header, type is the signature and id is the version. */
typedef struct {
    int type;
    int id;
    int size;
} ProfileChunk;

typedef struct {
    char name[PROFILE_NAME_SIZE];
    int month;
    int day;
} ProfileInfo;

typedef struct {
    char name[SECTION_NAME_SIZE + 1];
    int offset;
    int size;
} ProfileSection;

typedef struct {
    int date;
    int score;
} PackedScore;

typedef struct {
    int level;
    int count;
    PackedScore entries[HISCORE_ENTRIES];
} PackedHiscores;

typedef struct {
    Profile info;
    ProfileSection sections[SECTION_COUNT];
    char section[SECTION_NAME_SIZE + 1];
    FILE *file;
} OpenProfile;

static OpenProfile current;
static int loaded;

static void profile_Clear(OpenProfile *profile);
static void profile_Close(OpenProfile *profile);
static int profile_ReadInfo(Profile *profile, char *fileName);
static void profile_ReadHeader(ProfileChunk *chunk, FILE *file);
static int profile_Read(void *data, int size, FILE *file);
static void profile_SetProfile(Profile *profile, ProfileInfo *info, int *lastUsed, char *fileName);
static int profile_IsSupported(int version);
static void profile_SetHeader(ProfileChunk *chunk, int type, int id, int size);
static void profile_WriteHeader(ProfileChunk *chunk, FILE *file);
static int profile_Write(void *data, int size, FILE *file);
static void profile_SetInfo(ProfileInfo *info, char *name, int month, int day);
static int profile_Get(OpenProfile *profile, char *section, int type, int id, void *data, int size);
static FILE *profile_OpenRead(OpenProfile *profile);
static FILE *profile_OpenFile(OpenProfile *profile, char *mode);
static int profile_FindChunk(OpenProfile *profile, int type, int id, int *offset, int *size);
static int profile_FindSection(OpenProfile *profile, char *name, int *offset, int *size);
static void profile_UnpackHiscores(char *name, PackedHiscores *packed, HiscoreTable *table);
static int profile_Set(char *section, int type, int id, void *data, int size);
static FILE *profile_OpenWrite(OpenProfile *profile);
static int profile_WriteChunk(int type, int id, int size, void *data, int offset);
static int profile_AddSection(char *name, int size);
static void profile_WriteSections(void);
static int profile_SetRoot(int type, int id, void *data, int size);
static int profile_Resize(char *name, int offset, int delta);
static int profile_MoveData(int offset, int delta);
static int profile_GetRoot(OpenProfile *profile, int type, int id, void *data, int size);
static void profile_PackHiscores(HiscoreTable *table, PackedHiscores *packed);
static void profile_Open(Profile *info, OpenProfile *profile);
static int profile_Upgrade(OpenProfile *profile);

static FILE *pending;
static int failed;

static int profile_Fail(void)
{
    if (!failed) {
        failed = 1;
        MessageBox(NULL,
            "Kunne ikke lese eller lagre profilen. Videre fremgang lagres ikke. "
            "Sjekk tilgangen til profilmappen og at det er plass p\xe5 disken. Velg spilleren p\xe5 nytt.",
            "Fl\xe5klypa Grand Prix", MB_OK | MB_ICONHAND);
    }
    return 0;
}

void PROFILE_Unload(void)
{
    failed = 0;
    profile_Clear(&current);
    loaded = 0;
}

static void profile_Clear(OpenProfile *profile)
{
    profile_Close(profile);
    memset(&profile->info, 0, sizeof(ProfileInfo));
    memset(profile->sections, 0, sizeof(profile->sections));
    memset(profile->section, 0, sizeof(profile->section));
}

static void profile_Close(OpenProfile *profile)
{
    if (pending && profile->file == pending) {
        profile->file = NULL;
        return;
    }
    if (profile->file) {
        fclose(profile->file);
        profile->file = NULL;
    }
}

void PROFILE_Exit(void)
{
    PROFILE_Unload();
}

static int profile_CompareNames(const void *a, const void *b)
{
    return _strcmpi(((const Profile *)a)->name, ((const Profile *)b)->name);
}

int PROFILE_Find(char *name, Profile *profiles, int count)
{
    WIN32_FIND_DATA data;
    Profile profile;
    HANDLE search;
    int found = 0;

    search = FindFirstFile(PATH_Format("%s\\*.%s", PATH_profiles, EXTENSION), &data);
    if (search == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (profile_ReadInfo(&profile, data.cFileName) && (!name || !_strcmpi(name, profile.name))) {
            if (profiles)
                profiles[found] = profile;
            found++;
        }
    } while (found < count && FindNextFile(search, &data));
    FindClose(search);
    qsort(profiles, found, sizeof(profile), profile_CompareNames);
    return found;
}

static int profile_ReadInfo(Profile *profile, char *fileName)
{
    FILE *file = fopen(PATH_Format("%s\\%s", PATH_profiles, fileName), "rb");

    if (file) {
        ProfileChunk chunk;

        profile_ReadHeader(&chunk, file);
        if (chunk.size != ROOT_SIZE) {
            fclose(file);
            return 0;
        }
        if (chunk.type == SIGNATURE && profile_IsSupported(chunk.id)) {
            ProfileInfo info;
            int lastUsed;
            int remaining = chunk.size;

            memset(&info, 0, sizeof(info));
            lastUsed = 0;
            for (remaining -= sizeof(chunk); remaining > 0; remaining -= sizeof(chunk) + chunk.size) {
                profile_ReadHeader(&chunk, file);
                if (chunk.size < 0 || chunk.size > remaining || feof(file) || ferror(file)) {
                    fclose(file);
                    return 0;
                }
                switch (chunk.type) {
                case CHUNK_INFO:
                    profile_Read(&info, sizeof(info), file);
                    break;
                case CHUNK_TIME:
                    profile_Read(&lastUsed, sizeof(lastUsed), file);
                    break;
                default:
                    fseek(file, chunk.size, SEEK_CUR);
                    break;
                }
            }
            if (feof(file) || ferror(file) || !memchr(info.name, 0, sizeof(info.name)) || !info.name[0]) {
                fclose(file);
                return 0;
            }
            fclose(file);
            profile_SetProfile(profile, &info, &lastUsed, fileName);
            return 1;
        }
        fclose(file);
    }
    return 0;
}

static void profile_ReadHeader(ProfileChunk *chunk, FILE *file)
{
    if (!fread(chunk, sizeof(*chunk), 1, file))
        memset(chunk, 0, sizeof(*chunk));
}

static int profile_Read(void *data, int size, FILE *file)
{
    return fread(data, size, 1, file);
}

static void profile_SetProfile(Profile *profile, ProfileInfo *info, int *lastUsed, char *fileName)
{
    memset(profile, 0, sizeof(*profile));
    strcpy(profile->name, info->name);
    profile->day = info->day;
    profile->month = info->month;
    profile->time = *lastUsed;
    strcpy(profile->file, fileName);
}

static int profile_IsSupported(int version)
{
    return version >= VERSION_COUNTED_AWARDS && version <= VERSION;
}

int PROFILE_FindLatest(Profile *profiles, int count)
{
    int latest;
    int i;

    if (count <= 0)
        return -1;
    latest = 0;
    for (i = 1; i < count; i++) {
        if (profiles[latest].time < profiles[i].time)
            latest = i;
    }
    return latest;
}

static int profile_CanCreate(const char *name)
{
    size_t length;

    if (strlen(name) > NAME_LENGTH || strpbrk(name, "\\/:*?\"<>|"))
        return 0;
    length = strcspn(name, ".");
    while (length && name[length - 1] == ' ')
        length--;
    if (!length)
        return 0;
    if (length == 3)
        return _strnicmp(name, "CON", 3) && _strnicmp(name, "PRN", 3) && _strnicmp(name, "AUX", 3)
            && _strnicmp(name, "NUL", 3);
    if (length == 4 && (!_strnicmp(name, "COM", 3) || !_strnicmp(name, "LPT", 3)))
        return !strchr("123456789\xb9\xb2\xb3", name[3]);
    return 1;
}

int PROFILE_Create(char *name, int month, int day)
{
    int awards[PROFILE_AWARDS] = {0};
    ProfileChunk chunk;
    ProfileInfo info;
    ProfileSection sections[SECTION_COUNT];
    int now;
    FILE *file;

    char *path;
    int failed;

    if (!profile_CanCreate(name))
        return 0;
    path = PATH_Format("%s\\%s.%s", PATH_profiles, name, EXTENSION);
    file = fopen(path, "wbx");
    if (!file)
        return 0;
    profile_SetHeader(&chunk, SIGNATURE, VERSION, ROOT_SIZE);
    profile_WriteHeader(&chunk, file);
    profile_SetHeader(&chunk, CHUNK_INFO, 0, sizeof(info));
    profile_SetInfo(&info, name, month, day);
    profile_WriteHeader(&chunk, file);
    profile_Write(&info, sizeof(info), file);
    profile_SetHeader(&chunk, CHUNK_TIME, 0, sizeof(now));
    now = (int)time(NULL);
    profile_WriteHeader(&chunk, file);
    profile_Write(&now, sizeof(now), file);
    profile_SetHeader(&chunk, CHUNK_AWARDS, 0, sizeof(awards));
    profile_WriteHeader(&chunk, file);
    profile_Write(awards, sizeof(awards), file);
    profile_SetHeader(&chunk, CHUNK_SECTIONS, 0, sizeof(sections));
    memset(sections, 0, sizeof(sections));
    profile_WriteHeader(&chunk, file);
    profile_Write(sections, sizeof(sections), file);
    failed = ferror(file);
    if (fclose(file) || failed) {
        remove(path);
        return 0;
    }
    return 1;
}

static void profile_SetHeader(ProfileChunk *chunk, int type, int id, int size)
{
    chunk->type = type;
    chunk->id = id;
    chunk->size = size;
}

static void profile_WriteHeader(ProfileChunk *chunk, FILE *file)
{
    fwrite(chunk, sizeof(*chunk), 1, file);
}

static int profile_Write(void *data, int size, FILE *file)
{
    return fwrite(data, size, 1, file);
}

static void profile_SetInfo(ProfileInfo *info, char *name, int month, int day)
{
    memset(info, 0, sizeof(*info));
    strncpy(info->name, name, NAME_LENGTH);
    info->month = month;
    info->day = day;
}

int PROFILE_Delete(char *name)
{
    Profile profile;
    char path[MAX_PATH];

    if (PROFILE_Find(name, &profile, 1) != 1)
        return 0;
    sprintf(path, "%s\\%s", PATH_profiles, profile.file);
    return PROFILES_Remove(path);
}

int PROFILE_GetVisit(char *section, Visit *visit)
{
    if (!loaded)
        return 0;
    return profile_Get(&current, section, CHUNK_VISIT, 0, visit, sizeof(*visit));
}

static int profile_Get(OpenProfile *profile, char *section, int type, int id, void *data, int size)
{
    int offset;
    int length;
    FILE *file;

    if (!profile_FindSection(profile, section, &offset, &length))
        return 0;
    if (!profile_FindChunk(profile, type, id, &offset, &length))
        return 0;
    if (length != size)
        return 0;
    file = profile_OpenRead(profile);
    if (!file || fseek(file, offset + sizeof(ProfileChunk), SEEK_SET)) {
        profile_Close(profile);
        return 0;
    }
    length = profile_Read(data, size, file);
    profile_Close(profile);
    return length;
}

static FILE *profile_OpenRead(OpenProfile *profile)
{
    return profile_OpenFile(profile, "rb");
}

static FILE *profile_OpenFile(OpenProfile *profile, char *mode)
{
    profile_Close(profile);
    if (profile == &current && pending) {
        if (fseek(pending, 0, SEEK_SET))
            profile_Fail();
        profile->file = pending;
        return pending;
    }
    profile->file = fopen(PATH_Format("%s\\%s", PATH_profiles, profile->info.file), mode);
    if (!profile->file && profile == &current)
        profile_Fail();
    return profile->file;
}

static int profile_FindChunk(OpenProfile *profile, int type, int id, int *offset, int *size)
{
    FILE *file = profile_OpenRead(profile);
    ProfileChunk chunk;
    int remaining;

    if (!file || fseek(file, *offset, SEEK_SET)) {
        profile_Close(profile);
        if (profile == &current)
            profile_Fail();
        return 0;
    }
    remaining = *size;
    while (remaining > 0 && !feof(file) && !ferror(file)) {
        profile_ReadHeader(&chunk, file);
        if (chunk.size < 0 || chunk.size > remaining - (int)sizeof(chunk) || feof(file) || ferror(file)) {
            profile_Close(profile);
            if (profile == &current)
                profile_Fail();
            return 0;
        }
        if (chunk.type == type && chunk.id == id) {
            *offset = ftell(file) - sizeof(chunk);
            *size = chunk.size;
            profile_Close(profile);
            return 1;
        }
        remaining -= sizeof(chunk) + chunk.size;
        if (fseek(file, chunk.size, SEEK_CUR)) {
            profile_Close(profile);
            if (profile == &current)
                profile_Fail();
            return 0;
        }
    }
    profile_Close(profile);
    return 0;
}

static int profile_FindSection(OpenProfile *profile, char *name, int *offset, int *size)
{
    int i;

    for (i = 0; i < SECTION_COUNT; i++) {
        ProfileSection *section = &profile->sections[i];

        if (!section->name[0])
            break;
        if (!_strnicmp(name, section->name, SECTION_NAME_SIZE)) {
            *offset = section->offset;
            *size = section->size;
            return 1;
        }
    }
    return 0;
}

int PROFILE_GetHiscores(char *section, int level, HiscoreTable *table)
{
    PackedHiscores packed;
    int found;

    if (!loaded)
        return 0;
    found = profile_Get(&current, section, CHUNK_HISCORES, level, &packed, sizeof(packed));
    if (found)
        profile_UnpackHiscores(PROFILE_GetName(), &packed, table);
    return found;
}

static void profile_UnpackHiscores(char *name, PackedHiscores *packed, HiscoreTable *table)
{
    int i;

    memset(table, 0, sizeof(*table));
    table->level = packed->level;
    table->count = packed->count;
    for (i = 0; i < table->count; i++) {
        HiscoreEntry *to = &table->entries[i];
        PackedScore *from = &packed->entries[i];

        strncpy(to->name, name, NAME_LENGTH);
        to->date = from->date;
        to->score = from->score;
    }
}

int PROFILE_GetData(char *section, int id, void *data, int size)
{
    if (!loaded)
        return 0;
    return profile_Get(&current, section, CHUNK_DATA, id, data, size);
}

typedef struct {
    int id;
    void *data;
    int size;
} Change;

static int profile_SaveChanges(char *section, int type, const Change *changes, int count)
{
    char path[PATH_SIZE];
    ProfileSection previous[SECTION_COUNT];
    int complete = 1;
    int i;

    if (failed)
        return 0;
    sprintf(path, "%s\\%s", PATH_profiles, current.info.file);
    pending = PROFILES_BeginSave(path);
    if (!pending)
        return profile_Fail();
    memcpy(previous, current.sections, sizeof(previous));
    for (i = 0; i < count && complete && !failed; i++) {
        const Change *change = &changes[i];

        if (section)
            complete = profile_Set(section, type, change->id, change->data, change->size);
        else
            complete = profile_SetRoot(type, change->id, change->data, change->size);
    }
    if (complete && type == CHUNK_TIME)
        profile_Upgrade(&current);
    current.file = NULL;
    complete = PROFILES_EndSave(path, pending, complete && !failed);
    pending = NULL;
    if (!complete) {
        memcpy(current.sections, previous, sizeof(previous));
        return profile_Fail();
    }
    return 1;
}

static int profile_Save(char *section, int type, int id, void *data, int size)
{
    Change change = {id, data, size};

    return profile_SaveChanges(section, type, &change, 1);
}

int PROFILE_SetSectionDataPair(int id, void *data, int size, int otherId, void *other, int otherSize)
{
    Change changes[] = {{id, data, size}, {otherId, other, otherSize}};

    return loaded && profile_SaveChanges(current.section, CHUNK_DATA, changes, LENGTH(changes));
}

int PROFILE_SetData(char *section, int id, void *data, int size)
{
    if (!loaded)
        return 0;
    return profile_Save(section, CHUNK_DATA, id, data, size);
}

static int profile_Set(char *section, int type, int id, void *data, int size)
{
    int offset;
    int length;
    FILE *file;

    if (!profile_FindSection(&current, section, &offset, &length)) {
        profile_AddSection(section, size + sizeof(ProfileChunk));
        if (!profile_FindSection(&current, section, &offset, &length))
            return 0;
        profile_WriteChunk(type, id, size, data, offset);
        return 1;
    }
    if (!profile_FindChunk(&current, type, id, &offset, &length)) {
        if (!profile_Resize(section, offset, size + sizeof(ProfileChunk)))
            return 0;
        profile_WriteChunk(type, id, size, data, offset);
        return 1;
    }
    if (length != size) {
        if (!profile_Resize(section, offset, size - length))
            return 0;
        profile_WriteChunk(type, id, size, data, offset);
        return 1;
    }
    file = profile_OpenWrite(&current);
    if (!file)
        return 0;
    if (fseek(file, offset + sizeof(ProfileChunk), SEEK_SET))
        return 0;
    profile_Write(data, size, file);
    profile_Close(&current);
    return 1;
}

static FILE *profile_OpenWrite(OpenProfile *profile)
{
    return profile_OpenFile(profile, "r+b");
}

static int profile_WriteChunk(int type, int id, int size, void *data, int offset)
{
    ProfileChunk chunk;
    FILE *file = profile_OpenWrite(&current);

    if (!file)
        return 0;
    if (fseek(file, offset, SEEK_SET)) {
        profile_Close(&current);
        profile_Fail();
        return 0;
    }
    profile_SetHeader(&chunk, type, id, size);
    profile_WriteHeader(&chunk, file);
    profile_Write(data, size, file);
    profile_Close(&current);
    return 1;
}

static int profile_AddSection(char *name, int size)
{
    FILE *file = profile_OpenRead(&current);
    int end;
    int i;

    if (!file || fseek(file, 0, SEEK_END) || (end = ftell(file)) < 0)
        return 0;
    profile_Close(&current);
    for (i = 0; i < SECTION_COUNT; i++) {
        ProfileSection *section = &current.sections[i];

        if (!section->name[0]) {
            strncpy(section->name, name, SECTION_NAME_SIZE);
            section->offset = end;
            section->size = size;
            profile_WriteSections();
            return 1;
        }
    }
    return 0;
}

static void profile_WriteSections(void)
{
    if (!profile_SetRoot(CHUNK_SECTIONS, 0, current.sections, sizeof(current.sections)))
        profile_Fail();
}

static int profile_SetRoot(int type, int id, void *data, int size)
{
    int offset = ROOT_OFFSET;
    int length = ROOT_SIZE;
    FILE *file;

    if (!profile_FindChunk(&current, type, id, &offset, &length))
        return 0;
    if (length != size)
        return 0;
    file = profile_OpenWrite(&current);
    if (!file)
        return 0;
    if (fseek(file, offset + sizeof(ProfileChunk), SEEK_SET))
        return 0;
    length = profile_Write(data, size, file);
    profile_Close(&current);
    return length;
}

static int profile_Resize(char *name, int offset, int delta)
{
    int i;

    if (!profile_MoveData(offset, delta))
        return 0;
    for (i = 0; i < SECTION_COUNT; i++) {
        ProfileSection *section = &current.sections[i];

        if (!section->name[0])
            break;
        if (offset >= section->offset && offset < section->offset + section->size)
            section->size += delta;
        if (offset < section->offset)
            section->offset += delta;
    }
    profile_WriteSections();
    return 1;
}

static int profile_MoveData(int offset, int delta)
{
    if (delta) {
        FILE *file = profile_OpenRead(&current);
        int end;

        if (!file || fseek(file, 0, SEEK_END) || (end = ftell(file)) < offset)
            return 0;
        if (end > offset) {
            int source = delta < 0 ? offset - delta : offset;
            int dest = delta < 0 ? offset : offset + delta;
            int length;
            char *buffer;

            length = end - source;
            buffer = malloc(length);
            if (!buffer)
                return 0;
            if (fseek(file, source, SEEK_SET) || !fread(buffer, length, 1, file)) {
                free(buffer);
                return 0;
            }
            profile_Close(&current);
            file = profile_OpenWrite(&current);
            if (!file || fseek(file, dest, SEEK_SET) || !fwrite(buffer, length, 1, file)) {
                free(buffer);
                return 0;
            }
            profile_Close(&current);
            free(buffer);
        }
    }
    return 1;
}

int PROFILE_GetAwards(int *awards)
{
    if (!loaded)
        return 0;
    return profile_GetRoot(&current, CHUNK_AWARDS, 0, awards, PROFILE_AWARDS * sizeof(*awards));
}

static int profile_GetRoot(OpenProfile *profile, int type, int id, void *data, int size)
{
    int offset = ROOT_OFFSET;
    int length = ROOT_SIZE;
    FILE *file;

    if (!profile_FindChunk(profile, type, id, &offset, &length))
        return 0;
    if (length != size)
        return 0;
    file = profile_OpenRead(profile);
    if (!file || fseek(file, offset + sizeof(ProfileChunk), SEEK_SET)) {
        profile_Close(profile);
        return 0;
    }
    length = profile_Read(data, size, file);
    profile_Close(profile);
    return length;
}

int PROFILE_SetAwards(int *awards)
{
    if (!loaded)
        return 0;
    if (!pending)
        return profile_Save(NULL, CHUNK_AWARDS, 0, awards, PROFILE_AWARDS * sizeof(*awards));
    return profile_SetRoot(CHUNK_AWARDS, 0, awards, PROFILE_AWARDS * sizeof(*awards));
}

int PROFILE_SetSectionHiscores(int level, HiscoreTable *table)
{
    PackedHiscores packed;

    if (!loaded)
        return 0;
    profile_PackHiscores(table, &packed);
    return profile_Save(current.section, CHUNK_HISCORES, level, &packed, sizeof(packed));
}

static void profile_PackHiscores(HiscoreTable *table, PackedHiscores *packed)
{
    int i;

    memset(packed, 0, sizeof(*packed));
    packed->level = table->level;
    packed->count = table->count;
    for (i = 0; i < packed->count; i++) {
        PackedScore *to = &packed->entries[i];
        HiscoreEntry *from = &table->entries[i];

        to->date = from->date;
        to->score = from->score;
    }
}

int PROFILE_GetSectionHiscores(int level, HiscoreTable *table)
{
    if (!loaded)
        return 0;
    return PROFILE_GetHiscores(current.section, level, table);
}

int PROFILE_CollectHiscores(char *section, int level, HiscoreTable *tables, int count)
{
    Profile profiles[PROFILE_MAX_PROFILES];
    OpenProfile profile;
    PackedHiscores packed;
    int found;
    int collected = 0;
    int i;

    found = PROFILE_Find(NULL, profiles, LENGTH(profiles));
    for (i = 0; i < found; i++) {
        profile_Open(&profiles[i], &profile);
        if (profile_Get(&profile, section, CHUNK_HISCORES, level, &packed, sizeof(packed))) {
            profile_UnpackHiscores(profile.info.name, &packed, &tables[collected]);
            collected++;
            if (count <= collected)
                break;
        }
    }
    return collected;
}

static void profile_Open(Profile *info, OpenProfile *profile)
{
    memset(profile, 0, sizeof(*profile));
    profile->info = *info;
    profile_GetRoot(profile, CHUNK_SECTIONS, 0, profile->sections, sizeof(profile->sections));
}

int PROFILE_SetSectionData(int id, void *data, int size)
{
    if (!loaded)
        return 0;
    return profile_Save(current.section, CHUNK_DATA, id, data, size);
}

int PROFILE_GetSectionData(int id, void *data, int size)
{
    if (!loaded)
        return 0;
    return profile_Get(&current, current.section, CHUNK_DATA, id, data, size);
}

char *PROFILE_GetName(void)
{
    if (!loaded)
        return LANGUAGE_GetText("profile:NONAME");
    return current.info.name;
}

char *PROFILE_GetSection(void)
{
    if (!loaded)
        return LANGUAGE_GetText("profile:NOSECTION");
    return current.section;
}

int PROFILE_Load(char *name)
{
    Profile profile;
    int now;

    PROFILE_Unload();
    if (PROFILE_Find(name, &profile, 1) != 1)
        return 0;
    profile_Open(&profile, &current);
    loaded = 1;
    now = (int)time(NULL);
    profile_Save(NULL, CHUNK_TIME, 0, &now, sizeof(now));
    return 1;
}

static int profile_Upgrade(OpenProfile *profile)
{
    ProfileChunk header;

    profile_ReadHeader(&header, profile_OpenRead(profile));
    profile_Close(profile);
    if (header.type != SIGNATURE)
        return 0;
    if (header.id != VERSION_COUNTED_AWARDS)
        return 0;
    {
        int awards[PROFILE_AWARDS] = {0};
        int mask;
        int i;

        PROFILE_GetAwards(awards);
        mask = 0;
        for (i = 0; i < awards[COUNTED_AWARD]; i++)
            mask |= 1 << i;
        awards[COUNTED_AWARD] = mask;
        PROFILE_SetAwards(awards);
        header.id = VERSION;
        profile_WriteHeader(&header, profile_OpenWrite(profile));
        profile_Close(profile);
    }
    return 1;
}

int PROFILE_AddVisit(char *section)
{
    Visit visit;

    if (!loaded)
        return 0;
    strncpy(current.section, section, SECTION_NAME_SIZE);
    memset(&visit, 0, sizeof(visit));
    profile_Get(&current, section, CHUNK_VISIT, 0, &visit, sizeof(visit));
    visit.count++;
    visit.time = (int)time(NULL);
    return profile_Save(section, CHUNK_VISIT, 0, &visit, sizeof(visit));
}
