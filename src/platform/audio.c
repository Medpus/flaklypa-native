#include "platform/audio.h"

static SDL_AudioDeviceID device;

int AUDIO_Open(void)
{
    if (!device && SDL_InitSubSystem(SDL_INIT_AUDIO))
        device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    return device != 0;
}

void AUDIO_Close(void)
{
    SDL_CloseAudioDevice(device);
    device = 0;
}

void AUDIO_Pause(int paused)
{
    if (paused)
        SDL_PauseAudioDevice(device);
    else
        SDL_ResumeAudioDevice(device);
}

SDL_AudioDeviceID AUDIO_GetDevice(void)
{
    return device;
}
