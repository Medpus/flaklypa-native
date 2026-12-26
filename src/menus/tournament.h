#pragma once

#include "dialogs/hiscore.h"
#include "engine/scene.h"

#define TOURNAMENT_MAX_PLAYERS 8
#define TOURNAMENT_MAX_GAMES 12

extern Scene TOURNAMENT_scene;

void TOURNAMENT_ConfirmAbort(void);
int TOURNAMENT_IsLastGame(void);
int TOURNAMENT_IsActive(void);
int TOURNAMENT_GetPlayer(char **name, int *level);
int TOURNAMENT_GetGame(int index, char **name, char **title, int *version);
int TOURNAMENT_GetCurrentGame(char **name, int *version);
int TOURNAMENT_GetScores(int index, HiscoreTable *table);
int TOURNAMENT_GetPlayers(char **names, int *levels, int count);
int TOURNAMENT_GetGameNames(char **names, int count);
void TOURNAMENT_ShowPlayerReady(void);
void TOURNAMENT_AddScore(int score);
void TOURNAMENT_NextPlayer(void);
void TOURNAMENT_NextGame(void);
