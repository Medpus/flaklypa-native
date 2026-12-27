#include "games/bugzzz.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/animseq.h"
#include "engine/array.h"
#include "engine/bitfont.h"
#include "engine/debug.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/platform.h"
#include "engine/music.h"
#include "engine/print.h"
#include "engine/utils.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"
#include "platform/gamepad.h"

#define BUTTON_HELP 0x1f
#define BUTTON_EXIT 0x20
#define ALIGN_LEFT_MIDDLE 0x200
#define ALIGN_RIGHT_MIDDLE 0x101
#define PLAYERS 4
#define SEGMENTS 100
#define START_LENGTH 7
#define MAX_LENGTH 97
#define SOLID_SEGMENTS 6
#define ITEMS 40
#define SHOTS 20
#define SPREAD_SHOTS 5
#define POPUPS 20
#define SOUNDS 25
#define SOUND_COPIES 40
#define PICTURES 32
#define BRANCHES 30
#define LEVELS 9
#define SPAWNED_TYPES 8
#define DIRECTIONS 32
#define SPAWN_DELAY 5
#define SPAWN_TRIES 2
#define SPACING 11.0f
#define HEAD_REACH 22.0f
#define SHOT_RANGE 300.0f
#define TURN_SPEED 0.12f
#define PI 3.14159265f
#define TWO_PI 6.2831855f
#define RANDOM_ANGLE_STEP ((float)(TWO_PI / 1000))
#define FRAME_RATE 50
#define EXTRA_LIFE_SCORE 300
#define LEVEL_HEIGHT SCENE_HEIGHT
#define SCROLL_TIME 4000
#define LEAF_STEPS 30
#define LEAF_RATE 60
#define AMMO_PICKUP 5
#define BOOST_TIME 10
#define BOOST_SPEED 2.0f
#define SLOW_SPEED 1.0f
#define BLINK_TICKS 22
#define START_DELAY 150
#define SECONDS_PER_MINUTE 60

enum {
    HOTSPOT_PLAYER = 1,
    HOTSPOT_START = HOTSPOT_PLAYER + PLAYERS
};

enum {
    ITEM_YELLOW_ANT = 1,
    ITEM_RED_ANT,
    ITEM_ANT,
    ITEM_WHITE_MUSHROOM,
    ITEM_BLACK_MUSHROOM,
    ITEM_RED_MUSHROOM,
    ITEM_BLUE_MUSHROOM,
    ITEM_GREEN_MUSHROOM,
    ITEM_EXTRA_LIFE
};

enum {
    ITEM_APPEARING,
    ITEM_WALKING,
    ITEM_STOPPED,
    ITEM_FROZEN,
    ITEM_VANISHING
};

enum {
    PICTURE_HEAD,
    PICTURE_BODY,
    PICTURE_ANT,
    PICTURE_ANT_STOP,
    PICTURE_RED,
    PICTURE_WHITE,
    PICTURE_BLUE,
    PICTURE_APPEAR,
    PICTURE_EAT,
    PICTURE_DIE,
    PICTURE_EXPLODE,
    PICTURE_RED_APPEAR,
    PICTURE_YELLOW_APPEAR,
    PICTURE_RED_STOP,
    PICTURE_YELLOW_STOP,
    PICTURE_RED_WALK,
    PICTURE_YELLOW_WALK,
    PICTURE_SHOT,
    PICTURE_GREEN,
    PICTURE_BLACK,
    PICTURE_FIVE,
    PICTURE_TEN,
    PICTURE_FIFTEEN,
    PICTURE_BLACK_EATEN,
    PICTURE_BLUE_EATEN,
    PICTURE_GREEN_EATEN,
    PICTURE_RED_EATEN,
    PICTURE_WHITE_EATEN,
    PICTURE_LIFE,
    PICTURE_RED_BODY,
    PICTURE_YELLOW_BODY,
    PICTURE_BLUE_BODY
};

enum {
    SOUND_DEATH,
    SOUND_EXPLODE,
    SOUND_MUNCH,
    SOUND_SHOOT,
    SOUND_ANT_HIT,
    SOUND_POISON,
    SOUND_AMMO,
    SOUND_STOP_ANTS,
    SOUND_SPEED,
    SOUND_SLOW,
    SOUND_BLACK,
    SOUND_GREEN,
    SOUND_BLUE,
    SOUND_WHITE,
    SOUND_RED,
    SOUND_ANT_APPEAR,
    SOUND_CLICK,
    SOUND_START = SOUND_CLICK + PLAYERS,
    SOUND_EXTRA_LIFE,
    SOUND_EXTRA_LIFE_2,
    SOUND_BIRD,
    SOUND_START_CLICK
};

typedef struct {
    int frames;
    int size;
    char name[256];
    int once;
    int directional;
    float rate;
    int shift;
    Surface *surface;
    int unused;
} Picture;

typedef struct Segment {
    float angle;
    float oldAngle;
    int direction;
    float x;
    float y;
    float oldX;
    float oldY;
    struct Segment *next;
    Picture *picture;
} Segment;

typedef struct {
    float speed;
    float x;
    float y;
    float angle;
    Segment head;
    int color;
    Picture *picture;
    int unused;
    int leftKey;
    int rightKey;
    int fireKey;
    float step;
    float headStep;
    int unused2;
    int eating;
    int dying;
    int died;
    int dieTick;
    int eatTick;
    int length;
    Segment body[SEGMENTS];
    int score;
    int food;
    int lives;
    int boosted;
    int boostStart;
    int unused3;
    int ammo;
    int lastShot;
    int frags;
    int deaths;
    int poisoned;
    int blinking;
    int blinkEnd;
} Bug;

typedef struct {
    int type;
    int pending;
    int spawnTime;
    int visible;
    int moving;
    float x;
    float y;
    float angle;
    float oldAngle;
    int state;
    Picture *appearPicture;
    Picture *walkPicture;
    Picture *stopPicture;
    Picture *vanishPicture;
    int startTick;
    int pause;
    int size;
    int turning;
    int bounce;
    int blockedCount;
} Item;

typedef struct {
    int active;
    float x;
    float y;
    float speedX;
    float speedY;
    Bug *owner;
    float distance;
    float speed;
    int unused;
} Shot;

typedef struct {
    int active;
    int x;
    int y;
    int startTick;
    Picture *picture;
} Popup;

typedef struct {
    int used;
    Sound sound;
} SoundCopy;

typedef struct {
    int items[SPAWNED_TYPES];
    int time;
    int food;
    float speed;
    float antSpeed;
} Level;

typedef struct {
    int x;
    int y;
    int width;
    int height;
    Anim label;
} PlayerLabel;

typedef struct {
    int state;
    Anim *anim;
    Anim *next;
    int startTime;
} Leaf;

typedef struct {
    int done;
    int picturesDone;
    int soundsDone;
    int sound;
    int picture;
} Loading;

static int bugzzz_HandleEvent(Event *event);
static void bugzzz_Tick(void);
static void bugzzz_NextLevel(void);
static void bugzzz_StartClock(void);
static void bugzzz_StartLevel(void);
static void bugzzz_ClearItems(void);
static void bugzzz_ClearPopups(void);
static void bugzzz_ClearBullets(void);
static void bugzzz_ResetFood(Bug *bug);
static void bugzzz_ResetPlayer(Bug *bug, int index);
static void bugzzz_SetBodyImage(Bug *bug, Picture *picture);
static void bugzzz_StartGame(void);
static void bugzzz_ResetScore(Bug *bug);
static void bugzzz_CountPlayers(void);
static void bugzzz_SpawnItem(int type, int delay);
static Unrounded bugzzz_GetSpeed(void);
static void bugzzz_SetLeaf(int index, Anim *next);
static void bugzzz_UpdateLeaves(void);
static void bugzzz_UpdateLabels(PlayerLabel *labels, Anim *anims);
static void bugzzz_Scroll(void);
static Anim *bugzzz_GetBackground(void);
static Anim *bugzzz_GetNextBackground(void);
static void bugzzz_ShowMenu(int first);
static void bugzzz_AddClockLabels(void);
static void bugzzz_AddButtons(void);
static void bugzzz_HideMenu(void);
static void bugzzz_ShowLeaves(void);
static void bugzzz_CheckStart(void);
static void bugzzz_ReleaseSounds(void);
static void bugzzz_PlaySound(Sound *sound, int loop);
static void bugzzz_ReleaseFinishedSounds(void);
static Unrounded bugzzz_RandomAngle(void);
static void bugzzz_ShowResult(void);
static int bugzzz_ItemsOverlap(Item *first, Item *second);
static int bugzzz_RectsOverlap(Rect *a, Rect *b);
static void bugzzz_SetSpeed(Bug *bug, float speed);
static void bugzzz_UpdateItems(void);
static Unrounded bugzzz_GetAntSpeed(int type);
static void bugzzz_TurnItem(Item *item);
static int bugzzz_GetHeading(float angle);
static Unrounded bugzzz_RandomAngleBetween(float low, float high);
static int bugzzz_IsOutside(int x, int y);
static int bugzzz_HitsTree(int x, int y);
static int bugzzz_ItemHitsPlayer(Item *item, Bug *bug);
static void bugzzz_DrawItems(void);
static int bugzzz_DrawFrame(int x, int y, Picture *picture, int startTick, int direction);
static void bugzzz_UpdateBranch(void);
static int bugzzz_GetTimeLeft(void);
static void bugzzz_AwardExtraLife(void);
static void bugzzz_StopBlinking(void);
static void bugzzz_UpdateShots(void);
static int bugzzz_Contains(int x, int y, Rect *rect);
static int bugzzz_IsBlocked(int x, int y);
static void bugzzz_DrawShots(void);
static void bugzzz_DrawPopups(void);
static void bugzzz_UpdateBugs(void);
static void bugzzz_DrawPlayer(Bug *bug);
static int bugzzz_DrawSegment(Segment *segment, int startTick);
static void bugzzz_DrawBody(Segment *segment, int startTick, int count);
static int bugzzz_IsAlive(Bug *bug);
static int bugzzz_HitsSomething(Bug *bug);
static int bugzzz_HitsWall(Bug *bug);
static int bugzzz_GetDirection(float angle);
static int bugzzz_HitsHead(Bug *bug, Bug *other);
static int bugzzz_ShotHitsHead(Bug *bug, Shot *shot);
static int bugzzz_ShotHitsBody(Bug *bug, Shot *shot);
static int bugzzz_HitsBody(Bug *bug, Bug *other);
static int bugzzz_IsDying(Bug *bug);
static void bugzzz_Kill(Bug *bug);
static int bugzzz_CheckTimeout(void);
static int bugzzz_IsTimeUp(void);
static void bugzzz_DrawStatus(void);
static void bugzzz_FeedPlayers(void);
static void bugzzz_Eat(Bug *bug);
static void bugzzz_AddPoints(Bug *bug, int type);
static void bugzzz_ShowPoints(Bug *bug, int points);
static void bugzzz_UpdatePlayers(void);
static void bugzzz_MovePlayer(Bug *bug);
static void bugzzz_FollowSegment(Segment *segment, Segment *leader, float speed, int index, float step);
static void bugzzz_StoreSegment(Segment *segment, Segment *leader);
static void bugzzz_Steer(Bug *bug);
static void bugzzz_Shoot(Bug *bug, int spread);
static void bugzzz_CheckBoost(Bug *bug);
static int bugzzz_IsAnyoneLeft(void);
static void bugzzz_UpdateFrameScale(void);
static void bugzzz_ResetPlayers(void);
static int bugzzz_CheckLevel(void);
static void bugzzz_ShowLevelDone(void);
static void bugzzz_BeginScroll(void);
static int bugzzz_IsLevelDone(void);
static void bugzzz_SetTexts(PlayerLabel *labels, char *format);
static void bugzzz_Begin(char *backdrop);
static void bugzzz_ResetLoading(void);
static void bugzzz_Load(void);
static void bugzzz_InitTables(void);
static void bugzzz_InitPlayer(Bug *bug, int index);
static void bugzzz_ClearSounds(void);
static void bugzzz_NameSounds(void);
static void bugzzz_CreateLabels(PlayerLabel *labels, Anim *anims);
static void bugzzz_TouchSurfaces(int count);
static void bugzzz_TouchSurface(Picture *picture);
static void bugzzz_End(void);
static void bugzzz_ButtonClick(int hotspot, int x, int y);
static void bugzzz_MouseDown(int hotspot, int x, int y);
static void bugzzz_Join(int index);
static void bugzzz_PressStart(void);
static void bugzzz_Timer(int position, int *counter);
static void bugzzz_KeyPress(int key);
static void bugzzz_AnimFinished(Anim *anim);

static char *colorNames[PLAYERS] = {"bugzzz:GREEN", "bugzzz:BLUE", "bugzzz:RED", "bugzzz:YELLOW"};

static Anim birdIn = {"bird_in", 1, 1, 1, 0, 0, 632, 177};
static Anim birdPecked = {"hakkned", 1, 1, 1, 0, 0, 636, 178};
static Anim birdPeck = {"bird_hakke", 1, 1, 1, 1, 0, 637, 198};
static Anim branchFall = {"branch_fall_from_top", 1, 1, 1, 0, 0, 630, 180};

static Picture pictures[PICTURES] = {{8, 64, "head3", 0, 1, 1.0f, 0}, {8, 32, "body4", 0, 1, 1.0f, 0},
    {8, 32, "ant", 0, 1, 1.0f, 0}, {8, 32, "stop", 0, 1, 1.0f, 1}, {31, 64, "red", 1, 0, 1.0f, 0},
    {13, 64, "white", 1, 0, 1.0f, 0}, {31, 64, "blue", 1, 0, 1.0f, 0}, {18, 32, "appear", 1, 1, 1.0f, 2},
    {8, 64, "eat", 1, 1, 1.0f, 0}, {21, 64, "die", 1, 1, 1.0f, 2}, {14, 32, "explode", 1, 0, 0.5f, 0},
    {18, 32, "rapp", 1, 1, 1.0f, 2}, {18, 32, "yapp", 1, 1, 1.0f, 2}, {8, 32, "rstop", 0, 1, 1.0f, 1},
    {8, 32, "ystop", 0, 1, 1.0f, 1}, {8, 32, "rwalk", 0, 1, 1.0f, 0}, {8, 32, "ywalk", 0, 1, 1.0f, 0},
    {1, 8, "spit", 1, 0, 1.0f, 0}, {13, 64, "green", 1, 0, 1.0f, 0}, {21, 64, "black", 1, 0, 1.0f, 0},
    {16, 32, "5", 1, 0, 1.0f, 0}, {16, 32, "10", 1, 0, 1.0f, 0}, {16, 32, "15", 1, 0, 1.0f, 0},
    {12, 64, "blackexp", 1, 0, 1.0f, 0}, {12, 64, "blueexp", 1, 0, 1.0f, 0}, {12, 64, "greenexp", 1, 0, 1.0f, 0},
    {12, 64, "redexp", 1, 0, 1.0f, 0}, {12, 64, "whiteexp", 1, 0, 1.0f, 0}, {8, 64, "life", 0, 0, 1.0f, 0},
    {8, 32, "rbod", 0, 1, 1.0f, 0}, {8, 32, "ybod", 0, 1, 1.0f, 0}, {8, 32, "bbod", 0, 1, 1.0f, 0}};

static char soundNames[SOUNDS][32] = {"bug head die", "bug bod explode2", "munchin head2", "shooting", "ant got hit",
    "mushroom of death", "ammo mushrom", "stop ants mushrom", "speed mushrom", "slow mushrom", "black mushroom",
    "green mushroom", "blue mushroom", "white mush room", "red mushroom", "ant appear2", "click1", "click2", "click3",
    "click4", "start1", "extra life", "extra life2", "bird_hakke", "start click"};

static int colorPictures[PLAYERS] = {PICTURE_BODY, PICTURE_BLUE_BODY, PICTURE_RED_BODY, PICTURE_YELLOW_BODY};
static float startPositions[PLAYERS][3] = {
    {25.0f, 140.0f, -PI / 4}, {25.0f, 475.0f, PI / 4}, {475.0f, 25.0f, 5 * PI / 4}, {475.0f, 475.0f, 3 * PI / 4}};

static Anim joinAnims[PLAYERS] = {
    {"green_text", 0, 1, 1, 0, 0, -100, 524},
    {"blue_text", 0, 1, 1, 0, 0, 100, 524},
    {"red_text", 0, 1, 1, 0, 0, 300, 524},
    {"yellow_text", 0, 1, 1, 0, 0, 500, 524},
};
static Anim readyAnims[PLAYERS] = {
    {"green_info", 0, 1, 1, 0, 0, -100, 524},
    {"blue_info", 0, 1, 1, 0, 0, 100, 524},
    {"red_info", 0, 1, 1, 0, 0, 300, 524},
    {"yellow_info", 0, 1, 1, 0, 0, 500, 524},
};
static Anim leafAnims[PLAYERS] = {
    {"green_Leaf", 0, 1, 1, 0, 0, -100, 524},
    {"blue_leaf", 0, 1, 1, 0, 0, 100, 524},
    {"red_leaf", 0, 1, 1, 0, 0, 300, 524},
    {"yellow_leaf", 0, 1, 1, 0, 0, 500, 524},
};
static Anim bottom = {"bottom", 0, 1};
static Anim middles[2] = {{"middle01", 0, 1}, {"middle02", 0, 1}};
static Anim exitFrame = {"Exit", 0, 1, 1, 0, 0, 703, 0};
static Anim helpFrame = {"Help", 0, 1, 1, 0, 0, 0, -1};
static Anim exitButton = {"Exit_0", 0, 1, 1, 0, 32, 726, 2};
static Anim helpButton = {"Help_0", 0, 1, 1, 0, 31, 2, 1};
static Anim woodBorder = {"wood boarder", 0, 1, 0, 0, 0, 0, 524};
static Anim onAnims[PLAYERS] = {
    {"green_on", 0, 1, 1, 0, 0, 203, 243},
    {"blue_on", 0, 1, 1, 0, 0, 203, 243},
    {"red_on", 0, 1, 1, 0, 0, 203, 243},
    {"yellow_on", 0, 1, 1, 0, 0, 203, 243},
};
static Anim offAnims[PLAYERS] = {
    {"green_off", 0, 1, 1, 0, 0, 203, 243},
    {"blue_off", 0, 1, 1, 0, 0, 203, 243},
    {"red_off", 0, 1, 1, 0, 0, 203, 243},
    {"yellow_off", 0, 1, 1, 0, 0, 203, 243},
};
static Anim startOff = {"start_off", 0, 1, 1, 0, 0, 203, 243};
static Anim startOn = {"start_on", 0, 1, 1, 0, 0, 203, 243};
static Anim difficultyBackdrop = {"dif_backdrop", 0, 1, 0, 0, 0, 203, 243};
static Anim branches[BRANCHES] = {
    {"branch01", 0, 1, 0, 0, 0, 698, 242},
    {"branch02", 0, 1, 0, 0, 0, 698, 242},
    {"branch03", 0, 1, 0, 0, 0, 698, 242},
    {"branch04", 0, 1, 0, 0, 0, 698, 242},
    {"branch05", 0, 1, 0, 0, 0, 698, 242},
    {"branch06", 0, 1, 0, 0, 0, 698, 242},
    {"branch07", 0, 1, 0, 0, 0, 698, 242},
    {"branch08", 0, 1, 0, 0, 0, 698, 242},
    {"branch09", 0, 1, 0, 0, 0, 698, 242},
    {"branch10", 0, 1, 0, 0, 0, 698, 242},
    {"branch11", 0, 1, 0, 0, 0, 698, 242},
    {"branch12", 0, 1, 0, 0, 0, 698, 242},
    {"branch13", 0, 1, 0, 0, 0, 698, 242},
    {"branch14", 0, 1, 0, 0, 0, 698, 242},
    {"branch15", 0, 1, 0, 0, 0, 698, 242},
    {"branch16", 0, 1, 0, 0, 0, 698, 242},
    {"branch17", 0, 1, 0, 0, 0, 698, 242},
    {"branch18", 0, 1, 0, 0, 0, 698, 242},
    {"branch19", 0, 1, 0, 0, 0, 698, 242},
    {"branch20", 0, 1, 0, 0, 0, 698, 242},
    {"branch21", 0, 1, 0, 0, 0, 698, 242},
    {"branch22", 0, 1, 0, 0, 0, 698, 242},
    {"branch23", 0, 1, 0, 0, 0, 698, 242},
    {"branch24", 0, 1, 0, 0, 0, 698, 242},
    {"branch25", 0, 1, 0, 0, 0, 698, 242},
    {"branch26", 0, 1, 0, 0, 0, 698, 242},
    {"branch27", 0, 1, 0, 0, 0, 698, 242},
    {"branch28", 0, 1, 0, 0, 0, 698, 242},
    {"branch29", 0, 1, 0, 0, 0, 698, 242},
    {"branch30", 0, 1, 0, 0, 0, 698, 242},
};

static PlayerLabel scoreLabels[PLAYERS] = {{200, 53, 74, 12}, {200, 53, 74, 12}, {200, 53, 74, 12}, {200, 53, 74, 12}};
static PlayerLabel ammoLabels[PLAYERS] = {{155, 23, 16, 14}, {155, 23, 16, 14}, {155, 23, 16, 14}, {155, 23, 16, 14}};
static PlayerLabel lifeLabels[PLAYERS] = {{220, 23, 32, 14}, {220, 23, 32, 14}, {220, 23, 32, 14}, {220, 23, 32, 14}};
static PlayerLabel foodLabels[PLAYERS] = {{131, 51, 25, 14}, {131, 51, 25, 14}, {131, 51, 25, 14}, {131, 51, 25, 14}};
static PlayerLabel joinLabels[PLAYERS] = {
    {125, 42, 135, 30}, {125, 42, 135, 30}, {125, 42, 135, 30}, {125, 42, 135, 30}};
static PlayerLabel readyLabels[PLAYERS] = {
    {140, 55, 128, 15}, {140, 55, 128, 15}, {140, 55, 128, 15}, {140, 55, 128, 15}};

static int scoreLimits[HISCORE_LEVELS] = {500, 1000, 1500, 2000};

static Level levels[LEVELS] = {{{1, 0, 0, 1, 1, 1, 0, 0}, 120, 10, 1.0f, 1.0f},
    {{2, 1, 0, 2, 1, 1, 2, 2}, 120, 20, 1.1f, 1.0f}, {{3, 2, 1, 3, 2, 2, 3, 2}, 120, 20, 1.2f, 1.0f},
    {{4, 3, 2, 3, 3, 5, 2, 2}, 90, 20, 1.3f, 1.2f}, {{4, 3, 2, 3, 3, 5, 2, 2}, 90, 25, 1.4f, 1.3f},
    {{2, 1, 1, 3, 8, 15, 10, 4}, 95, 25, 1.5f, 1.5f}, {{20, 0, 0, 10, 5, 0, 3, 3}, 70, 55, 1.5f, 2.5f},
    {{0, 2, 0, 4, 2, 15, 5, 3}, 60, 20, 1.7f, 2.1f}, {{10, 8, 8, 2, 4, 0, 2, 3}, 50, 50, 1.8f, 2.1f}};

static int gameOver = 1;
static int resetClock = 1;
static Rect playArea = {30, 30, 600, 522};
static int playerCount = 1;
static float frameScale = 1.0f;

Scene BUGZZZ_scene = {
    SCENE_SUBGAME, "bugzzz", "yard", "bugzzz:TITLE", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, bugzzz_HandleEvent, 3};

static Bitmap *treeMask;
static int frameRate;
static int ticks;
static Timer *tickTimer;
static int seconds;
static Timer *secondTimer;
static int shotClock;
static int unusedClock;
static Timer *shotTimer;
static Bug bugs[PLAYERS];
static Item items[ITEMS];
static Shot shots[SHOTS];
static Popup popups[POPUPS];
static SoundCopy soundCopies[SOUND_COPIES];
static int extraLifeScore;
static Sound *sounds[SOUNDS];
static Sound *deathSound;
static Sound *explodeSound;
static Sound *munchSound;
static Sound *shootSound;
static Sound *antHitSound;
static Sound *poisonSound;
static Sound *ammoSound;
static Sound *stopAntsSound;
static Sound *speedSound;
static Sound *slowSound;
static Sound *blackSound;
static Sound *greenSound;
static Sound *blueSound;
static Sound *whiteSound;
static Sound *redSound;
static Sound *antSound;
static Sound *startSound;
static Sound *extraLifeSound;
static Sound *extraLifeSound2;
static Sound *startClickSound;
static int playing[PLAYERS];
static int joined[PLAYERS];
static int deathmatch;
static int spreadShot;
static int panel;
static int startLevel;
static unsigned int level;
static int branch;
static int endTime;
static int running;
static int inDialog;
static int menuShown;
static int busy;
static int timedOut;
static Loading loading;
static int resultShown;
static int scrollStart;
static int startPending;
static int startTime;
static int winner;
static Leaf leaves[PLAYERS];
static int redrawFrames;
static int scrolling;
static float cosines[DIRECTIONS];
static float sines[DIRECTIONS];
static int leafSlide[LEAF_STEPS];
static Anim levelLabels[2];
static Anim clockLabels[2];
static Anim startLabel;
static Font statusFont;
static Font smallFont;
static Font titleFont;
static int lastFrame;
static int thisFrame;

void BUGZZZ_Init(void)
{
}

static int bugzzz_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        bugzzz_Begin(NULL);
        break;
    case EVENT_FRAME_DRAWN:
        bugzzz_Tick();
        break;
    case EVENT_TIMER:
        bugzzz_Timer(event->position, (int *)event->data);
        break;
    case EVENT_END_SCENE:
        bugzzz_End();
        break;
    case EVENT_KEY_PRESS:
        bugzzz_KeyPress(event->position);
        break;
    case EVENT_MOUSE_DOWN:
        bugzzz_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        bugzzz_AnimFinished((Anim *)event->data);
        break;
    case EVENT_BUTTON_CLICK:
        bugzzz_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void bugzzz_Tick(void)
{
    if (--redrawFrames >= 0) {
        DRAW_Invalidate(0, 0, SCENE_WIDTH, SCENE_HEIGHT);
    }
    if (busy || inDialog) {
        return;
    }
    bugzzz_CheckStart();
    bugzzz_UpdateLeaves();
    if (gameOver) {
        if (TOURNAMENT_IsActive()) {
            busy = 1;
            TOURNAMENT_ShowPlayerReady();
            busy = 0;
            playerCount = 1;
            bugzzz_StartGame();
        } else if (!menuShown) {
            bugzzz_ResetPlayers();
            bugzzz_ShowMenu(1);
            bugzzz_SetTexts(readyLabels, LANGUAGE_GetText("bugzzz:READYMSG2"));
        }
        return;
    }
    bugzzz_UpdateFrameScale();
    if (scrolling) {
        bugzzz_Scroll();
        if (scrolling) {
            return;
        }
        bugzzz_NextLevel();
        frameScale = 1.0f;
        resetClock = 1;
    }
    if (timedOut || bugzzz_CheckTimeout() || bugzzz_CheckLevel()) {
        return;
    }
    running = bugzzz_IsAnyoneLeft();
    if (!running) {
        bugzzz_ShowResult();
        return;
    }
    bugzzz_UpdateBranch();
    bugzzz_ReleaseFinishedSounds();
    bugzzz_AwardExtraLife();
    bugzzz_StopBlinking();
    bugzzz_UpdatePlayers();
    bugzzz_UpdateItems();
    bugzzz_UpdateShots();
    bugzzz_FeedPlayers();
    bugzzz_DrawItems();
    bugzzz_DrawShots();
    bugzzz_UpdateBugs();
    bugzzz_DrawPopups();
    bugzzz_DrawStatus();
}

static void bugzzz_NextLevel(void)
{
    if (level < LEVELS - 1) {
        level++;
    }
    bugzzz_StartLevel();
    bugzzz_StartClock();
}

static void bugzzz_StartClock(void)
{
    endTime = levels[level].time + seconds;
}

static void bugzzz_StartLevel(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i]) {
            bugzzz_ResetPlayer(&bugs[i], i);
            bugzzz_ResetFood(&bugs[i]);
        }
    }
    bugzzz_ClearItems();
    bugzzz_ClearBullets();
    bugzzz_ClearPopups();
    bugzzz_ReleaseSounds();
    for (i = 0; i < levels[level].items[0]; i++) {
        bugzzz_SpawnItem(ITEM_YELLOW_ANT, EVENT_Random(SPAWN_DELAY));
    }
    for (i = 0; i < levels[level].items[1]; i++) {
        bugzzz_SpawnItem(ITEM_RED_ANT, EVENT_Random(SPAWN_DELAY));
    }
    for (i = 0; i < levels[level].items[2]; i++) {
        bugzzz_SpawnItem(ITEM_ANT, EVENT_Random(SPAWN_DELAY));
    }
    for (i = 0; i < levels[level].items[3]; i++) {
        bugzzz_SpawnItem(ITEM_WHITE_MUSHROOM, EVENT_Random(levels[level].time - 10));
    }
    for (i = 0; i < levels[level].items[4]; i++) {
        bugzzz_SpawnItem(ITEM_BLACK_MUSHROOM, EVENT_Random(levels[level].time - 10));
    }
    for (i = 0; i < levels[level].items[5]; i++) {
        bugzzz_SpawnItem(ITEM_RED_MUSHROOM, EVENT_Random(levels[level].time - 10));
    }
    for (i = 0; i < levels[level].items[6]; i++) {
        bugzzz_SpawnItem(ITEM_BLUE_MUSHROOM, EVENT_Random(levels[level].time - 10));
    }
    for (i = 0; i < levels[level].items[7]; i++) {
        bugzzz_SpawnItem(ITEM_GREEN_MUSHROOM, EVENT_Random(levels[level].time - 10));
    }
    EVENT_SkipTimers();
    branch = -1;
    timedOut = 0;
    if (SCENE_IsAdded(&birdPecked)) {
        SCENE_RemoveAnim(&birdPecked);
        SCENE_StopAnim(&birdPecked);
    }
    if (SCENE_IsAdded(&branchFall)) {
        SCENE_RemoveAnim(&branchFall);
        SCENE_StopAnim(&branchFall);
    }
    if (SCENE_IsAdded(&birdIn)) {
        SCENE_RemoveAnim(&birdIn);
        SCENE_StopAnim(&birdIn);
    }
    if (SCENE_IsAdded(&birdPeck)) {
        SCENE_RemoveAnim(&birdPeck);
        SCENE_StopAnim(&birdPeck);
    }
    for (i = 0; i < LENGTH(branches); i++) {
        if (SCENE_IsAdded(&branches[i])) {
            SCENE_RemoveAnim(&branches[i]);
        }
    }
    if (treeMask != NULL) {
        UTILS_FreeBitmap(treeMask);
        treeMask = NULL;
    }
    if (level == 0) {
        treeMask = SCENE_LoadBitmap("Tree mask");
    } else {
        treeMask = SCENE_LoadBitmap("Tree mask02");
    }
    SCENE_AddAnim(&birdIn, -1, -1, 10);
    SCENE_StartAnim(&birdIn);
}

static void bugzzz_ClearItems(void)
{
    int i;

    for (i = 0; i < ITEMS; i++) {
        items[i].visible = 0;
        items[i].pending = 0;
    }
}

static void bugzzz_ClearPopups(void)
{
    int i;

    for (i = 0; i < POPUPS; i++) {
        popups[i].active = 0;
    }
}

static void bugzzz_ClearBullets(void)
{
    int i;

    for (i = 0; i < SHOTS; i++) {
        shots[i].active = 0;
    }
}

static void bugzzz_ResetFood(Bug *bug)
{
    bug->food = 0;
}

static void bugzzz_ResetPlayer(Bug *bug, int index)
{
    float offset;
    int i;

    index &= PLAYERS - 1;
    bug->x = startPositions[index][0];
    bug->y = startPositions[index][1];
    bug->angle = startPositions[index][2];
    bug->head.x = bug->head.oldX = bug->x;
    bug->head.y = bug->head.oldY = bug->y;
    bug->head.angle = bug->head.oldAngle = bug->angle;
    for (i = 0; i < SEGMENTS; i++) {
        offset = (float)i;
        bug->body[i].x = bug->body[i].oldX = bug->x - (Unrounded)(offset * cos(bug->angle) * 11.0);
        bug->body[i].y = bug->body[i].oldY = bug->y + (Unrounded)(offset * sin(bug->angle) * 11.0);
        bug->body[i].angle = bug->body[i].oldAngle = bug->angle;
    }
    bug->eating = 0;
    bug->dying = 0;
    bug->length = START_LENGTH;
    bugzzz_SetBodyImage(bug, &pictures[colorPictures[bug->color]]);
    bugzzz_SetSpeed(bug, bugzzz_GetSpeed());
    bug->boosted = 0;
    bug->ammo = 0;
    bug->lastShot = -1;
    bug->poisoned = 0;
    bug->blinking = 1;
    bug->blinkEnd = ticks + BLINK_TICKS;
    bug->died = 0;
}

static void bugzzz_SetBodyImage(Bug *bug, Picture *picture)
{
    int i;

    for (i = 0; i < SEGMENTS; i++) {
        bug->body[i].picture = picture;
    }
}

static void bugzzz_StartGame(void)
{
    int difficulty;
    int i;

    bugzzz_CountPlayers();
    if (playerCount == 0) {
        return;
    }
    level = startLevel;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_GetPlayer(NULL, &difficulty);
        level += difficulty * 2;
    }
    bugzzz_HideMenu();
    for (i = 0; i < PLAYERS; i++) {
        if (joined[i]) {
            playing[i] = 1;
            bugzzz_ResetScore(&bugs[i]);
            bugzzz_SetLeaf(i, &leafAnims[i]);
        } else {
            bugs[i].score = 0;
        }
    }
    bugzzz_StartLevel();
    bugzzz_StartClock();
    running = 1;
    resultShown = 0;
    resetClock = 1;
    gameOver = 0;
    extraLifeScore = EXTRA_LIFE_SCORE;
    bugzzz_SetTexts(readyLabels, LANGUAGE_GetText("bugzzz:READYMSG1"));
    EVENT_SkipTimers();
    GAME_SetInProgress(1);
}

static void bugzzz_ResetScore(Bug *bug)
{
    bug->lives = TOURNAMENT_IsActive() ? 1 : 3;
    bug->score = 0;
    bug->frags = 0;
    bug->deaths = 0;
}

static void bugzzz_CountPlayers(void)
{
    int i;

    playerCount = 0;
    for (i = 0; i < PLAYERS; i++) {
        if (joined[i]) {
            playerCount++;
            winner = i;
        }
    }
}

static void bugzzz_SpawnItem(int type, int delay)
{
    int i;
    int j;
    int tries;
    int apart;
    int compared;

    for (i = 0; i < ITEMS; i++) {
        if (items[i].visible || items[i].pending) {
            continue;
        }
        memset(&items[i], 0, sizeof(items[i]));
        items[i].pause = 0;
        items[i].angle = bugzzz_RandomAngle();
        items[i].bounce = 1;
        items[i].type = type;
        switch (type) {
        case ITEM_RED_ANT:
            items[i].appearPicture = &pictures[PICTURE_RED_APPEAR];
            items[i].walkPicture = &pictures[PICTURE_RED_WALK];
            items[i].stopPicture = &pictures[PICTURE_RED_STOP];
            items[i].moving = 1;
            items[i].size = 32;
            break;
        case ITEM_YELLOW_ANT:
            items[i].appearPicture = &pictures[PICTURE_YELLOW_APPEAR];
            items[i].walkPicture = &pictures[PICTURE_YELLOW_WALK];
            items[i].stopPicture = &pictures[PICTURE_YELLOW_STOP];
            items[i].moving = 1;
            items[i].size = 32;
            break;
        case ITEM_ANT:
            items[i].appearPicture = &pictures[PICTURE_APPEAR];
            items[i].walkPicture = &pictures[PICTURE_ANT];
            items[i].stopPicture = &pictures[PICTURE_ANT_STOP];
            items[i].moving = 1;
            items[i].size = 32;
            break;
        case ITEM_BLACK_MUSHROOM:
            items[i].appearPicture = &pictures[PICTURE_BLACK];
            items[i].walkPicture = &pictures[PICTURE_BLACK];
            items[i].vanishPicture = &pictures[PICTURE_BLACK_EATEN];
            items[i].size = 64;
            break;
        case ITEM_WHITE_MUSHROOM:
            items[i].appearPicture = &pictures[PICTURE_WHITE];
            items[i].walkPicture = &pictures[PICTURE_WHITE];
            items[i].vanishPicture = &pictures[PICTURE_WHITE_EATEN];
            items[i].size = 64;
            break;
        case ITEM_BLUE_MUSHROOM:
            items[i].appearPicture = &pictures[PICTURE_BLUE];
            items[i].walkPicture = &pictures[PICTURE_BLUE];
            items[i].vanishPicture = &pictures[PICTURE_BLUE_EATEN];
            items[i].size = 64;
            break;
        case ITEM_RED_MUSHROOM:
            items[i].appearPicture = &pictures[PICTURE_RED];
            items[i].walkPicture = &pictures[PICTURE_RED];
            items[i].vanishPicture = &pictures[PICTURE_RED_EATEN];
            items[i].size = 64;
            break;
        case ITEM_GREEN_MUSHROOM:
            items[i].appearPicture = &pictures[PICTURE_GREEN];
            items[i].walkPicture = &pictures[PICTURE_GREEN];
            items[i].vanishPicture = &pictures[PICTURE_GREEN_EATEN];
            items[i].size = 64;
            break;
        case ITEM_EXTRA_LIFE:
            items[i].state = ITEM_WALKING;
            items[i].walkPicture = &pictures[PICTURE_LIFE];
            items[i].size = 64;
            break;
        }
        for (apart = 0, tries = 0; tries < SPAWN_TRIES; tries++) {
            compared = 0;
            items[i].x = (float)EVENT_RandomRange(30, 450);
            items[i].y = (float)EVENT_RandomRange(100, 450);
            for (j = 0; j < ITEMS; j++) {
                if (items[j].visible && j != i) {
                    compared = 1;
                    if (!bugzzz_ItemsOverlap(&items[j], &items[i])) {
                        apart = 1;
                    }
                }
            }
            if (!compared || apart) {
                break;
            }
        }
        items[i].visible = 0;
        items[i].pending = 1;
        items[i].spawnTime = seconds + delay;
        items[i].turning = EVENT_Random(1000) < 500;
        break;
    }
}

static Unrounded bugzzz_GetSpeed(void)
{
    return levels[level].speed * 2;
}

static void bugzzz_SetLeaf(int index, Anim *next)
{
    leaves[index].state++;
    leaves[index].next = next;
    leaves[index].startTime = EVENT_GetTime();
    bugzzz_PlaySound(sounds[SOUND_CLICK + index], 0);
}

static void bugzzz_UpdateLeaves(void)
{
    Leaf *leaf;
    int i;
    int step;
    int index;

    for (i = 0, leaf = leaves; i < PLAYERS; i++, leaf++) {
        step = (EVENT_GetTime() - leaf->startTime) * LEAF_RATE / 1000;
        if (!SCENE_IsAdded(leaf->anim)) {
            SCENE_AddAnim(leaf->anim, -1, -1, 20 - i);
        }
        if (leaf->state == 0) {
            index = LEAF_STEPS - 1 - step;
            if (index >= LEAF_STEPS) {
                index = LEAF_STEPS - 1;
            }
            if (index < 0) {
                SCENE_MoveAnim(leaf->anim, leaf->anim->defaultX, leaf->anim->defaultY);
                leaf->state++;
            } else {
                SCENE_MoveAnim(leaf->anim, leaf->anim->defaultX, leafSlide[index]);
            }
        } else if (leaf->state == 1) {
            if (!SCENE_IsAdded(leaf->anim)) {
                SCENE_AddAnim(leaf->anim, -1, -1, 20 - i);
            }
        } else if (leaf->state == 2) {
            if (step < 0) {
                step = 0;
            }
            if (step >= LEAF_STEPS) {
                SCENE_RemoveAnim(leaf->anim);
                leaf->state = 0;
                leaf->anim = leaf->next;
                leaf->next = NULL;
                leaf->startTime = EVENT_GetTime();
            } else {
                SCENE_MoveAnim(leaf->anim, leaf->anim->defaultX, leafSlide[step]);
            }
        }
    }
    bugzzz_UpdateLabels(scoreLabels, leafAnims);
    bugzzz_UpdateLabels(ammoLabels, leafAnims);
    bugzzz_UpdateLabels(lifeLabels, leafAnims);
    bugzzz_UpdateLabels(foodLabels, leafAnims);
    bugzzz_UpdateLabels(joinLabels, joinAnims);
    bugzzz_UpdateLabels(readyLabels, readyAnims);
}

static void bugzzz_UpdateLabels(PlayerLabel *labels, Anim *anims)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (SCENE_IsAdded(&anims[i])) {
            if (!SCENE_IsAdded(&labels[i].label)) {
                SCENE_AddAnim(&labels[i].label, 0, 0, 31);
            }
            SCENE_MoveAnim(&labels[i].label, anims[i].x + labels[i].x, anims[i].y + labels[i].y);
        } else if (SCENE_IsAdded(&labels[i].label)) {
            SCENE_RemoveAnim(&labels[i].label);
        }
    }
}

static void bugzzz_Scroll(void)
{
    int offset = (EVENT_GetTime() - scrollStart) * LEVEL_HEIGHT / SCROLL_TIME;

    if (offset > LEVEL_HEIGHT) {
        offset = LEVEL_HEIGHT;
        scrolling = 0;
    }
    SCENE_MoveAnim(bugzzz_GetBackground(), 0, offset);
    SCENE_MoveAnim(&birdPeck, birdPeck.defaultX, birdPeck.defaultY + offset);
    if (SCENE_IsAdded(&branches[branch])) {
        SCENE_MoveAnim(&branches[branch], branches[branch].defaultX, branches[branch].defaultY + offset);
    }
    SCENE_MoveAnim(bugzzz_GetNextBackground(), 0, offset - LEVEL_HEIGHT);
    SCENE_MoveAnim(&levelLabels[panel & 1], levelLabels[panel & 1].defaultX, levelLabels[panel & 1].defaultY + offset);
    SCENE_MoveAnim(&levelLabels[(panel - 1) & 1], levelLabels[(panel - 1) & 1].defaultX,
        levelLabels[(panel - 1) & 1].defaultY + offset - LEVEL_HEIGHT);
    SCENE_MoveAnim(&clockLabels[panel & 1], clockLabels[panel & 1].defaultX, clockLabels[panel & 1].defaultY + offset);
    SCENE_MoveAnim(&clockLabels[(panel - 1) & 1], clockLabels[(panel - 1) & 1].defaultX,
        clockLabels[(panel - 1) & 1].defaultY + offset - LEVEL_HEIGHT);
    if (!scrolling) {
        panel++;
    }
}

static Anim *bugzzz_GetBackground(void)
{
    if (level != 0) {
        return &middles[(level - 1) & 1];
    }
    return &bottom;
}

static Anim *bugzzz_GetNextBackground(void)
{
    return &middles[level & 1];
}

static void bugzzz_ShowMenu(int first)
{
    int i;
    Rect rect;

    if (first) {
        SCENE_RemoveAllAnims();
    } else {
        for (i = 0; i < PLAYERS; i++) {
            if (SCENE_IsAdded(&onAnims[i])) {
                SCENE_RemoveAnim(&onAnims[i]);
            }
            if (SCENE_IsAdded(&offAnims[i])) {
                SCENE_RemoveAnim(&offAnims[i]);
            }
        }
    }
    for (i = 0; i < PLAYERS; i++) {
        if (joined[i]) {
            SCENE_AddAnim(&onAnims[i], -1, -1, 10);
        } else {
            SCENE_AddAnim(&offAnims[i], -1, -1, 10);
        }
    }
    bugzzz_UpdateLeaves();
    if (first) {
        rect.left = 265;
        rect.top = 295;
        rect.right = 493;
        rect.bottom = 338;
        LABEL_CreateText(&startLabel, &rect, 11, &titleFont, LANGUAGE_GetText("bugzzz:START"), ALIGN_RIGHT_MIDDLE);
        SCENE_AddAnim(&difficultyBackdrop, -1, -1, 9);
        if (startPending) {
            SCENE_AddAnim(&startOn, -1, -1, 10);
        } else {
            SCENE_AddAnim(&startOff, -1, -1, 10);
        }
        SCENE_AddAnim(bugzzz_GetBackground(), -1, -1, 8);
        bugzzz_AddButtons();
        SCENE_AddAnim(&woodBorder, -1, -1, 11);
        bugzzz_AddClockLabels();
    }
    menuShown = 1;
}

static void bugzzz_AddClockLabels(void)
{
    SCENE_AddAnim(&levelLabels[0], levelLabels[0].x, levelLabels[0].y, 10);
    SCENE_AddAnim(&levelLabels[1], levelLabels[1].x, levelLabels[1].y, 10);
    SCENE_AddAnim(&clockLabels[0], clockLabels[0].x, clockLabels[0].y, 10);
    SCENE_AddAnim(&clockLabels[1], clockLabels[1].x, clockLabels[1].y, 10);
}

static void bugzzz_AddButtons(void)
{
    SCENE_AddAnim(&exitFrame, -1, -1, 90);
    SCENE_AddAnim(&helpFrame, -1, -1, 90);
    BUTTON_Exit();
    BUTTON_Init();
    BUTTON_SetZ(93);
    BUTTON_Create(BUTTON_HELP, 2, 1, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 726, 2, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
}

static void bugzzz_HideMenu(void)
{
    LABEL_Destroy(&startLabel);
    SCENE_RemoveAllAnims();
    menuShown = 0;
    SCENE_AddAnim(bugzzz_GetBackground(), -1, -1, 8);
    bugzzz_AddButtons();
    SCENE_AddAnim(&woodBorder, -1, -1, 11);
    bugzzz_ShowLeaves();
    bugzzz_UpdateLeaves();
    bugzzz_AddClockLabels();
}

static void bugzzz_ShowLeaves(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (SCENE_IsAdded(&leafAnims[i])) {
            SCENE_RemoveAnim(&leafAnims[i]);
        }
        if (SCENE_IsAdded(&joinAnims[i])) {
            SCENE_RemoveAnim(&joinAnims[i]);
        }
        if (SCENE_IsAdded(&readyAnims[i])) {
            SCENE_RemoveAnim(&readyAnims[i]);
        }
        if (playing[i]) {
            SCENE_AddAnim(&leafAnims[i], -1, -1, 20 - i);
        } else if (joined[i]) {
            SCENE_AddAnim(&readyAnims[i], -1, -1, 20 - i);
        } else {
            SCENE_AddAnim(&joinAnims[i], -1, -1, 20 - i);
        }
    }
}

static void bugzzz_CheckStart(void)
{
    if (startPending && startTime < EVENT_GetTime()) {
        bugzzz_StartGame();
        startPending = 0;
    }
}

static void bugzzz_ReleaseSounds(void)
{
    int i;

    for (i = 0; i < SOUND_COPIES; i++) {
        if (soundCopies[i].used) {
            SOUND_Release(&soundCopies[i].sound);
            soundCopies[i].used = 0;
        }
    }
}

static void bugzzz_PlaySound(Sound *sound, int loop)
{
    int i;

    if (!SOUND_IsPlaying(sound)) {
        SCENE_PlaySound(sound, loop);
        return;
    }
    for (i = 0; i < SOUND_COPIES; i++) {
        if (!soundCopies[i].used && SOUND_Duplicate(&soundCopies[i].sound, sound)) {
            SCENE_PlaySound(&soundCopies[i].sound, loop);
            soundCopies[i].used = 1;
            break;
        }
    }
    if (i == SOUND_COPIES) {
        DEBUG_Message("No more sound buffers or failed to duplicate sound... Are fucked up something.");
    }
}

static void bugzzz_ReleaseFinishedSounds(void)
{
    int i;

    for (i = 0; i < SOUND_COPIES; i++) {
        if (soundCopies[i].used && !SOUND_IsPlaying(&soundCopies[i].sound)) {
            SOUND_Release(&soundCopies[i].sound);
            soundCopies[i].used = 0;
        }
    }
}

static Unrounded bugzzz_RandomAngle(void)
{
    return EVENT_Random(1000) * RANDOM_ANGLE_STEP;
}

static void bugzzz_ShowResult(void)
{
    int order[PLAYERS];
    char message[1024];
    char line[256];
    int i;
    int pass;
    int rank;
    int count;
    int score;
    int swap;

    if (resultShown) {
        return;
    }
    if (playerCount == 1) {
        HISCORE_SubmitScore(LANGUAGE_GetText("bugzzz:HISCORE"), bugs[winner].score, scoreLimits, NULL);
    } else {
        for (i = 0; i < PLAYERS; i++) {
            order[i] = i;
        }
        for (pass = 0; pass < PLAYERS; pass++) {
            for (i = 0; i < PLAYERS - 1; i++) {
                if (bugs[order[i + 1]].score > bugs[order[i]].score) {
                    swap = order[i];
                    order[i] = order[i + 1];
                    order[i + 1] = swap;
                }
            }
        }
        message[0] = '\0';
        rank = 1;
        count = 1;
        score = 0;
        for (i = 0; i < PLAYERS; i++) {
            if (!playing[i]) {
                continue;
            }
            sprintf(line, LANGUAGE_GetText("bugzzz:RANKFORMAT"), rank, LANGUAGE_GetText(colorNames[order[i]]),
                bugs[order[i]].score);
            if (bugs[order[i]].score == score) {
                count++;
            } else {
                rank += count;
                count = 1;
                score = bugs[order[i]].score;
            }
            strcat(message, line);
        }
        inDialog = 1;
        MSGDLG_Show(LANGUAGE_GetText("bugzzz:RANKTITLE"), message, MSGDLG_OK);
        inDialog = 0;
    }
    gameOver = 1;
    resultShown = 1;
    GAME_SetInProgress(0);
}

static int bugzzz_ItemsOverlap(Item *first, Item *second)
{
    Rect a;
    Rect b;

    a.left = (int)(first->x - first->size / 4);
    a.right = (int)(PRINT_Divide(first->size, 4) + first->x);
    a.top = (int)(first->y - first->size / 4);
    a.bottom = (int)(first->y + first->size / 4);
    b.left = (int)(second->x - second->size / 4);
    b.right = (int)(second->x + second->size / 4);
    b.top = (int)(second->y - second->size / 4);
    b.bottom = (int)(second->y + ANIMSEQ_Divide(second->size, 4));
    return bugzzz_RectsOverlap(&a, &b) != 0;
}

static int bugzzz_RectsOverlap(Rect *a, Rect *b)
{
    if (a->left > b->right) {
        return 0;
    }
    if (a->right < b->left) {
        return 0;
    }
    if (a->top > b->bottom) {
        return 0;
    }
    return a->bottom >= b->top;
}

static void bugzzz_SetSpeed(Bug *bug, float speed)
{
    if (speed > SPACING) {
        speed = SPACING;
    }
    bug->step = bug->headStep = SPACING / speed;
    bug->speed = speed;
}

static void bugzzz_UpdateItems(void)
{
    int i;

    for (i = 0; i < ITEMS; i++) {
        if (items[i].pending && seconds >= items[i].spawnTime) {
            items[i].pending = 0;
            items[i].visible = 1;
            items[i].startTick = ticks;
            switch (items[i].type) {
            case ITEM_YELLOW_ANT:
            case ITEM_RED_ANT:
            case ITEM_ANT:
                bugzzz_PlaySound(antSound, 0);
                break;
            case ITEM_RED_MUSHROOM:
                bugzzz_PlaySound(blackSound, 0);
                break;
            case ITEM_GREEN_MUSHROOM:
                bugzzz_PlaySound(blueSound, 0);
                break;
            case ITEM_BLUE_MUSHROOM:
                bugzzz_PlaySound(greenSound, 0);
                break;
            case ITEM_BLACK_MUSHROOM:
                bugzzz_PlaySound(redSound, 0);
                break;
            case ITEM_WHITE_MUSHROOM:
                bugzzz_PlaySound(whiteSound, 0);
                break;
            }
        }
        if (items[i].visible) {
            switch (items[i].type) {
            case ITEM_ANT:
                if (items[i].pause <= 0 && items[i].state == ITEM_WALKING) {
                    items[i].x += bugzzz_GetAntSpeed(ITEM_ANT) * (Unrounded)cos(items[i].angle) * frameScale;
                    items[i].y -= bugzzz_GetAntSpeed(ITEM_ANT) * (Unrounded)sin(items[i].angle) * frameScale;
                } else {
                    items[i].pause--;
                }
                break;
            case ITEM_RED_ANT:
                if (items[i].pause <= 0 && items[i].state == ITEM_WALKING) {
                    items[i].x += bugzzz_GetAntSpeed(ITEM_RED_ANT) * (Unrounded)cos(items[i].angle) * frameScale;
                    items[i].y -= bugzzz_GetAntSpeed(ITEM_RED_ANT) * (Unrounded)sin(items[i].angle) * frameScale;
                } else {
                    items[i].pause--;
                }
                break;
            case ITEM_YELLOW_ANT:
                if (items[i].pause <= 0 && items[i].state == ITEM_WALKING) {
                    items[i].x += bugzzz_GetAntSpeed(ITEM_YELLOW_ANT) * (Unrounded)cos(items[i].angle) * frameScale;
                    items[i].y -= bugzzz_GetAntSpeed(ITEM_YELLOW_ANT) * (Unrounded)sin(items[i].angle) * frameScale;
                } else {
                    items[i].pause--;
                }
                break;
            }
            bugzzz_TurnItem(&items[i]);
        }
    }
}

static Unrounded bugzzz_GetAntSpeed(int type)
{
    switch (type) {
    case ITEM_ANT:
        return levels[level].antSpeed * 2;
    case ITEM_RED_ANT:
        return levels[level].antSpeed * 1.5f;
    case ITEM_YELLOW_ANT:
        return levels[level].antSpeed;
    }
    return 0.0f;
}

static void bugzzz_TurnItem(Item *item)
{
    int i;
    Item *other;

    if (!item->moving || item->state != ITEM_WALKING) {
        return;
    }
    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && bugzzz_ItemHitsPlayer(item, &bugs[i])) {
            if (bugzzz_GetHeading(item->angle + PI) != bugzzz_GetHeading(item->oldAngle)) {
                item->oldAngle = item->angle;
                item->angle += PI;
            }
        }
    }
    if (item->turning) {
        if ((int)item->x <= playArea.left) {
            item->oldAngle = item->angle;
            item->angle = bugzzz_RandomAngleBetween(-1.4959966f, 1.4959966f);
            item->pause = EVENT_RandomRange(24, 68);
            item->state = ITEM_STOPPED;
            item->x = playArea.left + 1.0f;
        }
        if ((int)item->x >= playArea.right) {
            item->oldAngle = item->angle;
            item->angle = bugzzz_RandomAngleBetween(1.6534699f, 4.7950625f);
            item->pause = EVENT_RandomRange(24, 68);
            item->state = ITEM_STOPPED;
            item->x = playArea.right - 1.0f;
        }
        if ((int)item->y <= playArea.top) {
            item->oldAngle = item->angle;
            item->angle = bugzzz_RandomAngleBetween(3.1915927f, 6.2331853f);
            item->pause = EVENT_RandomRange(24, 68);
            item->state = ITEM_STOPPED;
            item->y = playArea.top + 1.0f;
        }
        if ((int)item->y >= playArea.bottom) {
            item->oldAngle = item->angle;
            item->angle = bugzzz_RandomAngleBetween(0.05f, 3.0915928f);
            item->pause = EVENT_RandomRange(24, 68);
            item->state = ITEM_STOPPED;
            item->y = playArea.bottom - 1.0f;
        }
        if (bugzzz_HitsTree((int)item->x, (int)item->y)) {
            if (item->blockedCount > 5) {
                item->visible = 0;
                bugzzz_SpawnItem(item->type, EVENT_Random(SPAWN_DELAY));
            }
            item->blockedCount++;
            item->oldAngle = item->angle;
            item->angle += PI / 2;
            item->angle += bugzzz_RandomAngleBetween(0.1f, 3.0415928f);
            item->pause = EVENT_RandomRange(24, 68);
            item->state = ITEM_STOPPED;
            item->x = (float)(item->x + cos(item->angle) * 2);
            item->y -= (Unrounded)(sin(item->angle) * 2);
        } else {
            item->blockedCount = 0;
        }
    } else if (bugzzz_IsOutside((int)item->x, (int)item->y)) {
        item->visible = 0;
        bugzzz_SpawnItem(item->type, EVENT_Random(SPAWN_DELAY));
    } else if (bugzzz_HitsTree((int)item->x, (int)item->y)) {
        if (item->blockedCount > 5) {
            item->visible = 0;
            bugzzz_SpawnItem(item->type, EVENT_Random(SPAWN_DELAY));
        }
        item->blockedCount++;
        item->oldAngle = item->angle;
        item->angle += PI / 2;
        item->angle += bugzzz_RandomAngleBetween(0.1f, 3.0415928f);
        item->pause = EVENT_RandomRange(24, 68);
        item->state = ITEM_STOPPED;
        item->x = (float)(item->x + cos(item->angle) * 2);
        item->y -= (Unrounded)(sin(item->angle) * 2);
    } else {
        item->blockedCount = 0;
    }
    if (item->type <= ITEM_ANT) {
        for (i = 0; i < ITEMS; i++) {
            other = &items[i];
            if (other->visible && other != item && bugzzz_ItemsOverlap(item, other)) {
                if (item->bounce) {
                    item->oldAngle = item->angle;
                    item->angle += PI / 2;
                    item->angle += bugzzz_RandomAngleBetween(0.5f, 2.6415927f);
                    item->pause = EVENT_RandomRange(24, 68);
                    item->state = ITEM_STOPPED;
                    item->bounce = 0;
                }
                return;
            }
        }
        item->bounce = 1;
    }
}

static int bugzzz_GetHeading(float angle)
{
    Unrounded turned;

    angle += PI / 2;
    if (angle < 0) {
        turned = angle - (Unrounded)floor(angle * ((float)(1.0f / TWO_PI))) * TWO_PI;
    } else {
        turned = (Unrounded)fmod(angle, TWO_PI);
    }
    return (int)((Unrounded)(turned * ((float)(1.0f / TWO_PI))) * DIRECTIONS);
}

static Unrounded bugzzz_RandomAngleBetween(float low, float high)
{
    return EVENT_RandomRange((int)(low * ((float)(1000 / TWO_PI))), (int)(high * ((float)(1000 / TWO_PI))))
        * RANDOM_ANGLE_STEP;
}

static int bugzzz_IsOutside(int x, int y)
{
    if (x < -20) {
        return 1;
    }
    if (y < -20) {
        return 1;
    }
    return y >= 620;
}

static int bugzzz_HitsTree(int x, int y)
{
    if (x < 0) {
        return 0;
    }
    if (y < 0) {
        return 0;
    }
    if (y >= SCENE_HEIGHT - 1) {
        return 0;
    }
    return treeMask->pixels[y * treeMask->width + x] != treeMask->pixels[200];
}

static int bugzzz_ItemHitsPlayer(Item *item, Bug *bug)
{
    Rect itemRect;
    Rect segmentRect;
    Segment *segment = &bug->head;
    float half;
    int i;

    half = (float)(item->size / 2);
    itemRect.left = (int)(item->x - half);
    itemRect.right = (int)(item->x + half);
    itemRect.top = (int)(item->y - half);
    itemRect.bottom = (int)(item->y + half);
    for (i = 0; segment != NULL; segment = segment->next, i++) {
        if (i == bug->length) {
            break;
        }
        segmentRect.left = (int)(segment->x - bug->picture->size / 4);
        segmentRect.right = (int)(segment->x + bug->picture->size / 4);
        segmentRect.top = (int)(segment->y - bug->picture->size / 4);
        segmentRect.bottom = (int)(segment->y + bug->picture->size / 4);
        if (bugzzz_RectsOverlap(&itemRect, &segmentRect)) {
            return 1;
        }
    }
    return 0;
}

static void bugzzz_DrawItems(void)
{
    Item *item;
    int i;

    for (i = 0; i < ITEMS; i++) {
        item = &items[i];
        if (!item->visible) {
            continue;
        }
        switch (item->state) {
        case ITEM_APPEARING:
            if (bugzzz_DrawFrame((int)item->x, (int)item->y, item->appearPicture, item->startTick,
                    bugzzz_GetHeading(item->angle))
                && item->walkPicture != NULL) {
                item->state++;
            }
            break;
        case ITEM_WALKING:
            bugzzz_DrawFrame((int)item->x, (int)item->y, item->walkPicture, item->startTick,
                bugzzz_GetHeading(item->angle));
            break;
        case ITEM_STOPPED:
            if (item->pause >= 0) {
                bugzzz_DrawFrame((int)item->x, (int)item->y, item->stopPicture, item->startTick,
                    bugzzz_GetHeading(item->oldAngle));
            } else {
                bugzzz_DrawFrame((int)item->x, (int)item->y, item->walkPicture, item->startTick,
                    bugzzz_GetHeading(item->angle));
                item->state = ITEM_WALKING;
            }
            break;
        case ITEM_FROZEN:
            bugzzz_DrawFrame((int)item->x, (int)item->y, item->walkPicture, ticks, bugzzz_GetHeading(item->angle));
            break;
        case ITEM_VANISHING:
            if (bugzzz_DrawFrame((int)item->x, (int)item->y, item->vanishPicture, item->startTick,
                    bugzzz_GetHeading(item->angle))) {
                item->visible = 0;
            }
            break;
        }
    }
}

static int bugzzz_DrawFrame(int x, int y, Picture *picture, int startTick, int direction)
{
    int finished = 0;
    int elapsed;
    int frame;

    if (picture == NULL) {
        return 0;
    }
    elapsed = ticks - startTick;
    if (elapsed < 0) {
        elapsed = 0;
    }
    frame = (int)(elapsed * picture->rate);
    if (!picture->directional) {
        direction = 0;
    }
    if (picture->once) {
        if (frame >= picture->frames) {
            finished = 1;
            frame = picture->frames - 1;
        }
    } else {
        frame %= picture->frames;
    }
    direction %= DIRECTIONS;
    direction >>= picture->shift;
    x -= picture->size / 2;
    y -= picture->size / 2;
    DRAW_BltRectClipped(WINDRAW_GetBackBuffer(), picture->surface, frame * picture->size, direction * picture->size, x,
        y, picture->size, picture->size, 1);
    DRAW_Invalidate(x, y, x + picture->size, y + picture->size);
    return finished;
}

static void bugzzz_UpdateBranch(void)
{
    int frame = (int)((1.0f - (float)bugzzz_GetTimeLeft() / levels[level].time) * BRANCHES);

    if (branch == -1) {
        SCENE_AddAnim(&branches[0], -1, -1, 99);
        branch = frame;
    } else if (frame != branch) {
        SCENE_RemoveAnim(&branches[branch]);
        SCENE_AddAnim(&branches[frame], -1, -1, 10);
        branch = frame;
    }
}

static int bugzzz_GetTimeLeft(void)
{
    return endTime - seconds;
}

static void bugzzz_AwardExtraLife(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && bugs[i].score >= extraLifeScore) {
            bugzzz_SpawnItem(ITEM_EXTRA_LIFE, SPAWN_DELAY);
            extraLifeScore += EXTRA_LIFE_SCORE;
        }
    }
}

static void bugzzz_StopBlinking(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && bugs[i].blinking && bugs[i].blinkEnd <= ticks) {
            bugs[i].blinking = 0;
        }
    }
}

static void bugzzz_UpdateShots(void)
{
    Rect rect;
    int i;
    int j;

    for (j = 0; j < SHOTS; j++) {
        if (!shots[j].active) {
            continue;
        }
        shots[j].x += frameScale * shots[j].speedX;
        shots[j].y += frameScale * shots[j].speedY;
        shots[j].distance += frameScale * shots[j].speed;
        if (shots[j].distance > SHOT_RANGE) {
            shots[j].active = 0;
            continue;
        }
        if (bugzzz_IsBlocked((int)shots[j].x, (int)shots[j].y)) {
            shots[j].active = 0;
            continue;
        }
        for (i = 0; i < ITEMS; i++) {
            if (!items[i].visible) {
                continue;
            }
            rect.left = (int)items[i].x - items[i].size / 3;
            rect.right = (int)items[i].x + items[i].size / 3;
            rect.top = (int)items[i].y - items[i].size / 3;
            rect.bottom = (int)items[i].y + items[i].size / 3;
            if (bugzzz_Contains((int)shots[j].x, (int)shots[j].y, &rect)) {
                if (items[i].type <= ITEM_ANT) {
                    items[i].state = ITEM_FROZEN;
                    bugzzz_PlaySound(antHitSound, 0);
                } else {
                    items[i].state = ITEM_VANISHING;
                    items[i].startTick = ticks;
                }
                shots[j].active = 0;
                break;
            }
        }
    }
}

static int bugzzz_Contains(int x, int y, Rect *rect)
{
    if (x < rect->left) {
        return 0;
    }
    if (x > rect->right) {
        return 0;
    }
    if (y < rect->top) {
        return 0;
    }
    return y <= rect->bottom;
}

static int bugzzz_IsBlocked(int x, int y)
{
    if (x < 0) {
        return 1;
    }
    if (y < 0) {
        return 1;
    }
    if (y >= SCENE_HEIGHT) {
        return 1;
    }
    return treeMask->pixels[y * treeMask->width + x] != treeMask->pixels[200];
}

static void bugzzz_DrawShots(void)
{
    int i;

    for (i = 0; i < SHOTS; i++) {
        if (shots[i].active) {
            bugzzz_DrawFrame((int)shots[i].x, (int)shots[i].y, &pictures[PICTURE_SHOT], 0, 0);
        }
    }
}

static void bugzzz_DrawPopups(void)
{
    int i;

    for (i = 0; i < POPUPS; i++) {
        if (popups[i].active && popups[i].picture != NULL) {
            if (bugzzz_DrawFrame((int)popups[i].x, (int)popups[i].y, popups[i].picture, popups[i].startTick, 0)) {
                popups[i].active = 0;
            }
        }
    }
}

static void bugzzz_UpdateBugs(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && bugzzz_IsAlive(&bugs[i]) && !bugzzz_IsDying(&bugs[i])) {
            if (bugzzz_HitsSomething(&bugs[i])) {
                bugzzz_Kill(&bugs[i]);
            }
            if (!bugs[i].blinking || ticks & 1) {
                bugzzz_DrawPlayer(&bugs[i]);
            }
        }
    }
}

static void bugzzz_DrawPlayer(Bug *bug)
{
    bugzzz_DrawBody(bug->head.next, bug->dying ? bug->dieTick : 0, bug->length);
    if (bug->eating) {
        bug->head.picture = &pictures[PICTURE_EAT];
        if (bugzzz_DrawSegment(&bug->head, bug->eatTick)) {
            bug->eating = 0;
        }
    } else if (bug->dying) {
        bug->head.picture = &pictures[PICTURE_DIE];
        if (bugzzz_DrawSegment(&bug->head, bug->dieTick)) {
            bug->dying = 0;
            bug->died = 1;
        }
    } else {
        bug->head.picture = &pictures[PICTURE_HEAD];
        bugzzz_DrawSegment(&bug->head, 0);
    }
}

static int bugzzz_DrawSegment(Segment *segment, int startTick)
{
    return bugzzz_DrawFrame((int)segment->x, (int)segment->y, segment->picture, startTick,
        bugzzz_GetHeading(segment->angle));
}

static void bugzzz_DrawBody(Segment *segment, int startTick, int count)
{
    count--;
    if (segment->next != NULL && count > 0) {
        bugzzz_DrawBody(segment->next, startTick - 1, count);
    }
    bugzzz_DrawSegment(segment, startTick);
}

static int bugzzz_IsAlive(Bug *bug)
{
    return bug->lives > 0;
}

static int bugzzz_HitsSomething(Bug *bug)
{
    int i;

    if (bug->poisoned) {
        return 1;
    }
    if (bugzzz_HitsWall(bug)) {
        return 1;
    }
    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && &bugs[i] != bug && bugzzz_IsAlive(&bugs[i])) {
            if (bugzzz_HitsHead(bug, &bugs[i]) || bugzzz_HitsBody(bug, &bugs[i])) {
                return 1;
            }
        }
    }
    for (i = 0; i < SHOTS; i++) {
        if (shots[i].active) {
            if (bugzzz_ShotHitsHead(bug, &shots[i])) {
                shots[i].active = 0;
                shots[i].owner->frags++;
                return 1;
            }
            if (bugzzz_ShotHitsBody(bug, &shots[i])) {
                shots[i].active = 0;
            }
        }
    }
    return 0;
}

static int bugzzz_HitsWall(Bug *bug)
{
    Segment *segment = &bug->head;
    Rect rect;
    int direction;
    int x;
    int y;
    int i;

    direction = bugzzz_GetDirection(bug->angle);
    x = (int)(cosines[direction] * HEAD_REACH + bug->x);
    y = (int)(bug->y - sines[direction] * HEAD_REACH);
    if (bugzzz_IsBlocked(x, y)) {
        return 1;
    }
    for (i = 0; segment != NULL; segment = segment->next, i++) {
        if (i == bug->length) {
            break;
        }
        if (i > SOLID_SEGMENTS) {
            rect.left = (int)(segment->x - bug->picture->size / 4);
            rect.right = (int)(segment->x + bug->picture->size / 4);
            rect.top = (int)(segment->y - bug->picture->size / 4);
            rect.bottom = (int)(segment->y + bug->picture->size / 4);
            if (bugzzz_Contains(x, y, &rect)) {
                return 1;
            }
        }
    }
    return 0;
}

static int bugzzz_GetDirection(float angle)
{
    Unrounded turned;

    if (angle < 0) {
        turned = angle - (Unrounded)floor(angle * ((float)(1.0f / TWO_PI))) * TWO_PI;
    } else {
        turned = (Unrounded)fmod(angle, TWO_PI);
    }
    return (int)((Unrounded)(turned * ((float)(1.0f / TWO_PI))) * DIRECTIONS);
}

static int bugzzz_HitsHead(Bug *bug, Bug *other)
{
    Rect rect;
    int direction;
    int x;
    int y;

    direction = bugzzz_GetDirection(bug->angle);
    x = (int)(cosines[direction] * HEAD_REACH + bug->x);
    y = (int)(bug->y - sines[direction] * HEAD_REACH);
    rect.left = (int)(other->x - other->picture->size / 4);
    rect.right = (int)(other->x + other->picture->size / 4);
    rect.top = (int)(other->y - other->picture->size / 4);
    rect.bottom = (int)(other->y + other->picture->size / 4);
    return bugzzz_Contains(x, y, &rect) != 0;
}

static int bugzzz_ShotHitsHead(Bug *bug, Shot *shot)
{
    Rect rect;
    int x;
    int y;

    if (bug == shot->owner) {
        return 0;
    }
    x = (int)shot->x;
    y = (int)shot->y;
    rect.left = (int)(bug->x - bug->picture->size / 4);
    rect.right = (int)(bug->x + bug->picture->size / 4);
    rect.top = (int)(bug->y - bug->picture->size / 4);
    rect.bottom = (int)(bug->y + bug->picture->size / 4);
    return bugzzz_Contains(x, y, &rect) != 0;
}

static int bugzzz_ShotHitsBody(Bug *bug, Shot *shot)
{
    Segment *segment;
    Rect rect;
    int x;
    int y;
    int i;

    x = (int)shot->x;
    y = (int)shot->y;
    for (i = 0, segment = bug->head.next; segment != NULL; segment = segment->next, i++) {
        if (i >= bug->length) {
            break;
        }
        rect.left = (int)(segment->x - bug->picture->size / 4);
        rect.right = (int)(segment->x + bug->picture->size / 4);
        rect.top = (int)(segment->y - bug->picture->size / 4);
        rect.bottom = (int)(segment->y + bug->picture->size / 4);
        if (bugzzz_Contains(x, y, &rect)) {
            return 1;
        }
    }
    return 0;
}

static int bugzzz_HitsBody(Bug *bug, Bug *other)
{
    Segment *segment;
    Rect rect;
    int direction;
    int x;
    int y;
    int i;

    direction = bugzzz_GetDirection(bug->angle);
    x = (int)(cosines[direction] * HEAD_REACH + bug->x);
    y = (int)(bug->y - sines[direction] * HEAD_REACH);
    for (i = 0, segment = other->head.next; segment != NULL; segment = segment->next, i++) {
        if (i >= other->length) {
            break;
        }
        rect.left = (int)((int)segment->x - segment->picture->size / 4);
        rect.right = (int)((int)segment->x + segment->picture->size / 4);
        rect.top = (int)((int)segment->y - segment->picture->size / 4);
        rect.bottom = (int)((int)segment->y + segment->picture->size / 4);
        if (bugzzz_Contains(x, y, &rect)) {
            return 1;
        }
    }
    return 0;
}

static int bugzzz_IsDying(Bug *bug)
{
    return bug->dying != 0;
}

static void bugzzz_Kill(Bug *bug)
{
    if (!bug->blinking && bug->lives > 0) {
        if (!deathmatch) {
            bug->lives--;
        } else {
            bug->deaths++;
        }
        bug->dying = 1;
        bugzzz_PlaySound(deathSound, 0);
        bugzzz_PlaySound(explodeSound, 0);
        bug->dieTick = ticks;
        bugzzz_SetBodyImage(bug, &pictures[PICTURE_EXPLODE]);
    }
}

static int bugzzz_CheckTimeout(void)
{
    int i;

    if (timedOut) {
        return 1;
    }
    if (bugzzz_IsTimeUp()) {
        for (i = 0; i < PLAYERS; i++) {
            if (playing[i] && (bugzzz_IsAlive(&bugs[i]) || !bugzzz_IsDying(&bugs[i]))) {
                bugzzz_Kill(&bugs[i]);
            }
        }
        timedOut = 1;
        SCENE_RemoveAnim(&birdPeck);
        SCENE_StopAnim(&birdPeck);
        for (i = 0; i < LENGTH(branches); i++) {
            if (SCENE_IsAdded(&branches[i])) {
                SCENE_RemoveAnim(&branches[i]);
            }
        }
        if (level == 0) {
            SCENE_AddAnim(&birdPecked, -1, -1, 10);
            SCENE_StartAnim(&birdPecked);
        } else {
            SCENE_AddAnim(&branchFall, -1, -1, 10);
            SCENE_StartAnim(&branchFall);
        }
        LABEL_Print(&clockLabels[panel & 1], &statusFont, "00:00", ALIGN_RIGHT_MIDDLE);
        return 1;
    }
    return 0;
}

static int bugzzz_IsTimeUp(void)
{
    return !bugzzz_GetTimeLeft();
}

static void bugzzz_DrawStatus(void)
{
    char text[256];
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i]) {
            sprintf(text, "%d", bugs[i].score);
            LABEL_Print(&scoreLabels[i].label, &statusFont, text, ALIGN_LEFT_MIDDLE);
            sprintf(text, "%d", levels[level].food - bugs[i].food);
            LABEL_Print(&foodLabels[i].label, &statusFont, text, ALIGN_LEFT_MIDDLE);
            sprintf(text, "%d", bugs[i].lives);
            LABEL_Print(&lifeLabels[i].label, &statusFont, text, ALIGN_LEFT_MIDDLE);
            sprintf(text, "%d", bugs[i].ammo);
            LABEL_Print(&ammoLabels[i].label, &statusFont, text, ALIGN_LEFT_MIDDLE);
            if (deathmatch) {
                DRAW_Print(WINDRAW_GetBackBuffer(), i * 100, 5, &smallFont, 0x7fff, "frags: %d", bugs[i].frags);
            }
        }
    }
    sprintf(text, "%d", level + 1);
    LABEL_Print(&levelLabels[panel & 1], &smallFont, text, ALIGN_RIGHT_MIDDLE);
    sprintf(text, "%02d:%02d", bugzzz_GetTimeLeft() / SECONDS_PER_MINUTE, bugzzz_GetTimeLeft() % SECONDS_PER_MINUTE);
    LABEL_Print(&clockLabels[panel & 1], &smallFont, text, ALIGN_RIGHT_MIDDLE);
}

static void bugzzz_FeedPlayers(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && bugzzz_IsAlive(&bugs[i]) && !bugzzz_IsDying(&bugs[i])) {
            bugzzz_Eat(&bugs[i]);
        }
    }
}

static void bugzzz_Eat(Bug *bug)
{
    Item *other;
    Sound *sound;
    Rect rect;
    int direction;
    int i;
    int j;
    int x;
    int y;

    direction = bugzzz_GetDirection(bug->angle);
    x = (int)(cosines[direction] * HEAD_REACH + bug->x);
    y = (int)(bug->y - sines[direction] * HEAD_REACH);
    for (i = 0; i < ITEMS; i++) {
        if (!items[i].visible || items[i].state == ITEM_APPEARING || items[i].state == ITEM_VANISHING) {
            continue;
        }
        if (items[i].type == ITEM_RED_MUSHROOM) {
            rect.left = (int)items[i].x - items[i].size / 5;
            rect.right = (int)items[i].x + items[i].size / 5;
            rect.top = (int)items[i].y - items[i].size / 5;
            rect.bottom = (int)items[i].y + items[i].size / 5;
        } else {
            rect.left = (int)items[i].x - items[i].size / 3;
            rect.right = (int)items[i].x + items[i].size / 3;
            rect.top = (int)items[i].y - items[i].size / 3;
            rect.bottom = (int)items[i].y + items[i].size / 3;
        }
        if (!bugzzz_Contains(x, y, &rect)) {
            continue;
        }
        bugzzz_AddPoints(bug, items[i].type);
        if (items[i].type <= ITEM_ANT || deathmatch) {
            bugzzz_SpawnItem(items[i].type, EVENT_Random(SPAWN_DELAY));
        }
        sound = NULL;
        switch (items[i].type) {
        case ITEM_YELLOW_ANT:
        case ITEM_RED_ANT:
        case ITEM_ANT:
            bug->food++;
            sound = munchSound;
            items[i].visible = 0;
            break;
        case ITEM_WHITE_MUSHROOM:
            bugzzz_SetSpeed(bug, bugzzz_GetSpeed() + BOOST_SPEED);
            bug->boosted = 1;
            bug->boostStart = seconds;
            items[i].state = ITEM_VANISHING;
            items[i].startTick = ticks;
            sound = speedSound;
            break;
        case ITEM_BLACK_MUSHROOM:
            bugzzz_SetSpeed(bug, bugzzz_GetSpeed() - SLOW_SPEED);
            bug->boosted = 1;
            bug->boostStart = seconds;
            items[i].state = ITEM_VANISHING;
            items[i].startTick = ticks;
            sound = slowSound;
            break;
        case ITEM_BLUE_MUSHROOM:
            bug->ammo += AMMO_PICKUP;
            items[i].state = ITEM_VANISHING;
            items[i].startTick = ticks;
            sound = ammoSound;
            break;
        case ITEM_RED_MUSHROOM:
            bug->poisoned = 1;
            items[i].state = ITEM_VANISHING;
            items[i].startTick = ticks;
            sound = poisonSound;
            break;
        case ITEM_EXTRA_LIFE:
            sound = EVENT_Random(2) ? extraLifeSound2 : extraLifeSound;
            items[i].state = ITEM_VANISHING;
            items[i].startTick = ticks;
            bug->lives++;
            break;
        case ITEM_GREEN_MUSHROOM:
            for (j = 0; j < ITEMS; j++) {
                other = &items[j];
                if (other->visible && other->type <= ITEM_ANT) {
                    other->state = ITEM_FROZEN;
                }
            }
            items[i].state = ITEM_VANISHING;
            items[i].startTick = ticks;
            sound = stopAntsSound;
            break;
        }
        bugzzz_PlaySound(sound, 0);
        if (!bug->eating) {
            bug->eating = 1;
            bug->eatTick = ticks;
        }
        if (bug->length < MAX_LENGTH) {
            bug->length++;
        }
    }
}

static void bugzzz_AddPoints(Bug *bug, int type)
{
    int points = 0;

    switch (type) {
    case ITEM_YELLOW_ANT:
    case ITEM_BLACK_MUSHROOM:
        points = 5;
        break;
    case ITEM_RED_ANT:
    case ITEM_WHITE_MUSHROOM:
    case ITEM_BLUE_MUSHROOM:
        points = 10;
        break;
    case ITEM_RED_MUSHROOM:
        points = 0;
        break;
    case ITEM_ANT:
    case ITEM_GREEN_MUSHROOM:
        points = 15;
        break;
    }
    bug->score += points;
    bugzzz_ShowPoints(bug, points);
}

static void bugzzz_ShowPoints(Bug *bug, int points)
{
    int i;

    for (i = 0; i < POPUPS; i++) {
        if (popups[i].active) {
            continue;
        }
        switch (points) {
        case 5:
            popups[i].picture = &pictures[PICTURE_FIVE];
            break;
        case 10:
            popups[i].picture = &pictures[PICTURE_TEN];
            break;
        case 15:
            popups[i].picture = &pictures[PICTURE_FIFTEEN];
            break;
        default:
            popups[i].picture = NULL;
            break;
        }
        popups[i].x = (int)((Unrounded)cos(bug->angle + PI / 4) * 20.0f + bug->x);
        popups[i].y = (int)(bug->y - (Unrounded)sin(bug->angle + PI / 4) * 20.0f);
        popups[i].startTick = ticks;
        popups[i].active = 1;
        break;
    }
}

static void bugzzz_UpdatePlayers(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && bugzzz_IsAlive(&bugs[i]) && !bugzzz_IsDying(&bugs[i])) {
            bugzzz_Steer(&bugs[i]);
        }
    }
    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && bugzzz_IsAlive(&bugs[i]) && !bugzzz_IsDying(&bugs[i])) {
            bugzzz_CheckBoost(&bugs[i]);
        }
    }
    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && bugzzz_IsAlive(&bugs[i]) && !bugzzz_IsDying(&bugs[i])) {
            bugzzz_MovePlayer(&bugs[i]);
        }
    }
}

static void bugzzz_MovePlayer(Bug *bug)
{
    Unrounded dx;
    float dy;
    float distance;
    float step;

    bug->x = (float)(cos(bug->angle) * bug->speed * frameScale + bug->x);
    bug->y -= (Unrounded)(sin(bug->angle) * bug->speed * frameScale);
    bug->head.x = bug->x;
    bug->head.y = bug->y;
    dx = bug->head.x - bug->head.oldX;
    dy = bug->head.y - bug->head.oldY;
    distance = dx * dx + dy * dy;
    step = SPACING / (Unrounded)sqrt(dx * dx + dy * dy);
    if (distance >= SPACING * SPACING) {
        bug->head.oldAngle = bug->angle;
        bug->head.oldX += step * dx;
        bug->head.oldY += step * dy;
        bugzzz_StoreSegment(bug->head.next, &bug->head);
        distance -= SPACING * SPACING;
    }
    if (distance > 0) {
        distance = (float)sqrt(distance);
    }
    bug->head.angle = bug->angle;
    bug->head.direction = bugzzz_GetHeading(bug->angle);
    if (bug->head.next != NULL) {
        bugzzz_FollowSegment(bug->head.next, &bug->head, bug->speed, 0, distance * ((float)(1.0f / SPACING)));
    }
}

static void bugzzz_FollowSegment(Segment *segment, Segment *leader, float speed, int index, float step)
{
    if (index != 0) {
        segment->x = (leader->oldX - segment->oldX) * step + segment->oldX;
        segment->y = (leader->oldY - segment->oldY) * step + segment->oldY;
        segment->angle = (leader->oldAngle - segment->oldAngle) * step + segment->oldAngle;
    } else {
        segment->x = leader->x;
        segment->y = leader->y;
        segment->angle = leader->angle;
    }
    segment->direction = bugzzz_GetHeading(segment->angle);
    if (segment->next != NULL) {
        bugzzz_FollowSegment(segment->next, segment, speed, index + 1, step);
    }
}

static void bugzzz_StoreSegment(Segment *segment, Segment *leader)
{
    if (segment->next != NULL) {
        bugzzz_StoreSegment(segment->next, segment);
    }
    segment->oldX = leader->oldX;
    segment->oldY = leader->oldY;
    segment->oldAngle = leader->oldAngle;
}

static void bugzzz_Steer(Bug *bug)
{
    int player = 0;
    int i;

    /* The players choose their colors, and the gamepads go to those who take part. */
    for (i = 0; &bugs[i] != bug; i++) {
        player += playing[i];
    }
    if (EVENT_IsKeyDown(bug->leftKey) || GAMEPAD_IsDown(GAMEPAD_LEFT, player, playerCount)) {
        bug->angle += frameScale * TURN_SPEED;
    }
    if (EVENT_IsKeyDown(bug->rightKey) || GAMEPAD_IsDown(GAMEPAD_RIGHT, player, playerCount)) {
        bug->angle -= frameScale * TURN_SPEED;
    }
    if (EVENT_IsKeyDown(bug->fireKey) || GAMEPAD_IsDown(GAMEPAD_ACTION, player, playerCount)) {
        bugzzz_Shoot(bug, spreadShot);
    }
}

static void bugzzz_Shoot(Bug *bug, int spread)
{
    float x[SPREAD_SHOTS];
    float y[SPREAD_SHOTS];
    int directions[SPREAD_SHOTS];
    Unrounded offset;
    int count;
    int i;
    int j;

    if (bug->ammo <= 0 || shotClock == bug->lastShot) {
        return;
    }
    directions[0] = bugzzz_GetDirection(bug->angle);
    x[0] = cosines[directions[0]] * HEAD_REACH + bug->x;
    y[0] = bug->y - sines[directions[0]] * HEAD_REACH;
    if (spread) {
        for (i = 1; i < SPREAD_SHOTS; i++) {
            offset = i & 1 ? -(i * 0.1f) : i * 0.1f;
            directions[i] = bugzzz_GetDirection(bug->angle + offset);
            x[i] = cosines[directions[i]] * HEAD_REACH + bug->x;
            y[i] = bug->y - sines[directions[i]] * HEAD_REACH;
        }
    }
    count = spread ? SPREAD_SHOTS : 1;
    for (i = 0; i < count; i++) {
        for (j = 0; j < SHOTS; j++) {
            if (!shots[j].active) {
                shots[j].x = x[i];
                shots[j].y = y[i];
                shots[j].speedX = (bug->speed + 3.0f) * cosines[directions[i]];
                shots[j].speedY = -((bug->speed + 3.0f) * sines[directions[i]]);
                shots[j].distance = 0;
                shots[j].speed = bug->speed + 3.0f;
                shots[j].active = 1;
                shots[j].owner = bug;
                bug->lastShot = shotClock;
                bug->ammo = spread ? bug->ammo : bug->ammo - 1;
                bugzzz_PlaySound(shootSound, 0);
                break;
            }
        }
    }
}

static void bugzzz_CheckBoost(Bug *bug)
{
    if (bug->boosted && seconds - bug->boostStart >= BOOST_TIME) {
        bugzzz_SetSpeed(bug, bugzzz_GetSpeed());
        bug->boosted = 0;
    }
}

static int bugzzz_IsAnyoneLeft(void)
{
    int left = 0;
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i] && (bugzzz_IsAlive(&bugs[i]) || bugzzz_IsDying(&bugs[i]))) {
            left = 1;
        }
    }
    return left;
}

static void bugzzz_UpdateFrameScale(void)
{
    int elapsed;

    if (resetClock) {
        lastFrame = EVENT_GetTime();
        resetClock = 0;
    }
    thisFrame = EVENT_GetTime();
    elapsed = thisFrame - lastFrame;
    lastFrame = thisFrame;
    frameScale = elapsed * 0.001f / (1.0f / frameRate);
}

static void bugzzz_ResetPlayers(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (joined[i] || playing[i]) {
            joined[i] = 1;
            bugzzz_SetLeaf(i, &readyAnims[i]);
        }
        playing[i] = 0;
    }
}

static int bugzzz_CheckLevel(void)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i]) {
            if (bugzzz_IsDying(&bugs[i])) {
                bugzzz_DrawPlayer(&bugs[i]);
                if (!bugzzz_IsDying(&bugs[i])) {
                    bugzzz_ResetPlayer(&bugs[i], i);
                    continue;
                }
            }
            bugzzz_IsAlive(&bugs[i]);
        }
    }
    if (bugzzz_IsLevelDone()) {
        bugzzz_ShowLevelDone();
        return 1;
    }
    return 0;
}

static void bugzzz_ShowLevelDone(void)
{
    char title[256];
    char text[256];
    int best;
    int i;

    best = -1;
    for (i = 0; i < PLAYERS; i++) {
        if (playing[i]) {
            if (best == -1) {
                best = i;
            } else if (bugs[i].score > bugs[best].score) {
                best = i;
            }
        }
    }
    sprintf(title, LANGUAGE_GetText("bugzzz:TITLEMSG"), level + 1);
    if (playerCount > 1) {
        sprintf(text, LANGUAGE_GetText("bugzzz:MPLAYERMSG"), LANGUAGE_GetText(colorNames[best]));
    } else {
        _snprintf(text, sizeof(text), "%s", LANGUAGE_GetText("bugzzz:SPLAYERMSG"));
    }
    MSGDLG_Show(title, text, MSGDLG_OK);
    bugzzz_BeginScroll();
}

static void bugzzz_BeginScroll(void)
{
    char text[256];
    int next;

    SCENE_AddAnim(bugzzz_GetNextBackground(), -1, -LEVEL_HEIGHT, 8);
    next = level;
    if (level < LEVELS - 1) {
        next++;
    }
    sprintf(text, "%d", next + 1);
    LABEL_Print(&levelLabels[(panel - 1) & 1], &smallFont, text, ALIGN_RIGHT_MIDDLE);
    sprintf(text, "%02d:%02d", ARRAY_Divide(levels[next].time, SECONDS_PER_MINUTE),
        levels[next].time % SECONDS_PER_MINUTE);
    LABEL_Print(&clockLabels[(panel - 1) & 1], &smallFont, text, ALIGN_RIGHT_MIDDLE);
    scrollStart = EVENT_GetTime();
    scrolling = 1;
}

static int bugzzz_IsLevelDone(void)
{
    int food = 0;
    int i;

    for (i = 0; i < PLAYERS; i++) {
        if (playing[i]) {
            food += bugs[i].food;
        }
    }
    return food >= levels[level].food;
}

static void bugzzz_SetTexts(PlayerLabel *labels, char *format)
{
    char text[256];
    int i;

    for (i = 0; i < PLAYERS; i++) {
        sprintf(text, format, i + 1);
        LABEL_SetText(&labels[i].label, &statusFont, text);
    }
}

static void bugzzz_Begin(char *backdrop)
{
    int i;

    SCENE_SetBackdrop(NULL);
    BITFONT_Load(&statusFont, "Comic Sans MS_08_VERY_DARK");
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&titleFont, "Amerigo BT_18_");
    running = 0;
    gameOver = 1;
    deathmatch = 0;
    spreadShot = 0;
    inDialog = 0;
    menuShown = 0;
    resultShown = 0;
    resetClock = 1;
    busy = 0;
    bugzzz_ResetLoading();
    memset(joined, 0, sizeof(joined));
    memset(playing, 0, sizeof(playing));
    seconds = 0;
    ticks = 0;
    shotClock = 0;
    unusedClock = 0;
    tickTimer = NULL;
    secondTimer = NULL;
    shotTimer = NULL;
    treeMask = NULL;
    frameRate = 0;
    for (i = 0; i < PLAYERS; i++) {
        memset(&leaves[i], 0, sizeof(leaves[i]));
        leaves[i].state = 1;
        leaves[i].anim = &joinAnims[i];
    }
    bugzzz_CreateLabels(scoreLabels, leafAnims);
    bugzzz_CreateLabels(ammoLabels, leafAnims);
    bugzzz_CreateLabels(lifeLabels, leafAnims);
    bugzzz_CreateLabels(foodLabels, leafAnims);
    bugzzz_CreateLabels(joinLabels, joinAnims);
    bugzzz_SetTexts(joinLabels,
        TOURNAMENT_IsActive() ? LANGUAGE_GetText("bugzzz:JOINMSG2") : LANGUAGE_GetText("bugzzz:JOINMSG1"));
    bugzzz_CreateLabels(readyLabels, readyAnims);
    bugzzz_SetTexts(readyLabels, LANGUAGE_GetText("bugzzz:READYMSG2"));
    levelLabels[0].defaultX = levelLabels[1].defaultX = 725;
    levelLabels[0].defaultY = levelLabels[1].defaultY = 230;
    clockLabels[0].defaultX = clockLabels[1].defaultX = 725;
    clockLabels[0].defaultY = clockLabels[1].defaultY = 310;
    LABEL_Create(&levelLabels[0], levelLabels[0].defaultX, levelLabels[0].defaultY, 80, 20, 10);
    LABEL_Create(&levelLabels[1], levelLabels[1].defaultX, levelLabels[1].defaultY, 80, 20, 10);
    LABEL_Create(&clockLabels[0], clockLabels[0].defaultX, clockLabels[0].defaultY, 80, 20, 10);
    LABEL_Create(&clockLabels[1], clockLabels[1].defaultY, clockLabels[1].defaultY, 80, 20, 10);
    levelLabels[0].defaultX = levelLabels[1].defaultX = 725;
    levelLabels[0].defaultY = levelLabels[1].defaultY = 230;
    clockLabels[0].defaultX = clockLabels[1].defaultX = 725;
    clockLabels[0].defaultY = clockLabels[1].defaultY = 310;
    panel = 0;
    SCENE_MoveAnim(&levelLabels[1], levelLabels[1].defaultX, levelLabels[1].defaultY + LEVEL_HEIGHT);
    SCENE_MoveAnim(&clockLabels[1], clockLabels[1].defaultX, clockLabels[1].defaultY + LEVEL_HEIGHT);
    frameRate = FRAME_RATE;
    joined[0] = 1;
    leaves[0].anim = &readyAnims[0];
    while (!loading.done) {
        bugzzz_Load();
    }
    bugzzz_TouchSurfaces(3);
    MUSIC_Play("subgame2", 0);
    redrawFrames = 2;
}

static void bugzzz_ResetLoading(void)
{
    memset(&loading, 0, sizeof(loading));
}

static void bugzzz_Load(void)
{
    int i;

    if (!loading.picturesDone) {
        pictures[loading.picture].surface = SCENE_LoadSurface(pictures[loading.picture].name);
        WINDRAW_SetColorKey(pictures[loading.picture].surface,
            WINDRAW_GetPixel(pictures[loading.picture].surface, 0, 0));
        if (++loading.picture == PICTURES) {
            loading.picturesDone = 1;
        }
    } else if (!loading.soundsDone) {
        sounds[loading.sound] = SCENE_LoadSound(soundNames[loading.sound]);
        if (++loading.sound == SOUNDS) {
            loading.soundsDone = 1;
        }
    } else if (!loading.done) {
        DRAW_SetClipRect(&BUGZZZ_scene.viewport);
        for (i = 0; i < PLAYERS; i++) {
            bugzzz_InitPlayer(&bugs[i], i);
        }
        bugs[0].leftKey = VK_LEFT;
        bugs[0].rightKey = VK_RIGHT;
        bugs[0].fireKey = VK_RETURN;
        bugs[1].leftKey = 'A';
        bugs[1].rightKey = 'S';
        bugs[1].fireKey = VK_CONTROL;
        bugs[2].leftKey = 'J';
        bugs[2].rightKey = 'K';
        bugs[2].fireKey = VK_SPACE;
        bugs[3].leftKey = VK_MULTIPLY;
        bugs[3].rightKey = VK_SUBTRACT;
        bugs[3].fireKey = VK_DIVIDE;
        tickTimer = EVENT_AddTimer(0, 66, (intptr_t)&ticks);
        secondTimer = EVENT_AddTimer(0, 1000, (intptr_t)&seconds);
        shotTimer = EVENT_AddTimer(0, 333, (intptr_t)&shotClock);
        bugzzz_NameSounds();
        bugzzz_InitTables();
        bugzzz_ClearSounds();
        bugzzz_ShowMenu(1);
        loading.done = 1;
    }
}

static void bugzzz_InitTables(void)
{
    Unrounded position;
    Unrounded speed;
    int i;

    for (i = 0; i < DIRECTIONS; i++) {
        cosines[i] = (float)cos(i * (TWO_PI / DIRECTIONS));
        sines[i] = (float)sin(i * (TWO_PI / DIRECTIONS));
    }
    position = 524.0f;
    speed = 0.0f;
    for (i = 0; i < LEAF_STEPS; i++) {
        leafSlide[i] = (int)position;
        position += speed;
        speed += 0.3f;
    }
    memset(items, 0, sizeof(items));
}

static void bugzzz_InitPlayer(Bug *bug, int index)
{
    int i;

    bug->head.picture = &pictures[PICTURE_HEAD];
    bug->leftKey = VK_LEFT;
    bug->rightKey = VK_RIGHT;
    bug->fireKey = VK_SPACE;
    bug->angle = 0;
    bug->y = 0;
    bug->x = 0;
    bug->length = START_LENGTH;
    bug->eating = 0;
    bug->dying = 0;
    bug->color = index &= PLAYERS - 1;
    bugzzz_SetBodyImage(bug, &pictures[colorPictures[index]]);
    for (i = 0; i < SEGMENTS; i++) {
        if (i < SEGMENTS - 1) {
            bug->body[i].next = &bug->body[i + 1];
        } else {
            bug->body[i].next = NULL;
        }
        bug->body[i].oldX = -(i * SPACING);
        bug->body[i].oldY = 0;
        bug->body[i].oldAngle = 0;
    }
    bug->head.next = &bug->body[0];
    bugzzz_SetSpeed(bug, bugzzz_GetSpeed());
    bug->picture = &pictures[PICTURE_HEAD];
}

static void bugzzz_ClearSounds(void)
{
    memset(soundCopies, 0, sizeof(soundCopies));
}

static void bugzzz_NameSounds(void)
{
    deathSound = sounds[SOUND_DEATH];
    explodeSound = sounds[SOUND_EXPLODE];
    munchSound = sounds[SOUND_MUNCH];
    shootSound = sounds[SOUND_SHOOT];
    antHitSound = sounds[SOUND_ANT_HIT];
    poisonSound = sounds[SOUND_POISON];
    ammoSound = sounds[SOUND_AMMO];
    stopAntsSound = sounds[SOUND_STOP_ANTS];
    speedSound = sounds[SOUND_SPEED];
    slowSound = sounds[SOUND_SLOW];
    blackSound = sounds[SOUND_BLACK];
    greenSound = sounds[SOUND_GREEN];
    blueSound = sounds[SOUND_BLUE];
    whiteSound = sounds[SOUND_WHITE];
    redSound = sounds[SOUND_RED];
    antSound = sounds[SOUND_ANT_APPEAR];
    startSound = sounds[SOUND_START];
    extraLifeSound = sounds[SOUND_EXTRA_LIFE];
    extraLifeSound2 = sounds[SOUND_EXTRA_LIFE_2];
    startClickSound = sounds[SOUND_START_CLICK];
}

static void bugzzz_CreateLabels(PlayerLabel *labels, Anim *anims)
{
    int i;

    for (i = 0; i < PLAYERS; i++) {
        LABEL_Create(&labels[i].label, labels[i].x + anims[i].defaultX, labels[i].y + anims[i].defaultY,
            labels[i].width, labels[i].height, 31);
        SCENE_RemoveAnim(&labels[i].label);
    }
}

static void bugzzz_TouchSurfaces(int count)
{
    Picture *picture;

    for (; count > 0; count--) {
        for (picture = pictures; picture < pictures + PICTURES; picture++) {
            bugzzz_TouchSurface(picture);
        }
    }
}

static void bugzzz_TouchSurface(Picture *picture)
{
    SurfaceDesc desc;
    unsigned short *pixels;
    int i;
    int x;
    int y;

    DRAW_LockSurface(picture->surface, &desc);
    pixels = desc.pixels;
    i = 0;
    for (y = 0; y < desc.height; y++) {
        for (x = 0; x < desc.width; x++) {
            pixels[i] = pixels[i];
            i++;
        }
    }
    WINDRAW_UnlockSurface(picture->surface);
}

static void bugzzz_End(void)
{
    int i;

    if (tickTimer != NULL) {
        EVENT_RemoveTimer(tickTimer);
    }
    if (secondTimer != NULL) {
        EVENT_RemoveTimer(secondTimer);
    }
    if (shotTimer != NULL) {
        EVENT_RemoveTimer(shotTimer);
    }
    if (treeMask != NULL) {
        UTILS_FreeBitmap(treeMask);
    }
    bugzzz_ReleaseSounds();
    for (i = 0; i < LENGTH(pictures); i++) {
        WINDRAW_DestroySurface(pictures[i].surface);
    }
    for (i = 0; i < LENGTH(sounds); i++) {
        SOUND_Destroy(sounds[i]);
        sounds[i] = NULL;
    }
    for (i = 0; i < PLAYERS; i++) {
        LABEL_Destroy(&scoreLabels[i].label);
        LABEL_Destroy(&ammoLabels[i].label);
        LABEL_Destroy(&lifeLabels[i].label);
        LABEL_Destroy(&foodLabels[i].label);
        LABEL_Destroy(&joinLabels[i].label);
        LABEL_Destroy(&readyLabels[i].label);
    }
    LABEL_Destroy(&levelLabels[0]);
    LABEL_Destroy(&levelLabels[1]);
    LABEL_Destroy(&clockLabels[0]);
    LABEL_Destroy(&clockLabels[1]);
    LABEL_Destroy(&startLabel);
    DRAW_DestroyFont(&statusFont);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&titleFont);
}

static void bugzzz_ButtonClick(int hotspot, int x, int y)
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

static void bugzzz_MouseDown(int hotspot, int x, int y)
{
    if (hotspot > 0 && hotspot < HOTSPOT_PLAYER + PLAYERS) {
        if (TOURNAMENT_IsActive()) {
            return;
        }
        if (!running) {
            if (leaves[hotspot - HOTSPOT_PLAYER].state == 1) {
                joined[hotspot - HOTSPOT_PLAYER] = !joined[hotspot - HOTSPOT_PLAYER];
                if (joined[hotspot - HOTSPOT_PLAYER]) {
                    bugzzz_SetLeaf(hotspot - HOTSPOT_PLAYER, &readyAnims[hotspot - HOTSPOT_PLAYER]);
                } else {
                    bugzzz_SetLeaf(hotspot - HOTSPOT_PLAYER, &joinAnims[hotspot - HOTSPOT_PLAYER]);
                }
                bugzzz_ShowMenu(0);
            }
        } else if (!joined[hotspot - HOTSPOT_PLAYER] && !playing[hotspot - HOTSPOT_PLAYER]) {
            if (leaves[hotspot - HOTSPOT_PLAYER].state == 1) {
                joined[hotspot - HOTSPOT_PLAYER] = 1;
                bugzzz_SetLeaf(hotspot - HOTSPOT_PLAYER, &readyAnims[hotspot - HOTSPOT_PLAYER]);
            }
        } else if (joined[hotspot - HOTSPOT_PLAYER] && !playing[hotspot - HOTSPOT_PLAYER]) {
            if (leaves[hotspot - HOTSPOT_PLAYER].state == 1) {
                bugzzz_Join(hotspot - HOTSPOT_PLAYER);
                bugzzz_SetLeaf(hotspot - HOTSPOT_PLAYER, &leafAnims[hotspot - HOTSPOT_PLAYER]);
            }
        }
    }
    if (hotspot == HOTSPOT_START && !running) {
        bugzzz_PressStart();
    }
}

static void bugzzz_Join(int index)
{
    if (!playing[index]) {
        playing[index] = 1;
        bugzzz_ResetScore(&bugs[index]);
        bugzzz_ResetPlayer(&bugs[index], index);
        bugzzz_ResetFood(&bugs[index]);
        bugzzz_CountPlayers();
    }
}

static void bugzzz_PressStart(void)
{
    if (startPending) {
        return;
    }
    bugzzz_CountPlayers();
    if (playerCount == 0) {
        return;
    }
    bugzzz_PlaySound(startClickSound, 0);
    SCENE_RemoveAnim(&startOff);
    SCENE_AddAnim(&startOn, -1, -1, 9);
    startPending = 1;
    startTime = EVENT_GetTime() + START_DELAY;
}

static void bugzzz_Timer(int position, int *counter)
{
    if (counter != NULL) {
        (*counter)++;
    }
}

static void bugzzz_KeyPress(int key)
{
    if (!loading.done) {
        return;
    }
    switch (key) {
    case '1':
        bugzzz_MouseDown(HOTSPOT_PLAYER, 0, 0);
        break;
    case '2':
        bugzzz_MouseDown(HOTSPOT_PLAYER + 1, 0, 0);
        break;
    case '3':
        bugzzz_MouseDown(HOTSPOT_PLAYER + 2, 0, 0);
        break;
    case '4':
        bugzzz_MouseDown(HOTSPOT_PLAYER + 3, 0, 0);
        break;
    }
}

static void bugzzz_AnimFinished(Anim *anim)
{
    if (anim == &birdIn) {
        SCENE_StopAnim(anim);
        SCENE_RemoveAnim(anim);
        SCENE_AddAnim(&birdPeck, -1, -1, 10);
        SCENE_StartAnim(&birdPeck);
    } else if (anim == &birdPecked || anim == &branchFall) {
        MSGDLG_Show(LANGUAGE_GetText("bugzzz:TIMEOUT"), LANGUAGE_GetText("bugzzz:TIMEOUTMSG"), MSGDLG_OK);
        bugzzz_StartLevel();
        bugzzz_StartClock();
        timedOut = 0;
    }
}
