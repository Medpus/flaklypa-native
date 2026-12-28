#pragma once

#include <SDL3/SDL.h>

/* Starts a silent background check for a newer GitHub release and pushes eventType if one is found. */
void UPDATE_Start(Uint32 eventType);

/* Stops delivering results to the launcher without waiting for any pending network request. */
void UPDATE_Stop(void);

/* Copies the newer version string (for example "1.4.0") into text and returns 1 when an update is available. */
int UPDATE_GetVersion(char *text, size_t size);

/* Opens the latest GitHub release page in the system browser. */
void UPDATE_OpenPage(void);
