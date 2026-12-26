#pragma once

#include "dialogs/hiscore.h"
#include "engine/platform.h"

#define PROFILE_NAME_SIZE 28
#define PROFILE_AWARDS 8
#define PROFILE_MAX_PROFILES 64

typedef struct {
    char name[PROFILE_NAME_SIZE];
    int month;
    int day;
    int time;
    char file[MAX_PATH];
} Profile;

typedef struct {
    int count;
    int time;
} Visit;

void PROFILE_Unload(void);
void PROFILE_Exit(void);
int PROFILE_Find(char *name, Profile *profiles, int count);
int PROFILE_FindLatest(Profile *profiles, int count);
int PROFILE_Create(char *name, int month, int day);
int PROFILE_Delete(char *name);
int PROFILE_GetVisit(char *section, Visit *visit);
int PROFILE_GetHiscores(char *section, int level, HiscoreTable *table);
int PROFILE_GetData(char *section, int id, void *data, int size);
int PROFILE_SetData(char *section, int id, void *data, int size);
int PROFILE_GetAwards(int *awards);
int PROFILE_SetAwards(int *awards);
int PROFILE_SetSectionHiscores(int level, HiscoreTable *table);
int PROFILE_GetSectionHiscores(int level, HiscoreTable *table);
int PROFILE_CollectHiscores(char *section, int level, HiscoreTable *tables, int count);
int PROFILE_SetSectionData(int id, void *data, int size);
int PROFILE_SetSectionDataPair(int id, void *data, int size, int otherId, void *other, int otherSize);
int PROFILE_GetSectionData(int id, void *data, int size);
char *PROFILE_GetName(void);
char *PROFILE_GetSection(void);
int PROFILE_Load(char *name);
int PROFILE_AddVisit(char *section);
