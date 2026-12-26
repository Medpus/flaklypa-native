#include "engine/config.h"

#include <stdio.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/platform.h"

#define REGISTRY_KEY "SOFTWARE\\CapricornuS AS\\Fl\xe5klypa Grand Prix\\1.00.000"
#define USER_VALUE_SIZE 32

static int config_QueryInt(HKEY root, char *key, char *name, int *value);
static int config_Warning(char *message, char *name);
static int config_SetString(HKEY root, char *key, char *name, char *value, DWORD size);

static int config_QueryString(HKEY root, char *key, char *name, char *value, int size)
{
    HKEY handle;
    DWORD type;

    if (RegOpenKeyEx(root, key, 0, KEY_QUERY_VALUE, &handle) == ERROR_SUCCESS) {
        DWORD length = size;
        LONG error = RegQueryValueEx(handle, name, NULL, &type, (BYTE *)value, &length);

        RegCloseKey(handle);
        if (error == ERROR_SUCCESS && type == REG_SZ)
            return 1;
    }
    return 0;
}

int CONFIG_GetInt(char *name, int *value)
{
    return config_QueryInt(HKEY_LOCAL_MACHINE, REGISTRY_KEY, name, value);
}

static int config_QueryInt(HKEY root, char *key, char *name, int *value)
{
    HKEY handle;
    DWORD type;
    DWORD size;
    LONG error;

    if (RegOpenKeyEx(root, key, 0, KEY_QUERY_VALUE, &handle) != ERROR_SUCCESS) {
        DEBUG_Warning("CONFIG_GetInt: unable to open key \"HKEY_LOCAL_MACHINE\\%s\"", key);
        return 0;
    }
    size = sizeof(*value);
    error = RegQueryValueEx(handle, name, NULL, &type, (BYTE *)value, &size);
    RegCloseKey(handle);
    if (error != ERROR_SUCCESS)
        return config_Warning("CONFIG_GetInt: unable to query value", name);
    if (type != REG_DWORD)
        return config_Warning("CONFIG_GetInt: value has wrong type", name);
    if (size != sizeof(*value))
        return config_Warning("CONFIG_GetInt: value has wrong size", name);
    return 1;
}

static int config_Warning(char *message, char *name)
{
    DEBUG_Warning("%s \"HKEY_LOCAL_MACHINE\\%s\\%s\"", message, REGISTRY_KEY, name);
    return 0;
}

int CONFIG_GetUserHex(char *key)
{
    char text[USER_VALUE_SIZE];
    unsigned int value;

    config_QueryString(HKEY_CURRENT_USER, key, NULL, text, sizeof(text));
    sscanf(text, "%X", &value);
    return value;
}

int CONFIG_GetString(char *name, char *value, int size)
{
    int found = config_QueryString(HKEY_LOCAL_MACHINE, REGISTRY_KEY, name, value, size);

    if (!found)
        DEBUG_Warning("CONFIG_GetString: unable to open key \"HKEY_LOCAL_MACHINE\\%s\\%s\"", REGISTRY_KEY, name);
    return found;
}

int CONFIG_SetUserString(char *key, char *value)
{
    return config_SetString(HKEY_CURRENT_USER, key, NULL, value, strlen(value) + 1);
}

static int config_SetString(HKEY root, char *key, char *name, char *value, DWORD size)
{
    HKEY handle;
    DWORD disposition;
    LONG error;

    if (RegCreateKeyEx(root, key, 0, "", REG_OPTION_VOLATILE, KEY_WRITE, NULL, &handle, &disposition) != ERROR_SUCCESS)
        return 0;
    error = RegSetValueEx(handle, name, 0, REG_SZ, (BYTE *)value, size);
    RegCloseKey(handle);
    return error == ERROR_SUCCESS;
}

static int config_DeleteKey(HKEY root, char *key)
{
    return RegDeleteKey(root, key) == ERROR_SUCCESS;
}

int CONFIG_DeleteUserKey(char *key)
{
    return config_DeleteKey(HKEY_CURRENT_USER, key);
}
