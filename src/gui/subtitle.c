#include "gui/subtitle.h"

#include <stdio.h>
#include <string.h>

#include "engine/bitfont.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/scene.h"
#include "engine/windraw.h"
#include "gui/label.h"

#define HANDLER_PRIORITY -10
#define SUBTITLE_COUNT 32
#define SUBTITLE_FONT_SIZE 16
#define SUBTITLE_TEXT_SIZE 256
#define KEY_SIZE 16
#define SUBTITLE_Z 800
#define MARGIN 10
#define SECONDS_PER_LETTER 0.11f
#define MIN_SECONDS 2.0f
#define MAX_SECONDS 10.0f
#define MS_PER_SECOND 1000.0f

typedef struct {
    int used;
    int startTime;
    int offset;
    int length;
    char font[SUBTITLE_FONT_SIZE];
    char text[SUBTITLE_TEXT_SIZE];
    Anim label;
} Subtitle;

static char language[LANGUAGE_CODE_SIZE];
static Subtitle subtitles[SUBTITLE_COUNT];
static Ini *ini;
static int enabled;

static const Rect textArea = {100, 400, 700, 570};

static void subtitle_Reset(void);
static int subtitle_HandleEvent(Event *event);
static void subtitle_Add(Anim *anim);
static int subtitle_FindFree(void);
static void subtitle_Remove(Subtitle *subtitle);
static int subtitle_FindOldest(void);
static void subtitle_Update(void);
static void subtitle_Show(Subtitle *subtitle);
static void subtitle_HideShown(void);
static void subtitle_Shade(Surface *surface);
static void subtitle_KeyPress(int key);
static void subtitle_RemoveAll(void);
static void subtitle_End(void);

void SUBTITLE_Load(void)
{
    char name[256];

    if (GAME_isOriginal)
        return;
    if (ini)
        INI_Free(ini);
    sprintf(name, "subtitle\\%s.ini", language);
    ini = INI_Load(SCENE_GetPath(name));
    if (ini) {
        subtitle_Reset();
        HANDLER_Add(HANDLER_PRIORITY, subtitle_HandleEvent);
    }
}

static void subtitle_Reset(void)
{
    int i;

    for (i = 0; i < SUBTITLE_COUNT; i++)
        subtitles[i].used = 0;
}

void SUBTITLE_SetLanguage(char *code)
{
    strncpy(language, code, sizeof(language));
    language[sizeof(language) - 1] = '\0';
}

void SUBTITLE_GetLanguage(char *code)
{
    strcpy(code, language);
}

int SUBTITLE_IsEnabled(void)
{
    return enabled;
}

int SUBTITLE_SetEnabled(int enable)
{
    int previous = enabled;

    enabled = enable;
    return previous;
}

static int subtitle_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_ANIM_STARTED:
        subtitle_Add((Anim *)event->data);
        break;
    case EVENT_TICK:
        subtitle_Update();
        break;
    case EVENT_KEY_PRESS:
        subtitle_KeyPress(event->position);
        break;
    case EVENT_END_SCENE:
        subtitle_End();
        break;
    }
    return 0;
}

static void subtitle_Add(Anim *anim)
{
    char key[KEY_SIZE];
    Subtitle *subtitle;
    float seconds;
    int time;
    int i;

    if (!enabled || !ini || INI_SetSection(ini, anim->name) < 0)
        return;
    time = EVENT_GetTime();
    for (i = 0;; i++) {
        subtitle = &subtitles[subtitle_FindFree()];
        sprintf(key, "text%d", i);
        if (INI_CopyString(ini, ini->section, key, subtitle->text, "") < 0)
            break;
        subtitle->used = 1;
        subtitle->startTime = time;
        sprintf(key, "font%d", i);
        INI_CopyString(ini, ini->section, key, subtitle->font, "narrator");
        sprintf(key, "offset%d", i);
        subtitle->offset = (int)(INI_GetFloat(ini, ini->section, key, 0.0f) * MS_PER_SECOND);
        sprintf(key, "length%d", i);
        seconds = strlen(subtitle->text) * SECONDS_PER_LETTER;
        seconds = CLAMP(seconds, MIN_SECONDS, MAX_SECONDS);
        subtitle->length = (int)(INI_GetFloat(ini, ini->section, key, seconds) * MS_PER_SECOND);
    }
}

static int subtitle_FindFree(void)
{
    int i;

    for (i = 0; i < SUBTITLE_COUNT; i++) {
        if (!subtitles[i].used)
            return i;
    }
    i = subtitle_FindOldest();
    subtitle_Remove(&subtitles[i]);
    return i;
}

static void subtitle_Remove(Subtitle *subtitle)
{
    LABEL_Destroy(&subtitle->label);
    subtitle->used = 0;
}

static int subtitle_FindOldest(void)
{
    int oldest = -1;
    int i;

    for (i = 0; i < SUBTITLE_COUNT; i++) {
        Subtitle *subtitle = &subtitles[i];
        Subtitle *best = &subtitles[oldest];

        if (subtitle->used && (oldest < 0 || (subtitle->startTime < subtitle->offset) < best->startTime + best->offset))
            oldest = i;
    }
    return oldest;
}

static void subtitle_Update(void)
{
    int time = EVENT_GetTime();
    int i;

    for (i = 0; i < SUBTITLE_COUNT; i++) {
        Subtitle *subtitle = &subtitles[i];

        if (subtitle->used && time >= subtitle->startTime + subtitle->offset) {
            int end = subtitle->startTime + subtitle->offset + subtitle->length;

            if (!SCENE_IsAdded(&subtitle->label))
                subtitle_Show(subtitle);
            else if (end < time)
                subtitle_Remove(subtitle);
        }
    }
}

static void subtitle_Show(Subtitle *subtitle)
{
    Font font;
    Rect rect;
    int width;
    int height;

    BITFONT_Load(&font, subtitle->font);
    width = textArea.right - textArea.left - 2 * MARGIN;
    height = DRAW_GetTextHeight(&font, subtitle->text, width);
    subtitle_HideShown();
    RECT_Set(&rect, textArea.left, textArea.bottom - height, textArea.right, textArea.bottom);
    LABEL_CreateInRect(&subtitle->label, &rect, SUBTITLE_Z);
    subtitle_Shade(subtitle->label.surface);
    RECT_Make(&rect, MARGIN, 0, width, height);
    DRAW_PrintWrappedAligned(subtitle->label.surface, &rect, &font, 0, subtitle->text, ALIGN_CENTER);
    DRAW_DestroyFont(&font);
}

static void subtitle_HideShown(void)
{
    int i;

    for (i = 0; i < SUBTITLE_COUNT; i++) {
        Subtitle *subtitle = &subtitles[i];

        if (SCENE_IsAdded(&subtitle->label))
            subtitle_Remove(subtitle);
    }
}

static void subtitle_Shade(Surface *surface)
{
    SurfaceDesc desc;
    char *row;
    int x;
    int y;

    DRAW_LockSurface(surface, &desc);
    row = desc.pixels;
    for (y = 0; y < desc.height; y++) {
        for (x = 0; x < desc.width; x++) {
            if ((x ^ y) & 1)
                ((short *)row)[x] = 0;
        }
        row += desc.pitch;
    }
    WINDRAW_UnlockSurface(surface);
}

static void subtitle_KeyPress(int key)
{
    if (key == ' ')
        subtitle_RemoveAll();
}

static void subtitle_RemoveAll(void)
{
    int i;

    for (i = 0; i < SUBTITLE_COUNT; i++)
        subtitle_Remove(&subtitles[i]);
}

static void subtitle_End(void)
{
    if (ini) {
        INI_Free(ini);
        ini = NULL;
    }
    subtitle_RemoveAll();
    HANDLER_Remove(HANDLER_PRIORITY, subtitle_HandleEvent);
}

void SUBTITLE_Init(void)
{
}

void SUBTITLE_EndScene(void)
{
}
