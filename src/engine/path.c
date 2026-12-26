#include "engine/path.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "engine/config.h"
#include "engine/debug.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/platform.h"

#define INSTALL_PATH_SIZE 1004
#define MAX_DRIVES 16
#define DRIVE_PATH_SIZE 32
#define UPDATE_COUNT 3

char PATH_language[PATH_SIZE] = "no";

static int packed;
static int updateCount;
static char installPath[INSTALL_PATH_SIZE];
static char formatBuffer[PATH_SIZE];
char PATH_resources[PATH_SIZE];
char PATH_languages[PATH_SIZE];
char PATH_swap[PATH_SIZE];
char PATH_screenshots[PATH_SIZE];
char PATH_profiles[PATH_SIZE];
char PATH_layouts[PATH_SIZE];
char PATH_cdDrive[PATH_SIZE];
char PATH_cdResources[PATH_SIZE];
char PATH_cdName[PATH_NAME_SIZE];

static int path_IsSeparator(int c);
static int path_FindCD(char *drive);
static int path_ListCDDrives(char **drives, int count);
static int path_CountUpdates(void);

void PATH_Normalize(char *dest, char *path)
{
    char buffer[MAX_PATH];
    char *parent;
    int i;

    strcpy(dest, path);
    for (i = 0; dest[i]; i++) {
        if (dest[i] == '/')
            dest[i] = '\\';
    }
    strcpy(buffer, "");
    while ((parent = strstr(dest, "\\..")) != NULL) {
        int length = parent - dest;

        strncpy(buffer, dest, length);
        buffer[length] = '\0';
        *strrchr(buffer, '\\') = '\0';
        strcat(buffer, parent + 3);
        strcpy(dest, buffer);
    }
}

void PATH_Join(char *dest, char *directory, char *name)
{
    int length = strlen(directory);

    if (!length) {
        strcpy(dest, name);
    } else if (!strlen(name)) {
        strcpy(dest, directory);
    } else {
        if (path_IsSeparator(directory[length - 1]))
            length--;
        if (path_IsSeparator(*name))
            name++;
        strncpy(dest, directory, length);
        sprintf(dest + length, "\\%s", name);
    }
}

static int path_IsSeparator(int c)
{
    return c == '\\' || c == '/';
}

int PATH_Init(void)
{
    UINT errorMode;

    packed = 1;
    CONFIG_GetInt("Packed", &packed);
    if (!CONFIG_GetString("Resource Path", installPath, sizeof(installPath)))
        DEBUG_Error(LANGUAGE_GetText("paths:NOREGISTRY"), "Resource Path");
    PATH_Join(PATH_swap, installPath, "Swap");
    PATH_Join(PATH_resources, installPath, "Data");
    PATH_Join(PATH_languages, installPath, "Language");
    CONFIG_GetString("Language", PATH_language, sizeof(PATH_language));
    if (!CONFIG_GetString("Data Path", installPath, sizeof(installPath)))
        DEBUG_Error(LANGUAGE_GetText("paths:NOREGISTRY"), "Data Path");
    PATH_Join(PATH_screenshots, installPath, "ScreenShot");
    PATH_Join(PATH_profiles, installPath, "Profiles");
    PATH_Join(PATH_layouts, installPath, "Layouts");
    errorMode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    updateCount = path_CountUpdates();
    if (path_FindCD(PATH_cdDrive)) {
        GetVolumeInformation(PATH_cdDrive, PATH_cdName, sizeof(PATH_cdName), NULL, NULL, NULL, NULL, 0);
        PATH_Join(PATH_cdResources, PATH_cdDrive, "Data");
    }
    SetErrorMode(errorMode);
    return 1;
}

static int path_FindCD(char *drive)
{
    char drives[MAX_DRIVES][DRIVE_PATH_SIZE] = {0};
    char *list[MAX_DRIVES];
    char path[DRIVE_PATH_SIZE];
    int count;
    int i;

    for (i = 0; i < MAX_DRIVES; i++)
        list[i] = drives[i];
    count = path_ListCDDrives(list, LENGTH(list));
    for (i = 0; i < count; i++) {
        HANDLE file;

        PATH_Join(path, list[i], "bin\\fgp.exe");
        file = CreateFile(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
            strcpy(drive, list[i]);
            return 1;
        }
    }
    return 0;
}

static int path_ListCDDrives(char **drives, int count)
{
    char root[] = "A:\\";
    int found = 0;
    DWORD mask = GetLogicalDrives();

    while (found < count && mask) {
        if ((mask & 1) && GetDriveType(root) == DRIVE_CDROM) {
            strncpy(drives[found], root, 2);
            drives[found][2] = '\0';
            found++;
        }
        root[0]++;
        mask >>= 1;
    }
    return found;
}

static int path_CountUpdates(void)
{
    return UPDATE_COUNT;
}

char *PATH_Format(char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    vsprintf(formatBuffer, format, arguments);
    va_end(arguments);
    return formatBuffer;
}

int PATH_IsPacked(void)
{
    return packed;
}

int PATH_GetUpdateCount(void)
{
    return updateCount;
}
