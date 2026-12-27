#include "games/balloonhunt.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "activities/info.h"
#include "activities/puzzle3d.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/slider.h"
#include "menus/tournament.h"

#define WIDTH 640
#define HEIGHT 480
#define VIEW_TOP 30
#define TOP_OVERLAP 39
#define VIEW_BOTTOM 380
#define HORIZON ((VIEW_TOP + VIEW_BOTTOM) / 2)
#define CURSOR_SIZE 32
#define AUTOPILOT_BLINK 0.009424499f
#define CURSOR_TIME 1000
#define TEXT_SIZE 256
#define NAME_SIZE 64
#define PI 3.14159265f
#define RADIANS_PER_DEGREE ((float)(1.0f / 180.0f))
#define HALF_PI (PI / 2)
#define QUARTER_PI (PI / 4)
#define MS_PER_SECOND 1000
#define SECONDS_PER_MS 0.001f
#define SECONDS_PER_MINUTE 60
#define HUNDREDTHS_PER_SECOND 100

#define PANEL_HOTSPOT 10
#define BUTTON_START 99
#define BUTTON_HELP 102
#define BUTTON_EXIT 103
#define BUTTON_MODE 199
#define BUTTON_LEFT 201
#define BUTTON_RIGHT 202
#define SLIDER_TRACK 17
#define PANEL_Z 1
#define LABEL_Z 2
#define BUTTON_Z 3
#define MENU_Z 4
#define SLIDER_Z 5
#define FLIGHT_EXIT_X 582
#define CENTERED (ALIGN_CENTER | ALIGN_MIDDLE)
#define REDRAW_FRAMES 2
#define ENGINE_SOUND 1
#define ENGINE_VOLUME -85.0f

enum {
    SELECT_NORMAL,
    SELECT_PRACTICE,
    SELECT_SINGLE,
    MODE_COUNT
};
enum {
    MENU,
    PRACTICE,
    NORMAL,
    SINGLE
};
enum {
    FINISHED,
    OUT_OF_GAS,
    OUT_OF_TIME
};
enum {
    ANCHOR_START,
    ANCHOR_CENTER,
    ANCHOR_END
};

#define BALLOON_TYPES 24
#define PRACTICE_TYPES 4
#define INACTIVE PRACTICE_TYPES
#define MAX_BALLOONS 50
#define MAX_SPAWNS 50
#define SPAWN_INTERVAL 6000
#define SPAWN_HEIGHT 60.0f
#define HIT_RADIUS 28.0f
#define HIT_SCALE 0.8f
#define BALLOON_SIZE 64.0f
#define RISE_RATE 10.0f
#define GROWTH_RATE 5.0f
#define HIT_POINTS 11
#define QUICK_HIT_POINTS 17
#define BONUS_ALLOWANCE 3
#define MAX_TIME_BONUS 300
#define MS_PER_POINT 200
#define FULL_TANK 100.0f
#define REFILL 50.0f
#define GAS_RATE 2.0f
#define EMPTY_TANK 0.01f
#define DEFAULT_SECONDS 100
#define DIFFICULTY_STEPS 3
#define TIME_STEP 5000

#define WORLD_CENTER 6700.0f
#define WORLD_RADIUS 10000.0f
#define INITIAL_POSITION 1000.0f
#define MIN_ALTITUDE 90.0f
#define MAX_ALTITUDE 1200.0f
#define MIN_SPEED 50.0f
#define MAX_SPEED 600.0f
#define START_SPEED 300.0f
#define ACCELERATION 80.0f
#define CONTROL_STEPS 100
#define CONTROL_INDEX(amount) ((int)((Unrounded)(amount) * (CONTROL_STEPS - 1)))
#define BANK_RATE 1.5f
#define TILT_RATE 3.0f
#define TURN_STEP 0.01f
#define CLIMB_STEP 1.5f
#define START_ZOOM 120.0f
#define MIN_ZOOM 35.0f
#define MAX_ZOOM 250.0f
#define ZOOM_RATE 70.0f
#define CAMERA_DISTANCE 3.5f
#define CAMERA_HEIGHT 0.7f
#define SHORE_RANGE 600.0f
#define SHORE_VOLUME 0.55f
#define WIND_HEIGHT 150.0f
#define WIND_RANGE 550.0f
#define WIND_VOLUME 0.65f
#define SOUND_RANGE 400.0f
#define PITCH_CHANGE 0.083f
#define PITCH_SPEED_RANGE 1200.0f
#define NEAR_SOUND 0.5f
#define FAR_DISTANCE 100000000.0f
#define FAR_DISTANCE_SQUARED 3600000000.0f

#define MAP_BITS 10
#define MAP_SIZE (1 << MAP_BITS)
#define MIN_MAP_RADIUS 10.0f
#define MAX_MAP_RADIUS 255.0f
#define MAP_AREA (MAP_SIZE * MAP_SIZE)
#define MAP_SCALE 32.0f
#define TILE_SIZE 64
#define TILE_AREA (TILE_SIZE * TILE_SIZE)
#define TEXTURE_PASSES 3
#define DEFAULT_TILE 180
#define WORLD_SCALE 4.0f
#define SECTORS 8
#define SECTOR_SIZE 2000.0f
#define MAX_SECTOR_OBJECTS 1000
#define MAX_OBJECTS 3500
#define MAX_VISIBLE (MAX_OBJECTS + MAX_BALLOONS)
#define MAX_IMAGES 100
#define SPRITE_SIZE 128
#define OBJECT_SIZE 64.0f
#define FADE_LEVELS 16
#define FADE_START 1300.0f
#define DRAW_DISTANCE 2000.0f
#define SKY_HEIGHT 4250.0f
#define SKY_CENTER 32768.0f
#define MAX_DISTANCE 35000.0f
#define DISTANCE_STEP 5
#define MIP_DISTANCE 1000.0f
#define FIXED_BITS 16
#define FIXED_ONE (1 << FIXED_BITS)
#define FIXED_STEP ((float)(FIXED_ONE / (float)WIDTH))
#define COMPASS_BITS 6
#define COMPASS_SIZE (1 << COMPASS_BITS)
#define RADAR_SIZE 92
#define MAX_DIAMETER HEIGHT
#define NUMBER_SIZE 10
#define GYRO_FRAMES 7
#define LEVEL_GYRO (GYRO_FRAMES / 2)
#define BANK_FRAMES 17
#define LEVEL_BANK (BANK_FRAMES / 2)
#define PLANE_FRAMES 3
#define TILT_FRAMES 2
#define PLANE_FRAME_TIME 70
#define TILT_THRESHOLD 0.1f
#define DIAGONAL_THRESHOLD 0.3f
#define GAUGE_SWEEP 4.712389f
#define GAUGE_STEP(range) ((float)(GAUGE_SWEEP / (range)))
#define NEEDLE_WIDTH 3.0f
#define NEEDLE_LENGTH 18.0f
#define GAS_NEEDLE_WIDTH 2.5f
#define GAS_NEEDLE_LENGTH 16.0f
#define MARKER_X 321.0f
#define MARKER_Y 422.0f
#define SPEED_X 132.5f
#define ALTITUDE_X 508.5f
#define GAUGE_Y 421.0f
#define GAS_Y 425.0f
#define GAS_X 49.5f
#define MARKER_RADIUS 10.0f
#define GREEN_565 0x7e0
#define RED_SHIFT_565 11
#define RED_SHIFT_555 10
#define GREEN_SHIFT 5
#define EXPAND_5 3
#define EXPAND_6 2
#define MASK_5 31
#define MASK_6 63
#define DRAW_PLANE(dest, image) DRAW_BltRect(dest, image, 0, 0, 192, 95, 256, 235, 1)
#define SET_KEY(surface) WINDRAW_SetColorKey(surface, WINDRAW_GetPixel(surface, 0, 0))

typedef unsigned short Pixel;

typedef struct {
    int r, g, b;
} Color;

typedef struct {
    char name[NAME_SIZE];
    int width, height;
    Pixel *pixels;
} Image;

typedef struct {
    int horizontal, vertical;
    float x, y, z;
    float screenX, screenY, depth;
    float unused[2];
    float width, height;
    float screenWidth, screenHeight;
    Image *image;
    int fade;
} Billboard;

typedef struct {
    char name[NAME_SIZE];
    char iconName[NAME_SIZE];
    int unused;
    float rise;
    Image *image;
    Surface *icon;
} BalloonType;

typedef struct {
    Billboard sprite;
    int type, start;
    float x, y, z;
    int unused;
} Balloon;

static int balloonhunt_HandleEvent(Event *event);
static void balloonhunt_SliderChange(int id, int value);
static void balloonhunt_Begin(intptr_t data);
static void balloonhunt_TouchTextures(int passes);
static void balloonhunt_InitDither(void);
static void balloonhunt_LoadMap(char *mapName, char *objectName);
static Pixel *balloonhunt_ShrinkTile(Pixel *src, int width, int height);
static Image *balloonhunt_LoadImage(char *name);
static Billboard *balloonhunt_CreateSprite(Image *image, float x, float y, float z);
static void balloonhunt_SetImage(Billboard *sprite, Image *image);
static void balloonhunt_SetSize(Billboard *sprite, float width, float height);
static void balloonhunt_SetAnchor(Billboard *sprite, int vertical, int horizontal);
static void balloonhunt_SetPosition(Billboard *sprite, float x, float y, float z);
static Billboard *balloonhunt_AllocSprite(void);
static void balloonhunt_Start(int gameMode, int track);
static void balloonhunt_UpdateSound(void);
static Unrounded balloonhunt_DistanceSquared(const Vector2 *a, const Vector2 *b);
static Unrounded balloonhunt_DistanceToShore(const Vector2 *a, const Vector2 *b, const Vector2 *point);
static float balloonhunt_Clamp(float value);
static void balloonhunt_NextTrack(void);
static void balloonhunt_LoadTrack(char *track);
static void balloonhunt_LoadBalloons(void);
static void balloonhunt_ShowMenu(void);
static void balloonhunt_ShowMode(void);
static void balloonhunt_HideTrackSelector(void);
static void balloonhunt_HideMenu(void);
static void balloonhunt_End(void);
static void balloonhunt_FreeMap(void);
static void balloonhunt_FreeImage(Image *image);
static void balloonhunt_FreeSprite(Billboard *sprite);
static void balloonhunt_FreeBalloons(void);
static void balloonhunt_InitProjection(void);
static void balloonhunt_Tick(void);
static void balloonhunt_UpdateBalloons(void);
static void balloonhunt_PlaySound(char *name);
static int balloonhunt_SpawnBalloon(int type);
static void balloonhunt_FinishTrack(void);
static void balloonhunt_GameOver(int reason);
static void balloonhunt_Fly(void);
static void balloonhunt_UpdateCamera(void);
static void balloonhunt_DrawScene(void);
static void balloonhunt_DrawGround(void);
static void balloonhunt_DrawSky(void);
static void balloonhunt_DrawSprites(void);
static void balloonhunt_ProjectSprite(Billboard *sprite, int fade);
static void balloonhunt_SortSprites(void);
static void balloonhunt_QuickSort(Billboard **list, int first, int last);
static void balloonhunt_ProjectBalloons(void);
static void balloonhunt_DrawSprite(float x, float y, float width, float height, Pixel *src, int fade);
static void balloonhunt_UpdateGauges(void);
static void balloonhunt_Lock(void);
static void balloonhunt_Unlock(void);
static void balloonhunt_UpdateLabels(void);
static void balloonhunt_FrameDrawn(void);
static void balloonhunt_DrawOverlay(void);
static void balloonhunt_DrawInstruments(void);
static void balloonhunt_DrawMap(int x, int y, int size, float angle, float zoom, Pixel *texture);
static void balloonhunt_DrawCompass(int x, int y, int size, float angle, Pixel *texture);
static void balloonhunt_DrawPlane(void);
static void balloonhunt_InvalidateInstruments(void);
static void balloonhunt_UnpackColor(Color *color, Pixel pixel, SurfaceDesc *desc);
static Pixel balloonhunt_PackColor(Color *color, SurfaceDesc *desc);
static void balloonhunt_KeyPress(int key);
static void balloonhunt_Exit(void);
static void balloonhunt_DialogOpen(void);
static void balloonhunt_DialogClose(void);
static void balloonhunt_MouseDown(int hotspot, int x, int y);
static void balloonhunt_MouseUp(int hotspot, int x, int y);
static void balloonhunt_ButtonClick(int button, int x, int y);
static void balloonhunt_AnimFinished(Anim *anim);

static const int limits[HISCORE_LEVELS] = {2500, 5000, 10000, 20000};
static const Vector2 shore[15] = {{1312.0f, 288.0f}, {2256.0f, 3232.0f}, {80.0f, 3712.0f}, {2080.0f, 5312.0f},
    {2160.0f, 7328.0f}, {3200.0f, 8624.0f}, {2976.0f, 12304.0f}, {5808.0f, 13200.0f}, {6928.0f, 12608.0f},
    {11776.0f, 7184.0f}, {11824.0f, 5728.0f}, {9952.0f, 4080.0f}, {7808.0f, 48.0f}, {4736.0f, 1728.0f},
    {3600.0f, 528.0f}};
static const Vector2 forests[35] = {{2176.0f, 1472.0f}, {2176.0f, 1856.0f}, {2016.0f, 2144.0f}, {2304.0f, 2464.0f},
    {2784.0f, 1888.0f}, {3232.0f, 1792.0f}, {7040.0f, 1792.0f}, {6688.0f, 2368.0f}, {6368.0f, 2816.0f},
    {5824.0f, 3744.0f}, {5728.0f, 4288.0f}, {4960.0f, 3680.0f}, {4896.0f, 4160.0f}, {4832.0f, 4736.0f},
    {3584.0f, 5248.0f}, {3456.0f, 5856.0f}, {2528.0f, 6880.0f}, {5312.0f, 10656.0f}, {5408.0f, 11136.0f},
    {5920.0f, 10784.0f}, {6176.0f, 11424.0f}, {6656.0f, 10560.0f}, {7072.0f, 11104.0f}, {8800.0f, 10528.0f},
    {9440.0f, 9664.0f}, {10336.0f, 5984.0f}, {7424.0f, 7072.0f}, {9216.0f, 7648.0f}, {3904.0f, 10464.0f},
    {3264.0f, 10624.0f}, {3904.0f, 11488.0f}, {8448.0f, 2240.0f}, {2560.0f, 6880.0f}, {3520.0f, 5440.0f},
    {6720.0f, 8896.0f}};
static const Vector2 pastures[3] = {{7040.0f, 9504.0f}, {7040.0f, 9952.0f}, {6848.0f, 9664.0f}};
static int lastMove = -1;
static BalloonType types[BALLOON_TYPES] = {{"01", "small 01", 10, RISE_RATE}, {"02", "small 02", 10, RISE_RATE},
    {"03", "small 03", 10, RISE_RATE}, {"04", "small 04", 10, RISE_RATE}, {"05", "small 05", 10, RISE_RATE},
    {"06", "small 06", 10, RISE_RATE}, {"07", "small 07", 10, RISE_RATE}, {"08", "small 08", 10, RISE_RATE},
    {"09", "small 09", 10, RISE_RATE}, {"10", "small 10", 10, RISE_RATE}, {"11", "small 11", 10, RISE_RATE},
    {"12", "small 12", 10, RISE_RATE}, {"13", "small 13", 10, RISE_RATE}, {"14", "small 14", 10, RISE_RATE},
    {"15", "small 15", 10, RISE_RATE}, {"16", "small 16", 10, RISE_RATE}, {"17", "small 17", 10, RISE_RATE},
    {"18", "small 18", 10, RISE_RATE}, {"19", "small 19", 10, RISE_RATE}, {"20", "small 20", 10, RISE_RATE},
    {"21", "small 21", 10, RISE_RATE}, {"22", "small 22", 10, RISE_RATE}, {"23", "small 23", 10, RISE_RATE},
    {"24", "small 24", 10, RISE_RATE}};
static float altitude = 330.0f;
static float planeX = 100.0f;
static float planeZ = 100.0f;
static float mapZoom = MIN_MAP_RADIUS;
static float speed = MAX_SPEED;
static float fieldOfView = HALF_PI;
static Anim solan = {"solan", 1, 1, 1, 0, 0, 0, 48};
static Anim seashore = {"seashore", 1, 0, 0, 1};
static Anim wind = {"wind1", 1, 0, 0, 1};
static Anim forest = {"forest1", 1, 0, 0, 1};
static Anim offLimits = {"off limits1", 1, 0, 0, 1};
static Anim sheep = {"sheep", 1, 0, 0, 1};
static Anim effect = {" ", 1};
static Rect modeRect = {232, 342, 407, 361};
static Rect selectionRect = {397, 377, 423, 394};
static Rect trackTitleRect = {209, 377, 253, 395};
static Anim startButton = {"start button", 0, 1, 1, 0, PANEL_HOTSPOT, 202, 331};
static Anim trackSelector = {"bane velger", 0, 1, 1, 0, PANEL_HOTSPOT, 253, 374};
static Anim bottom = {"interface bottom", 0, 1, 1, 0, PANEL_HOTSPOT, 0, 336};
static Anim top = {"interface top", 0, 1, 1, 0, 0, 0, -1};
static Rect scoreRect = {279, 11, 362, 26};
static Rect timeRect = {162, 11, 228, 23};
static Rect trackRect = {411, 11, 477, 23};
static Rect gasRect = {21, 457, 77, 470};
static Rect speedRect = {104, 457, 160, 470};
static Rect compassRect = {186, 457, 242, 470};
static Rect gyroRect = {398, 458, 454, 471};
static Rect altitudeRect = {480, 457, 536, 470};
static Rect nextRect = {562, 457, 618, 470};
static int mapDiameter = -1;
static int compassDiameter = -1;
static int initMarker = 1;
static int moveTime;
static int mapWidths[MAX_DIAMETER];
static float frameTime;
static Ini *tracks;
static Vector2 altitudeNeedle[3];
static Billboard *objects[MAX_OBJECTS];
static int autopilot;
static int bonusTime;
static Anim scoreLabel;
static int compassLeft[MAX_DIAMETER];
static Vector2 pointer[4];
static int sectorCounts[SECTORS][SECTORS];
static unsigned short white;
static int lastFrame;
static float forwardX;
static float rightX;
static float forwardZ;
static float rightZ;
static int visibleCount;
static float balloonSize;
static float edgeScale;
static int mouseY;
static Vector2 gasNeedle[3];
static float turnRight;
static int mouseX;
static float gas;
static int finishTime;
static Surface *downLeft[TILT_FRAMES];
static Anim snapshot;
static int mapLeft[MAX_DIAMETER];
static Billboard *visible[MAX_VISIBLE];
static Anim gyroLabel;
static float focalLength;
static Billboard targets[BALLOON_TYPES];
static Anim trackLabel;
static Surface *gyro[GYRO_FRAMES][GYRO_FRAMES];
static int timeLimit;
static Pixel **tiles8;
static float turnLeft;
static unsigned short *tileMap;
static Pixel **tiles32;
static Pixel **tiles16;
static Anim selectionLabel;
static float lastAltitude;
static Pixel **tiles64;
static Surface *upLeft[TILT_FRAMES];
static int trackNumber;
static unsigned char dither[FADE_LEVELS][SPRITE_SIZE * SPRITE_SIZE];
static float lastGas;
static Vector2 speedNeedle[3];
static int selection;
static int compassRight[MAX_DIAMETER];
static Anim nextLabel;
static int pausedSounds;
static int spawnInterval;
static float turnRate[CONTROL_STEPS];
static int lastHit;
static int rowPadding;
static int pressed;
static Surface *upRight[TILT_FRAMES];
static Anim trackTitle;
static float cameraX;
static float cameraY;
static Surface *helpPressed;
static float cameraZ;
static Surface *icons[BALLOON_TYPES];
static int nextTarget;
static int compassWidths[MAX_DIAMETER];
static float lastHeading;
static Anim speedLabel;
static int mapOffsetX;
static int mapOffsetZ;
static Surface *cursor;
static Surface *up[TILT_FRAMES];
static Anim altitudeLabel;
static Surface *downRight[TILT_FRAMES];
static int objectCount;
static int oldBlocking;
static int targetCount;
static int tileCount;
static Surface *autopilotSign;
static Anim gasLabel;
static float fadeStart;
static float lastSpeed;
static Font font;
static int bytePitch;
static int redrawNext;
static float tilt;
static int nextSpawn;
static int pitch;
static float bank;
static unsigned short red;
static float descend;
static Surface *stayDown[PLANE_FRAMES];
static int spawnCount;
static Pixel *sky;
static int selectedTrack;
static Anim compassLabel;
static Pixel *pixels;
static int mapRight[MAX_DIAMETER];
static Surface *backBuffer;
static int score;
static int imageCount;
static Anim timeLabel;
static Vector2 marker[4];
static Sound *engine;
static Billboard *spawnPoints[MAX_SPAWNS];
static char *modes[MODE_COUNT];
static int hideCursor;
static Image *images[MAX_IMAGES];
static int redrawPointer;
static int redrawGas;
static int trackStart;
static int mode;
static Pixel *map;
static Balloon balloons[MAX_BALLOONS];
static Pixel *numbers;
static Anim modeLabel;
static int lastScore;
static float climb;
static Surface *down[TILT_FRAMES];
static Surface *stayUp[PLANE_FRAMES];
static int showCursor;
static int redrawAltitude;
static float farPlane;
static Surface *exitPressed;
static Surface *plane[BANK_FRAMES][PLANE_FRAMES];
static Pixel *compass;
static float climbRate[CONTROL_STEPS];
static int redrawSpeed;
static Billboard *sectors[SECTORS][SECTORS][MAX_SECTOR_OBJECTS];
static float heading;

Scene BALLOONHUNT_scene = {SCENE_SUBGAME, "balloonhunt", "outtent", "balloonhunt:SCENENAME", NULL,
    {0, 0, WIDTH, HEIGHT}, balloonhunt_HandleEvent, SCENE_HIDES_CURSOR | SCENE_SHOWS_LOADING};

static int balloonhunt_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_SLIDER_CHANGE:
        balloonhunt_SliderChange(event->position, event->hotspot);
        break;
    case EVENT_DIALOG_OPEN:
        balloonhunt_DialogOpen();
        break;
    case EVENT_DIALOG_CLOSE:
        balloonhunt_DialogClose();
        break;
    case EVENT_BEGIN_SCENE:
        balloonhunt_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        balloonhunt_End();
        break;
    case EVENT_TICK:
        balloonhunt_Tick();
        break;
    case EVENT_FRAME_DRAWN:
        balloonhunt_FrameDrawn();
        break;
    case EVENT_MOUSE_DOWN:
        balloonhunt_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        balloonhunt_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        balloonhunt_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        balloonhunt_KeyPress(event->position);
        if (event->position == VK_ESCAPE)
            return 1;
        break;
    case EVENT_ANIM_FINISHED:
        balloonhunt_AnimFinished((Anim *)event->data);
        break;
    }
    return 0;
}

static void balloonhunt_SliderChange(int id, int value)
{
    char text[TEXT_SIZE];

    if (id == SLIDER_TRACK) {
        sprintf(text, "%d", value + 1);
        selectedTrack = value;
        LABEL_Print(&selectionLabel, &font, text, CENTERED);
    }
}

static void balloonhunt_Begin(intptr_t data)
{
    Rect rect = {0, 0, WIDTH, HEIGHT};
    char name[NAME_SIZE], file[MAX_PATH];
    int x, y, i, j, level;
    Surface *surface;
    SurfaceDesc desc;

    selection = SELECT_NORMAL;
    selectedTrack = 0;
    modes[SELECT_NORMAL] = LANGUAGE_GetText("balloonhunt:NORMAL");
    modes[SELECT_PRACTICE] = LANGUAGE_GetText("balloonhunt:PRACTICE");
    modes[SELECT_SINGLE] = LANGUAGE_GetText("balloonhunt:SINGLE");
    pressed = 0;
    tracks = INI_Load(SCENE_GetPath("tracks.ini"));
    DRAW_SetMode(WIDTH, HEIGHT);
    SCENE_Draw();
    GAME_ShowLoading();
    DRAW_SetClipRect(&rect);
    BITFONT_Load(&font, "Amerigo BT_10_");
    autopilotSign = SCENE_LoadSurface("autopilot");
    SET_KEY(autopilotSign);
    cursor = SCENE_LoadSurface("cursor");
    SET_KEY(cursor);
    mode = MENU;
    surface = SCENE_LoadSurface("numbers");
    DRAW_LockSurface(surface, &desc);
    numbers = malloc(desc.width * desc.height * sizeof(Pixel));
    pixels = desc.pixels;
    pitch = desc.pitch / 2;
    for (y = 0; y < desc.height; y++)
        for (x = 0; x < desc.width; x++)
            numbers[y * desc.width + x] = pixels[y * pitch + x];
    WINDRAW_UnlockSurface(surface);
    WINDRAW_DestroySurface(surface);
    red = WINDRAW_GetCompatibleColor(WINDRAW_GetBackBuffer(), RGB(255, 0, 0));
    white = WINDRAW_GetCompatibleColor(WINDRAW_GetBackBuffer(), RGB(255, 255, 255));
    balloonhunt_InitDither();
    surface = SCENE_LoadSurface("skynew");
    DRAW_LockSurface(surface, &desc);
    sky = malloc(desc.width * desc.height * 2 * sizeof(Pixel));
    pixels = desc.pixels;
    pitch = desc.pitch / 2;
    for (y = 0; y < desc.height; y++)
        for (x = 0; x < desc.width; x++) {
            sky[(y * desc.width + x) * 2] = pixels[y * pitch + x];
            sky[(y * desc.width + x) * 2 + 1] = pixels[y * pitch + x];
        }
    WINDRAW_UnlockSurface(surface);
    WINDRAW_DestroySurface(surface);
    balloonhunt_InitProjection();
    balloonhunt_LoadMap("yo", "yo");
    memset(plane, 0, sizeof(plane));
    for (i = 1; i < LEVEL_BANK; i++) {
        sprintf(name, "turnlft%d", LEVEL_BANK - i);
        plane[i][0] = SCENE_LoadSurface(name);
    }
    plane[0][0] = SCENE_LoadSurface("staylft1");
    plane[0][1] = SCENE_LoadSurface("staylft2");
    plane[0][2] = SCENE_LoadSurface("staylft3");
    plane[LEVEL_BANK][0] = SCENE_LoadSurface("frwrd1");
    plane[LEVEL_BANK][1] = SCENE_LoadSurface("frwrd2");
    plane[LEVEL_BANK][2] = SCENE_LoadSurface("frwrd3");
    for (i = LEVEL_BANK + 1; i < BANK_FRAMES - 1; i++) {
        sprintf(name, "turnrht%d", i - LEVEL_BANK);
        plane[i][0] = SCENE_LoadSurface(name);
    }
    plane[BANK_FRAMES - 1][0] = SCENE_LoadSurface("stayrht1");
    plane[BANK_FRAMES - 1][1] = SCENE_LoadSurface("stayrht2");
    plane[BANK_FRAMES - 1][2] = SCENE_LoadSurface("stayrht3");
    for (i = 0; i < BANK_FRAMES; i++)
        for (j = 0; j < PLANE_FRAMES; j++)
            if (plane[i][j])
                SET_KEY(plane[i][j]);

    up[0] = SCENE_LoadSurface("up1");
    up[1] = SCENE_LoadSurface("up2");
    stayUp[0] = SCENE_LoadSurface("stayup1");
    stayUp[1] = SCENE_LoadSurface("stayup2");
    stayUp[2] = SCENE_LoadSurface("stayup3");
    down[0] = SCENE_LoadSurface("down1");
    down[1] = SCENE_LoadSurface("down2");
    stayDown[1] = SCENE_LoadSurface("staydown1");
    stayDown[0] = SCENE_LoadSurface("staydown2");
    stayDown[2] = SCENE_LoadSurface("staydown3");
    SET_KEY(stayUp[0]);
    SET_KEY(stayUp[1]);
    SET_KEY(stayUp[2]);
    SET_KEY(stayDown[0]);
    SET_KEY(stayDown[1]);
    SET_KEY(stayDown[2]);
    upRight[0] = SCENE_LoadSurface("uprht1");
    upRight[1] = SCENE_LoadSurface("uprht2");
    downRight[0] = SCENE_LoadSurface("downrht1");
    downRight[1] = SCENE_LoadSurface("downrht2");
    upLeft[0] = SCENE_LoadSurface("uplft1");
    upLeft[1] = SCENE_LoadSurface("uplft2");
    downLeft[0] = SCENE_LoadSurface("downlft1");
    downLeft[1] = SCENE_LoadSurface("downlft2");
    for (i = 0; i < TILT_FRAMES; i++) {
        SET_KEY(down[i]);
        SET_KEY(up[i]);
        SET_KEY(upRight[i]);
        SET_KEY(upLeft[i]);
        SET_KEY(downRight[i]);
        SET_KEY(downLeft[i]);
    }
    surface = SCENE_LoadSurface("map3");
    map = malloc(MAP_AREA * sizeof(Pixel));
    DRAW_LockSurface(surface, &desc);
    pixels = desc.pixels;
    pitch = desc.pitch / 2;
    for (y = 0; y < desc.height; y++)
        for (x = 0; x < desc.width; x++)
            map[y * desc.width + x] = pixels[y * pitch + x];
    WINDRAW_UnlockSurface(surface);
    WINDRAW_DestroySurface(surface);
    surface = SCENE_LoadSurface("compskive");
    compass = malloc(COMPASS_SIZE * COMPASS_SIZE * sizeof(Pixel));
    DRAW_LockSurface(surface, &desc);
    pixels = desc.pixels;
    pitch = desc.pitch / 2;
    for (y = 0; y < desc.height; y++)
        for (x = 0; x < desc.width; x++)
            compass[y * desc.width + x] = pixels[y * pitch + x];
    WINDRAW_UnlockSurface(surface);
    WINDRAW_DestroySurface(surface);
    for (i = 0; i < GYRO_FRAMES; i++)
        for (j = 0; j < GYRO_FRAMES; j++) {
            sprintf(file, "%02d%02d", i, j);
            gyro[i][j] = SCENE_LoadSurface(file);
            SET_KEY(gyro[i][j]);
        }
    balloonhunt_LoadBalloons();
    engine = SCENE_LoadSound("mix2");
    BUTTON_Init();
    BUTTON_SetZ(BUTTON_Z);
    helpPressed = SCENE_LoadSurface("help-inn");
    SET_KEY(helpPressed);
    exitPressed = SCENE_LoadSurface("exit-inn");
    SET_KEY(exitPressed);
    balloonhunt_TouchTextures(TEXTURE_PASSES);
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        TOURNAMENT_GetPlayer(NULL, &level);
        balloonhunt_Start(NORMAL, level);
    } else
        balloonhunt_ShowMenu();
}

static void balloonhunt_TouchTextures(int passes)
{
    int i, j, k;

    for (i = 0; i < passes; i++) {
        for (j = 0; j < MAP_AREA; j++)
            tileMap[j] += 0;
        for (k = 0; k < tileCount; k++) {
            for (j = 0; j < TILE_AREA; j++)
                tiles64[k][j] += 0;
            for (j = 0; j < TILE_AREA / 4; j++)
                tiles32[k][j] += 0;
            for (j = 0; j < TILE_AREA / 16; j++)
                tiles16[k][j] += 0;
            for (j = 0; j < TILE_AREA / 64; j++)
                tiles8[k][j] += 0;
        }
        for (j = 0; j < MAP_AREA * 2; j++)
            sky[j] += 0;
    }
}

static void balloonhunt_InitDither(void)
{
    int i, x, y;

    for (i = 0; i < FADE_LEVELS; i++) {
        int offset = 0;
        for (y = 0; y < SPRITE_SIZE; y++)
            for (x = 0; x < SPRITE_SIZE; x++) {
                if (EVENT_Random(FADE_LEVELS) < i + 1)
                    dither[i][offset] = 0;
                else
                    dither[i][offset] = 1;
                offset++;
            }
    }
}

static void balloonhunt_LoadMap(char *mapName, char *objectName)
{
    Surface *surface;
    SurfaceDesc desc;
    int columns, rows, count, x, y, i, j, stride, width, height, index;
    Pixel *source;
    char path[MAX_PATH], line[TEXT_SIZE], name[MAX_PATH];
    File *file;
    float px, py, pz;
    Image *spawnImage = NULL;

    surface = SCENE_LoadSurface("fulltile");
    DRAW_LockSurface(surface, &desc);
    source = desc.pixels;
    stride = desc.pitch / 2;
    columns = desc.width / TILE_SIZE;
    rows = desc.height / TILE_SIZE;
    count = columns * rows;
    tileCount = count;
    tileMap = malloc(MAP_AREA * sizeof(*tileMap));
    tiles64 = malloc(count * sizeof(*tiles64));
    tiles32 = malloc(count * sizeof(*tiles32));
    tiles16 = malloc(count * sizeof(*tiles16));
    tiles8 = malloc(count * sizeof(*tiles8));
    for (y = 0; y < rows; y++)
        for (x = 0; x < columns; x++) {
            Pixel *tile = malloc(TILE_AREA * sizeof(Pixel));
            Pixel *dest = tile;
            int tileIndex;
            for (j = 0; j < TILE_SIZE; j++) {
                Pixel *src = source + (y * TILE_SIZE + j) * stride + x * TILE_SIZE;
                for (i = 0; i < TILE_SIZE; i++)
                    *dest++ = *src++;
            }
            tileIndex = y * columns + x;
            tiles64[tileIndex] = tile;
            tiles32[tileIndex] = tile = balloonhunt_ShrinkTile(tile, TILE_SIZE, TILE_SIZE);
            tiles16[tileIndex] = tile = balloonhunt_ShrinkTile(tile, TILE_SIZE / 2, TILE_SIZE / 2);
            tiles8[tileIndex] = tile = balloonhunt_ShrinkTile(tile, TILE_SIZE / 4, TILE_SIZE / 4);
        }
    WINDRAW_UnlockSurface(surface);
    WINDRAW_DestroySurface(surface);
    strcpy(path, PATH_Format("%s/balloonhunt/maps/%s.map", PATH_resources, mapName));
    file = GAME_OpenFile(path);
    for (i = 0; i < MAP_AREA; i++)
        tileMap[i] = DEFAULT_TILE;
    FILE_Read(&width, sizeof(width), 1, file);
    FILE_Read(&height, sizeof(height), 1, file);
    mapOffsetX = 0;
    mapOffsetZ = 0;
    for (y = 0; y < height; y++)
        for (x = 0; x < width; x++) {
            FILE_Read(&index, sizeof(index), 1, file);
            index--;
            if (index < 0)
                index = DEFAULT_TILE;
            if (index >= count)
                index = count - 1;
            tileMap[y * MAP_SIZE + x] = (unsigned short)index;
        }
    FILE_Close(file);
    strcpy(path, PATH_Format("%s/balloonhunt/maps/%s.txt", PATH_resources, objectName));
    file = GAME_OpenFile(path);
    memset(sectorCounts, 0, sizeof(sectorCounts));
    objectCount = 0;
    imageCount = 0;
    while (1) {
        Image *image = NULL;
        Billboard *sprite;
        int sx, sz;

        FILE_ReadLine(line, sizeof(line) - 1, file);
        if (FILE_AtEnd(file))
            goto done;
        sscanf(line, "%s %f %f %f", name, &px, &py, &pz);
        *strstr(name + 1, "\"") = 0;
        for (i = 0; i < imageCount; i++)
            if (!strcmp(name + 1, images[i]->name)) {
                image = images[i];
                break;
            }
        if (!image) {
            image = balloonhunt_LoadImage(name + 1);
            images[imageCount++] = image;
            if (!_strcmpi(name + 1, "sprite4"))
                spawnImage = image;
        }
        sprite = balloonhunt_CreateSprite(image, px * WORLD_SCALE, py * WORLD_SCALE, pz * WORLD_SCALE);
        objects[objectCount] = sprite;
        sz = (int)(sprite->z * INVERSE(SECTOR_SIZE));
        sx = (int)(sprite->x * INVERSE(SECTOR_SIZE));
        sz = CLAMP(sz, 0, SECTORS - 1);
        sx = CLAMP(sx, 0, SECTORS - 1);
        sectors[sz][sx][sectorCounts[sz][sx]++] = sprite;
        objectCount++;
    }
done:
    spawnCount = 0;
    if (spawnImage) {
        for (i = 0; i < objectCount; i++)
            if (objects[i]->image == spawnImage)
                spawnPoints[spawnCount++] = objects[i];
    }
    FILE_Close(file);
}

static Pixel *balloonhunt_ShrinkTile(Pixel *src, int width, int height)
{
    SurfaceDesc desc;
    Color color, sum;
    int x, y, i;
    Pixel *dest = malloc((width / 2) * (height / 2) * sizeof(Pixel));

    DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
    i = 0;
    for (y = 0; y < height; y += 2)
        for (x = 0; x < width; x += 2) {
            int at = y * width + x;
            memset(&sum, 0, sizeof(sum));
            balloonhunt_UnpackColor(&sum, src[at], &desc);
            balloonhunt_UnpackColor(&color, src[at + 1], &desc);
            sum.r += color.r;
            sum.g += color.g;
            sum.b += color.b;
            balloonhunt_UnpackColor(&color, src[at + width], &desc);
            sum.r += color.r;
            sum.g += color.g;
            sum.b += color.b;
            balloonhunt_UnpackColor(&color, src[at + width + 1], &desc);
            sum.r += color.r;
            sum.g += color.g;
            sum.b += color.b;
            sum.r /= 4;
            sum.g /= 4;
            sum.b /= 4;
            dest[i++] = balloonhunt_PackColor(&sum, &desc);
        }
    return dest;
}

static Image *balloonhunt_LoadImage(char *name)
{
    Surface *surface = SCENE_LoadSurface(name);
    SurfaceDesc desc;
    Image *image;
    Pixel *src;
    int y;

    if (!surface)
        return NULL;
    image = malloc(sizeof(*image));
    strcpy(image->name, name);
    DRAW_LockSurface(surface, &desc);
    image->pixels = malloc(desc.width * desc.height * sizeof(Pixel));
    image->width = desc.width;
    image->height = desc.height;
    src = desc.pixels;
    for (y = 0; y < image->height; y++)
        memcpy(image->pixels + y * image->width, src + y * desc.pitch / 2, image->width * sizeof(Pixel));
    WINDRAW_DestroySurface(surface);
    return image;
}

static Billboard *balloonhunt_CreateSprite(Image *image, float x, float y, float z)
{
    Billboard *sprite = balloonhunt_AllocSprite();

    balloonhunt_SetImage(sprite, image);
    balloonhunt_SetAnchor(sprite, ANCHOR_END, ANCHOR_CENTER);
    balloonhunt_SetSize(sprite, OBJECT_SIZE, OBJECT_SIZE);
    balloonhunt_SetPosition(sprite, x, y, z);
    return sprite;
}

static void balloonhunt_SetImage(Billboard *sprite, Image *image)
{
    sprite->image = image;
}

static void balloonhunt_SetSize(Billboard *sprite, float width, float height)
{
    sprite->width = width;
    sprite->height = height;
}

static void balloonhunt_SetAnchor(Billboard *sprite, int vertical, int horizontal)
{
    sprite->horizontal = horizontal;
    sprite->vertical = vertical;
}

static void balloonhunt_SetPosition(Billboard *sprite, float x, float y, float z)
{
    sprite->x = x;
    sprite->y = y;
    sprite->z = z;
}

static Billboard *balloonhunt_AllocSprite(void)
{
    Billboard *sprite = malloc(sizeof(*sprite));

    memset(sprite, 0, sizeof(*sprite));
    return sprite;
}

static void balloonhunt_Start(int gameMode, int track)
{
    int i;

    if (mode)
        return;
    SCENE_SetBackdrop(NULL);
    SCENE_PlayAnim(&wind);
    PLAYER_SetVolume(wind.player, 0.0f, 0);
    SCENE_PlayAnim(&seashore);
    PLAYER_SetVolume(seashore.player, 0.0f, 0);
    SCENE_PlayAnim(&offLimits);
    PLAYER_SetVolume(offLimits.player, 0.0f, 0);
    SCENE_PlayAnim(&forest);
    PLAYER_SetVolume(forest.player, 0.0f, 0);
    SCENE_PlayAnim(&sheep);
    PLAYER_SetVolume(sheep.player, 0.0f, 0);
    balloonhunt_UpdateSound();
    SCENE_PlaySound(engine, 1);
    SOUND_SetVolume(engine, (int)(MUSIC_GetSoundVolume() * ENGINE_VOLUME));
    for (i = 0; i < MAX_BALLOONS; i++)
        balloons[i].type = INACTIVE;
    nextSpawn = EVENT_GetTime();
    spawnInterval = SPAWN_INTERVAL;
    frameTime = 0;
    bank = 0;
    turnLeft = 0;
    turnRight = 0;
    tilt = 0;
    climb = 0;
    descend = 0;
    lastGas = -1;
    gas = FULL_TANK;
    planeX = INITIAL_POSITION;
    altitude = MIN_ALTITUDE;
    planeZ = INITIAL_POSITION;
    heading = 0;
    lastHeading = -1;
    speed = START_SPEED;
    lastSpeed = -1;
    lastAltitude = -1;
    lastFrame = EVENT_GetTime();
    lastMove = -1;
    mapZoom = START_ZOOM;
    redrawPointer = REDRAW_FRAMES;
    redrawSpeed = REDRAW_FRAMES;
    redrawAltitude = REDRAW_FRAMES;
    redrawNext = REDRAW_FRAMES;
    SCENE_AddAnim(&bottom, -1, -1, PANEL_Z);
    SCENE_AddAnim(&top, -1, -1, PANEL_Z);
    LABEL_CreateInRect(&scoreLabel, &scoreRect, LABEL_Z);
    LABEL_CreateInRect(&timeLabel, &timeRect, LABEL_Z);
    LABEL_CreateInRect(&trackLabel, &trackRect, LABEL_Z);
    LABEL_CreateInRect(&gasLabel, &gasRect, LABEL_Z);
    LABEL_CreateInRect(&speedLabel, &speedRect, LABEL_Z);
    LABEL_CreateInRect(&compassLabel, &compassRect, LABEL_Z);
    LABEL_CreateInRect(&gyroLabel, &gyroRect, LABEL_Z);
    LABEL_CreateInRect(&altitudeLabel, &altitudeRect, LABEL_Z);
    LABEL_CreateInRect(&nextLabel, &nextRect, LABEL_Z);
    LABEL_Print(&gasLabel, &font, LANGUAGE_GetText("balloonhunt:GAS"), CENTERED);
    LABEL_Print(&speedLabel, &font, LANGUAGE_GetText("balloonhunt:SPEED"), CENTERED);
    LABEL_Print(&compassLabel, &font, LANGUAGE_GetText("balloonhunt:COMP"), CENTERED);
    LABEL_Print(&gyroLabel, &font, LANGUAGE_GetText("balloonhunt:GYRO"), CENTERED);
    LABEL_Print(&altitudeLabel, &font, LANGUAGE_GetText("balloonhunt:ALT"), CENTERED);
    LABEL_Print(&nextLabel, &font, LANGUAGE_GetText("balloonhunt:NEXT"), CENTERED);
    autopilot = 0;
    mode = gameMode;
    lastScore = -1;
    score = 0;
    trackNumber = track;
    balloonhunt_NextTrack();
    GAME_SetInProgress(1);
    MOUSE_SetMode(CURSOR_MODE_HIDDEN);
    oldBlocking = MOUSE_SetBlocking(0);
    EVENT_GetMousePosition(&mouseX, &mouseY);
    showCursor = 0;
    balloonhunt_HideMenu();
    BUTTON_Create(BUTTON_HELP, 0, 0, "help-ut", "help-inn", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, FLIGHT_EXIT_X, 0, "exit-ut", "exit-inn", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
}

static void balloonhunt_UpdateSound(void)
{
    Vector2 position;
    float distance, nearest, height;
    int i;

    position.x = planeX;
    position.y = planeZ;
    nearest = FAR_DISTANCE;
    for (i = 0; i < LENGTH(shore); i++) {
        distance = balloonhunt_DistanceToShore(&shore[i], &shore[(i + 1) % LENGTH(shore)], &position);
        if (distance < nearest)
            nearest = distance;
        if (nearest < NEAR_SOUND)
            break;
    }
    nearest = balloonhunt_Clamp(1.0f - nearest * INVERSE(SHORE_RANGE));
    height = balloonhunt_Clamp(1.0f - altitude * INVERSE(SHORE_RANGE));
    PLAYER_SetVolume(seashore.player, MUSIC_GetSoundVolume() * height * nearest * SHORE_VOLUME, 0);
    nearest = balloonhunt_Clamp((altitude - WIND_HEIGHT) * INVERSE(WIND_RANGE));
    PLAYER_SetVolume(wind.player, MUSIC_GetSoundVolume() * nearest * WIND_VOLUME, 0);
    nearest = FAR_DISTANCE_SQUARED;
    for (i = 0; i < LENGTH(forests); i++) {
        distance = balloonhunt_DistanceSquared(&position, &forests[i]);
        if (distance < nearest)
            nearest = distance;
        if (distance < NEAR_SOUND)
            break;
    }
    if (nearest > 0.0f)
        nearest = (float)sqrt(nearest);
    nearest = balloonhunt_Clamp(1.0f - nearest * INVERSE(SOUND_RANGE));
    height = balloonhunt_Clamp(1.0f - altitude * INVERSE(SOUND_RANGE));
    PLAYER_SetVolume(forest.player, MUSIC_GetSoundVolume() * height * nearest, 0);
    nearest = FAR_DISTANCE_SQUARED;
    for (i = 0; i < LENGTH(pastures); i++) {
        distance = balloonhunt_DistanceSquared(&position, &pastures[i]);
        if (distance < nearest)
            nearest = distance;
        if (distance < NEAR_SOUND)
            break;
    }
    if (nearest > 0.0f)
        nearest = (float)sqrt(nearest);
    nearest = balloonhunt_Clamp(1.0f - nearest * INVERSE(SOUND_RANGE));
    PLAYER_SetVolume(sheep.player, MUSIC_GetSoundVolume() * height * nearest, 0);
    SOUND_SetPitch(engine,
        (1.0f + (float)fabs(bank) * PITCH_CHANGE) * (1.0f - tilt * PITCH_CHANGE)
            * (1.0f + (speed - START_SPEED) * INVERSE(PITCH_SPEED_RANGE)));
    if (autopilot)
        PLAYER_SetVolume(offLimits.player, MUSIC_GetSoundVolume(), 0);
    else
        PLAYER_SetVolume(offLimits.player, 0, 0);
}

static Unrounded balloonhunt_DistanceSquared(const Vector2 *a, const Vector2 *b)
{
    Unrounded x = a->x - b->x;
    Unrounded y = a->y - b->y;

    return x * x + y * y;
}

static Unrounded balloonhunt_DistanceToShore(const Vector2 *a, const Vector2 *b, const Vector2 *point)
{
    Vector2 offset, line;
    Unrounded distance, t;
    float scale;

    offset.x = point->x - a->x;
    offset.y = point->y - a->y;
    distance = offset.x * offset.x + offset.y * offset.y;
    if (distance > 0.0f) {
        distance = (Unrounded)sqrt(distance);
        line.x = b->x - a->x;
        line.y = b->y - a->y;
        scale = 1.0f / (Unrounded)sqrt(line.x * line.x + line.y * line.y);
        line.x *= scale;
        line.y *= scale;
        {
            Vector2 p;

            p.x = offset.x * scale;
            p.y = offset.y * scale;
            t = p.x * line.x + p.y * line.y;
        }
        if (t > 0.0f && t < 1.0f) {
            float normal = -line.x;

            distance = (Unrounded)fabs(line.y * offset.x + normal * offset.y);
        }
    } else
        return 0.0f;
    return distance;
}

static float balloonhunt_Clamp(float value)
{
    if (value < 0.0f)
        return 0.0f;
    if (value > 1.0f)
        return 1.0f;
    return value;
}

static void balloonhunt_NextTrack(void)
{
    char text[TEXT_SIZE];
    Unrounded angle;

    INI_GetSectionName(tracks, trackNumber % INI_GetSectionCount(tracks), text);
    trackNumber++;
    INI_SetSection(tracks, text);
    INI_CopyString(tracks, tracks->section, "track", text, "track1");
    balloonSize = INI_GetFloat(tracks, tracks->section, "size", BALLOON_SIZE);
    planeX = INI_GetFloat(tracks, tracks->section, "startx", WORLD_CENTER);
    altitude = INI_GetFloat(tracks, tracks->section, "starty", MIN_ALTITUDE);
    planeZ = INI_GetFloat(tracks, tracks->section, "startz", WORLD_CENTER);
    angle = (Unrounded)INI_GetFloat(tracks, tracks->section, "startangle", 0) * PI;
    heading = angle * RADIANS_PER_DEGREE;
    speed = START_SPEED;
    timeLimit = INI_GetInt(tracks, tracks->section, "time", DEFAULT_SECONDS) * MS_PER_SECOND;
    if (trackNumber > INI_GetSectionCount(tracks)) {
        int factor = DIFFICULTY_STEPS - trackNumber / INI_GetSectionCount(tracks);
        int extra;

        if (factor < 1)
            factor = 1;
        timeLimit = timeLimit * factor / DIFFICULTY_STEPS;
        extra = TIME_STEP - timeLimit % TIME_STEP;
        timeLimit += CLAMP(extra, 0, TIME_STEP);
    }
    balloonhunt_LoadTrack(text);
    bonusTime = timeLimit / MAX(targetCount - BONUS_ALLOWANCE, 1);
    sprintf(text, "%d", trackNumber);
    LABEL_Print(&trackLabel, &font, text, CENTERED);
    lastHit = trackStart = EVENT_GetTime();
}

static void balloonhunt_LoadTrack(char *track)
{
    char path[MAX_PATH], line[TEXT_SIZE], name[MAX_PATH];
    float x, y, z;
    File *file;

    strcpy(path, PATH_Format("%s/balloonhunt/tracks/%s.txt", PATH_resources, track));
    file = GAME_OpenFile(path);
    nextTarget = 0;
    targetCount = 0;
    while (1) {
        int type;

        FILE_ReadLine(line, sizeof(line) - 1, file);
        if (FILE_AtEnd(file) || targetCount == BALLOON_TYPES)
            goto done;
        sscanf(line, "%s %f %f %f", name, &x, &y, &z);
        y *= -WORLD_SCALE;
        if (y < MIN_ALTITUDE)
            y = MIN_ALTITUDE;
        else if (y > MAX_ALTITUDE)
            y = MAX_ALTITUDE;
        type = targetCount % LENGTH(types);
        icons[targetCount] = types[type].icon;
        balloonhunt_SetImage(&targets[targetCount], types[type].image);
        balloonhunt_SetAnchor(&targets[targetCount], ANCHOR_CENTER, ANCHOR_CENTER);
        balloonhunt_SetPosition(&targets[targetCount], x * WORLD_SCALE, y, z * WORLD_SCALE);
        balloonhunt_SetSize(&targets[targetCount], balloonSize, balloonSize);
        targetCount++;
    }
done:
    FILE_Close(file);
}

static void balloonhunt_LoadBalloons(void)
{
    int i;

    for (i = 0; i < LENGTH(types); i++) {
        types[i].image = balloonhunt_LoadImage(types[i].name);
        types[i].icon = SCENE_LoadSurface(types[i].iconName);
        SET_KEY(types[i].icon);
    }
}

static void balloonhunt_ShowMenu(void)
{
    BUTTON_SetFont(&font);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help out", "help in", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 583, 0, "exit out", "exit in", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_START, 287, 409, "strbtnoff", "strbtnon", NULL, NULL, LANGUAGE_GetText("balloonhunt:START"),
        NULL, 0);
    BUTTON_Create(BUTTON_LEFT, 214, 345, "left arrow out", "left arrow", NULL, NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_RIGHT, 409, 345, "right arrow out", "right arrow", NULL, NULL, NULL, NULL, 0);
    LABEL_CreateInRect(&modeLabel, &modeRect, MENU_Z);
    SCENE_AddAnim(&startButton, -1, -1, PANEL_Z);
    balloonhunt_ShowMode();
    SCENE_AddAnim(&solan, -1, -1, MENU_Z);
    SCENE_PlayAnim(&solan);
    DRAW_Invalidate(0, 0, WIDTH, HEIGHT);
}

static void balloonhunt_ShowMode(void)
{
    selection = INFO_Wrap(selection, MODE_COUNT, 0);
    LABEL_Print(&modeLabel, &font, modes[selection], CENTERED);
    if (selection == SELECT_SINGLE) {
        SCENE_AddAnim(&trackSelector, -1, -1, LABEL_Z);
        LABEL_CreateInRect(&selectionLabel, &selectionRect, MENU_Z);
        LABEL_CreateInRect(&trackTitle, &trackTitleRect, MENU_Z);
        LABEL_Print(&trackTitle, &font, LANGUAGE_GetText("balloonhunt:TRACK2"), CENTERED);
        SLIDER_Init();
        SLIDER_SetZ(SLIDER_Z);
        SLIDER_Create(SLIDER_TRACK, 283, 379, 76, 14, "slider", SLIDER_HORIZONTAL);
        SLIDER_AddButton(SLIDER_TRACK, 256, 379, "left arrow out", "left arrow", SLIDER_DECREASE);
        SLIDER_AddButton(SLIDER_TRACK, 370, 379, "right arrow out", "right arrow", SLIDER_INCREASE);
        SLIDER_SetStep(SLIDER_TRACK, 1);
        SLIDER_SetRange(SLIDER_TRACK, 0, INI_GetSectionCount(tracks) - 1);
        SLIDER_SetValue(SLIDER_TRACK, selectedTrack);
        balloonhunt_SliderChange(SLIDER_TRACK, selectedTrack);
    } else
        balloonhunt_HideTrackSelector();
}

static void balloonhunt_HideTrackSelector(void)
{
    if (SCENE_IsAdded(&trackSelector))
        SCENE_RemoveAnim(&trackSelector);
    if (SCENE_IsAdded(&selectionLabel))
        SCENE_RemoveAnim(&selectionLabel);
    SLIDER_Destroy(SLIDER_TRACK);
    LABEL_Destroy(&selectionLabel);
    LABEL_Destroy(&trackTitle);
}

static void balloonhunt_HideMenu(void)
{
    BUTTON_Destroy(BUTTON_START);
    BUTTON_Destroy(BUTTON_MODE);
    BUTTON_Destroy(BUTTON_LEFT);
    BUTTON_Destroy(BUTTON_RIGHT);
    LABEL_Destroy(&modeLabel);
    BUTTON_Destroy(BUTTON_HELP);
    BUTTON_Destroy(BUTTON_EXIT);
    if (SCENE_IsAdded(&startButton))
        SCENE_RemoveAnim(&startButton);
    if (SCENE_IsAdded(&trackSelector))
        SCENE_RemoveAnim(&trackSelector);
    if (SCENE_IsAdded(&solan))
        SCENE_RemoveAnim(&solan);
    if (selection == SELECT_SINGLE)
        balloonhunt_HideTrackSelector();
}

static void balloonhunt_End(void)
{
    int i, j;

    DRAW_DestroyFont(&font);
    WINDRAW_DestroySurface(helpPressed);
    WINDRAW_DestroySurface(exitPressed);
    INI_Free(tracks);
    for (i = 0; i < BANK_FRAMES; i++)
        for (j = 0; j < PLANE_FRAMES; j++)
            if (plane[i][j])
                WINDRAW_DestroySurface(plane[i][j]);
    for (i = 0; i < GYRO_FRAMES; i++)
        for (j = 0; j < GYRO_FRAMES; j++)
            if (gyro[i][j])
                WINDRAW_DestroySurface(gyro[i][j]);
    for (i = 0; i < TILT_FRAMES; i++) {
        WINDRAW_DestroySurface(up[i]);
        WINDRAW_DestroySurface(down[i]);
        WINDRAW_DestroySurface(upLeft[i]);
        WINDRAW_DestroySurface(downLeft[i]);
        WINDRAW_DestroySurface(upRight[i]);
        WINDRAW_DestroySurface(downRight[i]);
    }
    for (i = 0; i < PLANE_FRAMES; i++) {
        WINDRAW_DestroySurface(stayUp[i]);
        WINDRAW_DestroySurface(stayDown[i]);
    }
    free(sky);
    free(map);
    free(compass);
    free(numbers);
    balloonhunt_FreeMap();
    balloonhunt_FreeBalloons();
    WINDRAW_DestroySurface(autopilotSign);
    WINDRAW_DestroySurface(cursor);
    SOUND_Destroy(engine);
    DRAW_SetMode(SCENE_WIDTH, SCENE_HEIGHT);
}

static void balloonhunt_FreeMap(void)
{
    int i;

    free(tileMap);
    for (i = 0; i < imageCount; i++)
        balloonhunt_FreeImage(images[i]);
    for (i = 0; i < objectCount; i++)
        balloonhunt_FreeSprite(objects[i]);
    for (i = 0; i < tileCount; i++) {
        free(tiles64[i]);
        free(tiles32[i]);
        free(tiles16[i]);
        free(tiles8[i]);
    }
    free(tiles64);
    free(tiles32);
    free(tiles16);
    free(tiles8);
}

static void balloonhunt_FreeImage(Image *image)
{
    free(image->pixels);
    free(image);
}

static void balloonhunt_FreeSprite(Billboard *sprite)
{
    free(sprite);
}

static void balloonhunt_FreeBalloons(void)
{
    int i;

    for (i = 0; i < LENGTH(types); i++) {
        balloonhunt_FreeImage(types[i].image);
        WINDRAW_DestroySurface(types[i].icon);
    }
}

static void balloonhunt_InitProjection(void)
{
    int i;

    visibleCount = 0;
    focalLength = (WIDTH / 2) / (Unrounded)tan(fieldOfView * 0.5f);
    edgeScale = 1.0f / (Unrounded)cos(fieldOfView * 0.5f);
    for (i = 0; i < CONTROL_STEPS; i++)
        turnRate[i] = i * TURN_STEP;
    for (i = 0; i < CONTROL_STEPS; i++)
        climbRate[i] = i * CLIMB_STEP;
}

static void balloonhunt_Tick(void)
{
    int now;

    if (mode != MENU) {
        backBuffer = WINDRAW_GetBackBuffer();
        now = EVENT_GetTime();
        frameTime = ((float)now - lastFrame) * SECONDS_PER_MS;
        lastFrame = now;
        balloonhunt_Fly();
        balloonhunt_UpdateSound();
        balloonhunt_UpdateBalloons();
        balloonhunt_DrawScene();
    }
}

static void balloonhunt_UpdateBalloons(void)
{
    int i;
    Unrounded dx, dy, dz;

    if (mode == PRACTICE) {
        if (EVENT_GetTime() > nextSpawn && balloonhunt_SpawnBalloon(EVENT_Random(PRACTICE_TYPES)))
            nextSpawn = EVENT_GetTime() + SPAWN_INTERVAL;
        for (i = 0; i < MAX_BALLOONS; i++) {
            Balloon *balloon = &balloons[i];
            if (balloon->type != INACTIVE) {
                Unrounded age = (float)(EVENT_GetTime() - balloon->start) * SECONDS_PER_MS;
                if (age < 1.0f) {
                    float size = age * BALLOON_SIZE;

                    balloonhunt_SetSize(&balloon->sprite, size, size);
                } else {
                    balloon->y += frameTime * types[balloon->type].rise;
                    dx = (float)(planeX - balloon->x);
                    dy = altitude - (balloon->y + BALLOON_SIZE / 2);
                    dz = planeZ - balloon->z;
                    if (dx * dx + dy * dy + dz * dz < HIT_RADIUS * HIT_RADIUS) {
                        balloonhunt_PlaySound("baloon-d");
                        balloon->type = INACTIVE;
                        score++;
                    }
                    if (balloon->y > MAX_ALTITUDE)
                        balloon->type = INACTIVE;
                }
            }
        }
    } else if (mode == NORMAL || mode == SINGLE) {
        for (i = nextTarget; i < targetCount; i++) {
            Billboard *target = &targets[i];
            Unrounded radius;
            if (target->width < balloonSize)
                target->width += frameTime * GROWTH_RATE;
            if (target->width > balloonSize)
                target->width = balloonSize;
            target->height = target->width;
            dx = planeX - target->x;
            dy = altitude - target->y;
            dz = planeZ - target->z;
            radius = target->width * HIT_SCALE;
            if (dx * dx + dy * dy + dz * dz < radius * radius) {
                if (i == nextTarget) {
                    balloonhunt_PlaySound("baloon-d");
                    nextTarget++;
                    if (nextTarget == targetCount)
                        balloonhunt_FinishTrack();
                    redrawNext = REDRAW_FRAMES;
                    score += HIT_POINTS;
                    if (EVENT_GetTime() - lastHit < bonusTime)
                        score += QUICK_HIT_POINTS;
                    lastHit = EVENT_GetTime();
                    gas += REFILL;
                    if (gas > FULL_TANK)
                        gas = FULL_TANK;
                } else {
                    balloonhunt_PlaySound("wrong ballon 1");
                    target->width = 0;
                    target->height = 0;
                }
            }
        }
    }
}

static void balloonhunt_PlaySound(char *name)
{
    strcpy(effect.name, name);
    SCENE_PlayAnimClone(&effect);
}

static int balloonhunt_SpawnBalloon(int type)
{
    int i;
    Balloon *balloon = NULL;
    Billboard *spawn;

    if (!spawnCount)
        return 0;
    for (i = 0; i < MAX_BALLOONS; i++)
        if (balloons[i].type == INACTIVE) {
            balloon = &balloons[i];
            break;
        }
    if (!balloon)
        return 0;
    balloonhunt_SetImage(&balloon->sprite, types[type].image);
    balloonhunt_SetAnchor(&balloon->sprite, ANCHOR_END, ANCHOR_CENTER);
    balloonhunt_SetSize(&balloon->sprite, BALLOON_SIZE, BALLOON_SIZE);
    spawn = spawnPoints[EVENT_Random(spawnCount)];
    balloon->x = spawn->x;
    balloon->z = spawn->z;
    balloon->y = SPAWN_HEIGHT;
    balloon->type = type;
    balloon->start = EVENT_GetTime();
    return 1;
}

static void balloonhunt_FinishTrack(void)
{
    finishTime = EVENT_GetTime();
    if (mode == NORMAL) {
        int bonus = (timeLimit - (finishTime - trackStart)) / MS_PER_POINT;
        if (bonus > MAX_TIME_BONUS)
            bonus = MAX_TIME_BONUS;
        score += bonus;
        balloonhunt_PlaySound("win");
        balloonhunt_NextTrack();
    } else
        balloonhunt_GameOver(FINISHED);
}

static void balloonhunt_GameOver(int reason)
{
    char text[TEXT_SIZE];

    if (!mode)
        return;
    SOUND_Stop(engine);
    GAME_SetInProgress(0);
    if (mode == NORMAL) {
        if (reason == OUT_OF_GAS)
            MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("balloonhunt:OUTOFGAS"), MSGDLG_OK);
        else if (reason == OUT_OF_TIME)
            MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("balloonhunt:OUTOFTIME"), MSGDLG_OK);
        if (mode == NORMAL) {
            if (TOURNAMENT_IsActive()) {
                HISCORE_SubmitScore(NULL, score, (int *)limits, NULL);
                return;
            }
            if (mode == NORMAL)
                HISCORE_SubmitScore(NULL, score, (int *)limits, NULL);
        }
    } else if (mode == SINGLE) {
        sprintf(text, "%s %d", LANGUAGE_GetText("balloonhunt:TRACK"), trackNumber);
        HISCORE_Submit(text, trackNumber, finishTime - trackStart, NULL, HISCORE_LOWEST_FIRST | HISCORE_HUNDREDTHS,
            NULL);
    }
    mode = MENU;
    DRAW_Invalidate(0, 0, WIDTH, HEIGHT);
    SCENE_RemoveAnim(&bottom);
    SCENE_RemoveAnim(&top);
    SCENE_RemoveAnim(&wind);
    SCENE_RemoveAnim(&seashore);
    SCENE_RemoveAnim(&offLimits);
    SCENE_RemoveAnim(&forest);
    SCENE_RemoveAnim(&sheep);
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&timeLabel);
    LABEL_Destroy(&trackLabel);
    LABEL_Destroy(&gasLabel);
    LABEL_Destroy(&speedLabel);
    LABEL_Destroy(&compassLabel);
    LABEL_Destroy(&gyroLabel);
    LABEL_Destroy(&altitudeLabel);
    LABEL_Destroy(&nextLabel);
    BUTTON_Destroy(BUTTON_HELP);
    BUTTON_Destroy(BUTTON_EXIT);
    MOUSE_SetMode(CURSOR_MODE_HOTSPOT);
    oldBlocking = MOUSE_SetBlocking(0);
    SCENE_SetBackdrop("");
    balloonhunt_ShowMenu();
}

static void balloonhunt_Fly(void)
{
    float dt, distance;
    Unrounded s, c;
    Vector2 offset;

    if (lastMove == -1)
        lastMove = EVENT_GetTime();
    moveTime = EVENT_GetTime();
    dt = ((float)moveTime - lastMove) * SECONDS_PER_MS;
    s = (Unrounded)sin(heading);
    planeX += speed * s * dt;
    c = (Unrounded)cos(heading);
    planeZ += speed * c * dt;
    offset.x = planeX - WORLD_CENTER;
    offset.y = planeZ - WORLD_CENTER;
    distance = offset.x * offset.x + offset.y * offset.y;
    if (distance > 0.0f)
        distance = (float)sqrt(distance);
    if (distance > WORLD_RADIUS) {
        autopilot = 1;
        offset.x = -offset.x;
        if (offset.y * s + offset.x * c > 0.0f) {
            turnLeft += (Unrounded)dt * BANK_RATE;
            turnRight -= (Unrounded)dt * BANK_RATE;
        } else {
            turnRight += (Unrounded)dt * BANK_RATE;
            turnLeft -= (Unrounded)dt * BANK_RATE;
        }
    } else {
        float step = dt * BANK_RATE;

        autopilot = 0;
        if (EVENT_IsKeyDown(VK_LEFT))
            turnLeft += (Unrounded)dt * BANK_RATE;
        else
            turnLeft -= step;
        if (EVENT_IsKeyDown(VK_RIGHT))
            turnRight += step;
        else
            turnRight -= step;
    }
    turnLeft = balloonhunt_Clamp(turnLeft);
    turnRight = balloonhunt_Clamp(turnRight);
    bank = turnRight - turnLeft;
    heading = (float)fmod(heading + (Unrounded)dt * turnRate[CONTROL_INDEX(turnLeft)]
            - (Unrounded)dt * turnRate[CONTROL_INDEX(turnRight)],
        2 * PI);
    if (!autopilot) {
        float step = dt * TILT_RATE;

        if (EVENT_IsKeyDown(VK_UP) && altitude < MAX_ALTITUDE)
            climb += (Unrounded)dt * TILT_RATE;
        else
            climb -= step;
        if (EVENT_IsKeyDown(VK_DOWN) && altitude > MIN_ALTITUDE)
            descend += step;
        else
            descend -= step;
    }
    climb = balloonhunt_Clamp(climb);
    descend = balloonhunt_Clamp(descend);
    tilt = climb - descend;
    altitude =
        altitude + (Unrounded)dt * climbRate[CONTROL_INDEX(climb)] - (Unrounded)dt * climbRate[CONTROL_INDEX(descend)];
    if (!autopilot) {
        if (EVENT_IsKeyDown('A'))
            speed += (Unrounded)dt * ACCELERATION;
        if (EVENT_IsKeyDown('Z'))
            speed -= (Unrounded)dt * ACCELERATION;
    }
    if (speed < MIN_SPEED)
        speed = MIN_SPEED;
    else if (speed > MAX_SPEED)
        speed = MAX_SPEED;
    if (altitude < MIN_ALTITUDE)
        altitude = MIN_ALTITUDE;
    else if (altitude > MAX_ALTITUDE)
        altitude = MAX_ALTITUDE;
    if (EVENT_IsKeyDown(VK_NEXT))
        mapZoom -= (Unrounded)dt * ZOOM_RATE;
    if (EVENT_IsKeyDown(VK_PRIOR))
        mapZoom += (Unrounded)dt * ZOOM_RATE;
    if (mapZoom < MIN_ZOOM)
        mapZoom = MIN_ZOOM;
    else if (mapZoom > MAX_ZOOM)
        mapZoom = MAX_ZOOM;
    balloonhunt_UpdateCamera();
    lastMove = moveTime;
}

static void balloonhunt_UpdateCamera(void)
{
    cameraX = planeX + (Unrounded)sin((Unrounded)heading + PI) * CAMERA_DISTANCE;
    cameraZ = planeZ + (Unrounded)cos((Unrounded)heading + PI) * CAMERA_DISTANCE;
    cameraY = altitude + CAMERA_HEIGHT;
    forwardX = (float)sin(heading);
    forwardZ = (float)cos(heading);
    rightX = (float)sin((Unrounded)heading - HALF_PI);
    rightZ = (float)cos((Unrounded)heading - HALF_PI);
}

static void balloonhunt_DrawScene(void)
{
    if (mode != MENU) {
        balloonhunt_Lock();
        balloonhunt_DrawSky();
        balloonhunt_DrawGround();
        balloonhunt_DrawSprites();
        balloonhunt_Unlock();
        balloonhunt_UpdateGauges();
        balloonhunt_UpdateLabels();
    }
}

static void balloonhunt_DrawGround(void)
{
    double left = (double)heading + fieldOfView * 0.5f;
    double right = (double)heading - fieldOfView * 0.5f;
    float sinLeft = (float)sin(left), cosLeft = (float)cos(left);
    float sinRight = (float)sin(right), cosRight = (float)cos(right);
    float height = (float)((double)focalLength * cameraY * edgeScale);
    Pixel *row = pixels + HORIZON * pitch;
    int y;

    farPlane = DRAW_DISTANCE;
    fadeStart = FADE_START;
    for (y = 0; y < VIEW_BOTTOM - HORIZON; y++) {
        double distance = (double)height / (y + 1);
        double x;
        float z;
        unsigned int u, v, du, dv;
        Pixel **tiles;
        int level, i, mask;

        if (distance > MAX_DISTANCE)
            distance = MAX_DISTANCE - y * DISTANCE_STEP;
        x = cameraX + distance * sinLeft;
        z = (float)(cameraZ + distance * cosLeft);
        du = (int)((cameraX + distance * sinRight - x) * FIXED_STEP);
        dv = (int)((cameraZ + distance * cosRight - z) * FIXED_STEP);
        u = (unsigned int)(int64_t)(x * FIXED_ONE);
        v = (unsigned int)(int64_t)(z * FIXED_ONE);
        if (distance < MIP_DISTANCE) {
            tiles = tiles64;
            level = 0;
        } else if (distance < 2 * MIP_DISTANCE) {
            tiles = tiles32;
            level = 1;
        } else if (distance < 3 * MIP_DISTANCE) {
            tiles = tiles16;
            level = 2;
        } else {
            tiles = tiles8;
            level = 3;
        }
        mask = (TILE_SIZE >> level) - 1;
        for (i = 0; i < WIDTH; i++) {
            unsigned int tx = (u >> FIXED_BITS) / TILE_SIZE;
            unsigned int tz = (v >> FIXED_BITS) / TILE_SIZE;
            unsigned int px = (u >> (FIXED_BITS + level)) & mask;
            unsigned int pz = (v >> (FIXED_BITS + level)) & mask;
            Pixel *tile = tiles[tileMap[tz * MAP_SIZE + tx]];
            row[i] = tile[pz * (mask + 1) + px];
            u += du;
            v += dv;
        }
        row += pitch;
    }
}

static void balloonhunt_DrawSky(void)
{
    double left = (double)heading + fieldOfView * 0.5f;
    double right = (double)heading - fieldOfView * 0.5f;
    float sinLeft = (float)sin(left), cosLeft = (float)cos(left);
    float sinRight = (float)sin(right), cosRight = (float)cos(right);
    float height = (float)((double)focalLength * edgeScale * SKY_HEIGHT);
    Pixel *row = pixels + VIEW_TOP * pitch;
    int y;

    for (y = HORIZON - VIEW_TOP; y >= 0; y -= 2) {
        double distance = (double)height / (y + 1);
        float x = (float)(SKY_CENTER + distance * sinLeft);
        float z = (float)(SKY_CENTER + distance * cosLeft);
        unsigned int du = (int)((SKY_CENTER + distance * sinRight - x) * FIXED_STEP);
        unsigned int dv = (int)((SKY_CENTER + distance * cosRight - z) * FIXED_STEP);
        unsigned int u = (unsigned int)(int64_t)(x * FIXED_ONE);
        unsigned int v = (unsigned int)(int64_t)(z * FIXED_ONE);
        int i;
        for (i = 0; i < WIDTH; i += 2) {
            unsigned int tx = (u >> FIXED_BITS) / TILE_SIZE;
            unsigned int tz = (v >> FIXED_BITS) / TILE_SIZE;
            Pixel *pair = &sky[2 * (tz * MAP_SIZE + tx)];
            row[i] = row[i + pitch] = pair[0];
            row[i + 1] = row[i + pitch + 1] = pair[1];
            u += du;
            v += dv;
        }
        row += 2 * pitch;
    }
}

static void balloonhunt_DrawSprites(void)
{
    int sx = (int)(cameraX * INVERSE(SECTOR_SIZE));
    int sz = (int)(cameraZ * INVERSE(SECTOR_SIZE));
    int right = CLAMP(sx + 1, 0, SECTORS - 1);
    int bottomSector = CLAMP(sz + 1, 0, SECTORS - 1);
    int left = CLAMP(sx - 1, 0, SECTORS - 1);
    int topSector = CLAMP(sz - 1, 0, SECTORS - 1);
    int x, z, i;

    for (z = topSector; z <= bottomSector; z++)
        for (x = left; x <= right; x++) {
            Billboard **sprites = sectors[z][x];
            int count = sectorCounts[z][x];
            for (i = 0; i < count; i++)
                balloonhunt_ProjectSprite(sprites[i], 1);
        }
    balloonhunt_ProjectBalloons();
    balloonhunt_SortSprites();
    for (i = visibleCount - 1; i >= 0; i--) {
        Billboard *sprite = visible[i];
        int fade;
        if (sprite->fade) {
            fade = (int)((sprite->depth - fadeStart) * FADE_LEVELS / (farPlane - fadeStart));
            if (fade < 0)
                fade = 0;
            else if (fade >= FADE_LEVELS - 1)
                fade = FADE_LEVELS - 1;
            balloonhunt_DrawSprite(sprite->screenX, sprite->screenY, sprite->screenWidth, sprite->screenHeight,
                sprite->image->pixels, fade);
        } else
            balloonhunt_DrawSprite(sprite->screenX, sprite->screenY, sprite->screenWidth, sprite->screenHeight,
                sprite->image->pixels, 0);
    }
    visibleCount = 0;
}

static void balloonhunt_ProjectSprite(Billboard *sprite, int fade)
{
    float dx = sprite->x - cameraX;
    float dy = sprite->y - cameraY;
    float dz = sprite->z - cameraZ;
    Unrounded depth = (Unrounded)forwardX * dx + (Unrounded)forwardZ * dz;

    sprite->fade = fade;
    if (depth > 0.0f && (depth < farPlane || !fade)) {
        float scale = focalLength / depth;
        float projectedY = dy;
        Unrounded x = WIDTH / 2 + ((Unrounded)rightX * dx + (Unrounded)rightZ * dz) * scale;
        Unrounded y = HORIZON - (Unrounded)projectedY * scale;
        float width = scale * sprite->width;
        float height = scale * sprite->height;

        switch (sprite->horizontal) {
        case ANCHOR_CENTER:
            x -= width * 0.5f;
            break;
        case ANCHOR_END:
            x -= width;
            break;
        }
        switch (sprite->vertical) {
        case ANCHOR_CENTER:
            y -= height * 0.5f;
            break;
        case ANCHOR_END:
            y -= height;
            break;
        }
        sprite->screenX = x;
        sprite->screenY = y;
        sprite->depth = depth;
        sprite->screenWidth = width;
        sprite->screenHeight = height;
        visible[visibleCount++] = sprite;
    }
}

static void balloonhunt_SortSprites(void)
{
    if (visibleCount > 1)
        balloonhunt_QuickSort(visible, 0, visibleCount - 1);
}

static void balloonhunt_QuickSort(Billboard **list, int first, int last)
{
    int i = first, j = last;
    int pivot = (int)list[(first + last) >> 1]->depth;

    while (i <= j) {
        while ((int)list[i]->depth < pivot)
            i++;
        while (pivot < (int)list[j]->depth)
            j--;
        if (i <= j) {
            Billboard *temp = list[i];
            list[i] = list[j];
            list[j] = temp;
            i++;
            j--;
        }
    }
    if (first < j)
        balloonhunt_QuickSort(list, first, j);
    if (i < last)
        balloonhunt_QuickSort(list, i, last);
}

static void balloonhunt_ProjectBalloons(void)
{
    int i;

    if (mode == PRACTICE) {
        for (i = 0; i < MAX_BALLOONS; i++) {
            Balloon *balloon = &balloons[i];
            if (balloon->type != INACTIVE) {
                balloonhunt_SetPosition(&balloon->sprite, balloon->x, balloon->y, balloon->z);
                balloonhunt_ProjectSprite(&balloon->sprite, 0);
            }
        }
    } else if (mode == NORMAL || mode == SINGLE) {
        for (i = nextTarget; i < targetCount; i++)
            balloonhunt_ProjectSprite(&targets[i], 0);
    }
}

static void balloonhunt_DrawSprite(float x, float y, float width, float height, Pixel *src, int fade)
{
    int h = (int)height, w = (int)width;
    float scaleX, scaleY, v;
    Unrounded u;
    unsigned int du, dv, startU, startV;
    int left, topRow, i, j;
    Pixel key;

    if (w <= 0 || h <= 0)
        return;
    scaleX = SPRITE_SIZE / width;
    scaleY = SPRITE_SIZE / height;
    du = (unsigned int)(scaleX * FIXED_ONE);
    dv = (unsigned int)(scaleY * FIXED_ONE);
    u = (float)(ceil(x) - x);
    v = (float)(ceil(y) - y);
    left = (int)(int64_t)ceil(x);
    topRow = (int)(int64_t)ceil(y);
    if (left >= WIDTH - 1 || topRow >= VIEW_BOTTOM - 1 || left + w < 0 || topRow + h < VIEW_TOP)
        return;
    u *= scaleX;
    v *= scaleY;
    if (topRow < VIEW_TOP) {
        v += (VIEW_TOP - topRow) * scaleY;
        h -= VIEW_TOP - topRow;
        topRow = VIEW_TOP;
    }
    if (left < 0) {
        u -= left * scaleX;
        w += left;
        left = 0;
    }
    if (left + w > WIDTH - 1)
        w = WIDTH - left;
    if (topRow + h > VIEW_BOTTOM - 1)
        h = VIEW_BOTTOM - topRow;
    if (w <= 0 || h <= 0)
        return;
    startU = (unsigned int)(u * FIXED_ONE);
    startV = (unsigned int)(v * FIXED_ONE);
    key = src[0];
    for (j = 0; j < h; j++) {
        unsigned int col = startU;
        int offset = ((startV >> FIXED_BITS) & (SPRITE_SIZE - 1)) * SPRITE_SIZE;
        /* The byte mask uses the same row stride as the 16-bit image. */
        size_t maskRow = fade * sizeof(dither[0]) + offset * sizeof(Pixel);
        Pixel *dest = pixels + (topRow + j) * pitch + left;
        for (i = 0; i < w; i++) {
            unsigned int sx = col >> FIXED_BITS;
            if (!fade || (maskRow + sx < sizeof(dither) && ((unsigned char *)dither)[maskRow + sx])) {
                Pixel color = src[offset + sx];

                if (color != key)
                    dest[i] = color;
            }
            col += du;
        }
        startV += dv;
    }
}

static void balloonhunt_UpdateGauges(void)
{
    Unrounded angle;
    float x;
    Unrounded y;

    if (lastSpeed != speed) {
        angle = (speed - MIN_SPEED) * GAUGE_STEP(MAX_SPEED - MIN_SPEED) - QUARTER_PI + PI;
        x = (Unrounded)cos(angle + HALF_PI) * NEEDLE_WIDTH;
        y = (Unrounded)sin(angle + HALF_PI) * NEEDLE_WIDTH;
        speedNeedle[0].x = SPEED_X + x;
        speedNeedle[0].y = GAUGE_Y + y;
        speedNeedle[1].x = SPEED_X - x;
        speedNeedle[1].y = GAUGE_Y - y;
        speedNeedle[2].x = SPEED_X - (Unrounded)cos(angle) * NEEDLE_LENGTH;
        speedNeedle[2].y = GAUGE_Y - (Unrounded)sin(angle) * NEEDLE_LENGTH;
        DRAW_Invalidate(114, 403, 150, 439);
        lastSpeed = speed;
        redrawSpeed = REDRAW_FRAMES;
    }
    if (lastAltitude != altitude) {
        angle = (altitude - MIN_ALTITUDE) * GAUGE_STEP(MAX_ALTITUDE - MIN_ALTITUDE) - QUARTER_PI;
        x = (Unrounded)cos(angle + HALF_PI) * NEEDLE_WIDTH;
        y = (Unrounded)sin(angle + HALF_PI) * NEEDLE_WIDTH;
        altitudeNeedle[0].x = ALTITUDE_X + x;
        altitudeNeedle[0].y = GAUGE_Y + y;
        altitudeNeedle[1].x = ALTITUDE_X - x;
        altitudeNeedle[1].y = GAUGE_Y - y;
        altitudeNeedle[2].x = ALTITUDE_X - (Unrounded)cos(angle) * NEEDLE_LENGTH;
        altitudeNeedle[2].y = GAUGE_Y - (Unrounded)sin(angle) * NEEDLE_LENGTH;
        DRAW_Invalidate(490, 403, 526, 439);
        lastAltitude = altitude;
        redrawAltitude = REDRAW_FRAMES;
    }
    if (lastGas != gas) {
        angle = gas * GAUGE_STEP(FULL_TANK) - QUARTER_PI;
        x = (Unrounded)cos(angle + HALF_PI) * GAS_NEEDLE_WIDTH;
        y = (Unrounded)sin(angle + HALF_PI) * GAS_NEEDLE_WIDTH;
        gasNeedle[0].x = GAS_X + x;
        gasNeedle[0].y = GAS_Y + y;
        gasNeedle[1].x = GAS_X - x;
        gasNeedle[1].y = GAS_Y - y;
        gasNeedle[2].x = GAS_X - (Unrounded)cos(angle) * GAS_NEEDLE_LENGTH;
        gasNeedle[2].y = GAS_Y - (Unrounded)sin(angle) * GAS_NEEDLE_LENGTH;
        DRAW_Invalidate(33, 409, 65, 441);
        lastGas = gas;
        redrawGas = REDRAW_FRAMES;
    }
}

static void balloonhunt_Lock(void)
{
    SurfaceDesc desc;

    DRAW_LockSurface(backBuffer, &desc);
    pitch = desc.pitch / 2;
    bytePitch = desc.pitch;
    rowPadding = (pitch - WIDTH) * 2;
    pixels = desc.pixels;
}

static void balloonhunt_Unlock(void)
{
    WINDRAW_UnlockSurface(backBuffer);
}

static void balloonhunt_UpdateLabels(void)
{
    char text[TEXT_SIZE];
    int time;

    if (score != lastScore) {
        sprintf(text, "%d", score);
        LABEL_Print(&scoreLabel, &font, text, CENTERED);
        lastScore = score;
    }
    if (mode == NORMAL) {
        time = trackStart + timeLimit - EVENT_GetTime();
        if (time < 0)
            time = 0;
    } else
        time = EVENT_GetTime() - trackStart;
    sprintf(text, "%02d:%02d:%02d", time / (MS_PER_SECOND * SECONDS_PER_MINUTE),
        time / MS_PER_SECOND % SECONDS_PER_MINUTE,
        time / (MS_PER_SECOND / HUNDREDTHS_PER_SECOND) % HUNDREDTHS_PER_SECOND);
    LABEL_Print(&timeLabel, &font, text, CENTERED);
}

static void balloonhunt_FrameDrawn(void)
{
    int x, y;

    if (mode != MENU) {
        balloonhunt_DrawOverlay();
        EVENT_GetMousePosition(&x, &y);
        if (x != mouseX || y != mouseY) {
            showCursor = 1;
            hideCursor = EVENT_GetTime() + CURSOR_TIME;
            mouseX = x;
            mouseY = y;
        }
        if (showCursor) {
            if (hideCursor < EVENT_GetTime() && !pressed)
                showCursor = 0;
            else {
                DRAW_BltRectClipped(WINDRAW_GetBackBuffer(), cursor, 0, 0, mouseX, mouseY, CURSOR_SIZE, CURSOR_SIZE, 1);
                DRAW_Invalidate(mouseX, MIN(mouseY, VIEW_TOP), mouseX + CURSOR_SIZE,
                    MIN(mouseY + CURSOR_SIZE, VIEW_TOP));
                DRAW_Invalidate(mouseX, MAX(mouseY, VIEW_BOTTOM), mouseX + CURSOR_SIZE,
                    MAX(mouseY + CURSOR_SIZE, VIEW_BOTTOM));
                balloonhunt_InvalidateInstruments();
            }
        }
        if (mode == NORMAL) {
            gas -= frameTime * GAS_RATE;
            if (gas < 0.0f)
                gas = 0;
            if (EVENT_GetTime() - trackStart >= timeLimit) {
                balloonhunt_PlaySound("gameover");
                balloonhunt_GameOver(OUT_OF_TIME);
            }
        }
        if (gas < EMPTY_TANK) {
            balloonhunt_PlaySound("gameover");
            balloonhunt_GameOver(OUT_OF_GAS);
        }
    }
}

static void balloonhunt_DrawOverlay(void)
{
    if (mode != MENU) {
        balloonhunt_DrawPlane();
        DRAW_BltRect(backBuffer, bottom.surface, 0, 0, 0, bottom.defaultY, WIDTH, VIEW_BOTTOM - bottom.defaultY, 1);
        DRAW_BltRect(backBuffer, top.surface, 0, VIEW_TOP + 1, 0, VIEW_TOP, WIDTH, TOP_OVERLAP, 1);
        if (pressed) {
            int hotspot;

            EVENT_GetHotspot(&hotspot);
            if (hotspot == pressed) {
                if (hotspot == BUTTON_HELP)
                    WINDRAW_Blt(backBuffer, 0, 0, helpPressed, NULL, BLT_TRANSPARENT);
                else if (hotspot == BUTTON_EXIT)
                    WINDRAW_Blt(backBuffer, FLIGHT_EXIT_X, 0, exitPressed, NULL, BLT_TRANSPARENT);
            }
        }
        balloonhunt_Lock();
        balloonhunt_DrawInstruments();
        balloonhunt_Unlock();
        if ((redrawNext && mode == NORMAL) || mode == SINGLE) {
            if (nextTarget < targetCount)
                WINDRAW_Blt(backBuffer, 574, 410, icons[nextTarget], NULL, BLT_TRANSPARENT);
            redrawNext--;
        }
        if (autopilot && (Unrounded)sin(EVENT_GetTime() * AUTOPILOT_BLINK) > 0.0f)
            WINDRAW_Blt(backBuffer, 282, 413, autopilotSign, NULL, BLT_TRANSPARENT);
    }
}

static void balloonhunt_DrawInstruments(void)
{
    PUZZLE3D_trianglePixels = (unsigned char *)pixels;
    PUZZLE3D_trianglePitch = bytePitch;
    PUZZLE3D_triangleHeight = HEIGHT;
    PUZZLE3D_color = -1;
    balloonhunt_DrawMap(275, 376, RADAR_SIZE, heading, mapZoom, map);
    balloonhunt_DrawCompass(183, 384, COMPASS_SIZE, heading, compass);
    if (initMarker) {
        marker[0].x = MARKER_X;
        marker[0].y = MARKER_Y;
        initMarker = 0;
        marker[1].x = MARKER_X + (Unrounded)cos(-HALF_PI) * MARKER_RADIUS;
        marker[1].y = MARKER_Y + (Unrounded)sin(-HALF_PI) * MARKER_RADIUS;
        marker[2].x = MARKER_X + (Unrounded)cos(HALF_PI - 1.0f) * MARKER_RADIUS;
        marker[2].y = MARKER_Y + (Unrounded)sin(HALF_PI - 1.0f) * MARKER_RADIUS;
        marker[3].x = MARKER_X + (Unrounded)cos((float)(HALF_PI + 1.0f)) * MARKER_RADIUS;
        marker[3].y = MARKER_Y + (Unrounded)sin((float)(HALF_PI + 1.0f)) * MARKER_RADIUS;
    }
    PUZZLE3D_triangleCorners[0] = &marker[0];
    PUZZLE3D_triangleCorners[1] = &marker[1];
    PUZZLE3D_triangleCorners[2] = &marker[2];
    PUZZLE3D_color = 0;
    PUZZLE3D_FillTriangle();
    PUZZLE3D_triangleCorners[2] = &marker[3];
    PUZZLE3D_FillTriangle();
    if (redrawPointer) {
        PUZZLE3D_triangleCorners[0] = &pointer[0];
        PUZZLE3D_triangleCorners[1] = &pointer[1];
        PUZZLE3D_triangleCorners[2] = &pointer[2];
        PUZZLE3D_color = (int)(((unsigned int)red << 16) + red);
        PUZZLE3D_FillTriangle();
        PUZZLE3D_triangleCorners[2] = &pointer[3];
        PUZZLE3D_color = 0;
        PUZZLE3D_FillTriangle();
        redrawPointer--;
    }
    if (redrawSpeed) {
        PUZZLE3D_triangleCorners[0] = &speedNeedle[0];
        PUZZLE3D_triangleCorners[1] = &speedNeedle[1];
        PUZZLE3D_triangleCorners[2] = &speedNeedle[2];
        PUZZLE3D_color = (int)(((unsigned int)white << 16) + white);
        PUZZLE3D_FillTriangle();
        redrawSpeed--;
    }
    if (redrawAltitude) {
        PUZZLE3D_triangleCorners[0] = &altitudeNeedle[0];
        PUZZLE3D_triangleCorners[1] = &altitudeNeedle[1];
        PUZZLE3D_triangleCorners[2] = &altitudeNeedle[2];
        PUZZLE3D_color = (int)(((unsigned int)white << 16) + white);
        PUZZLE3D_FillTriangle();
        redrawAltitude--;
    }
    if (redrawGas) {
        PUZZLE3D_triangleCorners[0] = &gasNeedle[0];
        PUZZLE3D_triangleCorners[1] = &gasNeedle[1];
        PUZZLE3D_triangleCorners[2] = &gasNeedle[2];
        PUZZLE3D_color = 0;
        PUZZLE3D_FillTriangle();
        redrawGas--;
    }
}

static void balloonhunt_DrawMap(int x, int y, int size, float angle, float zoom, Pixel *texture)
{
    Unrounded scale = (Unrounded)FIXED_ONE / size;
    Unrounded rotation;
    float cx, cz, x1, z1, x2, z2;
    int u, v, du, dv, stepU, stepV, i, j;
    Pixel *row;

    if (size != mapDiameter) {
        int radius = size / 2;
        float squared = (float)(radius * radius);
        for (i = 0; i < size; i++) {
            float offset = (float)(i - radius);
            float span = squared - offset * offset;
            if (span <= 0.0f)
                mapWidths[i] = 0;
            else {
                int width = (int)((Unrounded)sqrt(span) * 2);

                mapWidths[i] = width;
                mapLeft[i] = radius - width / 2 + x;
                mapRight[i] = radius + width / 2 + x;
            }
        }
        mapDiameter = size;
    }
    if (zoom > MAX_MAP_RADIUS)
        zoom = MAX_MAP_RADIUS;
    else if (zoom < MIN_MAP_RADIUS)
        zoom = MIN_MAP_RADIUS;
    cx = planeX / MAP_SCALE;
    cz = planeZ / MAP_SCALE;
    rotation = (Unrounded)angle - QUARTER_PI;
    x1 = cx + (Unrounded)sin(rotation) * zoom;
    z1 = cz + (Unrounded)cos(rotation) * zoom;
    rotation += HALF_PI;
    x2 = cx + (Unrounded)sin(rotation) * zoom;
    z2 = cz + (Unrounded)cos(rotation) * zoom;
    angle = (float)(rotation + HALF_PI);
    du = (int)(((Unrounded)x1 - x2) * scale);
    dv = (int)(((Unrounded)z1 - z2) * scale);
    stepU = (int)((cx + (Unrounded)sin(angle) * zoom - x2) * scale);
    stepV = (int)((cz + (Unrounded)cos(angle) * zoom - z2) * scale);
    u = (int)(x2 * FIXED_ONE);
    v = (int)(z2 * FIXED_ONE);
    row = pixels + y * pitch + x;
    for (i = 0; i < size; i++) {
        int width = mapWidths[i];
        if (width > 0) {
            int offset = (size - width) / 2;
            int a = u + offset * du;
            int b = v + offset * dv;
            Pixel *dest = row + offset;

            for (j = 0; j < width; j++) {
                *dest++ = texture[((b >> (FIXED_BITS - MAP_BITS)) & ((MAP_SIZE - 1) * MAP_SIZE))
                    + ((a >> FIXED_BITS) & (MAP_SIZE - 1))];
                a += du;
                b += dv;
            }
        }
        u += stepU;
        v += stepV;
        row += pitch;
    }
    if (mode == NORMAL || mode == SINGLE) {
        float center = (float)(size / 2);
        float factor = center / ((Unrounded)sin(QUARTER_PI) * zoom);
        for (i = targetCount - 1; i >= nextTarget; i--) {
            Unrounded dx = ((Unrounded)targets[i].x - planeX) / MAP_SCALE;
            Unrounded dz = ((Unrounded)targets[i].z - planeZ) / MAP_SCALE;
            int cy, cxScreen, r, c;
            Pixel *destRow, *src;
            dx *= factor;
            dz *= factor;
            cy = size / 2 - (int)(dx * forwardX + dz * forwardZ) + y;
            cxScreen = (int)(dx * rightX + dz * rightZ + center) + x;

            destRow = pixels + (cy - NUMBER_SIZE / 2) * pitch;
            src = numbers + i * NUMBER_SIZE;
            for (r = cy - NUMBER_SIZE / 2; r < cy + NUMBER_SIZE / 2; r++) {
                if (r > y && r < y + size) {
                    int rowIndex = r - y;

                    for (c = cxScreen - NUMBER_SIZE / 2; c < cxScreen + NUMBER_SIZE / 2; c++) {
                        if (c > mapLeft[rowIndex] && c < mapRight[rowIndex] && *src != *numbers)
                            destRow[c] = *src;
                        src++;
                    }
                    src += NUMBER_SIZE * (BALLOON_TYPES - 1);
                } else
                    src += NUMBER_SIZE * BALLOON_TYPES;
                destRow += pitch;
            }
        }
    }
}

static void balloonhunt_DrawCompass(int x, int y, int size, float angle, Pixel *texture)
{
    Unrounded scale = (Unrounded)FIXED_ONE / size;
    Unrounded rotation;
    float cx, cz, x1, z1, x2, z2;
    float zoom = (float)(size / 2);
    int u, v, du, dv, stepU, stepV, i, j;
    Pixel *row;

    if (size != compassDiameter) {
        int radius = size / 2;
        float squared = (float)(radius * radius);
        for (i = 0; i < size; i++) {
            float offset = (float)(i - radius);
            float span = squared - offset * offset;
            if (span <= 0.0f)
                compassWidths[i] = 0;
            else {
                int width = (int)((Unrounded)sqrt(span) * 2);

                compassWidths[i] = width;
                compassLeft[i] = radius - width / 2 + x;
                compassRight[i] = radius + width / 2 + x;
            }
        }
        compassDiameter = size;
    }
    cx = zoom;
    cz = zoom;
    zoom = zoom / (Unrounded)sin(QUARTER_PI);
    rotation = (Unrounded)angle - QUARTER_PI;
    x1 = cx + (Unrounded)sin(rotation) * zoom;
    z1 = cz + (Unrounded)cos(rotation) * zoom;
    rotation += HALF_PI;
    x2 = cx + (Unrounded)sin(rotation) * zoom;
    z2 = cz + (Unrounded)cos(rotation) * zoom;
    angle = (float)(rotation + HALF_PI);
    du = (int)(((Unrounded)x1 - x2) * scale);
    dv = (int)(((Unrounded)z1 - z2) * scale);
    stepU = (int)((cx + (Unrounded)sin(angle) * zoom - x2) * scale);
    stepV = (int)((cz + (Unrounded)cos(angle) * zoom - z2) * scale);
    u = (int)(x2 * FIXED_ONE);
    v = (int)(z2 * FIXED_ONE);
    row = pixels + y * pitch + x;
    for (i = 0; i < size; i++) {
        int width = compassWidths[i];
        if (width > 0) {
            int offset = (size - width) / 2;
            int a = u + offset * du;
            int b = v + offset * dv;
            Pixel *dest = row + offset;

            for (j = 0; j < width; j++) {
                *dest++ = texture[((b >> (FIXED_BITS - COMPASS_BITS)) & ((COMPASS_SIZE - 1) * COMPASS_SIZE))
                    + (a >> FIXED_BITS)];
                a += du;
                b += dv;
            }
        }
        u += stepU;
        v += stepV;
        row += pitch;
    }
}

static void balloonhunt_DrawPlane(void)
{
    Unrounded turn = bank * LEVEL_BANK;
    int angle = (int)(turn + LEVEL_BANK);
    int frame;
    Unrounded vertical, horizontal;

    angle = CLAMP(angle, 0, BANK_FRAMES);
    if (angle == 0 || angle == LEVEL_BANK || angle == BANK_FRAMES - 1)
        frame = EVENT_GetTime() / PLANE_FRAME_TIME % PLANE_FRAMES;
    else
        frame = 0;
    if (tilt < -TILT_THRESHOLD && angle == LEVEL_BANK) {
        int i = (int)(tilt * -TILT_FRAMES);
        if (i < TILT_FRAMES)
            DRAW_PLANE(WINDRAW_GetBackBuffer(), down[i]);
        else
            DRAW_PLANE(WINDRAW_GetBackBuffer(), stayDown[frame]);
    } else if (tilt > TILT_THRESHOLD && angle == LEVEL_BANK) {
        int i = (int)(tilt * TILT_FRAMES);
        if (i < TILT_FRAMES)
            DRAW_PLANE(WINDRAW_GetBackBuffer(), up[i]);
        else
            DRAW_PLANE(WINDRAW_GetBackBuffer(), stayUp[frame]);
    } else if (tilt > DIAGONAL_THRESHOLD && angle == LEVEL_BANK - 1)
        DRAW_PLANE(backBuffer, upLeft[0]);
    else if (tilt > TILT_THRESHOLD && angle == LEVEL_BANK - 2)
        DRAW_PLANE(backBuffer, upLeft[1]);
    else if (tilt > DIAGONAL_THRESHOLD && angle == LEVEL_BANK + 1)
        DRAW_PLANE(backBuffer, upRight[0]);
    else if (tilt > TILT_THRESHOLD && angle == LEVEL_BANK + 2)
        DRAW_PLANE(backBuffer, upRight[1]);
    else if (tilt < -DIAGONAL_THRESHOLD && angle == LEVEL_BANK - 1)
        DRAW_PLANE(backBuffer, downLeft[0]);
    else if (tilt < -TILT_THRESHOLD && angle == LEVEL_BANK - 2)
        DRAW_PLANE(backBuffer, downLeft[1]);
    else if (tilt < -DIAGONAL_THRESHOLD && angle == LEVEL_BANK + 1)
        DRAW_PLANE(backBuffer, downRight[0]);
    else if (tilt < -TILT_THRESHOLD && angle == LEVEL_BANK + 2)
        DRAW_PLANE(backBuffer, downRight[1]);
    else
        DRAW_PLANE(backBuffer, plane[angle][frame]);
    vertical = tilt * LEVEL_GYRO;
    horizontal = bank * -LEVEL_GYRO;
    WINDRAW_Blt(backBuffer, 394, 383, gyro[(int)(vertical + LEVEL_GYRO)][(int)(horizontal + LEVEL_GYRO)], NULL,
        BLT_TRANSPARENT);
}

static void balloonhunt_InvalidateInstruments(void)
{
    redrawAltitude = REDRAW_FRAMES;
    redrawSpeed = REDRAW_FRAMES;
    redrawNext = REDRAW_FRAMES;
    redrawPointer = REDRAW_FRAMES;
    redrawGas = REDRAW_FRAMES;
}

static void balloonhunt_UnpackColor(Color *color, Pixel pixel, SurfaceDesc *desc)
{
    int shift, bits, mask;
    unsigned int value = pixel;

    if (desc->greenMask == GREEN_565) {
        shift = RED_SHIFT_565;
        bits = EXPAND_6;
        mask = MASK_6;
    } else {
        shift = RED_SHIFT_555;
        bits = EXPAND_5;
        mask = MASK_5;
    }
    color->r = ((value >> shift) & MASK_5) << EXPAND_5;
    color->g = ((value >> GREEN_SHIFT) & mask) << bits;
    color->b = (value & MASK_5) << EXPAND_5;
}

static Pixel balloonhunt_PackColor(Color *color, SurfaceDesc *desc)
{
    int shift, bits, mask;

    if (desc->greenMask == GREEN_565) {
        shift = RED_SHIFT_565;
        bits = EXPAND_6;
        mask = MASK_6;
    } else {
        shift = RED_SHIFT_555;
        bits = EXPAND_5;
        mask = MASK_5;
    }
    return (Pixel)((((color->r >> EXPAND_5) & MASK_5) << shift) | (((color->g >> bits) & mask) << GREEN_SHIFT)
        | ((color->b >> EXPAND_5) & MASK_5));
}

static void balloonhunt_KeyPress(int key)
{
    if (key == VK_ESCAPE)
        balloonhunt_Exit();
}

static void balloonhunt_Exit(void)
{
    if (mode == PRACTICE)
        balloonhunt_GameOver(FINISHED);
    else
        GAME_GoBack();
}

static void balloonhunt_DialogOpen(void)
{
    if (mode != MENU) {
        int opaque = LABEL_SetOpaque(1);
        LABEL_Create(&snapshot, 0, 0, WIDTH, HEIGHT, LABEL_Z);
        balloonhunt_InvalidateInstruments();
        balloonhunt_DrawScene();
        balloonhunt_DrawOverlay();
        WINDRAW_Blt(snapshot.surface, 0, 0, WINDRAW_GetBackBuffer(), NULL, 0);
        LABEL_SetOpaque(opaque);
        pausedSounds = 0;
        if (SOUND_IsPlaying(engine)) {
            SOUND_Stop(engine);
            pausedSounds |= ENGINE_SOUND;
        }
    }
}

static void balloonhunt_DialogClose(void)
{
    if (SCENE_IsAdded(&snapshot))
        LABEL_Destroy(&snapshot);
    if (pausedSounds & ENGINE_SOUND) {
        SCENE_PlaySound(engine, 1);
        SOUND_SetVolume(engine, (int)(MUSIC_GetSoundVolume() * ENGINE_VOLUME));
    }
    balloonhunt_InvalidateInstruments();
}

static void balloonhunt_MouseDown(int hotspot, int x, int y)
{
    if (hotspot)
        pressed = hotspot;
    SLIDER_MouseDown(hotspot, x, y);
}

static void balloonhunt_MouseUp(int hotspot, int x, int y)
{
    pressed = 0;
}

static void balloonhunt_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_LEFT:
        selection--;
        balloonhunt_ShowMode();
        break;
    case BUTTON_RIGHT:
        selection++;
        balloonhunt_ShowMode();
        break;
    case BUTTON_EXIT:
        balloonhunt_Exit();
        break;
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_START:
        switch (selection) {
        case SELECT_NORMAL:
            balloonhunt_Start(NORMAL, 0);
            break;
        case SELECT_PRACTICE:
            balloonhunt_Start(PRACTICE, 0);
            break;
        case SELECT_SINGLE:
            balloonhunt_Start(SINGLE, selectedTrack);
            break;
        }
        break;
    }
}

static void balloonhunt_AnimFinished(Anim *anim)
{
    if (anim == &solan)
        SCENE_RemoveAnim(anim);
}
