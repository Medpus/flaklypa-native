#include "extras/gametrivia.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/animseq.h"
#include "engine/bag.h"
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
#include "gui/progress.h"
#include "menus/tournament.h"

#define SCENE_INI_COUNT 3
#define PICTURE_COUNT 32
#define KEY_SIZE 32
#define TEXT_SIZE 32
#define MESSAGE_SIZE 256
#define SECOND 1000
#define MINUTE 60
#define ASKED_EPOCH 15120000
#define UI_Z 200
#define BUTTON_Z 100
#define IMAGE_Z 100
#define FRAME_Z 99
#define PICTURE_Z 100
#define DRAGGED_Z 500
#define START_Z 400
#define PICTURE_HOTSPOT 100
#define SOLAN 1

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_START,
    HOTSPOT_IMAGE = 5,
    HOTSPOT_SOUND,
    HOTSPOT_RADIO,
    HOTSPOT_SOLAN = 10
};

enum {
    STATE_IDLE,
    STATE_ASKING,
    STATE_ANSWERED
};

enum {
    DATA_ASKED
};

typedef struct {
    int questions;
    int difficulty;
    int time;
    int basePoints;
    int secondPoints;
    int scenes;
} Round;

typedef struct {
    int id;
    int difficulty;
    unsigned int asked;
    char *image;
    char *mouse;
    char *text;
    char *sound;
    int scene;
    float weight;
} Question;

typedef struct {
    int id;
    int scene;
    int name;
    int firstQuestion;
    int questionCount;
    float weight;
} Answer;

static int gametrivia_HandleEvent(Event *event);
static void gametrivia_Begin(intptr_t data);
static void gametrivia_SetState(int value);
static void gametrivia_UpdateClock(void);
static void gametrivia_Start(void);
static Round *gametrivia_GetRound(int number);
static int gametrivia_CountQuestions(void);
static void gametrivia_PrintScore(void);
static void gametrivia_PrintProgress(void);
static void gametrivia_ResetCorrectCount(void);
static void gametrivia_AskQuestion(int number);
static Question *gametrivia_GetQuestion(void);
static Round *gametrivia_GetCurrentRound(void);
static void gametrivia_PlayQuestionSound(void);
static int gametrivia_UpdateTime(int time);
static int gametrivia_IsTimeUp(int time);
static void gametrivia_DrawQuestionText(Anim *anim, char *text);
static void gametrivia_PrepareRound(Round *round);
static int gametrivia_SortAnswers(int difficulty);
static int gametrivia_CompareAnswers(const void *left, const void *right);
static Unrounded gametrivia_AverageAsked(Answer *answer, int difficulty);
static Unrounded gametrivia_Noise(float low, float high);
static int gametrivia_SortQuestions(int difficulty, int scenes);
static int gametrivia_CompareWeights(const void *left, const void *right);
static void gametrivia_ShowPictures(Round *round);
static void gametrivia_Load(void);
static int gametrivia_CompareQuestions(const void *left, const void *right);
static int gametrivia_CountKeys(Ini *source, char *section, char *format);
static void gametrivia_FindQuestions(Answer *answer);
static void gametrivia_LoadQuestions(Ini *source, int first, int count, Question *defaults);
static void gametrivia_CreateControls(void);
static void gametrivia_End(void);
static void gametrivia_Unload(void);
static void gametrivia_DestroyControls(void);
static void gametrivia_MouseDown(int hotspot, int x, int y);
static void gametrivia_AnimStarted(Anim *anim);
static void gametrivia_AnimFinished(Anim *anim);
static void gametrivia_NextQuestion(void);
static void gametrivia_GameOver(void);
static void gametrivia_Tick(void);
static void gametrivia_PrintCorrectCount(void);
static void gametrivia_React(int right);
static int gametrivia_CountAnims(Anim **anims);
static void gametrivia_Timer(int position, intptr_t data);
static void gametrivia_ButtonClick(int hotspot, int x, int y);
static int gametrivia_KeyPress(int key);
static void gametrivia_Drop(int hotspot, int x, int y, Anim *anim, Question *question);
static int gametrivia_HasScene(int number);
static int gametrivia_IndexOf(Anim **anims, Anim *anim);

static Anim blinkAnim = {"blink_breath", 1, 1, 1, 0, 0, 399, 268};
static Anim feetAnim = {"move_feet_breath", 1, 1, 1, 0, 0, 399, 270};
static Anim headAnim = {"move_head_breath", 1, 1, 1, 0, 0, 399, 268};
static Anim nextPicture1 = {"solan_next_picture1", 1, 1, 1, 0, 0, 397, 268, 0, 1};
static Anim nextPicture2 = {"solan_next_picture2", 1, 1, 1, 0, 0, 399, 268, 0, 1};
static Anim nextPicture3 = {"solan_next_picture3", 1, 1, 1, 0, 0, 397, 268, 0, 1};
static Anim nextPicture4 = {"solan_next_picture4", 1, 1, 1, 0, 0, 399, 264, 0, 1};
static Anim shutterAnim = {"shutter", 1, 1, 1, 0, 0, 67, 363};
static Anim fanAnim = {"fan", 1, 0, 0, 1};
static Anim *stillAnims[] = {&headAnim, &blinkAnim, &headAnim, &feetAnim, &headAnim, NULL};
static Anim *pictureAnims[] = {&nextPicture1, &nextPicture2, &nextPicture3, &nextPicture4, NULL};
static Anim hourClock = {"clocklong", 1, 1, 1, 0, 0, 521, 129};
static Anim minuteClock = {"clockshort", 1, 1, 1, 0, 0, 525, 134};
static Anim radioAnim = {"radio", 0, 1, 1, 0, 0, 727, 330};
static Anim imageAnim = {"", 0, 1, 1, 0, 0, 12, 439};
static Anim draggedAnim = {"", 0, 1, 1};
static Anim frameAnim = {"", 0, 1, 1};
static Anim startAnim = {"start", 0, 1, 1, 0, HOTSPOT_START, 652, 173};
static Anim correctAnim = {"correct", 1};
static Anim wrongAnim = {"wrong", 1};
static Anim missAnim = {"miss", 1};
static Anim timeoutAnim = {"timeout", 1};
static Anim clickAnim = {"click", 1};
static char *sceneFiles[SCENE_INI_COUNT] = {"bitmapq.ini", "soundq.ini", "textq.ini"};

Scene GAMETRIVIA_scene = {SCENE_SUBGAME, "gametrivia", "sceneindex", "gametrivia:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, gametrivia_HandleEvent, 0};

static const Rect titleRect = {144, 522, 561, 538};
static const Rect scoreRect = {578, 522, 784, 538};
static const Rect correctCaptionRect = {11, 551, 131, 566};
static const Rect progressCaptionRect = {11, 572, 131, 588};
static const Rect correctRect = {511, 551, 562, 567};
static const Rect progressRect = {511, 572, 562, 588};
static const Rect imageRect = {636, 154, 783, 295};
static const int scoreLimits[HISCORE_LEVELS] = {5000, 10000, 15000, 20000};

static Progress *timeBar;
static Anim correctCaption;
static Anim progressCaption;
static Answer *answers;
static int answerCount;
static Anim scoreCaption;
static int reactionMask;
static Font textFont;
static Font font;
static Ini *sceneInis[SCENE_INI_COUNT];
static Anim correctLabel;
static int question;
static Font largeFont;
static Progress *correctBar;
static Anim scoreLabel;
static int roundCount;
static int playerDifficulty;
static int roundFirst;
static Progress *progressBar;
static Round *rounds;
static Sound *questionSound;
static int deadline;
static Question *questions;
static Anim progressLabel;
static Anim titleLabel;
static int state;
static Ini *ini;
static int correctCount;
static Answer **answerOrder;
static Question **questionOrder;
static int questionCount;
static Anim pictures[PICTURE_COUNT];
static int score;

static int gametrivia_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        gametrivia_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        gametrivia_End();
        break;
    case EVENT_MOUSE_DOWN:
        gametrivia_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        gametrivia_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        if (!gametrivia_KeyPress(event->position))
            return 1;
        break;
    case EVENT_DROP:
        gametrivia_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data,
            (Question *)event->dragData);
        break;
    case EVENT_ANIM_STARTED:
        gametrivia_AnimStarted((Anim *)event->data);
        break;
    case EVENT_ANIM_FINISHED:
        gametrivia_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TICK:
        gametrivia_Tick();
        break;
    case EVENT_TIMER:
        gametrivia_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void gametrivia_Begin(intptr_t data)
{
    MUSIC_Play("track5", 0);
    gametrivia_SetState(STATE_IDLE);
    playerDifficulty = 1;
    if (TOURNAMENT_IsActive())
        TOURNAMENT_GetPlayer(NULL, &playerDifficulty);
    gametrivia_Load();
    gametrivia_CreateControls();
    gametrivia_UpdateClock();
    EVENT_AddTimer(EVENT_GetTime() + SECOND, SECOND, 0);
    ANIMSEQ_Init();
    ANIMSEQ_AddActor(SOLAN, HOTSPOT_SOLAN);
    ANIMSEQ_SetZ(SOLAN, 0);
    ANIMSEQ_SetSequences(SOLAN, stillAnims, NULL, NULL);
    ANIMSEQ_Reset();
    SCENE_PlayAnim(&fanAnim);
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        gametrivia_Start();
    } else {
        SCENE_AddAnim(&startAnim, -1, -1, START_Z);
    }
}

static void gametrivia_SetState(int value)
{
    state = value;
}

static void gametrivia_UpdateClock(void)
{
    struct tm date;
    Player *player;
    int frame;

    EVENT_GetDate(NULL, &date);
    if (!SCENE_IsAdded(&hourClock))
        SCENE_AddAnim(&hourClock, -1, -1, -1);
    frame = date.tm_min;
    player = hourClock.player;
    if (frame != PLAYER_GetFrame(player)) {
        PLAYER_ShowFrame(player, frame);
        SCENE_InvalidateAnim(&hourClock, NULL);
    }
    if (!SCENE_IsAdded(&minuteClock))
        SCENE_AddAnim(&minuteClock, -1, -1, 0);
    player = minuteClock.player;
    frame = date.tm_hour % 12 * 5 + date.tm_min / 12;
    if (frame != PLAYER_GetFrame(player)) {
        PLAYER_ShowFrame(player, frame);
        SCENE_InvalidateAnim(&minuteClock, NULL);
    }
}

static void gametrivia_Start(void)
{
    GAME_SetInProgress(1);
    if (SCENE_IsAdded(&startAnim))
        SCENE_RemoveAnim(&startAnim);
    score = 0;
    correctCount = 0;
    roundFirst = 0;
    gametrivia_PrintScore();
    gametrivia_ResetCorrectCount();
    gametrivia_PrintProgress();
    gametrivia_PrepareRound(gametrivia_GetRound(0));
    gametrivia_AskQuestion(0);
}

static Round *gametrivia_GetRound(int number)
{
    int end = 0;
    int i;

    gametrivia_CountQuestions();
    for (i = 0; i < roundCount; i++) {
        Round *round = &rounds[i];

        end += round->questions;
        if (number < end)
            return round;
    }
    return NULL;
}

static int gametrivia_CountQuestions(void)
{
    int count = 0;
    int i;

    for (i = 0; i < roundCount; i++)
        count += rounds[i].questions;
    return count;
}

static void gametrivia_PrintScore(void)
{
    char text[TEXT_SIZE];

    sprintf(text, "%d", score);
    LABEL_Print(&scoreLabel, &font, text, ALIGN_RIGHT | ALIGN_MIDDLE);
}

static void gametrivia_PrintProgress(void)
{
    char text[TEXT_SIZE];
    int total = gametrivia_CountQuestions();
    int current = CLAMP(question + 1, 0, total);

    PROGRESS_SetValue(progressBar, (float)current / total);
    sprintf(text, "%d / %d", current, total);
    LABEL_Print(&progressLabel, &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void gametrivia_ResetCorrectCount(void)
{
    char text[TEXT_SIZE];

    correctCount = 0;
    PROGRESS_SetValue(correctBar, 0);
    sprintf(text, "%d / %d", 0, 0);
    LABEL_Print(&correctLabel, &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void gametrivia_AskQuestion(int number)
{
    Question *asked;
    Point size;
    int x, y;
    int time;

    question = number;
    asked = gametrivia_GetQuestion();
    if (EVENT_IsDragging())
        EVENT_Drop();
    if (questionSound) {
        SOUND_Destroy(questionSound);
        questionSound = NULL;
    }
    if (SCENE_IsAdded(&imageAnim))
        SCENE_RemoveAnim(&imageAnim);
    asked->asked = (unsigned int)EVENT_GetDate(NULL, NULL) / MINUTE - ASKED_EPOCH;
    sprintf(imageAnim.name, "image\\%s", asked->image);
    if (asked->sound) {
        questionSound = SCENE_LoadSound(asked->sound);
        gametrivia_PlayQuestionSound();
    }
    RECT_GetSize((Rect *)&imageRect, &size.x, &size.y);
    x = imageRect.left + size.x / 2;
    y = imageRect.top + size.y / 2;
    SCENE_AddAnim(&imageAnim, -1, -1, IMAGE_Z);
    SCENE_CenterAnim(&imageAnim, x, y);
    imageAnim.defaultX = imageAnim.x;
    imageAnim.defaultY = imageAnim.y;
    if (asked->text)
        gametrivia_DrawQuestionText(&imageAnim, asked->text);
    gametrivia_PrintProgress();
    {
        Round *round = gametrivia_GetRound(number);

        time = EVENT_GetTime();
        deadline = round->time + time;
    }
    gametrivia_UpdateTime(time);
    gametrivia_SetState(STATE_ASKING);
}

static Question *gametrivia_GetQuestion(void)
{
    gametrivia_GetCurrentRound();
    return questionOrder[question - roundFirst];
}

static Round *gametrivia_GetCurrentRound(void)
{
    return gametrivia_GetRound(question);
}

static void gametrivia_PlayQuestionSound(void)
{
    if (questionSound) {
        SCENE_PlaySound(questionSound, 0);
        SCENE_AddAnim(&radioAnim, -1, -1, 0);
    }
}

static int gametrivia_UpdateTime(int time)
{
    char text[TEXT_SIZE];
    Round *round;
    int left;

    if (gametrivia_IsTimeUp(time))
        return 0;
    left = deadline - time;
    sprintf(text, "%02d:%02d", left / SECOND, left % SECOND / 10);
    round = gametrivia_GetCurrentRound();
    PROGRESS_SetValue(timeBar, (float)left / round->time);
    return 1;
}

static int gametrivia_IsTimeUp(int time)
{
    return deadline < time;
}

static void gametrivia_DrawQuestionText(Anim *anim, char *text)
{
    Rect rect = {5, 5, 105, 95};
    Point size;
    Point position;

    RECT_GetSize(&rect, &size.x, &size.y);
    size.y = DRAW_GetTextHeight(&textFont, text, size.x);
    RECT_Align(&position.x, &position.y, size.x, size.y, &rect, ALIGN_MIDDLE);
    RECT_Make(&rect, position.x, position.y, size.x, size.y);
    DRAW_PrintWrappedAligned(anim->surface, &rect, &textFont, 0, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void gametrivia_PrepareRound(Round *round)
{
    gametrivia_SortAnswers(round->difficulty);
    gametrivia_SortQuestions(round->difficulty, round->scenes);
    gametrivia_ShowPictures(round);
}

static int gametrivia_SortAnswers(int difficulty)
{
    float low, high;
    int i;

    for (i = 0; i < answerCount; i++) {
        Answer *answer = &answers[i];

        answer->weight = gametrivia_AverageAsked(answer, difficulty);
        answerOrder[i] = answer;
    }
    qsort(answerOrder, answerCount, sizeof(answerOrder[0]), gametrivia_CompareAnswers);
    low = answerOrder[0]->weight;
    high = answerOrder[answerCount - 1]->weight;
    for (i = 0; i < answerCount; i++)
        answerOrder[i]->weight += gametrivia_Noise(low, high);
    qsort(answerOrder, answerCount, sizeof(answerOrder[0]), gametrivia_CompareAnswers);
    return answerCount;
}

static int gametrivia_CompareAnswers(const void *left, const void *right)
{
    float a = (*(Answer **)left)->weight;
    float b = (*(Answer **)right)->weight;

    if (a == b)
        return 0;
    if (a < b)
        return -1;
    return 1;
}

static Unrounded gametrivia_AverageAsked(Answer *answer, int difficulty)
{
    Question *first = &questions[answer->firstQuestion];
    Question *end = &first[answer->questionCount];
    unsigned int sum = 0;
    int count = 0;

    for (; first < end; first++) {
        if (first->difficulty == difficulty) {
            sum += first->asked;
            count++;
        }
    }
    return (Unrounded)sum / count;
}

static Unrounded gametrivia_Noise(float low, float high)
{
    Unrounded factor = EVENT_RandomRange(-100, 100) * 0.01f;

    return factor * ((high - low) * 0.25f + 10.0f);
}

static int gametrivia_SortQuestions(int difficulty, int scenes)
{
    float low, high;
    int count = 0;
    int i;

    memset(questionOrder, 0, questionCount * sizeof(questionOrder[0]));
    for (i = 0; i < scenes; i++) {
        Question *item = &questions[answerOrder[i]->firstQuestion];
        Question *end = &item[answerOrder[i]->questionCount];

        for (; item < end; item++) {
            if (item->difficulty == difficulty) {
                item->weight = (float)item->asked;
                questionOrder[count++] = item;
            }
        }
    }
    qsort(questionOrder, count, sizeof(questionOrder[0]), gametrivia_CompareWeights);
    low = questionOrder[0]->weight;
    high = questionOrder[count - 1]->weight;
    for (i = 0; i < count; i++)
        questionOrder[i]->weight += gametrivia_Noise(low, high);
    qsort(questionOrder, count, sizeof(questionOrder[0]), gametrivia_CompareWeights);
    return count;
}

static int gametrivia_CompareWeights(const void *left, const void *right)
{
    float a = (*(Question **)left)->weight;
    float b = (*(Question **)right)->weight;

    if (a == b)
        return 0;
    if (a < b)
        return -1;
    return 1;
}

static void gametrivia_ShowPictures(Round *round)
{
    char key[KEY_SIZE];
    Point position;
    int i;

    if (SCENE_IsAdded(&frameAnim))
        SCENE_RemoveAnim(&frameAnim);
    for (i = 0; i < PICTURE_COUNT; i++) {
        if (SCENE_IsAdded(&pictures[i]))
            SCENE_RemoveAnim(&pictures[i]);
    }
    sprintf(frameAnim.name, "set%d\\frame", round->scenes);
    sprintf(key, "set%d_frame_x", round->scenes);
    position.x = INI_GetInt(ini, "scenes", key, 0);
    sprintf(key, "set%d_frame_y", round->scenes);
    position.y = INI_GetInt(ini, "scenes", key, 0);
    SCENE_AddAnim(&frameAnim, position.x, position.y, FRAME_Z);
    for (i = 0; i < round->scenes; i++) {
        Answer *answer = answerOrder[i];
        Anim *picture = &pictures[i];

        sprintf(key, "set%d_%d_x", round->scenes, i + 1);
        position.x = INI_GetInt(ini, "scenes", key, 0);
        sprintf(key, "set%d_%d_y", round->scenes, i + 1);
        position.y = INI_GetInt(ini, "scenes", key, 0);
        sprintf(picture->name, "set%d\\%d\\%d_pictures%04d", round->scenes, i + 1, round->scenes, answer->name);
        picture->visible = 1;
        picture->transparent = 1;
        picture->hotspot = answer->scene + PICTURE_HOTSPOT;
        SCENE_AddAnim(picture, position.x, position.y, PICTURE_Z);
    }
}

static void gametrivia_Load(void)
{
    char key[KEY_SIZE];
    int counts[SCENE_INI_COUNT];
    int *asked;
    int first;
    int i;

    ini = INI_Load(SCENE_GetPath("trivia.ini"));
    roundCount = gametrivia_CountKeys(ini, "round", "questions%d");
    rounds = malloc(roundCount * sizeof(rounds[0]));
    for (i = 0; i < roundCount; i++) {
        Round *round = &rounds[i];

        sprintf(key, "questions%d", i);
        round->questions = INI_GetInt(ini, "round", key, 0);
        sprintf(key, "difficulty%d_%d", i, playerDifficulty);
        round->difficulty = INI_GetInt(ini, "round", key, 0);
        sprintf(key, "time%d_%d", i, playerDifficulty);
        round->time = INI_GetInt(ini, "round", key, 0);
        sprintf(key, "scenes%d", i);
        round->scenes = INI_GetInt(ini, "round", key, 0);
        sprintf(key, "basepoints%d", i);
        round->basePoints = INI_GetInt(ini, "round", key, 0);
        sprintf(key, "secpoints%d", i);
        round->secondPoints = INI_GetInt(ini, "round", key, 0);
    }
    first = 0;
    questionCount = 0;
    for (i = 0; i < SCENE_INI_COUNT; i++) {
        Ini *source = INI_Load(SCENE_GetPath(sceneFiles[i]));

        counts[i] = gametrivia_CountKeys(source, "questions", "scene%d");
        sceneInis[i] = source;
        questionCount += counts[i];
    }
    questions = malloc(questionCount * sizeof(questions[0]));
    questionOrder = malloc(questionCount * sizeof(questionOrder[0]));
    for (i = 0; i < SCENE_INI_COUNT; i++) {
        Ini *source = sceneInis[i];
        Question defaults;

        defaults.image = INI_GetString(source, "default", "image", NULL);
        defaults.mouse = INI_GetString(source, "default", "mouse", NULL);
        defaults.text = INI_GetString(source, "default", "text", NULL);
        defaults.sound = INI_GetString(source, "default", "sound", NULL);
        gametrivia_LoadQuestions(source, first, counts[i], &defaults);
        first += counts[i];
    }
    {
        int size = questionCount * sizeof(asked[0]);

        asked = malloc(size);
        memset(asked, 0, size);
        PROFILE_GetSectionData(DATA_ASKED, asked, size);
    }
    for (i = 0; i < questionCount; i++)
        questions[i].asked = asked[i];
    free(asked);
    qsort(questions, questionCount, sizeof(questions[0]), gametrivia_CompareQuestions);
    answerCount = gametrivia_CountKeys(ini, "answers", "scene%d");
    answers = malloc(answerCount * sizeof(answers[0]));
    answerOrder = malloc(answerCount * sizeof(answerOrder[0]));
    for (i = 0; i < answerCount; i++) {
        Answer *answer = &answers[i];

        answer->id = i;
        sprintf(key, "scene%d", i);
        answer->scene = INI_GetInt(ini, "answers", key, 0);
        sprintf(key, "name%d", i);
        answer->name = INI_GetInt(ini, "answers", key, 0);
        gametrivia_FindQuestions(answer);
    }
}

static int gametrivia_CompareQuestions(const void *left, const void *right)
{
    const Question *a = left;
    const Question *b = right;
    int difference = a->scene - b->scene;

    if (difference)
        return difference;
    difference = a->difficulty - b->difficulty;
    if (difference)
        return difference;
    difference = a->asked - b->asked;
    if (difference)
        return difference;
    return a->id - b->id;
}

static int gametrivia_CountKeys(Ini *source, char *section, char *format)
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

static void gametrivia_FindQuestions(Answer *answer)
{
    int i;

    for (i = 0; i < questionCount; i++) {
        if (questions[i].scene == answer->scene)
            break;
    }
    answer->firstQuestion = i;
    for (; i < questionCount; i++) {
        if (questions[i].scene != answer->scene)
            break;
    }
    answer->questionCount = i - answer->firstQuestion;
}

static void gametrivia_LoadQuestions(Ini *source, int first, int count, Question *defaults)
{
    char key[KEY_SIZE];
    int i;

    for (i = 0; i < count; i++) {
        Question *item = &questions[first + i];

        item->id = first + i;
        sprintf(key, "difficulty%d", i);
        item->difficulty = INI_GetInt(source, "questions", key, 0);
        sprintf(key, "image%d", i);
        item->image = INI_GetString(source, "questions", key, defaults->image);
        sprintf(key, "mouse%d", i);
        item->mouse = INI_GetString(source, "questions", key, defaults->mouse);
        if (!item->mouse)
            item->mouse = item->image;
        sprintf(key, "text%d", i);
        item->text = INI_GetString(source, "questions", key, defaults->text);
        sprintf(key, "sound%d", i);
        item->sound = INI_GetString(source, "questions", key, defaults->sound);
        sprintf(key, "scene%d", i);
        item->scene = INI_GetInt(source, "questions", key, 0);
    }
}

static void gametrivia_CreateControls(void)
{
    BITFONT_Load(&font, "Amerigo BT_10_");
    BITFONT_Load(&textFont, "Comic Sans MS_10_b");
    BITFONT_Load(&largeFont, "Amerigo BT_14_");
    LABEL_CreateInRect(&titleLabel, (Rect *)&titleRect, UI_Z);
    LABEL_CreateText(&scoreCaption, (Rect *)&scoreRect, UI_Z, &font, LANGUAGE_GetText("gametrivia:SCORE"),
        ALIGN_MIDDLE);
    LABEL_CreateText(&progressCaption, (Rect *)&progressCaptionRect, UI_Z, &font,
        LANGUAGE_GetText("gametrivia:PROGRESS"), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&correctCaption, (Rect *)&correctCaptionRect, UI_Z, &font, LANGUAGE_GetText("gametrivia:CORRECT"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, UI_Z);
    LABEL_CreateInRect(&progressLabel, (Rect *)&progressRect, UI_Z);
    LABEL_CreateInRect(&correctLabel, (Rect *)&correctRect, UI_Z);
    BUTTON_Init();
    BUTTON_SetZ(BUTTON_Z);
    BUTTON_SetFont(&font);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_SOUND, 8, 517, "button_0", "button_1", "button_2", NULL, LANGUAGE_GetText("gametrivia:SOUND"),
        NULL, 0);
    correctBar = PROGRESS_Create(144, 550, UI_Z, "correct", 0, PROGRESS_HORIZONTAL);
    progressBar = PROGRESS_Create(144, 571, UI_Z, "progress", 0, PROGRESS_HORIZONTAL);
    timeBar = PROGRESS_Create(580, 558, UI_Z, "time", 0, PROGRESS_HORIZONTAL);
}

static void gametrivia_End(void)
{
    gametrivia_DestroyControls();
    gametrivia_Unload();
    if (questionSound) {
        SOUND_Destroy(questionSound);
        questionSound = NULL;
    }
}

static void gametrivia_Unload(void)
{
    int size = questionCount * sizeof(int);
    int *asked = malloc(size);
    int i;

    for (i = 0; i < questionCount; i++)
        asked[questions[i].id] = questions[i].asked;
    PROFILE_SetSectionData(DATA_ASKED, asked, size);
    free(asked);
    INI_Free(ini);
    ini = NULL;
    for (i = 0; i < SCENE_INI_COUNT; i++) {
        INI_Free(sceneInis[i]);
        sceneInis[i] = NULL;
    }
    free(questions);
    free(questionOrder);
    free(answers);
    free(answerOrder);
    free(rounds);
    questions = NULL;
    questionOrder = NULL;
    answers = NULL;
    answerOrder = NULL;
    rounds = NULL;
    questionCount = 0;
    answerCount = 0;
    roundCount = 0;
}

static void gametrivia_DestroyControls(void)
{
    PROGRESS_Destroy(progressBar);
    PROGRESS_Destroy(correctBar);
    PROGRESS_Destroy(timeBar);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&scoreCaption);
    LABEL_Destroy(&progressCaption);
    LABEL_Destroy(&correctCaption);
    LABEL_Destroy(&progressLabel);
    LABEL_Destroy(&correctLabel);
    LABEL_Destroy(&scoreLabel);
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&textFont);
    DRAW_DestroyFont(&largeFont);
}

static void gametrivia_MouseDown(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_START:
        gametrivia_Start();
        break;
    case HOTSPOT_IMAGE: {
        Question *asked = gametrivia_GetQuestion();

        if (state == STATE_ASKING) {
            sprintf(draggedAnim.name, "mouse\\%s", asked->mouse);
            SCENE_AddAnim(&draggedAnim, x, y, DRAGGED_Z);
            SCENE_CenterAnim(&draggedAnim, x, y);
            SCENE_PlayAnimClone(&clickAnim);
            EVENT_BeginDrag(&draggedAnim, (intptr_t)asked);
        }
        break;
    }
    case HOTSPOT_RADIO:
        gametrivia_PlayQuestionSound();
        break;
    }
}

static void gametrivia_AnimStarted(Anim *anim)
{
    if (gametrivia_IndexOf(pictureAnims, anim) >= 0)
        SCENE_PlayAnim(&shutterAnim);
}

static void gametrivia_AnimFinished(Anim *anim)
{
    if (gametrivia_IndexOf(pictureAnims, anim) >= 0)
        gametrivia_NextQuestion();
    if (anim == &shutterAnim)
        SCENE_RemoveAnim(anim);
}

static void gametrivia_NextQuestion(void)
{
    int number = question;

    if (number + 1 < gametrivia_CountQuestions()) {
        Round *round = gametrivia_GetRound(number);
        Round *next = gametrivia_GetRound(number + 1);

        if (round != next) {
            roundFirst += round->questions;
            gametrivia_PrepareRound(next);
        }
        gametrivia_AskQuestion(number + 1);
    } else {
        gametrivia_GameOver();
    }
}

static void gametrivia_GameOver(void)
{
    GAME_SetInProgress(0);
    gametrivia_SetState(STATE_IDLE);
    question = gametrivia_CountQuestions();
    gametrivia_PrintProgress();
    if (SCENE_IsAdded(&imageAnim))
        SCENE_RemoveAnim(&imageAnim);
    if (!TOURNAMENT_IsActive()) {
        char text[MESSAGE_SIZE];

        sprintf(text, LANGUAGE_GetText("gametrivia:GAMEOVER"), correctCount, gametrivia_CountQuestions());
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), text, MSGDLG_OK);
    }
    HISCORE_SubmitQuizScore(NULL, score, (int *)scoreLimits);
    if (!TOURNAMENT_IsActive())
        SCENE_AddAnim(&startAnim, -1, -1, START_Z);
}

static void gametrivia_Tick(void)
{
    if (SCENE_IsAdded(&radioAnim) && (!questionSound || !SOUND_IsPlaying(questionSound)))
        SCENE_RemoveAnim(&radioAnim);
    if (state == STATE_ASKING && !gametrivia_UpdateTime(EVENT_GetTime())) {
        if (EVENT_IsDragging())
            EVENT_Drop();
        SCENE_PlayAnimClone(&timeoutAnim);
        gametrivia_PrintCorrectCount();
        gametrivia_React(0);
    }
}

static void gametrivia_PrintCorrectCount(void)
{
    char text[TEXT_SIZE];

    int total = gametrivia_CountQuestions();

    PROGRESS_SetValue(correctBar, (float)correctCount / total);
    sprintf(text, "%d / %d", correctCount, question + 1);
    LABEL_Print(&correctLabel, &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void gametrivia_React(int right)
{
    int count = gametrivia_CountAnims(pictureAnims);
    int drawn = question + count;
    int index = BAG_Draw(&drawn, &reactionMask, count);

    if (!right) {
        count--;
        if (index == count)
            index = 0;
    }
    gametrivia_SetState(STATE_ANSWERED);
    ANIMSEQ_PlayAnim(pictureAnims[index]);
}

static int gametrivia_CountAnims(Anim **anims)
{
    int count;

    for (count = 0; anims[count]; count++)
        ;
    return count;
}

static void gametrivia_Timer(int position, intptr_t data)
{
    gametrivia_UpdateClock();
}

static void gametrivia_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    case HOTSPOT_SOUND:
        gametrivia_PlayQuestionSound();
        break;
    }
}

static int gametrivia_KeyPress(int key)
{
    return key != ' ';
}

static void gametrivia_Drop(int hotspot, int x, int y, Anim *anim, Question *asked)
{
    int right = 0;
    int time;

    SCENE_RemoveAnim(anim);
    time = EVENT_GetTime();
    if (!gametrivia_IsTimeUp(time)) {
        hotspot -= PICTURE_HOTSPOT;
        if (!gametrivia_HasScene(hotspot)) {
            SCENE_PlayAnimClone(&missAnim);
            return;
        }
        if (hotspot == asked->scene) {
            Round *round;
            int seconds;

            right = 1;
            SCENE_PlayAnimClone(&correctAnim);
            correctCount++;
            round = gametrivia_GetCurrentRound();
            seconds = (deadline - time) / SECOND;
            if (seconds < 0)
                seconds = 0;
            score += round->basePoints;
            score += round->secondPoints * seconds;
            gametrivia_PrintScore();
        } else {
            SCENE_PlayAnimClone(&wrongAnim);
        }
        gametrivia_PrintCorrectCount();
        gametrivia_React(right);
    }
}

static int gametrivia_HasScene(int number)
{
    int i;

    for (i = 0; i < answerCount; i++) {
        if (answers[i].scene == number)
            return 1;
    }
    return 0;
}

static int gametrivia_IndexOf(Anim **anims, Anim *anim)
{
    int i;

    for (i = 0; anims[i]; i++) {
        if (anims[i] == anim)
            return i;
    }
    return -1;
}
