#include "games/audiopairs.h"

#include <stdio.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/array.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define SIDE_COUNT 2
#define PART_COUNT 14
#define CARD_COUNT 20
#define CARD_COLUMNS 5
#define SOUND_COUNT 10
#define SOUND_SET_COUNT 5
#define ROUND_COUNT 8
#define RANDOM_TRIES 100

#define LIFE_COUNT 15
#define LEVEL_LIVES 5
#define ROUND_LIVES 3
#define PAIR_POINTS 80
#define LIFE_POINTS 25
#define REVEAL_TIME 650
#define STEP_TIME 150

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_START,
    HOTSPOT_CARD = 10
};

enum {
    STATE_IDLE,
    STATE_PICK,
    STATE_CHECK,
    STATE_LEVEL_DONE,
    STATE_CLEAR_MATCHES,
    STATE_CLEAR_ALL
};

enum {
    CARD_HIDDEN,
    CARD_OPEN,
    CARD_MATCHED,
    CARD_EMPTY
};

enum {
    SIDE_PAIRS,
    SIDE_LEVELS
};

typedef struct {
    int used;
    Anim anim;
    int state;
    int sound;
} Card;

typedef struct {
    int levelLimit;
    int pairs;
} Round;

static int audiopairs_HandleEvent(Event *event);
static void audiopairs_Begin(intptr_t data);
static void audiopairs_InitParts(void);
static void audiopairs_InitCards(void);
static void audiopairs_AddParts(int side, int count, int sound);
static void audiopairs_PlayPartSound(char *name, int part);
static void audiopairs_SetState(int newState);
static void audiopairs_ShowAllCards(int cardState);
static void audiopairs_ShowCard(int index, int cardState);
static void audiopairs_NewGame(void);
static void audiopairs_ResetLives(void);
static void audiopairs_UpdateLives(void);
static void audiopairs_ResetScore(void);
static void audiopairs_UpdateScore(void);
static void audiopairs_End(void);
static void audiopairs_MouseDown(int hotspot, int x, int y);
static void audiopairs_ClickCard(int index);
static void audiopairs_PlayCardSound(char *set, int sound);
static int audiopairs_CountCards(int cardState);
static void audiopairs_KeyPress(int key);
static void audiopairs_ButtonClick(int hotspot, int x, int y);
static void audiopairs_AnimFinished(Anim *anim);
static void audiopairs_ClearParts(void);
static void audiopairs_Deal(void);
static const Round *audiopairs_GetRound(void);
static int audiopairs_PickSound(void);
static int audiopairs_IsSoundUsed(int sound);
static int audiopairs_FindUnusedSound(void);
static void audiopairs_HideCards(void);
static void audiopairs_PlacePair(int sound);
static int audiopairs_PickCard(void);
static int audiopairs_FindFreeCard(void);
static void audiopairs_Timer(int position, intptr_t data);
static void audiopairs_LoseLife(void);
static int audiopairs_CompletePair(void);
static void audiopairs_StopTimer(void);
static int audiopairs_RemovePairPart(int side);
static void audiopairs_RemoveParts(int side, int count, int sound);
static int audiopairs_ClearStep(void);
static int audiopairs_CheckPair(void);
static int audiopairs_FindCards(int cardState, int *indices, int count);
static void audiopairs_Tick(void);

static const Rect livesRect = {300, 134, 369, 163};
static const Rect livesCaptionRect = {300, 124, 370, 139};
static const Rect scoreRect = {433, 134, 502, 163};
static const Rect scoreCaptionRect = {433, 124, 502, 139};
static const Rect titleRect = {243, 7, 563, 61};
static const int partCounts[SIDE_COUNT] = {PART_COUNT, PART_COUNT};
static const Round rounds[ROUND_COUNT] = {{1, 3}, {2, 4}, {3, 5}, {4, 6}, {5, 7}, {6, 8}, {7, 9}, {0, 10}};
static const int limits[HISCORE_LEVELS] = {2000, 6000, 10000, 14000};

static const Point pairPartPositions[PART_COUNT] = {{171, 476}, {197, 461}, {68, 396}, {6, 386}, {3, 417}, {28, 469},
    {85, 509}, {6, 375}, {191, 355}, {14, 344}, {7, 203}, {115, 109}, {30, 87}, {20, 90}};
static const Point levelPartPositions[PART_COUNT] = {{564, 504}, {559, 484}, {664, 498}, {733, 443}, {486, 333},
    {681, 112}, {622, 58}, {608, 84}, {608, 214}, {676, 94}, {699, 265}, {667, 286}, {683, 345}, {646, 101}};

static Point cardPositions[CARD_COUNT] = {{276, 177}, {333, 177}, {391, 177}, {447, 177}, {505, 177}, {272, 226},
    {332, 226}, {392, 226}, {451, 226}, {509, 226}, {271, 281}, {332, 281}, {392, 281}, {451, 281}, {510, 281},
    {271, 336}, {332, 336}, {392, 336}, {452, 336}, {511, 336}};
static const Point *partPositions[SIDE_COUNT] = {pairPartPositions, levelPartPositions};

static Anim left = {"left", 1, 1, 1, 0, 0, 0, 84, 0, 0, 14};
static Anim right = {"right", 1, 1, 1, 0, 0, 360, 0, 0, 0, 14};
static Anim lever = {"lever", 1, 1, 1, 0, 0, 560, 115};
static Anim money = {"money", 1, 1, 1, 0, 0, 234, 130, 0, 0, 25};
static Anim pig = {"pig", 0, 1, 1, 0, 0, 373, 519};
static Anim start = {"start", 1, 1, 1, 1, HOTSPOT_START, 556, 128, 0, 0, 50};
static Anim cardSound = {" ", 1};

static char *soundSets[SOUND_SET_COUNT] = {"sound", "music", "birds", "farm", "horn"};

Scene AUDIOPAIRS_scene = {SCENE_SUBGAME, "audiopairs", "house", "audiopairs:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, audiopairs_HandleEvent, 0};

static Anim livesLabel;
static Timer *timer;
static Anim parts[SIDE_COUNT][PART_COUNT];
static Anim livesCaption;
static Anim title;
static Anim scoreLabel;
static Anim scoreCaption;
static Font bigFont;
static Card cards[CARD_COUNT];
static int state;
static int score;
static int level;
static int lives;
static int shownParts[SIDE_COUNT];
static int revealTime;
static Font smallFont;

static char *audiopairs_GetSoundSet(void)
{
    return soundSets[level % SOUND_SET_COUNT];
}

static int audiopairs_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        audiopairs_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        audiopairs_End();
        break;
    case EVENT_MOUSE_DOWN:
        audiopairs_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        audiopairs_KeyPress(event->position);
        break;
    case EVENT_BUTTON_CLICK:
        audiopairs_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        audiopairs_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        audiopairs_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        audiopairs_Tick();
        break;
    }
    return 0;
}

static void audiopairs_Begin(intptr_t data)
{
    MUSIC_Stop();
    revealTime = 0;
    shownParts[SIDE_LEVELS] = 0;
    shownParts[SIDE_PAIRS] = 0;
    audiopairs_InitParts();
    audiopairs_InitCards();
    BUTTON_Init();
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&bigFont, "Amerigo BT_18_");
    LABEL_CreateText(&livesCaption, (Rect *)&livesCaptionRect, -11, &smallFont, LANGUAGE_GetText("audiopairs:LIFE"),
        ALIGN_CENTER);
    LABEL_CreateText(&scoreCaption, (Rect *)&scoreCaptionRect, -11, &smallFont, LANGUAGE_GetText("audiopairs:POINTS"),
        ALIGN_CENTER);
    LABEL_CreateInRect(&livesLabel, (Rect *)&livesRect, -10);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, -10);
    LABEL_CreateText(&title, (Rect *)&titleRect, -10, &bigFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    SCENE_AddAnim(&pig, -1, -1, -10);
    SCENE_AddAnim(&lever, -1, -1, 10);
    audiopairs_ShowAllCards(CARD_HIDDEN);
    audiopairs_AddParts(SIDE_PAIRS, PART_COUNT, 0);
    audiopairs_AddParts(SIDE_LEVELS, PART_COUNT, 0);
    audiopairs_SetState(STATE_IDLE);
    SCENE_PlayAnim(&start);
    revealTime = REVEAL_TIME;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        audiopairs_NewGame();
    }
}

static void audiopairs_InitParts(void)
{
    char *formats[SIDE_COUNT] = {"v%02d", "h%02d"};
    int side, i;

    for (side = 0; side < SIDE_COUNT; side++) {
        const Point *positions = partPositions[side];

        for (i = 0; i < partCounts[side]; i++) {
            Anim *part = &parts[side][i];

            sprintf(part->name, formats[side], i + 1);
            part->animated = 0;
            part->visible = 0;
            part->transparent = 1;
            part->flags = 0;
            part->hotspot = HOTSPOT_NONE;
            part->defaultX = positions[i].x;
            part->defaultY = positions[i].y;
        }
    }
}

static void audiopairs_InitCards(void)
{
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        const Point *position = &cardPositions[i];
        Card *card = &cards[i];

        card->used = 0;
        card->anim.animated = 0;
        card->anim.visible = 1;
        card->anim.transparent = 1;
        card->anim.flags = 0;
        card->anim.defaultX = position->x;
        card->anim.defaultY = position->y;
        card->anim.hotspot = HOTSPOT_CARD + i;
    }
}

static void audiopairs_AddParts(int side, int count, int sound)
{
    int i = shownParts[side];
    int end = MIN(shownParts[side] + count, partCounts[side]);

    if (i != end) {
        for (; i < end; i++)
            SCENE_AddAnim(&parts[side][i], -1, -1, i);
        shownParts[side] = end;
        if (sound)
            audiopairs_PlayPartSound("part", end - 1);
    }
}

static void audiopairs_PlayPartSound(char *name, int part)
{
    Anim anim = {" ", 1, 0, 0, 0};

    sprintf(anim.name, "%s%02d", name, part + 1);
    SCENE_PlayAnimClone(&anim);
}

static void audiopairs_SetState(int newState)
{
    switch (newState) {
    case STATE_CHECK:
        timer = EVENT_AddTimer(EVENT_GetTime() + revealTime, 0, 0);
        break;
    case STATE_CLEAR_MATCHES:
    case STATE_CLEAR_ALL:
        timer = EVENT_AddTimer(EVENT_GetTime() + STEP_TIME, STEP_TIME, 0);
        break;
    }
    state = newState;
}

static void audiopairs_ShowAllCards(int cardState)
{
    int i;

    for (i = 0; i < CARD_COUNT; i++)
        audiopairs_ShowCard(i, cardState);
}

static void audiopairs_ShowCard(int index, int cardState)
{
    Card *card = &cards[index];
    char *color;
    int row;

    card->state = cardState;
    if (SCENE_IsAdded(&card->anim))
        SCENE_RemoveAnim(&card->anim);
    switch (cardState) {
    case CARD_HIDDEN:
        color = "green";
        break;
    case CARD_OPEN:
        color = "yellow";
        break;
    case CARD_MATCHED:
        color = "red";
        break;
    case CARD_EMPTY:
        color = "black";
        break;
    }
    row = ARRAY_Divide(index, CARD_COLUMNS);
    sprintf(card->anim.name, "%s%d", color, row);
    SCENE_AddAnim(&card->anim, -1, -1, row);
    SCENE_SetAnimHotspot(&card->anim, HOTSPOT_RECT, 0, NULL);
}

static void audiopairs_NewGame(void)
{
    int playerLevel;

    GAME_SetInProgress(1);
    if (SCENE_IsAdded(&start))
        SCENE_RemoveAnim(&start);
    audiopairs_ResetScore();
    audiopairs_ResetLives();
    level = 0;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_GetPlayer(NULL, &playerLevel);
        level += playerLevel * 2;
    }
    audiopairs_SetState(STATE_CLEAR_ALL);
}

static void audiopairs_ResetLives(void)
{
    lives = LIFE_COUNT;
    audiopairs_UpdateLives();
}

static void audiopairs_UpdateLives(void)
{
    char text[12];

    sprintf(text, "%d", lives);
    LABEL_Print(&livesLabel, &bigFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void audiopairs_ResetScore(void)
{
    score = 0;
    audiopairs_UpdateScore();
}

static void audiopairs_UpdateScore(void)
{
    char text[12];

    sprintf(text, "%d", score);
    LABEL_Print(&scoreLabel, &bigFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void audiopairs_End(void)
{
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&bigFont);
    LABEL_Destroy(&livesCaption);
    LABEL_Destroy(&scoreCaption);
    LABEL_Destroy(&livesLabel);
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&title);
}

static void audiopairs_MouseDown(int hotspot, int x, int y)
{
    if (hotspot != HOTSPOT_START) {
        if (state == STATE_PICK && hotspot >= HOTSPOT_CARD && hotspot < HOTSPOT_CARD + CARD_COUNT)
            audiopairs_ClickCard(hotspot - HOTSPOT_CARD);
    } else {
        audiopairs_NewGame();
    }
}

static void audiopairs_ClickCard(int index)
{
    if (state == STATE_PICK) {
        int open = audiopairs_CountCards(CARD_OPEN);

        if ((cards[index].used && cards[index].state == CARD_HIDDEN) || open >= 2) {
            char *set = audiopairs_GetSoundSet();

            audiopairs_PlayCardSound(set, cards[index].sound);
            audiopairs_ShowCard(index, CARD_OPEN);
            if (++open >= 2)
                audiopairs_SetState(STATE_CHECK);
        }
    }
}

static void audiopairs_PlayCardSound(char *set, int sound)
{
    if (SCENE_IsAdded(&cardSound))
        SCENE_RemoveAnim(&cardSound);
    sprintf(cardSound.name, "%s%02d", set, sound + 1);
    SCENE_PlayAnim(&cardSound);
}

static int audiopairs_CountCards(int cardState)
{
    int count = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        if (cards[i].used && cards[i].state == cardState)
            count++;
    }
    return count;
}

static void audiopairs_KeyPress(int key)
{
}

static void audiopairs_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    }
}

static void audiopairs_AnimFinished(Anim *anim)
{
    if (anim == &cardSound) {
        SCENE_RemoveAnim(anim);
    } else if (anim == &money) {
        SCENE_RemoveAnim(anim);
        if (shownParts[SIDE_LEVELS] != PART_COUNT) {
            SCENE_RemoveAnim(&left);
            audiopairs_AddParts(SIDE_LEVELS, 1, 1);
            audiopairs_SetState(STATE_CLEAR_MATCHES);
        } else {
            SCENE_PlayAnim(&right);
        }
        lives += LEVEL_LIVES;
        audiopairs_UpdateLives();
    } else if (anim == &right) {
        SCENE_RemoveAnim(&left);
        SCENE_RemoveAnim(&right);
        audiopairs_ClearParts();
        audiopairs_SetState(STATE_PICK);
        audiopairs_Deal();
    } else if (anim == &left) {
        SCENE_PlayAnim(&money);
    }
}

static void audiopairs_ClearParts(void)
{
    int side, i;

    for (side = 0; side < SIDE_COUNT; side++) {
        for (i = 0; i < partCounts[side]; i++) {
            if (SCENE_IsAdded(&parts[side][i]))
                SCENE_RemoveAnim(&parts[side][i]);
        }
        shownParts[side] = 0;
    }
}

static void audiopairs_Deal(void)
{
    const Round *round;
    int i;

    audiopairs_HideCards();
    round = audiopairs_GetRound();
    for (i = 0; i < round->pairs; i++)
        audiopairs_PlacePair(audiopairs_PickSound());
    SCENE_StartAnim(&lever);
}

static const Round *audiopairs_GetRound(void)
{
    const Round *round;
    int i;

    for (i = 0; i < ROUND_COUNT; i++) {
        round = &rounds[i];
        if (level < round->levelLimit)
            break;
    }
    return round;
}

static int audiopairs_PickSound(void)
{
    int i;

    for (i = 0; i < RANDOM_TRIES; i++) {
        int sound = EVENT_Random(SOUND_COUNT);

        if (!audiopairs_IsSoundUsed(sound))
            return sound;
    }
    return audiopairs_FindUnusedSound();
}

static int audiopairs_IsSoundUsed(int sound)
{
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        if (cards[i].used && cards[i].sound == sound)
            return 1;
    }
    return 0;
}

static int audiopairs_FindUnusedSound(void)
{
    int sound;

    for (sound = 0; sound < SOUND_COUNT; sound++) {
        if (!audiopairs_IsSoundUsed(sound))
            return sound;
    }
    return -1;
}

static void audiopairs_HideCards(void)
{
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        cards[i].used = 0;
        audiopairs_ShowCard(i, CARD_EMPTY);
    }
}

static void audiopairs_PlacePair(int sound)
{
    int i;

    for (i = 0; i < 2; i++) {
        int index = audiopairs_PickCard();
        Card *card = &cards[index];

        card->used = 1;
        card->sound = sound;
        audiopairs_ShowCard(index, CARD_HIDDEN);
    }
}

static int audiopairs_PickCard(void)
{
    int i;

    for (i = 0; i < RANDOM_TRIES; i++) {
        int index = EVENT_Random(CARD_COUNT);

        if (!cards[index].used)
            return index;
    }
    return audiopairs_FindFreeCard();
}

static int audiopairs_FindFreeCard(void)
{
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        if (!cards[i].used)
            return i;
    }
    return -1;
}

static void audiopairs_Timer(int position, intptr_t data)
{
    switch (state) {
    case STATE_CHECK:
        if (audiopairs_CheckPair()) {
            if (!audiopairs_CompletePair() && !audiopairs_CountCards(CARD_HIDDEN)) {
                audiopairs_Deal();
                lives += ROUND_LIVES;
                audiopairs_UpdateLives();
            }
        } else {
            audiopairs_LoseLife();
        }
        break;
    case STATE_CLEAR_MATCHES:
    case STATE_CLEAR_ALL:
        if (!(state == STATE_CLEAR_MATCHES ? audiopairs_RemovePairPart(SIDE_PAIRS) : audiopairs_ClearStep())) {
            audiopairs_StopTimer();
            audiopairs_SetState(STATE_PICK);
            audiopairs_Deal();
        }
        break;
    }
}

static void audiopairs_LoseLife(void)
{
    lives--;
    audiopairs_UpdateLives();
    if (lives <= 0) {
        GAME_SetInProgress(0);
        audiopairs_SetState(STATE_IDLE);
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("audiopairs:ENDMESSAGE"), MSGDLG_OK);
        HISCORE_SubmitScore(NULL, score, (int *)limits, NULL);
        if (!TOURNAMENT_IsActive())
            SCENE_PlayAnim(&start);
    }
}

static int audiopairs_CompletePair(void)
{
    int done;

    score += PAIR_POINTS;
    audiopairs_UpdateScore();
    done = shownParts[SIDE_PAIRS] == PART_COUNT;
    if (done) {
        level++;
        score += lives * LIFE_POINTS;
        audiopairs_SetState(STATE_LEVEL_DONE);
        SCENE_PlayAnim(&left);
    } else {
        audiopairs_AddParts(SIDE_PAIRS, 1, 1);
    }
    return done;
}

static void audiopairs_StopTimer(void)
{
    EVENT_RemoveTimer(timer);
    timer = NULL;
}

static int audiopairs_RemovePairPart(int side)
{
    audiopairs_RemoveParts(side, 1, 1);
    return shownParts[side];
}

static void audiopairs_RemoveParts(int side, int count, int sound)
{
    int end = MAX(shownParts[side] - count, 0);
    int i;

    if (shownParts[side] != end) {
        for (i = shownParts[side] - 1; end <= i; i--) {
            if (SCENE_IsAdded(&parts[side][i]))
                SCENE_RemoveAnim(&parts[side][i]);
        }
        shownParts[side] = end;
        if (sound)
            audiopairs_PlayPartSound("part", end);
    }
}

static int audiopairs_ClearStep(void)
{
    audiopairs_RemoveParts(shownParts[SIDE_LEVELS] > 0, 1, 1);
    return shownParts[SIDE_PAIRS] + shownParts[SIDE_LEVELS];
}

static int audiopairs_CheckPair(void)
{
    int open[2];
    int match, cardState;

    audiopairs_FindCards(CARD_OPEN, open, 2);
    match = cards[open[0]].sound == cards[open[1]].sound;
    cardState = match ? CARD_MATCHED : CARD_HIDDEN;
    audiopairs_ShowCard(open[0], cardState);
    audiopairs_ShowCard(open[1], cardState);
    timer = NULL;
    audiopairs_SetState(STATE_PICK);
    return match;
}

static int audiopairs_FindCards(int cardState, int *indices, int count)
{
    int found = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        if (cards[i].used && cards[i].state == cardState) {
            if (found < count)
                indices[found] = i;
            found++;
        }
    }
    return found;
}

static void audiopairs_Tick(void)
{
}
