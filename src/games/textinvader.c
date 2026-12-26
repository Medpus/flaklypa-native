#include "games/textinvader.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/package.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/print.h"
#include "engine/rect.h"
#include "engine/utils.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/progress.h"
#include "menus/tournament.h"

#define WORDS 10
#define WORD_LENGTHS 32
#define WORD_SIZE 36
#define DIFFICULTIES 3
#define KINDS 3
#define HEALTH 100
#define HEALTH_BONUS 10
#define TYPO_PENALTY 3
#define MISS_PENALTY 5
#define POINTS_PER_KEY 3
#define POINTS_PER_LETTER 4
#define POINTS_PER_CLEARED_LETTER 3
#define SPAWN_DELAY 6000
#define RESPAWN_DELAY 500
#define TYPED_DELAY 500
#define WORD_LEFT 80
#define WORD_AREA_WIDTH 640
#define WORD_AREA_HEIGHT 150
#define WORD_BOTTOM 490
#define PLACEMENT_TRIES 100
#define SPRITE_RADIUS 64
#define GET_READY_SECONDS ((float)(1.0f / 300))
#define TIMER_NORMAL_SPEED (-2)
#define TIMER_TYPED 1000
#define SCORE_ALIGN 0x101
#define STATUS_Z 8
#define SIGN_Z 7
#define LIGHTS_Z 7
#define MOUNTAIN_Z 6
#define SPRITE_Z 5
#define TYPED_Z 4
#define WORD_Z 3
#define BUTTON_Z 200

enum {
    HOTSPOT_EXIT = 2,
    HOTSPOT_HELP,
    HOTSPOT_START
};

enum {
    KIND_NORMAL,
    KIND_CLEAR,
    KIND_SLOW,
    KIND_HEAL
};

enum {
    TYPED_PART,
    TYPED_WRONG,
    TYPED_WORD
};

typedef struct {
    int active;
    int typed;
    int kind;
    int length;
    char text[WORD_SIZE];
    Anim label;
    Anim typedLabel;
    Anim sprite;
    int x;
    int y;
    int spriteX;
    int spriteY;
    int width;
    int height;
    float positionY;
    Rect rect;
} Word;

typedef struct {
    int counts[WORD_LENGTHS];
    char *words[WORD_LENGTHS];
} WordList;

static int textinvader_HandleEvent(Event *event);
static void textinvader_Begin(intptr_t data);
static void textinvader_ShowStart(void);
static void textinvader_AnimFinished(Anim *anim);
static void textinvader_StartGame(void);
static void textinvader_SpawnWord(int index);
static void textinvader_DrawWord(int index);
static void textinvader_ResetTyped(void);
static void textinvader_ShowPlaySign(void);
static void textinvader_UpdateStatus(void);
static void textinvader_Timer(int position, intptr_t data);
static void textinvader_RemoveWord(int index);
static void textinvader_End(void);
static int textinvader_IsLetter(int c);
static void textinvader_TypeChar(int c);
static void textinvader_PlaySound(char *name);
static void textinvader_ApplyBonus(int kind);
static void textinvader_ClearWords(void);
static void textinvader_SlowDown(void);
static void textinvader_Heal(void);
static int textinvader_CompareTyped(void);
static void textinvader_FindWord(void);
static void textinvader_CheckGameOver(void);
static void textinvader_GameOver(void);
static void textinvader_ButtonClick(int hotspot, int x, int y);
static void textinvader_Tick(void);
static void textinvader_UpdateSpeed(void);
static void textinvader_MouseDown(int hotspot, int x, int y);
static char *textinvader_GetWord(int maxLength, WordList *list);
static void textinvader_FreeWords(WordList *list);
static WordList *textinvader_LoadWords(char *name);

static const Rect statusRect = {20, 546, 105, 566};
static const int limits[HISCORE_LEVELS] = {2500, 5000, 10000, 20000};

static float speeds[DIFFICULTIES] = {8.0f, 10.0f, 12.0f};
static float speedUps[DIFFICULTIES] = {1.02f, 1.03f, 1.04f};
static int slowTimes[DIFFICULTIES] = {15000, 10000, 6000};
static int wordsPerKind[DIFFICULTIES] = {10, 15, 20};
static int wordsPerLevel[DIFFICULTIES] = {12, 10, 8};
char TEXTINVADER_letters[] = "abcdefghijklmnopqrstuvwxyz\xe6\xf8\xe5\xe4\xf6"
                             "ABCDEFGHIJKLMNOPQRSTUVWXYZ\xc6\xd8\xc5\xc4\xd6-";
static Anim mountain = {"fjell", 0, 1, 1};
static Anim sound = {" ", 1};
static Anim snowflake = {"li", 1, 1, 1};
static Anim lights = {"julelys2", 0, 1, 0, 0, 0, 165, 493};
static Anim startSign = {"skilt", 1, 1, 1, 0, HOTSPOT_START, 0, 518};
static Anim playSign = {"skilt", 0, 1, 1, 0, HOTSPOT_START, 0, 518};

Scene TEXTINVADER_scene = {SCENE_SUBGAME, "textinvader", "goodbye", "textinvader:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, textinvader_HandleEvent, SCENE_HIDES_CURSOR};

static int current;
static float speed;
static char typed[32];
static char clearedText[4];
static int lastTime;
static int wordsTyped;
static int wordsGone;
static Word words[WORDS];
static WordList *wordList;
static int playing;
static int kindStep;
static float speedFactor;
static int spawnDelay;
static Anim statusLabel;
static int startTime;
static int maxLength;
static Font redFont;
static Font orangeFont;
static int starting;
static Progress *progress;
static int speedLevel;
static Font blueFont;
static int typedLength;
static int health;
static int difficulty;
static int score;
static int targetLength;
static int nextKind;
static char target[WORD_SIZE];
static int wordCount;
static Font yellowFont;
static Font greenFont;
static Font smallFont;

static int textinvader_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        textinvader_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        textinvader_End();
        break;
    case EVENT_ENTER_CHAR:
        textinvader_TypeChar(event->position);
        break;
    case EVENT_KEY_PRESS:
        if (textinvader_IsLetter(event->position))
            return 1;
        break;
    case EVENT_BUTTON_CLICK:
        textinvader_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        textinvader_AnimFinished((Anim *)event->data);
        break;
    case EVENT_MOUSE_DOWN:
        textinvader_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_TIMER:
        textinvader_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        textinvader_Tick();
        break;
    }
    return 0;
}

static void textinvader_Begin(intptr_t data)
{
    BITFONT_Load(&blueFont, "Comic Sans MS_16_lightish_blue");
    BITFONT_Load(&greenFont, "Comic Sans MS_16_lightish_green");
    BITFONT_Load(&smallFont, "Comic Sans MS_10_");
    BITFONT_Load(&yellowFont, "Comic Sans MS_16_yellow");
    BITFONT_Load(&orangeFont, "Comic Sans MS_16_orange");
    BITFONT_Load(&redFont, "Comic Sans MS_16_red");
    spawnDelay = 0;
    LABEL_CreateInRect(&statusLabel, (Rect *)&statusRect, STATUS_Z);
    BUTTON_Init();
    BUTTON_SetZ(BUTTON_Z);
    BUTTON_Create(HOTSPOT_HELP, 2, 1, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 726, 2, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    SCENE_AddAnim(&mountain, -1, -1, MOUNTAIN_Z);
    SCENE_AddAnim(&lights, -1, -1, LIGHTS_Z);
    progress = PROGRESS_Create(lights.defaultX, lights.defaultY, 100, "julelys1", 0.0f, 0);
    starting = 0;
    playing = 0;
    wordList = textinvader_LoadWords("wordlist.txt");
    spawnDelay = SPAWN_DELAY;
    MUSIC_Play("track22", 0);
    textinvader_ShowStart();
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        textinvader_MouseDown(HOTSPOT_START, 0, 0);
    }
}

static void textinvader_ShowStart(void)
{
    if (SCENE_IsAdded(&startSign))
        SCENE_RemoveAnim(&startSign);
    if (SCENE_IsAdded(&playSign))
        SCENE_RemoveAnim(&playSign);
    SCENE_AddAnim(&startSign, -1, -1, SIGN_Z);
    LABEL_Print(&statusLabel, &smallFont, "", SCORE_ALIGN);
}

static void textinvader_AnimFinished(Anim *anim)
{
    SCENE_RemoveAnim(anim);
    if (anim == &startSign) {
        starting = 0;
        textinvader_StartGame();
    }
}

static void textinvader_StartGame(void)
{
    int i;

    if (TOURNAMENT_IsActive())
        TOURNAMENT_GetPlayer(NULL, &difficulty);
    else
        difficulty = 0;
    nextKind = EVENT_Random(KINDS);
    current = -1;
    speed = speeds[difficulty];
    wordsTyped = 0;
    kindStep = 0;
    speedFactor = 1.0f;
    speedLevel = 0;
    wordsGone = 0;
    score = 0;
    health = HEALTH;
    wordCount = 1;
    maxLength = 1;
    textinvader_ShowPlaySign();
    GAME_SetInProgress(1);
    playing = 1;
    textinvader_ResetTyped();
    clearedText[0] = '\0';
    for (i = 0; i < WORDS; i++)
        words[i].active = 0;
    for (i = 0; i < wordCount; i++)
        textinvader_SpawnWord(i);
    textinvader_UpdateStatus();
    lastTime = EVENT_GetTime();
}

static void textinvader_SpawnWord(int index)
{
    int step;
    int width;
    int height;
    int tries;
    int fits;
    int i;

    if (words[index].active || !playing)
        return;
    words[index].typed = 0;
    step = PRINT_Divide(wordsTyped, wordsPerKind[difficulty]);
    if (step > kindStep) {
        words[index].kind = nextKind + 1;
        nextKind = (EVENT_Random(2) + 1 + nextKind) % KINDS;
        kindStep = step;
    } else {
        words[index].kind = KIND_NORMAL;
    }
    do {
        strcpy(words[index].text, textinvader_GetWord(maxLength, wordList));
        fits = 1;
        for (i = 0; i < wordCount; i++) {
            if (index != i && words[i].active && words[index].text[0] == words[i].text[0]) {
                fits = 0;
                break;
            }
        }
    } while (!fits);
    DRAW_GetTextExtent(&blueFont, words[index].text, strlen(words[index].text), &width, &height);
    words[index].width = width;
    words[index].height = height;
    tries = 0;
    do {
        fits = 1;
        words[index].x = EVENT_Random(WORD_AREA_WIDTH - width) + WORD_LEFT;
        words[index].y = EVENT_Random(WORD_AREA_HEIGHT);
        words[index].rect.left = words[index].x;
        words[index].rect.right = words[index].x + width;
        words[index].rect.top = words[index].y;
        words[index].rect.bottom = words[index].y + height;
        for (i = 0; i < wordCount; i++) {
            if (words[i].active && index != i && RECT_Overlaps(&words[index].rect, &words[i].rect))
                fits = 0;
        }
    } while (!fits && tries++ < PLACEMENT_TRIES);
    LABEL_CreateInRect(&words[index].label, &words[index].rect, WORD_Z);
    LABEL_CreateInRect(&words[index].typedLabel, &words[index].rect, TYPED_Z);
    words[index].positionY = (float)words[index].y;
    words[index].active = 1;
    words[index].spriteX = width / 2 - SPRITE_RADIUS;
    words[index].spriteY = UTILS_Divide(height, 2) - SPRITE_RADIUS;
    words[index].sprite = snowflake;
    SCENE_AddAnim(&words[index].sprite, words[index].x + words[index].spriteX, words[index].y + words[index].spriteY,
        SPRITE_Z);
    SCENE_StartAnim(&words[index].sprite);
    textinvader_DrawWord(index);
}

static void textinvader_DrawWord(int index)
{
    Font *font;

    if (words[index].active && !words[index].typed) {
        LABEL_Clear(&words[index].label);
        LABEL_Clear(&words[index].typedLabel);
        switch (words[index].kind) {
        case KIND_CLEAR:
            font = &yellowFont;
            break;
        case KIND_SLOW:
            font = &orangeFont;
            break;
        case KIND_HEAL:
            font = &redFont;
            break;
        default:
            font = &blueFont;
            break;
        }
        LABEL_Print(&words[index].label, font, words[index].text, 0);
    }
}

static void textinvader_ResetTyped(void)
{
    int i;

    for (i = 0; i < wordCount; i++)
        textinvader_DrawWord(i);
    typedLength = 0;
    typed[0] = '\0';
    current = -1;
}

static void textinvader_ShowPlaySign(void)
{
    if (SCENE_IsAdded(&startSign))
        SCENE_RemoveAnim(&startSign);
    if (SCENE_IsAdded(&playSign))
        SCENE_RemoveAnim(&playSign);
    SCENE_AddAnim(&playSign, -1, -1, SIGN_Z);
}

static void textinvader_UpdateStatus(void)
{
    if (health < 0)
        health = 0;
    PROGRESS_SetValue(progress, health * 0.01f);
    LABEL_Print(&statusLabel, &smallFont, PATH_Format("%d", score), SCORE_ALIGN);
}

static void textinvader_Timer(int position, intptr_t data)
{
    if (data == TIMER_NORMAL_SPEED) {
        speedFactor = 1.0f;
    } else if (data >= TIMER_TYPED) {
        int index = data - TIMER_TYPED;

        textinvader_RemoveWord(index);
        EVENT_AddTimer(EVENT_Random(RESPAWN_DELAY) + EVENT_GetTime(), 0, index);
    } else {
        textinvader_SpawnWord(data);
    }
}

static void textinvader_RemoveWord(int index)
{

    if (words[index].active) {
        wordsGone++;
        words[index].active = 0;
        LABEL_Destroy(&words[index].label);
        LABEL_Destroy(&words[index].typedLabel);
        if (SCENE_IsAdded(&words[index].sprite))
            SCENE_RemoveAnim(&words[index].sprite);
    }
}

static void textinvader_End(void)
{
    DRAW_DestroyFont(&blueFont);
    DRAW_DestroyFont(&greenFont);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&yellowFont);
    DRAW_DestroyFont(&orangeFont);
    DRAW_DestroyFont(&redFont);
    BUTTON_Destroy(HOTSPOT_HELP);
    BUTTON_Destroy(HOTSPOT_EXIT);
    LABEL_Destroy(&statusLabel);
    textinvader_FreeWords(wordList);
    PROGRESS_Destroy(progress);
}

static int textinvader_IsLetter(int c)
{
    if (!isalpha(c) && c != '-')
        return 0;
    return 1;
}

static void textinvader_TypeChar(int c)
{
    if (!playing || !textinvader_IsLetter(c))
        return;
    typed[typedLength++] = tolower(c);
    typed[typedLength] = '\0';
    if (typedLength == 1)
        textinvader_FindWord();
    switch (textinvader_CompareTyped()) {
    case TYPED_PART:
        score += POINTS_PER_KEY;
        LABEL_Print(&words[current].typedLabel, &greenFont, typed, 0);
        break;
    case TYPED_WRONG:
        health -= TYPO_PENALTY;
        textinvader_PlaySound("wrong");
        textinvader_ResetTyped();
        if (current != -1)
            textinvader_DrawWord(current);
        break;
    case TYPED_WORD:
        wordsTyped++;
        score += typedLength * POINTS_PER_LETTER;
        textinvader_PlaySound("right");
        LABEL_Print(&words[current].typedLabel, &greenFont, typed, 0);
        words[current].typed = 1;
        EVENT_AddTimer(EVENT_GetTime() + TYPED_DELAY, 0, current + TIMER_TYPED);
        textinvader_ApplyBonus(words[current].kind);
        textinvader_ResetTyped();
        break;
    }
    textinvader_UpdateStatus();
    textinvader_CheckGameOver();
}

static void textinvader_PlaySound(char *name)
{
    strcpy(sound.name, name);
    SCENE_PlayAnimClone(&sound);
}

static void textinvader_ApplyBonus(int kind)
{
    switch (kind) {
    case KIND_CLEAR:
        textinvader_ClearWords();
        break;
    case KIND_SLOW:
        textinvader_SlowDown();
        break;
    case KIND_HEAL:
        textinvader_Heal();
        break;
    }
}

static void textinvader_ClearWords(void)
{
    int i;

    for (i = 0; i < wordCount; i++) {
        if (words[i].active) {
            score += words[i].length * POINTS_PER_CLEARED_LETTER;
            textinvader_RemoveWord(i);
        }
    }
    for (i = 0; i < wordCount; i++)
        EVENT_AddTimer(EVENT_Random(spawnDelay) + EVENT_GetTime(), 0, i);
}

static void textinvader_SlowDown(void)
{
    speedFactor = 0.5f;
    EVENT_AddTimer(EVENT_GetTime() + slowTimes[difficulty], 0, TIMER_NORMAL_SPEED);
}

static void textinvader_Heal(void)
{
    health += HEALTH_BONUS;
    if (health > HEALTH)
        health = HEALTH;
    textinvader_UpdateStatus();
}

static int textinvader_CompareTyped(void)
{
    if (strlen(typed) > strlen(target))
        return TYPED_WRONG;
    if (strcmp(typed, target) == 0)
        return TYPED_WORD;
    return strncmp(typed, target, typedLength) != 0;
}

static void textinvader_FindWord(void)
{
    int i;

    targetLength = 0;
    target[0] = '\0';
    for (i = 0; i < wordCount; i++) {
        if (words[i].active && !words[i].typed && typed[0] == words[i].text[0]) {
            strcpy(target, words[i].text);
            current = i;
            targetLength = strlen(target);
            return;
        }
    }
}

static void textinvader_CheckGameOver(void)
{
    if (health <= 0)
        textinvader_GameOver();
}

static void textinvader_GameOver(void)
{
    int i;

    for (i = 0; i < WORDS; i++)
        textinvader_RemoveWord(i);
    GAME_SetInProgress(0);
    playing = 0;
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("textinvader:GAMEOVER"), MSGDLG_OK);
    HISCORE_SubmitScore(NULL, score, (int *)limits, NULL);
    if (!TOURNAMENT_IsActive())
        textinvader_ShowStart();
}

static void textinvader_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_START:
        textinvader_StartGame();
        break;
    }
}

static void textinvader_Tick(void)
{
    int now = EVENT_GetTime();
    float elapsed = ((float)now - lastTime) * 0.001f;
    int i;

    lastTime = now;
    if (playing) {
        for (i = 0; i < wordCount; i++) {
            if (words[i].active) {
                Unrounded position = speed * speedFactor * elapsed + words[i].positionY;

                words[i].positionY = position;
                words[i].y = (int)position;
                words[i].rect.top = words[i].y;
                words[i].rect.bottom = words[i].height + words[i].y;
                if (words[i].y <= WORD_BOTTOM || words[i].typed) {
                    SCENE_MoveAnim(&words[i].label, words[i].x, words[i].y);
                    SCENE_MoveAnim(&words[i].typedLabel, words[i].x, words[i].y);
                    SCENE_MoveAnim(&words[i].sprite, words[i].spriteX + words[i].x, words[i].spriteY + words[i].y);
                } else {
                    health -= MISS_PENALTY;
                    textinvader_PlaySound("drop");
                    textinvader_RemoveWord(i);
                    EVENT_AddTimer(EVENT_Random(RESPAWN_DELAY) + EVENT_GetTime(), 0, i);
                    if (current == i)
                        textinvader_ResetTyped();
                    textinvader_UpdateStatus();
                    textinvader_CheckGameOver();
                }
            }
        }
        textinvader_UpdateSpeed();
    } else if (starting) {
        PROGRESS_SetValue(progress, (EVENT_GetTime() - startTime) * GET_READY_SECONDS);
    }
}

static void textinvader_UpdateSpeed(void)
{
    int level = wordsGone / wordsPerLevel[difficulty];

    if (level > speedLevel) {
        if (level % 2 == 0) {
            if (maxLength < WORD_LENGTHS)
                maxLength++;
        } else if (wordCount < WORDS) {
            EVENT_AddTimer(EVENT_Random(RESPAWN_DELAY) + EVENT_GetTime(), 0, wordCount++);
        }
        speed *= speedUps[difficulty];
        speedLevel = level;
    }
}

static void textinvader_MouseDown(int hotspot, int x, int y)
{
    if (!playing && !starting && hotspot == HOTSPOT_START) {
        startTime = EVENT_GetTime();
        starting = 1;
        SCENE_StartAnim(&startSign);
        textinvader_PlaySound("start");
    }
}

static char *textinvader_GetWord(int maxLength, WordList *list)
{
    int length;
    int count;

    do {
        length = EVENT_Random(maxLength) + 1;
        count = list->counts[length];
    } while (!count);
    count = EVENT_Random(count);
    return list->words[length] + count * (length + 1);
}

static void textinvader_FreeWords(WordList *list)
{
    int i;

    for (i = 2; i < WORD_LENGTHS; i++)
        free(list->words[i]);
    free(list);
}

static WordList *textinvader_LoadWords(char *name)
{
    char line[256];
    char path[MAX_PATH];
    WordList *list;
    File *file;
    char *end;
    int length;
    int size;
    int i;

    list = malloc(sizeof(WordList));
    memset(list->counts, 0, sizeof(list->counts));
    strcpy(path, PATH_Format("%s/textinvader/wordlist/%s", PATH_resources, name));
    file = GAME_OpenFile(path);
    while (1) {
        FILE_ReadLine(line, sizeof(line) - 1, file);
        if (FILE_AtEnd(file))
            break;
        end = strstr(line, "\r");
        if (end)
            *end = '\0';
        length = strlen(line);
        if (length > 0 && length < WORD_LENGTHS)
            list->counts[length]++;
    }
    list->words[0] = NULL;
    for (i = 1; i < WORD_LENGTHS; i++) {
        list->words[i] = malloc(list->counts[i] * (i + 1));
        list->counts[i] = 0;
    }
    FILE_Seek(file, 0, 0);
    while (1) {
        FILE_ReadLine(line, sizeof(line) - 1, file);
        if (FILE_AtEnd(file))
            break;
        end = strchr(line, '\r');
        if (end)
            *end = '\0';
        length = strlen(line);
        if (length > 0 && length < WORD_LENGTHS) {
            size = length + 1;
            memcpy(list->words[length] + size * list->counts[length], line, size);
            list->counts[length]++;
        }
    }
    FILE_Close(file);
    return list;
}
