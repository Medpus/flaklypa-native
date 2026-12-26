#include "dialogs/sounddlg.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "activities/info.h"
#include "engine/bitfont.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/player.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"
#include "gui/slider.h"
#include "gui/tooltip.h"

#define HANDLER_PRIORITY 50

#define DIALOG_Z 500
#define ITEM_Z (DIALOG_Z + 1)

#define DIALOG_WIDTH 384
#define DIALOG_HEIGHT 215
#define SUBTITLE_DIALOG_HEIGHT 289

#define OK_LEFT 197
#define CANCEL_LEFT 286

#define SLIDER_LEFT 123
#define SLIDER_WIDTH 163
#define SLIDER_HEIGHT 21
#define SOUND_TOP 53
#define SPEECH_TOP 91
#define MUSIC_TOP 130
#define DECREASE_LEFT 91
#define INCREASE_LEFT 300
#define SLIDER_MAX 100
#define SLIDER_STEP 10

#define PERCENT_LEFT 326
#define PERCENT_WIDTH 39
#define PERCENT_HEIGHT 23
#define SOUND_PERCENT_TOP 52
#define SPEECH_PERCENT_TOP 90
#define MUSIC_PERCENT_TOP 129

#define COUNTRY_LEFT 123
#define COUNTRY_TOP 167
#define COUNTRY_WIDTH 163
#define COUNTRY_HEIGHT 23
#define COUNTRY_BUTTON_TOP 168
#define TOGGLE_LEFT 324
#define TOGGLE_TOP 165

#define SOUND_SLIDER 1001
#define SPEECH_SLIDER 1002
#define MUSIC_SLIDER 1003
#define OK_BUTTON 1004
#define CANCEL_BUTTON 1005
#define TOGGLE_BUTTON 1006
#define PREVIOUS_BUTTON 1007
#define NEXT_BUTTON 1008

#define OPTION_LEVEL 0x00ff
#define OPTION_FLAGS 0xff00

#define COUNTRY_CODE_END ':'
#define LANGUAGE_SEPARATOR ';'

#define KEY_ENTER 13
#define KEY_ESCAPE 27

Anim SOUNDDLG_samples[SOUNDDLG_SAMPLE_COUNT];
SoundCallback SOUNDDLG_callback;

static const Rect titleRect = {13, 8, 364, 38};
static const Rect soundRect = {11, 52, 80, 75};
static const Rect speechRect = {11, 90, 80, 112};
static const Rect musicRect = {11, 129, 80, 151};
static const int buttonTop = 168;
static const int subtitleButtonTop = 205;
static const Rect subtitleRect = {11, 167, 80, 189};
static Dialog soundDialog = {"sounddlg"};
static Dialog subtitleDialog = {"subtitledlg"};

static int subtitlesEnabled;
static int subtitleCountry;
static int country;
static int countryCount;
static Dialog *dialog;
static Anim titleLabel;
static Anim soundLabel;
static Anim speechLabel;
static Anim musicLabel;
static Anim soundPercent;
static Anim speechPercent;
static Anim musicPercent;
static Anim subtitleLabel;
static Anim countryLabel;
static Font smallFont;
static Font largeFont;
static int level;
static int done;
static int result;

static void sounddlg_GetCountryCode(int index, char *code);
static char *sounddlg_GetCountry(int index);
static int sounddlg_Run(char **texts, float *volumes, int *subtitles, char *languages, int flags,
    SoundCallback callback);
static void sounddlg_CreateButtons(Dialog *parent, int flags);
static void sounddlg_CreateTexts(Dialog *parent, char **texts);
static void sounddlg_CreateSliders(Dialog *parent);
static void sounddlg_CreateSubtitles(Dialog *parent, char *languages);
static int sounddlg_FindCountry(char *code, int fallback);
static int sounddlg_CountCountries(void);
static void sounddlg_ShowCountry(Anim *label, int index);
static char *sounddlg_GetCountryName(char *entry);
static void sounddlg_UpdateToggle(void);
static void sounddlg_SetSliders(float *volumes);
static void sounddlg_RestoreVolumes(int volumeLevel, float *volumes);
static void sounddlg_ChangeVolume(int action, int channel, float volume);
static int sounddlg_HandleEvent(Event *event);
static void sounddlg_ButtonClick(int hotspot, int x, int y);
static void sounddlg_ChangeCountry(int delta);
static void sounddlg_Answer(int answer);
static void sounddlg_Close(Dialog *parent);
static void sounddlg_MouseDown(int hotspot, int x, int y);
static void sounddlg_KeyPress(int key);
static void sounddlg_SliderChange(int slider, int value);
static void sounddlg_Drag(int hotspot, int x, int y, intptr_t data, intptr_t slider);
static void sounddlg_Drop(int hotspot, int x, int y, intptr_t data, intptr_t slider);
static void sounddlg_Cancel(void);

static void sounddlg_Save(int *subtitles, char *languages)
{
    if (subtitles)
        *subtitles = subtitlesEnabled;
    if (languages) {
        int length;

        sounddlg_GetCountryCode(subtitleCountry, languages);
        length = strlen(languages);
        strcat(languages, ";");
        sounddlg_GetCountryCode(country, languages + length + 1);
    }
}

static void sounddlg_GetCountryCode(int index, char *code)
{
    char *entry;
    char *end;

    *code = '\0';
    entry = sounddlg_GetCountry(index);
    end = strchr(entry, COUNTRY_CODE_END);
    if (end) {
        int length = end - entry;

        strncpy(code, entry, length);
        code[length] = '\0';
    }
}

static char *sounddlg_GetCountry(int index)
{
    int i = 0;
    char *entry = LANGUAGE_GetText("sounddlg:COUNTRIES");

    for (; *entry && i != index; i++)
        entry += strlen(entry) + 1;
    return entry;
}

int SOUNDDLG_ShowVolumes(char **texts, float *volumes, SoundCallback callback)
{
    return sounddlg_Run(texts, volumes, NULL, NULL, 0, callback);
}

static int sounddlg_Run(char **texts, float *volumes, int *subtitles, char *languages, int flags,
    SoundCallback callback)
{
    Point position;
    int height = DIALOG_HEIGHT;

    dialog = &soundDialog;
    if (flags & SOUNDDLG_SUBTITLES) {
        dialog = &subtitleDialog;
        height = SUBTITLE_DIALOG_HEIGHT;
    }
    TOOLTIP_Hide();
    DIALOG_Center(&position.x, &position.y, DIALOG_WIDTH, height, ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_Open(dialog, position.x, position.y, DIALOG_Z);
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&largeFont, "Amerigo BT_14_");
    sounddlg_CreateTexts(dialog, texts);
    sounddlg_CreateButtons(dialog, flags);
    sounddlg_CreateSliders(dialog);
    if (flags & SOUNDDLG_SUBTITLES) {
        subtitlesEnabled = *subtitles;
        sounddlg_CreateSubtitles(dialog, languages);
    }
    SOUNDDLG_callback = callback;
    sounddlg_SetSliders(volumes);
    HANDLER_Add(HANDLER_PRIORITY, sounddlg_HandleEvent);
    done = 0;
    result = SOUNDDLG_CANCEL;
    do {
    } while (GAME_Run() && !done);
    return result;
}

static void sounddlg_CreateButtons(Dialog *parent, int flags)
{
    int top = buttonTop;
    int z;
    Font *font;

    if (flags & SOUNDDLG_SUBTITLES)
        top = subtitleButtonTop;
    z = BUTTON_SetZ(ITEM_Z);
    font = BUTTON_SetFont(&smallFont);
    DIALOG_AddButton(parent, OK_BUTTON, OK_LEFT, top, "button_0", "button_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:OK"), NULL, 0);
    DIALOG_AddButton(parent, CANCEL_BUTTON, CANCEL_LEFT, top, "button_0", "button_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:CANCEL"), NULL, 0);
    BUTTON_SetFont(font);
    BUTTON_SetZ(z);
}

static void sounddlg_CreateTexts(Dialog *parent, char **texts)
{
    DIALOG_AddText(parent, &titleLabel, &titleRect, ITEM_Z, &largeFont, LANGUAGE_GetText("sounddlg:TITLE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddText(parent, &soundLabel, &soundRect, ITEM_Z, &smallFont, texts[MUSIC_SOUND],
        ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddText(parent, &speechLabel, &speechRect, ITEM_Z, &smallFont, texts[MUSIC_SPEECH],
        ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddText(parent, &musicLabel, &musicRect, ITEM_Z, &smallFont, texts[MUSIC_BACKGROUND],
        ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddLabel(parent, &soundPercent, PERCENT_LEFT, SOUND_PERCENT_TOP, PERCENT_WIDTH, PERCENT_HEIGHT, ITEM_Z);
    DIALOG_AddLabel(parent, &speechPercent, PERCENT_LEFT, SPEECH_PERCENT_TOP, PERCENT_WIDTH, PERCENT_HEIGHT, ITEM_Z);
    DIALOG_AddLabel(parent, &musicPercent, PERCENT_LEFT, MUSIC_PERCENT_TOP, PERCENT_WIDTH, PERCENT_HEIGHT, ITEM_Z);
}

static void sounddlg_CreateSliders(Dialog *parent)
{
    int z;

    SLIDER_SetZ(ITEM_Z);
    z = BUTTON_SetZ(ITEM_Z);
    DIALOG_AddSlider(parent, SOUND_SLIDER, SLIDER_LEFT, SOUND_TOP, SLIDER_WIDTH, SLIDER_HEIGHT, "thumb",
        SLIDER_HORIZONTAL);
    DIALOG_AddScrollButton(parent, SOUND_SLIDER, DECREASE_LEFT, SOUND_TOP, "down_0", "down_1", SLIDER_DECREASE);
    DIALOG_AddScrollButton(parent, SOUND_SLIDER, INCREASE_LEFT, SOUND_TOP, "up_0", "up_1", SLIDER_INCREASE);
    SLIDER_SetRange(SOUND_SLIDER, 0, SLIDER_MAX);
    SLIDER_SetStep(SOUND_SLIDER, SLIDER_STEP);
    DIALOG_AddSlider(parent, SPEECH_SLIDER, SLIDER_LEFT, SPEECH_TOP, SLIDER_WIDTH, SLIDER_HEIGHT, "thumb",
        SLIDER_HORIZONTAL);
    DIALOG_AddScrollButton(parent, SPEECH_SLIDER, DECREASE_LEFT, SPEECH_TOP, "down_0", "down_1", SLIDER_DECREASE);
    DIALOG_AddScrollButton(parent, SPEECH_SLIDER, INCREASE_LEFT, SPEECH_TOP, "up_0", "up_1", SLIDER_INCREASE);
    SLIDER_SetRange(SPEECH_SLIDER, 0, SLIDER_MAX);
    SLIDER_SetStep(SPEECH_SLIDER, SLIDER_STEP);
    DIALOG_AddSlider(parent, MUSIC_SLIDER, SLIDER_LEFT, MUSIC_TOP, SLIDER_WIDTH, SLIDER_HEIGHT, "thumb",
        SLIDER_HORIZONTAL);
    DIALOG_AddScrollButton(parent, MUSIC_SLIDER, DECREASE_LEFT, MUSIC_TOP, "down_0", "down_1", SLIDER_DECREASE);
    DIALOG_AddScrollButton(parent, MUSIC_SLIDER, INCREASE_LEFT, MUSIC_TOP, "up_0", "up_1", SLIDER_INCREASE);
    SLIDER_SetRange(MUSIC_SLIDER, 0, SLIDER_MAX);
    SLIDER_SetStep(MUSIC_SLIDER, SLIDER_STEP);
    BUTTON_SetZ(z);
}

static void sounddlg_CreateSubtitles(Dialog *parent, char *languages)
{
    int fallback;
    int z;
    char *separator;

    countryCount = sounddlg_CountCountries();
    fallback = sounddlg_FindCountry(LANGUAGE_GetText("sounddlg:COUNTRYDEF"), 0);
    subtitleCountry = sounddlg_FindCountry(languages, fallback);
    country = fallback;
    separator = strchr(languages, LANGUAGE_SEPARATOR);
    if (separator)
        country = sounddlg_FindCountry(separator + 1, fallback);
    DIALOG_AddText(parent, &subtitleLabel, &subtitleRect, ITEM_Z, &smallFont, LANGUAGE_GetText("sounddlg:SUBTITLE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    DIALOG_AddLabel(parent, &countryLabel, COUNTRY_LEFT, COUNTRY_TOP, COUNTRY_WIDTH, COUNTRY_HEIGHT, ITEM_Z);
    z = BUTTON_SetZ(ITEM_Z);
    DIALOG_AddButton(parent, PREVIOUS_BUTTON, DECREASE_LEFT, COUNTRY_BUTTON_TOP, "down_0", "down_1", NULL, NULL, NULL,
        NULL, 0);
    DIALOG_AddButton(parent, NEXT_BUTTON, INCREASE_LEFT, COUNTRY_BUTTON_TOP, "up_0", "up_1", NULL, NULL, NULL, NULL, 0);
    DIALOG_AddButton(parent, TOGGLE_BUTTON, TOGGLE_LEFT, TOGGLE_TOP, "toggle_0", "toggle_1", NULL, NULL, NULL, NULL, 0);
    BUTTON_SetZ(z);
    sounddlg_UpdateToggle();
    sounddlg_ShowCountry(&countryLabel, subtitleCountry);
}

static int sounddlg_FindCountry(char *code, int fallback)
{
    int index = 0;
    int length = strlen(code);
    char *separator = strchr(code, LANGUAGE_SEPARATOR);

    if (separator)
        length = separator - code;
    if (length) {
        char *entry = LANGUAGE_GetText("sounddlg:COUNTRIES");

        while (*entry) {
            if (!_strnicmp(entry, code, length))
                return index;
            entry += strlen(entry) + 1;
            index++;
        }
    }
    return fallback;
}

static int sounddlg_CountCountries(void)
{
    int count = 0;
    char *entry = LANGUAGE_GetText("sounddlg:COUNTRIES");

    for (; *entry; count++)
        entry += strlen(entry) + 1;
    return count;
}

static void sounddlg_ShowCountry(Anim *label, int index)
{
    char *name = sounddlg_GetCountryName(sounddlg_GetCountry(index));

    LABEL_Print(label, &smallFont, name, ALIGN_CENTER | ALIGN_MIDDLE);
}

static char *sounddlg_GetCountryName(char *entry)
{
    char *separator = strchr(entry, COUNTRY_CODE_END);

    if (!separator)
        return LANGUAGE_GetText("sounddlg:COUNTRYUNKNOWN");
    return separator + 1;
}

static void sounddlg_UpdateToggle(void)
{
    char *text = subtitlesEnabled ? LANGUAGE_GetText("sounddlg:ON") : LANGUAGE_GetText("sounddlg:OFF");
    Font *font = BUTTON_SetFont(&smallFont);

    BUTTON_SetProperty(TOGGLE_BUTTON, BUTTON_TEXT, text);
    BUTTON_SetFont(font);
}

static void sounddlg_SetSliders(float *volumes)
{
    int sliders[SOUNDDLG_SAMPLE_COUNT] = {SOUND_SLIDER, SPEECH_SLIDER, MUSIC_SLIDER};
    Anim *labels[SOUNDDLG_SAMPLE_COUNT] = {&soundPercent, &speechPercent, &musicPercent};
    char text[8];
    int i;

    for (i = 0; i < SOUNDDLG_SAMPLE_COUNT; i++) {
        int percent = ROUNDF(volumes[i] * 100.0f);

        SLIDER_SetValue(sliders[i], percent);
        sprintf(text, "%d", percent);
        LABEL_Print(labels[i], &smallFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
    }
}

int SOUNDDLG_Show(int options, int *subtitles, char *languages)
{
    char *texts[MUSIC_CHANNEL_COUNT];
    float volumes[MUSIC_CHANNEL_COUNT];
    int i;

    texts[MUSIC_SOUND] = LANGUAGE_GetText("sounddlg:EFFECT");
    texts[MUSIC_SPEECH] = LANGUAGE_GetText("sounddlg:SPEECH");
    texts[MUSIC_BACKGROUND] = LANGUAGE_GetText("sounddlg:MUSIC");
    level = options & OPTION_LEVEL;
    for (i = 0; i < MUSIC_CHANNEL_COUNT; i++)
        volumes[i] = MUSIC_GetVolume(level, i);
    for (i = 0; i < SOUNDDLG_SAMPLE_COUNT; i++) {
        memset(&SOUNDDLG_samples[i], 0, sizeof(SOUNDDLG_samples[i]));
        SOUNDDLG_samples[i].animated = 1;
    }
    strcpy(SOUNDDLG_samples[MUSIC_SPEECH].name, "../../common/sound/speech");
    strcpy(SOUNDDLG_samples[MUSIC_SOUND].name, "../../common/sound/effect");
    sounddlg_Run(texts, volumes, subtitles, languages, options & OPTION_FLAGS, sounddlg_ChangeVolume);
    for (i = 0; i < SOUNDDLG_SAMPLE_COUNT; i++)
        if (SCENE_IsAdded(&SOUNDDLG_samples[i]))
            SCENE_RemoveAnim(&SOUNDDLG_samples[i]);
    if (result != SOUNDDLG_OK)
        sounddlg_RestoreVolumes(level, volumes);
    else
        sounddlg_Save(subtitles, languages);
    return result;
}

static void sounddlg_RestoreVolumes(int volumeLevel, float *volumes)
{
    int i;

    for (i = 0; i < MUSIC_CHANNEL_COUNT; i++)
        MUSIC_SetVolume(volumeLevel, i, volumes[i]);
}

static void sounddlg_ChangeVolume(int action, int channel, float volume)
{
    switch (action) {
    case SOUNDDLG_PLAY_SAMPLE:
        if (volume >= 0.0f)
            MUSIC_SetVolume(level, channel, volume);
        if (channel != MUSIC_BACKGROUND) {
            if (!SCENE_IsAdded(&SOUNDDLG_samples[channel]))
                SCENE_AddAnim(&SOUNDDLG_samples[channel], 0, 0, 0);
            if (!SCENE_IsPlaying(&SOUNDDLG_samples[channel])) {
                if (SOUNDDLG_samples[channel].player) {
                    switch (channel) {
                    case MUSIC_SPEECH:
                        PLAYER_SetVolume(SOUNDDLG_samples[MUSIC_SPEECH].player, MUSIC_GetSpeechVolume(), 0);
                    case MUSIC_SOUND:
                        PLAYER_SetVolume(SOUNDDLG_samples[channel].player, MUSIC_GetSoundVolume(), 0);
                        break;
                    }
                }
                SCENE_StartAnim(&SOUNDDLG_samples[channel]);
            }
        }
        break;
    case SOUNDDLG_STOP_SAMPLE:
        if (channel != MUSIC_BACKGROUND && SCENE_IsAdded(&SOUNDDLG_samples[channel]))
            SCENE_RemoveAnim(&SOUNDDLG_samples[channel]);
        break;
    }
}

static int sounddlg_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        sounddlg_Cancel();
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 1;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 1;
    case EVENT_DRAG:
        sounddlg_Drag(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        return 1;
    case EVENT_DROP:
        sounddlg_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        return 1;
    case EVENT_SLIDER_CHANGE:
        sounddlg_SliderChange(event->position, event->hotspot);
    case EVENT_RIGHT_MOUSE_DOWN:
    case EVENT_TOOLTIP:
        return 1;
    case EVENT_KEY_PRESS:
        sounddlg_KeyPress(event->position);
        return 1;
    case EVENT_MOUSE_DOWN:
        sounddlg_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    case EVENT_BUTTON_CLICK:
        sounddlg_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        return 1;
    }
    return 0;
}

static void sounddlg_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case OK_BUTTON:
        sounddlg_Answer(SOUNDDLG_OK);
        break;
    case CANCEL_BUTTON:
        sounddlg_Answer(SOUNDDLG_CANCEL);
        break;
    case TOGGLE_BUTTON:
        subtitlesEnabled = !subtitlesEnabled;
        sounddlg_UpdateToggle();
        break;
    case PREVIOUS_BUTTON:
        sounddlg_ChangeCountry(-1);
        break;
    case NEXT_BUTTON:
        sounddlg_ChangeCountry(1);
        break;
    default:
        SLIDER_ButtonClick(hotspot, x, y);
        break;
    }
}

static void sounddlg_ChangeCountry(int delta)
{
    subtitleCountry = INFO_Wrap(subtitleCountry, countryCount, delta);
    sounddlg_ShowCountry(&countryLabel, subtitleCountry);
}

static void sounddlg_Answer(int answer)
{
    sounddlg_Close(dialog);
    done = 1;
    result = answer;
}

static void sounddlg_Close(Dialog *parent)
{
    BUTTON_Destroy(OK_BUTTON);
    BUTTON_Destroy(CANCEL_BUTTON);
    SLIDER_Destroy(SOUND_SLIDER);
    SLIDER_Destroy(SPEECH_SLIDER);
    SLIDER_Destroy(MUSIC_SLIDER);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&soundLabel);
    LABEL_Destroy(&speechLabel);
    LABEL_Destroy(&musicLabel);
    LABEL_Destroy(&soundPercent);
    LABEL_Destroy(&speechPercent);
    LABEL_Destroy(&musicPercent);
    LABEL_Destroy(&subtitleLabel);
    LABEL_Destroy(&countryLabel);
    BUTTON_Destroy(PREVIOUS_BUTTON);
    BUTTON_Destroy(NEXT_BUTTON);
    BUTTON_Destroy(TOGGLE_BUTTON);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&largeFont);
    HANDLER_Remove(HANDLER_PRIORITY, sounddlg_HandleEvent);
    DIALOG_Close(parent);
}

static void sounddlg_MouseDown(int hotspot, int x, int y)
{
    SLIDER_Click(SOUND_SLIDER, x, y);
    SLIDER_Click(SPEECH_SLIDER, x, y);
    SLIDER_Click(MUSIC_SLIDER, x, y);
    BUTTON_MouseDown(hotspot, x, y);
}

static void sounddlg_KeyPress(int key)
{
    switch (key) {
    case KEY_ENTER:
        sounddlg_Answer(SOUNDDLG_OK);
        break;
    case KEY_ESCAPE:
        sounddlg_Answer(SOUNDDLG_CANCEL);
        break;
    }
}

static void sounddlg_SliderChange(int slider, int value)
{
    int channel;
    Anim *label;
    char text[8];

    switch (slider) {
    case SOUND_SLIDER:
        channel = MUSIC_SOUND;
        label = &soundPercent;
        break;
    case SPEECH_SLIDER:
        channel = MUSIC_SPEECH;
        label = &speechPercent;
        break;
    case MUSIC_SLIDER:
        channel = MUSIC_BACKGROUND;
        label = &musicPercent;
        break;
    default:
        return;
    }
    sprintf(text, "%d", value);
    LABEL_Print(label, &smallFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
    SOUNDDLG_callback(SOUNDDLG_PLAY_SAMPLE, channel, value * 0.01f);
}

static void sounddlg_Drag(int hotspot, int x, int y, intptr_t data, intptr_t slider)
{
    int channel = MUSIC_SOUND;

    switch (slider) {
    case SOUND_SLIDER:
        channel = MUSIC_SOUND;
        break;
    case SPEECH_SLIDER:
        channel = MUSIC_SPEECH;
        break;
    case MUSIC_SLIDER:
        channel = MUSIC_BACKGROUND;
        break;
    }
    SOUNDDLG_callback(SOUNDDLG_PLAY_SAMPLE, channel, SOUNDDLG_KEEP_VOLUME);
    SLIDER_Drag(hotspot, x, y, data, slider);
}

static void sounddlg_Drop(int hotspot, int x, int y, intptr_t data, intptr_t slider)
{
    int channel = MUSIC_SOUND;

    switch (slider) {
    case SOUND_SLIDER:
        channel = MUSIC_SOUND;
        break;
    case SPEECH_SLIDER:
        channel = MUSIC_SPEECH;
        break;
    case MUSIC_SLIDER:
        channel = MUSIC_BACKGROUND;
        break;
    }
    SOUNDDLG_callback(SOUNDDLG_STOP_SAMPLE, channel, SOUNDDLG_KEEP_VOLUME);
    SLIDER_Drop(hotspot, x, y, data, slider);
}

static void sounddlg_Cancel(void)
{
    sounddlg_Answer(SOUNDDLG_CANCEL);
}
