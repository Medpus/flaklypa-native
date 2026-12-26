#include "menus/birthday.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/navigate.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "engine/rect.h"
#include "gui/label.h"

#define TEXT_SIZE 1024
#define MESSAGE_SIZE 256
#define TEXT_Z 50
#define FIREWORK_DELAY 3000
#define FIREWORK_INTERVAL 8000
#define STAR_INTERVAL 2000
#define STAR_Z (-100)
#define PICK_ATTEMPTS 100
#define PICK_RANGE 7
#define BIRTHDAY_DATA 0

enum {
    TIMER_FIREWORK,
    TIMER_STAR
};

typedef union {
    time_t time;
    int stored;
} Stamp;

static int birthday_IsLeapYear(struct tm *date);
static int birthday_HandleEvent(Event *event);
static void birthday_Begin(intptr_t data);
static void birthday_ShowGreeting(void);
static void birthday_BuildGreeting(char *text);
static void birthday_End(void);
static void birthday_GiveAwards(void);
static void birthday_RightMouseDown(int hotspot, int x, int y);
static void birthday_KeyPress(int key);
static void birthday_AnimFinished(Anim *anim);
static void birthday_Timer(int position, intptr_t timer);
static void birthday_ShowFirework(void);
static int birthday_PickAnim(Anim **anims, int count);
static int birthday_FindIdle(Anim **anims, int count);
static void birthday_ShowStar(void);

static Anim star2 = {"star2", 1, 1, 1, 0, 0, 723, 218};
static Anim star3 = {"star3", 1, 1, 1, 0, 0, 704, 198};
static Anim star4 = {"star4", 1, 1, 1, 0, 0, 605, 370};
static Anim star6 = {"star6", 1, 1, 1, 0, 0, 529, 166};
static Anim star7 = {"star7", 1, 1, 1, 0, 0, 440, 50};
static Anim star8 = {"star8", 1, 1, 1, 0, 0, 296, 81};
static Anim star9 = {"star9", 1, 1, 1, 0, 0, 204, 292};
static Anim star10 = {"star10", 1, 1, 1, 0, 0, 165, 105};
static Anim star11 = {"star11", 1, 1, 1, 0, 0, 97, 127};
static Anim *stars[] = {&star2, &star3, &star4, &star6, &star7, &star8, &star9, &star10, &star11};

static Anim firework1 = {"firework1", 1, 1, 1, 0, 0, 0, -2};
static Anim firework2 = {"firework2", 1, 1, 1, 0, 0, 460, 47};
static Anim firework3 = {"firework3", 1, 1, 1, 0, 0, 479, 20};
static Anim firework4 = {"firework4", 1, 1, 1, 0, 0, 394, 51};
static Anim firework5 = {"firework5", 1, 1, 1, 0, 0, 421, 59};
static Anim firework6 = {"firework6", 1, 1, 1, 0, 0, 0, -2};
static Anim firework7 = {"firework7", 1, 1, 1, 0, 0, 0, -2};
static Anim *fireworks[] = {&firework1, &firework2, &firework3, &firework4, &firework5, &firework6, &firework7};

Scene BIRTHDAY_scene = {SCENE_MENU, "birthday", "menu", "birthday:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    birthday_HandleEvent, SCENE_HIDES_CURSOR};

static int fireworkCount;
static Profile birthdays[PROFILE_MAX_PROFILES];
static Font textFont;
static Anim textLabel;
static char currentName[PROFILE_NAME_SIZE];
static int birthdayCount;

int BIRTHDAY_IsBirthday(int month, int day, struct tm *date)
{
    struct tm today;

    if (!date) {
        EVENT_GetDate(NULL, &today);
        date = &today;
    }
    if (month == 1 && day == 29 && !birthday_IsLeapYear(date))
        day = 28;
    if (date->tm_mon == month && date->tm_mday == day)
        return 1;
    return 0;
}

static int birthday_IsLeapYear(struct tm *date)
{
    int year = date->tm_year + 1900;

    if (year % 4)
        return 0;
    if (year % 100 == 0 && year % 400)
        return 0;
    return 1;
}

static int birthday_FindBirthdays(Profile *found, int max)
{
    struct tm today;
    Profile profiles[PROFILE_MAX_PROFILES];
    int count;
    int birthdayTotal = 0;
    int i;

    EVENT_GetDate(NULL, &today);
    count = PROFILE_Find(NULL, profiles, PROFILE_MAX_PROFILES);
    for (i = 0; i < count; i++) {
        if (BIRTHDAY_IsBirthday(profiles[i].month, profiles[i].day, &today)) {
            if (found && count < max)
                found[birthdayTotal] = profiles[i];
            birthdayTotal++;
        }
    }
    return birthdayTotal;
}

static int birthday_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        birthday_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        birthday_End();
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        birthday_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        birthday_KeyPress(event->position);
        break;
    case EVENT_ANIM_FINISHED:
        birthday_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        birthday_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void birthday_Begin(intptr_t data)
{
    fireworkCount = 0;
    EVENT_AddTimer(EVENT_GetTime() + FIREWORK_DELAY, FIREWORK_INTERVAL, TIMER_FIREWORK);
    EVENT_AddTimer(EVENT_GetTime(), STAR_INTERVAL, TIMER_STAR);
    BITFONT_Load(&textFont, "Amerigo BT_18_");
    birthdayCount = birthday_FindBirthdays(birthdays, PROFILE_MAX_PROFILES);
    if (birthdayCount <= 0) {
        GAME_GoBack();
        return;
    }
    MUSIC_Play("track14", 1);
    birthday_ShowGreeting();
}

static void birthday_ShowGreeting(void)
{
    char text[TEXT_SIZE] = {0};
    Rect rect = {200, 350, 600, 550};
    Point size;
    Point extent;
    Point position;
    int start = 0;
    int length;
    int next;

    birthday_BuildGreeting(text);
    RECT_GetSize(&rect, &size.x, &size.y);
    size.y = DRAW_GetTextHeight(&textFont, text, size.x);
    rect.top = rect.bottom - size.y;
    LABEL_CreateInRect(&textLabel, &rect, TEXT_Z);
    RECT_MoveTo(&rect, 0, 0, &rect);
    while (DRAW_GetTextLine(&textFont, text, size.x, start, &length, &next)) {
        char *line = text + start;

        DRAW_GetTextExtent(&textFont, line, length, &extent.x, &extent.y);
        RECT_Align(&position.x, &position.y, extent.x, extent.y, &rect, ALIGN_CENTER);
        if (!DRAW_PrintText(textLabel.surface, position.x, position.y, &textFont, 0, line, length))
            break;
        start = next;
        rect.top += textFont.largestSize.y + textFont.spacing.y;
    }
}

static void birthday_BuildGreeting(char *text)
{
    int i;
    char *last;

    if (birthdayCount > 0) {
        sprintf(text, "%s %s", LANGUAGE_GetText("birthday:HI"), birthdays[0].name);
        if (birthdayCount > 1) {
            for (i = 1; i < birthdayCount - 1; i++) {
                strcat(text, LANGUAGE_GetText("birthday:COMMA"));
                strcat(text, birthdays[i].name);
            }
            last = birthdays[birthdayCount - 1].name;
            strcat(text, LANGUAGE_GetText("birthday:AND"));
            strcat(text, last);
        }
        strcat(text, LANGUAGE_GetText("birthday:EXCLAMATION"));
        strcat(text, "\n");
        strcat(text, LANGUAGE_GetText("birthday:HAPPYBIRTHDAY"));
    }
}

static void birthday_End(void)
{
    birthday_GiveAwards();
    LABEL_Destroy(&textLabel);
    DRAW_DestroyFont(&textFont);
}

static void birthday_GiveAwards(void)
{
    Stamp now;
    struct tm today;
    int i;

    strcpy(currentName, PROFILE_GetName());
    now.time = time(NULL);
    today = *localtime(&now.time);
    for (i = 0; i < birthdayCount; i++) {
        Stamp last;
        struct tm then;

        PROFILE_Load(birthdays[i].name);
        last.time = 0;
        PROFILE_GetData("birthday", BIRTHDAY_DATA, &last.stored, sizeof(last.stored));
        PROFILE_SetData("birthday", BIRTHDAY_DATA, &now.stored, sizeof(now.stored));
        then = *localtime(&last.time);
        if (today.tm_mday != then.tm_mday || today.tm_year > then.tm_year) {
            char message[MESSAGE_SIZE];

            sprintf(message, LANGUAGE_GetText("birthday:AWARD_DESC"), birthdays[i].name);
            AWARDDLG_Show(AWARDDLG_NO_MEDAL, LANGUAGE_GetText("birthday:AWARD_TITLE"), message, 1, 0);
        }
    }
    PROFILE_Load(currentName);
}

static void birthday_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show(NULL, NULL, 0);
}

static void birthday_KeyPress(int key)
{
    if (key == ' ')
        GAME_GoBack();
}

static void birthday_AnimFinished(Anim *anim)
{
    SCENE_RemoveAnim(anim);
}

static void birthday_Timer(int position, intptr_t timer)
{
    switch (timer) {
    case TIMER_FIREWORK:
        birthday_ShowFirework();
        break;
    case TIMER_STAR:
        birthday_ShowStar();
        break;
    }
}

static void birthday_ShowFirework(void)
{
    int i = birthday_PickAnim(fireworks, LENGTH(fireworks));

    if (i < 0)
        i = birthday_FindIdle(fireworks, LENGTH(fireworks));
    if (i >= 0) {
        Anim *anim = fireworks[i];

        SCENE_AddAnim(anim, -1, -1, i);
        SCENE_StartAnim(anim);
        fireworkCount++;
    }
}

static int birthday_PickAnim(Anim **anims, int count)
{
    int attempts;

    for (attempts = 0; attempts < PICK_ATTEMPTS; attempts++) {
        int i = EVENT_Random(PICK_RANGE);
        Anim *anim = anims[i];

        if (!SCENE_IsPlaying(anim))
            return i;
    }
    return -1;
}

static int birthday_FindIdle(Anim **anims, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (!SCENE_IsPlaying(anims[i]))
            return i;
    }
    return -1;
}

static void birthday_ShowStar(void)
{
    int i = birthday_PickAnim(stars, LENGTH(stars));

    if (i < 0)
        i = birthday_FindIdle(stars, LENGTH(stars));
    if (i >= 0) {
        Anim *anim = stars[i];

        SCENE_AddAnim(anim, -1, -1, STAR_Z + i);
        SCENE_StartAnim(anim);
    }
}
