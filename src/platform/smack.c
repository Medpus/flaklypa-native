#include "platform/smack.h"

#include <stdlib.h>

#include "platform/audio.h"
#include "platform/binkaudio.h"
#include "platform/smackarea.h"
#include "platform/smackaudio.h"
#include "platform/smackfile.h"
#include "platform/smackvideo.h"

#define FULL_VOLUME 32768.0f
#define MAX_LEAD (5 * SDL_NS_PER_SECOND)
#define MAX_LATE (500 * SDL_NS_PER_MS)
#define MAX_DRIFT (40 * SDL_NS_PER_MS)
#define DRIFT_PART 8

/* The sound of a film lies ahead of the picture. The queue is started again when it has run dry. */
typedef struct {
    const SmackTrack *format;
    SDL_AudioStream *stream;
    BinkAudio *decoder;
    int16_t *samples;
    int capacity;
    int64_t queued;
    int64_t firstFrame;
} FilmTrack;

typedef struct {
    Smack smack;
    SmackFile file;
    SmackFrame frame;
    Video video;
    AreaFinder areas;
    FilmTrack tracks[SMACKFILE_TRACKS];
    int isSoundOn;
    int rowStep;
    int64_t shown;
    int64_t dueTime;
    int64_t lead;
    uint16_t *pixels;
    int pitch;
    int left;
    int top;
    int right;
    int bottom;
} Film;

static int nextFrameRate;
static int isSoundUsed;

void SmackFrameRate(int rate)
{
    nextFrameRate = rate;
}

void SmackSoundUseDirectSound(void *device)
{
    isSoundUsed = device != NULL;
}

static void smack_OpenTrack(FilmTrack *track, const SmackTrack *format)
{
    SDL_AudioSpec spec;

    spec.format = SDL_AUDIO_S16;
    spec.channels = format->channels;
    spec.freq = format->rate;
    track->format = format;
    if (format->isSpectrum)
        track->decoder = BINKAUDIO_Create(format->rate, format->channels);
    if (track->decoder || !format->isSpectrum)
        track->stream = SDL_CreateAudioStream(&spec, NULL);
}

static void smack_CloseTrack(FilmTrack *track)
{
    SDL_DestroyAudioStream(track->stream);
    BINKAUDIO_Destroy(track->decoder);
    free(track->samples);
}

static void smack_ClearTrack(FilmTrack *track)
{
    SDL_ClearAudioStream(track->stream);
    if (track->decoder)
        BINKAUDIO_Reset(track->decoder);
    track->queued = 0;
}

static int64_t smack_GetTime(const FilmTrack *track, int64_t samples)
{
    return samples * SDL_NS_PER_SECOND / ((int64_t)track->format->rate * track->format->channels);
}

static int smack_Reserve(FilmTrack *track, int count)
{
    if (count > track->capacity) {
        int16_t *samples = realloc(track->samples, count * sizeof(*samples));

        if (!samples)
            return 0;
        track->samples = samples;
        track->capacity = count;
    }
    return 1;
}

static void smack_Queue(FilmTrack *track, int count)
{
    SDL_PutAudioStreamData(track->stream, track->samples, count * sizeof(*track->samples));
    track->queued += count;
}

static void smack_QueueSilence(FilmTrack *track, int64_t time)
{
    int count = (int)(time * track->format->rate / SDL_NS_PER_SECOND) * track->format->channels;

    if (smack_Reserve(track, count)) {
        memset(track->samples, 0, count * sizeof(*track->samples));
        smack_Queue(track, count);
    }
}

static int64_t smack_CountWaiting(const FilmTrack *track)
{
    return SDL_GetAudioStreamQueued(track->stream) / (int)sizeof(*track->samples);
}

static void smack_PlaySound(Film *film, FilmTrack *track, const SmackSound *sound)
{
    if (!smack_CountWaiting(track)) {
        smack_ClearTrack(track);
        track->firstFrame = film->shown;
        if (film->smack.FrameNum)
            smack_QueueSilence(track, film->lead);
    }
    if (!smack_Reserve(track, sound->count))
        return;
    if (track->decoder)
        BINKAUDIO_Decode(track->decoder, sound->packet.data, sound->packet.size, track->samples, sound->count);
    else
        SMACKAUDIO_Decode(sound->packet.data, sound->packet.size, track->samples, sound->count);
    smack_Queue(track, sound->count);
}

/* The first frame holds the sound of the whole lead in addition to its own. */
static int64_t smack_FindLead(Film *film)
{
    int64_t lead = 0;
    int i;

    for (i = 0; i < SMACKFILE_TRACKS; i++) {
        const SmackSound *sound = &film->frame.sounds[i];

        if (film->tracks[i].stream)
            lead = SDL_max(lead, smack_GetTime(&film->tracks[i], sound->count) - film->file.frameTime);
    }
    return SDL_min(lead, MAX_LEAD);
}

/* The picture stays as it is, so blocks the frame leaves out show what was there before. */
static void smack_OpenFrame(Film *film, int index)
{
    int i;

    if (index >= film->file.frameCount + film->file.hasRing)
        index = film->file.hasRing;
    film->smack.FrameNum = index;
    if (!index) {
        VIDEO_ClearPalette(&film->video);
        for (i = 0; i < SMACKFILE_TRACKS; i++) {
            if (film->tracks[i].stream)
                smack_ClearTrack(&film->tracks[i]);
        }
    }
    SMACKFILE_ReadFrame(&film->file, index, &film->frame);
    VIDEO_LoadPalette(&film->video, film->frame.palette.data, film->frame.palette.size);
}

static int smack_Open(Film *film, FILE *stream, DWORD flags)
{
    int i;

    if (!SMACKFILE_Open(&film->file, stream)
        || !VIDEO_Init(&film->video, film->file.width, film->file.height, film->file.version, film->file.trees.data,
            film->file.trees.size)
        || !AREA_Init(&film->areas, film->video.width, film->video.height))
        return 0;
    film->smack.Version = film->file.version;
    film->smack.Width = film->file.width;
    film->rowStep = film->file.isInterlaced ? 2 : 1;
    film->smack.Height = film->file.height * film->rowStep;
    film->smack.Frames = film->file.frameCount;
    if (flags & SMACKFRAMERATE && nextFrameRate > 0)
        film->file.frameTime = SDL_NS_PER_SECOND / nextFrameRate;
    film->smack.MSPerFrame = (DWORD)(film->file.frameTime / SDL_NS_PER_MS);
    for (i = 0; isSoundUsed && i < SMACKFILE_TRACKS; i++) {
        if (flags & SMACKTRACK1 << i && film->file.tracks[i].rate)
            smack_OpenTrack(&film->tracks[i], &film->file.tracks[i]);
    }
    smack_OpenFrame(film, 0);
    film->lead = smack_FindLead(film);
    SmackSoundOnOff(&film->smack, 1);
    return 1;
}

Smack *SmackOpen(intptr_t handle, DWORD flags, int extra)
{
    Film *film = calloc(1, sizeof(*film));

    if (film && smack_Open(film, (FILE *)handle, flags))
        return &film->smack;
    if (film)
        SmackClose(&film->smack);
    return NULL;
}

void SmackClose(Smack *smack)
{
    Film *film = (Film *)smack;
    int i;

    for (i = 0; i < SMACKFILE_TRACKS; i++)
        smack_CloseTrack(&film->tracks[i]);
    VIDEO_Free(&film->video);
    AREA_Free(&film->areas);
    SMACKFILE_Close(&film->file);
    free(film);
}

void SmackSoundOnOff(Smack *smack, int enabled)
{
    Film *film = (Film *)smack;
    int i;

    if (film->isSoundOn == enabled)
        return;
    film->isSoundOn = enabled;
    film->dueTime = 0;
    for (i = 0; i < SMACKFILE_TRACKS; i++) {
        SDL_AudioStream *stream = film->tracks[i].stream;

        if (!stream)
            continue;
        if (enabled)
            SDL_BindAudioStream(AUDIO_GetDevice(), stream);
        else
            SDL_UnbindAudioStream(stream);
    }
}

void SmackVolumePan(Smack *smack, DWORD track, int volume, int pan)
{
    Film *film = (Film *)smack;
    int i;

    for (i = 0; i < SMACKFILE_TRACKS; i++) {
        if (track & SMACKTRACK1 << i && film->tracks[i].stream)
            SDL_SetAudioStreamGain(film->tracks[i].stream, volume / FULL_VOLUME);
    }
}

void SmackGoto(Smack *smack, DWORD frame)
{
    if (frame)
        frame--;
    if (frame != smack->FrameNum)
        smack_OpenFrame((Film *)smack, (int)SDL_min(frame, smack->Frames));
}

int SmackWait(Smack *smack)
{
    return (int64_t)SDL_GetTicksNS() < ((Film *)smack)->dueTime;
}

void SmackToBuffer(Smack *smack, int x, int y, int pitch, int height, void *pixels, DWORD flags)
{
    Film *film = (Film *)smack;

    film->pixels = (uint16_t *)((uint8_t *)pixels + y * pitch) + x;
    film->pitch = pitch;
    film->right = SDL_min((int)smack->Width, pitch / (int)sizeof(*film->pixels) - x);
    film->bottom = SDL_min((int)smack->Height, height - y);
}

static void smack_DrawBlock(Film *film, int block)
{
    const Video *video = &film->video;
    int left = block % video->blocksWide * VIDEO_BLOCK_SIZE;
    int top = block / video->blocksWide * VIDEO_BLOCK_SIZE;
    int right = SDL_min(left + VIDEO_BLOCK_SIZE, film->right);
    int x, y;

    for (y = top; y < top + VIDEO_BLOCK_SIZE && y * film->rowStep < film->bottom; y++) {
        const uint8_t *from = video->pixels + y * video->width;
        uint16_t *to = (uint16_t *)((uint8_t *)film->pixels + y * film->rowStep * film->pitch);

        for (x = left; x < right; x++) {
            VideoColor color = video->palette[from[x]];

            to[x] = color.red >> 3 << 11 | color.green >> 2 << 5 | color.blue >> 3;
        }
    }
}

static void smack_Draw(Film *film)
{
    Video *video = &film->video;
    int count = video->blocksWide * video->blocksHigh;
    int i;

    AREA_Clear(&film->areas);
    for (i = 0; i < count; i++) {
        if (!video->changed[i])
            continue;
        video->changed[i] = 0;
        AREA_MarkBlock(&film->areas, i);
        smack_DrawBlock(film, i);
    }
}

int SmackToBufferRect(Smack *smack, DWORD flags)
{
    Film *film = (Film *)smack;
    Area area;

    if (!AREA_Take(&film->areas, &area))
        return 0;
    smack->LastRectx = area.left;
    smack->LastRecty = area.top * film->rowStep;
    smack->LastRectw = area.right - area.left;
    smack->LastRecth = (area.bottom - area.top) * film->rowStep;
    return 1;
}

void SmackDoFrame(Smack *smack)
{
    Film *film = (Film *)smack;
    const SmackFrame *frame = &film->frame;
    int i;

    for (i = 0; film->isSoundOn && i < SMACKFILE_TRACKS; i++) {
        if (film->tracks[i].stream && frame->sounds[i].count)
            smack_PlaySound(film, &film->tracks[i], &frame->sounds[i]);
    }
    VIDEO_Decode(&film->video, frame->video.data, frame->video.size);
    smack_Draw(film);
}

static FilmTrack *smack_FindClock(Film *film)
{
    int i;

    for (i = 0; film->isSoundOn && i < SMACKFILE_TRACKS; i++) {
        if (film->tracks[i].stream && smack_CountWaiting(&film->tracks[i]))
            return &film->tracks[i];
    }
    return NULL;
}

/* Keeps an even pace, and lets the sound decide when picture and sound drift apart. */
static void smack_Schedule(Film *film)
{
    FilmTrack *clock = smack_FindClock(film);
    int64_t now = SDL_GetTicksNS();

    if (now - film->dueTime > MAX_LATE)
        film->dueTime = now;
    film->dueTime += film->file.frameTime;
    if (clock) {
        int64_t played = smack_GetTime(clock, clock->queued - smack_CountWaiting(clock));
        int64_t drift = now + (film->shown - clock->firstFrame) * film->file.frameTime - played - film->dueTime;

        film->dueTime += SDL_abs(drift) > MAX_DRIFT ? drift : drift / DRIFT_PART;
    }
}

void SmackNextFrame(Smack *smack)
{
    Film *film = (Film *)smack;

    film->shown++;
    smack_OpenFrame(film, smack->FrameNum + 1);
    smack_Schedule(film);
}
