#pragma once

#include "engine/draw.h"
#include "engine/package.h"
#include "platform/smack.h"

#define TRACK_COUNT 7

typedef struct Player {
    Smack *smack;
    Surface *surface;
    int loop;
    int playing;
    int finished;
    float volume[TRACK_COUNT];
    float pan;
    File *file;
} Player;

void PLAYER_SetBufferFormat(void);
void PLAYER_Init(void *soundDevice);
void PLAYER_Exit(void);
int PLAYER_Destroy(Player *player);
int PLAYER_IsFinished(Player *player);
void PLAYER_SetFrameRate(int rate);
Player *PLAYER_Create(char *path, int loop);
Player *PLAYER_CreateMusic(char *path, int loop);
void PLAYER_Start(Player *player);
void PLAYER_Loop(Player *player);
void PLAYER_Stop(Player *player);
void PLAYER_SetVolume(Player *player, float volume, int track);
Surface *PLAYER_GetSurface(Player *player);
int PLAYER_Update(Player *player);
int PLAYER_ShowFrame(Player *player, int frame);
int PLAYER_GotoFrame(Player *player, int frame);
Player *PLAYER_CreateDirect(char *path, int loop);
void PLAYER_StartDirect(Player *player);
int PLAYER_UpdateDirect(Player *player, int x, int y, SurfaceDesc *desc);
void PLAYER_GetSize(Player *player, int *width, int *height);
int PLAYER_GetFrameCount(Player *player);
int PLAYER_GetFrame(Player *player);
int PLAYER_GetUpdateRect(Player *player, Rect *rect);
