#include "games/hustle.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/animseq.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/player.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/progress.h"
#include "gui/slider.h"
#include "menus/tournament.h"

#define BUTTON_HELP 1
#define BUTTON_EXIT 2
#define BUTTON_BET 7
#define SLIDER_BET 0x15
#define HOTSPOT_FIRST_CUP 3
#define HOTSPOT_LAST_CUP 5
#define HOTSPOT_START 6
#define BARON 1
#define BARON_HOTSPOT 20
#define CUPS 3
#define MIDDLE_CUP 1
#define SHUFFLE_KINDS 11
#define SHUFFLES_MAX 16
#define SHUFFLE_QUEUE 20
#define DIFFICULTIES 13
#define DIFFICULTY_MAX 11
#define BET_STEPS 90
#define DECADE_STEPS 18
#define BET_HEIGHT 278
#define BET_BOTTOM 521
#define START_MONEY 100
#define MINIMUM_MONEY 10
#define TEXT_SIZE 32
#define CLOCK_SPEED (1.0f / 300000)
#define CLICK_SOUNDS 4
#define TIMER_INTERVAL 1000
#define SPACE_KEY ' '

enum {
    STATE_IDLE,
    STATE_BETTING,
    STATE_SHUFFLING,
    STATE_CHOOSING
};

typedef struct {
    int shuffles[SHUFFLES_MAX];
    int round;
    Anim *queue[SHUFFLE_QUEUE];
    Anim betLabel;
} Table;

static int hustle_HandleEvent(Event *event);
static void hustle_Begin(intptr_t data);
static void hustle_CreateControls(void);
static void hustle_End(void);
static void hustle_AnimFinished(Anim *anim);
static int hustle_IsInList(const Anim *anim, Anim *const *list, int count);
static void hustle_ShowMoney(int amount);
static int hustle_GetBetSteps(int amount);
static int hustle_GetBet(int step);
static void hustle_SetBetSteps(int steps);
static void hustle_ShowBet(int amount);
static void hustle_Start(void);
static int hustle_UpdateClock(void);
static void hustle_PlaySound(char *name, int count);
static void hustle_GameOver(int amount);
static void hustle_SliderChange(int hotspot, int value);
static void hustle_MouseDown(int hotspot, int x, int y);
static void hustle_Choose(int cup);
static int hustle_GetPeaCup(void);
static void hustle_Tick(int time, intptr_t data);
static void hustle_ButtonClick(int hotspot, int x, int y);
static void hustle_PlaceBet(void);
static void hustle_DrawShuffles(void);
static void hustle_PlayShuffles(void);

static const Rect betRect = {15, 529, 89, 546};
static const Rect moneyRect = {15, 559, 89, 576};

static const int frameRates[DIFFICULTIES] = {13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24, 26, 27};
static const int shuffleCounts[DIFFICULTIES] = {3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 17, 18};
static const int shuffleRanges[DIFFICULTIES] = {3, 4, 5, 6, 6, 7, 8, 9, 10, 11, 11, 11, 11};

/* Where each shuffle moves the cup at each position. */
static const int shuffleMoves[SHUFFLE_KINDS][CUPS] = {{1, 0, 2}, {0, 2, 1}, {2, 0, 1}, {1, 0, 2}, {2, 1, 0}, {2, 0, 1},
    {2, 0, 1}, {1, 0, 2}, {0, 2, 1}, {2, 1, 0}, {2, 1, 0}};

static int limits[] = {5000, 40000, 160000, 220000};

static Anim cupsAnim = {"cups", 0, 1, 1, 0, 0, 286, 334};
static Anim handAnim = {"hand_0", 1, 1, 1, 0, 0, 698, 309};
static Anim startAnim = {"start_0", 1, 1, 1, 0, 0, 693, 299};
static Anim clockAnim = {"clockloop", 1, 0, 0, 1};
static Anim shuffle0Anim = {"anim_b", 1, 1, 1, 0, 0, 225, 109, 0, 1};
static Anim shuffle1Anim = {"anim_e", 1, 1, 1, 0, 0, 243, 119, 0, 1};
static Anim shuffle2Anim = {"anim_a", 1, 1, 1, 0, 0, 232, 120, 0, 1};
static Anim shuffle3Anim = {"anim_c", 1, 1, 1, 0, 0, 224, 109, 0, 1};
static Anim shuffle4Anim = {"anim_d", 1, 1, 1, 0, 0, 236, 123, 0, 1};
static Anim shuffle5Anim = {"anim_f", 1, 1, 1, 0, 0, 242, 114, 0, 1};
static Anim shuffle6Anim = {"anim_g", 1, 1, 1, 0, 0, 187, 116, 0, 1};
static Anim shuffle7Anim = {"2g", 1, 1, 1, 0, 0, 180, -3, 0, 1};
static Anim shuffle8Anim = {"2b", 1, 1, 1, 0, 0, 233, 111, 0, 1};
static Anim shuffle9Anim = {"2a2", 1, 1, 1, 0, 0, 230, 121, 0, 1};
static Anim shuffle10Anim = {"2a", 1, 1, 1, 0, 0, 230, 121, 0, 1};

static Anim *shuffleAnims[] = {&shuffle0Anim, &shuffle1Anim, &shuffle2Anim, &shuffle3Anim, &shuffle4Anim, &shuffle5Anim,
    &shuffle6Anim, &shuffle7Anim, &shuffle8Anim, &shuffle9Anim, &shuffle10Anim};

static Anim introAnim = {"intro", 1, 1, 1, 0, 0, 190, 109, 0, 1};
static Anim intro2aAnim = {"intro2a", 1, 1, 1, 0, 0, 242, 107, 0, 1};
static Anim intro2bAnim = {"intro2b", 1, 1, 1, 0, 0, 236, 113, 0, 1};
static Anim intro3Anim = {"intro3", 1, 1, 1, 0, 0, 242, 107, 0, 1};
static Anim win1Anim = {"win1", 1, 1, 1, 0, 0, 192, 107, 0, 1};
static Anim win2Anim = {"win2", 1, 1, 1, 0, 0, 253, 107, 0, 1};
static Anim win3Anim = {"win3", 1, 1, 1, 0, 0, 212, 106, 0, 1};
static Anim lose1Anim = {"lose1", 1, 1, 1, 0, 0, 240, 106, 0, 1};
static Anim lose2Anim = {"lose2", 1, 1, 1, 0, 0, 232, 108, 0, 1};
static Anim lose3Anim = {"lose3", 1, 1, 1, 0, 0, 238, 104, 0, 1};
static Anim noits1Anim = {"noits1", 1, 1, 1, 0, 0, 246, 105, 0, 1};
static Anim noits2Anim = {"noits2", 1, 1, 1, 0, 0, 262, 106, 0, 1};
static Anim noits3Anim = {"noits3", 1, 1, 1, 0, 0, 262, 104, 0, 1};

static Anim *winAnims[CUPS] = {&win1Anim, &win2Anim, &win3Anim};
static Anim *loseAnims[CUPS] = {&lose1Anim, &lose2Anim, &lose3Anim};
static Anim *missedAnims[CUPS] = {&noits1Anim, &noits2Anim, &noits3Anim};

static Anim grin1Anim = {"em_bo1", 1, 1, 1, 0, 0, 262, 107};
static Anim grin2Anim = {"em_bo2", 1, 1, 1, 0, 0, 238, 107};
static Anim grin3Anim = {"em_bo3", 1, 1, 1, 0, 0, 262, 107};
static Anim grin4Anim = {"em_bo4", 1, 1, 1, 0, 0, 262, 107};
static Anim groomingAnim = {"grooming", 1, 1, 1, 0, 0, 230, 107};
static Anim lookAnim = {"look-00", 1, 1, 1, 0, 0, 262, 107};
static Anim bongoAnim = {"bongo", 1, 1, 1, 0, 0, 190, 107};

static Anim *stillAnims[] = {&grin1Anim, &grin4Anim, NULL};
static Anim *boredAnims[] = {&groomingAnim, &lookAnim, &grin2Anim, &grin3Anim, NULL};
static Anim *clickedAnims[] = {&bongoAnim, NULL};
Scene HUSTLE_scene = {SCENE_SUBGAME, "hustle", "intent", "hustle:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    hustle_HandleEvent, 0};

static int shuffleCount;
static Anim moneyLabel;
static Anim *reveal[CUPS];
static int minimumMoney;
static Progress *progress;
static int startTime;
static int level;
static int difficulty;
static int money;
static Table table;
static int clockRunning;
static int state;
static int bet;
static Font buttonFont;
static Font font;

static int hustle_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        hustle_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        hustle_End();
        break;
    case EVENT_TIMER:
        hustle_Tick(event->position, event->data);
        break;
    case EVENT_ANIM_FINISHED:
        hustle_AnimFinished((Anim *)event->data);
        break;
    case EVENT_KEY_PRESS:
        if (event->position == SPACE_KEY) {
            return 1;
        }
        break;
    case EVENT_MOUSE_DOWN:
        hustle_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        hustle_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_SLIDER_CHANGE:
        hustle_SliderChange(event->position, event->hotspot);
        break;
    }
    return 0;
}

static void hustle_Begin(intptr_t data)
{
    MUSIC_Play("subgame11", 0);
    minimumMoney = 0;
    BITFONT_Load(&font, "Amerigo BT_10_");
    BITFONT_Load(&buttonFont, "Amerigo BT_18_b");
    hustle_CreateControls();
    EVENT_AddTimer(EVENT_GetTime(), TIMER_INTERVAL, 0);
    state = STATE_IDLE;
    clockRunning = 0;
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(BARON, BARON_HOTSPOT);
    ANIMSEQ_SetSequence(BARON, stillAnims, ANIMSEQ_STILL);
    ANIMSEQ_SetSequence(BARON, boredAnims, ANIMSEQ_BORED);
    ANIMSEQ_SetSequence(BARON, clickedAnims, ANIMSEQ_CLICKED);
    ANIMSEQ_Reset();
    minimumMoney = MINIMUM_MONEY;
    SCENE_AddAnim(&startAnim, -1, -1, 0);
    SCENE_AddAnim(&cupsAnim, -1, -1, 10);
    SCENE_SetAnimHotspot(&cupsAnim, HOTSPOT_BITMAP, 0, PATH_Format("%s/hustle/bitmap/cupshs.bmp", PATH_resources));
    if (TOURNAMENT_IsActive()) {
        int playerLevel;

        TOURNAMENT_ShowPlayerReady();
        TOURNAMENT_GetPlayer(NULL, &playerLevel);
        SCENE_PlayAnim(&startAnim);
    }
}

static void hustle_CreateControls(void)
{
    BUTTON_Init();
    BUTTON_SetFont(&buttonFont);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    LABEL_CreateInRect(&table.betLabel, (Rect *)&betRect, 0);
    LABEL_CreateInRect(&moneyLabel, (Rect *)&moneyRect, 0);
    progress = PROGRESS_Create(12, 244, 0, "bar", 0, PROGRESS_VERTICAL);
    SLIDER_Init();
    SLIDER_Create(SLIDER_BET, 75, BET_BOTTOM - BET_HEIGHT, 15, BET_HEIGHT, "scroll", 0x11);
    SLIDER_SetRange(SLIDER_BET, 0, BET_STEPS);
    SLIDER_SetValue(SLIDER_BET, BET_STEPS);
}

static void hustle_End(void)
{
    PROGRESS_Destroy(progress);
    progress = NULL;
    LABEL_Destroy(&moneyLabel);
    LABEL_Destroy(&table.betLabel);
    PLAYER_SetFrameRate(-1);
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&buttonFont);
}

static void hustle_AnimFinished(Anim *anim)
{
    if (anim == &introAnim || anim == &intro2bAnim || (anim == &intro2aAnim && table.round > 6)) {
        PLAYER_SetFrameRate(frameRates[difficulty]);
    } else if (anim == &intro3Anim) {
        PLAYER_SetFrameRate(-1);
        state = STATE_CHOOSING;
    } else if (anim == &startAnim) {
        SCENE_RemoveAnim(anim);
        BUTTON_Create(BUTTON_BET, 693, 404, NULL, "bet_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
        hustle_Start();
    } else {
        int won = hustle_IsInList(anim, winAnims, CUPS);
        int lost = hustle_IsInList(anim, loseAnims, CUPS);
        int amount;

        if (!won && !lost) {
            return;
        }
        amount = money + (won ? bet : -bet);
        hustle_ShowMoney(amount);
        state = STATE_BETTING;
        if (amount < minimumMoney || !clockRunning) {
            hustle_GameOver(amount);
        }
    }
}

static int hustle_IsInList(const Anim *anim, Anim *const *list, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (list[i] == anim) {
            return 1;
        }
    }
    return 0;
}

static void hustle_ShowMoney(int amount)
{
    char text[TEXT_SIZE];
    int steps;
    int value;
    int step;

    money = amount;
    sprintf(text, "%d", amount);
    LABEL_Print(&moneyLabel, &font, text, 0x101);
    steps = hustle_GetBetSteps(amount);
    PROGRESS_SetValue(progress, steps * INVERSE(BET_STEPS));
    hustle_SetBetSteps(steps);
    value = SLIDER_GetValue(SLIDER_BET);
    step = SLIDER_GetRange(SLIDER_BET) - value;
    hustle_ShowBet(amount > 0 ? hustle_GetBet(step) : 0);
}

static int hustle_GetBetSteps(int amount)
{
    int decades[] = {MINIMUM_MONEY, 100, 1000, 10000, 100000};
    int i;
    int steps;

    if (amount <= MINIMUM_MONEY) {
        return 0;
    }
    for (i = LENGTH(decades) - 1; i > 0; i--) {
        if (decades[i] <= amount) {
            break;
        }
    }
    steps = (amount - decades[i]) / (decades[i] * 5 / 10) + i * DECADE_STEPS;
    return CLAMP(steps, 0, 100);
}

static int hustle_GetBet(int step)
{
    int decades[] = {1, 10, 100, 1000, 10000, 100000};

    step = CLAMP(step, 0, BET_STEPS);
    return decades[ANIMSEQ_Divide(step, DECADE_STEPS)] * (step % DECADE_STEPS + 2) * 5;
}

static void hustle_SetBetSteps(int steps)
{
    float value = (float)SLIDER_GetValue(SLIDER_BET);
    int oldRange = SLIDER_GetRange(SLIDER_BET);
    float ratio = oldRange ? value / oldRange : 0.0f;
    float range;
    int height;
    Unrounded fraction;

    SLIDER_Destroy(SLIDER_BET);
    steps = CLAMP(steps, 0, BET_STEPS);
    range = (float)steps;
    fraction = range * INVERSE(BET_STEPS);
    height = (int)(fraction * BET_HEIGHT);
    SLIDER_Create(SLIDER_BET, 75, BET_BOTTOM - height, 15, height, "scroll", 0x11);
    SLIDER_SetRange(SLIDER_BET, 0, steps);
    SLIDER_SetValue(SLIDER_BET, ROUNDF(range * ratio));
}

static void hustle_ShowBet(int amount)
{
    char text[TEXT_SIZE];

    sprintf(text, "%d", amount);
    LABEL_Print(&table.betLabel, &font, text, 0x101);
}

static void hustle_Start(void)
{
    startTime = EVENT_GetTime();
    clockRunning = 1;
    state = STATE_BETTING;
    level = 1;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_GetPlayer(NULL, &level);
    }
    table.round = 0;
    hustle_ShowMoney(START_MONEY);
    SLIDER_SetValue(SLIDER_BET, 0);
    hustle_UpdateClock();
    SCENE_PlayAnim(&clockAnim);
    GAME_SetInProgress(1);
}

static int hustle_UpdateClock(void)
{
    Player *player;
    float time;
    int frame;

    if (!SCENE_IsAdded(&handAnim)) {
        SCENE_AddAnim(&handAnim, -1, -1, -1);
    }
    player = handAnim.player;
    time = (EVENT_GetTime() - startTime) * (float)CLOCK_SPEED;
    frame = ROUNDF(PLAYER_GetFrameCount(player) * time) + 1;
    if (frame != PLAYER_GetFrame(player)) {
        PLAYER_ShowFrame(player, frame);
        SCENE_InvalidateAnim(&handAnim, NULL);
        hustle_PlaySound("click", CLICK_SOUNDS);
        if (time >= 1.0) {
            return 0;
        }
    }
    return 1;
}

static void hustle_PlaySound(char *name, int count)
{
    Anim sound = {"", 1, 0, 0, 0};

    sprintf(sound.name, "%s%d", name, EVENT_Random(count) + 1);
    SCENE_PlayAnimClone(&sound);
}

static void hustle_GameOver(int amount)
{
    char *message;

    state = STATE_IDLE;
    ANIMSEQ_Reset();
    if (!SCENE_IsAdded(&startAnim)) {
        SCENE_AddAnim(&startAnim, -1, -1, 0);
    }
    if (SCENE_IsAdded(&handAnim)) {
        SCENE_RemoveAnim(&handAnim);
    }
    if (SCENE_IsAdded(&clockAnim)) {
        SCENE_RemoveAnim(&clockAnim);
    }
    BUTTON_Destroy(BUTTON_BET);
    PLAYER_SetFrameRate(-1);
    GAME_SetInProgress(0);
    if (minimumMoney < amount) {
        message = LANGUAGE_GetText("hustle:TIMEOUT");
    } else {
        message = LANGUAGE_GetText("hustle:NOMONEY");
    }
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), message, MSGDLG_OK);
    HISCORE_SubmitScore(NULL, amount, limits, NULL);
}

static void hustle_SliderChange(int hotspot, int value)
{
    if (state == STATE_BETTING) {
        int position = SLIDER_GetValue(SLIDER_BET);

        hustle_ShowBet(hustle_GetBet(SLIDER_GetRange(SLIDER_BET) - position));
    }
}

static void hustle_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_FIRST_CUP:
    case HOTSPOT_FIRST_CUP + 1:
    case HOTSPOT_LAST_CUP:
        if (state == STATE_CHOOSING) {
            hustle_Choose(hotspot - HOTSPOT_FIRST_CUP);
        }
        break;
    case HOTSPOT_START:
        if (state == STATE_IDLE) {
            SCENE_PlayAnim(&startAnim);
        }
        break;
    }
}

static void hustle_Choose(int cup)
{
    int pea;

    memset(reveal, 0, sizeof(reveal));
    pea = hustle_GetPeaCup();
    if (cup != pea) {
        reveal[0] = loseAnims[cup];
        reveal[1] = missedAnims[pea];
    } else {
        reveal[0] = winAnims[pea];
    }
    ANIMSEQ_Play(reveal);
}

static int hustle_GetPeaCup(void)
{
    int cup = MIDDLE_CUP;
    int i;

    for (i = 0; i < shuffleCount; i++) {
        cup = shuffleMoves[table.shuffles[i]][cup];
    }
    return cup;
}

static void hustle_Tick(int time, intptr_t data)
{
    if (clockRunning) {
        clockRunning = hustle_UpdateClock();
        if (!clockRunning && state == STATE_BETTING) {
            hustle_GameOver(money);
        }
    }
}

static void hustle_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_BET:
        if (state == STATE_BETTING) {
            hustle_PlaceBet();
            hustle_DrawShuffles();
            hustle_PlayShuffles();
        }
        break;
    }
}

static void hustle_PlaceBet(void)
{
    int value = SLIDER_GetValue(SLIDER_BET);
    int step = SLIDER_GetRange(SLIDER_BET) - value;

    difficulty = CLAMP(level + step / 9, 0, DIFFICULTY_MAX);
    bet = hustle_GetBet(step);
    table.round++;
}

/* The longest rounds draw one shuffle more than there is room for, over the round number. */
static void hustle_DrawShuffles(void)
{
    int range;
    int i;

    shuffleCount = shuffleCounts[difficulty];
    range = shuffleRanges[difficulty];
    for (i = 0; i < shuffleCount; i++) {
        table.shuffles[i] = EVENT_Random(range);
    }
}

static void hustle_PlayShuffles(void)
{
    int first;
    int i;

    memset(table.queue, 0, sizeof(table.queue[0]) * (SHUFFLES_MAX + 1) - 1);
    if (table.round <= 2) {
        table.queue[0] = &introAnim;
        first = 1;
    } else {
        table.queue[0] = &intro2aAnim;
        if (table.round <= 6) {
            table.queue[1] = &intro2bAnim;
            first = 2;
        } else {
            first = 1;
        }
    }
    for (i = 0; i < shuffleCount; i++) {
        table.queue[first + i] = shuffleAnims[table.shuffles[i]];
    }
    table.queue[first + i] = &intro3Anim;
    ANIMSEQ_Play(table.queue);
    state = STATE_SHUFFLING;
}
