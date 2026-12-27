#include "menus/outro.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/navigate.h"
#include "engine/animseq.h"
#include "engine/bitfont.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "gui/label.h"
#include "gui/subtitle.h"
#include "menus/credits.h"

#define MAX_LINES 48
#define LINE_LENGTH 64
#define LINE_TIME 750
#define LINE_Z 15
#define SECONDS_PER_MS 0.001f
#define SCROLL_SPEED 0.04f
#define FONT_COUNT 2
#define KEY_SIZE 64
#define PICK_ATTEMPTS 100
#define FIREWORK_DELAY 3000
#define FIREWORK_INTERVAL 6000
#define CREDITS_DELAY 62000
#define PROFESSOR 1
#define GLASSES_HOTSPOT 10
#define GLASSES_SCENE 14
#define OUTRO_AWARD 0

enum {
    TIMER_FIREWORK,
    TIMER_CREDIT
};

static int outro_HandleEvent(Event *event);
static void outro_Begin(intptr_t data);
static void outro_AnimFinished(Anim *anim);
static int outro_IsFirework(Anim *anim);
static void outro_Timer(int time, intptr_t timer);
static int outro_ShowText(char *text, Font *font, int time);
static void outro_ShowLine(char *line, Font *font, int time);
static int outro_FindFreeLabel(void);
static void outro_GiveAward(void);
static void outro_ShowFirework(void);
static Anim *outro_FindIdleFirework(void);
static Anim *outro_PickFirework(void);
static void outro_Tick(void);
static void outro_ScrollText(void);
static void outro_MouseDown(int hotspot, int x, int y);
static void outro_RightMouseDown(int hotspot, int x, int y);
static void outro_KeyPress(int key);

static Anim glasses = {"3dglasses", 0, 1, 1, 0, 10, 632, 490};
static Anim speech = {"S14AN-SS-001", 1, 1, 1, 0, 0, 281, 164, 0, 1, 10};
static Anim idle = {"S14AN-SS-002", 1, 1, 1, 0, 0, 297, 175, 0, 0, 10};
static Anim *idleSequence[] = {&idle, NULL};
static Anim firework3 = {"firework3", 1, 1, 1, 0, 0, 3, 55};
static Anim firework4 = {"firework4", 1, 1, 1, 0, 0, 343, 70};
static Anim firework9 = {"firework9", 1, 1, 1, 0, 0, 210, -1};
static Anim firework10 = {"firework10", 1, 1, 1, 0, 0, 189, -2};
static Anim firework11 = {"firework11", 1, 1, 1, 0, 0, 189, -2};
static Anim *fireworks[] = {&firework3, &firework4, &firework9, &firework10, &firework11};

Scene OUTRO_scene = {SCENE_STORY, "outro", "menu", "outro:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    outro_HandleEvent, SCENE_HIDES_CURSOR};

static const Rect textRect = {70, -128, SCENE_WIDTH, SCENE_HEIGHT};
static int textCount;
static int lineTimes[MAX_LINES];
static Anim lines[MAX_LINES];
static Font fonts[FONT_COUNT];
static Ini *credits;

static int outro_HandleEvent(Event *event)
{
    int i;

    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        outro_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        for (i = 0; i < LENGTH(lines); i++)
            LABEL_Destroy(&lines[i]);
        for (i = 0; i < LENGTH(fonts); i++)
            BITFONT_Unload(&fonts[i]);
        INI_Free(credits);
        credits = NULL;
        break;
    case EVENT_MOUSE_DOWN:
        outro_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        outro_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        outro_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        outro_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        outro_Tick();
        break;
    case EVENT_KEY_PRESS:
        outro_KeyPress(event->position);
        break;
    }
    return 0;
}

static void outro_Begin(intptr_t data)
{
    credits = CREDITS_Load();
    textCount = 0;
    BITFONT_Load(&fonts[0], "White Amerigo BT_10_");
    BITFONT_Load(&fonts[1], "White Amerigo BT_14_");
    EVENT_AddTimer(EVENT_GetTime() + FIREWORK_DELAY, FIREWORK_INTERVAL, TIMER_FIREWORK);
    EVENT_AddTimer(EVENT_GetTime() + CREDITS_DELAY, 0, TIMER_CREDIT);
    SUBTITLE_Load();
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(PROFESSOR, 0);
    ANIMSEQ_SetSequence(PROFESSOR, idleSequence, ANIMSEQ_STILL);
    ANIMSEQ_PlayAnim(&speech);
    MUSIC_Play("track15", 0);
    if (!AWARDDLG_IsSceneUnlocked(GLASSES_SCENE))
        SCENE_AddAnim(&glasses, -1, -1, 0);
}

static void outro_AnimFinished(Anim *anim)
{
    if (outro_IsFirework(anim))
        SCENE_RemoveAnim(anim);
}

static int outro_IsFirework(Anim *anim)
{
    int i;

    for (i = 0; i < (int)LENGTH(fireworks); i++) {
        if (anim == fireworks[i])
            return 1;
    }
    return 0;
}

static void outro_Timer(int time, intptr_t timer)
{
    switch (timer) {
    case TIMER_FIREWORK:
        outro_ShowFirework();
        break;
    case TIMER_CREDIT: {
        char key[KEY_SIZE];
        int i = textCount++;
        char *text;

        sprintf(key, "text%d", i);
        text = INI_GetString(credits, "credits", key, NULL);
        if (text) {
            Font *font;
            int size;
            int pause;

            sprintf(key, "font%d", i);
            size = INI_GetInt(credits, "credits", key, 1);
            font = &fonts[CLAMP(size, 0, FONT_COUNT - 1)];
            sprintf(key, "image%d", i);
            if (INI_GetString(credits, "credits", key, NULL))
                outro_GiveAward();
            sprintf(key, "pause%d", i);
            pause = INI_GetInt(credits, "credits", key, 0) * LINE_TIME;
            pause += outro_ShowText(text, font, time);
            EVENT_AddTimer(time + pause, 0, TIMER_CREDIT);
        }
        break;
    }
    }
}

static int outro_ShowText(char *text, Font *font, int time)
{
    char line[LINE_LENGTH];
    int count = 0;
    char *newline;

    if (!*text)
        return LINE_TIME;
    do {
        int length = strlen(text);

        newline = strchr(text, '\n');
        if (newline)
            length = newline - text;
        length = CLAMP(length, 0, LINE_LENGTH - 1);
        strncpy(line, text, length);
        line[length] = 0;
        outro_ShowLine(line, font, time);
        count++;
        time += LINE_TIME;
        if (newline)
            text = newline + 1;
    } while (newline);
    return count * LINE_TIME;
}

static void outro_ShowLine(char *line, Font *font, int time)
{
    int i = outro_FindFreeLabel();

    if (i >= 0) {
        Anim *label = &lines[i];

        LABEL_CreateText(label, (Rect *)&textRect, LINE_Z, font, line, ALIGN_BOTTOM);
        label->defaultX = label->x;
        lineTimes[i] = time;
    }
}

static int outro_FindFreeLabel(void)
{
    int i;

    for (i = 0; i < MAX_LINES; i++) {
        if (!SCENE_IsAdded(&lines[i]))
            return i;
    }
    return -1;
}

static void outro_GiveAward(void)
{
    int given = 0;

    PROFILE_GetSectionData(OUTRO_AWARD, &given, sizeof(given));
    if (!given) {
        given = 1;
        PROFILE_SetSectionData(OUTRO_AWARD, &given, sizeof(given));
        AWARDDLG_Show(AWARDDLG_NO_MEDAL, LANGUAGE_GetText("outro:AWARD_TITLE"), LANGUAGE_GetText("outro:AWARD_DESC"), 1,
            0);
    }
}

static void outro_ShowFirework(void)
{
    Anim *anim = outro_PickFirework();

    if (!anim)
        anim = outro_FindIdleFirework();
    if (anim)
        SCENE_PlayAnim(anim);
}

static Anim *outro_FindIdleFirework(void)
{
    int i;

    for (i = 0; i < (int)LENGTH(fireworks); i++) {
        Anim *anim = fireworks[i];

        if (!SCENE_IsPlaying(anim))
            return anim;
    }
    return NULL;
}

static Anim *outro_PickFirework(void)
{
    int attempts;

    for (attempts = 0; attempts < PICK_ATTEMPTS; attempts++) {
        Anim *anim = fireworks[EVENT_Random(LENGTH(fireworks))];

        if (!SCENE_IsPlaying(anim))
            return anim;
    }
    return NULL;
}

static void outro_Tick(void)
{
    outro_ScrollText();
}

static void outro_ScrollText(void)
{
    int height = textRect.bottom - textRect.top;
    int now = EVENT_GetTime();
    int i;

    for (i = 0; i < MAX_LINES; i++) {
        Anim *label = &lines[i];
        float seconds = (now - lineTimes[i]) * SECONDS_PER_MS;

        if (SCENE_IsAdded(label)) {
            int y = textRect.bottom - ROUNDF(height * (seconds * SCROLL_SPEED));

            if (y < textRect.top)
                LABEL_Destroy(label);
            else
                SCENE_MoveAnim(label, label->defaultX, y);
        }
    }
}

static void outro_MouseDown(int hotspot, int x, int y)
{
    if (hotspot == GLASSES_HOTSPOT) {
        AWARDDLG_ShowScene(GLASSES_SCENE);
        SCENE_RemoveAnim(&glasses);
    }
}

static void outro_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show(NULL, "goodbye", 0);
}

static void outro_KeyPress(int key)
{
    if (key == ' ')
        GAME_GoBack();
}
