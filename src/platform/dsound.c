#include "platform/dsound.h"

#include <math.h>

#include "platform/audio.h"

#define CHANNELS 2
#define MIXED_FRAMES 256
#define DECIBEL_PARTS 2000.0f

struct IDirectSound {
    IDirectSoundBuffer *primary;
};

/* The samples have one channel, and are shared by a sound and its duplicates. */
typedef struct {
    int references;
    int rate;
    int isWide;
    int size;
    uint8_t data[];
} Samples;

struct IDirectSoundBuffer {
    Samples *samples;
    SDL_AudioStream *stream;
    int position;
    int isPlaying;
    int isLooping;
    LONG volume;
    LONG pan;
    float gains[CHANNELS];
};

HRESULT DirectSoundCreate(void *guid, IDirectSound **device, void *outer)
{
    if (!AUDIO_Open())
        return DSERR_NODRIVER;
    *device = SDL_calloc(1, sizeof(**device));
    return *device ? DS_OK : DSERR_OUTOFMEMORY;
}

ULONG IDirectSound_Release(IDirectSound *device)
{
    SDL_free(device);
    AUDIO_Close();
    return 0;
}

HRESULT IDirectSound_SetCooperativeLevel(IDirectSound *device, HWND window, DWORD level)
{
    return DS_OK;
}

static float dsound_GetGain(LONG volume)
{
    return volume <= DSBVOLUME_MIN ? 0.0f : powf(10.0f, volume / DECIBEL_PARTS);
}

/* A pan turns down the channel on the other side. */
static void dsound_UpdateGains(IDirectSoundBuffer *buffer)
{
    float gain = dsound_GetGain(buffer->volume);

    buffer->gains[0] = gain * dsound_GetGain(-SDL_max(buffer->pan, 0));
    buffer->gains[1] = gain * dsound_GetGain(SDL_min(buffer->pan, 0));
}

static float dsound_ReadSample(const Samples *samples, int position)
{
    if (samples->isWide)
        return ((const int16_t *)samples->data)[position] / 32768.0f;
    return (samples->data[position] - 128) / 128.0f;
}

static int dsound_CountSamples(const Samples *samples)
{
    return samples->isWide ? samples->size / (int)sizeof(int16_t) : samples->size;
}

static int dsound_Mix(IDirectSoundBuffer *buffer, float *output, int frames)
{
    int count = dsound_CountSamples(buffer->samples);
    int i;

    for (i = 0; i < frames && buffer->isPlaying; i++) {
        float sample = dsound_ReadSample(buffer->samples, buffer->position);

        output[i * CHANNELS] = sample * buffer->gains[0];
        output[i * CHANNELS + 1] = sample * buffer->gains[1];
        if (++buffer->position == count) {
            buffer->position = 0;
            buffer->isPlaying = buffer->isLooping;
        }
    }
    return i;
}

static void SDLCALL dsound_Supply(void *data, SDL_AudioStream *stream, int needed, int total)
{
    IDirectSoundBuffer *buffer = data;
    float output[MIXED_FRAMES * CHANNELS];
    int frameSize = CHANNELS * sizeof(*output);
    int wasPlaying = buffer->isPlaying;

    while (needed > 0 && buffer->isPlaying) {
        int frames = SDL_min((needed + frameSize - 1) / frameSize, MIXED_FRAMES);
        int mixed = dsound_Mix(buffer, output, frames);

        SDL_PutAudioStreamData(stream, output, mixed * frameSize);
        needed -= mixed * frameSize;
    }
    if (wasPlaying && !buffer->isPlaying)
        SDL_FlushAudioStream(stream);
}

static int dsound_OpenStream(IDirectSoundBuffer *buffer)
{
    SDL_AudioSpec spec;

    spec.format = SDL_AUDIO_F32;
    spec.channels = CHANNELS;
    spec.freq = buffer->samples->rate;
    buffer->stream = SDL_CreateAudioStream(&spec, NULL);
    if (!buffer->stream)
        return 0;
    SDL_SetAudioStreamGetCallback(buffer->stream, dsound_Supply, buffer);
    return SDL_BindAudioStream(AUDIO_GetDevice(), buffer->stream);
}

static void dsound_ReleaseSamples(Samples *samples)
{
    if (samples && !--samples->references)
        SDL_free(samples);
}

static HRESULT dsound_CreateBuffer(Samples *samples, IDirectSoundBuffer **buffer)
{
    IDirectSoundBuffer *created = SDL_calloc(1, sizeof(*created));

    if (!created)
        return DSERR_OUTOFMEMORY;
    created->samples = samples;
    dsound_UpdateGains(created);
    if (samples) {
        samples->references++;
        if (!dsound_OpenStream(created)) {
            IDirectSoundBuffer_Release(created);
            return DSERR_GENERIC;
        }
    }
    *buffer = created;
    return DS_OK;
}

HRESULT IDirectSound_CreateSoundBuffer(IDirectSound *device, const DSBUFFERDESC *desc, IDirectSoundBuffer **buffer,
    void *outer)
{
    const WAVEFORMATEX *format = desc->lpwfxFormat;
    int isWide = format && format->wBitsPerSample == 16;
    Samples *samples;
    HRESULT result;

    if (desc->dwFlags & DSBCAPS_PRIMARYBUFFER)
        return dsound_CreateBuffer(NULL, buffer);
    if (!format || desc->dwBufferBytes < sizeof(int16_t) || desc->dwBufferBytes > INT32_MAX || !format->nSamplesPerSec)
        return DSERR_INVALIDPARAM;
    samples = SDL_calloc(1, sizeof(*samples) + desc->dwBufferBytes);
    if (!samples)
        return DSERR_OUTOFMEMORY;
    samples->references = 1;
    samples->rate = format->nSamplesPerSec;
    samples->isWide = isWide;
    samples->size = desc->dwBufferBytes;
    result = dsound_CreateBuffer(samples, buffer);
    dsound_ReleaseSamples(samples);
    return result;
}

HRESULT IDirectSound_DuplicateSoundBuffer(IDirectSound *device, IDirectSoundBuffer *source, IDirectSoundBuffer **dest)
{
    HRESULT result;

    if (!source)
        return DSERR_INVALIDPARAM;
    result = dsound_CreateBuffer(source->samples, dest);
    if (result == DS_OK) {
        IDirectSoundBuffer_SetVolume(*dest, source->volume);
        IDirectSoundBuffer_SetPan(*dest, source->pan);
    }
    return result;
}

ULONG IDirectSoundBuffer_Release(IDirectSoundBuffer *buffer)
{
    SDL_DestroyAudioStream(buffer->stream);
    dsound_ReleaseSamples(buffer->samples);
    SDL_free(buffer);
    return 0;
}

HRESULT IDirectSoundBuffer_SetFormat(IDirectSoundBuffer *buffer, const WAVEFORMATEX *format)
{
    return DS_OK;
}

HRESULT IDirectSoundBuffer_SetVolume(IDirectSoundBuffer *buffer, LONG volume)
{
    if (!buffer)
        return DSERR_INVALIDPARAM;
    buffer->volume = SDL_clamp(volume, DSBVOLUME_MIN, 0);
    if (buffer->samples) {
        SDL_LockAudioStream(buffer->stream);
        dsound_UpdateGains(buffer);
        SDL_UnlockAudioStream(buffer->stream);
    } else {
        SDL_SetAudioDeviceGain(AUDIO_GetDevice(), dsound_GetGain(buffer->volume));
    }
    return DS_OK;
}

HRESULT IDirectSoundBuffer_GetVolume(IDirectSoundBuffer *buffer, LONG *volume)
{
    if (!buffer)
        return DSERR_INVALIDPARAM;
    *volume = buffer->volume;
    return DS_OK;
}

HRESULT IDirectSoundBuffer_SetPan(IDirectSoundBuffer *buffer, LONG pan)
{
    if (!buffer)
        return DSERR_INVALIDPARAM;
    SDL_LockAudioStream(buffer->stream);
    buffer->pan = SDL_clamp(pan, DSBPAN_LEFT, DSBPAN_RIGHT);
    dsound_UpdateGains(buffer);
    SDL_UnlockAudioStream(buffer->stream);
    return DS_OK;
}

HRESULT IDirectSoundBuffer_SetFrequency(IDirectSoundBuffer *buffer, DWORD frequency)
{
    if (!buffer || !buffer->samples)
        return DSERR_INVALIDPARAM;
    SDL_SetAudioStreamFrequencyRatio(buffer->stream, (float)frequency / buffer->samples->rate);
    return DS_OK;
}

HRESULT IDirectSoundBuffer_Play(IDirectSoundBuffer *buffer, DWORD reserved, DWORD priority, DWORD flags)
{
    if (!buffer)
        return DSERR_INVALIDPARAM;
    SDL_LockAudioStream(buffer->stream);
    buffer->isLooping = (flags & DSBPLAY_LOOPING) != 0;
    buffer->isPlaying = 1;
    SDL_UnlockAudioStream(buffer->stream);
    return DS_OK;
}

HRESULT IDirectSoundBuffer_Stop(IDirectSoundBuffer *buffer)
{
    if (!buffer)
        return DSERR_INVALIDPARAM;
    SDL_LockAudioStream(buffer->stream);
    buffer->isPlaying = 0;
    SDL_ClearAudioStream(buffer->stream);
    SDL_UnlockAudioStream(buffer->stream);
    return DS_OK;
}

HRESULT IDirectSoundBuffer_GetStatus(IDirectSoundBuffer *buffer, DWORD *status)
{
    if (!buffer)
        return DSERR_INVALIDPARAM;
    SDL_LockAudioStream(buffer->stream);
    *status = buffer->isPlaying ? DSBSTATUS_PLAYING : 0;
    SDL_UnlockAudioStream(buffer->stream);
    return DS_OK;
}

HRESULT IDirectSoundBuffer_Lock(IDirectSoundBuffer *buffer, DWORD offset, DWORD size, void **first, DWORD *firstSize,
    void **second, DWORD *secondSize, DWORD flags)
{
    if (!buffer || !buffer->samples || offset > (DWORD)buffer->samples->size || size > buffer->samples->size - offset)
        return DSERR_INVALIDPARAM;
    *first = buffer->samples->data + offset;
    *firstSize = size;
    *second = NULL;
    *secondSize = 0;
    return DS_OK;
}

HRESULT IDirectSoundBuffer_Unlock(IDirectSoundBuffer *buffer, void *first, DWORD firstSize, void *second,
    DWORD secondSize)
{
    return DS_OK;
}
