#include "engine/player.h"

#include <stdlib.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/sound.h"
#include "engine/windraw.h"
#include "platform/smack.h"

#define SPEECH_TRACK 1
#define GREEN_MASK_555 0x3e0
#define GREEN_MASK_565 0x7e0
#define FULL_VOLUME 32768.0f
#define FULL_PAN 65535.0f

static DWORD bufferFormat = SMACKBUFFER565;
static int frameRate = -1;
static int swapFormats;
static int muteSpeech;
static CRITICAL_SECTION playerLock;
static int threaded;

static Player *player_Open(char *path, int loop, int music);
static int player_ExtractFrame(Player *player);
static void player_Play(Player *player);
static void player_ApplyVolume(Player *player, int track);
static void player_LoopLocked(Player *player);
static void player_Loop(Player *player);
static int player_ExtractFrameDirect(Player *player, int x, int y, SurfaceDesc *desc);

static void player_SetSound(Player *player, int enabled)
{
    if (!SOUND_GetDevice())
        SmackSoundOnOff(player->smack, 0);
    else
        SmackSoundOnOff(player->smack, enabled);
}

void PLAYER_SetBufferFormat(void)
{
    SurfaceDesc desc;

    DRAW_GetSurfaceDesc(WINDRAW_GetPrimary(), &desc);
    switch (desc.greenMask) {
    case GREEN_MASK_555:
        bufferFormat = SMACKBUFFER555;
        break;
    case GREEN_MASK_565:
        bufferFormat = SMACKBUFFER565;
        break;
    default:
        DEBUG_Error(LANGUAGE_GetText("player:UNSUPPORTED"), desc.greenMask);
        return;
    }
    if (swapFormats)
        bufferFormat = bufferFormat == SMACKBUFFER555 ? SMACKBUFFER565 : SMACKBUFFER555;
}

void PLAYER_Init(void *soundDevice)
{
    InitializeCriticalSection(&playerLock);
    PLAYER_SetBufferFormat();
    SmackSoundUseDirectSound(soundDevice);
}

void PLAYER_Exit(void)
{
    DeleteCriticalSection(&playerLock);
}

static int player_Destroy(Player *player)
{
    if (!player) {
        DEBUG_Warning("PLAYER_Destroy: NULL argument");
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    if (player->smack) {
        SmackClose(player->smack);
        player->smack = NULL;
    }
    if (player->surface) {
        WINDRAW_DestroySurface(player->surface);
        player->surface = NULL;
    }
    FILE_Close(player->file);
    free(player);
    return 1;
}

static int player_DestroyLocked(Player *player)
{
    EnterCriticalSection(&playerLock);
    if (!player) {
        DEBUG_Warning("PLAYER_Destroy: NULL argument");
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
    if (player->smack) {
        SmackClose(player->smack);
        player->smack = NULL;
    }
    if (player->surface) {
        WINDRAW_DestroySurface(player->surface);
        player->surface = NULL;
    }
    FILE_Close(player->file);
    free(player);
    LeaveCriticalSection(&playerLock);
    return 1;
}

int PLAYER_Destroy(Player *player)
{
    if (threaded)
        return player_DestroyLocked(player);
    else
        return player_Destroy(player);
}

int PLAYER_IsFinished(Player *player)
{
    return player->finished;
}

void PLAYER_SetFrameRate(int rate)
{
    frameRate = rate;
    if (rate > 0)
        SmackFrameRate(rate);
}

static Player *player_Create(char *path, int loop)
{
    return player_Open(path, loop, 0);
}

static Player *player_Open(char *path, int loop, int music)
{
    Player *player;
    intptr_t handle;
    int i;

    player = malloc(sizeof(*player));
    if (!player) {
        DEBUG_Warning("PLAYER_Create(%s): Unable to allocate memory", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    memset(player, 0, sizeof(*player));
    player->file = GAME_OpenFile(path);
    if (!player->file) {
        free(player);
        DEBUG_Warning("PLAYER_Create(%s): GAME_OpenFile() failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    handle = _get_osfhandle(_fileno(player->file->stream));
    if (handle == -1) {
        free(player);
        DEBUG_Warning("PLAYER_Create(%s): _get_ofshandle() failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }

    player->loop = loop;
    player->playing = 0;
    player->finished = 0;
    player->pan = 0.5f;
    for (i = 0; i < TRACK_COUNT; i++)
        player->volume[i] = 1.0f;
    player->volume[0] = MUSIC_GetSoundVolume();
    player->volume[SPEECH_TRACK] = MUSIC_GetSpeechVolume();
    player->smack = SmackOpen(handle,
        SMACKNEEDVOLUME | SMACKFILEHANDLE | SMACKTRACKS | (frameRate > 0 ? SMACKFRAMERATE : 0)
            | (music ? SMACKPRELOADALL : 0),
        SMACKAUTOEXTRA);
    if (!player->smack) {
        PLAYER_Destroy(player);
        DEBUG_Warning("PLAYER_Create(%s): SmackOpen failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    player->surface = DRAW_CreateSurface(player->smack->Width, player->smack->Height);
    if (!player->surface) {
        PLAYER_Destroy(player);
        DEBUG_Warning("PLAYER_Create(%s): DRAW_CreateSurface failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:DIRECTDRAW"));
    }
    player_SetSound(player, 0);
    if (!player_ExtractFrame(player))
        DEBUG_Warning("PLAYER_Start: player_ExtractFrame failed");
    SmackGoto(player->smack, 0);
    return player;
}

static int player_ExtractFrame(Player *player)
{
    SurfaceDesc desc;

    if (!DRAW_LockSurface(player->surface, &desc)) {
        DEBUG_Warning("player_ExtractFrame: DRAW_LockSurface failed");
        DEBUG_Error(LANGUAGE_GetText("gameh:DIRECTDRAW"));
    }
    SmackToBuffer(player->smack, 0, 0, desc.pitch, player->smack->Height, desc.pixels, bufferFormat);
    SmackDoFrame(player->smack);
    if (WINDRAW_UnlockSurface(player->surface) < 0) {
        DEBUG_Warning("player_ExtractFrame: DRAW_UnlockSurface failed");
        DEBUG_Error(LANGUAGE_GetText("gameh:DIRECTDRAW"));
    }
    if (!player->loop && player->smack->FrameNum >= player->smack->Frames - 1) {
        player->playing = 0;
        player->finished = 1;
    } else
        SmackNextFrame(player->smack);
    return 1;
}

static Player *player_CreateLocked(char *path, int loop)
{
    Player *player;

    EnterCriticalSection(&playerLock);
    player = player_Open(path, loop, 0);
    LeaveCriticalSection(&playerLock);
    return player;
}

Player *PLAYER_Create(char *path, int loop)
{
    if (threaded)
        return player_CreateLocked(path, loop);
    else
        return player_Create(path, loop);
}

static Player *player_CreateMusic(char *path, int loop)
{
    return player_Open(path, loop, 1);
}

static Player *player_CreateMusicLocked(char *path, int loop)
{
    Player *player;

    EnterCriticalSection(&playerLock);
    player = player_Open(path, loop, 1);
    LeaveCriticalSection(&playerLock);
    return player;
}

Player *PLAYER_CreateMusic(char *path, int loop)
{
    if (threaded)
        return player_CreateMusicLocked(path, loop);
    else
        return player_CreateMusic(path, loop);
}

static void player_Start(Player *player)
{
    SmackGoto(player->smack, 0);
    player_Play(player);
}

static void player_Play(Player *player)
{
    int i;

    player->playing = 1;
    player->finished = 0;
    player_SetSound(player, 1);
    for (i = 0; i < TRACK_COUNT; i++)
        player_ApplyVolume(player, i);
    if (!player_ExtractFrame(player)) {
        player->playing = 0;
        DEBUG_Warning("PLAYER_Start: player_ExtractFrame failed");
        DEBUG_Error(LANGUAGE_GetText("gameh:CORRUPT"));
    }
}

static void player_ApplyVolume(Player *player, int track)
{
    DWORD mask = 0;

    switch (track) {
    case 0:
        mask = SMACKTRACK1;
        break;
    case 1:
        mask = SMACKTRACK2;
        break;
    case 2:
        mask = SMACKTRACK3;
        break;
    case 3:
        mask = SMACKTRACK4;
        break;
    case 4:
        mask = SMACKTRACK5;
        break;
    case 5:
        mask = SMACKTRACK6;
        break;
    case 6:
        mask = SMACKTRACK7;
        break;
    }
    SmackVolumePan(player->smack, mask, (int)(player->volume[track] * FULL_VOLUME), (int)(player->pan * FULL_PAN));
}

static void player_StartLocked(Player *player)
{
    EnterCriticalSection(&playerLock);
    SmackGoto(player->smack, 0);
    player_Play(player);
    LeaveCriticalSection(&playerLock);
}

void PLAYER_Start(Player *player)
{
    if (threaded)
        player_StartLocked(player);
    else
        player_Start(player);
}

void PLAYER_Loop(Player *player)
{
    if (threaded)
        player_LoopLocked(player);
    else
        player_Loop(player);
}

static void player_LoopLocked(Player *player)
{
    EnterCriticalSection(&playerLock);
    player_Play(player);
    LeaveCriticalSection(&playerLock);
}

static void player_Loop(Player *player)
{
    player_Play(player);
}

static void player_Stop(Player *player)
{
    player->playing = 0;
    player_SetSound(player, 0);
}

static void player_StopLocked(Player *player)
{
    EnterCriticalSection(&playerLock);
    player->playing = 0;
    player_SetSound(player, 0);
    LeaveCriticalSection(&playerLock);
}

void PLAYER_Stop(Player *player)
{
    if (threaded)
        player_StopLocked(player);
    else
        player_Stop(player);
}

static void player_SetVolume(Player *player, float volume, int track)
{
    if (muteSpeech && track == SPEECH_TRACK)
        return;
    player->volume[track] = volume;
    player_ApplyVolume(player, track);
}

static void player_SetVolumeLocked(Player *player, float volume, int track)
{
    EnterCriticalSection(&playerLock);
    player_SetVolume(player, volume, track);
    LeaveCriticalSection(&playerLock);
}

void PLAYER_SetVolume(Player *player, float volume, int track)
{
    if (threaded)
        player_SetVolumeLocked(player, volume, track);
    else
        player_SetVolume(player, volume, track);
}

Surface *PLAYER_GetSurface(Player *player)
{
    return player->surface;
}

static int player_Update(Player *player)
{
    if (!player->playing)
        return 0;
    if (!player->smack) {
        DEBUG_Warning("PLAYER_Update: NULL smack value");
        return 0;
    }
    if (SmackWait(player->smack))
        return 0;

    if (!player_ExtractFrame(player)) {
        DEBUG_Warning("PLAYER_Update: player_ExtractFrame failed");
        return 0;
    }
    return 1;
}

static int player_UpdateLocked(Player *player)
{
    if (!player->playing)
        return 0;
    if (!player->smack) {
        DEBUG_Warning("PLAYER_Update: NULL smack value");
        return 0;
    }
    if (SmackWait(player->smack))
        return 0;
    EnterCriticalSection(&playerLock);
    if (!player_ExtractFrame(player)) {
        DEBUG_Warning("PLAYER_Update: player_ExtractFrame failed");
        LeaveCriticalSection(&playerLock);
        return 0;
    }
    LeaveCriticalSection(&playerLock);
    return 1;
}

int PLAYER_Update(Player *player)
{
    if (threaded)
        return player_UpdateLocked(player);
    else
        return player_Update(player);
}

int PLAYER_ShowFrame(Player *player, int frame)
{
    if (!player->smack)
        return 0;
    SmackGoto(player->smack, frame);
    return player_ExtractFrame(player);
}

int PLAYER_GotoFrame(Player *player, int frame)
{
    if (!player->smack)
        return 0;
    SmackGoto(player->smack, frame);
    return 1;
}

static Player *player_CreateDirect(char *path, int loop)
{
    Player *player;
    intptr_t handle;
    int i;

    player = malloc(sizeof(*player));
    if (!player) {
        DEBUG_Warning("PLAYER_CreateDirect: Unable to allocate memory");
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }

    player->file = GAME_OpenFile(path);
    if (!player->file) {
        free(player);
        DEBUG_Warning("PLAYER_Create(%s): GAME_OpenFile() failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    handle = _get_osfhandle(_fileno(player->file->stream));
    if (handle == -1) {
        free(player);
        DEBUG_Warning("PLAYER_Create(%s): _get_ofshandle() failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    memset(&player->smack, 0, sizeof(player->smack));
    player->loop = loop;
    player->playing = 0;
    player->finished = 0;
    player->pan = 1.0f;
    for (i = 0; i < TRACK_COUNT; i++)
        player->volume[i] = 1.0f;
    player->volume[0] = MUSIC_GetSoundVolume();
    player->volume[SPEECH_TRACK] = !muteSpeech ? MUSIC_GetSpeechVolume() : 0.0f;
    player->smack = SmackOpen(handle, SMACKNEEDVOLUME | SMACKFILEHANDLE | SMACKTRACKS, SMACKAUTOEXTRA);
    if (!player->smack) {
        PLAYER_Destroy(player);
        DEBUG_Warning("PLAYER_CreateDirect(%s): SmackOpen failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    player->surface = NULL;
    player_SetSound(player, 0);
    SmackGoto(player->smack, 0);
    return player;
}

static Player *player_CreateDirectLocked(char *path, int loop)
{
    Player *player;

    EnterCriticalSection(&playerLock);
    player = player_CreateDirect(path, loop);
    LeaveCriticalSection(&playerLock);
    return player;
}

Player *PLAYER_CreateDirect(char *path, int loop)
{
    if (threaded)
        return player_CreateDirectLocked(path, loop);
    else
        return player_CreateDirect(path, loop);
}

static void player_StartDirect(Player *player)
{
    int i;

    player->playing = 1;
    player->finished = 0;
    player_SetSound(player, 1);
    SmackGoto(player->smack, 0);
    for (i = 0; i < TRACK_COUNT; i++)
        player_ApplyVolume(player, i);
}

static void player_StartDirectLocked(Player *player)
{
    int i;

    EnterCriticalSection(&playerLock);
    player->playing = 1;
    player->finished = 0;
    player_SetSound(player, 1);
    SmackGoto(player->smack, 0);
    for (i = 0; i < TRACK_COUNT; i++)
        player_ApplyVolume(player, i);
    LeaveCriticalSection(&playerLock);
}

void PLAYER_StartDirect(Player *player)
{
    if (threaded)
        player_StartDirectLocked(player);
    else
        player_StartDirect(player);
}

static int player_UpdateDirect(Player *player, int x, int y, SurfaceDesc *desc)
{
    if (!player->playing)
        return 0;
    if (!player->smack) {
        DEBUG_Warning("PLAYER_UpdateDirect: NULL smack value");
        return 0;
    }
    if (SmackWait(player->smack))
        return 0;

    if (!player_ExtractFrameDirect(player, x, y, desc)) {
        DEBUG_Warning("PLAYER_UpdateDirect: player_ExtractFrame failed");
        return 0;
    }
    return 1;
}

static int player_ExtractFrameDirect(Player *player, int x, int y, SurfaceDesc *desc)
{
    SmackToBuffer(player->smack, x, y, desc->pitch, desc->height, desc->pixels, bufferFormat);
    SmackDoFrame(player->smack);

    if (!player->loop && player->smack->FrameNum >= player->smack->Frames - 1) {
        player->playing = 0;
        player->finished = 1;
    } else
        SmackNextFrame(player->smack);
    return 1;
}

static int player_UpdateDirectLocked(Player *player, int x, int y, SurfaceDesc *desc)
{
    if (!player->playing)
        return 0;
    if (!player->smack) {
        DEBUG_Warning("PLAYER_UpdateDirect: NULL smack value");
        return 0;
    }
    if (SmackWait(player->smack))
        return 0;
    EnterCriticalSection(&playerLock);
    if (!player_ExtractFrameDirect(player, x, y, desc)) {
        DEBUG_Warning("PLAYER_UpdateDirect: player_ExtractFrame failed");
        LeaveCriticalSection(&playerLock);
        return 0;
    }
    LeaveCriticalSection(&playerLock);
    return 1;
}

int PLAYER_UpdateDirect(Player *player, int x, int y, SurfaceDesc *desc)
{
    if (threaded)
        return player_UpdateDirectLocked(player, x, y, desc);
    else
        return player_UpdateDirect(player, x, y, desc);
}

void PLAYER_GetSize(Player *player, int *width, int *height)
{
    if (width)
        *width = player->smack->Width;
    if (height)
        *height = player->smack->Height;
}

int PLAYER_GetFrameCount(Player *player)
{
    if (!player)
        return -1;
    return player->smack->Frames;
}

int PLAYER_GetFrame(Player *player)
{
    if (!player)
        return -1;
    return player->smack->FrameNum;
}

int PLAYER_GetUpdateRect(Player *player, Rect *rect)
{
    Smack *smack = player->smack;

    if (!SmackToBufferRect(smack, 0))
        return 0;
    RECT_Make(rect, smack->LastRectx, smack->LastRecty, smack->LastRectw, smack->LastRecth);
    return 1;
}
