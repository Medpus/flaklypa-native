#pragma once

#include "engine/platform.h"

typedef struct {
    DWORD size;
    WORD format;
    WORD channels;
    DWORD sampleRate;
    DWORD bytesPerSecond;
    WORD blockAlign;
    WORD bitsPerSample;
    struct IDirectSoundBuffer *buffer;
} Sound;

int SOUND_Init(void);
int SOUND_Exit(void);
void *SOUND_GetDevice(void);
int SOUND_SetFormat(int bits, int rate);
int SOUND_SetMasterVolume(int volume);
void SOUND_Update(void);
Sound *SOUND_LoadSample(char *path);
int SOUND_Play(Sound *sound, int loop);
int SOUND_SetVolume(Sound *sound, int volume);
int SOUND_Duplicate(Sound *dest, Sound *source);
int SOUND_Stop(Sound *sound);
int SOUND_Release(Sound *sound);
int SOUND_Destroy(Sound *sound);
int SOUND_SetPan(Sound *sound, float pan);
int SOUND_SetPitch(Sound *sound, float pitch);
int SOUND_IsPlaying(Sound *sound);
