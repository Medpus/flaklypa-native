#include "racing/racemenu.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "activities/info.h"
#include "dialogs/awarddlg.h"
#include "dialogs/ctrlcfg.h"
#include "dialogs/help.h"
#include "dialogs/sounddlg.h"
#include "engine/array.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/player.h"
#include "engine/profile.h"
#include "engine/random.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/slider.h"
#include "gui/tooltip.h"
#include "racing/race.h"
#include "rooms/buildacar.h"

#define SETTINGS_SECTION 0
#define VOLUME_SECTION_ID 666
#define MAX_CARS 24
#define MAX_TRACKS 16
#define SHUFFLED_CARS 7
#define TITLES 9
#define DEFAULT_OPPONENTS 3
#define LAP_TIME_LEVEL 0x80000000
#define TEXT_ALIGN 0x101
#define HISCORE_ORDER (HISCORE_LOWEST_FIRST | HISCORE_HUNDREDTHS)

enum {
    BUTTON_HELP = 1,
    BUTTON_EXIT,
    PICTURE_TRACK,
    PICTURE_CAR1,
    PICTURE_CAR2,
    SLIDER_MODE,
    SLIDER_LAPS,
    SLIDER_OPPONENTS,
    BUTTON_TRACK_PREV = 10,
    BUTTON_TRACK_NEXT,
    BUTTON_CONTROLS1,
    BUTTON_CAR1_PREV,
    BUTTON_CAR1_NEXT,
    BUTTON_CONTROLS2,
    BUTTON_CAR2_PREV,
    BUTTON_CAR2_NEXT,
    BUTTON_START,
    BUTTON_TRICKS,
    BUTTON_RACE_TIMES,
    BUTTON_LAP_TIMES,
    BUTTON_SOUND
};

enum {
    TITLE_TRACK,
    TITLE_PLAYER1,
    TITLE_PLAYER2,
    TITLE_MODE,
    TITLE_LAPS,
    TITLE_DRIVERS,
    TITLE_LAP_TIMES,
    TITLE_RACE_TIMES,
    TITLE_SOUND
};

enum {
    STATE_OPEN,
    STATE_TRACK_AWARD,
    STATE_CAR_AWARD,
    STATE_CAR_STAGE
};

typedef struct {
    int track;
    int cars[RACE_PLAYERS];
    int mode;
    int laps;
    int opponents;
    int frames[3];
    Controls controls[RACE_PLAYERS];
    int tricks;
} Settings;

typedef struct {
    float values[SOUNDDLG_SAMPLE_COUNT];
} Volumes;

/* The profile has the 32-bit layout of Settings, where a joystick pointer takes the space of an int */
typedef struct {
    int values[(offsetof(ControlSet, device) + sizeof(int)) / sizeof(int)];
    int joystick;
} SavedControlSet;

typedef struct {
    int track;
    int cars[RACE_PLAYERS];
    int mode;
    int laps;
    int opponents;
    int frames[3];
    struct {
        SavedControlSet sets[CONTROL_SETS];
        int selected;
    } controls[RACE_PLAYERS];
    int tricks;
} SavedSettings;

/* The build stops here if the size no longer is the one in the profile */
typedef char SavedSettingsSize[sizeof(SavedSettings) == 240 ? 1 : -1];

static void racemenu_LoadSettings(Settings *settings);

static int racemenu_HandleEvent(Event *event);
static void racemenu_ShowNumber(Anim *anim, char *name, const Point *points, int count, int value);
static int racemenu_HasSecondCar(int mode);
static void racemenu_EnableSecondCar(int enabled);
static int racemenu_GetCarValue(void);
static void racemenu_ShowChoice(int resource, char *section, Anim *picture, Anim *label, int value);
static void racemenu_Begin(intptr_t data);
static void racemenu_ApplySettings(Settings *settings);
static void racemenu_InitSettings(Settings *settings);
static void racemenu_InitSetup(Settings *settings, RaceSetup *race);
static void racemenu_LoadChoices(void);
static int racemenu_FindChoices(char *section, int defaultState, int *list, int max);
static void racemenu_UnlockChoices(void);
static void racemenu_LoadFonts(void);
static void racemenu_CreateSliders(void);
static void racemenu_CreateLabels(void);
static void racemenu_CreateButtons(void);
static void racemenu_SelectFromInfo(int button);
static void racemenu_End(void);
static void racemenu_GetSettings(Settings *settings);
static void racemenu_DestroySliders(void);
static void racemenu_DestroyFonts(void);
static void racemenu_DestroyLabels(void);
static void racemenu_StartPicture(int hotspot);
static void racemenu_AnimatePicture(Anim *picture);
static void racemenu_StopPicture(int hotspot);
static void racemenu_MouseDown(int hotspot, int x, int y);
static void racemenu_ShowInfo(int button);
static void racemenu_ButtonClick(int button, int x, int y);
static void racemenu_ChangeCar1(int step);
static int racemenu_ChangeCar(int step, int car, Anim *picture, Anim *label);
static void racemenu_ChangeCar2(int step);
static void racemenu_ChangeTrack(int step);
static void racemenu_Start(void);
static void racemenu_BuildSetup(Settings *settings, RaceSetup *race);
static int racemenu_GetLapLevel(Settings *settings);
static int racemenu_GetRaceLevel(Settings *settings);
static void racemenu_PickCars(Settings *settings, char **names, int count);
static void racemenu_GetCarName(int resource, char *name);
static void racemenu_ShowHiscores(int button);
static void racemenu_ShowVolumes(void);
static void racemenu_SetVolume(int action, int channel, float volume);

static const int lapCounts[3] = {3, 5, 8};
static const RaceMode raceModes[3] = {RACE_SINGLE, RACE_SPLIT_SCREEN, RACE_DEMO};
static const int lapFlags[3] = {0x40000000, 0x20000000, 0x10000000};
static Rect nameRects[3] = {{115, 267, 278, 282}, {115, 560, 278, 576}, {522, 560, 684, 576}};
static Rect titleRects[TITLES] = {{110, 29, 282, 48}, {110, 323, 282, 342}, {517, 323, 690, 342}, {511, 29, 696, 44},
    {511, 128, 696, 143}, {511, 223, 696, 238}, {364, 28, 438, 45}, {364, 61, 438, 78}, {364, 93, 438, 110}};
static Rect sliderRects[3] = {{536, 83, 677, 94}, {533, 182, 677, 193}, {522, 274, 688, 285}};
static const Point modePoints[3] = {{520, 53}, {583, 52}, {656, 53}};
static const Point lapPoints[3] = {{522, 153}, {590, 152}, {663, 152}};
static const Point driverPoints[4] = {{507, 245}, {555, 245}, {610, 246}, {659, 245}};

static char *carSection = "cars";
static char *trackSection = "tracks";
static char *originalCars[] = {"tempo", "white", "red", "blue", "no5", "orange", "rapido", "bike", "truck", "redik"};
static char *originalTracks[RACE_ORIGINAL_TRACKS] = {
    "flaaklypa", "snow", "rally", "mountain", "downtown", "hokkenheim"};
static Anim trackPicture = {" ", 1, 1, 1, 1, PICTURE_TRACK, 64, 67};
static Anim car1Picture = {" ", 1, 1, 1, 1, PICTURE_CAR1, 64, 364};
static Anim car2Picture = {" ", 1, 1, 1, 1, PICTURE_CAR2, 468, 364};
static Anim player2Off = {"player2off", 0, 1, 1, 0, 0, 472, 362};
static Anim blinker = {"blinker", 1, 1, 1, 1, 0, 381, 148};
static Anim volumeSamples[SOUNDDLG_SAMPLE_COUNT] = {
    {"../../common/sound/horn", 1}, {"../../common/sound/speaker", 1}, {"../../common/sound/engine", 1}};

Scene RACEMENU_scene = {SCENE_MENU, "racemenu", "menu", "racemenu:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    racemenu_HandleEvent, 0};

static Ini *ini;
static RaceSetup setup;
static int stage;
static InfoPage infoPage;
static Font font;
static Font grayFont;
static int carList[MAX_CARS];
static int trackList[MAX_TRACKS];
static int carCount;
static int trackCount;
static int trackIndex;
static int car1Index;
static int car2Index;
static Anim trackLabel;
static Anim car1Label;
static Anim car2Label;
static Anim trackTitle;
static Anim player1Title;
static Anim player2Title;
static Anim modeTitle;
static Anim lapsTitle;
static Anim driversTitle;
static Anim lapTimesTitle;
static Anim raceTimesTitle;
static Anim soundTitle;
static Anim modeNumber;
static Anim lapNumber;
static Anim driverNumber;
static int newTimes;
static int newTrack;
static int newLaps;
static HiscoreEntry raceEntry;
static HiscoreEntry lapEntry;
static int racePositions[3];
static int lapPositions[3];
static Volumes volumes;

void RACEMENU_SetNewTimes(int added)
{
    newTimes = added;
}

HiscoreEntry *RACEMENU_GetRaceEntry(void)
{
    return &raceEntry;
}

HiscoreEntry *RACEMENU_GetLapEntry(void)
{
    return &lapEntry;
}

int *RACEMENU_GetRacePositions(void)
{
    return racePositions;
}

int *RACEMENU_GetLapPositions(void)
{
    return lapPositions;
}

static void racemenu_UpdateSlider(int slider, int value)
{
    switch (slider) {
    case SLIDER_MODE:
        racemenu_ShowNumber(&modeNumber, "mode", modePoints, LENGTH(modePoints), value);
        racemenu_EnableSecondCar(racemenu_HasSecondCar(raceModes[value]));
        break;
    case SLIDER_LAPS:
        racemenu_ShowNumber(&lapNumber, "laps", lapPoints, LENGTH(lapPoints), value);
        break;
    case SLIDER_OPPONENTS:
        racemenu_ShowNumber(&driverNumber, "drivers", driverPoints, LENGTH(driverPoints), value);
        break;
    }
}

static void racemenu_ShowNumber(Anim *anim, char *name, const Point *points, int count, int value)
{
    if (SCENE_IsAdded(anim))
        SCENE_RemoveAnim(anim);
    sprintf(anim->name, "%s%d", name, value + 1);
    SCENE_AddAnim(anim, points[value].x, points[value].y, 0);
}

static int racemenu_HasSecondCar(int mode)
{
    return mode > RACE_SINGLE && mode <= RACE_SPLIT_SCREEN;
}

static void racemenu_EnableSecondCar(int enabled)
{
    int added;

    BUTTON_SetState(BUTTON_CAR2_PREV, enabled ? BUTTON_NORMAL : BUTTON_DISABLED);
    BUTTON_SetState(BUTTON_CAR2_NEXT, enabled ? BUTTON_NORMAL : BUTTON_DISABLED);
    BUTTON_SetState(BUTTON_CONTROLS2, enabled ? BUTTON_NORMAL : BUTTON_DISABLED);
    added = SCENE_IsAdded(&player2Off);
    if (enabled) {
        if (added)
            SCENE_RemoveAnim(&player2Off);
        racemenu_ShowChoice(carList[car2Index], carSection, NULL, &car2Label, racemenu_GetCarValue());
    } else {
        if (!added)
            SCENE_AddAnim(&player2Off, -1, -1, 1);
        LABEL_Clear(&car2Label);
        LABEL_Invalidate(&car2Label);
    }
}

static int racemenu_GetCarValue(void)
{
    return stage * 2 + 2;
}

static char *racemenu_GetResource(char *section, int resource, char *fallback)
{
    char key[32];

    if (GAME_isOriginal) {
        if (section == trackSection)
            return resource < LENGTH(originalTracks) ? originalTracks[resource] : fallback;
        return resource < LENGTH(originalCars) ? originalCars[resource] : fallback;
    }
    sprintf(key, "resource%d", resource);
    return INI_GetString(ini, section, key, fallback);
}

static char *racemenu_GetName(char *section, int resource, char *fallback)
{
    char key[32];
    char *name;

    if (GAME_isOriginal) {
        if (section == trackSection)
            return AWARDDLG_GetName(AWARD_TRACKS, resource);
        if (resource > 0)
            return AWARDDLG_GetName(AWARD_CARS, resource);
        return LANGUAGE_GetText("racemenu:ILTEMPO");
    }
    sprintf(key, "name%d", resource);
    name = INI_GetString(ini, section, key, NULL);
    return name ? LANGUAGE_GetText(name) : fallback;
}

static void racemenu_ShowChoice(int resource, char *section, Anim *picture, Anim *label, int value)
{
    char text[64];
    char *string;

    if (picture) {
        int frame = 1;
        int playing = 0;

        if (SCENE_IsAdded(picture)) {
            frame = PLAYER_GetFrame(picture->player);
            playing = SCENE_IsPlaying(picture);
            SCENE_RemoveAnim(picture);
        }
        string = racemenu_GetResource(section, resource, NULL);
        if (string) {
            strcpy(picture->name, string);
            SCENE_AddAnim(picture, -1, -1, 0);
            PLAYER_ShowFrame(picture->player, frame);
            if (playing)
                SCENE_StartAnim(picture);
        }
    }
    if (label) {
        string = racemenu_GetName(section, resource, NULL);
        if (string) {
            sprintf(text, string, value);
            LABEL_Print(label, &font, text, TEXT_ALIGN);
        }
    }
}

static int racemenu_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        racemenu_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        racemenu_End();
        break;
    case EVENT_HOTSPOT_ENTER:
        racemenu_StartPicture(event->hotspot);
        break;
    case EVENT_HOTSPOT_LEAVE:
        racemenu_StopPicture(event->hotspot);
        break;
    case EVENT_MOUSE_DOWN:
        racemenu_MouseDown(event->hotspot, (unsigned short)event->position, (unsigned int)event->position >> 16);
        break;
    case EVENT_BUTTON_CLICK:
        racemenu_ButtonClick(event->hotspot, (unsigned short)event->position, (unsigned int)event->position >> 16);
        break;
    case EVENT_DRAG:
        SLIDER_Drag(event->hotspot, (unsigned short)event->position, (unsigned int)event->position >> 16, event->data,
            event->dragData);
        break;
    case EVENT_DROP:
        SLIDER_Drop(event->hotspot, (unsigned short)event->position, (unsigned int)event->position >> 16, event->data,
            event->dragData);
        break;
    case EVENT_SLIDER_CHANGE:
        racemenu_UpdateSlider(event->position, event->hotspot);
        break;
    }
    return 0;
}

static void racemenu_Begin(intptr_t data)
{
    Settings settings;

    MUSIC_Play("theme", 0);
    ini = GAME_isOriginal ? NULL : INI_Load(SCENE_GetPath("race.ini"));
    TOOLTIP_Begin(NULL);
    racemenu_LoadFonts();
    racemenu_CreateLabels();
    racemenu_CreateButtons();
    racemenu_CreateSliders();
    racemenu_LoadChoices();
    racemenu_InitSettings(&settings);
    racemenu_InitSetup(&settings, &setup);
    racemenu_ApplySettings(&settings);
    racemenu_SelectFromInfo(data);
    SCENE_AddAnim(&blinker, -1, -1, -1);
    SCENE_StartAnim(&blinker);
}

static void racemenu_ApplySettings(Settings *settings)
{
    trackIndex = CLAMP(settings->track, 0, trackCount - 1);
    car1Index = CLAMP(settings->cars[0], 0, carCount - 1);
    car2Index = CLAMP(settings->cars[1], 0, carCount - 1);
    racemenu_ShowChoice(trackList[trackIndex], trackSection, &trackPicture, &trackLabel, 0);
    racemenu_ShowChoice(carList[car1Index], carSection, &car1Picture, &car1Label, racemenu_GetCarValue());
    racemenu_ShowChoice(carList[car2Index], carSection, &car2Picture, &car2Label, racemenu_GetCarValue());
    PLAYER_ShowFrame(trackPicture.player, settings->frames[0]);
    PLAYER_ShowFrame(car1Picture.player, settings->frames[1]);
    PLAYER_ShowFrame(car2Picture.player, settings->frames[2]);
    SLIDER_SetValue(SLIDER_MODE, settings->mode);
    SLIDER_SetValue(SLIDER_LAPS, settings->laps);
    SLIDER_SetValue(SLIDER_OPPONENTS, settings->opponents);
    racemenu_UpdateSlider(SLIDER_MODE, settings->mode);
    racemenu_UpdateSlider(SLIDER_LAPS, settings->laps);
    racemenu_UpdateSlider(SLIDER_OPPONENTS, settings->opponents);
    BUTTON_SetState(BUTTON_TRICKS, settings->tricks != 0);
}

static void racemenu_InitSettings(Settings *settings)
{
    int i;

    memset(settings, 0, sizeof(Settings));
    for (i = 0; i < RACE_PLAYERS; i++) {
        RACE_SetDefaultControls(&settings->controls[i].sets[0], i, JOYSTICK_KEYBOARD);
        RACE_SetDefaultControls(&settings->controls[i].sets[1], i, JOYSTICK_FIRST);
        RACE_SetDefaultControls(&settings->controls[i].sets[2], i, JOYSTICK_SECOND);
    }
    settings->opponents = DEFAULT_OPPONENTS;
    settings->tricks = 1;
    racemenu_LoadSettings(settings);
    for (i = 0; i < RACE_PLAYERS; i++) {
        settings->controls[i].sets[0].joystick = JOYSTICK_GetKeyboard();
        settings->controls[i].sets[0].device = JOYSTICK_KEYBOARD;
        settings->controls[i].sets[1].joystick = JOYSTICK_Get(0);
        settings->controls[i].sets[1].device = JOYSTICK_FIRST;
        settings->controls[i].sets[2].joystick = JOYSTICK_Get(1);
        settings->controls[i].sets[2].device = JOYSTICK_SECOND;
    }
}

static void racemenu_LoadSettings(Settings *settings)
{
    SavedSettings saved;
    int i, j;

    if (!PROFILE_GetSectionData(SETTINGS_SECTION, &saved, sizeof(saved)))
        return;
    settings->track = saved.track;
    memcpy(settings->cars, saved.cars, sizeof(settings->cars));
    settings->mode = saved.mode;
    settings->laps = saved.laps;
    settings->opponents = saved.opponents;
    memcpy(settings->frames, saved.frames, sizeof(settings->frames));
    for (i = 0; i < RACE_PLAYERS; i++) {
        for (j = 0; j < CONTROL_SETS; j++)
            memcpy(&settings->controls[i].sets[j], saved.controls[i].sets[j].values,
                sizeof(saved.controls[i].sets[j].values));
        settings->controls[i].selected = saved.controls[i].selected;
    }
    settings->tricks = saved.tricks;
}

static void racemenu_SaveSettings(Settings *settings)
{
    SavedSettings saved;
    int i, j;

    memset(&saved, 0, sizeof(saved));
    saved.track = settings->track;
    memcpy(saved.cars, settings->cars, sizeof(saved.cars));
    saved.mode = settings->mode;
    saved.laps = settings->laps;
    saved.opponents = settings->opponents;
    memcpy(saved.frames, settings->frames, sizeof(saved.frames));
    for (i = 0; i < RACE_PLAYERS; i++) {
        for (j = 0; j < CONTROL_SETS; j++)
            memcpy(saved.controls[i].sets[j].values, &settings->controls[i].sets[j],
                sizeof(saved.controls[i].sets[j].values));
        saved.controls[i].selected = settings->controls[i].selected;
    }
    saved.tricks = settings->tricks;
    PROFILE_SetSectionData(SETTINGS_SECTION, &saved, sizeof(saved));
}

static void racemenu_InitSetup(Settings *settings, RaceSetup *race)
{
    memset(race, 0, sizeof(RaceSetup));
    memcpy(race->controls, settings->controls, sizeof(race->controls));
}

static void racemenu_LoadChoices(void)
{
    carCount = racemenu_FindChoices(carSection, STATE_CAR_AWARD, carList, MAX_CARS);
    trackCount = racemenu_FindChoices(trackSection, STATE_TRACK_AWARD, trackList, MAX_TRACKS);
    racemenu_UnlockChoices();
    car1Index = 0;
    car2Index = 0;
    trackIndex = 0;
}

static int racemenu_FindChoices(char *section, int defaultState, int *list, int max)
{
    int count = 0;
    int trackAwards = AWARDDLG_Get(AWARD_TRACKS);
    int carAwards = AWARDDLG_Get(AWARD_CARS);
    int i;

    stage = BUILDACAR_GetStage();
    for (i = 0; i < max; i++) {
        char key[32];
        int state, level;
        int open = 0;

        if (!racemenu_GetResource(section, i, NULL))
            break;
        sprintf(key, "state%d", i);
        state = INI_GetInt(ini, section, key, defaultState);
        sprintf(key, "level%d", i);
        level = INI_GetInt(ini, section, key, GAME_isOriginal ? i : 0);
        switch (state) {
        case STATE_OPEN:
            open = 1;
            break;
        case STATE_TRACK_AWARD:
            open = AWARDDLG_IsUnlocked(AWARD_TRACKS, trackAwards, level);
            break;
        case STATE_CAR_AWARD:
            open = AWARDDLG_IsUnlocked(AWARD_CARS, carAwards, level);
            break;
        case STATE_CAR_STAGE:
            open = level <= stage;
            break;
        }
        if (open)
            list[count++] = i;
    }
    return count;
}

static void racemenu_UnlockChoices(void)
{
    int carAwards = AWARDDLG_Get(AWARD_CARS);
    int trackAwards;
    int awards[PROFILE_AWARDS];
    int i;

    for (i = 0; i < carCount; i++) {
        int car = carList[i];

        if (!AWARDDLG_IsUnlocked(AWARD_CARS, carAwards, car))
            carAwards = AWARDDLG_Unlock(AWARD_CARS, carAwards, car);
    }
    trackAwards = AWARDDLG_Get(AWARD_TRACKS);
    for (i = 0; i < trackCount; i++) {
        int track = trackList[i];

        if (!AWARDDLG_IsUnlocked(AWARD_TRACKS, trackAwards, track))
            trackAwards = AWARDDLG_Unlock(AWARD_TRACKS, trackAwards, track);
    }
    PROFILE_GetAwards(awards);
    if (awards[AWARD_CARS] != carAwards || awards[AWARD_TRACKS] != trackAwards) {
        awards[AWARD_CARS] = carAwards;
        awards[AWARD_TRACKS] = trackAwards;
        PROFILE_SetAwards(awards);
    }
}

static void racemenu_LoadFonts(void)
{
    BITFONT_Load(&font, "Arial Black 08");
    BITFONT_Load(&grayFont, "Arial Black 08 Gray");
}

static void racemenu_CreateSliders(void)
{
    Point size;

    SLIDER_SetZ(0);
    RECT_GetSize(&sliderRects[1], &size.x, &size.y);
    SLIDER_Create(SLIDER_LAPS, sliderRects[1].left, sliderRects[1].top, size.x, size.y, "slider_button",
        SLIDER_HORIZONTAL);
    SLIDER_SetRange(SLIDER_LAPS, 0, LENGTH(lapPoints) - 1);
    RECT_GetSize(&sliderRects[2], &size.x, &size.y);
    SLIDER_Create(SLIDER_OPPONENTS, sliderRects[2].left, sliderRects[2].top, size.x, size.y, "slider_button",
        SLIDER_HORIZONTAL);
    SLIDER_SetRange(SLIDER_OPPONENTS, 0, LENGTH(driverPoints) - 1);
    RECT_GetSize(&sliderRects[0], &size.x, &size.y);
    SLIDER_Create(SLIDER_MODE, sliderRects[0].left, sliderRects[0].top, size.x, size.y, "slider_button",
        SLIDER_HORIZONTAL);
    SLIDER_SetRange(SLIDER_MODE, 0, LENGTH(modePoints) - 1);
}

static void racemenu_CreateLabels(void)
{
    LABEL_CreateInRect(&trackLabel, &nameRects[0], 0);
    LABEL_CreateInRect(&car1Label, &nameRects[1], 0);
    LABEL_CreateInRect(&car2Label, &nameRects[2], 0);
    LABEL_CreateText(&trackTitle, &titleRects[TITLE_TRACK], 0, &font, LANGUAGE_GetText("racemenu:TRACK"), TEXT_ALIGN);
    LABEL_CreateText(&player1Title, &titleRects[TITLE_PLAYER1], 0, &font, LANGUAGE_GetText("racemenu:PLAYER1"),
        TEXT_ALIGN);
    LABEL_CreateText(&player2Title, &titleRects[TITLE_PLAYER2], 0, &font, LANGUAGE_GetText("racemenu:PLAYER2"),
        TEXT_ALIGN);
    LABEL_CreateText(&modeTitle, &titleRects[TITLE_MODE], 0, &font, LANGUAGE_GetText("racemenu:MODE"), TEXT_ALIGN);
    LABEL_CreateText(&lapsTitle, &titleRects[TITLE_LAPS], 0, &font, LANGUAGE_GetText("racemenu:LAPS"), TEXT_ALIGN);
    LABEL_CreateText(&driversTitle, &titleRects[TITLE_DRIVERS], 0, &font, LANGUAGE_GetText("racemenu:DRIVERS"),
        TEXT_ALIGN);
    LABEL_CreateText(&raceTimesTitle, &titleRects[TITLE_RACE_TIMES], 0, &font, LANGUAGE_GetText("racemenu:RACETIME"),
        TEXT_ALIGN);
    LABEL_CreateText(&lapTimesTitle, &titleRects[TITLE_LAP_TIMES], 0, &font, LANGUAGE_GetText("racemenu:LAPTIME"),
        TEXT_ALIGN);
    LABEL_CreateText(&soundTitle, &titleRects[TITLE_SOUND], 0, &font, LANGUAGE_GetText("racemenu:SOUND"), TEXT_ALIGN);
}

static void racemenu_CreateButtons(void)
{
    BUTTON_Init();
    BUTTON_SetZ(0);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_START, 357, 289, "start_0", "start_1", NULL, NULL, NULL, "racemenu:TIP_START", 0);
    BUTTON_Create(BUTTON_LAP_TIMES, 439, 28, "button_0", "button_1", NULL, NULL, NULL, "racemenu:TIP_LAPTIME", 0);
    BUTTON_Create(BUTTON_RACE_TIMES, 439, 61, "button_0", "button_1", NULL, NULL, NULL, "racemenu:TIP_RACETIME", 0);
    BUTTON_Create(BUTTON_SOUND, 439, 93, "button_0", "button_1", NULL, NULL, NULL, "racemenu:TIP_SOUND", 0);
    BUTTON_CreateToggle(BUTTON_TRICKS, 355, 498, "tricks_0", "tricks_1", NULL, NULL, NULL, "racemenu:TIP_TRICKS", 0);
    BUTTON_Create(BUTTON_TRACK_NEXT, 279, 251, "next_0", "next_1", NULL, NULL, NULL, "racemenu:TRACK_NEXT",
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_CAR1_NEXT, 279, 546, "next_0", "next_1", NULL, NULL, NULL, "racemenu:CAR_NEXT",
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_CAR2_NEXT, 687, 546, "next_0", "next_1", NULL, NULL, NULL, "racemenu:CAR_NEXT",
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_TRACK_PREV, 81, 251, "prev_0", "prev_1", NULL, NULL, NULL, "racemenu:TRACK_PREV",
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_CAR1_PREV, 81, 546, "prev_0", "prev_1", NULL, NULL, NULL, "racemenu:CAR_PREV",
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_CAR2_PREV, 488, 545, "prev_0", "prev_1", NULL, NULL, NULL, "racemenu:CAR_PREV",
        BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_CONTROLS1, 30, 512, "ply1_0", "ply1_1", NULL, NULL, NULL, "racemenu:CAR_INFO", 0);
    BUTTON_Create(BUTTON_CONTROLS2, 730, 511, "ply2_0", "ply2_1", NULL, NULL, NULL, "racemenu:CAR_INFO", 0);
}

static void racemenu_SelectFromInfo(int button)
{
    int index;

    switch (button) {
    case PICTURE_TRACK:
        racemenu_ShowChoice(infoPage.index, trackSection, &trackPicture, &trackLabel, 0);
        index = ARRAY_Find(trackList, trackCount, sizeof(trackList[0]), &infoPage.index);
        if (index >= 0)
            trackIndex = index;
        break;
    case PICTURE_CAR1:
        racemenu_ShowChoice(infoPage.index, carSection, &car1Picture, &car1Label, racemenu_GetCarValue());
        index = ARRAY_Find(carList, carCount, sizeof(carList[0]), &infoPage.index);
        if (index >= 0)
            car1Index = index;
        break;
    case PICTURE_CAR2:
        racemenu_ShowChoice(infoPage.index, carSection, &car2Picture, &car2Label, racemenu_GetCarValue());
        index = ARRAY_Find(carList, carCount, sizeof(carList[0]), &infoPage.index);
        if (index >= 0)
            car2Index = index;
        break;
    }
}

static void racemenu_End(void)
{
    Settings settings;

    racemenu_GetSettings(&settings);
    racemenu_SaveSettings(&settings);
    racemenu_DestroySliders();
    racemenu_DestroyLabels();
    racemenu_DestroyFonts();
    INI_Free(ini);
}

static void racemenu_GetSettings(Settings *settings)
{
    memset(settings, 0, sizeof(Settings));
    settings->frames[0] = PLAYER_GetFrame(trackPicture.player);
    settings->frames[1] = PLAYER_GetFrame(car1Picture.player);
    settings->frames[2] = PLAYER_GetFrame(car2Picture.player);
    settings->track = trackIndex;
    settings->cars[0] = car1Index;
    settings->cars[1] = car2Index;
    settings->mode = SLIDER_GetValue(SLIDER_MODE);
    settings->laps = SLIDER_GetValue(SLIDER_LAPS);
    settings->opponents = SLIDER_GetValue(SLIDER_OPPONENTS);
    memcpy(settings->controls, setup.controls, sizeof(settings->controls));
    settings->tricks = BUTTON_GetState(BUTTON_TRICKS) == BUTTON_PRESSED;
}

static void racemenu_DestroySliders(void)
{
    SLIDER_Destroy(SLIDER_MODE);
    SLIDER_Destroy(SLIDER_LAPS);
    SLIDER_Destroy(SLIDER_OPPONENTS);
}

static void racemenu_DestroyFonts(void)
{
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&grayFont);
}

static void racemenu_DestroyLabels(void)
{
    LABEL_Destroy(&trackLabel);
    LABEL_Destroy(&car1Label);
    LABEL_Destroy(&car2Label);
    LABEL_Destroy(&trackTitle);
    LABEL_Destroy(&player1Title);
    LABEL_Destroy(&player2Title);
    LABEL_Destroy(&modeTitle);
    LABEL_Destroy(&lapsTitle);
    LABEL_Destroy(&driversTitle);
    LABEL_Destroy(&raceTimesTitle);
    LABEL_Destroy(&lapTimesTitle);
    LABEL_Destroy(&soundTitle);
}

static void racemenu_StartPicture(int hotspot)
{
    switch (hotspot) {
    case PICTURE_TRACK:
        racemenu_AnimatePicture(&trackPicture);
        break;
    case PICTURE_CAR1:
        racemenu_AnimatePicture(&car1Picture);
        break;
    case PICTURE_CAR2:
        racemenu_AnimatePicture(&car2Picture);
        break;
    }
}

static void racemenu_AnimatePicture(Anim *picture)
{
    if (picture && picture->player) {
        int frame = PLAYER_GetFrame(picture->player);

        SCENE_StartAnim(picture);
        PLAYER_ShowFrame(picture->player, frame);
    }
}

static void racemenu_StopPicture(int hotspot)
{
    switch (hotspot) {
    case PICTURE_TRACK:
        SCENE_StopAnim(&trackPicture);
        break;
    case PICTURE_CAR1:
        SCENE_StopAnim(&car1Picture);
        break;
    case PICTURE_CAR2:
        SCENE_StopAnim(&car2Picture);
        break;
    }
}

static void racemenu_MouseDown(int hotspot, int x, int y)
{
    if (hotspot >= PICTURE_TRACK && hotspot <= PICTURE_CAR2)
        racemenu_ShowInfo(hotspot);
    else
        SLIDER_Click(hotspot, x, y);
}

static void racemenu_ShowInfo(int button)
{
    Settings settings;
    int resource;
    int category = AWARD_CARS;

    racemenu_GetSettings(&settings);
    infoPage.unused = 0;
    infoPage.name = "track";
    if (button != PICTURE_TRACK)
        infoPage.name = "car";
    switch (button) {
    case PICTURE_TRACK:
        category = AWARD_TRACKS;
        resource = trackList[settings.track];
        break;
    case PICTURE_CAR1:
        resource = carList[settings.cars[0]];
        break;
    case PICTURE_CAR2:
        resource = carList[settings.cars[1]];
        break;
    }
    infoPage.index = resource;
    infoPage.category = category;
    infoPage.scene = "racemenu";
    infoPage.data = button;
    GAME_SetScene("info", (intptr_t)&infoPage);
}

static void racemenu_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_TRACK_PREV:
        racemenu_ChangeTrack(-1);
        break;
    case BUTTON_TRACK_NEXT:
        racemenu_ChangeTrack(1);
        break;
    case BUTTON_CAR1_PREV:
        racemenu_ChangeCar1(-1);
        break;
    case BUTTON_CAR1_NEXT:
        racemenu_ChangeCar1(1);
        break;
    case BUTTON_CAR2_PREV:
        racemenu_ChangeCar2(-1);
        break;
    case BUTTON_CAR2_NEXT:
        racemenu_ChangeCar2(1);
        break;
    case BUTTON_CONTROLS1:
        CTRLCFG_Show(&setup.controls[0], 0);
        break;
    case BUTTON_CONTROLS2:
        CTRLCFG_Show(&setup.controls[1], 1);
        break;
    case BUTTON_SOUND:
        racemenu_ShowVolumes();
        break;
    case BUTTON_RACE_TIMES:
    case BUTTON_LAP_TIMES:
        racemenu_ShowHiscores(button);
        break;
    case BUTTON_START:
        racemenu_Start();
        break;
    }
}

static void racemenu_ChangeCar1(int step)
{
    car1Index = racemenu_ChangeCar(step, car1Index, &car1Picture, &car1Label);
}

static int racemenu_ChangeCar(int step, int car, Anim *picture, Anim *label)
{
    int index = INFO_Wrap(car, carCount, step);

    racemenu_ShowChoice(carList[index], carSection, picture, label, racemenu_GetCarValue());
    return index;
}

static void racemenu_ChangeCar2(int step)
{
    car2Index = racemenu_ChangeCar(step, car2Index, &car2Picture, &car2Label);
}

static void racemenu_ChangeTrack(int step)
{
    int index = INFO_Wrap(trackIndex, trackCount, step);

    racemenu_ShowChoice(trackList[index], trackSection, &trackPicture, &trackLabel, 0);
    trackIndex = index;
}

static void racemenu_Start(void)
{
    Settings settings;

    racemenu_GetSettings(&settings);
    racemenu_BuildSetup(&settings, &setup);
    newTimes = 0;
    newTrack = trackList[settings.track];
    newLaps = lapCounts[settings.laps];
    GAME_SetScene("racing", (intptr_t)&setup);
}

static void racemenu_BuildSetup(Settings *settings, RaceSetup *race)
{
    char *names[RACE_MAX_CARS];
    int i;

    race->raceLevel = racemenu_GetRaceLevel(settings);
    race->lapLevel = racemenu_GetLapLevel(settings);
    race->carCount = settings->opponents + 1;
    race->laps = lapCounts[settings->laps];
    race->mode = raceModes[settings->mode];
    if (race->mode == RACE_SPLIT_SCREEN && race->carCount < RACE_PLAYERS)
        race->carCount = RACE_PLAYERS;
    strcpy(race->track, racemenu_GetResource(trackSection, trackList[settings->track], "unknown"));
    for (i = 0; i < RACE_MAX_CARS; i++)
        names[i] = race->cars[i];
    racemenu_PickCars(settings, names, race->carCount);
    race->pickups = settings->tricks;
}

static int racemenu_GetLapLevel(Settings *settings)
{
    return trackList[settings->track] | LAP_TIME_LEVEL;
}

static int racemenu_GetRaceLevel(Settings *settings)
{
    return lapFlags[settings->laps] | trackList[settings->track];
}

static void racemenu_PickCars(Settings *settings, char **names, int count)
{
    int players = count > 1 && racemenu_HasSecondCar(raceModes[settings->mode]) ? 2 : 1;
    int cars[SHUFFLED_CARS];
    int shuffled[SHUFFLED_CARS];
    int remaining = 0;
    int i;

    for (i = 0; i < players; i++)
        racemenu_GetCarName(carList[settings->cars[i]], names[i]);

    /* Only the first seven cars can be opponents. Players can also pick the special vehicles. */
    for (i = 0; i < SHUFFLED_CARS; i++) {
        if (i != carList[settings->cars[0]] && (players == 1 || i != carList[settings->cars[1]]))
            cars[remaining++] = i;
    }
    RANDOM_Shuffle(shuffled, cars, remaining);
    for (i = players; i < count; i++)
        racemenu_GetCarName(shuffled[i - players], names[i]);
}

static void racemenu_GetCarName(int resource, char *name)
{
    strcpy(name, racemenu_GetResource(carSection, resource, "unknown"));
}

static void racemenu_ShowHiscores(int button)
{
    Settings settings;
    char title[64];
    char *name;
    HiscoreEntry *entry = NULL;
    int *positions = NULL;
    int level;

    racemenu_GetSettings(&settings);
    name = racemenu_GetName(trackSection, trackList[settings.track], "unknown");
    switch (button) {
    case BUTTON_RACE_TIMES:
        sprintf(title, LANGUAGE_GetText("racemenu:HISCORE_RACETIME"), name, lapCounts[settings.laps]);
        level = racemenu_GetRaceLevel(&settings);
        if (newTimes && newTrack == trackList[settings.track] && newLaps == lapCounts[settings.laps]) {
            entry = &raceEntry;
            positions = racePositions;
        }
        break;
    case BUTTON_LAP_TIMES:
        sprintf(title, LANGUAGE_GetText("racemenu:HISCORE_LAPTIME"), name);
        level = racemenu_GetLapLevel(&settings);
        if (newTimes && newTrack == trackList[settings.track]) {
            entry = &lapEntry;
            positions = lapPositions;
        }
        break;
    default:
        return;
    }
    HISCORE_ShowSection("racing", title, level, entry, positions, HISCORE_ORDER);
}

static void racemenu_ShowVolumes(void)
{
    char *texts[SOUNDDLG_SAMPLE_COUNT];
    int i;

    texts[0] = LANGUAGE_GetText("racemenu:EFFECT");
    texts[1] = LANGUAGE_GetText("racemenu:SPEECH");
    texts[2] = LANGUAGE_GetText("racemenu:MUSIC");
    {
        Volumes defaults = {{0.75f, 0.75f, 0.75f}};

        volumes = defaults;
    }
    PROFILE_GetData("racing", VOLUME_SECTION_ID, &volumes, sizeof(volumes));
    if (SOUNDDLG_ShowVolumes(texts, volumes.values, racemenu_SetVolume) == SOUNDDLG_OK)
        PROFILE_SetData("racing", VOLUME_SECTION_ID, &volumes, sizeof(volumes));
    for (i = 0; i < SOUNDDLG_SAMPLE_COUNT; i++) {
        if (SCENE_IsAdded(&volumeSamples[i]))
            SCENE_RemoveAnim(&volumeSamples[i]);
    }
}

static void racemenu_SetVolume(int action, int channel, float volume)
{
    Anim *sample = &volumeSamples[channel];

    switch (action) {
    case SOUNDDLG_STOP_SAMPLE:
        if (SCENE_IsAdded(sample))
            SCENE_RemoveAnim(sample);
        break;
    case SOUNDDLG_PLAY_SAMPLE:
        if (0.0f <= volume)
            volumes.values[channel] = volume;
        if (!SCENE_IsAdded(sample))
            SCENE_AddAnim(sample, 0, 0, 0);
        if (!SCENE_IsPlaying(sample))
            SCENE_StartAnim(sample);
        if (sample->player)
            PLAYER_SetVolume(sample->player, volumes.values[channel], 0);
        break;
    }
}

int RACEMENU_GetTime(void)
{
    return EVENT_GetTime();
}

void RACEMENU_ResetStopwatch(Stopwatch *watch)
{
    watch->previous = 0;
    watch->delta = 0;
    watch->stopTime = 0;
    watch->stopped = 0;
    watch->start = RACEMENU_GetTime();
}

int RACEMENU_GetElapsed(Stopwatch *watch)
{
    if (!watch->stopped)
        watch->elapsed = RACEMENU_GetTime() - watch->start;
    return watch->elapsed;
}

int RACEMENU_GetDelta(Stopwatch *watch)
{
    if (!watch->stopped) {
        int elapsed = RACEMENU_GetElapsed(watch);

        watch->delta = elapsed - watch->previous;
        watch->previous = elapsed;
    }
    return watch->delta;
}

void RACEMENU_StopStopwatch(Stopwatch *watch)
{
    watch->stopTime = RACEMENU_GetElapsed(watch);
    watch->stopped = 1;
}
