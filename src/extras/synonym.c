#include "extras/synonym.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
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
#include "engine/profile.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define BALL_COUNT 64
#define BALL_SIZE 40
#define RACK_BALL_SIZE 32
#define LENGTH_GROUPS 3
#define SHUFFLE_TRIES 5
#define KEY_SIZE 32
#define TEXT_SIZE 16
#define WORD_SIZE 64
#define MINUTE 60
#define ASKED_EPOCH 15120000
#define DEFAULT_TOTAL_TIME 40000
#define DEFAULT_WORDS 15
#define DEFAULT_WORD_TIME 10000
#define RISE_INTERVAL 133
#define RISE_SPEED 300.0f
#define FALL_SPEED 400.0f
#define RISE_START 518.0f
#define FALL_END 361.0f
#define LEFT_END 156.0f
#define UI_Z 10
#define OVERLAY_Z 25
#define BUTTON_Z 26
#define DRAGGED_Z 30
#define DROPPED_Z 20
#define START_Z 50
#define BALL_HOTSPOT 100

enum {
    HOTSPOT_START = 1,
    HOTSPOT_PASS,
    HOTSPOT_HELP,
    HOTSPOT_EXIT,
    HOTSPOT_SHUFFLE,
    HOTSPOT_HINT
};

enum {
    STATE_IDLE,
    STATE_GUESSING,
    STATE_RISING,
    STATE_FALLING,
    STATE_WAITING
};

enum {
    DATA_ASKED
};

typedef struct {
    int id;
    unsigned int asked;
    char *word;
    char *clue;
    int length;
    int level;
    float weight;
} Word;

typedef struct {
    int minLength[LENGTH_GROUPS];
    int maxLength[LENGTH_GROUPS];
    int wordsToPass;
    int hintTime;
    int hints;
    int totalTime;
    int basePoints;
    int secondPoints;
    int first[LENGTH_GROUPS];
    int count[LENGTH_GROUPS];
} Level;

typedef struct {
    float x;
    float y;
} Position;

static int synonym_HandleEvent(Event *event);
static void synonym_Begin(intptr_t data);
static void synonym_Start(void);
static void synonym_StartLevel(int number);
static int synonym_SetProgress(Anim *anim, float value);
static Level *synonym_GetLevel(void);
static int synonym_SortWords(Level *level);
static int synonym_CompareWeights(const void *left, const void *right);
static void synonym_PrintScore(void);
static void synonym_NextWord(void);
static void synonym_SetState(int value);
static Word *synonym_GetWord(void);
static unsigned int synonym_GetTime(void);
static void synonym_PrepareBalls(Word *item);
static void synonym_ShuffleWord(Word *item);
static void synonym_ShuffleOrder(int *order, int count);
static int synonym_IsSpelled(Word *item);
static void synonym_RemoveBalls(void);
static void synonym_CreateControls(void);
static void synonym_Load(void);
static int synonym_CompareWords(const void *left, const void *right);
static void synonym_FindLevels(int *groups);
static void synonym_FindWords(int *groups, Level *level);
static void synonym_End(void);
static void synonym_DestroyControls(void);
static void synonym_Unload(void);
static void synonym_MouseDown(int hotspot, int x, int y);
static Anim *synonym_GetBall(int hotspot);
static int synonym_GetBallIndex(int hotspot);
static int synonym_FindPlaced(Anim *ball);
static int synonym_IsHinted(Anim *ball);
static int synonym_GetFreeRange(int *first, int *end);
static void synonym_ShowLarge(Anim *ball);
static void synonym_Layout(void);
static void synonym_GetAnswerRect(Rect *rect, int whole);
static void synonym_Drop(int hotspot, int x, int y, Anim *ball, intptr_t data);
static void synonym_GetRackPosition(Anim *ball, Point *position);
static int synonym_FindRackSlot(int hotspot);
static int synonym_GetInsertIndex(int x, int y);
static void synonym_ShowSmall(Anim *ball);
static int synonym_CheckAnswer(void);
static void synonym_AwardWord(Word *item);
static int synonym_IsCorrect(void);
static void synonym_KeepPositions(void);
static void synonym_ButtonClick(int hotspot, int x, int y);
static void synonym_PlayRandomSound(char *format, int count);
static void synonym_Pass(void);
static int synonym_Hint(void);
static void synonym_RemoveHinted(void);
static void synonym_Shuffle(void);
static void synonym_AnimFinished(Anim *anim);
static void synonym_CopyClue(char *source, char *dest);
static int synonym_CountParts(char *source);
static void synonym_GameOver(void);
static void synonym_Tick(void);
static void synonym_EndWord(void);
static int synonym_CountLevelWords(Level *level);
static int synonym_IsLevelDone(void);
static void synonym_AwardLevel(void);
static int synonym_RaiseBalls(int time, float elapsed);
static int synonym_FallBalls(int time, float elapsed);
static int synonym_UpdateClock(int time);
static void synonym_EnablePass(int time);
static Unrounded synonym_Noise(float low, float high);
static int synonym_CountKeys(Ini *source, char *section, char *format);
static void synonym_PlaySound(char *name);

static Anim correctBar = {"correct", 1, 1, 1, 0, 0, 434, 361};
static Anim clockHand = {"clock", 1, 1, 1, 0, 0, 241, 110};
static Anim timeBar = {"time", 1, 1, 1, 0, 0, 160, 362};
static Anim startAnim = {"start", 0, 1, 1, 0, HOTSPOT_START, 281, 114};
static Anim chainAnim = {"chain", 1, 1, 1, 1, 0, 139, 339, 0, 0, 10};
static Anim leftOverlay = {"overlayleft", 0, 1, 1, 0, 0, 145, 224};
static Anim rightOverlay = {"overlayright", 0, 1, 1, 0, 0, 505, 224};
static Anim funnelOverlay = {"overlayfunnel", 0, 1, 1, 0, 0, 547, 318};
static Anim hintAnim = {"hint", 0, 1, 1, 0, 0, 11, 431};
static Anim passAnim = {"pass", 0, 1, 1, 0, 0, 559, 432};
static Anim ringAnim = {"clockring", 1, 1, 1, 0, 0, 195, 97, 0, 0, 10};
static Anim firstStartAnim = {"ballstart1", 1, 1, 1, 0, 0, 106, 103, 0, 0, 10};
static Anim secondStartAnim = {"ballstart2", 1, 1, 1, 0, 0, 106, 103, 0, 0, 10};
static Anim blankAnim = {"..\\..\\common\\animation\\blank1", 1};

Scene SYNONYM_scene = {SCENE_SUBGAME, "synonym", "sceneindex", "synonym:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, synonym_HandleEvent, 0};

static const Rect clueRect = {187, 166, 508, 203};
static const Rect rackRect = {188, 228, 509, 260};
static const Rect answerRect = {110, 276, 543, 366};
static const Rect pointsCaptionRect = {295, 372, 388, 384};
static const Rect scoreRect = {295, 384, 388, 417};
static const Rect levelCaptionRect = {295, 417, 388, 436};
static const Rect levelRect = {295, 417, 388, 436};
static const int scoreLimits[HISCORE_LEVELS] = {2500, 5000, 10000, 20000};

static Font font;
static Font clueFont;
static int placedCount;
static Level *levels;
static int wordIndex;
static int correctCount;
static int levelHints;
static int letterOrder[BALL_COUNT];
static Anim clueLabel;
static int wordCount;
static int state;
static Anim levelLabel;
static Anim pointsCaption;
static int lastTick;
static int score;
static int levelStart;
static int levelCount;
static Anim *placed[BALL_COUNT];
static Word *words;
static Word **wordOrder;
static int stateTime;
static Font scoreFont;
static Position positions[BALL_COUNT];
static int hintsUsed;
static Anim levelCaption;
static int currentLevel;
static Anim scoreLabel;
static Ini *ini;
static Anim balls[BALL_COUNT];

static int synonym_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        synonym_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        synonym_End();
        break;
    case EVENT_MOUSE_DOWN:
        synonym_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        synonym_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DROP:
        synonym_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
        break;
    case EVENT_ANIM_FINISHED:
        synonym_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TICK:
        synonym_Tick();
        break;
    }
    return 0;
}

static void synonym_Begin(intptr_t data)
{
    MUSIC_Play("subgame21", 0);
    synonym_CreateControls();
    synonym_Load();
    state = STATE_IDLE;
    lastTick = EVENT_GetTime();
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        synonym_Start();
    } else {
        SCENE_AddAnim(&startAnim, -1, -1, START_Z);
    }
}

static void synonym_Start(void)
{
    int level = 0;

    GAME_SetInProgress(1);
    if (SCENE_IsAdded(&startAnim))
        SCENE_RemoveAnim(&startAnim);
    hintsUsed = 0;
    levelHints = 0;
    score = 0;
    synonym_PrintScore();
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_GetPlayer(NULL, &level);
        level *= 2;
    }
    synonym_StartLevel(level);
    synonym_NextWord();
}

static void synonym_StartLevel(int number)
{
    char text[TEXT_SIZE];

    currentLevel = number;
    synonym_SortWords(synonym_GetLevel());
    sprintf(text, "%d", number + 1);
    LABEL_Print(&levelLabel, &font, text, ALIGN_RIGHT | ALIGN_MIDDLE);
    wordIndex = 0;
    correctCount = 0;
    levelHints = 0;
    levelStart = EVENT_GetTime();
    synonym_SetProgress(&correctBar, 0);
    synonym_SetProgress(&timeBar, 1.0f);
    synonym_SetProgress(&clockHand, 1.0f);
}

static int synonym_SetProgress(Anim *anim, float value)
{
    Player *player;
    int count;
    int frame;

    value = CLAMP(value, 0.0f, 1.0f);
    player = anim->player;
    count = PLAYER_GetFrameCount(player);
    frame = ROUNDF((count - 1) * value);
    frame = CLAMP(frame, 1, count);
    if (frame != PLAYER_GetFrame(player)) {
        PLAYER_ShowFrame(player, frame);
        SCENE_InvalidateAnim(anim, NULL);
        return 1;
    }
    return 0;
}

static Level *synonym_GetLevel(void)
{
    return &levels[CLAMP(currentLevel, 0, levelCount - 1)];
}

static int synonym_SortWords(Level *level)
{
    float low, high;
    int count = 0;
    int i;

    memset(wordOrder, 0, wordCount * sizeof(wordOrder[0]));
    for (i = 0; i < LENGTH_GROUPS; i++) {
        Word *item = &words[level->first[i]];
        Word *end = &item[level->count[i]];

        for (; item < end; item++) {
            item->weight = (float)item->asked;
            wordOrder[count++] = item;
        }
    }
    qsort(wordOrder, count, sizeof(wordOrder[0]), synonym_CompareWeights);
    low = wordOrder[0]->weight;
    high = wordOrder[count - 1]->weight;
    for (i = 0; i < count; i++)
        wordOrder[i]->weight += synonym_Noise(low, high);
    qsort(wordOrder, count, sizeof(wordOrder[0]), synonym_CompareWeights);
    return count;
}

static int synonym_CompareWeights(const void *left, const void *right)
{
    float a = (*(Word **)left)->weight;
    float b = (*(Word **)right)->weight;

    if (a == b)
        return 0;
    if (a < b)
        return -1;
    return 1;
}

static void synonym_PrintScore(void)
{
    char text[TEXT_SIZE];

    sprintf(text, "%d", score);
    LABEL_Print(&scoreLabel, &scoreFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void synonym_NextWord(void)
{
    Word *item = synonym_GetWord();

    item->asked = synonym_GetTime();
    hintsUsed = 0;
    LABEL_Clear(&clueLabel);
    LABEL_Invalidate(&clueLabel);
    BUTTON_SetState(HOTSPOT_PASS, BUTTON_DISABLED);
    synonym_PrepareBalls(item);
    synonym_SetState(STATE_WAITING);
    SCENE_PlayAnim(&firstStartAnim);
}

static void synonym_SetState(int value)
{
    stateTime = EVENT_GetTime();
    state = value;
}

static Word *synonym_GetWord(void)
{
    synonym_GetLevel();
    return wordOrder[wordIndex];
}

static unsigned int synonym_GetTime(void)
{
    return (unsigned int)EVENT_GetDate(NULL, NULL) / MINUTE - ASKED_EPOCH;
}

static void synonym_PrepareBalls(Word *item)
{
    int i;

    synonym_RemoveBalls();
    synonym_ShuffleWord(item);
    for (i = 0; i < item->length; i++) {
        Anim *ball = &balls[i];

        ball->visible = 1;
        ball->animated = 0;
        ball->transparent = 1;
        ball->hotspot = BALL_HOTSPOT + i;
    }
}

static void synonym_ShuffleWord(Word *item)
{
    int i;

    for (i = 0; i < SHUFFLE_TRIES; i++) {
        synonym_ShuffleOrder(letterOrder, item->length);
        if (!synonym_IsSpelled(item))
            break;
    }
}

static void synonym_ShuffleOrder(int *order, int count)
{
    int items[BALL_COUNT];
    int length = count;
    int i;

    for (i = 0; i < count; i++)
        items[i] = i;
    for (i = 0; i < length; i++) {
        int index = EVENT_Random(count);

        order[i] = items[index];
        count = ARRAY_Remove(items, count, sizeof(items[0]), index);
    }
}

static int synonym_IsSpelled(Word *item)
{
    char text[WORD_SIZE] = {0};
    int i;

    for (i = 0; i < item->length; i++)
        text[i] = item->word[letterOrder[i]];
    return !strncmp(item->word, text, item->length);
}

static void synonym_RemoveBalls(void)
{
    int i;

    for (i = 0; i < BALL_COUNT; i++) {
        if (SCENE_IsAdded(&balls[i]))
            SCENE_RemoveAnim(&balls[i]);
    }
    placedCount = 0;
}

static void synonym_CreateControls(void)
{
    BITFONT_Load(&clueFont, "Arial_23_b");
    BITFONT_Load(&scoreFont, "Amerigo BT_14_");
    BITFONT_Load(&font, "Amerigo BT_10_");
    LABEL_CreateText(&pointsCaption, (Rect *)&pointsCaptionRect, UI_Z, &font, LANGUAGE_GetText("synonym:POINTS"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&levelCaption, (Rect *)&levelCaptionRect, UI_Z, &font, LANGUAGE_GetText("synonym:LEVEL"),
        ALIGN_MIDDLE);
    LABEL_CreateInRect(&levelLabel, (Rect *)&levelRect, UI_Z);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, UI_Z);
    LABEL_CreateInRect(&clueLabel, (Rect *)&clueRect, UI_Z);
    BUTTON_Init();
    BUTTON_SetZ(BUTTON_Z);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_PASS, 546, 397, "pass_0", "pass_1", "pass_2", NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_HINT, 38, 395, "hint_0", "hint_1", "hint_2", NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_SHUFFLE, 94, 222, "shuffle_0", "shuffle_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    SCENE_AddAnim(&hintAnim, -1, -1, UI_Z);
    SCENE_AddAnim(&passAnim, -1, -1, UI_Z);
    SCENE_AddAnim(&correctBar, -1, -1, UI_Z);
    SCENE_AddAnim(&timeBar, -1, -1, UI_Z);
    SCENE_AddAnim(&clockHand, -1, -1, UI_Z);
    SCENE_AddAnim(&leftOverlay, -1, -1, OVERLAY_Z);
    SCENE_AddAnim(&rightOverlay, -1, -1, OVERLAY_Z);
    SCENE_AddAnim(&funnelOverlay, -1, -1, OVERLAY_Z);
}

static void synonym_Load(void)
{
    char key[KEY_SIZE];
    int groups[2 * LENGTH_GROUPS];
    Ini *levelIni;
    unsigned int *asked;
    int i;

    ini = INI_Load(SCENE_GetPath("synonym.ini"));
    wordCount = synonym_CountKeys(ini, "dictionary", "word%d");
    words = malloc(wordCount * sizeof(words[0]));
    wordOrder = malloc(wordCount * sizeof(wordOrder[0]));
    {
        int size = wordCount * sizeof(asked[0]);

        asked = malloc(size);
        memset(asked, 0, size);
        PROFILE_GetSectionData(DATA_ASKED, asked, size);
    }
    for (i = 0; i < wordCount; i++) {
        Word *item = &words[i];

        item->id = i;
        item->asked = asked[i];
        sprintf(key, "word%d", i);
        item->word = INI_GetString(ini, "dictionary", key, NULL);
        item->length = strlen(item->word);
        sprintf(key, "synonym%d", i);
        item->clue = INI_GetString(ini, "dictionary", key, NULL);
        sprintf(key, "level%d", i);
        item->level = INI_GetInt(ini, "dictionary", key, 0);
    }
    free(asked);
    qsort(words, wordCount, sizeof(words[0]), synonym_CompareWords);
    levelIni = INI_Load(SCENE_GetPath("level.ini"));
    levelCount = synonym_CountKeys(levelIni, "level", "%d_totaltime");
    synonym_FindLevels(groups);
    levels = malloc(levelCount * sizeof(levels[0]));
    for (i = 0; i < levelCount; i++) {
        Level *level = &levels[i];
        int group;

        sprintf(key, "%d_totaltime", i);
        level->totalTime = INI_GetInt(levelIni, "level", key, DEFAULT_TOTAL_TIME);
        for (group = 0; group < LENGTH_GROUPS; group++) {
            sprintf(key, "%d_minlength_%d", i, group);
            level->minLength[group] = INI_GetInt(levelIni, "level", key, 0);
            sprintf(key, "%d_maxlength_%d", i, group);
            level->maxLength[group] = INI_GetInt(levelIni, "level", key, 0);
        }
        sprintf(key, "%d_numcorrect", i);
        level->wordsToPass = INI_GetInt(levelIni, "level", key, DEFAULT_WORDS);
        sprintf(key, "%d_wordtime", i);
        level->hintTime = INI_GetInt(levelIni, "level", key, DEFAULT_WORD_TIME);
        sprintf(key, "%d_hintcount", i);
        level->hints = INI_GetInt(levelIni, "level", key, 0);
        sprintf(key, "%d_basepoints", i);
        level->basePoints = INI_GetInt(levelIni, "level", key, 0);
        sprintf(key, "%d_secpoints", i);
        level->secondPoints = INI_GetInt(levelIni, "level", key, 0);
        synonym_FindWords(groups, level);
    }
    INI_Free(levelIni);
}

static int synonym_CompareWords(const void *left, const void *right)
{
    const Word *a = left;
    const Word *b = right;
    int difference = a->level - b->level;

    if (difference)
        return difference;
    difference = a->length - b->length;
    if (difference)
        return difference;
    return strcmp(a->word, b->word);
}

/* groups holds where each level of words starts, and then how many words it has */
static void synonym_FindLevels(int *groups)
{
    int i;

    groups[0] = 0;
    for (i = 0; i < wordCount; i++) {
        if (words[i].level > 0)
            break;
    }
    groups[1] = i;
    groups[3] = groups[1] - groups[0];
    for (; i < wordCount; i++) {
        if (words[i].level > 1)
            break;
    }
    groups[2] = i;
    groups[4] = groups[2] - groups[1];
    for (; i < wordCount; i++) {
        if (words[i].level > 2)
            break;
    }
    groups[3] = i;
    groups[5] = groups[3] - groups[2];
}

static void synonym_FindWords(int *groups, Level *level)
{
    int i;

    for (i = 0; i < LENGTH_GROUPS; i++) {
        int index = groups[i];
        int end = index + groups[LENGTH_GROUPS + i];

        for (; index < end; index++) {
            if (level->minLength[i] <= words[index].length)
                break;
        }
        level->first[i] = index;
        for (; index < end; index++) {
            if (level->maxLength[i] < words[index].length)
                break;
        }
        level->count[i] = index - level->first[i];
    }
}

static void synonym_End(void)
{
    synonym_Unload();
    synonym_DestroyControls();
}

static void synonym_DestroyControls(void)
{
    DRAW_DestroyFont(&clueFont);
    DRAW_DestroyFont(&scoreFont);
    DRAW_DestroyFont(&font);
    LABEL_Destroy(&clueLabel);
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&levelLabel);
    LABEL_Destroy(&pointsCaption);
    LABEL_Destroy(&levelCaption);
}

static void synonym_Unload(void)
{
    int size = wordCount * sizeof(int);
    unsigned int *asked = malloc(size);
    int i;

    for (i = 0; i < wordCount; i++)
        asked[words[i].id] = words[i].asked;
    PROFILE_SetSectionData(DATA_ASKED, asked, size);
    free(asked);
    INI_Free(ini);
    ini = NULL;
    free(words);
    free(wordOrder);
    words = NULL;
    wordOrder = NULL;
    wordCount = 0;
    free(levels);
    levels = NULL;
    levelCount = 0;
}

static void synonym_MouseDown(int hotspot, int x, int y)
{
    if (hotspot == HOTSPOT_START) {
        synonym_Start();
    } else if (state == STATE_GUESSING) {
        Anim *ball = synonym_GetBall(hotspot);

        if (ball && !synonym_IsHinted(ball)) {
            int index;

            synonym_ShowLarge(ball);
            EVENT_BeginDrag(ball, 0);
            SCENE_SetAnimZ(ball, DRAGGED_Z);
            index = synonym_FindPlaced(ball);
            if (index >= 0) {
                placedCount = ARRAY_Remove(placed, placedCount, sizeof(placed[0]), index);
                synonym_Layout();
            }
        }
    }
}

static Anim *synonym_GetBall(int hotspot)
{
    if (synonym_GetBallIndex(hotspot) >= 0) {
        Word *item = synonym_GetWord();
        int i;

        for (i = 0; i < item->length; i++) {
            Anim *ball = &balls[i];

            if (ball->hotspot == hotspot)
                return ball;
        }
    }
    return NULL;
}

static int synonym_GetBallIndex(int hotspot)
{
    hotspot -= BALL_HOTSPOT;
    if (hotspot >= 0 && hotspot < BALL_COUNT)
        return hotspot;
    return -1;
}

static int synonym_FindPlaced(Anim *ball)
{
    int i;

    for (i = 0; i < placedCount; i++) {
        if (placed[i] == ball)
            return i;
    }
    return -1;
}

static int synonym_IsHinted(Anim *ball)
{
    Word *item = synonym_GetWord();
    int first, end;
    int i;

    synonym_GetFreeRange(&first, &end);
    for (i = 0; i < first; i++) {
        if (&balls[i] == ball)
            return 1;
    }
    for (i = end; i < item->length; i++) {
        if (&balls[i] == ball)
            return 1;
    }
    return 0;
}

/* The hints fix letters at both ends of the word; this gives the part between them */
static int synonym_GetFreeRange(int *first, int *end)
{
    Word *item = synonym_GetWord();

    int half = hintsUsed / 2;

    *first = half + hintsUsed % 2;
    *end = item->length - half;
    return *end - *first;
}

static void synonym_ShowLarge(Anim *ball)
{
    Word *item = synonym_GetWord();
    char name[WORD_SIZE];

    int index = synonym_GetBallIndex(ball->hotspot);

    sprintf(name, "large_%c", item->word[index]);
    if (SCENE_IsAdded(ball)) {
        if (!strcmp(ball->name, name))
            return;
        SCENE_RemoveAnim(ball);
    }
    strcpy(ball->name, name);
    SCENE_AddAnim(ball, ball->x, ball->y, ball->z);
}

static void synonym_Layout(void)
{
    Rect rect;
    int first, end;
    int x, y;
    Word *item;
    int i;

    synonym_GetAnswerRect(&rect, 1);
    synonym_GetFreeRange(&first, &end);
    item = synonym_GetWord();
    for (i = 0; i < first; i++) {
        synonym_ShowLarge(&balls[i]);
        SCENE_MoveAnim(&balls[i], rect.left + i * BALL_SIZE, rect.top);
    }
    for (i = end; i < item->length; i++) {
        synonym_ShowLarge(&balls[i]);
        SCENE_MoveAnim(&balls[i], rect.left + i * BALL_SIZE, rect.top);
    }
    synonym_GetAnswerRect(&rect, 0);
    RECT_Align(&x, &y, placedCount * BALL_SIZE, BALL_SIZE, &rect, ALIGN_CENTER | ALIGN_MIDDLE);
    for (i = 0; i < placedCount; i++) {
        synonym_ShowLarge(placed[i]);
        SCENE_MoveAnim(placed[i], x, y);
        x += BALL_SIZE;
    }
}

static void synonym_GetAnswerRect(Rect *rect, int whole)
{
    Word *item = synonym_GetWord();
    int width = item->length * BALL_SIZE;
    Point position;
    int first, end;

    RECT_Align(&position.x, &position.y, width, BALL_SIZE, (Rect *)&answerRect, ALIGN_CENTER | ALIGN_MIDDLE);
    RECT_Make(rect, position.x, position.y, width, BALL_SIZE);
    if (!whole) {
        synonym_GetFreeRange(&first, &end);
        rect->left += first * BALL_SIZE;
        rect->right += (end - item->length) * BALL_SIZE;
    }
}

static void synonym_Drop(int hotspot, int x, int y, Anim *ball, intptr_t data)
{
    SCENE_SetAnimZ(ball, DROPPED_Z);
    if (!RECT_Contains(x, y, (Rect *)&answerRect)) {
        Point position;

        synonym_GetRackPosition(ball, &position);
        synonym_ShowSmall(ball);
        SCENE_MoveAnim(ball, position.x, position.y);
        synonym_PlaySound("sndmiss");
    } else {
        int index = synonym_GetInsertIndex(x, y);

        placedCount = ARRAY_Insert(placed, placedCount, sizeof(placed[0]), index, &ball);
        synonym_Layout();
        if (state == STATE_GUESSING)
            synonym_CheckAnswer();
    }
}

static void synonym_GetRackPosition(Anim *ball, Point *position)
{
    Word *item = synonym_GetWord();
    int slot = synonym_FindRackSlot(ball->hotspot);

    RECT_Align(&position->x, &position->y, item->length * RACK_BALL_SIZE, RACK_BALL_SIZE, (Rect *)&rackRect,
        ALIGN_CENTER | ALIGN_MIDDLE);
    position->x += slot * RACK_BALL_SIZE;
}

static int synonym_FindRackSlot(int hotspot)
{
    Word *item = synonym_GetWord();
    int i;

    hotspot -= BALL_HOTSPOT;
    for (i = 0; i < item->length; i++) {
        if (letterOrder[i] == hotspot)
            return i;
    }
    return -1;
}

static int synonym_GetInsertIndex(int x, int y)
{
    Rect rect;
    int left, top;
    int index;

    synonym_GetAnswerRect(&rect, 0);
    RECT_Align(&left, &top, placedCount * BALL_SIZE, BALL_SIZE, &rect, ALIGN_CENTER | ALIGN_MIDDLE);
    index = ROUNDF((x - left) * INVERSE((float)BALL_SIZE));
    return CLAMP(index, 0, placedCount);
}

static void synonym_ShowSmall(Anim *ball)
{
    Word *item = synonym_GetWord();
    char name[WORD_SIZE];
    int index;

    index = synonym_GetBallIndex(ball->hotspot);
    sprintf(name, "small_%c", item->word[index]);
    if (SCENE_IsAdded(ball)) {
        if (!strcmp(ball->name, name))
            return;
        SCENE_RemoveAnim(ball);
    }
    strcpy(ball->name, name);
    SCENE_AddAnim(ball, ball->x, ball->y, ball->z);
}

static int synonym_CheckAnswer(void)
{
    Word *item = synonym_GetWord();
    int first, end;

    if (placedCount != synonym_GetFreeRange(&first, &end)) {
        synonym_PlaySound("sndclick");
        return 0;
    }
    if (!synonym_IsCorrect()) {
        synonym_PlaySound("sndwrong");
        return 0;
    }
    synonym_PlaySound("sndcorrect");
    synonym_AwardWord(item);
    synonym_KeepPositions();
    synonym_SetState(STATE_WAITING);
    SCENE_PlayAnim(&blankAnim);
    return 1;
}

static void synonym_AwardWord(Word *item)
{
    Level *level = synonym_GetLevel();

    score += level->basePoints * item->length / (1 << hintsUsed);
    correctCount++;
    synonym_PrintScore();
    synonym_SetProgress(&correctBar, (float)correctCount / level->wordsToPass);
}

static int synonym_IsCorrect(void)
{
    Word *item = synonym_GetWord();
    char text[WORD_SIZE] = {0};
    int first, end;
    int count;
    int i;

    count = synonym_GetFreeRange(&first, &end);
    if (count != placedCount)
        return 0;
    for (i = 0; i < count; i++)
        text[i] = item->word[synonym_GetBallIndex(placed[i]->hotspot)];
    return !strncmp(item->word + first, text, count);
}

static void synonym_KeepPositions(void)
{
    Word *item = synonym_GetWord();
    int i;

    for (i = 0; i < item->length; i++) {
        Anim *ball = &balls[i];
        Position *position = &positions[i];

        position->x = (float)ball->x;
        position->y = (float)ball->y;
    }
}

static void synonym_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    case HOTSPOT_SHUFFLE:
        synonym_Shuffle();
        break;
    case HOTSPOT_PASS:
        synonym_PlayRandomSound("sndbutton%d", 2);
        synonym_Pass();
        break;
    case HOTSPOT_HINT:
        if (synonym_Hint())
            synonym_PlayRandomSound("sndbutton%d", 2);
        else
            synonym_PlaySound("sndnohint");
        break;
    }
}

static void synonym_PlayRandomSound(char *format, int count)
{
    char name[WORD_SIZE];

    sprintf(name, format, EVENT_Random(count) + 1);
    synonym_PlaySound(name);
}

static void synonym_Pass(void)
{
    if (state == STATE_GUESSING) {
        int first, end;
        int count;
        int i;

        count = synonym_GetFreeRange(&first, &end);
        if (count > 0) {
            for (i = 0; i < count; i++)
                placed[i] = &balls[first + i];
        }
        placedCount = count;
        synonym_Layout();
        synonym_KeepPositions();
        synonym_SetState(STATE_WAITING);
        SCENE_PlayAnim(&blankAnim);
    }
}

static int synonym_Hint(void)
{
    Level *level;
    Word *item;

    if (state != STATE_GUESSING)
        return 0;
    level = synonym_GetLevel();
    if (level->hints <= hintsUsed)
        return 0;
    item = synonym_GetWord();
    if (item->length <= hintsUsed + 1)
        return 0;
    hintsUsed++;
    synonym_RemoveHinted();
    synonym_Layout();
    synonym_CheckAnswer();
    return 1;
}

static void synonym_RemoveHinted(void)
{
    int first, end;
    Word *item;
    int i;

    synonym_GetFreeRange(&first, &end);
    item = synonym_GetWord();
    for (i = 0; i < first; i++) {
        int index = synonym_FindPlaced(&balls[i]);

        if (index >= 0)
            placedCount = ARRAY_Remove(placed, placedCount, sizeof(placed[0]), index);
    }
    for (i = end; i < item->length; i++) {
        int index = synonym_FindPlaced(&balls[i]);

        if (index >= 0)
            placedCount = ARRAY_Remove(placed, placedCount, sizeof(placed[0]), index);
    }
}

static void synonym_Shuffle(void)
{
    if (state == STATE_GUESSING) {
        int first, end;
        int i;

        synonym_ShuffleWord(synonym_GetWord());
        synonym_GetFreeRange(&first, &end);
        for (i = first; i < end; i++) {
            if (synonym_FindPlaced(&balls[i]) < 0) {
                Point position;

                synonym_GetRackPosition(&balls[i], &position);
                SCENE_MoveAnim(&balls[i], position.x, position.y);
            }
        }
    }
}

static void synonym_AnimFinished(Anim *anim)
{
    if (anim == &firstStartAnim) {
        Word *item = synonym_GetWord();
        char clue[WORD_SIZE];

        synonym_CopyClue(item->clue, clue);
        LABEL_Print(&clueLabel, &clueFont, clue, ALIGN_CENTER | ALIGN_MIDDLE);
        synonym_SetState(STATE_RISING);
        SCENE_PlayAnim(&secondStartAnim);
        SCENE_RemoveAnim(anim);
    }
    if (anim == &secondStartAnim)
        SCENE_RemoveAnim(anim);
    if (anim == &blankAnim) {
        synonym_SetState(STATE_FALLING);
        SCENE_PlayAnim(&chainAnim);
        SCENE_RemoveAnim(anim);
    }
    if (anim == &ringAnim) {
        SCENE_RemoveAnim(anim);
        synonym_GameOver();
    }
}

static void synonym_CopyClue(char *source, char *dest)
{
    int length;
    char *end;

    synonym_CountParts(source);
    length = strlen(source);
    end = strchr(source, ':');
    if (end)
        length = end - source;
    strncpy(dest, source, length);
    dest[length] = '\0';
}

static int synonym_CountParts(char *source)
{
    int count = 1;
    char *end;

    for (end = strchr(source, ':'); end; end = strchr(end + 1, ':'))
        count++;
    return count;
}

static void synonym_GameOver(void)
{
    GAME_SetInProgress(0);
    synonym_SetState(STATE_IDLE);
    if (EVENT_IsDragging())
        EVENT_Drop();
    HISCORE_SubmitQuizScore(NULL, score, (int *)scoreLimits);
    if (!TOURNAMENT_IsActive())
        SCENE_AddAnim(&startAnim, -1, -1, START_Z);
}

static void synonym_Tick(void)
{
    int time = EVENT_GetTime();
    float elapsed = (time - lastTick) * 0.001f;
    int timeLeft = 0;

    if (state)
        timeLeft = synonym_UpdateClock(time);
    switch (state) {
    case STATE_GUESSING:
        synonym_EnablePass(time);
        if (!timeLeft) {
            SCENE_PlayAnim(&ringAnim);
            synonym_SetState(STATE_WAITING);
        }
        break;
    case STATE_RISING:
        if (!synonym_RaiseBalls(time, elapsed)) {
            synonym_PlaySound("sndstartball");
            synonym_SetState(STATE_GUESSING);
        }
        break;
    case STATE_FALLING:
        if (!synonym_FallBalls(time, elapsed)) {
            if (SCENE_IsAdded(&chainAnim))
                SCENE_RemoveAnim(&chainAnim);
            synonym_EndWord();
        }
        break;
    }
    lastTick = time;
}

static void synonym_EndWord(void)
{
    Level *level;

    levelHints += hintsUsed;
    if (synonym_IsLevelDone()) {
        synonym_AwardLevel();
        synonym_StartLevel(currentLevel + 1);
    }
    level = synonym_GetLevel();
    wordIndex++;
    if (synonym_CountLevelWords(level) <= wordIndex)
        wordIndex = 0;
    synonym_NextWord();
}

static int synonym_CountLevelWords(Level *level)
{
    int count = 0;
    int i;

    for (i = 0; i < LENGTH_GROUPS; i++)
        count += level->count[i];
    return count;
}

static int synonym_IsLevelDone(void)
{
    return synonym_GetLevel()->wordsToPass <= correctCount;
}

static void synonym_AwardLevel(void)
{
    int time = EVENT_GetTime() - levelStart;
    Level *level = synonym_GetLevel();

    if (time < 0)
        time = 0;
    score += time / 1000 * 2 / (levelHints + 1) * level->secondPoints;
    synonym_PrintScore();
}

static int synonym_RaiseBalls(int time, float elapsed)
{
    Word *item = synonym_GetWord();
    int moving = 0;
    int count;
    int i;

    count = (time - stateTime) / RISE_INTERVAL + 1;
    count = CLAMP(count, 1, item->length);
    for (i = 0; i < count; i++) {
        int index = letterOrder[i];
        Anim *ball = &balls[index];
        Point home;
        Position *position = &positions[index];

        if (!SCENE_IsAdded(ball)) {
            synonym_ShowSmall(ball);
            position->x = RISE_START;
        }
        position->x -= (float)(elapsed * RISE_SPEED);
        synonym_GetRackPosition(ball, &home);
        if (home.x < position->x) {
            home.x = ROUNDF(position->x);
            moving++;
        }
        SCENE_MoveAnim(ball, home.x, home.y);
    }
    if (count < item->length || moving > 0)
        return 1;
    return 0;
}

static int synonym_FallBalls(int time, float elapsed)
{
    Word *item = synonym_GetWord();
    int moving = 0;
    int i;

    for (i = 0; i < item->length; i++) {
        Anim *ball = &balls[i];

        if (SCENE_IsAdded(ball)) {
            float x;

            if (synonym_IsHinted(ball) || synonym_FindPlaced(ball) >= 0) {
                Unrounded step = elapsed * FALL_SPEED;

                x = positions[i].x += step;
                if (answerRect.right <= x)
                    positions[i].y += step;
                if (positions[i].y < FALL_END) {
                    SCENE_MoveAnim(ball, ROUNDF(x), ROUNDF(positions[i].y));
                    moving++;
                } else {
                    synonym_PlayRandomSound("sndballfall%d", 2);
                    SCENE_RemoveAnim(ball);
                }
            } else {
                x = positions[i].x -= elapsed * RISE_SPEED;
                if (LEFT_END < x) {
                    SCENE_MoveAnim(ball, ROUNDF(x), ROUNDF(positions[i].y));
                    moving++;
                } else {
                    SCENE_RemoveAnim(ball);
                }
            }
        }
    }
    return moving > 0;
}

static int synonym_UpdateClock(int time)
{
    Level *level = synonym_GetLevel();
    Unrounded used;
    float left;

    time -= levelStart;
    used = (Unrounded)time / level->totalTime;
    if (1.0f < used)
        return 0;
    left = 1.0f - used;
    synonym_SetProgress(&timeBar, left);
    if (synonym_SetProgress(&clockHand, left))
        synonym_PlaySound("sndclocktick");
    return 1;
}

static void synonym_EnablePass(int time)
{
    Level *level = synonym_GetLevel();

    if (BUTTON_GetState(HOTSPOT_PASS) == BUTTON_DISABLED && level->hintTime < time - stateTime)
        BUTTON_SetState(HOTSPOT_PASS, BUTTON_NORMAL);
}

static Unrounded synonym_Noise(float low, float high)
{
    Unrounded factor = EVENT_RandomRange(-100, 100) * 0.01f;

    return factor * ((high - low) * 0.25f + 10.0f);
}

static int synonym_CountKeys(Ini *source, char *section, char *format)
{
    char key[KEY_SIZE];
    int count = 0;

    sprintf(key, format, count);
    while (INI_GetString(source, section, key, NULL)) {
        count++;
        sprintf(key, format, count);
    }
    return count;
}

static void synonym_PlaySound(char *name)
{
    Anim sound = {"", 1, 0, 0, 0};

    strcpy(sound.name, name);
    SCENE_PlayAnimClone(&sound);
}
