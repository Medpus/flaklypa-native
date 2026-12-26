#pragma once

#include "dialogs/hiscore.h"
#include "engine/scene.h"

typedef struct {
    int elapsed;
    int delta;
    int start;
    int previous;
    int stopTime;
    int stopped;
} Stopwatch;

extern Scene RACEMENU_scene;

void RACEMENU_SetNewTimes(int added);
HiscoreEntry *RACEMENU_GetRaceEntry(void);
HiscoreEntry *RACEMENU_GetLapEntry(void);
int *RACEMENU_GetRacePositions(void);
int *RACEMENU_GetLapPositions(void);

int RACEMENU_GetTime(void);
void RACEMENU_ResetStopwatch(Stopwatch *watch);
int RACEMENU_GetElapsed(Stopwatch *watch);
int RACEMENU_GetDelta(Stopwatch *watch);
void RACEMENU_StopStopwatch(Stopwatch *watch);
