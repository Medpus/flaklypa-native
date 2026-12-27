#include "games/lettersort.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/array.h"
#include "engine/bag.h"
#include "engine/bitfont.h"
#include "engine/config.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/rect.h"
#include "engine/utils.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define BUTTON_EXIT 2
#define BUTTON_HELP 3
#define TIMER_INTERVAL 250
#define COUNTRY_COUNT 12
#define RESOURCE_KEY_SIZE 32
#define BAG_COUNT 10
#define BAG_CAPACITY 4
#define BAG_WIDTH 84
#define BAG_HEIGHT 62
#define BAG_Y 126
#define FLAG_Y 47
#define LETTER_COUNT 30
#define LETTER_WIDTH 161
#define LETTER_HEIGHT 104
#define LETTER_PICTURES 12
#define LETTER_HOTSPOT 100
#define LETTER_HELD_Z 61
#define LETTER_Z_COUNT 60
#define LETTERS_PER_DROP 10
#define BAG_LETTERS_LIMIT 4
#define COUNTRY_LETTERS_LIMIT 11
#define COUNTRY_LETTERS_MINIMUM 2
#define LETTERS_FOR_MATCHING_BAGS 22
#define PICK_ATTEMPTS 100
#define GOLD_LETTER_FIRST 100
#define GOLD_LETTER_INTERVAL 120
#define GOLD_BAG_INTERVAL 20
#define MOUSE_AREA 32
#define TABLE_BOTTOM 188
#define CARRY_OFFSET 80
#define CLAW_COUNT 9
#define CLAW_Y 48
#define QUEUE_SIZE 32
#define LEVELS_PER_PLAYER_LEVEL 3
#define SORT_SCORE 10
#define DELIVERY_SCORE 100
#define BELL_RINGS 2
#define SOLAN_Z (-44)
#define SOLAN_BREAK_Z (-46)
#define SOLAN_BREAK_INTERVAL 120
#define PUSHER_Y 115
#define PUSHER_WIDTH 164
#define PUSHER_HEIGHT 73
#define PUSHER_HIDDEN 248
#define PUSHER_PUSHED 50
#define PUSHER_BACK 1000
#define EDGE_X 614

#define BAG_IS_ACTIVE(i) ((i) >= 0 && (i) < BAG_COUNT && bags[i].active)
#define LETTER_IS_ACTIVE(i) ((i) >= 0 && (i) < LETTER_COUNT && letters[i].active)
#define CLAW_IS_ACTIVE(i) ((i) >= 0 && (i) < CLAW_COUNT && claws[i].active)

enum {
    CLAW_GRAB,
    CLAW_RETRY,
    CLAW_LIFT
};

enum {
    BAG_BROWN,
    BAG_GOLD
};

typedef struct {
    int target;
    int bagInterval;
    int letterInterval;
    int countries;
} Level;

typedef struct {
    int active;
    int x;
    int y;
    int country;
    int count;
    int type;
    Anim anim;
    Anim flag;
} MailBag;

typedef struct {
    int active;
    int x;
    int y;
    int country;
    int picture;
    int gold;
    Anim anim;
} Letter;

typedef struct {
    int active;
    int x;
    int y;
    int bag;
    int state;
    int type;
    Anim anim;
} Claw;

typedef struct {
    int playing;
    int score;
    int level;
    int letterCount;
    int bagCount;
    int sortedCount;
    int deliveredCount;
} Game;

static int lettersort_HandleEvent(Event *event);
static void lettersort_Begin(intptr_t data);
static void lettersort_InitBags(void);
static void lettersort_InitLetters(void);
static void lettersort_Start(void);
static void lettersort_ShuffleCountries(void);
static int lettersort_CountResources(char *section);
static void lettersort_Reset(void);
static void lettersort_RemoveBags(void);
static void lettersort_RemoveBag(int index);
static void lettersort_RemoveLetters(void);
static void lettersort_RemoveLetter(int index);
static void lettersort_ShowScore(void);
static void lettersort_InitClaws(void);
static void lettersort_End(void);
static void lettersort_MouseDown(int hotspot, int x, int y);
static void lettersort_PlaySound(char *name, int count);
static void lettersort_PickUp(int index, int x, int y);
static void lettersort_SetTinyName(char *name, int country, int gold);
static void lettersort_ButtonClick(int hotspot, int x, int y);
static void lettersort_Drop(int hotspot, int x, int y, intptr_t data, intptr_t letter);
static int lettersort_FillBag(int index, int amount);
static void lettersort_SetBagName(char *name, int count, int type);
static void lettersort_MoveLetter(int index, int x, int y);
static void lettersort_SetLetterName(char *name, int country, int picture, int gold);
static void lettersort_ShowLetter(Letter *letter);
static void lettersort_KeepOnTable(int *x, int *y);
static void lettersort_ReturnLetter(int index);
static int lettersort_FindBagAt(int x, int y);
static int lettersort_GetBags(int *indices);
static void lettersort_GetBagRect(int index, Rect *rect);
static int lettersort_Accepts(int letter, int bag);
static void lettersort_AddScore(int points);
static void lettersort_QueueBag(int index);
static int lettersort_IsInList(int value, const int *list, int count);
static void lettersort_InsertInList(int value, int position, int *list, int *count);
static int lettersort_IsBagClaimed(int bag);
static void lettersort_QueueAllBags(void);
static void lettersort_SortBags(int *indices, int count);
static int lettersort_CompareBags(const void *first, const void *second);
static void lettersort_AnimFinished(Anim *anim);
static void lettersort_SolanFinished(void);
static void lettersort_DropLetters(void);
static void lettersort_AddLetter(void);
static int lettersort_PickLetterCountry(void);
static int lettersort_PickBelow(int limit, const int *counts, int count);
static int lettersort_FindBelow(int limit, const int *counts, int count);
static int lettersort_CountLetters(int *counts);
static int lettersort_FindFreeLetter(void);
static void lettersort_PickPosition(int *x, int *y);
static int lettersort_IsClear(const Rect *first, const Rect *second);
static void lettersort_GetMouseRect(Rect *rect);
static int lettersort_PickPicture(void);
static int lettersort_IsGoldLetterTurn(void);
static void lettersort_SetLevel(int level);
static void lettersort_ShowSolan(void);
static void lettersort_ShowLevel(int level);
static int lettersort_FindClaw(Anim *anim);
static void lettersort_ClawFinished(int index);
static void lettersort_SetClawName(char *name, int type, int state);
static int lettersort_IsLevelDone(void);
static void lettersort_NextLevel(void);
static void lettersort_PlaceClaw(int index, int bag);
static int lettersort_IsClawAtBag(int index);
static void lettersort_RemoveClaw(int index);
static void lettersort_StartBell(void);
static void lettersort_Tick(void);
static void lettersort_UpdatePush(void);
static int lettersort_FindBagOffEdge(void);
static void lettersort_TipBag(int index);
static void lettersort_SetBagOutName(char *name, int type);
static void lettersort_Stop(void);
static void lettersort_PushBags(void);
static void lettersort_MoveBag(int index, int x, int y);
static void lettersort_GetFlagPosition(int index, int *x, int *y);
static void lettersort_GetPusherRect(Rect *rect);
static void lettersort_StopPusher(void);
static int lettersort_UpdatePusher(void);
static void lettersort_Timer(int time, intptr_t data);
static void lettersort_SolanBreak(void);
static int lettersort_TakeFromList(int position, int *list, int *count);
static void lettersort_AddBag(void);
static void lettersort_SetFlagName(char *name, int country);
static int lettersort_PickBagCountry(void);
static int lettersort_PickAbove(int limit, const int *counts, int count);
static int lettersort_FindAbove(int limit, const int *counts, int count);
static int lettersort_CountBags(int *counts);
static int lettersort_FindFreeBag(void);
static int lettersort_IsGoldBagTurn(void);
static void lettersort_StartPusher(void);
static void lettersort_SendClaw(int bag);
static int lettersort_FindFreeClaw(void);
static void lettersort_CountDown(void);
static void lettersort_GameOver(void);
static void lettersort_ScoreSubmitted(int place);

static const Rect tableRect = {28, 311, 772, 573};
static const Rect conveyorRect = {27, 50, 777, 578};
static const Rect scoreRect = {46, 232, 154, 281};
static const Rect pointsRect = {45, 276, 154, 295};
static const Rect titleRect = {154, 3, 641, 46};
static const int limits[HISCORE_LEVELS] = {2500, 5000, 10000, 20000};

static Level levels[] = {{5, 14, 4, 3}, {12, 12, 4, 4}, {20, 11, 4, 5}, {29, 10, 3, 6}, {39, 9, 3, 7}, {49, 8, 2, 8},
    {59, 8, 2, 9}, {69, 7, 2, 10}, {79, 7, 2, 11}, {0, 6, 2, 12}};
static Anim bagOutAnim = {" ", 1, 1, 1, 0, 0, 614, 112};
static Anim pusherAnim = {"pusher", 0, 1, 1};
static Anim bellAnim = {"s1_1_bell", 1, 1, 1, 1, 0, 677, 324};
static Anim solanBreakAnim = {" ", 1, 1, 1, 0, 0, 290, 241};
static Anim solanAnim = {" ", 1, 1, 1, 0, 0, 290, 241};
static Anim levelAnim = {" ", 0, 1, 1, 0, 0, 626, 63};
static Anim startAnim = {"s1_1_start", 1, 1, 0, 0, 1, 276, 232};
static Anim borderAnim = {"borderleft", 0, 1, 0, 0, 0, 0, 99};
static Anim frameAnim = {"s1_1_frame", 0, 1, 1, 0, 0, 116, 48};
static Anim soundAnim = {" ", 1};

static int lastSecond;
static int baseZ;
static Claw claws[CLAW_COUNT];
static MailBag bags[BAG_COUNT];
static int capacity;
static int queue[QUEUE_SIZE];
static int pusherActive;
static int pusherX;
static int pusherY;
static int pusherPhase;
static int pusherStart;
static Ini *countryFile;
static Anim titleLabel;
static int queueCount;
static Font scoreFont;
static Anim pointsLabel;
static Letter letters[LETTER_COUNT];
static int bellCount;
static char *countries[COUNTRY_COUNT];
static Font pointsFont;
static Game game;
static Anim scoreLabel;
static int letterZ;

Scene LETTERSORT_scene = {SCENE_SUBGAME, "lettersort", "yard", "lettersort:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, lettersort_HandleEvent, 0};

static int lettersort_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        lettersort_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        lettersort_End();
        break;
    case EVENT_MOUSE_DOWN:
        lettersort_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DROP:
        lettersort_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        break;
    case EVENT_BUTTON_CLICK:
        lettersort_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        lettersort_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        lettersort_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        lettersort_Tick();
        break;
    }
    return 0;
}

static void lettersort_Begin(intptr_t data)
{
    if (GAME_isOriginal) {
        countryFile = INI_FromString("[scandinavia]\nresource0=Norge\nresource1=Sverige\nresource2=Danmark\n"
                                     "[europe]\nresource0=England\nresource1=Tyskland\nresource2=Frankrike\n"
                                     "resource3=Spania\nresource4=Italia\nresource5=Ireland\n"
                                     "[world]\nresource0=USA\nresource1=Canada\nresource2=Japan\n");
    } else {
        countryFile = INI_Load(SCENE_GetPath("country.ini"));
    }
    lettersort_InitLetters();
    lettersort_InitBags();
    lettersort_InitClaws();
    queueCount = 0;
    bellCount = 0;
    pusherActive = 0;
    game.playing = 0;
    capacity = 0;
    EVENT_AddTimer(0, TIMER_INTERVAL, 0);
    BUTTON_Init();
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    SCENE_AddAnim(&startAnim, -1, -1, -15);
    SCENE_AddAnim(&borderAnim, -1, -1, 0);
    SCENE_AddAnim(&frameAnim, -1, -1, 0);
    SCENE_AddAnim(&bellAnim, -1, -1, -45);
    capacity = BAG_CAPACITY;
    BITFONT_Load(&scoreFont, "Amerigo BT_18_");
    BITFONT_Load(&pointsFont, "Amerigo BT_10_");
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, 0);
    LABEL_CreateText(&titleLabel, (Rect *)&titleRect, 0, &scoreFont, LANGUAGE_GetText("lettersort:LONGNAME"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&pointsLabel, (Rect *)&pointsRect, -1, &pointsFont, LANGUAGE_GetText("lettersort:POINTS"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    MUSIC_Play("subgame8", 0);
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        lettersort_Start();
    }
}

static void lettersort_InitBags(void)
{
    int i;

    for (i = 0; i < BAG_COUNT; i++) {
        MailBag *bag = &bags[i];

        bag->active = 0;
        memset(&bag->anim, 0, sizeof(bag->anim));
        bag->anim.animated = 0;
        bag->anim.visible = 1;
        bag->anim.transparent = 1;
        bag->anim.flags = 0;
        bag->anim.hotspot = HOTSPOT_NONE;
        bag->anim.name[0] = '\0';
        memset(&bag->flag, 0, sizeof(bag->flag));
        bag->flag.animated = 0;
        bag->flag.visible = 1;
        bag->flag.transparent = 0;
        bag->flag.flags = 0;
        bag->flag.hotspot = HOTSPOT_NONE;
        bag->flag.name[0] = '\0';
    }
}

static void lettersort_InitLetters(void)
{
    int i;

    for (i = 0; i < LETTER_COUNT; i++) {
        Letter *letter = &letters[i];

        letter->active = 0;
        memset(&letter->anim, 0, sizeof(letter->anim));
        letter->anim.animated = 0;
        letter->anim.visible = 1;
        letter->anim.transparent = 0;
        letter->anim.flags = 0;
        letter->anim.hotspot = LETTER_HOTSPOT + i;
        letter->anim.name[0] = '\0';
    }
    CONFIG_SetUserString(GAME_letterSortKey, "0000002B9B920ABD00000005");
}

static void lettersort_Start(void)
{
    CONFIG_GetUserHex(GAME_letterSortKey);
    GAME_SetInProgress(1);
    lettersort_Reset();
    lettersort_ShuffleCountries();
    baseZ = -30;
    SCENE_StartAnim(&startAnim);
}

static void lettersort_ShuffleCountries(void)
{
    int sectionCount = INI_GetSectionCount(countryFile);
    int country = 0;
    int i;

    for (i = 0; i < sectionCount; i++) {
        char section[RESOURCE_KEY_SIZE];
        char key[RESOURCE_KEY_SIZE];
        int drawn;
        int mask;
        int count;
        int j;

        INI_GetSectionName(countryFile, i, section);
        count = lettersort_CountResources(section);
        mask = 0;
        drawn = count;
        for (j = 0; j < count; j++) {
            sprintf(key, "resource%d", BAG_Draw(&drawn, &mask, count));
            countries[country++] = INI_GetString(countryFile, section, key, NULL);
        }
    }
}

static int lettersort_CountResources(char *section)
{
    char key[RESOURCE_KEY_SIZE];
    int count = 0;

    sprintf(key, "resource%d", 0);
    while (INI_GetString(countryFile, section, key, NULL)) {
        sprintf(key, "resource%d", ++count);
    }
    return count;
}

static void lettersort_Reset(void)
{
    memset(&game, 0, sizeof(game));
    lettersort_RemoveLetters();
    lettersort_RemoveBags();
    queueCount = 0;
    lettersort_ShowScore();
}

static void lettersort_RemoveBags(void)
{
    int i;

    for (i = 0; i < BAG_COUNT; i++) {
        if (BAG_IS_ACTIVE(i)) {
            lettersort_RemoveBag(i);
        }
    }
}

static void lettersort_RemoveBag(int index)
{
    MailBag *bag = &bags[index];

    SCENE_RemoveAnim(&bag->anim);
    SCENE_RemoveAnim(&bag->flag);
    bag->active = 0;
}

static void lettersort_RemoveLetters(void)
{
    int i;

    for (i = 0; i < LETTER_COUNT; i++) {
        if (LETTER_IS_ACTIVE(i)) {
            lettersort_RemoveLetter(i);
        }
    }
}

static void lettersort_RemoveLetter(int index)
{
    Letter *letter = &letters[index];

    SCENE_RemoveAnim(&letter->anim);
    letter->active = 0;
}

static void lettersort_ShowScore(void)
{
    char text[16];

    sprintf(text, "%d", game.score);
    LABEL_Print(&scoreLabel, &scoreFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void lettersort_InitClaws(void)
{
    int i;

    for (i = 0; i < CLAW_COUNT; i++) {
        Claw *claw = &claws[i];

        claw->active = 0;
        memset(&claw->anim, 0, sizeof(claw->anim));
        claw->anim.animated = 1;
        claw->anim.visible = 1;
        claw->anim.transparent = 1;
        claw->anim.flags = 0;
        claw->anim.hotspot = HOTSPOT_NONE;
        claw->anim.name[0] = '\0';
    }
}

static void lettersort_End(void)
{
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&pointsLabel);
    LABEL_Destroy(&titleLabel);
    DRAW_DestroyFont(&scoreFont);
    DRAW_DestroyFont(&pointsFont);
    CONFIG_DeleteUserKey(GAME_letterSortKey);
    INI_Free(countryFile);
}

static void lettersort_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_CIRCLE:
        if (!SCENE_IsPlaying(&startAnim)) {
            lettersort_PlaySound("click", 1);
            lettersort_Start();
        }
        break;
    default:
        if (game.playing && hotspot >= LETTER_HOTSPOT && hotspot < LETTER_HOTSPOT + LETTER_COUNT) {
            lettersort_PlaySound("pickup", 2);
            lettersort_PickUp(hotspot - LETTER_HOTSPOT, x, y);
        }
        break;
    }
}

static void lettersort_PlaySound(char *name, int count)
{
    sprintf(soundAnim.name, "%s %d", name, EVENT_Random(count) + 1);
    SCENE_PlayAnimClone(&soundAnim);
}

static void lettersort_PickUp(int index, int x, int y)
{
    Letter *letter = &letters[index];

    SCENE_RemoveAnim(&letter->anim);
    lettersort_SetTinyName(letter->anim.name, letter->country, letter->gold);
    SCENE_AddAnim(&letter->anim, x, y, LETTER_HELD_Z);
    SCENE_CenterAnim(&letter->anim, x, y);
    EVENT_BeginDrag(&letter->anim, index);
}

static void lettersort_SetTinyName(char *name, int country, int gold)
{
    sprintf(name, "Tiny %s", gold == 1 ? "Gold" : countries[country]);
}

static void lettersort_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_HELP:
        HELP_Show();
        break;
    }
}

static void lettersort_Drop(int hotspot, int x, int y, intptr_t data, intptr_t letter)
{
    int bag = lettersort_FindBagAt(x, y);

    if (y > TABLE_BOTTOM) {
        lettersort_PlaySound("drop", 1);
        lettersort_MoveLetter(letter, x, y);
    } else if (!game.playing || bag < 0 || bag >= BAG_COUNT || capacity <= bags[bag].count) {
        lettersort_PlaySound("drop", 1);
        lettersort_ReturnLetter(letter);
    } else if (!lettersort_Accepts(letter, bag)) {
        lettersort_PlaySound("wrong", 1);
        lettersort_ReturnLetter(letter);
    } else {
        lettersort_PlaySound("drop", 1);
        game.sortedCount++;
        lettersort_RemoveLetter(letter);
        lettersort_AddScore(SORT_SCORE);
        if (letters[letter].gold != 1) {
            lettersort_FillBag(bag, 1);
        } else {
            lettersort_FillBag(bag, capacity);
        }
        if (capacity <= bags[bag].count) {
            lettersort_QueueBag(bag);
            if (bags[bag].type == BAG_GOLD) {
                lettersort_QueueAllBags();
            }
        }
    }
}

static int lettersort_FillBag(int index, int amount)
{
    MailBag *bag = &bags[index];

    amount += bag->count;
    amount = CLAMP(amount, 0, capacity);
    if (bag->count != amount) {
        bag->count = amount;
        SCENE_RemoveAnim(&bag->anim);
        lettersort_SetBagName(bag->anim.name, bag->count, bag->type);
        SCENE_AddAnim(&bag->anim, bag->x, bag->y, baseZ);
    }
    return bag->count;
}

static void lettersort_SetBagName(char *name, int count, int type)
{
    sprintf(name, "bag%d%s", count, type == BAG_GOLD ? "gold" : "");
}

static void lettersort_MoveLetter(int index, int x, int y)
{
    Letter *letter;

    x -= CARRY_OFFSET;
    y -= ARRAY_Divide(LETTER_HEIGHT, 2);
    lettersort_KeepOnTable(&x, &y);
    letter = &letters[index];
    SCENE_RemoveAnim(&letter->anim);
    lettersort_SetLetterName(letter->anim.name, letter->country, letter->picture, letter->gold);
    letter->x = x;
    letter->y = y;
    lettersort_ShowLetter(letter);
}

static void lettersort_SetLetterName(char *name, int country, int picture, int gold)
{
    char *part;

    if (gold == 1) {
        part = "Gold";
        picture = 0;
    } else {
        part = countries[country];
    }
    sprintf(name, "ltr%s%02d", part, picture + 1);
}

static void lettersort_ShowLetter(Letter *letter)
{
    int i;
    int lowest;

    if (letterZ < 0 || letterZ >= LETTER_Z_COUNT) {
        lowest = 0x7fffffff;
        for (i = 0; i < LETTER_COUNT; i++) {
            Letter *item = &letters[i];

            if (LETTER_IS_ACTIVE(i)) {
                SCENE_SetAnimZ(&item->anim, item->anim.z - LETTER_Z_COUNT);
                lowest = MIN(lowest, item->anim.z);
            }
        }
        SCENE_SetAnimZ(&bellAnim, lowest - 1);
        letterZ -= LETTER_Z_COUNT;
    }
    SCENE_AddAnim(&letter->anim, letter->x, letter->y, letterZ++);
}

static void lettersort_KeepOnTable(int *x, int *y)
{
    int dx = EVENT_Random(5) - 2;
    int dy = EVENT_Random(5) - 2;

    if (*x < tableRect.left) {
        *x = tableRect.left + dx;
    } else if (tableRect.right - LETTER_WIDTH < *x) {
        *x = tableRect.right - LETTER_WIDTH + dx;
    }
    if (*y < tableRect.top) {
        *y = tableRect.top + dy;
    } else if (tableRect.bottom - LETTER_HEIGHT < *y) {
        *y = tableRect.bottom - LETTER_HEIGHT + dy;
    }
}

static void lettersort_ReturnLetter(int index)
{
    Letter *letter = &letters[index];

    SCENE_RemoveAnim(&letter->anim);
    lettersort_SetLetterName(letter->anim.name, letter->country, letter->picture, letter->gold);
    lettersort_ShowLetter(letter);
}

static int lettersort_FindBagAt(int x, int y)
{
    int indices[BAG_COUNT];
    int count = lettersort_GetBags(indices);
    int i;

    for (i = 0; i < count; i++) {
        Rect rect;

        lettersort_GetBagRect(indices[i], &rect);
        if (rect.left < x && x < rect.right) {
            return indices[i];
        }
    }
    return -1;
}

static int lettersort_GetBags(int *indices)
{
    int count = 0;
    int i;

    for (i = 0; i < BAG_COUNT; i++) {
        if (BAG_IS_ACTIVE(i)) {
            indices[count++] = i;
        }
    }
    return count;
}

static void lettersort_GetBagRect(int index, Rect *rect)
{
    MailBag *bag = &bags[index];
    int right = (rect->left = bag->x) + BAG_WIDTH;
    int bottom = (rect->top = bag->y) + BAG_HEIGHT;

    rect->right = right;
    rect->bottom = bottom;
}

static int lettersort_Accepts(int letter, int bag)
{
    Letter *item = &letters[letter];

    return item->gold == 1 || item->country == bags[bag].country;
}

static void lettersort_AddScore(int points)
{
    game.score += points;
    lettersort_ShowScore();
}

static void lettersort_QueueBag(int index)
{
    if (!lettersort_IsBagClaimed(index) && !lettersort_IsInList(index, queue, queueCount)) {
        lettersort_InsertInList(index, queueCount, queue, &queueCount);
    }
}

static int lettersort_IsInList(int value, const int *list, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (list[i] == value) {
            return 1;
        }
    }
    return 0;
}

static void lettersort_InsertInList(int value, int position, int *list, int *count)
{
    position = MIN(*count, position);
    memmove(&list[position + 1], &list[position], (*count - position) * sizeof(*list));
    list[position] = value;
    (*count)++;
}

static int lettersort_IsBagClaimed(int bag)
{
    int i;

    for (i = 0; i < CLAW_COUNT; i++) {
        if (CLAW_IS_ACTIVE(i) && claws[i].bag == bag) {
            return 1;
        }
    }
    return 0;
}

static void lettersort_QueueAllBags(void)
{
    int indices[BAG_COUNT];
    int count = lettersort_GetBags(indices);
    int i;

    lettersort_SortBags(indices, count);
    for (i = 0; i < count; i++) {
        lettersort_QueueBag(indices[i]);
    }
}

static void lettersort_SortBags(int *indices, int count)
{
    qsort(indices, count, sizeof(*indices), lettersort_CompareBags);
}

static int lettersort_CompareBags(const void *first, const void *second)
{
    return bags[*(const int *)first].x - bags[*(const int *)second].x;
}

static void lettersort_AnimFinished(Anim *anim)
{
    if (anim == &solanAnim) {
        lettersort_SolanFinished();
    } else if (anim == &solanBreakAnim) {
        SCENE_RemoveAnim(&solanBreakAnim);
    } else if (anim == &startAnim) {
        int level = 0;

        SCENE_RemoveAnim(&startAnim);
        game.playing = 1;
        if (TOURNAMENT_IsActive()) {
            TOURNAMENT_GetPlayer(NULL, &level);
            level *= LEVELS_PER_PLAYER_LEVEL;
        }
        lettersort_SetLevel(level);
    } else if (anim == &bagOutAnim) {
        SCENE_RemoveAnim(&bagOutAnim);
        lettersort_StartBell();
    } else {
        int claw = lettersort_FindClaw(anim);

        if (claw >= 0 && claw < CLAW_COUNT) {
            lettersort_ClawFinished(claw);
        }
    }
}

static void lettersort_SolanFinished(void)
{
    int last;

    if (SCENE_IsAdded(&solanAnim)) {
        SCENE_RemoveAnim(&solanAnim);
    }
    last = strlen(solanAnim.name) - 1;
    if (solanAnim.name[last] != '2') {
        lettersort_DropLetters();
        if (solanAnim.name[last] == '1') {
            solanAnim.name[last] = '2';
            SCENE_AddAnim(&solanAnim, -1, -1, SOLAN_Z);
            SCENE_StartAnim(&solanAnim);
        }
    }
}

static void lettersort_DropLetters(void)
{
    int i;

    for (i = 0; i < LETTERS_PER_DROP; i++) {
        lettersort_AddLetter();
    }
    lettersort_PlaySound("dropall", 2);
}

static void lettersort_AddLetter(void)
{
    int index = lettersort_FindFreeLetter();

    if (index >= 0 && index < LETTER_COUNT) {
        Letter *letter = &letters[index];

        letter->active = 1;
        lettersort_PickPosition(&letter->x, &letter->y);
        letter->gold = lettersort_IsGoldLetterTurn() != 0;
        letter->country = lettersort_PickLetterCountry();
        letter->picture = lettersort_PickPicture();
        lettersort_SetLetterName(letter->anim.name, letter->country, letter->picture, letter->gold);
        lettersort_ShowLetter(letter);
        game.letterCount++;
    }
}

static int lettersort_PickLetterCountry(void)
{
    int counts[COUNTRY_COUNT];

    lettersort_CountLetters(counts);
    return lettersort_PickBelow(COUNTRY_LETTERS_LIMIT, counts, levels[game.level].countries);
}

static int lettersort_PickBelow(int limit, const int *counts, int count)
{
    int i;

    for (i = 0; i < PICK_ATTEMPTS; i++) {
        int picked = EVENT_Random(count);

        if (counts[picked] < limit) {
            return picked;
        }
    }
    return lettersort_FindBelow(limit, counts, count);
}

static int lettersort_FindBelow(int limit, const int *counts, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (counts[i] < limit) {
            return i;
        }
    }
    return -1;
}

static int lettersort_CountLetters(int *counts)
{
    int total = 0;
    int i;

    memset(counts, 0, COUNTRY_COUNT * sizeof(*counts));
    for (i = 0; i < LETTER_COUNT; i++) {
        if (LETTER_IS_ACTIVE(i)) {
            counts[letters[i].country]++;
            total++;
        }
    }
    return total;
}

static int lettersort_FindFreeLetter(void)
{
    int i;

    for (i = 0; i < LETTER_COUNT; i++) {
        if (!LETTER_IS_ACTIVE(i)) {
            return i;
        }
    }
    return -1;
}

static void lettersort_PickPosition(int *x, int *y)
{
    int width = tableRect.right - tableRect.left - LETTER_WIDTH;
    int height = tableRect.bottom - tableRect.top - LETTER_HEIGHT;
    Rect mouse;
    Rect rect;
    int i;

    lettersort_GetMouseRect(&mouse);
    for (i = 0; i < PICK_ATTEMPTS; i++) {
        rect.left = rand() % width + tableRect.left;
        rect.top = rand() % height + tableRect.top;
        rect.bottom = rect.top + LETTER_HEIGHT;
        rect.right = rect.left + LETTER_WIDTH;
        if (lettersort_IsClear(&mouse, &rect)) {
            break;
        }
    }
    *x = rect.left;
    *y = rect.top;
}

static int lettersort_IsClear(const Rect *first, const Rect *second)
{
    return first->bottom < second->top || first->right < second->left || second->bottom < first->top
        || second->right < first->left;
}

static void lettersort_GetMouseRect(Rect *rect)
{
    int x;
    int y;
    int right;
    int bottom;

    EVENT_GetMousePosition(&x, &y);
    right = (rect->left = x - UTILS_Divide(MOUSE_AREA, 2)) + MOUSE_AREA;
    bottom = (rect->top = y - MOUSE_AREA / 2) + MOUSE_AREA;
    rect->right = right;
    rect->bottom = bottom;
}

static int lettersort_PickPicture(void)
{
    return EVENT_Random(LETTER_PICTURES);
}

static int lettersort_IsGoldLetterTurn(void)
{
    int count = game.letterCount - GOLD_LETTER_FIRST;

    return count >= 0 && count % GOLD_LETTER_INTERVAL == 0;
}

static void lettersort_SetLevel(int level)
{
    game.level = level;
    lettersort_ShowSolan();
    lettersort_ShowLevel(level);
}

static void lettersort_ShowSolan(void)
{
    char *name = "";
    int x = 0;
    int y = 0;

    if (SCENE_IsAdded(&solanBreakAnim)) {
        SCENE_RemoveAnim(&solanBreakAnim);
    }
    switch (game.level > 0 ? rand() % 4 : 0) {
    case 0:
        name = "solpost1";
        x = 294;
        y = 241;
        break;
    case 1:
        name = "soldrop1";
        x = 260;
        y = 225;
        break;
    case 2:
        name = "solopp";
        x = 294;
        y = 242;
        break;
    case 3:
        name = "soldown";
        x = 294;
        y = 242;
        break;
    }
    strcpy(solanAnim.name, name);
    solanAnim.defaultX = x;
    solanAnim.defaultY = y;
    SCENE_AddAnim(&solanAnim, x, y, SOLAN_Z);
    SCENE_StartAnim(&solanAnim);
}

static void lettersort_ShowLevel(int level)
{
    if (SCENE_IsAdded(&levelAnim)) {
        SCENE_RemoveAnim(&levelAnim);
    }
    sprintf(levelAnim.name, "level%02d", level + 1);
    SCENE_AddAnim(&levelAnim, -1, -1, -45);
    lettersort_PlaySound("stamp", 1);
}

static int lettersort_FindClaw(Anim *anim)
{
    int i;

    for (i = 0; i < CLAW_COUNT; i++) {
        if (&claws[i].anim == anim) {
            return i;
        }
    }
    return -1;
}

static void lettersort_ClawFinished(int index)
{
    Claw *claw = &claws[index];

    if (SCENE_IsPlaying(&claw->anim)) {
        return;
    }
    switch (claw->state) {
    case CLAW_GRAB:
        SCENE_RemoveAnim(&claw->anim);
        if (BAG_IS_ACTIVE(claw->bag) && lettersort_IsClawAtBag(index)) {
            claw->state = CLAW_LIFT;
            lettersort_RemoveBag(claw->bag);
            lettersort_AddScore(DELIVERY_SCORE);
        } else {
            claw->state = CLAW_RETRY;
        }
        lettersort_SetClawName(claw->anim.name, claw->type, claw->state);
        SCENE_AddAnim(&claw->anim, claw->x, claw->y, -10);
        SCENE_StartAnim(&claw->anim);
        break;
    case CLAW_RETRY:
        if (game.playing && BAG_IS_ACTIVE(claw->bag)) {
            SCENE_RemoveAnim(&claw->anim);
            claw->state = CLAW_GRAB;
            lettersort_SetClawName(claw->anim.name, claw->type, CLAW_GRAB);
            lettersort_PlaceClaw(index, claw->bag);
            SCENE_AddAnim(&claw->anim, claw->x, claw->y, -10);
            SCENE_StartAnim(&claw->anim);
        } else {
            lettersort_RemoveClaw(index);
        }
        break;
    case CLAW_LIFT:
        lettersort_RemoveClaw(index);
        game.deliveredCount++;
        if (game.playing && lettersort_IsLevelDone()) {
            lettersort_NextLevel();
        }
        break;
    }
}

static void lettersort_SetClawName(char *name, int type, int state)
{
    char *part = "";

    switch (state) {
    case CLAW_GRAB:
        part = "grab";
        break;
    case CLAW_RETRY:
        part = "retry";
        break;
    case CLAW_LIFT:
        switch (type) {
        case BAG_BROWN:
            part = "brown";
            break;
        case BAG_GOLD:
            part = "gold";
            break;
        }
        break;
    }
    sprintf(name, "claw%s", part);
}

static int lettersort_IsLevelDone(void)
{
    if (game.level >= LENGTH(levels) - 1) {
        return 0;
    }
    return levels[game.level].target <= game.deliveredCount;
}

static void lettersort_NextLevel(void)
{
    if (game.level + 1 < LENGTH(levels)) {
        lettersort_SetLevel(game.level + 1);
    }
}

static void lettersort_PlaceClaw(int index, int bag)
{
    Claw *claw;
    Rect rect;

    lettersort_GetBagRect(bag, &rect);
    claw = &claws[index];
    claw->x = rect.left;
    claw->y = CLAW_Y;
}

static int lettersort_IsClawAtBag(int index)
{
    Claw *claw = &claws[index];
    Rect rect;

    lettersort_GetBagRect(claw->bag, &rect);
    return claw->x == rect.left;
}

static void lettersort_RemoveClaw(int index)
{
    Claw *claw = &claws[index];

    SCENE_RemoveAnim(&claw->anim);
    claw->active = 0;
}

static void lettersort_StartBell(void)
{
    bellCount = BELL_RINGS;
    SCENE_StartAnim(&bellAnim);
}

static void lettersort_Tick(void)
{
    if (pusherActive) {
        lettersort_UpdatePush();
    }
}

static void lettersort_UpdatePush(void)
{
    int bag;

    if (!lettersort_UpdatePusher()) {
        lettersort_StopPusher();
        return;
    }
    lettersort_PushBags();
    bag = lettersort_FindBagOffEdge();
    if (bag >= 0 && bag < BAG_COUNT) {
        lettersort_TipBag(bag);
        lettersort_Stop();
    }
}

static int lettersort_FindBagOffEdge(void)
{
    int indices[BAG_COUNT];
    int count = lettersort_GetBags(indices);

    if (count > 0) {
        Rect rect;

        lettersort_SortBags(indices, count);
        lettersort_GetBagRect(indices[count - 1], &rect);
        if (rect.left > EDGE_X) {
            return indices[count - 1];
        }
    }
    return -1;
}

static void lettersort_TipBag(int index)
{
    lettersort_RemoveBag(index);
    lettersort_SetBagOutName(bagOutAnim.name, bags[index].type);
    SCENE_AddAnim(&bagOutAnim, -1, -1, baseZ - 1);
    SCENE_StartAnim(&bagOutAnim);
}

static void lettersort_SetBagOutName(char *name, int type)
{
    sprintf(name, "bagout%s", type == BAG_GOLD ? "gold" : "");
}

static void lettersort_Stop(void)
{
    game.playing = 0;
}

static void lettersort_PushBags(void)
{
    int indices[BAG_COUNT];
    int count = lettersort_GetBags(indices);
    Rect pushed;
    int i;

    if (count > 0) {
        lettersort_SortBags(indices, count);
        lettersort_GetPusherRect(&pushed);
        for (i = 0; i < count; i++) {
            int bag = indices[i];
            Rect rect;

            lettersort_GetBagRect(bag, &rect);
            if (pushed.right <= rect.left) {
                break;
            }
            lettersort_MoveBag(bag, pushed.right, rect.top);
            lettersort_GetBagRect(bag, &pushed);
        }
    }
}

static void lettersort_MoveBag(int index, int x, int y)
{
    MailBag *bag = &bags[index];
    Point flag;

    bag->x = x;
    bag->y = y;
    lettersort_GetFlagPosition(index, &flag.x, &flag.y);
    SCENE_MoveAnim(&bag->anim, bag->x, bag->y);
    SCENE_MoveAnim(&bag->flag, flag.x, flag.y);
}

static void lettersort_GetFlagPosition(int index, int *x, int *y)
{
    MailBag *bag = &bags[index];

    *x = bag->x;
    *y = bag->y + FLAG_Y;
}

static void lettersort_GetPusherRect(Rect *rect)
{
    int x;
    int y;

    rect->left = x = pusherX;
    rect->top = y = pusherY;
    rect->right = x + PUSHER_WIDTH;
    rect->bottom = y + PUSHER_HEIGHT;
}

static void lettersort_StopPusher(void)
{
    pusherActive = 0;
    SCENE_RemoveAnim(&pusherAnim);
}

static int lettersort_UpdatePusher(void)
{
    int hidden = conveyorRect.left - PUSHER_HIDDEN;
    int back = conveyorRect.left - PUSHER_WIDTH;
    int pushed = conveyorRect.left - PUSHER_PUSHED;
    Unrounded time = (EVENT_GetTime() - pusherStart) * 0.001f;

    if (pusherPhase >= 0 && 1.0f <= time) {
        pusherPhase = -PUSHER_BACK;
        time = 1.0f;
    }
    if (time <= 1.0f) {
        pusherX = hidden + (int)((pushed - hidden) * time + 0.5f);
    } else if (time <= 2.0f) {
        pusherX = pushed + (int)((back - pushed) * (time - 1.0f) + 0.5f);
    } else {
        return 0;
    }
    SCENE_MoveAnim(&pusherAnim, pusherX, PUSHER_Y);
    return 1;
}

static void lettersort_Timer(int time, intptr_t data)
{
    int second = time / 1000;

    if (lastSecond == second) {
        return;
    }
    lastSecond = second;
    if (SCENE_IsPlaying(&bellAnim)) {
        lettersort_CountDown();
    }
    if (game.playing) {
        Level *level = &levels[game.level];

        if (second % SOLAN_BREAK_INTERVAL == 0 && !SCENE_IsAdded(&solanAnim)) {
            lettersort_SolanBreak();
        }
        if (second % level->bagInterval == 0) {
            lettersort_AddBag();
            lettersort_StartPusher();
        }
        if (second % level->letterInterval == 0 && !SCENE_IsPlaying(&solanAnim)) {
            lettersort_AddLetter();
        }
        if (queueCount > 0) {
            int bag = lettersort_TakeFromList(0, queue, &queueCount);

            if (BAG_IS_ACTIVE(bag)) {
                lettersort_SendClaw(bag);
            }
        }
    }
}

static void lettersort_SolanBreak(void)
{
    char *name = "";
    int x = 0;
    int y = 0;

    if (!SCENE_IsAdded(&solanAnim)) {
        if (SCENE_IsAdded(&solanBreakAnim)) {
            SCENE_RemoveAnim(&solanBreakAnim);
        }
        switch (rand() % 2) {
        case 0:
            name = "soljump";
            x = 292;
            y = 239;
            break;
        case 1:
            name = "solrocket";
            x = 291;
            y = 241;
            break;
        }
        strcpy(solanBreakAnim.name, name);
        SCENE_AddAnim(&solanBreakAnim, x, y, SOLAN_BREAK_Z);
        SCENE_StartAnim(&solanBreakAnim);
    }
}

static int lettersort_TakeFromList(int position, int *list, int *count)
{
    int value = list[position];

    (*count)--;
    memmove(&list[position], &list[position + 1], (*count - position) * sizeof(*list));
    return value;
}

static void lettersort_AddBag(void)
{
    int index = lettersort_FindFreeBag();

    if (index >= 0 && index < BAG_COUNT) {
        MailBag *bag = &bags[index];
        Point flag;

        bag->active = 1;
        bag->x = conveyorRect.left - BAG_WIDTH;
        bag->y = BAG_Y;
        bag->country = lettersort_PickBagCountry();
        bag->count = 0;
        bag->type = lettersort_IsGoldBagTurn() != 0;
        lettersort_SetBagName(bag->anim.name, bag->count, bag->type);
        lettersort_SetFlagName(bag->flag.name, bag->country);
        lettersort_GetFlagPosition(index, &flag.x, &flag.y);
        SCENE_AddAnim(&bag->anim, bag->x, bag->y, baseZ);
        SCENE_AddAnim(&bag->flag, flag.x, flag.y, -15);
        game.bagCount++;
    }
}

static void lettersort_SetFlagName(char *name, int country)
{
    sprintf(name, "flg%s", countries[country]);
}

static int lettersort_PickBagCountry(void)
{
    int letterCounts[COUNTRY_COUNT];
    int bagCounts[COUNTRY_COUNT];

    if (lettersort_CountLetters(letterCounts) < LETTERS_FOR_MATCHING_BAGS) {
        lettersort_CountBags(bagCounts);
        return lettersort_PickBelow(BAG_LETTERS_LIMIT, bagCounts, levels[game.level].countries);
    }
    return lettersort_PickAbove(COUNTRY_LETTERS_MINIMUM, letterCounts, levels[game.level].countries);
}

static int lettersort_PickAbove(int limit, const int *counts, int count)
{
    int i;

    for (i = 0; i < PICK_ATTEMPTS; i++) {
        int picked = EVENT_Random(count);

        if (limit < counts[picked]) {
            return picked;
        }
    }
    return lettersort_FindAbove(limit, counts, count);
}

static int lettersort_FindAbove(int limit, const int *counts, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (limit < counts[i]) {
            return i;
        }
    }
    return -1;
}

static int lettersort_CountBags(int *counts)
{
    int total = 0;
    int i;

    memset(counts, 0, COUNTRY_COUNT * sizeof(*counts));
    for (i = 0; i < BAG_COUNT; i++) {
        if (BAG_IS_ACTIVE(i)) {
            counts[bags[i].country]++;
            total++;
        }
    }
    return total;
}

static int lettersort_FindFreeBag(void)
{
    int i;

    for (i = 0; i < BAG_COUNT; i++) {
        if (!BAG_IS_ACTIVE(i)) {
            return i;
        }
    }
    return -1;
}

static int lettersort_IsGoldBagTurn(void)
{
    return game.bagCount > 0 && game.bagCount % GOLD_BAG_INTERVAL == 0;
}

static void lettersort_StartPusher(void)
{
    pusherActive = 1;
    pusherX = conveyorRect.left - PUSHER_HIDDEN;
    pusherPhase = PUSHER_BACK;
    pusherY = PUSHER_Y;
    pusherStart = EVENT_GetTime();
    lettersort_PlaySound("pusher", 1);
    SCENE_AddAnim(&pusherAnim, pusherX, pusherY, -45);
}

static void lettersort_SendClaw(int bag)
{
    int index = lettersort_FindFreeClaw();

    if (index >= 0 && index < CLAW_COUNT) {
        Claw *claw = &claws[index];

        claw->active = 1;
        claw->state = CLAW_GRAB;
        claw->type = bags[bag].type;
        claw->bag = bag;
        lettersort_SetClawName(claw->anim.name, claw->type, CLAW_GRAB);
        lettersort_PlaceClaw(index, bag);
        SCENE_AddAnim(&claw->anim, claw->x, claw->y, -10);
        SCENE_StartAnim(&claw->anim);
    }
}

static int lettersort_FindFreeClaw(void)
{
    int i;

    for (i = 0; i < CLAW_COUNT; i++) {
        if (!CLAW_IS_ACTIVE(i)) {
            return i;
        }
    }
    return -1;
}

static void lettersort_CountDown(void)
{
    if (--bellCount < 0) {
        SCENE_StopAnim(&bellAnim);
        lettersort_GameOver();
    }
}

static void lettersort_GameOver(void)
{
    GAME_SetInProgress(0);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("lettersort:GAMEOVER"), MSGDLG_OK);
    HISCORE_SubmitScore(NULL, game.score, (int *)limits, lettersort_ScoreSubmitted);
}

static void lettersort_ScoreSubmitted(int place)
{
    lettersort_Reset();
    if (SCENE_IsAdded(&levelAnim)) {
        SCENE_RemoveAnim(&levelAnim);
    }
    SCENE_AddAnim(&startAnim, -1, -1, -15);
}
