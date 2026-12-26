#pragma once

#include "engine/platform.h"
#include "engine/types.h"

#define SMACK_API
#define SMACK_CALL

#define SMACKNEEDVOLUME 0x40
#define SMACKFRAMERATE 0x80
#define SMACKPRELOADALL 0x200
#define SMACKFILEHANDLE 0x1000
#define SMACKTRACK1 0x2000
#define SMACKTRACK2 0x4000
#define SMACKTRACK3 0x8000
#define SMACKTRACK4 0x10000
#define SMACKTRACK5 0x20000
#define SMACKTRACK6 0x40000
#define SMACKTRACK7 0x80000
#define SMACKTRACKS 0xfe000
#define SMACKAUTOEXTRA (-1)
#define SMACKBUFFER555 0x80000000u
#define SMACKBUFFER565 0xc0000000u

typedef struct {
    DWORD Version;
    DWORD Width;
    DWORD Height;
    DWORD Frames;
    DWORD MSPerFrame;
    BYTE reserved[864];
    DWORD FrameNum;
    DWORD reservedFrame[2];
    DWORD LastRectx;
    DWORD LastRecty;
    DWORD LastRectw;
    DWORD LastRecth;
} Smack;

SMACK_API Smack *SMACK_CALL SmackOpen(intptr_t handle, DWORD flags, int extra);
SMACK_API void SMACK_CALL SmackClose(Smack *smack);
SMACK_API void SMACK_CALL SmackFrameRate(int rate);
SMACK_API void SMACK_CALL SmackSoundUseDirectSound(void *device);
SMACK_API void SMACK_CALL SmackSoundOnOff(Smack *smack, int enabled);
SMACK_API void SMACK_CALL SmackVolumePan(Smack *smack, DWORD track, int volume, int pan);
SMACK_API void SMACK_CALL SmackGoto(Smack *smack, DWORD frame);
SMACK_API int SMACK_CALL SmackWait(Smack *smack);
SMACK_API void SMACK_CALL SmackDoFrame(Smack *smack);
SMACK_API void SMACK_CALL SmackNextFrame(Smack *smack);
SMACK_API void SMACK_CALL SmackToBuffer(Smack *smack, int x, int y, int pitch, int height, void *pixels, DWORD flags);
SMACK_API int SMACK_CALL SmackToBufferRect(Smack *smack, DWORD flags);
