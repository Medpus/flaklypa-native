#pragma once

enum {
    MUSIC_PROFILE,
    MUSIC_SCENE,
    MUSIC_OVERRIDE,
    MUSIC_LEVEL_COUNT
};

enum {
    MUSIC_SOUND,
    MUSIC_SPEECH,
    MUSIC_BACKGROUND,
    MUSIC_CHANNEL_COUNT
};

void MUSIC_StartAmbient(void);
void MUSIC_Play(char *name, int restart);
void MUSIC_Stop(void);
void MUSIC_Update(void);
float MUSIC_GetVolume(int level, int channel);
float MUSIC_GetMusicVolume(void);
float MUSIC_GetSoundVolume(void);
float MUSIC_GetSpeechVolume(void);
void MUSIC_SetVolume(int level, int channel, float volume);
void MUSIC_LoadSettings(void);
void MUSIC_SaveSettings(void);
void MUSIC_LoadSceneVolumes(void);
void MUSIC_Pause(void);
void MUSIC_Resume(void);
