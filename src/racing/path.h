#pragma once

#include "racing/race.h"

int PATH_LoadRacePath(char *file, Track *track);
void PATH_FreeRacePath(Track *track);
void PATH_Drive(Driver *driver);
void PATH_SetZoom(float zoom);
float PATH_GetFrameTime(void);
Track *PATH_GetTrack(void);
void PATH_ZoomCars(void);
