#pragma once

#include "engine/scene.h"

#define SOUNDDLG_OK 1
#define SOUNDDLG_CANCEL 2

#define SOUNDDLG_SUBTITLES 0x100

#define SOUNDDLG_SAMPLE_COUNT 3

#define SOUNDDLG_KEEP_VOLUME -1.0f

enum {
    SOUNDDLG_PLAY_SAMPLE,
    SOUNDDLG_STOP_SAMPLE
};

typedef void (*SoundCallback)(int action, int channel, float volume);

extern Anim SOUNDDLG_samples[SOUNDDLG_SAMPLE_COUNT];
extern SoundCallback SOUNDDLG_callback;

int SOUNDDLG_ShowVolumes(char **texts, float *volumes, SoundCallback callback);
int SOUNDDLG_Show(int options, int *subtitles, char *languages);
