#include "platform/registry.h"

#include "platform/crt.h"
#include "platform/windows.h"

#define ERROR_FILE_NOT_FOUND 2
#define ERROR_MORE_DATA 234
#define MISSING_NUMBER "0"

typedef struct Value {
    struct Value *next;
    char *name;
    DWORD type;
    DWORD size;
    BYTE data[];
} Value;

/* The settings are values in one key. Each key of the user holds a single value and is known by its path. */
struct PLATFORM_Key {
    Value **values;
    char path[];
};

static Value *settings;
static Value *userValues;

static Value **registry_Find(Value **values, const char *name)
{
    while (*values && _strcmpi((*values)->name, name))
        values = &(*values)->next;
    return values;
}

static void registry_Remove(Value **values, const char *name)
{
    Value **place = registry_Find(values, name);
    Value *value = *place;

    if (value) {
        *place = value->next;
        free(value->name);
        free(value);
    }
}

static LONG registry_Set(Value **values, const char *name, DWORD type, const void *data, DWORD size)
{
    Value *value = malloc(sizeof(*value) + size);

    if (!value)
        return ERROR_MORE_DATA;
    registry_Remove(values, name);
    value->next = *values;
    value->name = strdup(name);
    value->type = type;
    value->size = size;
    memcpy(value->data, data, size);
    *values = value;
    return ERROR_SUCCESS;
}

void REGISTRY_SetNumber(const char *name, int value)
{
    registry_Set(&settings, name, REG_DWORD, &value, sizeof(value));
}

void REGISTRY_SetText(const char *name, const char *value)
{
    registry_Set(&settings, name, REG_SZ, value, (DWORD)strlen(value) + 1);
}

LONG RegOpenKeyEx(HKEY key, LPCSTR name, DWORD options, DWORD access, HKEY *result)
{
    HKEY opened = malloc(sizeof(*opened) + strlen(name) + 1);

    if (!opened)
        return ERROR_MORE_DATA;
    opened->values = key == HKEY_LOCAL_MACHINE ? &settings : &userValues;
    strcpy(opened->path, name);
    *result = opened;
    return ERROR_SUCCESS;
}

LONG RegCreateKeyEx(HKEY key, LPCSTR name, DWORD reserved, LPSTR className, DWORD options, DWORD access, void *security,
    HKEY *result, DWORD *disposition)
{
    return RegOpenKeyEx(key, name, options, access, result);
}

LONG RegCloseKey(HKEY key)
{
    free(key);
    return ERROR_SUCCESS;
}

LONG RegQueryValueEx(HKEY key, LPCSTR name, DWORD *reserved, DWORD *type, BYTE *data, DWORD *size)
{
    Value *value = *registry_Find(key->values, name ? name : key->path);
    const void *found = value ? (const void *)value->data : MISSING_NUMBER;
    DWORD foundSize = value ? value->size : sizeof(MISSING_NUMBER);

    if (!value && key->values == &settings)
        return ERROR_FILE_NOT_FOUND;
    if (foundSize > *size)
        return ERROR_MORE_DATA;
    *type = value ? value->type : REG_SZ;
    *size = foundSize;
    memcpy(data, found, foundSize);
    return ERROR_SUCCESS;
}

LONG RegSetValueEx(HKEY key, LPCSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size)
{
    return registry_Set(key->values, name ? name : key->path, type, data, size);
}

LONG RegDeleteKey(HKEY key, LPCSTR name)
{
    registry_Remove(key == HKEY_LOCAL_MACHINE ? &settings : &userValues, name);
    return ERROR_SUCCESS;
}
