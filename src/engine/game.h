#pragma once

#include "engine/package.h"
#include "engine/scene.h"

extern Scene *GAME_scenes[];
extern int GAME_sceneCount;
extern int GAME_isOriginal;
extern char GAME_sceneIndexKey[];
extern char GAME_raceKey[];
extern char GAME_letterSortKey[];
extern char GAME_buildACarKey[];
extern char GAME_activityKey[];
extern char GAME_animSeqKey[];
extern char GAME_unusedKey[];
extern char GAME_mountainKey[];

void *GAME_GetWindow(void);
char *GAME_GetLastVisited(SceneType type, int *time);
void GAME_GoBack(void);
Scene *GAME_FindScene(char *name);
void GAME_StartScene(char *name, intptr_t data);
void GAME_EndScene(void);
void GAME_SetScene(char *name, intptr_t data);
char *GAME_GetSceneTitle(char *name);
char *GAME_GetTitle(void);
void GAME_LoadLanguage(void);
int GAME_Init(void *instance, void *window);
int GAME_Start(char *name);
void GAME_Quit(void);
void GAME_Exit(void);
int GAME_Run(void);
int GAME_DrawFrame(void);
int GAME_IsActive(void);
int GAME_IsPaused(void);
void GAME_Pause(int paused);
void GAME_SetActive(int active);
void GAME_ShowLoading(void);
File *GAME_OpenFile(char *path);
void GAME_Login(char *name);
void GAME_SetInProgress(int inProgress);
void GAME_VisitSubgames(void);
void GAME_VisitStoryPages(void);
void GAME_VisitActivities(void);
void GAME_VisitAll(void);
int GAME_GetLowestLevel(void);
int GAME_CopyFile(char *source, char *dest);
