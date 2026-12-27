#pragma once

#define INI_NAME_SIZE 64

typedef struct IniSection IniSection;

typedef struct {
    char section[INI_NAME_SIZE];
    IniSection *sections;
    int sectionCount;
    int sectionCapacity;
    int line;
    char text[1];
} Ini;

Ini *INI_Load(char *path);
Ini *INI_FromString(const char *text);
void INI_Free(Ini *ini);
int INI_SetSection(Ini *ini, char *name);
char *INI_GetString(Ini *ini, char *section, char *key, char *fallback);
int INI_CopyString(Ini *ini, char *section, char *key, char *dest, char *fallback);
int INI_GetInt(Ini *ini, char *section, char *key, int fallback);
float INI_GetFloat(Ini *ini, char *section, char *key, float fallback);
int INI_GetSectionCount(Ini *ini);
int INI_GetSectionName(Ini *ini, int index, char *dest);
