#include "engine/ini.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine/game.h"
#include "engine/macros.h"

#define INITIAL_SECTIONS 8
#define INITIAL_ENTRIES 4

typedef struct {
    char *key;
    int keyLength;
    char *value;
    int valueLength;
} IniEntry;

struct IniSection {
    int index;
    char *name;
    int nameLength;
    IniEntry *entries;
    int entryCount;
    int entryCapacity;
    char *text;
};

static Ini *ini_Parse(Ini *ini);
static int ini_CompareSections(const void *a, const void *b);
static void ini_Trim(char *text, int length, int *start, int *trimmed);
static int ini_IsSpace(int c);
static int ini_CompareKeys(const void *a, const void *b);
static int ini_ParseSection(char *line, int length, int *start, int *nameLength);
static int ini_ParseEntry(char *line, int length, int *keyStart, int *keyLength, int *valueStart, int *valueLength);
static char *ini_FindChar(char *text, int c, int length);
static void ini_AddSection(Ini *ini, char *name, int length, char *text);
static void ini_AddEntry(IniSection *section, char *key, int keyLength, char *value, int valueLength);
static void ini_Unescape(char *source, int length, char *dest);

static IniSection *ini_FindSection(Ini *ini, char *name)
{
    IniSection key;

    key.name = name;
    key.nameLength = strlen(name);
    return bsearch(&key, ini->sections, ini->sectionCount, sizeof(key), ini_CompareSections);
}

static int ini_CompareSections(const void *a, const void *b)
{
    const IniSection *first = a;
    const IniSection *second = b;
    int length = first->nameLength;
    int result;

    if (length >= second->nameLength)
        length = second->nameLength;
    result = _strnicmp(first->name, second->name, length);
    if (!result)
        result = first->nameLength - second->nameLength;
    return result;
}

int INI_SetSection(Ini *ini, char *name)
{
    char section[INI_NAME_SIZE];

    if (ini && name) {
        int length = strlen(name);

        if (length >= INI_NAME_SIZE)
            length = INI_NAME_SIZE - 1;
        strncpy(section, name, length);
        section[length] = '\0';
        if (ini_FindSection(ini, section)) {
            strcpy(ini->section, section);
            return 0;
        }
    }
    return -1;
}

Ini *INI_Load(char *path)
{
    File *file = GAME_OpenFile(path);
    Ini *ini;
    int size;

    if (!file)
        return NULL;
    size = FILE_GetSize(file);
    ini = calloc(1, size + sizeof(*ini));
    if (ini)
        FILE_Read(ini->text, size, 1, file);
    FILE_Close(file);
    return ini ? ini_Parse(ini) : NULL;
}

Ini *INI_FromString(const char *text)
{
    Ini *ini = calloc(1, strlen(text) + sizeof(*ini));

    if (!ini)
        return NULL;
    strcpy(ini->text, text);
    return ini_Parse(ini);
}

static Ini *ini_Parse(Ini *ini)
{
    char *line;
    int i;

    ini->line = 0;
    line = ini->text;
    for (;;) {
        char *end;
        int length;
        int start;
        int trimmed;
        int valueStart;
        int valueLength;

        ini->line++;
        end = strchr(line, '\n');
        if (!end)
            end = line + strlen(line);
        length = end - line;
        ini_Trim(line, length, &start, &trimmed);
        if (trimmed) {
            if (ini_ParseSection(line, length, &start, &trimmed)) {
                ini_AddSection(ini, line + start, trimmed, line);
            } else if (ini_ParseEntry(line, length, &start, &trimmed, &valueStart, &valueLength)) {
                if (ini->sectionCount > 0 && ini->sections)
                    ini_AddEntry(&ini->sections[ini->sectionCount - 1], line + start, trimmed, line + valueStart,
                        valueLength);
            }
        }
        if (!*end)
            break;
        line = end + 1;
    }
    for (i = 0; i < ini->sectionCount; i++) {
        IniSection *section = &ini->sections[i];
        int j;

        for (j = 0; j < section->entryCount; j++) {
            IniEntry *entry = &section->entries[j];

            ini_Unescape(entry->value, entry->valueLength, entry->value);
            entry->valueLength = strlen(entry->value);
        }
        qsort(section->entries, section->entryCount, sizeof(section->entries[0]), ini_CompareKeys);
    }
    qsort(ini->sections, ini->sectionCount, sizeof(ini->sections[0]), ini_CompareSections);
    return ini;
}

static void ini_Trim(char *text, int length, int *start, int *trimmed)
{
    int first;
    int last;

    for (first = 0; first < length; first++) {
        if (!ini_IsSpace(text[first]))
            break;
    }
    for (last = length - 1; first <= last; last--) {
        if (!ini_IsSpace(text[last]))
            break;
    }
    if (start)
        *start = first;
    if (trimmed)
        *trimmed = first < length ? last - first + 1 : 0;
}

static int ini_IsSpace(int c)
{
    return c == ' ' || c == '\t' || c == '\v' || c == '\n' || c == '\r';
}

static int ini_CompareKeys(const void *a, const void *b)
{
    const IniEntry *first = a;
    const IniEntry *second = b;
    int length = first->keyLength;
    int result;

    if (length >= second->keyLength)
        length = second->keyLength;
    result = _strnicmp(first->key, second->key, length);
    if (!result)
        result = first->keyLength - second->keyLength;
    return result;
}

static int ini_ParseSection(char *line, int length, int *start, int *nameLength)
{
    ini_Trim(line, length, start, nameLength);
    if (!*nameLength)
        return 0;
    if (line[*start] != '[')
        goto error;
    if (line[*start + *nameLength - 1] != ']')
        goto error;
    (*start)++;
    *nameLength -= 2;
    return 1;
error:
    return 0;
}

static int ini_ParseEntry(char *line, int length, int *keyStart, int *keyLength, int *valueStart, int *valueLength)
{
    char *equals = ini_FindChar(line, '=', length);
    int offset;

    if (!equals)
        return 0;
    offset = equals - line;
    ini_Trim(line, offset, keyStart, keyLength);
    offset++;
    ini_Trim(equals + 1, length - offset, valueStart, valueLength);
    *valueStart += offset;
    return 1;
}

static char *ini_FindChar(char *text, int c, int length)
{
    int i;

    for (i = 0; i < length; i++) {
        if (text[i] == c)
            return text + i;
    }
    return NULL;
}

static void ini_AddSection(Ini *ini, char *name, int length, char *text)
{
    IniSection *section;

    if (ini->sectionCapacity <= ini->sectionCount) {
        int capacity = ini->sectionCapacity > 0 ? ini->sectionCapacity * 2 : INITIAL_SECTIONS;
        IniSection *sections = realloc(ini->sections, capacity * sizeof(*sections));

        if (!sections)
            return;
        ini->sectionCapacity = capacity;
        ini->sections = sections;
        memset(&sections[ini->sectionCount], 0, (capacity - ini->sectionCount) * sizeof(*sections));
    }
    section = &ini->sections[ini->sectionCount];
    section->index = ini->sectionCount;
    section->name = name;
    section->nameLength = length;
    section->text = text;
    ini->sectionCount++;
}

static void ini_AddEntry(IniSection *section, char *key, int keyLength, char *value, int valueLength)
{
    IniEntry *entry;

    if (section->entryCapacity <= section->entryCount) {
        int capacity = section->entryCapacity > 0 ? section->entryCapacity * 2 : INITIAL_ENTRIES;
        IniEntry *entries = realloc(section->entries, capacity * sizeof(*entries));

        if (!entries)
            return;
        section->entries = entries;
        section->entryCapacity = capacity;
        memset(&entries[section->entryCount], 0, (capacity - section->entryCount) * sizeof(*entries));
    }
    if (*value == '"') {
        value++;
        valueLength--;
    }
    if (value[valueLength - 1] == '"')
        valueLength--;
    entry = &section->entries[section->entryCount];
    entry->key = key;
    entry->keyLength = keyLength;
    entry->value = value;
    entry->valueLength = valueLength;
    section->entryCount++;
}

static void ini_Unescape(char *source, int length, char *dest)
{
    int i = 0;
    int j = 0;

    while (i < length) {
        if (source[i] != '\\') {
            dest[j++] = source[i++];
        } else {
            switch (tolower(source[i + 1])) {
            case 't':
                dest[j++] = '\t';
                i += 2;
                break;
            case 'n':
                dest[j++] = '\n';
                i += 2;
                break;
            case '"':
                dest[j++] = '"';
                i += 2;
                break;
            case '\\':
                dest[j++] = '\\';
                i += 2;
                break;
            case '0':
                dest[j++] = '\0';
                i += 2;
                break;
            default:
                dest[j++] = source[i++];
                break;
            }
        }
    }
    dest[j] = '\0';
}

void INI_Free(Ini *ini)
{
    int i;

    if (ini) {
        if (ini->sections) {
            for (i = 0; i < ini->sectionCount; i++) {
                IniSection *section = &ini->sections[i];

                if (section->entries)
                    free(section->entries);
            }
            free(ini->sections);
        }
        free(ini);
    }
}

char *INI_GetString(Ini *ini, char *section, char *key, char *fallback)
{
    if (ini && section && key) {
        IniSection *found = ini_FindSection(ini, section);
        IniEntry wanted;
        IniEntry *entry;

        if (found) {
            wanted.key = key;
            wanted.keyLength = strlen(key);
            entry = bsearch(&wanted, found->entries, found->entryCount, sizeof(wanted), ini_CompareKeys);
            if (entry)
                return entry->value;
        }
    }
    return fallback;
}

int INI_CopyString(Ini *ini, char *section, char *key, char *dest, char *fallback)
{
    int result = 0;
    char *value = INI_GetString(ini, section, key, fallback);

    strcpy(dest, value);
    if (value == fallback)
        result = -1;
    return result;
}

int INI_GetInt(Ini *ini, char *section, char *key, int fallback)
{
    int result = fallback;
    char *value = INI_GetString(ini, section, key, NULL);

    if (value)
        sscanf(value, "%d", &result);
    return result;
}

float INI_GetFloat(Ini *ini, char *section, char *key, float fallback)
{
    float result = fallback;
    char *value = INI_GetString(ini, section, key, NULL);

    if (value)
        sscanf(value, "%f", &result);
    return result;
}

int INI_GetSectionCount(Ini *ini)
{
    int count = 0;

    if (ini)
        count = ini->sectionCount;
    return count;
}

int INI_GetSectionName(Ini *ini, int index, char *dest)
{
    int i;

    for (i = 0; i < ini->sectionCount; i++) {
        IniSection *section = &ini->sections[i];

        if (section->index == index) {
            strncpy(dest, section->name, section->nameLength);
            dest[section->nameLength] = '\0';
            return 0;
        }
    }
    return -1;
}
