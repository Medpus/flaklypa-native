#include "engine/music.h"

#include <string.h>

#include "activities/movieplayer.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "gui/subtitle.h"

#define AMBIENT_PRIORITY -10
#define MUSIC_TRACK 0

enum {
    OPTIONS_VOLUME,
    OPTIONS_LANGUAGE
};

typedef struct {
    int subtitles;
    char subtitleLanguage[LANGUAGE_CODE_SIZE];
    char language[LANGUAGE_CODE_SIZE];
} LanguageOptions;

static Anim ambient1 = {"../../common/music/ambience1", 1};
static Anim ambient2 = {"../../common/music/ambience2", 1};
static Anim ambient3 = {"../../common/music/ambience3", 1};
static Anim ambient4 = {"../../common/music/ambience4", 1};
static Anim *ambient[] = {&ambient1, &ambient2, &ambient3, &ambient4};
static char *optionsKey = "options";
static float volumes[MUSIC_LEVEL_COUNT][MUSIC_CHANNEL_COUNT] = {
    {0.75f, 0.75f, 0.75f}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};

static int stopThread;
static char trackName[64];
static Player *player;
static int playing;
static int paused;
static HANDLE thread;
static int pausedFrame;

static void music_PlayAmbient(void);
static void music_RemoveAmbient(void);
static int music_HandleEvent(Event *event);
static void music_AmbientFinished(Anim *anim);
static void music_EndScene(void);
static float music_GetChannelVolume(int channel);
static void music_ApplyVolume(int channel);

void MUSIC_StartAmbient(void)
{
    HANDLER_Add(AMBIENT_PRIORITY, music_HandleEvent);
    music_RemoveAmbient();
    music_PlayAmbient();
}

static void music_PlayAmbient(void)
{
    SCENE_PlayAnim(ambient[EVENT_Random(LENGTH(ambient))]);
}

static void music_RemoveAmbient(void)
{
    int i;

    for (i = 0; i < (int)LENGTH(ambient); i++) {
        Anim *anim = ambient[i];

        if (SCENE_IsPlaying(anim))
            SCENE_RemoveAnim(anim);
    }
}

static void music_StopAmbient(void)
{
    HANDLER_Remove(AMBIENT_PRIORITY, music_HandleEvent);
    music_RemoveAmbient();
}

static int music_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        music_EndScene();
        break;
    case EVENT_ANIM_FINISHED:
        music_AmbientFinished((Anim *)event->data);
        break;
    }
    return 0;
}

static void music_AmbientFinished(Anim *anim)
{
    if (MOVIEPLAYER_IndexOf((intptr_t)anim, (const intptr_t *)ambient, LENGTH(ambient)) >= 0) {
        SCENE_RemoveAnim(anim);
        music_PlayAmbient();
    }
}

static void music_EndScene(void)
{
    music_StopAmbient();
}

void MUSIC_Play(char *name, int restart)
{
    if (!restart && !strcmp(trackName, name) && playing) {
        if (paused)
            MUSIC_Resume();
        return;
    }
    MUSIC_Stop();
    player = PLAYER_CreateMusic(PATH_Format("%s/common/music/%s.smk", PATH_resources, name), 1);
    if (player) {
        PLAYER_Start(player);
        PLAYER_SetVolume(player, MUSIC_GetMusicVolume(), MUSIC_TRACK);
        strcpy(trackName, name);
        playing = 1;
        paused = 0;
        thread = NULL;
        pausedFrame = 0;
        stopThread = 0;
    }
}

void MUSIC_Stop(void)
{
    DWORD code;

    if (thread) {
        stopThread = 1;
        do {
            GetExitCodeThread(thread, &code);
        } while (code == STILL_ACTIVE);
        thread = NULL;
    }
    if (player)
        PLAYER_Destroy(player);
    player = NULL;
    playing = 0;
    paused = 0;
    strcpy(trackName, "");
}

void MUSIC_Update(void)
{
    if (player && playing)
        PLAYER_Update(player);
}

float MUSIC_GetVolume(int level, int channel)
{
    return volumes[level][channel];
}

float MUSIC_GetMusicVolume(void)
{
    return music_GetChannelVolume(MUSIC_BACKGROUND);
}

static float music_GetChannelVolume(int channel)
{
    float volume = 1.0f;
    int i;

    for (i = 0; i < MUSIC_LEVEL_COUNT; i++)
        volume *= MUSIC_GetVolume(i, channel);
    return volume;
}

float MUSIC_GetSoundVolume(void)
{
    return music_GetChannelVolume(MUSIC_SOUND);
}

float MUSIC_GetSpeechVolume(void)
{
    return music_GetChannelVolume(MUSIC_SPEECH);
}

void MUSIC_SetVolume(int level, int channel, float volume)
{
    volumes[level][channel] = volume;
    music_ApplyVolume(channel);
}

static void music_ApplyVolume(int channel)
{
    switch (channel) {
    case MUSIC_SOUND:
        SCENE_SetVolume(MUSIC_SOUND, MUSIC_GetSoundVolume());
        break;
    case MUSIC_SPEECH:
        SCENE_SetVolume(MUSIC_SPEECH, MUSIC_GetSpeechVolume());
        break;
    case MUSIC_BACKGROUND:
        if (playing)
            PLAYER_SetVolume(player, MUSIC_GetMusicVolume(), MUSIC_TRACK);
        break;
    }
}

void MUSIC_LoadSettings(void)
{
    float volume[MUSIC_CHANNEL_COUNT] = {0.75f, 0.75f, 0.75f};
    LanguageOptions options = {0};

    options.subtitles = 0;
    PROFILE_GetData(optionsKey, OPTIONS_VOLUME, volume, sizeof(volume));
    MUSIC_SetVolume(MUSIC_PROFILE, MUSIC_SOUND, volume[MUSIC_SOUND]);
    MUSIC_SetVolume(MUSIC_PROFILE, MUSIC_SPEECH, volume[MUSIC_SPEECH]);
    MUSIC_SetVolume(MUSIC_PROFILE, MUSIC_BACKGROUND, volume[MUSIC_BACKGROUND]);
    strcpy(options.subtitleLanguage, PATH_language);
    strcpy(options.language, PATH_language);
    PROFILE_GetData(optionsKey, OPTIONS_LANGUAGE, &options, sizeof(options));
    SUBTITLE_SetEnabled(options.subtitles);
    SUBTITLE_SetLanguage(options.subtitleLanguage);
    LANGUAGE_SetCode(options.language);
    GAME_LoadLanguage();
}

void MUSIC_SaveSettings(void)
{
    float volume[MUSIC_CHANNEL_COUNT];
    LanguageOptions options = {0};

    volume[MUSIC_SOUND] = MUSIC_GetVolume(MUSIC_PROFILE, MUSIC_SOUND);
    volume[MUSIC_SPEECH] = MUSIC_GetVolume(MUSIC_PROFILE, MUSIC_SPEECH);
    volume[MUSIC_BACKGROUND] = MUSIC_GetVolume(MUSIC_PROFILE, MUSIC_BACKGROUND);
    PROFILE_SetData(optionsKey, OPTIONS_VOLUME, volume, sizeof(volume));
    options.subtitles = SUBTITLE_IsEnabled();
    SUBTITLE_GetLanguage(options.subtitleLanguage);
    LANGUAGE_GetCode(options.language);
    PROFILE_SetData(optionsKey, OPTIONS_LANGUAGE, &options, sizeof(options));
}

void MUSIC_LoadSceneVolumes(void)
{
    float volume[MUSIC_CHANNEL_COUNT] = {1.0f, 1.0f, 1.0f};
    Ini *ini;

    ini = INI_Load(SCENE_GetPath("sound.ini"));
    if (ini) {
        INI_SetSection(ini, "Volume");
        volume[MUSIC_SOUND] = INI_GetFloat(ini, ini->section, "sound", 1.0f);
        volume[MUSIC_SPEECH] = INI_GetFloat(ini, ini->section, "speech", 1.0f);
        volume[MUSIC_BACKGROUND] = INI_GetFloat(ini, ini->section, "music", 1.0f);
        INI_Free(ini);
    }
    MUSIC_SetVolume(MUSIC_SCENE, MUSIC_SOUND, volume[MUSIC_SOUND]);
    MUSIC_SetVolume(MUSIC_SCENE, MUSIC_SPEECH, volume[MUSIC_SPEECH]);
    MUSIC_SetVolume(MUSIC_SCENE, MUSIC_BACKGROUND, volume[MUSIC_BACKGROUND]);
}

void MUSIC_Pause(void)
{
    if (player) {
        PLAYER_Stop(player);
        pausedFrame = PLAYER_GetFrame(player);
        paused = 1;
    }
}

void MUSIC_Resume(void)
{
    if (player) {
        PLAYER_Loop(player);
        paused = 0;
    }
}
