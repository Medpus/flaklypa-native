#pragma once

#define PATH_SIZE 1024
#define PATH_NAME_SIZE 64

extern char PATH_language[PATH_SIZE];
extern char PATH_resources[PATH_SIZE];
extern char PATH_languages[PATH_SIZE];
extern char PATH_cdResources[PATH_SIZE];
extern char PATH_swap[PATH_SIZE];
extern char PATH_screenshots[PATH_SIZE];
extern char PATH_profiles[PATH_SIZE];
extern char PATH_layouts[PATH_SIZE];
extern char PATH_cdDrive[PATH_SIZE];
extern char PATH_cdName[PATH_NAME_SIZE];

int PATH_Init(void);
void PATH_Normalize(char *dest, char *path);
void PATH_Join(char *dest, char *directory, char *name);
char *PATH_Format(char *format, ...);
int PATH_IsPacked(void);
int PATH_GetUpdateCount(void);
