#include "menus/intro.h"

#include <time.h>

#include "dialogs/navigate.h"
#include "engine/animseq.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/oldscene.h"
#include "engine/profile.h"
#include "gui/subtitle.h"

#define MAX_BIRTHDAYS 100
#define MAX_GREETINGS (MAX_BIRTHDAYS + 1)
#define PROFESSOR 1

static void intro_BeginGreeting(intptr_t data);
static void intro_FindBirthdays(int month, int day);
static void intro_QueueGreeting(Anim *anim);
static void intro_GreetingFinished(Anim *anim);
static int intro_HandleEvent(Event *event);
static void intro_Begin(intptr_t data);
static void intro_RightMouseDown(int hotspot, int x, int y);
static void intro_AnimFinished(Anim *anim);
static void intro_KeyPress(int key);

static Anim greeting = {"greeting", 1, 1, 1};
static Anim birthday = {"birthday", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim national = {"national", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim harald = {"harald", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim easter = {"easter", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim independence = {"indep", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim saintHans = {"sainthans", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim sonja = {"sonja", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim olsok = {"olsok", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim halloween = {"haloween", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim santaLucia = {"santalucia", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim xmas = {"xmas", 1, 1, 1, 0, 0, 0, 0, 0, 1};
static Anim friday13 = {"friday_13", 1, 1, 1, 0, 0, 0, 0, 0, 1};

static OldScene greetingScene = {SCENE_OLD, "greeting", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, intro_BeginGreeting,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, intro_GreetingFinished};

static Anim title = {"title", 0, 1, 1, 0, 0, 105, 194};
static Anim narrator1 = {"S00AN-NAR-001", 1};
static Anim narrator2 = {"S00AN-NAR-002", 1};
static Anim story1 = {"S00AN-SS-001a", 1, 1, 1, 0, 0, 217, 164, 0, 1};
static Anim story2 = {"S00AN-SS-001b", 1, 1, 1, 0, 0, 174, 92, 0, 1};
static Anim story3 = {"S00AN-SS-001c", 1, 1, 1, 0, 0, 86, 183};
static Anim still1 = {"S00AN-RAN-B01", 1, 1, 1, 0, 0, 202, 104};
static Anim bored1 = {"S00AN-RAN-001", 1, 1, 1, 0, 0, 202, 100};
static Anim bored2 = {"S00AN-RAN-002", 1, 1, 1, 0, 0, 202, 100};
static Anim bored3 = {"S00AN-RAN-003", 1, 1, 1, 0, 0, 202, 100};
static Anim bored4 = {"S00AN-RAN-004", 1, 1, 1, 0, 0, 202, 104};
static Anim *story[] = {&story1, &story2, &story3, NULL};
static Anim *still[] = {&still1, NULL};
static Anim *bored[] = {&bored1, &bored2, &bored3, &bored4, NULL};

Scene INTRO_scene = {
    SCENE_STORY, "intro", "menu", "intro:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, intro_HandleEvent, 0};

static int nextBirthday;
static int nextGreeting;
static int birthdayCount;
static Anim *greetings[MAX_GREETINGS];
static Profile profiles[MAX_BIRTHDAYS];
static char *birthdayNames[MAX_BIRTHDAYS];
static int greetingCount;

static void intro_BeginGreeting(intptr_t data)
{
    struct tm date;
    int month;
    int day;
    int weekday;
    int i;

    EVENT_GetDate(NULL, &date);
    month = date.tm_mon + 1;
    day = date.tm_mday;
    weekday = date.tm_wday;
    intro_FindBirthdays(month, day);
    for (i = 0; i < birthdayCount; i++)
        intro_QueueGreeting(&birthday);
    if (month == 5 && day >= 11 && day <= 17)
        intro_QueueGreeting(&national);
    else if (month == 2 && day >= 15 && day <= 21)
        intro_QueueGreeting(&harald);
    else if (month == 4 && day >= 6 && day <= 12)
        intro_QueueGreeting(&easter);
    else if (month == 6 && day >= 1 && day <= 7)
        intro_QueueGreeting(&independence);
    else if (month == 6 && day >= 17 && day <= 23)
        intro_QueueGreeting(&saintHans);
    else if ((month == 6 && day >= 29) || (month == 7 && day <= 4))
        intro_QueueGreeting(&sonja);
    else if (month == 7 && day >= 23 && day <= 29)
        intro_QueueGreeting(&olsok);
    else if (month == 10 && day == 31)
        intro_QueueGreeting(&halloween);
    else if (month == 12 && day == 13)
        intro_QueueGreeting(&santaLucia);
    else if (month == 12 || (month == 1 && day <= 6))
        intro_QueueGreeting(&xmas);
    else if (day == 13 && weekday == 5)
        intro_QueueGreeting(&friday13);
    else
        intro_QueueGreeting(&greeting);
    if (greetingCount > 0)
        SCENE_PlayAnim(greetings[nextGreeting++]);
}

static void intro_FindBirthdays(int month, int day)
{
    int count;
    int i;

    birthdayCount = 0;
    count = PROFILE_Find(NULL, profiles, MAX_BIRTHDAYS);
    count = MIN(count, MAX_BIRTHDAYS);
    for (i = 0; i < count; i++) {
        if (profiles[i].month == month && profiles[i].day == day)
            birthdayNames[birthdayCount++] = profiles[i].name;
    }
    nextBirthday = 0;
}

static void intro_QueueGreeting(Anim *anim)
{
    greetings[greetingCount++] = anim;
}

static void intro_GreetingFinished(Anim *anim)
{
    if (nextGreeting >= greetingCount)
        GAME_SetScene("intro", 0);
    else
        SCENE_PlayAnim(greetings[nextGreeting++]);
}

static int intro_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        intro_Begin(event->data);
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        intro_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        intro_KeyPress(event->position);
        return event->position == ' ';
    case EVENT_ANIM_FINISHED:
        intro_AnimFinished((Anim *)event->data);
        break;
    }
    return 0;
}

static void intro_Begin(intptr_t data)
{
    MUSIC_Stop();
    MUSIC_StartAmbient();
    SCENE_AddAnim(&title, -1, -1, 0);
    SUBTITLE_Load();
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(PROFESSOR, 0);
    ANIMSEQ_SetSequence(PROFESSOR, still, ANIMSEQ_STILL);
    ANIMSEQ_SetSequence(PROFESSOR, bored, ANIMSEQ_BORED);
    ANIMSEQ_Play(story);
}

static void intro_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("yard", NULL, 0);
}

static void intro_AnimFinished(Anim *anim)
{
    if (anim == &narrator1 || anim == &narrator2) {
        SCENE_RemoveAnim(anim);
    } else if (anim == &story1) {
        SCENE_PlayAnim(&narrator1);
    } else if (anim == &story2) {
        SCENE_RemoveAnim(&title);
        MUSIC_Play("track1", 0);
        SCENE_PlayAnim(&narrator2);
    } else if (anim == &story3) {
        GAME_SetScene("yard", 0);
    }
}

static void intro_KeyPress(int key)
{
    if (key == ' ')
        GAME_SetScene("yard", 0);
}
