#include "games/wheelbarrow.h"

#include <stdio.h>
#include <string.h>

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
#include "engine/utils.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define FRUIT_COUNT 10
#define LOAD_COUNT 12
#define PIE_COUNT 10
#define START_COUNT 10
#define BOUNCE_COUNT 5
#define SURFACE_COUNT 4

#define LIFE_COUNT 3
#define BASKET_SIZE 24
#define BASKET_FRAMES 4
#define LOAD_FRAMES 6
#define APPLE_POINTS 20
#define PIE_POINTS 500
#define LIFE_SCORE 3000
#define ROTTEN_PERCENT 10
#define TOURNAMENT_PIES 3

#define SPAWN_DELAY 2000
#define SPAWN_INTERVAL 3750
#define SPAWN_SPEEDUP 300
#define MAX_STEP 0.1f
#define GRAVITY 600.0f
#define DUMP_X 60.0f
#define CART_X 324.0f
#define CART_Y 478
#define CART_SPEED 300.0f
#define CART_MIN_X 55.0f
#define CART_MAX_X 578.0f
#define BOTTOM_Y 620.0f

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_START
};

enum {
    CART_LEFT,
    CART_RIGHT
};

enum {
    CART_NEUTRAL,
    CART_CYCLE,
    CART_STOP,
    CART_DUMP,
    CART_JUMP
};

enum {
    FRUIT_APPLE,
    FRUIT_ROTTEN
};

enum {
    FRUIT_APPEAR,
    FRUIT_FALL,
    FRUIT_SPLAT
};

enum {
    SURFACE_ROOF,
    SURFACE_EDGE,
    SURFACE_BEAM,
    SURFACE_GROUND
};

enum {
    TIMER_SPAWN
};

typedef struct {
    int playing;
    int score;
    int pies;
    int delivered;
    int lives;
} Game;

typedef struct {
    Anim anim;
    float x;
    int direction;
    float speed;
    int load;
    int mode;
} Cart;

typedef struct {
    int used;
    int type;
    float x;
    float y;
    int bounces;
    float speed;
    int state;
    Anim anim;
} Fruit;

typedef struct {
    int x;
    int y;
    int bounces;
} Start;

typedef struct {
    int y;
    int surface;
} Bounce;

static int wheelbarrow_HandleEvent(Event *event);
static void wheelbarrow_Begin(intptr_t data);
static void wheelbarrow_ShowStart(void);
static void wheelbarrow_InitLoad(void);
static void wheelbarrow_InitPies(void);
static void wheelbarrow_StartGame(int pies);
static void wheelbarrow_HideStart(void);
static void wheelbarrow_ClearFruits(void);
static void wheelbarrow_RemoveFruit(Fruit *fruit);
static void wheelbarrow_ShowBasket(int count);
static void wheelbarrow_SetCartMode(int mode);
static int wheelbarrow_GetLoadFrame(void);
static void wheelbarrow_ShowLoad(int count);
static void wheelbarrow_ShowLives(int lives);
static void wheelbarrow_ShowScore(int score);
static void wheelbarrow_SetPies(int pies);
static void wheelbarrow_SetSpawnTimer(int interval);
static void wheelbarrow_ShowPies(int count);
static void wheelbarrow_End(void);
static void wheelbarrow_MouseDown(int hotspot, int x, int y);
static void wheelbarrow_KeyPress(int key);
static void wheelbarrow_Dump(void);
static void wheelbarrow_PlaySound(char *name, int count);
static void wheelbarrow_KeyRelease(int key);
static void wheelbarrow_ButtonClick(int hotspot, int x, int y);
static void wheelbarrow_AnimFinished(Anim *anim);
static Fruit *wheelbarrow_FindFruit(Anim *anim);
static void wheelbarrow_ResumeControl(void);
static void wheelbarrow_AddScore(int points);
static void wheelbarrow_FruitFinished(Fruit *fruit);
static void wheelbarrow_ShowFruit(Fruit *fruit, int state);
static int wheelbarrow_GetDepth(Fruit *fruit);
static void wheelbarrow_DumpDone(void);
static void wheelbarrow_Tick(void);
static void wheelbarrow_Update(void);
static void wheelbarrow_MoveCart(float time);
static int wheelbarrow_MoveFruits(float time);
static void wheelbarrow_GetCartRect(Rect *rect);
static void wheelbarrow_OffsetRect(Rect *source, int x, int y, Rect *dest);
static int wheelbarrow_MoveFruit(Fruit *fruit, Rect *cartRect, float time);
static int wheelbarrow_StepFruit(Fruit *fruit, float time);
static int wheelbarrow_LoseLife(void);
static void wheelbarrow_PlayBounceSound(Fruit *fruit, int surface);
static void wheelbarrow_GameOver(void);
static void wheelbarrow_Timer(int position, intptr_t data);
static void wheelbarrow_SpawnFruit(void);
static Fruit *wheelbarrow_FindFreeFruit(void);

static const float bounciness[SURFACE_COUNT] = {0.5f, 0.8f, 0.3f, 0.2f};
static const Rect scoreCaptionRect = {6, 85, 85, 110};
static const Rect scoreRect = {6, 110, 85, 135};
static const Rect livesCaptionRect = {715, 85, 795, 110};
static const Rect livesRect = {715, 110, 795, 135};
static const Start starts[START_COUNT] = {{145, 191, 1}, {193, 78, 0}, {247, 166, 2}, {321, 182, 2}, {389, 103, 1},
    {504, 193, 2}, {522, 116, 2}, {603, 75, 0}, {642, 144, 1}, {649, 231, 0}};
static const Bounce bounces[BOUNCE_COUNT] = {
    {273, SURFACE_ROOF}, {300, SURFACE_ROOF}, {335, SURFACE_ROOF}, {362, SURFACE_EDGE}, {570, SURFACE_GROUND}};
static const int limits[HISCORE_LEVELS] = {2500, 5000, 10000, 15000};

static char *directionNames[] = {"left", "right"};
static char *modeNames[] = {"neutral", "cycle", "stop", "dump"};

static Anim sound = {" ", 1};
static Anim pickup = {"pickup", 1, 1, 1, 0, 0, 0, 478};
static Anim putdown = {"putdown", 1, 1, 1, 0, 0, 0, 475};
static Anim pie = {"pie", 1, 1, 1, 0, 0, 312, 403};
static Anim basket = {" ", 0, 1, 1, 0, 0, 54, 535};
static Anim birds = {"birds", 1, 0, 0, 1};
static Anim start = {"start", 0, 1, 1, 0, HOTSPOT_START, 353, 267};

Scene WHEELBARROW_scene = {SCENE_SUBGAME, "wheelbarrow", "pee", "wheelbarrow:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, wheelbarrow_HandleEvent, SCENE_HIDES_CURSOR};

static Anim lifeCaption;
static Game game;
static Anim startLabel;
static int basketSize;
static Cart cart;
static Anim loadAnims[LOAD_COUNT];
static int lastTime;
static Timer *spawnTimer;
static Anim pieAnims[PIE_COUNT];
static Fruit fruits[FRUIT_COUNT];
static Anim scoreLabel;
static Anim livesLabel;
static Font labelFont;
static Font numberFont;
static Anim scoreCaption;

static int wheelbarrow_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        wheelbarrow_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        wheelbarrow_End();
        break;
    case EVENT_MOUSE_DOWN:
        wheelbarrow_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        wheelbarrow_KeyPress(event->position);
        break;
    case EVENT_KEY_RELEASE:
        wheelbarrow_KeyRelease(event->position);
        break;
    case EVENT_BUTTON_CLICK:
        wheelbarrow_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        wheelbarrow_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        wheelbarrow_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        wheelbarrow_Tick();
        break;
    }
    return 0;
}

static void wheelbarrow_Begin(intptr_t data)
{
    int playerLevel;

    memset(&game, 0, sizeof(game));
    BITFONT_Load(&labelFont, "Amerigo BT_14_");
    BITFONT_Load(&numberFont, "Amerigo BT_14_");
    BUTTON_Init();
    BUTTON_SetZ(100);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    LABEL_CreateText(&scoreCaption, (Rect *)&scoreCaptionRect, 200, &labelFont, LANGUAGE_GetText("wheelbarrow:SCORE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, 200);
    LABEL_CreateText(&lifeCaption, (Rect *)&livesCaptionRect, 200, &labelFont, LANGUAGE_GetText("wheelbarrow:LIFE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&livesLabel, (Rect *)&livesRect, 200);
    basketSize = 0;
    wheelbarrow_InitLoad();
    wheelbarrow_InitPies();
    wheelbarrow_ShowStart();
    MUSIC_Play("subgame18", 0);
    if (!GAME_isOriginal)
        SCENE_PlayAnim(&birds);
    basketSize = BASKET_SIZE;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        TOURNAMENT_GetPlayer(NULL, &playerLevel);
        wheelbarrow_StartGame(playerLevel * TOURNAMENT_PIES);
    }
}

static void wheelbarrow_ShowStart(void)
{
    if (!SCENE_IsAdded(&start))
        SCENE_AddAnim(&start, -1, -1, 100);
    LABEL_Create(&startLabel, start.defaultX + 3, start.defaultY + 29, 89, 33, 101);
    LABEL_Print(&startLabel, &labelFont, LANGUAGE_GetText("wheelbarrow:START"), ALIGN_CENTER | ALIGN_MIDDLE);
}

static void wheelbarrow_InitLoad(void)
{
    int i;

    for (i = 0; i < LOAD_COUNT; i++) {
        Anim *anim = &loadAnims[i];

        memset(anim, 0, sizeof(*anim));
        strcpy(anim->name, "apple");
        anim->animated = 0;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 0;
        anim->hotspot = HOTSPOT_NONE;
        anim->defaultX = 208 + i * 30;
        anim->defaultY = 3;
    }
}

static void wheelbarrow_InitPies(void)
{
    int i;

    for (i = 0; i < PIE_COUNT; i++) {
        Anim *anim = &pieAnims[i];

        memset(anim, 0, sizeof(*anim));
        strcpy(anim->name, "pie");
        anim->animated = 0;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 0;
        anim->hotspot = HOTSPOT_NONE;
        anim->defaultX = 732;
        anim->defaultY = 546 - i * 10;
    }
}

static void wheelbarrow_StartGame(int pies)
{
    GAME_SetInProgress(1);
    wheelbarrow_HideStart();
    wheelbarrow_ClearFruits();
    if (SCENE_IsAdded(&cart.anim))
        SCENE_RemoveAnim(&cart.anim);
    memset(&cart, 0, sizeof(cart));
    memset(&game, 0, sizeof(game));
    cart.x = CART_X;
    cart.speed = CART_SPEED;
    cart.direction = CART_LEFT;
    wheelbarrow_SetCartMode(CART_NEUTRAL);
    wheelbarrow_ShowLoad(cart.load);
    game.playing = 1;
    game.pies = pies;
    game.lives = LIFE_COUNT;
    wheelbarrow_ShowScore(game.score);
    wheelbarrow_ShowLives(game.lives);
    wheelbarrow_SetPies(game.pies);
    wheelbarrow_ShowBasket(game.delivered);
    lastTime = EVENT_GetTime();
}

static void wheelbarrow_HideStart(void)
{
    if (SCENE_IsAdded(&start))
        SCENE_RemoveAnim(&start);
    LABEL_Destroy(&startLabel);
}

static void wheelbarrow_ClearFruits(void)
{
    int i;

    for (i = 0; i < FRUIT_COUNT; i++) {
        if (fruits[i].used)
            wheelbarrow_RemoveFruit(&fruits[i]);
    }
}

static void wheelbarrow_RemoveFruit(Fruit *fruit)
{
    if (SCENE_IsAdded(&fruit->anim))
        SCENE_RemoveAnim(&fruit->anim);
    fruit->used = 0;
}

static void wheelbarrow_ShowBasket(int count)
{
    if (SCENE_IsAdded(&basket))
        SCENE_RemoveAnim(&basket);
    if (count >= 0) {
        int frame = UTILS_Divide(count * BASKET_FRAMES, basketSize);

        sprintf(basket.name, "basket%d", CLAMP(frame, 0, BASKET_FRAMES - 1));
        SCENE_AddAnim(&basket, -1, -1, 50);
    }
}

static void wheelbarrow_SetCartMode(int mode)
{
    char name[32];

    sprintf(name, "%s_%s%d", directionNames[cart.direction], modeNames[mode], wheelbarrow_GetLoadFrame());
    if (SCENE_IsAdded(&cart.anim))
        SCENE_RemoveAnim(&cart.anim);
    strcpy(cart.anim.name, name);
    cart.anim.animated = mode != CART_NEUTRAL;
    cart.anim.visible = 1;
    cart.anim.transparent = 1;
    cart.anim.flags = mode == CART_CYCLE;
    SCENE_AddAnim(&cart.anim, ROUNDF(cart.x), CART_Y, 100);
    if (cart.anim.animated)
        SCENE_StartAnim(&cart.anim);
    cart.mode = mode;
}

static int wheelbarrow_GetLoadFrame(void)
{
    int frame = cart.load * (LOAD_FRAMES - 1) / LOAD_COUNT;

    return CLAMP(frame, 0, LOAD_FRAMES - 1);
}

static void wheelbarrow_ShowLoad(int count)
{
    int i;

    for (i = 0; i < LOAD_COUNT; i++) {
        if (!SCENE_IsAdded(&loadAnims[i]) && i < count)
            SCENE_AddAnim(&loadAnims[i], -1, -1, 100);
        else if (SCENE_IsAdded(&loadAnims[i]) && count <= i)
            SCENE_RemoveAnim(&loadAnims[i]);
    }
}

static void wheelbarrow_ShowLives(int lives)
{
    char text[8];

    sprintf(text, "%d", lives);
    LABEL_Print(&livesLabel, &numberFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void wheelbarrow_ShowScore(int score)
{
    char text[12];

    sprintf(text, "%d", score);
    LABEL_Print(&scoreLabel, &numberFont, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void wheelbarrow_SetPies(int pies)
{
    wheelbarrow_ShowPies(pies);
    wheelbarrow_SetSpawnTimer(SPAWN_INTERVAL - pies * SPAWN_SPEEDUP);
}

static void wheelbarrow_SetSpawnTimer(int interval)
{
    if (spawnTimer) {
        EVENT_RemoveTimer(spawnTimer);
        spawnTimer = NULL;
    }
    if (interval >= 0)
        spawnTimer = EVENT_AddTimer(EVENT_GetTime() + SPAWN_DELAY, interval, TIMER_SPAWN);
}

static void wheelbarrow_ShowPies(int count)
{
    int i;

    for (i = 0; i < PIE_COUNT; i++) {
        if (!SCENE_IsAdded(&pieAnims[i]) && i < count)
            SCENE_AddAnim(&pieAnims[i], -1, -1, i - 100);
        else if (SCENE_IsAdded(&pieAnims[i]) && count <= i)
            SCENE_RemoveAnim(&pieAnims[i]);
    }
}

static void wheelbarrow_End(void)
{
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&scoreCaption);
    LABEL_Destroy(&livesLabel);
    LABEL_Destroy(&lifeCaption);
    DRAW_DestroyFont(&labelFont);
    DRAW_DestroyFont(&numberFont);
}

static void wheelbarrow_MouseDown(int hotspot, int x, int y)
{
    if (hotspot == HOTSPOT_START)
        wheelbarrow_StartGame(0);
}

static void wheelbarrow_KeyPress(int key)
{
    if (game.playing && cart.mode != CART_DUMP) {
        switch (key) {
        case VK_LEFT:
            if (cart.mode != CART_CYCLE || cart.direction != CART_LEFT) {
                cart.direction = CART_LEFT;
                wheelbarrow_SetCartMode(CART_CYCLE);
            }
            break;
        case VK_UP:
            wheelbarrow_Dump();
            break;
        case VK_RIGHT:
            if (cart.mode != CART_CYCLE || cart.direction != CART_RIGHT) {
                cart.direction = CART_RIGHT;
                wheelbarrow_SetCartMode(CART_CYCLE);
            }
            break;
        }
    }
}

static void wheelbarrow_Dump(void)
{
    if (DUMP_X >= cart.x && cart.direction == CART_LEFT && cart.load > 0 && SCENE_IsAdded(&basket)) {
        wheelbarrow_PlaySound("empty", 1);
        wheelbarrow_SetCartMode(CART_DUMP);
    }
}

static void wheelbarrow_PlaySound(char *name, int count)
{
    sprintf(sound.name, "%s%d", name, EVENT_Random(count) + 1);
    SCENE_PlayAnimClone(&sound);
}

static void wheelbarrow_KeyRelease(int key)
{
    if (game.playing && cart.mode != CART_DUMP) {
        switch (key) {
        case VK_LEFT:
            if (cart.direction == CART_LEFT)
                wheelbarrow_SetCartMode(CART_NEUTRAL);
            break;
        case VK_RIGHT:
            if (cart.direction == CART_RIGHT)
                wheelbarrow_SetCartMode(CART_NEUTRAL);
            break;
        }
    }
}

static void wheelbarrow_ButtonClick(int hotspot, int x, int y)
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

static void wheelbarrow_AnimFinished(Anim *anim)
{
    Fruit *fruit = wheelbarrow_FindFruit(anim);

    if (fruit) {
        wheelbarrow_FruitFinished(fruit);
    } else if (anim == &cart.anim) {
        switch (cart.mode) {
        case CART_DUMP:
            wheelbarrow_DumpDone();
        case CART_STOP:
        case CART_JUMP:
            wheelbarrow_ResumeControl();
            break;
        }
    } else if (anim == &pickup) {
        SCENE_RemoveAnim(anim);
        SCENE_PlayAnim(&pie);
    } else if (anim == &pie) {
        SCENE_RemoveAnim(anim);
        if (game.playing) {
            game.pies++;
            wheelbarrow_SetPies(game.pies);
            wheelbarrow_AddScore(PIE_POINTS);
            SCENE_PlayAnim(&putdown);
        }
    } else if (anim == &putdown) {
        SCENE_RemoveAnim(anim);
        wheelbarrow_ShowBasket(0);
    }
}

static Fruit *wheelbarrow_FindFruit(Anim *anim)
{
    int i;

    for (i = 0; i < FRUIT_COUNT; i++) {
        Fruit *fruit = &fruits[i];

        if (fruit->used && &fruit->anim == anim)
            return fruit;
    }
    return NULL;
}

static void wheelbarrow_ResumeControl(void)
{
    int mode = CART_CYCLE;

    if (EVENT_IsKeyDown(VK_RIGHT))
        cart.direction = CART_RIGHT;
    else if (EVENT_IsKeyDown(VK_LEFT))
        cart.direction = CART_LEFT;
    else
        mode = CART_NEUTRAL;
    wheelbarrow_SetCartMode(mode);
}

static void wheelbarrow_AddScore(int points)
{
    int old = game.score;

    game.score += points;
    wheelbarrow_ShowScore(game.score);
    if (ARRAY_Divide(old, LIFE_SCORE) < game.score / LIFE_SCORE) {
        game.lives++;
        wheelbarrow_PlaySound("lifeup", 1);
        wheelbarrow_ShowLives(game.lives);
    }
}

static void wheelbarrow_FruitFinished(Fruit *fruit)
{
    switch (fruit->state) {
    case FRUIT_APPEAR:
        wheelbarrow_ShowFruit(fruit, FRUIT_FALL);
        break;
    case FRUIT_SPLAT:
        wheelbarrow_RemoveFruit(fruit);
        break;
    }
}

static void wheelbarrow_ShowFruit(Fruit *fruit, int state)
{
    if (SCENE_IsAdded(&fruit->anim))
        SCENE_RemoveAnim(&fruit->anim);
    fruit->anim.flags = state == FRUIT_FALL;
    switch (fruit->type) {
    case FRUIT_APPLE:
        sprintf(fruit->anim.name, "apple_%d", state);
        break;
    case FRUIT_ROTTEN:
        sprintf(fruit->anim.name, "rotten_%d", state);
        break;
    default:
        return;
    }
    SCENE_AddAnim(&fruit->anim, ROUNDF(fruit->x), ROUNDF(fruit->y), wheelbarrow_GetDepth(fruit));
    SCENE_CenterAnim(&fruit->anim, ROUNDF(fruit->x), ROUNDF(fruit->y));
    if (state != FRUIT_FALL)
        SCENE_StartAnim(&fruit->anim);
    fruit->state = state;
}

static int wheelbarrow_GetDepth(Fruit *fruit)
{
    return fruit - fruits + fruit->bounces * FRUIT_COUNT;
}

static void wheelbarrow_DumpDone(void)
{
    if (game.playing) {
        game.delivered += cart.load;
        wheelbarrow_AddScore(cart.load * APPLE_POINTS);
        cart.load = 0;
        wheelbarrow_ShowLoad(0);
        if (game.delivered < basketSize) {
            wheelbarrow_ShowBasket(game.delivered);
        } else {
            wheelbarrow_SetSpawnTimer(-1);
            game.delivered = 0;
            wheelbarrow_ShowBasket(-1);
            SCENE_PlayAnim(&pickup);
        }
    }
}

static void wheelbarrow_Tick(void)
{
    if (game.playing)
        wheelbarrow_Update();
}

static void wheelbarrow_Update(void)
{
    int now = EVENT_GetTime();
    float time = (now - lastTime) * 0.001f;

    lastTime = now;
    if (time >= MAX_STEP)
        time = MAX_STEP;
    wheelbarrow_MoveCart(time);
    if (!wheelbarrow_MoveFruits(time))
        wheelbarrow_GameOver();
}

static void wheelbarrow_MoveCart(float time)
{
    if (cart.mode == CART_CYCLE) {
        float step = (float)(cart.speed * time);

        switch (cart.direction) {
        case CART_LEFT:
            cart.x -= step;
            break;
        case CART_RIGHT:
            cart.x += step;
            break;
        }
        cart.x = CLAMP(cart.x, CART_MIN_X, CART_MAX_X);
        SCENE_MoveAnim(&cart.anim, ROUNDF(cart.x), CART_Y);
    }
}

static int wheelbarrow_MoveFruits(float time)
{
    Rect rect;
    int i;

    wheelbarrow_GetCartRect(&rect);
    for (i = 0; i < FRUIT_COUNT; i++) {
        if (fruits[i].used && !wheelbarrow_MoveFruit(&fruits[i], &rect, time))
            return 0;
    }
    return 1;
}

static void wheelbarrow_GetCartRect(Rect *rect)
{
    Rect leftRect = {39, 42, 94, 65};
    Rect rightRect = {57, 42, 112, 65};

    switch (cart.direction) {
    case CART_LEFT:
        wheelbarrow_OffsetRect(&leftRect, ROUNDF(cart.x), CART_Y, rect);
        break;
    case CART_RIGHT:
        wheelbarrow_OffsetRect(&rightRect, ROUNDF(cart.x), CART_Y, rect);
        break;
    }
}

static void wheelbarrow_OffsetRect(Rect *source, int x, int y, Rect *dest)
{
    Point size;

    RECT_GetSize(source, &size.x, &size.y);
    RECT_Make(dest, source->left + x, source->top + y, size.x, size.y);
}

static int wheelbarrow_MoveFruit(Fruit *fruit, Rect *cartRect, float time)
{
    if (fruit->state == FRUIT_FALL) {
        Rect before, area;

        SCENE_GetAnimRect(&fruit->anim, &before);
        if (!wheelbarrow_StepFruit(fruit, time))
            return 0;
        SCENE_GetAnimRect(&fruit->anim, &area);
        RECT_Union(&area, &area, &before);
        if (fruit->bounces == BOUNCE_COUNT - 1 && RECT_Overlaps(&area, cartRect)) {
            int frame = wheelbarrow_GetLoadFrame();

            switch (fruit->type) {
            case FRUIT_APPLE:
                if (cart.load >= LOAD_COUNT)
                    return 1;
                wheelbarrow_PlaySound("cart", 3);
                cart.load++;
                wheelbarrow_AddScore((int)((game.pies * 0.2f + 1.0f) * 10.0f));
                break;
            case FRUIT_ROTTEN:
                wheelbarrow_PlaySound("splash", 4);
                cart.load = 0;
                break;
            }
            wheelbarrow_ShowLoad(cart.load);
            wheelbarrow_RemoveFruit(fruit);
            if (frame != wheelbarrow_GetLoadFrame())
                wheelbarrow_SetCartMode(cart.mode);
        }
    }
    return 1;
}

static int wheelbarrow_StepFruit(Fruit *fruit, float time)
{
    float y = time * fruit->speed + fruit->y;

    fruit->y = y;
    fruit->speed += time * GRAVITY;
    if (BOTTOM_Y < y) {
        wheelbarrow_RemoveFruit(fruit);
        return 1;
    }
    SCENE_CenterAnim(&fruit->anim, ROUNDF(fruit->x), ROUNDF(fruit->y));
    if (fruit->bounces < BOUNCE_COUNT && bounces[fruit->bounces].y <= y) {
        int surface = bounces[fruit->bounces].surface;

        wheelbarrow_PlayBounceSound(fruit, surface);
        fruit->speed = -(bounciness[surface] * fruit->speed);
        fruit->bounces++;
        SCENE_SetAnimZ(&fruit->anim, wheelbarrow_GetDepth(fruit));
        if (!SCENE_IsPlaying(&fruit->anim))
            SCENE_StartAnim(&fruit->anim);
        if (surface == SURFACE_GROUND) {
            switch (fruit->type) {
            case FRUIT_APPLE:
                return wheelbarrow_LoseLife();
            case FRUIT_ROTTEN:
                wheelbarrow_ShowFruit(fruit, FRUIT_SPLAT);
                return 1;
            }
        }
    }
    return 1;
}

static int wheelbarrow_LoseLife(void)
{
    game.lives--;
    wheelbarrow_PlaySound("lifedown", 1);
    wheelbarrow_ShowLives(game.lives);
    return game.lives > 0;
}

static void wheelbarrow_PlayBounceSound(Fruit *fruit, int surface)
{
    switch (surface) {
    case SURFACE_ROOF:
    case SURFACE_EDGE:
        switch (fruit->type) {
        case FRUIT_APPLE:
            wheelbarrow_PlaySound("roof", 4);
            break;
        case FRUIT_ROTTEN:
            wheelbarrow_PlaySound("rotten", 3);
            break;
        }
        break;
    case SURFACE_GROUND:
        switch (fruit->type) {
        case FRUIT_APPLE:
            wheelbarrow_PlaySound("ground", 2);
            break;
        case FRUIT_ROTTEN:
            wheelbarrow_PlaySound("splash", 4);
            break;
        }
        break;
    }
}

static void wheelbarrow_GameOver(void)
{
    GAME_SetInProgress(0);
    game.playing = 0;
    wheelbarrow_SetSpawnTimer(-1);
    wheelbarrow_SetCartMode(CART_NEUTRAL);
    if (SCENE_IsAdded(&pie))
        SCENE_RemoveAnim(&pie);
    if (SCENE_IsAdded(&pickup))
        SCENE_RemoveAnim(&pickup);
    if (SCENE_IsAdded(&putdown))
        SCENE_RemoveAnim(&putdown);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("wheelbarrow:GAMEOVER"), MSGDLG_OK);
    HISCORE_SubmitScore(LANGUAGE_GetText("wheelbarrow:LONGNAME"), game.score, (int *)limits, NULL);
    if (!TOURNAMENT_IsActive()) {
        wheelbarrow_ShowStart();
        wheelbarrow_ClearFruits();
    }
}

static void wheelbarrow_Timer(int position, intptr_t data)
{
    wheelbarrow_SpawnFruit();
}

static void wheelbarrow_SpawnFruit(void)
{
    Fruit *fruit = wheelbarrow_FindFreeFruit();

    if (fruit) {
        const Start *from;

        memset(fruit, 0, sizeof(*fruit));
        fruit->used = 1;
        fruit->anim.animated = 1;
        fruit->anim.visible = 1;
        fruit->anim.transparent = 1;
        from = &starts[EVENT_Random(START_COUNT)];
        fruit->x = (float)from->x;
        fruit->y = (float)from->y;
        fruit->bounces = from->bounces;
        fruit->type = FRUIT_APPLE;
        if (EVENT_Random(100) < ROTTEN_PERCENT)
            fruit->type = FRUIT_ROTTEN;
        wheelbarrow_ShowFruit(fruit, FRUIT_APPEAR);
    }
}

static Fruit *wheelbarrow_FindFreeFruit(void)
{
    int i;

    for (i = 0; i < FRUIT_COUNT; i++) {
        Fruit *fruit = &fruits[i];

        if (!fruit->used)
            return fruit;
    }
    return NULL;
}
