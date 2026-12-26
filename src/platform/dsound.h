#pragma once

#include "platform/windows.h"

#define DS_OK 0
#define DSERR_ALLOCATED ((HRESULT)0x8878000a)
#define DSERR_CONTROLUNAVAIL ((HRESULT)0x8878001e)
#define DSERR_INVALIDPARAM ((HRESULT)0x80070057)
#define DSERR_INVALIDCALL ((HRESULT)0x88780032)
#define DSERR_GENERIC ((HRESULT)0x80004005)
#define DSERR_PRIOLEVELNEEDED ((HRESULT)0x88780046)
#define DSERR_OUTOFMEMORY ((HRESULT)0x8007000e)
#define DSERR_BADFORMAT ((HRESULT)0x88780064)
#define DSERR_UNSUPPORTED ((HRESULT)0x80004001)
#define DSERR_NODRIVER ((HRESULT)0x88780078)
#define DSERR_ALREADYINITIALIZED ((HRESULT)0x88780082)
#define DSERR_NOAGGREGATION ((HRESULT)0x80040110)
#define DSERR_BUFFERLOST ((HRESULT)0x88780096)
#define DSERR_OTHERAPPHASPRIO ((HRESULT)0x887800a0)
#define DSERR_UNINITIALIZED ((HRESULT)0x887800aa)

#define DSSCL_EXCLUSIVE 3
#define DSBCAPS_PRIMARYBUFFER 0x00000001
#define DSBCAPS_STATIC 0x00000002
#define DSBCAPS_CTRLFREQUENCY 0x00000020
#define DSBCAPS_CTRLPAN 0x00000040
#define DSBCAPS_CTRLVOLUME 0x00000080
#define DSBCAPS_GETCURRENTPOSITION2 0x00010000
#define DSBPLAY_LOOPING 1
#define DSBSTATUS_PLAYING 1
#define DSBFREQUENCY_MIN 100
#define DSBFREQUENCY_MAX 100000
#define DSBPAN_LEFT (-10000)
#define DSBPAN_RIGHT 10000
#define DSBVOLUME_MIN -10000
#define WAVE_FORMAT_PCM 1

typedef struct IDirectSound IDirectSound;
typedef struct IDirectSoundBuffer IDirectSoundBuffer;

typedef struct {
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
    WORD wBitsPerSample;
    WORD cbSize;
} WAVEFORMATEX;

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwReserved;
    WAVEFORMATEX *lpwfxFormat;
} DSBUFFERDESC;

HRESULT DirectSoundCreate(void *guid, IDirectSound **device, void *outer);
HRESULT IDirectSound_SetCooperativeLevel(IDirectSound *device, HWND window, DWORD level);
HRESULT IDirectSound_CreateSoundBuffer(IDirectSound *device, const DSBUFFERDESC *desc, IDirectSoundBuffer **buffer,
    void *outer);
HRESULT IDirectSound_DuplicateSoundBuffer(IDirectSound *device, IDirectSoundBuffer *source, IDirectSoundBuffer **dest);
ULONG IDirectSound_Release(IDirectSound *device);
ULONG IDirectSoundBuffer_Release(IDirectSoundBuffer *buffer);
HRESULT IDirectSoundBuffer_SetFormat(IDirectSoundBuffer *buffer, const WAVEFORMATEX *format);
HRESULT IDirectSoundBuffer_SetVolume(IDirectSoundBuffer *buffer, LONG volume);
HRESULT IDirectSoundBuffer_GetVolume(IDirectSoundBuffer *buffer, LONG *volume);
HRESULT IDirectSoundBuffer_Play(IDirectSoundBuffer *buffer, DWORD reserved, DWORD priority, DWORD flags);
HRESULT IDirectSoundBuffer_Stop(IDirectSoundBuffer *buffer);
HRESULT IDirectSoundBuffer_SetPan(IDirectSoundBuffer *buffer, LONG pan);
HRESULT IDirectSoundBuffer_SetFrequency(IDirectSoundBuffer *buffer, DWORD frequency);
HRESULT IDirectSoundBuffer_GetStatus(IDirectSoundBuffer *buffer, DWORD *status);
HRESULT IDirectSoundBuffer_Lock(IDirectSoundBuffer *buffer, DWORD offset, DWORD size, void **first, DWORD *firstSize,
    void **second, DWORD *secondSize, DWORD flags);
HRESULT IDirectSoundBuffer_Unlock(IDirectSoundBuffer *buffer, void *first, DWORD firstSize, void *second,
    DWORD secondSize);
