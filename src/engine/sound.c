#include "engine/sound.h"

#include <stdlib.h>
#include <string.h>

#include "platform/dsound.h"

#include "engine/debug.h"
#include "engine/game.h"
#include "engine/macros.h"
#include "engine/package.h"

#define FOURCC(a, b, c, d) ((a) | (b) << 8 | (c) << 16 | (d) << 24)

typedef struct {
    DSBUFFERDESC base;
    DWORD algorithm[4];
} SoundBufferDesc;

typedef struct {
    Sound *sound;
    HANDLE event;
    void (*callback)(Sound *sound, void *data);
    void *data;
} SoundEvent;

static IDirectSoundBuffer *primary;
static int eventCount;
static int disabled;
static IDirectSound *device;
static SoundEvent *events;
static LONG originalVolume;

static void sound_WarnError(HRESULT result);
static int sound_GetMasterVolume(LONG *volume);
static int sound_LoadSample(File *file, Sound *sound);
static int sound_LoadHeader(File *file, Sound *sound);
static int sound_CheckSample(Sound *sound);
static int sound_CreateBuffer(Sound *sound);
static int sound_LoadData(File *file, Sound *sound);
static int sound_ReadData(File *file, Sound *sound, void *data, DWORD size);

int SOUND_Init(void)
{
    SoundBufferDesc desc;
    HRESULT result;

    result = DirectSoundCreate(NULL, &device, NULL);
    if (result != DS_OK) {
        disabled = 1;
        device = NULL;
        sound_WarnError(result);
        DEBUG_Warning("SOUND_Init: DirectSoundCreate failed");
        return 0;
    }
    result = IDirectSound_SetCooperativeLevel(device, GAME_GetWindow(), DSSCL_EXCLUSIVE);
    if (result != DS_OK) {
        disabled = 1;
        sound_WarnError(result);
        DEBUG_Warning("SOUND_Init: IDirectSound::SetCooperativeLevel failed");
        return 0;
    }
    memset(&desc, 0, sizeof(desc));
    desc.base.dwSize = sizeof(desc);
    desc.base.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRLVOLUME;
    desc.base.dwBufferBytes = 0;
    desc.base.lpwfxFormat = NULL;
    result = IDirectSound_CreateSoundBuffer(device, &desc.base, &primary, NULL);
    if (result != DS_OK) {
        disabled = 1;
        sound_WarnError(result);
        DEBUG_Warning("SOUND_Init: IDirectSound::CreateSoundBuffer failed");
        return 0;
    }
    sound_GetMasterVolume(&originalVolume);
    return 1;
}

static void sound_WarnError(HRESULT result)
{
    char *message;

    switch (result) {
    case DSERR_GENERIC:
        message = "An undetermined error occurred inside the DirectSound subsystem.";
        break;
    case DSERR_UNSUPPORTED:
        message = "The function called is not supported at this time.";
        break;
    case DSERR_NOAGGREGATION:
        message = "The object does not support aggregation.";
        break;
    case DSERR_OUTOFMEMORY:
        message = "The DirectSound subsystem could not allocate sufficient memory to complete the caller's request.";
        break;
    case DSERR_INVALIDPARAM:
        message = "An invalid parameter was passed to the returning function.";
        break;
    case DSERR_INVALIDCALL:
        message = "This function is not valid for the current state of this object.";
        break;
    case DSERR_CONTROLUNAVAIL:
        message = "The control (volume, pan, and so forth) requested by the caller is not available.";
        break;
    case DSERR_ALLOCATED:
        message =
            "The request failed because resources, such as a priority level, were already in use by another caller.";
        break;
    case DSERR_PRIOLEVELNEEDED:
        message = "The caller does not have the priority level required for the function to succeed.";
        break;
    case DSERR_ALREADYINITIALIZED:
        message = "The object is already initialized.";
        break;
    case DSERR_NODRIVER:
        message = "No sound driver is available for use.";
        break;
    case DSERR_BADFORMAT:
        message = "The specified wave format is not supported.";
        break;
    case DSERR_BUFFERLOST:
        message = "The buffer memory has been lost and must be restored.";
        break;
    default:
        message = "No description exist for event.";
        break;
    case DS_OK:
        message = "The request completed successfully.";
        break;
    case DSERR_UNINITIALIZED:
        message =
            "The IDirectSound::Initialize method has not been called or has not been called successfully before other methods were called.";
        break;
    case DSERR_OTHERAPPHASPRIO:
        message = "This value is obsolete and is not used.";
        break;
    }
    DEBUG_Warning("DirectSound: %s", message);
}

int SOUND_Exit(void)
{
    SOUND_SetMasterVolume(originalVolume);
    if (primary)
        IDirectSoundBuffer_Release(primary);
    if (device)
        IDirectSound_Release(device);
    return 1;
}

void *SOUND_GetDevice(void)
{
    return device;
}

int SOUND_SetFormat(int bits, int rate)
{
    WAVEFORMATEX format;
    HRESULT result;

    if (!disabled) {
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = 2;
        format.nSamplesPerSec = rate;
        format.nAvgBytesPerSec = rate * (bits / 8) * 2;
        format.nBlockAlign = bits * 2 / 8;
        format.wBitsPerSample = bits;
        format.cbSize = 0;
        result = IDirectSoundBuffer_SetFormat(primary, &format);
        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_SetFormat: IDirectSoundBuffer::SetFormat failed");
            return 0;
        }
    }
    return 1;
}

int SOUND_SetMasterVolume(int volume)
{
    if (!disabled) {
        HRESULT result = IDirectSoundBuffer_SetVolume(primary, volume);

        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_SetVolume: IDirectSoundBuffer::SetVolume failed");
            return 0;
        }
    }
    return 1;
}

static int sound_GetMasterVolume(LONG *volume)
{
    if (!disabled) {
        HRESULT result = IDirectSoundBuffer_GetVolume(primary, volume);

        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_GetVolume: IDirectSoundBuffer::GetVolume failed");
            return 0;
        }
    }
    return 1;
}

int SOUND_Duplicate(Sound *dest, Sound *source)
{
    if (!disabled) {
        HRESULT result;

        if (dest->buffer)
            SOUND_Release(dest);
        result = IDirectSound_DuplicateSoundBuffer(device, source->buffer, &dest->buffer);
        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_SoundDuplicate: IDirectSound::DuplicateSoundBuffer failed");
            return 0;
        }
    }
    return 1;
}

int SOUND_Play(Sound *sound, int loop)
{
    if (!disabled) {
        HRESULT result = IDirectSoundBuffer_Play(sound->buffer, 0, 0, loop ? DSBPLAY_LOOPING : 0);

        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_SoundPlay: IDirectSoundBuffer::Play failed");
            return 0;
        }
    }
    return 1;
}

int SOUND_Stop(Sound *sound)
{
    if (!disabled) {
        HRESULT result = IDirectSoundBuffer_Stop(sound->buffer);

        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_SoundStop: IDirectSoundBuffer::Stop failed");
            return 0;
        }
    }
    return 1;
}

int SOUND_Release(Sound *sound)
{
    if (disabled)
        return 1;

    if (SOUND_IsPlaying(sound))
        SOUND_Stop(sound);
    if (sound->buffer)
        IDirectSoundBuffer_Release(sound->buffer);
    sound->buffer = NULL;

    return 1;
}

int SOUND_Destroy(Sound *sound)
{
    if (!SOUND_Release(sound))
        return 0;
    free(sound);
    return 1;
}

static int sound_ConvertVolume(int volume)
{
    Unrounded level = volume * 0.01f;

    if (level < 0.1f)
        level *= 7.5f;
    else
        level = (level - 0.1f) * (float)(0.25f / 0.9f) + 0.75f;
    return (int)(level * -(DSBVOLUME_MIN) + DSBVOLUME_MIN);
}

int SOUND_SetVolume(Sound *sound, int volume)
{
    if (!disabled) {
        HRESULT result = IDirectSoundBuffer_SetVolume(sound->buffer, sound_ConvertVolume(-volume));

        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_SoundSetVolume: IDirectSoundBuffer::SetVolume failed");
            return 0;
        }
    }
    return 1;
}

int SOUND_SetPan(Sound *sound, float pan)
{
    if (!disabled) {
        HRESULT result;
        int value;

        if (pan < -1.0f)
            pan = -1.0f;
        else if (1.0f < pan)
            pan = 1.0f;
        if (pan < 0.0f)
            value = ROUNDF(pan * -(DSBPAN_LEFT));
        else if (0.0f < pan)
            value = ROUNDF(pan * DSBPAN_RIGHT);
        else
            value = 0;
        result = IDirectSoundBuffer_SetPan(sound->buffer, value);
        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_SoundSetPan: IDirectSoundBuffer::SetPan failed");
            return 0;
        }
    }
    return 1;
}

int SOUND_SetPitch(Sound *sound, float pitch)
{
    if (!disabled) {
        HRESULT result;
        int frequency = (int)(sound->sampleRate * pitch);

        if (frequency < DSBFREQUENCY_MIN)
            frequency = DSBFREQUENCY_MIN;
        else if (frequency > DSBFREQUENCY_MAX)
            frequency = DSBFREQUENCY_MAX;
        result = IDirectSoundBuffer_SetFrequency(sound->buffer, frequency);
        if (result != DS_OK) {
            sound_WarnError(result);
            DEBUG_Warning("SOUND_SoundSetPitch: IDirectSoundBuffer::SetFrequency failed");
            return 0;
        }
    }
    return 1;
}

int SOUND_IsPlaying(Sound *sound)
{
    DWORD status;
    HRESULT result;

    if (disabled)
        return 0;
    result = IDirectSoundBuffer_GetStatus(sound->buffer, &status);
    if (result != DS_OK) {
        sound_WarnError(result);
        DEBUG_Warning("SOUND_IsPlaying: IDirectSoundBuffer::GetStatus failed");
        return 0;
    }
    return status & DSBSTATUS_PLAYING;
}

Sound *SOUND_LoadSample(char *path)
{
    File *file;
    Sound *sound;

    if (disabled)
        return NULL;
    file = GAME_OpenFile(path);
    if (!file) {
        DEBUG_Warning("SOUND_SoundLoadSample(%s): GAME_OpenFile() failed", path);
        return NULL;
    }
    sound = malloc(sizeof(*sound));
    if (!sound) {
        DEBUG_Warning("SOUND_SoundLoadSample(%s): malloc failed", path);
        FILE_Close(file);
        return NULL;
    }
    memset(sound, 0, sizeof(*sound));
    if (!sound_LoadSample(file, sound)) {
        DEBUG_Warning("SOUND_SoundLoadSample(%s): sound_SoundLoadSample failed", path);
        free(sound);
        FILE_Close(file);
        return NULL;
    }
    FILE_Close(file);
    return sound;
}

static int sound_LoadSample(File *file, Sound *sound)
{
    if (!sound_LoadHeader(file, sound)) {
        DEBUG_Warning("sound_SoundLoadSample: sound_SoundLoadSampleHeader failed");
        return 0;
    }
    if (!sound_CheckSample(sound)) {
        DEBUG_Warning("sound_SoundLoadSample: sound_SoundCheckSample failed");
        return 0;
    }
    if (!sound_CreateBuffer(sound)) {
        DEBUG_Warning("sound_SoundLoadSample: sound_SoundCreateSound failed");
        return 0;
    }
    if (!sound_LoadData(file, sound)) {
        DEBUG_Warning("sound_SoundLoadSample: sound_SoundLoadSampleData failed");
        return 0;
    }
    return 1;
}

static int sound_LoadHeader(File *file, Sound *sound)
{
    DWORD tag;
    DWORD riffSize;
    DWORD size;

    FILE_Read(&tag, sizeof(tag), 1, file);
    if (tag != FOURCC('R', 'I', 'F', 'F'))
        return 0;
    FILE_Read(&riffSize, sizeof(riffSize), 1, file);
    FILE_Read(&tag, sizeof(tag), 1, file);
    if (tag != FOURCC('W', 'A', 'V', 'E'))
        return 0;
    FILE_Read(&tag, sizeof(tag), 1, file);
    FILE_Read(&size, sizeof(size), 1, file);
    FILE_Tell(file);
    if (tag != FOURCC('f', 'm', 't', ' '))
        return 0;
    FILE_Read(&sound->format, sizeof(sound->format), 1, file);
    if (sound->format != WAVE_FORMAT_PCM)
        return 0;
    FILE_Read(&sound->channels, sizeof(sound->channels), 1, file);
    FILE_Read(&sound->sampleRate, sizeof(sound->sampleRate), 1, file);
    FILE_Read(&sound->bytesPerSecond, sizeof(sound->bytesPerSecond), 1, file);
    FILE_Read(&sound->blockAlign, sizeof(sound->blockAlign), 1, file);
    FILE_Read(&sound->bitsPerSample, sizeof(sound->bitsPerSample), 1, file);
    while (!FILE_AtEnd(file)) {
        FILE_Read(&tag, sizeof(tag), 1, file);
        FILE_Read(&size, sizeof(size), 1, file);
        if (tag == FOURCC('d', 'a', 't', 'a'))
            break;
        FILE_Seek(file, FILE_Tell(file) + size, SEEK_SET);
    }
    if (tag != FOURCC('d', 'a', 't', 'a'))
        return 0;
    sound->size = size;
    return 1;
}

static int sound_CheckSample(Sound *sound)
{
    int bits;

    if (sound->channels != 1) {
        DEBUG_Warning("sound_SoundCheckSample - sound has multiple channels");
        return 0;
    }
    bits = sound->bitsPerSample;
    if (bits != 8 && bits != 16) {
        DEBUG_Warning("sound_SoundCheckSample - invalid BitsPerSample value: %d", bits);
        return 0;
    }
    return 1;
}

static int sound_CreateBuffer(Sound *sound)
{
    SoundBufferDesc desc;
    WAVEFORMATEX format;
    HRESULT result;

    memset(&desc, 0, sizeof(desc));
    memset(&format, 0, sizeof(format));
    desc.base.dwSize = sizeof(desc);
    desc.base.dwFlags =
        DSBCAPS_STATIC | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME | DSBCAPS_GETCURRENTPOSITION2;
    desc.base.dwBufferBytes = sound->size / sound->channels;
    desc.base.dwReserved = 0;
    desc.base.lpwfxFormat = &format;
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = sound->channels;
    format.nSamplesPerSec = sound->sampleRate;
    format.nAvgBytesPerSec = sound->bytesPerSecond;
    format.nBlockAlign = sound->blockAlign;
    format.wBitsPerSample = sound->bitsPerSample;
    format.cbSize = 0;
    result = IDirectSound_CreateSoundBuffer(device, &desc.base, &sound->buffer, NULL);
    if (result != DS_OK) {
        sound_WarnError(result);
        DEBUG_Warning("sound_SoundCreateSound: IDirectSound::CreateSoundBuffer failed");
        return 0;
    }
    return 1;
}

static int sound_LoadData(File *file, Sound *sound)
{
    void *first;
    DWORD firstSize;
    void *second;
    DWORD secondSize;
    int loaded;
    HRESULT result;
    IDirectSoundBuffer *buffer = sound->buffer;

    result =
        IDirectSoundBuffer_Lock(buffer, 0, sound->size / sound->channels, &first, &firstSize, &second, &secondSize, 0);
    if (result != DS_OK) {
        sound_WarnError(result);
        DEBUG_Warning("sound_SoundLoadSampleData: IDirectSoundBuffer::Lock failed");
        return 0;
    }
    loaded = sound_ReadData(file, sound, first, firstSize);
    if (!loaded)
        DEBUG_Warning("sound_SoundLoadSampleData: sound_SoundLoadSampleData1 failed");
    result = IDirectSoundBuffer_Unlock(buffer, first, firstSize, second, secondSize);
    if (result != DS_OK) {
        sound_WarnError(result);
        DEBUG_Warning("sound_SoundLoadSampleData: IDirectSoundBuffer::Unlock failed");
        return 0;
    }
    return loaded;
}

static int sound_ReadData(File *file, Sound *sound, void *data, DWORD size)
{
    if ((DWORD)FILE_Read(data, 1, size, file) != size) {
        DEBUG_Warning("sound_SoundLoadSampleData1 - fread() error");
        return 0;
    }
    return 1;
}

void SOUND_Update(void)
{
    if (!disabled) {
        HANDLE *handles = _alloca(eventCount * sizeof(*handles));
        int i;
        int index;

        for (i = 0; i < eventCount; i++)
            handles[i] = events[i].event;
        index = MsgWaitForMultipleObjects(eventCount, handles, FALSE, 0, QS_ALLINPUT);
        if (index >= 0 && index < eventCount) {
            SoundEvent *event = &events[i];
            event->callback(event->sound, event->data);
        }
    }
}
