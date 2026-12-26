#include "activities/movieplayer.h"

#include <stdio.h>

#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "gui/button.h"
#include "gui/tooltip.h"

#define CLIP_COUNT 9
#define NEEDLE_COUNT 3
#define REEL_COLORS 3
#define REELS_PER_ROW 3
#define REEL_LEFT 520
#define REEL_TOP 145
#define REEL_SPACING_X 68
#define REEL_SPACING_Y 69
#define REEL_NAME_SIZE 32
#define REEL_BUTTON 100
#define CAR_PART_Z -10
#define FIRST_TWITCH 10000
#define TWITCH_INTERVAL 20000

enum {
    HOTSPOT_STOP = 1,
    HOTSPOT_PLAY,
    HOTSPOT_HELP,
    HOTSPOT_EXIT,
    HOTSPOT_CAR_PART,
    HOTSPOT_FILM_CLIPS,
    HOTSPOT_SOUND_CLIPS
};

enum {
    DATA_CAR_PART,
    DATA_REELS
};

static int movieplayer_HandleEvent(Event *event);
static void movieplayer_Begin(intptr_t data);
static void movieplayer_ShowReels(int button);
static void movieplayer_ShowMenu(void);
static void movieplayer_StopClip(void);
static void movieplayer_SelectClip(int clip);
static int movieplayer_FindClip(int clip, int *kind, int *index, char *name);
static void movieplayer_End(void);
static void movieplayer_MouseDown(int hotspot, int x, int y);
static void movieplayer_ButtonClick(int hotspot, int x, int y);
static void movieplayer_Play(void);
static void movieplayer_Twitch(int position, intptr_t data);
static void movieplayer_AnimFinished(Anim *anim);
static int movieplayer_IsNeedle(Anim *anim);
static void movieplayer_Tooltip(int hotspot);

static const intptr_t filmClips[CLIP_COUNT] = {0, 2, 4, 6, 8, 10, 12, 14, 16};
static const intptr_t soundClips[CLIP_COUNT] = {1, 3, 5, 7, 9, 11, 13, 15, 17};

static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 525, 564};
static Anim film1 = {"film1", 1, 1, 1, 0, 0, 538, 56};
static Anim film2 = {"film2", 1, 1, 1, 1, 0, 0, 119};
static Anim needle1 = {"needle1", 1, 1, 1, 0, 0, 98, 23};
static Anim needle2 = {"needle2", 1, 1, 1, 0, 0, 181, 20};
static Anim needle3 = {"needle3", 1, 1, 1, 0, 0, 337, 21};
static Anim *needles[NEEDLE_COUNT] = {&needle1, &needle2, &needle3};
static Anim clipAnim = {" ", 1, 1, 0, 0, 0, 74, 130};

Scene MOVIEPLAYER_scene = {SCENE_ACTIVITY, "movieplayer", "tvstation", "movieplayer:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, movieplayer_HandleEvent, 0};

static int filmIndex;
static int soundIndex;
static Font font;

static int movieplayer_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        movieplayer_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        movieplayer_End();
        break;
    case EVENT_MOUSE_DOWN:
        movieplayer_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        movieplayer_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        movieplayer_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        movieplayer_Twitch(event->position, event->data);
        break;
    case EVENT_TOOLTIP:
        movieplayer_Tooltip(event->position);
        break;
    }
    return 0;
}

static void movieplayer_Begin(intptr_t data)
{
    int value = 0;
    int found;

    MUSIC_Stop();
    TOOLTIP_Begin(NULL);
    value = 0;
    BITFONT_Load(&font, "Amerigo BT_10_");
    BUTTON_Init();
    value = HOTSPOT_PLAY;
    BUTTON_SetFont(&font);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(value, 66, 394, NULL, "play_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_STOP, 154, 394, NULL, "stop_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(1, HOTSPOT_FILM_CLIPS, 534, 406, NULL, "button1_1", NULL, NULL,
        LANGUAGE_GetText("movieplayer:FILMCLIP"), NULL, BUTTON_TRANSPARENT);
    BUTTON_CreateRadio(1, HOTSPOT_SOUND_CLIPS, 627, 406, NULL, "button2_1", NULL, NULL,
        LANGUAGE_GetText("movieplayer:SOUNDCLIP"), NULL, BUTTON_TRANSPARENT);
    BUTTON_SetState(HOTSPOT_FILM_CLIPS, BUTTON_PRESSED);
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, CAR_PART_Z);
    value = 0;
    PROFILE_GetSectionData(DATA_REELS, &value, sizeof(value));
    filmIndex = value & 0xffff;
    soundIndex = (unsigned int)value >> 16;
    movieplayer_ShowReels(HOTSPOT_FILM_CLIPS);
    EVENT_AddTimer(EVENT_GetTime() + FIRST_TWITCH, TWITCH_INTERVAL, 0);
}

static void movieplayer_ShowReels(int button)
{
    const intptr_t *clips;
    int award;
    int clip;
    int i;

    for (i = 0; i < AWARDDLG_GetCount(AWARD_FILMCLIPS); i++)
        BUTTON_Destroy(REEL_BUTTON + i);
    award = AWARDDLG_Get(AWARD_FILMCLIPS);
    if (button != HOTSPOT_SOUND_CLIPS) {
        clips = filmClips;
        clip = filmClips[filmIndex];
    } else {
        clips = soundClips;
        clip = soundClips[soundIndex];
    }
    for (i = 0; i < CLIP_COUNT; i++) {
        if (AWARDDLG_IsUnlocked(AWARD_FILMCLIPS, award, clips[i])) {
            char normal[REEL_NAME_SIZE];
            char pressed[REEL_NAME_SIZE];
            int color = EVENT_Random(REEL_COLORS);

            sprintf(normal, "reel%d_0", color);
            sprintf(pressed, "reel%d_1", color);
            BUTTON_CreateRadio(0, REEL_BUTTON + clips[i], REEL_LEFT + i % REELS_PER_ROW * REEL_SPACING_X,
                REEL_TOP + i / REELS_PER_ROW * REEL_SPACING_Y, normal, pressed, NULL, NULL, NULL, NULL,
                BUTTON_TRANSPARENT);
        }
    }
    movieplayer_ShowMenu();
    BUTTON_SetState(REEL_BUTTON + clip, BUTTON_PRESSED);
    if (BUTTON_GetState(REEL_BUTTON + clip) >= 0)
        movieplayer_SelectClip(clip);
}

static void movieplayer_ShowMenu(void)
{
    if (!SCENE_IsPlaying(&film1))
        SCENE_PlayAnim(&film1);
    movieplayer_StopClip();
    if (SCENE_IsAdded(&clipAnim))
        SCENE_RemoveAnim(&clipAnim);
}

static void movieplayer_StopClip(void)
{
    if (SCENE_IsPlaying(&film2))
        SCENE_RemoveAnim(&film2);
    if (SCENE_IsAdded(&clipAnim) && SCENE_IsPlaying(&clipAnim))
        SCENE_StopAnim(&clipAnim);
}

static void movieplayer_SelectClip(int clip)
{
    int kind;
    int index;

    movieplayer_ShowMenu();
    movieplayer_FindClip(clip, &kind, &index, clipAnim.name);
    switch (kind) {
    case HOTSPOT_FILM_CLIPS:
        filmIndex = index;
        break;
    case HOTSPOT_SOUND_CLIPS:
        soundIndex = index;
        break;
    }
    clipAnim.flags = kind != HOTSPOT_FILM_CLIPS;
    SCENE_AddAnim(&clipAnim, -1, -1, 0);
}

static int movieplayer_FindClip(int clip, int *kind, int *index, char *name)
{
    int i = MOVIEPLAYER_IndexOf(clip, filmClips, LENGTH(filmClips));

    if (i >= 0) {
        if (kind)
            *kind = HOTSPOT_FILM_CLIPS;
        if (index)
            *index = i;
        if (name)
            sprintf(name, "reel%d", i);
    } else {
        i = MOVIEPLAYER_IndexOf(clip, soundClips, LENGTH(soundClips));
        if (i >= 0) {
            if (kind)
                *kind = HOTSPOT_SOUND_CLIPS;
            if (index)
                *index = i;
            if (name)
                sprintf(name, "sound%d", i);
        }
    }
    return i;
}

int MOVIEPLAYER_IndexOf(intptr_t value, const intptr_t *values, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (values[i] == value)
            return i;
    }
    return -1;
}

static void movieplayer_End(void)
{
    int value;

    DRAW_DestroyFont(&font);
    value = (unsigned short)filmIndex | (unsigned short)soundIndex << 16;
    PROFILE_SetSectionData(DATA_REELS, &value, sizeof(value));
}

static void movieplayer_MouseDown(int hotspot, int x, int y)
{
    if (hotspot == HOTSPOT_CAR_PART) {
        int found = 1;

        PROFILE_SetSectionData(DATA_CAR_PART, &found, sizeof(found));
        AWARDDLG_ShowHidden();
        SCENE_RemoveAnim(&carPart);
    }
}

static void movieplayer_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_PLAY:
        movieplayer_Play();
        break;
    case HOTSPOT_STOP:
        movieplayer_StopClip();
        break;
    case HOTSPOT_EXIT:
        GAME_SetScene("tvstation", 1);
        break;
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_FILM_CLIPS:
    case HOTSPOT_SOUND_CLIPS:
        movieplayer_ShowReels(hotspot);
        break;
    default:
        if (hotspot >= REEL_BUTTON && hotspot < REEL_BUTTON + AWARDDLG_GetCount(AWARD_FILMCLIPS))
            movieplayer_SelectClip(hotspot - REEL_BUTTON);
        break;
    }
}

static void movieplayer_Play(void)
{
    if (SCENE_IsAdded(&clipAnim)) {
        if (SCENE_IsPlaying(&clipAnim))
            SCENE_StopAnim(&clipAnim);
        SCENE_StartAnim(&clipAnim);
        SCENE_PlayAnim(&film2);
    }
}

static void movieplayer_Twitch(int position, intptr_t data)
{
    SCENE_PlayAnim(needles[EVENT_Random(NEEDLE_COUNT)]);
}

static void movieplayer_AnimFinished(Anim *anim)
{
    if (anim == &clipAnim && SCENE_IsPlaying(&film2))
        SCENE_RemoveAnim(&film2);
    if (anim == &film1)
        SCENE_RemoveAnim(anim);
    if (movieplayer_IsNeedle(anim))
        SCENE_RemoveAnim(anim);
}

static int movieplayer_IsNeedle(Anim *anim)
{
    int i;

    for (i = 0; i < NEEDLE_COUNT; i++) {
        if (anim == needles[i])
            return 1;
    }
    return 0;
}

static void movieplayer_Tooltip(int hotspot)
{
    if (hotspot >= REEL_BUTTON && hotspot < REEL_BUTTON + AWARDDLG_GetCount(AWARD_FILMCLIPS))
        TOOLTIP_Show(AWARDDLG_GetName(AWARD_FILMCLIPS, hotspot - REEL_BUTTON));
}
