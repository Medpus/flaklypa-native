#pragma once

#include <SDL3/SDL.h>

/* The sound card. Every sound is a stream of its own, and SDL mixes them. */
int AUDIO_Open(void);
void AUDIO_Close(void);
void AUDIO_Pause(int paused);
SDL_AudioDeviceID AUDIO_GetDevice(void);
