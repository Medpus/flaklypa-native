#include "racing/race.h"

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "dialogs/roster.h"
#include "engine/animseq.h"
#include "engine/bitfont.h"
#include "engine/cheat.h"
#include "engine/config.h"
#include "engine/debug.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "gui/label.h"
#include "gui/progress.h"
#include "platform/gamepad.h"
#include "racing/collision.h"
#include "racing/path.h"
#include "racing/racemenu.h"
#include "rooms/buildacar.h"

#define VIEW_WIDTH 640
#define VIEW_HEIGHT 480
#define SPLIT_WIDTH 318
#define SPLIT_OFFSET 322
#define VIEW_RECT (&view.area)
#define BOOSTED(car, value) ((car)->boosting != 0.0f ? (value) * (car)->boost : (value))

#define HUD_COUNT 3
#define HUD_LEVELS 5
#define MAX_ITEMS 128
#define MAX_OBJECTS 300
#define MAX_OVERLAYS 150
#define MAX_PICKUPS 4
#define PICKUP_SPRITES 6
#define SLOT_SPRITES 7
#define CAR_SAMPLES 8
#define CRASH_SAMPLES 3
#define SKID_SAMPLES 2
#define TRICK_TYPES 6
#define ITEM_TYPES 6
#define SOUND_TYPES 15
#define TRACK_SOUND_ID 10
#define CAR_ATLAS_WIDTH 256
#define SLOT_SIZE 50
#define WHEEL_SIZE 100
#define LINE_HEIGHT 24
#define OVERLAY_MARGIN 7
#define PICKUP_INTERVAL 20000
#define SECRET_NODE 666.0f
#define RACE_SECTION_ID 666

#define LINE_WALL (-1)
#define LINE_BORDER (-2)
#define LINE_CAR (-3)

enum {
    STATE_RACING,
    STATE_PLAYER_DONE,
    STATE_FINISHED,
    STATE_COUNTDOWN,
    STATE_CRASHED,
    STATE_ABORTED
};

enum {
    PICKUP_NONE,
    PICKUP_OIL,
    PICKUP_SPIKES,
    PICKUP_SMOKE,
    PICKUP_TURBO,
    PICKUP_REPAIR,
    PICKUP_SECRET
};

enum {
    ITEM_CRASH,
    ITEM_DAMAGE,
    ITEM_OIL,
    ITEM_SMOKE,
    ITEM_SPARK,
    ITEM_SPIKES
};

enum {
    OBJECT_HAZARD,
    OBJECT_PICKUP
};

enum {
    TRIGGER_LAP = 1,
    TRIGGER_LAP_SIGN,
    TRIGGER_LAP_SIGN_END,
    TRIGGER_ENDING
};

enum {
    TIMER_LAP = 1,
    TIMER_PICKUP
};

typedef struct {
    Car *car;
    Anim item;
    Anim message;
    Anim map;
    Anim lights;
    Rect bestTitle;
    Rect best;
    Rect lapTitle;
    Rect lap;
    Rect positionTitle;
    Rect position;
    Rect damageTitle;
    Rect damage;
    Rect speedTitle;
    Rect speed;
    Rect notice;
    char noticeText[64];
    int noticeTime;
    Anim dots[RACE_MAX_CARS];
} Hud;

typedef struct {
    int best;
    int lapTime;
    int position;
    int damage;
    int speed;
    int map;
} HudParts;

typedef struct {
    int x;
    int y;
    int active;
    int car;
    int time;
    float frame;
    int type;
    float speed;
} Item;

typedef struct {
    char *name;
    Sprite *sprite;
    int frames;
    int onTop;
    int drops;
    float dropDelay;
    int solid;
    float spread;
} ItemType;

typedef struct {
    char *name;
    int variants;
    int loop;
    Sound *sound;
} TrickType;

typedef struct {
    float x;
    float y;
    int active;
    int kind;
    int pickup;
    int item;
    Sprite *sprite;
    PathNode *node;
    int car;
} TrackObject;

typedef struct {
    ClipRect area;
    int width;
    int height;
    int halfWidth;
    int halfHeight;
} View;

typedef struct {
    int x;
    int y;
    Rect source;
    Sprite *sprite;
    int used;
    View view;
    int onTop;
} QueuedOverlay;

typedef struct {
    float effects;
    float track;
    float engine;
} Volumes;

typedef struct {
    int x;
    int y;
    int type;
    int unused;
} TrackSoundRecord;

static int race_HandleEvent(Event *event);
static int race_IsPointVisible(int x, int y);
static void race_ApplyForces(Car *car);
static void race_Rotate(float *x, float *y, float sideways, float forward, float angle);
static void race_UpdateCarSound(Car *car, Sound *sound, int id);
static void race_SetSoundPosition(Vector *position, Sound *sound, int id);
static int race_IsCarSoundPlaying(Car *car, int id);
static int race_CanRestartSound(int id, int trick);
static int race_IsLoopedSound(int id, int trick);
static void race_StopCarSound(Car *car, int id);
static int race_HitItem(RaceRay *ray, Item *item, RaceHit *hit);
static void race_GetItemRect(Item *item, Rect *rect);
static int race_HitLine(RaceRay *ray, CollisionLine *line, RaceHit *hit);
static int race_HitObject(RaceRay *ray, TrackObject *object, RaceHit *hit);
static void race_GetObjectRect(TrackObject *object, Rect *rect);
static void race_Begin(RaceSetup *setup);
static void race_SetWind(void);
static void race_LoadData(void);
static Unrounded race_GetHandicap(void);
static void race_HandicapComputerCars(float scale);
static void race_ScaleCars(float scale);
static TrackSounds *race_LoadSounds(char *path);
static int race_LoadItemSprites(void);
static void race_ShowProgress(int percent);
static void race_ShowTrackProgress(int percent);
static void race_Start(void);
static void race_PlaceSecret(void);
static void race_SetView(int x, int y, int width, int height);
static void race_ShowMessage(Hud *hud, char *name, int flags);
static void race_StopMessage(Anim *anim);
static void race_ResetCar(Car *car);
static void race_Repair(Car *car, float amount);
static void race_ResetWheels(Car *car);
static void race_UpdateWheels(Car *car);
static void race_StoreWheels(Car *car);
static void race_SetPickup(Car *car, int pickup);
static Hud *race_GetHud(Car *car);
static void race_ClearItems(void);
static void race_StartTrackSounds(void);
static void race_StartTrackSound(int index);
static void race_ClearObjects(void);
static void race_InitPickup(TrackObject *object, PathNode *node, int pickup);
static TrackObject *race_AllocPickup(void);
static TrackObject *race_AllocObject(void);
static void race_ZoomIn(void);
static void race_ZoomOut(void);
static void race_EnableZoom(void);
static void race_DisableZoom(void);
static void race_ShowWheel(void);
static void race_HideWheel(void);
static void race_HandicapCars(void);
static void race_End(void);
static void race_Unload(void);
static void race_FreeTrack(Track *track);
static void race_FreeTrackSounds(TrackSounds *sounds);
static void race_FreeOverlay(TrackOverlay *overlay);
static void race_FreeCar(Car *car);
static void race_FreeItemSprites(void);
static void race_DestroySurface(Surface *surface);
static void race_HandleAnim(Anim *anim);
static void race_Finish(void);
static int race_CompareDrivers(const void *a, const void *b);
static void race_StopTrackSounds(void);
static void race_StopTrackSound(int index);
static void race_StopAllCarSounds(void);
static void race_ShowResults(void);
static void race_HandleTimer(int time, int timer);
static void race_AddPickup(int pickup);
static void race_Update(void);
static Unrounded race_GetProgress(Driver *driver);
static void race_Draw(void);
static void race_DrawHud(Hud *hud);
static void race_DrawMap(Hud *hud);
static void race_DrawView(Driver *driver);
static void race_DrawItems(int onTop);
static void race_DrawTrack(Surface *surface);
static void race_DrawOverlays(int onTop);
static void race_DrawCars(void);
static void race_DrawObjects(void);
static void race_DrawCar(Car *car);
static void race_ToScreenF(float *x, float *y);
static void race_ScrollTo(Car *car);
static void race_UpdateShift(Car *car, int shift);
static void race_UpdateItems(void);
static void race_UpdateTrackSounds(void);
static void race_ClearOverlayQueue(void);
static void race_QueueOverlays(Rect *rect);
static void race_GetOverlayRect(TrackOverlay *overlay, Rect *rect);
static QueuedOverlay *race_AllocOverlay(void);
static void race_AddHazard(Item *item);
static void race_UpdateCar(Driver *driver);
static void race_UpdateDriverView(Driver *driver);
static void race_DrawTrackMarks(Car *car);
static void race_UpdateRevs(Car *car, int throttle, int gears, int moving, float topSpeed);
static Unrounded race_GetEnginePitch(float revs, int gears, float share, int higherGear);
static void race_UpdateMotion(Car *car);
static void race_UpdateEngine(Car *car);
static void race_TurnLeft(Car *car);
static void race_Steer(Car *car, int direction);
static void race_TurnRight(Car *car);
static void race_GoStraight(Car *car);
static void race_AddItem(int x, int y, int type, int car);
static void race_CheckObjects(Car *car);
static void race_FindSecret(void);
static void race_HitHazard(Car *car, TrackObject *object);
static void race_RemoveObject(TrackObject *object);
static void race_RemovePickup(TrackObject *object);
static void race_UseTrick(Car *car);
static void race_ShowCarMessage(Car *car, char *name);
static ItemType *race_GetTrickItem(int trick);
static void race_UpdateTrick(Car *car);
static void race_ReadControls(Driver *driver);
static void race_UpdateDriver(Driver *driver);
static void race_UpdateTerrain(Car *car);
static int race_MoveCar(Car *car);
static void race_UpdateCarSounds(Car *car);
static void race_UpdateLap(Driver *driver);
static void race_UpdateFrameTime(void);
static void race_DrawWheel(void);
static void race_BalanceDemoCars(void);
static void race_ShowHelp(void);
static void race_HandleKey(int key);
static void race_Pause(void);
static void race_SetPaused(void);
static void race_Resume(void);
static void race_UpdateRunning(void);
static void race_SetRunning(void);

static const int soundRanges[SOUND_TYPES] = {250, 250, 250, 250, 250, 250, 250, 250, 200, 400, 750, 250, 150, 100, 250};
static const HudParts hudParts[HUD_LEVELS] = {
    {1, 1, 1, 1, 1, 1}, {1, 1, 1, 1, 0, 1}, {1, 1, 1, 0, 0, 1}, {0, 0, 1, 0, 0, 1}};
static const ControlSet keyboardControls[RACE_PLAYERS] = {{38, 40, 37, 39, 17, 16, 1}, {84, 71, 70, 72, 65, 90, 1}};
static const ControlSet joystickControls[RACE_PLAYERS] = {{12, 13, 10, 11, 1, 2, 2}, {12, 13, 10, 11, 1, 2, 3}};
static char *carSoundNames[CAR_SAMPLES] = {NULL, "crashcar", "pickup", NULL, "spikehit", "brake", "teleport"};
static char *trackSoundNames[RACE_TRACK_SOUND_TYPES] = {"speaker", "crowd", "pitstop", "police", "water"};
static char *crashSoundNames[CRASH_SAMPLES] = {"crash1", "crash2", "crash3"};
static char *skidSoundNames[SKID_SAMPLES] = {"loopskid1", "loopskid2"};
float RACE_zoom = 0.85f;
float RACE_frameTime = 1.0f;
static Anim splitAnim = {"split", 0, 1, 0, 0, 0, 318};
static Terrain defaultTerrain = {1.0f, 1.0f, 1.0f};
static ItemType itemTypes[ITEM_TYPES] = {{"crashanim", NULL, 10, 1, 1, 0.0f, 0, 1.0f},
    {"damageanim", NULL, 13, 1, 0, 0.1f, 0, 0.25f}, {"oilanim", NULL, 4, 0, 1, 0.0f, 0, 1.0f},
    {"smokeanim", NULL, 11, 1, 100, 0.05f, 1, 0.5f}, {"sparkanim", NULL, 5, 1, 1, 0.0f, 0, 1.0f},
    {"spikeanim", NULL, 5, 0, 4, 0.1f, 0, 1.0f}};
static RaceSetup demoSetup = {
    "flaaklypa", {"tempo", "rapido", "white", "no5"}, 3, 4, RACE_SINGLE, 0, 1800000, {{{{1}}}}};
static TrickType trickTypes[TRICK_TYPES] = {{NULL}, {"oil", 1, 1}, {"spike", 1}, {"smoke", 1, 1}};
static Hud huds[HUD_COUNT] = {
    {NULL, {"", 0, 1, 1, 0, 0, 588, 428}, {"", 1, 1, 1, 0, 0, 2, 362}, {"", 0, 1, 1, 0, 0, 2, 386},
        {"count", 1, 1, 1, 0, 0, 262, 182}, {2, 2, 112, 21}, {2, 21, 112, 45}, {2, 45, 112, 64}, {2, 64, 112, 88},
        {538, 2, 638, 21}, {538, 21, 638, 53}, {538, 53, 638, 72}, {538, 72, 638, 96}, {538, 96, 638, 115},
        {538, 115, 638, 139}, {2, 2, 638, 66}},
    {NULL, {"", 0, 1, 1, 0, 0, 266, 428}, {"", 1, 1, 1, 0, 0, 2, 362}, {"", 0, 1, 1, 0, 0, 2, 386},
        {"count", 1, 1, 1, 0, 0, 101, 182}, {2, 2, 112, 21}, {2, 21, 112, 45}, {2, 45, 112, 64}, {2, 64, 112, 88},
        {216, 2, 316, 21}, {216, 21, 316, 53}, {216, 53, 316, 72}, {216, 72, 316, 96}, {216, 96, 316, 115},
        {216, 115, 316, 139}, {2, 2, 316, 66}},
    {NULL, {"", 0, 1, 1, 0, 0, 324, 428}, {"", 1, 1, 1, 0, 0, 466, 362}, {"", 0, 1, 1, 0, 0, 495, 386},
        {"count", 1, 1, 1, 0, 0, 423, 182}, {324, 2, 434, 21}, {324, 21, 434, 45}, {324, 45, 434, 64},
        {324, 64, 434, 88}, {538, 2, 638, 21}, {538, 21, 638, 53}, {538, 53, 638, 72}, {538, 72, 638, 96},
        {538, 96, 638, 115}, {538, 115, 638, 139}, {324, 2, 638, 66}}};
static char *driverNames[10] = {"race:DRIVER1", "race:DRIVER2", "race:DRIVER3", "race:DRIVER4", "race:DRIVER5",
    "race:DRIVER6", "race:DRIVER7", "race:DRIVER8", "race:DRIVER9", "race:DRIVER10"};

Scene RACE_scene = {
    SCENE_RACE, "racing", "racemenu", "race:SCENENAME", NULL, {0, 0, VIEW_WIDTH, VIEW_HEIGHT}, race_HandleEvent, 0};

static Font smallFont;
static Sound *crashSamples[CRASH_SAMPLES];
static int raceState;
static int demo;
static Sprite *slotSprites[SLOT_SPRITES];
static Anim pauseLabel;
static Sprite *pickupSprites[PICKUP_SPRITES];
static int secretFound;
static Sprite *wheelSprite;
Track *RACE_track;
static int windX;
static int windY;
static Item items[MAX_ITEMS];
static Driver *viewDriver;
static Surface *carSurface;
static Surface *shadowSurface;
Driver RACE_drivers[RACE_MAX_CARS];
static int helpFrames;
static Font largeFont;
static TrackObject objects[MAX_OBJECTS];
RaceSetup *RACE_setup;
static int startTime;
static View view;
static Timer *raceTimer;
static int turboBoost;
static int paused;
static Point playerScreen;
static Sound *carSamples[CAR_SAMPLES];
static Font mediumFont;
static Sound *skidSamples[SKID_SAMPLES];
static Driver *sortedDrivers[RACE_MAX_CARS];
static Volumes volumes;
static int trackMarkWidth;
static int lastFrameTime;
static int hudLevel;
static int pickupCount;
static Progress *progress;
static int lastHudTime;
static int blinkTime;
static float wheelPhase;
static int keyRepeatTime;
static QueuedOverlay overlayQueue[MAX_OVERLAYS];

void RACE_FormatTime(char *text, unsigned int time)
{
    unsigned int minutes = time / 1000 / 60;

    if ((int)minutes < 100)
        sprintf(text, "%d'%02d\"%02d", minutes, time / 1000 % 60, time / 10 % 100);
    else
        strcpy(text, "99'99\"99");
}

static void race_ToScreen(Point *point)
{
    point->x += view.area.left - RACE_track->scrollX;
    point->y += view.area.top - RACE_track->scrollY;
}

int RACE_IsOnScreen(Car *car)
{
    if (RACE_setup->mode == RACE_DEMO)
        return 0;
    return race_IsPointVisible(ROUNDF(car->position.x), ROUNDF(car->position.y));
}

static int race_IsPointVisible(int x, int y)
{
    Rect screen;
    Point point;

    screen.left = view.area.left;
    screen.top = view.area.top;
    screen.right = view.area.right;
    screen.bottom = view.area.bottom;
    point.x = x;
    point.y = y;
    race_ToScreen(&point);
    return RECT_Contains(point.x, point.y, &screen);
}

void RACE_SanitizeCar(Car *car)
{
    if (_isnan(car->thrust) || fabs(car->thrust) < 1.0)
        car->thrust = 0.0f;
    if (_isnan(car->velocity.x) || fabs(car->velocity.x) < 1.0)
        car->velocity.x = 0.0f;
    if (_isnan(car->velocity.y) || fabs(car->velocity.y) < 1.0)
        car->velocity.y = 0.0f;
    if (_isnan(car->spin) || fabs(car->spin) < 0.01f)
        car->spin = 0.0f;
    if (_isnan(car->push.x) || fabs(car->push.x) < 1.0)
        car->push.x = 0.0f;
    if (_isnan(car->push.y) || fabs(car->push.y) < 1.0)
        car->push.y = 0.0f;
}

void RACE_SoundHorn(Car *car)
{
    RACE_PlayCarSound(car, CAR_SOUND_HORN);
}

void RACE_Accelerate(Car *car)
{
    if (raceState == STATE_FINISHED) {
        RACE_Coast(car);
        return;
    }
    car->reversing = 0;
    if (car->speed >= 0.0f)
        car->thrust = car->acceleration;
    else
        car->thrust = car->braking;
    race_StopCarSound(car, CAR_SOUND_BRAKE);
    car->thrust *= MIN((Unrounded)car->terrain->friction * car->grip, 1.0f);
    race_ApplyForces(car);
}

static void race_ApplyForces(Car *car)
{
    float forward, side, pushSide, pushForward;
    Unrounded grip;

    race_Rotate(&side, &forward, car->velocity.x, car->velocity.y, car->angle);
    race_Rotate(&pushSide, &pushForward, car->push.x, car->push.y, car->angle);
    forward += car->thrust * RACE_frameTime;
    grip = car->terrain->friction * car->grip;
    if (grip != 0.0f) {
        car->skidding = car->shiftDelay == 0.0f && fabs(pushSide + side) <= grip * 125.0f ? 0 : 1;
    } else {
        car->skidding = 0;
    }
    if (side < 0.0f)
        side = MIN(RACE_frameTime * grip * 1000.0f + side, 0.0f);
    else if (side > 0.0f)
        side = MAX(side - RACE_frameTime * grip * 1000.0f, 0.0f);
    if (pushSide < 0.0f)
        pushSide = MIN(RACE_frameTime * grip * 1000.0f + pushSide, 0.0f);
    else if (pushSide > 0.0f)
        pushSide = MAX(pushSide - RACE_frameTime * grip * 1000.0f, 0.0f);
    if (pushForward < 0.0f)
        pushForward = MIN(grip * RACE_frameTime * 500.0f + pushForward, 0.0f);
    else if (pushForward > 0.0f)
        pushForward = MAX(pushForward - grip * RACE_frameTime * 500.0f, 0.0f);
    if (forward > 0.0f) {
        float limit = (float)sqrt(car->topSpeed * car->topSpeed - side * side);

        if (_isnan(limit))
            forward = 0.0f;
        else
            forward = MIN(forward, limit);
    } else if (forward < 0.0f) {
        float limit = -(float)sqrt(car->reverseSpeed * car->reverseSpeed - side * side);

        if (_isnan(limit))
            forward = 0.0f;
        else
            forward = MAX(forward, limit);
    }
    race_Rotate(&car->velocity.x, &car->velocity.y, side, forward, -car->angle);
    race_Rotate(&car->push.x, &car->push.y, pushSide, pushForward, -car->angle);
}

static void race_Rotate(float *x, float *y, float sideways, float forward, float angle)
{
    if (x)
        *x = (Unrounded)cos(angle) * sideways - (Unrounded)sin(angle) * forward;
    if (y)
        *y = (Unrounded)sin(angle) * sideways + (Unrounded)cos(angle) * forward;
}

void RACE_Brake(Car *car)
{
    if (car->finished && !car->computer) {
        RACE_Coast(car);
        return;
    }
    if (car->speed <= 0.0f) {
        race_StopCarSound(car, CAR_SOUND_BRAKE);
        car->thrust = car->reverseAcceleration;
        car->reversing = 1;
    } else {
        if (!car->computer)
            RACE_PlayCarSound(car, CAR_SOUND_BRAKE);
        car->thrust = -car->braking;
    }
    car->thrust *= MIN((Unrounded)car->terrain->friction * car->grip, 1.0f);
    race_ApplyForces(car);
}

void RACE_Coast(Car *car)
{
    float friction = car->terrain->friction * car->grip * 500.0f;

    if (car->speed > 0.0f) {
        if (car->speed < friction)
            car->thrust = -car->speed;
        else
            car->thrust = -friction;
    } else if (car->speed < 0.0f) {
        car->thrust = MIN(-car->speed, friction);
    } else {
        car->thrust = 0.0f;
    }
    race_StopCarSound(car, CAR_SOUND_BRAKE);
    race_ApplyForces(car);
}

void RACE_AddDamage(Car *car, float amount)
{
    Unrounded damage;
    int image;

    car->damage = damage = car->damage + amount * car->shield;
    car->damage = damage = CLAMP(damage, 0.0f, 1.0f);
    image = (int)(damage * 4.0f);
    image = MIN(image, 3);
    car->sprite = car->images[image];
    car->redraw = 1;
    car->damageScale = 1.0f - damage * 0.5f;
}

int RACE_CanRepair(Car *car)
{
    return car->damage > 0.1 && car->pathLap < RACE_setup->laps;
}

void RACE_PlayCarSound(Car *car, CarSound id)
{
    Sound *sound;

    if (race_IsCarSoundPlaying(car, id)) {
        if (!race_CanRestartSound(id, car->trick))
            return;
        race_StopCarSound(car, id);
    }
    switch (id) {
    case CAR_SOUND_BUMP:
    case CAR_SOUND_PICKUP:
    case CAR_SOUND_SPIKE:
    case CAR_SOUND_BRAKE:
    case CAR_SOUND_TELEPORT:
        sound = &car->sounds[id];
        break;
    case CAR_SOUND_CRASH:
        if (car->sounds[CAR_SOUND_CRASH].buffer)
            SOUND_Release(&car->sounds[CAR_SOUND_CRASH]);
        sound = &car->sounds[CAR_SOUND_CRASH];
        SOUND_Duplicate(sound, crashSamples[EVENT_Random(CRASH_SAMPLES)]);
        break;
    case CAR_SOUND_SKID:
        if (car->sounds[CAR_SOUND_SKID].buffer)
            SOUND_Release(&car->sounds[CAR_SOUND_SKID]);
        sound = &car->sounds[CAR_SOUND_SKID];
        SOUND_Duplicate(sound, skidSamples[EVENT_Random(SKID_SAMPLES)]);
        break;
    case CAR_SOUND_TRICK:
        if (car->sounds[CAR_SOUND_TRICK].buffer)
            SOUND_Release(&car->sounds[CAR_SOUND_TRICK]);
        sound = &car->sounds[CAR_SOUND_TRICK];
        SOUND_Duplicate(sound, trickTypes[car->trick].sound);
        break;
    case CAR_SOUND_HORN:
        sound = car->hornSample;
        break;
    case CAR_SOUND_ENGINE:
        sound = car->engineSample;
        break;
    }
    race_UpdateCarSound(car, sound, id);
    SOUND_Play(sound, race_IsLoopedSound(id, car->trick));
}

static void race_UpdateCarSound(Car *car, Sound *sound, int id)
{
    Vector position = car->position;

    race_SetSoundPosition(&position, sound, id);
}

static void race_SetSoundPosition(Vector *position, Sound *sound, int id)
{
    float distance = 1.0f;
    float offset = 0.0f;
    float volume, pan, master;
    int i, range;

    if (RACE_setup->mode == RACE_SPLIT_SCREEN) {
        if (!(position->x == RACE_drivers[0].car->position.x && position->y == RACE_drivers[0].car->position.y)
            && !(position->x == RACE_drivers[1].car->position.x && position->y == RACE_drivers[1].car->position.y)) {
            distance = FLT_MAX;
            offset = FLT_MAX;
            for (i = 0; i < RACE_PLAYERS; i++) {
                Car *car = RACE_drivers[i].car;
                float y = position->y - car->position.y;
                Unrounded x = position->x - car->position.x;
                float length = (float)sqrt(x * x + y * y);

                if (length < distance)
                    distance = length;
                if (fabs(x) < fabs(offset))
                    offset = x;
            }
        }
    } else if (!(position->x == RACE_drivers[0].car->position.x && position->y == RACE_drivers[0].car->position.y)) {
        Unrounded y = position->y - RACE_drivers[0].car->position.y;
        Unrounded x = position->x - RACE_drivers[0].car->position.x;

        distance = (float)sqrt(x * x + y * y);
        offset = x;
    }
    range = soundRanges[id];
    volume = (distance < range ? 1.0f : range / distance) * 100.0f;
    if (fabs(offset) < 250.0)
        pan = 0.0f;
    else
        pan = (float)(1.0 - 250.0 / fabs(offset));
    master = MUSIC_GetVolume(MUSIC_PROFILE, MUSIC_SOUND);
    if (distance > 1.0f)
        volume *= 0.85f;
    if (id >= TRACK_SOUND_ID)
        SOUND_SetVolume(sound, -(int)(MUSIC_GetVolume(MUSIC_SCENE, MUSIC_SPEECH) * volumes.track * master * volume));
    else if (id >= CAR_SOUND_ENGINE)
        SOUND_SetVolume(sound,
            -(int)(MUSIC_GetVolume(MUSIC_SCENE, MUSIC_BACKGROUND) * volumes.engine * master * volume));
    else if (id >= 0)
        SOUND_SetVolume(sound, -(int)(MUSIC_GetVolume(MUSIC_SCENE, MUSIC_SOUND) * volumes.effects * master * volume));
    else
        SOUND_SetVolume(sound, -(int)volume);
    SOUND_SetPan(sound, (offset < 0.0f ? -1.0f : 1.0f) * pan);
}

static int race_IsCarSoundPlaying(Car *car, int id)
{
    switch (id) {
    case CAR_SOUND_CRASH:
    case CAR_SOUND_BUMP:
    case CAR_SOUND_PICKUP:
    case CAR_SOUND_SKID:
    case CAR_SOUND_SPIKE:
    case CAR_SOUND_BRAKE:
    case CAR_SOUND_TELEPORT:
    case CAR_SOUND_TRICK:
        if (car->sounds[id].buffer && SOUND_IsPlaying(&car->sounds[id]))
            return 1;
        break;
    case CAR_SOUND_HORN:
        return SOUND_IsPlaying(car->hornSample);
    case CAR_SOUND_ENGINE:
        return SOUND_IsPlaying(car->engineSample);
    }
    return 0;
}

static int race_CanRestartSound(int id, int trick)
{
    if (id >= CAR_SOUND_CRASH && id <= CAR_SOUND_BUMP)
        return 0;
    return !race_IsLoopedSound(id, trick);
}

static int race_IsLoopedSound(int id, int trick)
{
    switch (id) {
    case CAR_SOUND_SKID:
    case CAR_SOUND_BRAKE:
    case CAR_SOUND_HORN:
    case CAR_SOUND_ENGINE:
        return 1;
    case CAR_SOUND_TRICK:
        return trickTypes[trick].loop;
    case CAR_SOUND_CRASH:
    case CAR_SOUND_BUMP:
    case CAR_SOUND_PICKUP:
    case CAR_SOUND_SPIKE:
    case CAR_SOUND_TELEPORT:
        return 0;
    }
    return 0;
}

static void race_StopCarSound(Car *car, int id)
{
    if (!race_IsCarSoundPlaying(car, id))
        return;
    switch (id) {
    case CAR_SOUND_CRASH:
    case CAR_SOUND_BUMP:
    case CAR_SOUND_PICKUP:
    case CAR_SOUND_SKID:
    case CAR_SOUND_SPIKE:
    case CAR_SOUND_BRAKE:
    case CAR_SOUND_TELEPORT:
    case CAR_SOUND_TRICK:
        if (car->sounds[id].buffer)
            SOUND_Stop(&car->sounds[id]);
        break;
    case CAR_SOUND_HORN:
        SOUND_Stop(car->hornSample);
        break;
    case CAR_SOUND_ENGINE:
        SOUND_Stop(car->engineSample);
        break;
    }
}

static int race_IsCatchingUp(int number, int other)
{
    Car *first = NULL;
    Car *second = NULL;
    int i;

    for (i = 0; i < RACE_setup->carCount; i++) {
        Car *car = RACE_drivers[i].car;

        if (car->number == number)
            first = car;
        else if (car->number == other)
            second = car;
    }
    if (first && second) {
        Vector a = first->velocity;
        Vector b = second->velocity;

        COL_Normalize(&a);
        COL_Normalize(&b);
        if (a.x * b.x + a.y * b.y >= 0.5 && first->speed > second->speed)
            return 1;
    }
    return 0;
}

int RACE_CastRay(RaceRay *ray, RaceHit *hit)
{
    RaceHit candidate;
    int i;

    hit->distance = 1.0f;
    hit->type = RACE_HIT_NONE;
    if (ray->walls) {
        for (i = 0; i < RACE_track->collision->count; i++) {
            CollisionLine *line = &RACE_track->collision->lines[i];

            if (race_HitLine(ray, line, &candidate) && candidate.distance < hit->distance) {
                if (line->id < 1) {
                    *hit = candidate;
                } else if (race_IsCatchingUp(ray->car, line->id)) {
                    *hit = candidate;
                    hit->distance *= 0.25f;
                }
            }
        }
    }
    if (ray->pickups) {
        for (i = 0; i < MAX_OBJECTS; i++) {
            if (race_HitObject(ray, &objects[i], &candidate) && candidate.distance < hit->distance)
                *hit = candidate;
        }
    }
    if (ray->hazards) {
        for (i = 0; i < MAX_ITEMS; i++) {
            if (race_HitItem(ray, &items[i], &candidate) && candidate.distance < hit->distance)
                *hit = candidate;
        }
    }
    return hit->type != RACE_HIT_NONE;
}

static int race_HitItem(RaceRay *ray, Item *item, RaceHit *hit)
{
    CollisionLine path = {ray->fromX, ray->fromY, ray->toX, ray->toY, 0, ray->car};

    if (item->active && ray->car != item->car && itemTypes[item->type].solid) {
        Rect area;
        Point center;

        race_GetItemRect(item, &area);
        center.x = (area.right - area.left) / 2 + item->x;
        center.y = (area.bottom - area.top) / 2 + item->y;
        if (COL_LineHitsRect(&path, &area)) {
            Unrounded y = center.y - path.y0;
            Unrounded x = center.x - path.x0;

            hit->distance = (Unrounded)sqrt(x * x + y * y) / ray->range;
            hit->x = center.x;
            hit->car = 0;
            hit->y = center.y;
            hit->type = RACE_HIT_HAZARD;
            return 1;
        }
    }
    return 0;
}

static void race_GetItemRect(Item *item, Rect *rect)
{
    ItemType *type = &itemTypes[item->type];

    rect->left = item->x;
    rect->top = item->y;
    rect->right = type->sprite->width / type->frames + item->x;
    rect->bottom = type->sprite->height + item->y;
}

static int race_HitLine(RaceRay *ray, CollisionLine *line, RaceHit *hit)
{
    CollisionLine path = {ray->fromX, ray->fromY, ray->toX, ray->toY, 0, ray->car};
    Point point;

    if (ray->car != line->id && line->type < 0) {
        Rect pathRect, lineRect;

        COL_GetLineRect(&path, &pathRect);
        COL_GetLineRect(line, &lineRect);
        if (COL_RectsOverlap(&pathRect, &lineRect) && COL_IntersectLines(&path, line, &point)) {
            Unrounded y = point.y - path.y0;
            Unrounded x = point.x - path.x0;

            hit->distance = (Unrounded)sqrt(x * x + y * y) / ray->range;
            hit->car = line->id;
            switch (line->type) {
            case LINE_CAR:
                hit->type = RACE_HIT_CAR;
                hit->x = (int)line->car->position.x;
                hit->y = (int)line->car->position.y;
                break;
            case LINE_BORDER:
            case LINE_WALL:
                hit->type = RACE_HIT_WALL;
                hit->x = point.x;
                hit->y = point.y;
                break;
            }
            return 1;
        }
    }
    return 0;
}

static int race_HitObject(RaceRay *ray, TrackObject *object, RaceHit *hit)
{
    CollisionLine path = {ray->fromX, ray->fromY, ray->toX, ray->toY, 0, ray->car};

    if (object->active && object->pickup != PICKUP_SECRET) {
        Rect area;
        Point center;

        race_GetObjectRect(object, &area);
        center.x = (area.right - area.left) / 2 + (int)object->x;
        center.y = (area.bottom - area.top) / 2 + (int)object->y;
        if (COL_LineHitsRect(&path, &area)) {
            Unrounded y = center.y - path.y0;
            Unrounded x = center.x - path.x0;

            hit->distance = (Unrounded)sqrt(x * x + y * y) / ray->range;
            hit->car = 0;
            hit->x = center.x;
            hit->y = center.y;
            hit->type = object->kind == OBJECT_PICKUP ? RACE_HIT_PICKUP : RACE_HIT_HAZARD;
            return 1;
        }
    }
    return 0;
}

static void race_GetObjectRect(TrackObject *object, Rect *rect)
{
    if (object->sprite) {
        rect->left = (int)object->x;
        rect->top = (int)object->y;
        rect->right = (int)(object->sprite->width + object->x);
        rect->bottom = (int)(object->sprite->height + object->y);
    } else {
        ItemType *type = &itemTypes[object->item];

        rect->left = (int)object->x;
        rect->top = (int)object->y;
        rect->right = (int)(type->sprite->width / type->frames + object->x);
        rect->bottom = (int)(type->sprite->height + object->y);
    }
}

static int race_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        race_Begin((RaceSetup *)event->data);
        break;
    case EVENT_END_SCENE:
        race_End();
        break;
    case EVENT_ANIM_FINISHED:
        race_HandleAnim((Anim *)event->data);
        break;
    case EVENT_TIMER:
        race_HandleTimer(event->position, (int)event->data);
        break;
    case EVENT_TICK:
        race_Update();
        break;
    case EVENT_FRAME_DRAWN:
        race_ShowHelp();
        break;
    case EVENT_KEY_PRESS:
        race_HandleKey(event->position);
        if (event->position == VK_ESCAPE || event->position == VK_TAB)
            return 1;
        break;
    case EVENT_DIALOG_OPEN:
        race_Pause();
        break;
    case EVENT_DIALOG_CLOSE:
        race_Resume();
        break;
    }
    return 0;
}

static void race_Begin(RaceSetup *setup)
{
    MUSIC_Stop();
    DRAW_InitBlending();
    volumes.track = 0.75f;
    volumes.effects = 0.75f;
    volumes.engine = 0.75f;
    PROFILE_GetData("racing", RACE_SECTION_ID, &volumes, sizeof(volumes));
    helpFrames = 0;
    RACE_setup = setup;
    demo = 0;
    if (!setup) {
        RACE_setup = &demoSetup;
        demo = 1;
        demoSetup.controls[0].selected = 0;
        RACE_SetDefaultControls(&demoSetup.controls[0].sets[0], 0, JOYSTICK_KEYBOARD);
    }
    turboBoost = 0;
    DRAW_SetMode(VIEW_WIDTH, VIEW_HEIGHT);
    EVENT_SetCursor(CURSOR_none);
    raceTimer = NULL;
    race_LoadData();
    race_SetWind();
    race_Start();
    turboBoost = 1200;
    CHEAT_Add("MONSTERTRUCK", race_ZoomIn, NULL, 1);
    CHEAT_Add("MICROMACHINES", race_ZoomOut, NULL, 1);
    CHEAT_Add("SARA", race_EnableZoom, NULL, 1);
    CHEAT_Add("CHRIS", race_DisableZoom, NULL, 1);
}

static void race_SetWind(void)
{
    Unrounded angle = rand() * 0.00019175345f;

    windX = (int)(cos(angle) * 75.0);
    windY = (int)(sin(angle) * 75.0);
}

static void race_LoadData(void)
{
    char path[1024];
    HiscoreTable table;
    int i, x, y, height;

    SCENE_Draw();
    WINDRAW_Flip();
    race_ShowProgress(0);
    CONFIG_SetUserString(GAME_raceKey, "00031D827188CC6F000154B3");
    memset(&table, 0, sizeof(table));
    PROFILE_GetSectionHiscores(RACE_setup->lapLevel, &table);
    if (table.count)
        RACE_setup->bestLap = table.entries[0].score;
    else
        RACE_setup->bestLap = RACE_NO_TIME;
    race_ShowProgress(2);
    BITFONT_Load(&smallFont, "arial_12_");
    BITFONT_Load(&mediumFont, "arial_16_b");
    BITFONT_Load(&largeFont, "arial_20_b");
    race_ShowProgress(4);
    for (i = 0; i < PICKUP_SPRITES; i++) {
        pickupSprites[i] = SCENE_LoadSprite(PATH_Format("pickup%d", i + 1));
        slotSprites[i] = SCENE_LoadSprite(PATH_Format("slot%d", i));
        race_ShowProgress(i * 6 / PICKUP_SPRITES + 4);
    }
    race_LoadItemSprites();
    race_ShowProgress(10);
    for (i = 0; i < CAR_SAMPLES; i++) {
        if (carSoundNames[i])
            carSamples[i] = SCENE_LoadSound(carSoundNames[i]);
        else
            carSamples[i] = NULL;
        race_ShowProgress(i * 5 / CAR_SAMPLES + 10);
    }
    for (i = 0; i < CRASH_SAMPLES; i++) {
        crashSamples[i] = SCENE_LoadSound(crashSoundNames[i]);
        race_ShowProgress(i * 5 / CRASH_SAMPLES + 15);
    }
    for (i = 0; i < SKID_SAMPLES; i++) {
        skidSamples[i] = SCENE_LoadSound(skidSoundNames[i]);
        race_ShowProgress(i * 5 / SKID_SAMPLES + 20);
    }
    for (i = 0; i < TRICK_TYPES; i++) {
        if (trickTypes[i].name)
            trickTypes[i].sound =
                SCENE_LoadSound(PATH_Format("%s%d", trickTypes[i].name, EVENT_Random(trickTypes[i].variants) + 1));
        race_ShowProgress((i + 5) / TRICK_TYPES + 25);
    }
    race_ShowProgress(30);
    sprintf(path, "%s/racing/tracks/%s", PATH_resources, RACE_setup->track);
    if (!RACE_LoadTrack(path)) {
        DEBUG_Warning("race_LoadData: race_LoadTrack failed.");
        return;
    }
    BITMAP_InitShading(RACE_track->image);
    race_ShowProgress(80);
    memset(RACE_drivers, 0, sizeof(RACE_drivers));
    for (i = 0; i < RACE_setup->carCount; i++) {
        int computer = 1;
        Car *car;

        if (RACE_setup->mode == RACE_SINGLE)
            computer = i != 0;
        else if (RACE_setup->mode == RACE_SPLIT_SCREEN)
            computer = i >= RACE_PLAYERS;
        sprintf(path, "%s/racing/cars/%s", PATH_resources, RACE_setup->cars[i]);
        car = RACE_LoadCar(path, computer);
        if (!car) {
            DEBUG_Warning("race_LoadData: race_LoadCar failed.");
            return;
        }
        if (RACE_setup->mode == RACE_SINGLE && i == 0)
            car->name = PROFILE_GetName();
        COL_AddFixedCarLines(RACE_track, car);
        RACE_drivers[i].car = car;
        RACE_drivers[i].number = i;
        sortedDrivers[i] = &RACE_drivers[i];
        race_ShowProgress(ANIMSEQ_Divide(i * 10, RACE_setup->carCount) + 80);
    }
    x = 0;
    y = 0;
    height = 0;
    for (i = 0; i < RACE_setup->carCount; i++) {
        Car *car = RACE_drivers[i].car;

        car->texture.u = (float)x;
        car->texture.v = (float)y;
        car->texture.halfWidth = car->sprite->width * 0.5f;
        car->texture.halfHeight = car->sprite->height * 0.5f;
        car->texture.width = (float)car->sprite->width;
        car->texture.height = (float)car->sprite->height;
        car->redraw = 0;
        height = MAX(height, car->sprite->height + y);
        if (i < RACE_setup->carCount - 1) {
            x += car->sprite->width;
            if (x + RACE_drivers[i + 1].car->sprite->width >= CAR_ATLAS_WIDTH) {
                x = 0;
                y = height;
            }
        }
    }
    carSurface = DRAW_CreateSurface(CAR_ATLAS_WIDTH, height);
    WINDRAW_FillRect(carSurface, NULL, WINDRAW_GetCompatibleColor(carSurface, 0xff00));
    WINDRAW_SetColorKey(carSurface, WINDRAW_GetPixel(carSurface, 0, 0));
    shadowSurface = DRAW_CreateSurface(CAR_ATLAS_WIDTH, height);
    WINDRAW_FillRect(shadowSurface, NULL, WINDRAW_GetCompatibleColor(shadowSurface, 0xff00));
    WINDRAW_SetColorKey(carSurface, WINDRAW_GetPixel(shadowSurface, 0, 0));
    for (i = 0; i < RACE_setup->carCount; i++) {
        x = (int)RACE_drivers[i].car->texture.u;
        y = (int)RACE_drivers[i].car->texture.v;
        WINDRAW_Blt(carSurface, x, y, RACE_drivers[i].car->sprite->surface, NULL, 0);
        WINDRAW_Blt(shadowSurface, x, y, RACE_drivers[i].car->shadow->surface, NULL, 0);
    }
    race_ShowProgress(90);
    for (i = 0; i < HUD_COUNT; i++) {
        huds[i].map.surface = NULL;
        huds[i].item.surface = NULL;
    }
    if (RACE_setup->mode == RACE_SPLIT_SCREEN) {
        huds[1].car = RACE_drivers[1].car;
        huds[2].car = RACE_drivers[0].car;
    } else {
        huds[0].car = RACE_drivers[0].car;
    }
    for (i = 0; i < HUD_COUNT; i++) {
        Hud *hud = &huds[i];

        if (hud->car) {
            int j;

            hud->map.surface = RACE_track->map;
            SCENE_AddAnim(&hud->map, -1, -1, 1);
            for (j = 0; j < RACE_setup->carCount; j++) {
                hud->dots[j].visible = 1;
                if (hud->car == RACE_drivers[j].car)
                    strcpy(hud->dots[j].name, "playerdot");
                else
                    strcpy(hud->dots[j].name, "cardot");
                SCENE_AddAnim(&hud->dots[j], 0, 0, 2);
            }
        }
    }
    race_HandicapComputerCars(race_GetHandicap());
    race_ScaleCars(RACE_track->speed);
    race_ShowProgress(100);
    SCENE_SetBackdrop(NULL);
    if (RACE_setup->mode == RACE_SPLIT_SCREEN)
        SCENE_AddAnim(&splitAnim, -1, -1, 0);
    PATH_ZoomCars();
}

static Unrounded race_GetHandicap(void)
{
    Unrounded level = 1.0f;

    switch (RACE_setup->mode) {
    case RACE_SINGLE:
        level = RACE_drivers[0].car->difficulty;
        break;
    case RACE_DEMO:
        return 1.1f;
    case RACE_SPLIT_SCREEN:
        level = (RACE_drivers[1].car->difficulty + RACE_drivers[0].car->difficulty) * 0.5f;
        break;
    }
    return MAX(RACE_track->difficulty - level, 0.0f) + 1.0f;
}

static void race_HandicapComputerCars(float scale)
{
    int i;

    for (i = 0; i < RACE_setup->carCount; i++) {
        Car *car = RACE_drivers[i].car;

        if (car->computer) {
            car->baseAcceleration *= scale;
            car->baseTopSpeed *= scale;
            car->braking *= scale;
            car->turning *= scale;
            car->grip *= scale * scale * scale;
            car->mass *= scale;
        }
    }
}

static void race_ScaleCars(float scale)
{
    int i;

    for (i = 0; i < RACE_setup->carCount; i++) {
        Car *car = RACE_drivers[i].car;

        car->baseAcceleration *= scale;
        car->baseTopSpeed *= scale;
    }
}

int RACE_LoadTrack(char *path)
{
    SurfaceDesc desc;
    char section[16];
    char name[1024];
    char file[1024];
    char source[1024];
    Ini *ini;
    int i;

    race_ShowTrackProgress(0);
    RACE_track = malloc(sizeof(Track));
    if (!RACE_track) {
        DEBUG_Warning("RACE_LoadTrack:\nUnable to allocate memory for track!");
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    memset(RACE_track, 0, sizeof(Track));
    race_ShowTrackProgress(5);
    sprintf(name, "%s/track.ini", path);
    ini = INI_Load(name);
    INI_SetSection(ini, "track");
    race_ShowTrackProgress(10);
    RACE_track->id = INI_GetInt(ini, ini->section, "id", -1);
    RACE_track->award = INI_GetInt(ini, ini->section, "award", -1);
    if (GAME_isOriginal && RACE_track->id > 0 && RACE_track->id < RACE_ORIGINAL_TRACKS)
        RACE_track->award = RACE_track->id;
    RACE_track->difficulty = INI_GetFloat(ini, ini->section, "difficulty", 1.0f);
    RACE_track->speed = INI_GetFloat(ini, ini->section, "speed", 1.0f);
    INI_CopyString(ini, ini->section, "track", name, "");
    sprintf(file, "%s/%s", path, name);
    RACE_track->cleanImage = DRAW_LoadBitmap(file, MEMORY_SYSTEM);
    if (!RACE_track->cleanImage) {
        DEBUG_Warning("RACE_LoadTrack:\nUnable to load track bitmap!");
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
    }
    race_ShowTrackProgress(25);
    DRAW_GetSurfaceDesc(RACE_track->cleanImage, &desc);
    RACE_track->width = desc.width;
    RACE_track->height = desc.height;
    if (RACE_track->videoImage) {
        WINDRAW_Blt(RACE_track->videoImage, 0, 0, RACE_track->cleanImage, NULL, 0);
        RACE_track->image = RACE_track->videoImage;
    } else {
        RACE_track->image = RACE_track->cleanImage;
    }
    for (i = 0; i < RACE_MAX_CARS; i++) {
        sprintf(name, "startx%d", i + 1);
        RACE_track->startX[i] = INI_GetInt(ini, ini->section, name, 0);
        sprintf(name, "starty%d", i + 1);
        RACE_track->startY[i] = INI_GetInt(ini, ini->section, name, 0);
    }
    RACE_track->startAngle = INI_GetFloat(ini, ini->section, "startAngle", 0.0f) * 0.017453292f;
    race_ShowTrackProgress(30);
    INI_CopyString(ini, ini->section, "terrain", name, "");
    sprintf(file, "%s/%s", path, name);
    RACE_track->terrainMap = UTILS_LoadBitmap(file);
    if (!RACE_track->terrainMap) {
        DEBUG_Warning("RACE_LoadTrack:\nUnable to load terrain map!");
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
    }
    race_ShowTrackProgress(40);
    for (i = 0; i < RACE_TERRAINS; i++) {
        sprintf(section, "terrain%d", i);
        RACE_track->terrains[i].friction = INI_GetFloat(ini, section, "friction", defaultTerrain.friction);
        RACE_track->terrains[i].pitch = INI_GetFloat(ini, section, "pitch", defaultTerrain.pitch);
        RACE_track->terrains[i].volume = INI_GetFloat(ini, section, "volume", defaultTerrain.volume);
        RACE_track->terrains[i].repair = INI_GetFloat(ini, section, "repair", defaultTerrain.repair);
    }
    race_ShowTrackProgress(45);
    INI_CopyString(ini, ini->section, "map", name, "");
    sprintf(file, "%s/%s", path, name);
    RACE_track->map = DRAW_LoadBitmap(file, MEMORY_SYSTEM);
    if (!RACE_track->map) {
        DEBUG_Warning("RACE_LoadTrack:\nUnable to load track map image!");
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
    }
    DRAW_GetSurfaceDesc(RACE_track->map, &desc);
    RACE_track->mapWidth = desc.width;
    RACE_track->mapHeight = desc.height;
    race_ShowTrackProgress(50);
    INI_CopyString(ini, ini->section, "sounds", name, "");
    if (strlen(name)) {
        sprintf(file, "%s/%s", path, name);
        RACE_track->sounds = race_LoadSounds(file);
        if (!RACE_track->sounds) {
            DEBUG_Warning("RACE_LoadTrack:\nUnable to load sound data!");
            DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
        }
    }
    race_ShowTrackProgress(60);
    INI_CopyString(ini, ini->section, "collision", name, "");
    sprintf(file, "%s/%s", path, name);
    RACE_track->collision = COL_LoadCollisionData(file);
    if (!RACE_track->collision) {
        DEBUG_Warning("RACE_LoadTrack:\nUnable to load collision data!");
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
    }
    race_ShowTrackProgress(70);
    INI_CopyString(ini, ini->section, "path", name, "");
    sprintf(file, "%s/%s", path, name);
    if (!PATH_LoadRacePath(file, RACE_track)) {
        DEBUG_Warning("RACE_LoadTrack:\nUnable to load track path!");
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
    }
    race_ShowTrackProgress(80);
    RACE_track->overlayCount = INI_GetInt(ini, ini->section, "overlays", 0);
    if (RACE_track->overlayCount) {
        RACE_track->overlays = malloc(RACE_track->overlayCount * sizeof(TrackOverlay));
        if (!RACE_track->overlays) {
            DEBUG_Warning("RACE_LoadTrack:\nUnable to allocate memory for overlays!");
            DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
        }
        memset(RACE_track->overlays, 0, RACE_track->overlayCount * sizeof(TrackOverlay));
        for (i = 0; i < RACE_track->overlayCount; i++) {
            sprintf(name, "x%d", i + 1);
            RACE_track->overlays[i].x = INI_GetInt(ini, "overlays", name, 0);
            sprintf(name, "y%d", i + 1);
            RACE_track->overlays[i].y = INI_GetInt(ini, "overlays", name, 0);
            sprintf(name, "source%d", i + 1);
            INI_CopyString(ini, "overlays", name, source, "");
            sprintf(name, "ontop%d", i + 1);
            RACE_track->overlays[i].onTop = INI_GetInt(ini, "overlays", name, 0);
            sprintf(file, "%s/%s", path, source);
            RACE_track->overlays[i].sprite = BITMAP_LoadSprite(file);
            if (!RACE_track->overlays[i].sprite) {
                DEBUG_Warning("RACE_LoadTrack:\nUnable to load overlay sprite!");
                DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
            }
            race_ShowTrackProgress(i * 10 / RACE_track->overlayCount + 80);
        }
    }
    INI_Free(ini);
    for (i = 0; i < 3; i++) {
        DRAW_ScanSurface(RACE_track->image);
        race_ShowTrackProgress(UTILS_Divide(i * 10, 3) + 90);
    }
    return 1;
}

static TrackSounds *race_LoadSounds(char *path)
{
    File *file;
    TrackSounds *sounds;
    TrackSound *items;
    int header[2];
    int i;

    file = GAME_OpenFile(path);
    if (!file) {
        DEBUG_Warning("race_LoadSounds(%s):\nGAME_OpenFile() failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    FILE_Read(header, sizeof(header), 1, file);
    sounds = malloc(sizeof(TrackSounds));
    if (!sounds) {
        DEBUG_Warning("race_LoadSounds(%s):\nUnable to allocate memory for sound data!", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    memset(sounds, 0, sizeof(TrackSounds));
    items = malloc(header[0] * sizeof(TrackSound));
    if (!items) {
        DEBUG_Warning("race_LoadSounds(%s):\nUnable to allocate memory for node list!", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    memset(items, 0, header[0] * sizeof(TrackSound));
    for (i = 0; i < header[0]; i++) {
        TrackSoundRecord record;
        int type;

        FILE_Read(&record, sizeof(record), 1, file);
        type = record.type & 0xffff;
        items[i].x = (float)record.x;
        items[i].y = (float)record.y;
        items[i].type = type;
        if (type < 0 || type >= RACE_TRACK_SOUND_TYPES) {
            DEBUG_Warning("race_LoadSounds(%s):\nIllegal sound-values!", path);
            DEBUG_Error(LANGUAGE_GetText("gameh:ILLEGALFILE"));
        }
        if (!sounds->samples[type])
            sounds->samples[type] = SCENE_LoadSound(trackSoundNames[type]);
        if (!SOUND_Duplicate(&items[i].sound, sounds->samples[type])) {
            DEBUG_Warning("race_LoadSounds(%s):\nFailed to duplicate sound!", path);
            DEBUG_Error(LANGUAGE_GetText("gameh:DIRECTSOUND"));
        }
        race_ShowTrackProgress(i * 10 / header[0] + 50);
    }
    FILE_Close(file);
    sounds->items = items;
    sounds->count = header[0];
    return sounds;
}

Car *RACE_LoadCar(char *path, int computer)
{
    char file[1024];
    char *name;
    char *backslash, *slash;
    Car *car;
    Ini *ini;
    int i;

    car = malloc(sizeof(Car));
    if (!car) {
        DEBUG_Warning("RACE_LoadCar:\nUnable to allocate memory for car!");
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    memset(car, 0, sizeof(Car));
    car->computer = computer;
    car->wheelCount = RACE_WHEELS;
    if (strlen(path) > 5 && !strcmp(path + strlen(path) - 5, "tempo"))
        ini = INI_Load(PATH_Format("%s/stage%d.ini", path, BUILDACAR_GetStage()));
    else
        ini = INI_Load(PATH_Format("%s/car.ini", path));
    INI_SetSection(ini, "car");
    car->baseAcceleration = INI_GetFloat(ini, ini->section, "accel", 350.0f);
    car->baseTopSpeed = INI_GetFloat(ini, ini->section, "topSpeed", 350.0f);
    car->braking = INI_GetFloat(ini, ini->section, "braking", 700.0f);
    car->width = INI_GetFloat(ini, ini->section, "width", 0.0f);
    car->height = INI_GetFloat(ini, ini->section, "height", 0.0f);
    car->zoomedWidth = car->width;
    car->zoomedHeight = car->height;
    car->turning = INI_GetFloat(ini, ini->section, "turning", 180.0f) * 0.017453292f;
    car->grip = INI_GetFloat(ini, ini->section, "grip", 0.8f);
    car->mass = INI_GetFloat(ini, ini->section, "mass", 1.0f);
    car->shield = INI_GetFloat(ini, ini->section, "shield", 1.0f);
    car->gearCount = INI_GetInt(ini, ini->section, "gears", 4);
    car->difficulty = INI_GetFloat(ini, ini->section, "difficulty", 1.0f);
    car->number = INI_GetInt(ini, ini->section, "id", 1);
    if (computer) {
        INI_SetSection(ini, "bias");
        car->normalBias = INI_GetFloat(ini, ini->section, "normal", 1.0f);
        car->sneakBias = INI_GetFloat(ini, ini->section, "sneak", 2.5f);
        car->damagedBias = INI_GetFloat(ini, ini->section, "damaged", 2.0f);
        car->secretBias = SECRET_NODE;
        car->sightWeights[RACE_HIT_PICKUP] = INI_GetFloat(ini, ini->section, "pickup", -1.0f);
        car->sightWeights[RACE_HIT_CAR] = INI_GetFloat(ini, ini->section, "car", 1.0f);
        car->sightWeights[RACE_HIT_WALL] = INI_GetFloat(ini, ini->section, "wall", 1.0f);
        car->sightWeights[RACE_HIT_HAZARD] = INI_GetFloat(ini, ini->section, "trick", 1.0f);
        car->trackWeight = INI_GetFloat(ini, ini->section, "track", 1.0f);
        car->hornChance = INI_GetFloat(ini, ini->section, "horn", 0.75f);
        car->grip *= 0.8f;
    } else {
        car->normalBias = 1.0f;
        car->sneakBias = 1.0f;
        car->damagedBias = 1.0f;
        car->secretBias = SECRET_NODE;
    }
    car->name = LANGUAGE_GetText(driverNames[car->number - 1]);
    INI_Free(ini);
    backslash = strrchr(path, '\\');
    slash = strrchr(path, '/');
    name = MAX(backslash, slash);
    if (!name) {
        DEBUG_Warning("RACE_LoadCar:\nInvalid name of car!\n\n%s", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    name++;
    for (i = 0; i < RACE_CAR_IMAGES; i++) {
        sprintf(file, "%s/%s%d.bmp", path, name, i);
        car->images[i] = BITMAP_LoadSprite(file);
        if (!car->images[i]) {
            DEBUG_Warning("RACE_LoadCar:\nUnable to load car bitmap #%d!", i);
            DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
        }
    }
    car->sprite = car->images[0];
    sprintf(file, "%s/shadow.bmp", path);
    car->shadow = BITMAP_LoadSprite(file);
    if (!car->shadow) {
        DEBUG_Error("RACE_LoadCar:\nUnable to load car shadow bitmap!");
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
    }
    car->engineSample = SOUND_LoadSample(PATH_Format("%s/engine.wav", path));
    car->hornSample = SOUND_LoadSample(PATH_Format("%s/horn.wav", path));
    for (i = 0; i < CAR_SOUNDS; i++) {
        if (carSamples[i] && !SOUND_Duplicate(&car->sounds[i], carSamples[i])) {
            DEBUG_Warning("RACE_LoadCar:\nUnable to duplicate car sound!");
            DEBUG_Error(LANGUAGE_GetText("gameh:DIRECTSOUND"));
        }
    }
    return car;
}

static int race_LoadItemSprites(void)
{
    char path[1024];
    int i;

    for (i = 0; i < ITEM_TYPES; i++) {
        sprintf(path, "%s/racing/bitmap/%s.bmp", PATH_resources, itemTypes[i].name);
        itemTypes[i].sprite = BITMAP_LoadSprite(path);
        if (!itemTypes[i].sprite)
            return 0;
    }
    return 1;
}

static void race_ShowProgress(int percent)
{
    if (!progress) {
        progress = PROGRESS_Create(378, 432, 0, "progress", 0.0f, 0);
        if (!progress)
            return;
    }
    PROGRESS_SetValue(progress, percent * 0.01f);
    SCENE_Draw();
    WINDRAW_Flip();
    if (percent == 100) {
        PROGRESS_Destroy(progress);
        progress = NULL;
    }
}

static void race_ShowTrackProgress(int percent)
{
    race_ShowProgress(percent * 50 / 100 + 30);
}

static void race_Start(void)
{
    int i;

    GAME_SetInProgress(1);
    raceState = STATE_COUNTDOWN;
    paused = 0;
    pickupCount = 0;
    secretFound = 0;
    CONFIG_GetUserHex(GAME_raceKey);
    race_ClearObjects();
    race_ClearItems();
    race_PlaceSecret();
    viewDriver = &RACE_drivers[0];
    RACE_drivers[0].controls = &RACE_setup->controls[0].sets[RACE_setup->controls[0].selected];
    if (RACE_setup->mode == RACE_SPLIT_SCREEN)
        RACE_drivers[1].controls = &RACE_setup->controls[1].sets[RACE_setup->controls[1].selected];
    if (RACE_setup == &demoSetup)
        race_HandicapCars();
    trackMarkWidth = 2;
    for (i = 0; i < RACE_setup->carCount; i++) {
        Driver *driver = &RACE_drivers[i];
        Car *car = driver->car;

        car->position.x = (float)RACE_track->startX[i];
        car->position.y = (float)RACE_track->startY[i];
        car->angle = RACE_track->startAngle;
        car->place = i;
        race_ResetCar(car);
        RACE_PlayCarSound(car, CAR_SOUND_ENGINE);
        memset(&RACE_drivers[i].nodeDistance, 0, offsetof(Driver, number) - offsetof(Driver, nodeDistance));
        RACE_drivers[i].node = RACE_track->path.nodes;
        RACE_drivers[i].nodeDistance = RACE_drivers[i].node->distance;
        driver->nextLap = car->pathLap;
        driver->stuckTime = 2.5f;
    }
    race_StartTrackSounds();
    race_SetView(0, 0, VIEW_WIDTH, VIEW_HEIGHT);
    for (i = 0; i < HUD_COUNT; i++) {
        Hud *hud = &huds[i];

        if (hud->car) {
            SCENE_AddAnim(&hud->lights, -1, -1, 3);
            SCENE_StartAnim(&hud->lights);
            race_ShowMessage(hud, "start", 0);
        }
    }
    RACE_frameTime = 1.0f;
    lastFrameTime = EVENT_GetTime();
}

static void race_PlaceSecret(void)
{
    int found = 0;
    int i;

    PROFILE_GetSectionData(RACE_track->id, &found, sizeof(found));
    if (!found) {
        for (i = 0; i < RACE_track->path.count; i++) {
            PathNode *node = &RACE_track->path.nodes[i];

            if (node->value == SECRET_NODE) {
                race_InitPickup(race_AllocPickup(), node, PICKUP_SECRET);
                return;
            }
        }
    }
}

static void race_SetView(int x, int y, int width, int height)
{
    view.area.top = y;
    view.area.left = x;
    view.area.bottom = y + height;
    view.width = width;
    view.area.right = x + width;
    view.height = height;
    view.halfWidth = width / 2;
    view.halfHeight = height / 2;
}

static void race_ShowMessage(Hud *hud, char *name, int flags)
{
    if (raceState == STATE_FINISHED)
        return;
    if (!strcmp(name, hud->message.name) && SCENE_IsPlaying(&hud->message))
        return;
    race_StopMessage(&hud->message);
    strcpy(hud->message.name, name);
    hud->message.flags = flags;
    SCENE_AddAnim(&hud->message, -1, -1, 3);
    SCENE_StartAnim(&hud->message);
}

static void race_StopMessage(Anim *anim)
{
    if (SCENE_IsAdded(anim))
        SCENE_RemoveAnim(anim);
}

static void race_ResetCar(Car *car)
{
    memset(car->lapTimes, 0, sizeof(car->lapTimes));
    car->reverseAcceleration = car->baseAcceleration * -0.5f;
    car->reverseSpeed = car->baseTopSpeed * -0.5f;
    car->acceleration = car->baseAcceleration;
    car->time = 0;
    car->progress = 0.0f;
    car->pathLap = 1;
    car->lap = 1;
    car->bestLap = RACE_NO_TIME;
    car->pathDistance = 0;
    car->damage = 0.0f;
    car->damageScale = 1.0f;
    car->boost = 1.0f;
    car->catchUp = 1.0f;
    car->revs = 0.0f;
    car->terrain = &defaultTerrain;
    car->shiftDelay = 0.0f;
    car->topSpeed = car->baseTopSpeed;
    car->spin = 0.0f;
    car->push.x = 0.0f;
    car->push.y = 0.0f;
    car->thrust = 0.0f;
    car->speed = 0.0f;
    car->velocity.x = 0.0f;
    car->velocity.y = 0.0f;
    car->finished = 0;
    car->steering = RACE_STEER_NONE;
    car->movingForward = 1;
    car->turned = 1;
    car->turnedBefore = 1;
    car->reverseTime = 0.0f;
    race_Repair(car, 1.0f);
    race_SetPickup(car, PICKUP_NONE);
    race_ResetWheels(car);
}

static void race_Repair(Car *car, float amount)
{
    RACE_AddDamage(car, -amount);
}

static void race_ResetWheels(Car *car)
{
    race_UpdateWheels(car);
    race_StoreWheels(car);
}

static void race_UpdateWheels(Car *car)
{
    CollisionLine lines[CAR_LINES];
    int first = car->wheelCount == 2 ? 2 : 0;
    int i;

    COL_GetInnerCarLines(car, lines);
    for (i = 0; i < car->wheelCount; i++) {
        car->wheels[i] = *(Vector *)&lines[first + i].x0;
    }
}

static void race_StoreWheels(Car *car)
{
    int i;

    for (i = 0; i < RACE_WHEELS; i++)
        car->previousWheels[i] = car->wheels[i];
}

static void race_SetPickup(Car *car, int pickup)
{
    Hud *hud = race_GetHud(car);

    car->pickup = pickup;
    if (RACE_setup->pickups && hud) {
        if (!hud->item.surface) {
            hud->item.surface = DRAW_CreateSurface(SLOT_SIZE, SLOT_SIZE);
            WINDRAW_FillRect(hud->item.surface, NULL, WINDRAW_GetCompatibleColor(hud->item.surface, 0xff00));
            WINDRAW_SetColorKey(hud->item.surface, WINDRAW_GetPixel(hud->item.surface, 0, 0));
        }
        WINDRAW_Blt(hud->item.surface, 0, 0, slotSprites[pickup]->surface, NULL, BLT_TRANSPARENT);
        if (!SCENE_IsAdded(&hud->item))
            SCENE_AddAnim(&hud->item, -1, -1, 1);
    }
}

static Hud *race_GetHud(Car *car)
{
    int i;

    for (i = HUD_COUNT - 1; i >= 0; i--) {
        if (huds[i].car == car)
            return &huds[i];
    }
    return NULL;
}

static void race_ClearItems(void)
{
    int i;

    for (i = 0; i < MAX_ITEMS; i++)
        items[i].active = 0;
}

static void race_StartTrackSounds(void)
{
    int i;

    if (RACE_track->sounds) {
        for (i = 0; i < RACE_track->sounds->count; i++)
            race_StartTrackSound(i);
    }
}

static void race_StartTrackSound(int index)
{
    if (RACE_track->sounds) {
        TrackSound *sound = &RACE_track->sounds->items[index];
        Vector position;

        position.x = sound->x;
        position.y = sound->y;
        race_SetSoundPosition(&position, &sound->sound, sound->type + TRACK_SOUND_ID);
        SOUND_Play(&sound->sound, 1);
    }
}

static void race_ClearObjects(void)
{
    int i;

    for (i = 0; i < MAX_OBJECTS; i++)
        objects[i].active = 0;
}

static void race_InitPickup(TrackObject *object, PathNode *node, int pickup)
{
    if (object) {
        object->node = node;
        object->sprite = pickupSprites[pickup - 1];
        object->kind = OBJECT_PICKUP;
        object->active = 1;
        object->pickup = pickup;
        object->x = (float)(node->x - object->sprite->width / 2);
        object->y = (float)(node->y - object->sprite->height / 2);
    }
}

static TrackObject *race_AllocPickup(void)
{
    TrackObject *object = race_AllocObject();

    if (object)
        object->kind = OBJECT_PICKUP;
    return object;
}

static TrackObject *race_AllocObject(void)
{
    int i;

    for (i = 0; i < MAX_OBJECTS; i++) {
        if (!objects[i].active) {
            memset(&objects[i], 0, sizeof(objects[i]));
            objects[i].active = 1;
            return &objects[i];
        }
    }
    return NULL;
}

static void race_ZoomIn(void)
{
    PATH_SetZoom(2.0f);
}

static void race_ZoomOut(void)
{
    PATH_SetZoom(0.0f);
}

static void race_EnableZoom(void)
{
    WINDRAW_SetZoom(ZOOM_POINT, 2.0f, &playerScreen);
    CHEAT_Add("ERIK", race_ShowWheel, NULL, 1);
    CHEAT_Add("TORUNN", race_HideWheel, NULL, 1);
}

static void race_DisableZoom(void)
{
    WINDRAW_SetZoom(ZOOM_OFF, 1.0f, NULL);
    CHEAT_Remove("ERIK");
    CHEAT_Remove("TORUNN");
    race_HideWheel();
}

static void race_ShowWheel(void)
{
    char path[1024];

    sprintf(path, "%s/racing/bitmap/wheelanim.bmp", PATH_resources);
    wheelSprite = BITMAP_LoadSprite(path);
}

static void race_HideWheel(void)
{
    if (wheelSprite) {
        BITMAP_FreeSprite(wheelSprite);
        wheelSprite = NULL;
    }
}

static void race_HandicapCars(void)
{
    Car *first = RACE_drivers[0].car;
    Car *second = RACE_drivers[1].car;
    Car *third = RACE_drivers[2].car;
    Car *fourth = RACE_drivers[3].car;

    if (first && second && third && fourth) {
        second->baseTopSpeed = first->baseTopSpeed;
        second->baseAcceleration = first->baseAcceleration;
        second->grip = first->grip;
        second->sneakBias = 0.75f;
        third->baseTopSpeed = first->baseTopSpeed * 0.85f;
        third->baseAcceleration = first->baseAcceleration * 0.85f;
        fourth->baseTopSpeed = first->baseTopSpeed * 0.95f;
        fourth->baseAcceleration = first->baseAcceleration * 0.75f;
    }
}

static void race_End(void)
{
    race_Unload();
    CONFIG_DeleteUserKey(GAME_raceKey);
    if (raceTimer)
        EVENT_RemoveTimer(raceTimer);
    DRAW_SetMode(SCENE_WIDTH, SCENE_HEIGHT);
    EVENT_SetCursor(CURSOR_default);
    CHEAT_Remove("MONSTERTRUCK");
    CHEAT_Remove("MICROMACHINES");
    CHEAT_Remove("SARA");
    CHEAT_Remove("CHRIS");
    race_DisableZoom();
}

static void race_Unload(void)
{
    int i, j;

    race_FreeItemSprites();
    for (i = 0; i <= PICKUP_SPRITES; i++) {
        if (i < PICKUP_SPRITES)
            BITMAP_FreeSprite(pickupSprites[i]);
        BITMAP_FreeSprite(slotSprites[i]);
    }
    for (i = 0; i < HUD_COUNT; i++) {
        if (huds[i].car) {
            race_StopMessage(&huds[i].map);
            race_StopMessage(&huds[i].message);
            race_StopMessage(&huds[i].item);
            for (j = 0; j < RACE_setup->carCount; j++)
                race_StopMessage(&huds[i].dots[j]);
            race_DestroySurface(huds[i].item.surface);
            huds[i].car = NULL;
        }
    }
    for (i = 0; i < RACE_setup->carCount; i++)
        race_FreeCar(RACE_drivers[i].car);
    for (i = 0; i < CAR_SAMPLES; i++) {
        if (carSamples[i])
            SOUND_Destroy(carSamples[i]);
    }
    for (i = 0; i < CRASH_SAMPLES; i++) {
        if (crashSamples[i])
            SOUND_Destroy(crashSamples[i]);
    }
    for (i = 0; i < SKID_SAMPLES; i++) {
        if (skidSamples[i])
            SOUND_Destroy(skidSamples[i]);
    }
    for (i = 0; i < TRICK_TYPES; i++) {
        if (trickTypes[i].sound)
            SOUND_Destroy(trickTypes[i].sound);
    }
    race_FreeTrack(RACE_track);
    WINDRAW_DestroySurface(carSurface);
    WINDRAW_DestroySurface(shadowSurface);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&mediumFont);
    DRAW_DestroyFont(&largeFont);
}

static void race_FreeTrack(Track *track)
{
    int i;

    for (i = 0; i < RACE_track->overlayCount; i++)
        race_FreeOverlay(&RACE_track->overlays[i]);
    if (RACE_track->videoImage)
        WINDRAW_DestroySurface(RACE_track->videoImage);
    WINDRAW_DestroySurface(RACE_track->cleanImage);
    WINDRAW_DestroySurface(RACE_track->map);
    COL_FreeCollisionData(RACE_track->collision);
    PATH_FreeRacePath(RACE_track);
    UTILS_FreeBitmap(RACE_track->terrainMap);
    race_FreeTrackSounds(RACE_track->sounds);
    free(RACE_track->overlays);
    free(RACE_track);
}

static void race_FreeTrackSounds(TrackSounds *sounds)
{
    int i;

    if (sounds) {
        for (i = 0; i < sounds->count; i++) {
            if (sounds->items[i].sound.buffer)
                SOUND_Release(&sounds->items[i].sound);
        }
        for (i = 0; i < RACE_TRACK_SOUND_TYPES; i++) {
            if (sounds->samples[i]) {
                SOUND_Destroy(sounds->samples[i]);
                sounds->samples[i] = NULL;
            }
        }
        if (sounds->items)
            free(sounds->items);
        free(sounds);
    }
}

static void race_FreeOverlay(TrackOverlay *overlay)
{
    if (overlay)
        BITMAP_FreeSprite(overlay->sprite);
}

static void race_FreeCar(Car *car)
{
    int i;

    for (i = 0; i < RACE_CAR_IMAGES; i++)
        BITMAP_FreeSprite(car->images[i]);
    BITMAP_FreeSprite(car->shadow);
    for (i = 0; i < CAR_SOUNDS; i++) {
        if (car->sounds[i].buffer)
            SOUND_Release(&car->sounds[i]);
    }
    SOUND_Destroy(car->engineSample);
    SOUND_Destroy(car->hornSample);
    free(car);
}

static void race_FreeItemSprites(void)
{
    int i;

    for (i = 0; i < ITEM_TYPES; i++) {
        BITMAP_FreeSprite(itemTypes[i].sprite);
        itemTypes[i].sprite = NULL;
    }
}

static void race_DestroySurface(Surface *surface)
{
    if (surface)
        WINDRAW_DestroySurface(surface);
}

static void race_HandleAnim(Anim *anim)
{
    race_StopMessage(anim);
    if (raceState == STATE_FINISHED)
        race_Finish();
}

static void race_Finish(void)
{
    GAME_SetInProgress(0);
    race_StopTrackSounds();
    race_StopAllCarSounds();
    if (secretFound)
        AWARDDLG_ShowHidden();
    qsort(sortedDrivers, RACE_setup->carCount, sizeof(sortedDrivers[0]), race_CompareDrivers);
    if (demo) {
        if (raceState == STATE_ABORTED) {
            GAME_SetScene("menu", 0);
            return;
        }
        race_ShowResults();
        if (viewDriver->car->place == 0) {
            GAME_SetScene("goodbye", 0);
            return;
        }
        if (MSGDLG_Show(LANGUAGE_GetText("race:TITLE"), LANGUAGE_GetText("race:TRYAGAIN"), MSGDLG_YES | MSGDLG_NO)
            == MSGDLG_YES)
            race_Start();
        else
            GAME_SetScene("menu", 0);
    } else {
        if (raceState != STATE_ABORTED)
            race_ShowResults();
        GAME_SetScene("racemenu", (intptr_t)RACE_setup);
    }
}

static int race_CompareDrivers(const void *a, const void *b)
{
    Driver **first = (Driver **)a;
    const Car *second = (*(Driver **)b)->car;

    if (second->finished && (*first)->car->finished) {
        if (second->time < (*first)->car->time)
            return 1;
        if (second->time > (*first)->car->time)
            return -1;
    } else if (second->finished && !(*first)->car->finished) {
        return 1;
    } else if (!second->finished && (*first)->car->finished) {
        return -1;
    } else if (second->damage < 1.0f && (*first)->car->damage == 1.0f) {
        return 1;
    } else if (second->damage == 1.0f && (*first)->car->damage < 1.0f) {
        return -1;
    } else if (second->progress > (*first)->car->progress) {
        return 1;
    } else if (second->progress < (*first)->car->progress) {
        return -1;
    }
    return second->number > (*first)->car->number ? 1 : -1;
}

static void race_StopTrackSounds(void)
{
    int i;

    if (RACE_track->sounds) {
        for (i = 0; i < RACE_track->sounds->count; i++)
            race_StopTrackSound(i);
    }
}

static void race_StopTrackSound(int index)
{
    if (RACE_track->sounds) {
        TrackSound *sound = &RACE_track->sounds->items[index];

        if (sound->sound.buffer && SOUND_IsPlaying(&sound->sound))
            SOUND_Stop(&sound->sound);
    }
}

static void race_StopAllCarSounds(void)
{
    int i, j;

    for (i = 0; i < RACE_setup->carCount; i++) {
        for (j = 0; j < CAR_SOUNDS; j++)
            race_StopCarSound(RACE_drivers[i].car, j);
    }
}

static void race_ShowResults(void)
{
    Car *cars[ROSTER_CARS];
    int i, j;

    cars[0] = NULL;
    cars[1] = NULL;
    cars[2] = NULL;
    cars[3] = NULL;
    if (RACE_setup->carCount == RACE_MAX_CARS
        && (RACE_setup->mode == RACE_SINGLE ? RACE_drivers[0].car->place == 0
                                            : RACE_setup->mode == RACE_SPLIT_SCREEN
                    && (RACE_drivers[0].car->place == 0 || RACE_drivers[1].car->place == 0))) {
        if (RACE_track->award >= 0 && !AWARDDLG_IsUnlocked(AWARD_TRACKS, AWARDDLG_Get(AWARD_TRACKS), RACE_track->award))
            AWARDDLG_Show(AWARD_TRACKS, NULL, NULL, RACE_track->award, AWARD_BY_INDEX);
    }
    for (i = 0; i < RACE_setup->carCount; i++) {
        for (j = 0; j < RACE_setup->carCount; j++) {
            if (RACE_drivers[j].car && RACE_drivers[j].car->place == i)
                cars[i] = RACE_drivers[j].car;
        }
        if (cars[i] && !cars[i]->finished) {
            if (cars[i]->progress > 0.0f)
                cars[i]->time = (unsigned int)(cars[i]->time * (1.0f / cars[i]->progress));
            else
                cars[i]->time = RACE_NO_TIME;
        }
    }
    ROSTER_Show(cars);
    if (RACE_setup->mode == RACE_SINGLE && RACE_setup != &demoSetup && RACE_drivers[0].car->bestLap < RACE_NO_TIME) {
        RACEMENU_SetNewTimes(1);
        HISCORE_Add(RACE_setup->raceLevel, RACE_drivers[0].car->time, NULL, HISCORE_LOWEST_FIRST | HISCORE_HUNDREDTHS,
            RACEMENU_GetRaceEntry(), RACEMENU_GetRacePositions());
        HISCORE_Add(RACE_setup->lapLevel, RACE_drivers[0].car->bestLap, NULL, HISCORE_LOWEST_FIRST | HISCORE_HUNDREDTHS,
            RACEMENU_GetLapEntry(), RACEMENU_GetLapPositions());
    }
}

static void race_HandleTimer(int time, int timer)
{
    int i;

    switch (timer) {
    case TIMER_LAP:
        if (raceState < STATE_FINISHED) {
            for (i = 0; i < HUD_COUNT; i++) {
                Car *car = huds[i].car;

                if (car && car->lap >= 1 && car->lap <= RACE_setup->laps && !car->finished)
                    car->lapTimes[car->lap - 1] = time - car->lapStart;
            }
        }
        break;
    case TIMER_PICKUP:
        race_AddPickup(EVENT_Random(PICKUP_REPAIR) + 1);
        break;
    }
}

static void race_AddPickup(int pickup)
{
    int start, i;

    if (pickupCount >= MAX_PICKUPS)
        return;
    start = EVENT_Random(RACE_track->path.count);
    for (i = (start + 1) % RACE_track->path.count; i != start; i = (i + 1) % RACE_track->path.count) {
        PathNode *node = &RACE_track->path.nodes[i];

        if (!node->occupied) {
            race_InitPickup(race_AllocPickup(), node, pickup);
            node->occupied = 1;
            pickupCount++;
            return;
        }
    }
}

static void race_Update(void)
{
    if (!paused)
        race_UpdateRunning();
}

static void race_UpdateRunning(void)
{
    int i;
    float leader;

    race_UpdateFrameTime();
    if (RACE_setup == &demoSetup)
        race_BalanceDemoCars();
    COL_ClearAddedLines(RACE_track);
    for (i = 0; i < RACE_setup->carCount; i++)
        COL_MoveCar(RACE_drivers[i].car);
    for (i = 0; i < RACE_setup->carCount; i++)
        race_UpdateCar(&RACE_drivers[i]);
    if (raceState < STATE_FINISHED) {
        for (i = 0; i < RACE_setup->carCount; i++)
            RACE_drivers[i].car->progress = race_GetProgress(&RACE_drivers[i]);
        qsort(sortedDrivers, RACE_setup->carCount, sizeof(sortedDrivers[0]), race_CompareDrivers);
        leader = sortedDrivers[0]->car->progress;
        for (i = 0; i < RACE_setup->carCount; i++) {
            sortedDrivers[i]->car->catchUp =
                MIN((Unrounded)(leader - sortedDrivers[i]->car->progress) * 2.5f, 0.5f) + 1.0f;
            sortedDrivers[i]->car->place = i;
        }
    }
    for (i = 0; i < RACE_setup->carCount; i++) {
        Car *car = RACE_drivers[i].car;
        Unrounded speed = car->baseTopSpeed;
        float slowed;

        if (car->boosting != 0.0f)
            speed *= car->boost;
        speed *= car->damageScale;
        speed *= car->catchUp;
        slowed = car->topSpeed - RACE_frameTime * 25.0f;
        car->topSpeed = MAX(slowed, speed);
    }
    for (i = 0; i < RACE_setup->carCount; i++) {
        Car *car = RACE_drivers[i].car;
        Unrounded acceleration = car->baseAcceleration;

        if (car->boosting != 0.0f)
            acceleration *= car->boost;
        acceleration *= car->damageScale;
        car->acceleration = acceleration;
    }
    race_UpdateItems();
    race_Draw();
    race_UpdateTrackSounds();
    if (raceState == STATE_COUNTDOWN) {
        Hud *hud = race_GetHud(viewDriver->car);

        if (!SCENE_IsPlaying(&hud->lights)) {
            raceState = STATE_RACING;
            startTime = EVENT_GetTime();
            raceTimer = EVENT_AddTimer(startTime, 10, TIMER_LAP);
            if (RACE_setup->pickups)
                EVENT_AddTimer(EVENT_GetTime() + PICKUP_INTERVAL, PICKUP_INTERVAL, TIMER_PICKUP);
            for (i = 0; i < RACE_setup->carCount; i++) {
                RACE_drivers[i].car->lapStart = EVENT_GetTime();
                race_UpdateShift(RACE_drivers[i].car, 1);
                if (hud && RACE_drivers[i].car->shiftDelay != 0.0f)
                    race_ShowMessage(hud, "spinup", 0);
            }
        }
    }
    for (i = 0; i < HUD_COUNT; i++) {
        if (huds[i].car && huds[i].car->damage >= 1.0f)
            raceState = STATE_CRASHED;
    }
    if (RACE_setup->mode == RACE_SINGLE || RACE_setup->mode == RACE_DEMO) {
        playerScreen.x = (int)viewDriver->car->position.x;
        playerScreen.y = (int)viewDriver->car->position.y;
        race_ToScreen(&playerScreen);
    }
    if (raceState == STATE_CRASHED) {
        MSGDLG_Show(LANGUAGE_GetText("race:TITLE"), LANGUAGE_GetText("race:CRASHED"), MSGDLG_OK);
        race_Finish();
    }
}

static Unrounded race_GetProgress(Driver *driver)
{
    Vector offset;
    Unrounded distance, progress;

    offset.x = driver->node->x - driver->car->position.x;
    offset.y = driver->node->y - driver->car->position.y;
    distance = COL_GetLength(&offset);
    distance = MAX(distance, 25.0f);
    progress = (driver->car->pathLap - 1 + (driver->car->pathDistance - distance * 0.04f) / RACE_track->path.length)
        / RACE_setup->laps;
    return CLAMP(progress, 0.0f, 1.0f);
}

static void race_Draw(void)
{
    int i;

    race_ClearOverlayQueue();
    if (RACE_setup->mode == RACE_SPLIT_SCREEN) {
        for (i = 0; i < RACE_PLAYERS; i++) {
            race_SetView((RACE_PLAYERS - 1 - i) * SPLIT_OFFSET, 0, SPLIT_WIDTH, VIEW_HEIGHT);
            race_DrawView(&RACE_drivers[i]);
        }
        for (i = 0; i < HUD_COUNT; i++) {
            if (huds[i].car)
                race_DrawHud(&huds[i]);
        }
    } else {
        race_SetView(0, 0, VIEW_WIDTH, VIEW_HEIGHT);
        race_DrawView(viewDriver);
        race_DrawHud(&huds[0]);
        race_DrawWheel();
    }
}

static void race_DrawHud(Hud *hud)
{
    const HudParts *parts = &hudParts[hudLevel];
    int i, now, speed, topSpeed;

    if (parts->best) {
        char time[16];

        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->bestTitle, ALIGN_MIDDLE, &smallFont, 0,
            LANGUAGE_GetText("race:BEST"));
        if (RACE_setup->bestLap < RACE_NO_TIME)
            RACE_FormatTime(time, RACE_setup->bestLap);
        else
            strcpy(time, "-");
        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->best, ALIGN_RIGHT | ALIGN_MIDDLE, &mediumFont, 0, time);
    }
    if (parts->lapTime) {
        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->lapTitle, ALIGN_MIDDLE, &smallFont, 0,
            LANGUAGE_GetText("race:LAPTIME"));
        for (i = 0; i < hud->car->lap; i++) {
            Rect row;
            char time[16];

            if (i >= RACE_setup->laps)
                break;
            row.left = hud->lap.left;
            row.top = hud->lap.top + i * LINE_HEIGHT;
            row.right = hud->lap.right;
            row.bottom = hud->lap.bottom + i * LINE_HEIGHT;
            RACE_FormatTime(time, hud->car->lapTimes[i]);
            DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &row, ALIGN_MIDDLE, &mediumFont, 0, "%d.", i + 1);
            DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &row, ALIGN_RIGHT | ALIGN_MIDDLE, &mediumFont, 0, time);
        }
    }
    if (parts->position) {
        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->positionTitle, ALIGN_MIDDLE, &smallFont, 0,
            LANGUAGE_GetText("race:POSITION"));
        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->position, ALIGN_RIGHT | ALIGN_MIDDLE, &largeFont, 0, "%d / %d",
            hud->car->place + 1, RACE_setup->carCount);
    }
    if (parts->damage) {
        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->damageTitle, ALIGN_MIDDLE, &smallFont, 0,
            LANGUAGE_GetText("race:DAMAGE"));
        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->damage, ALIGN_RIGHT | ALIGN_MIDDLE, &mediumFont, 0, "%d%%",
            (int)(hud->car->damage * 100.0f));
    }
    if (parts->speed) {
        topSpeed = (int)(hud->car->revs / hud->car->gearCount * (hud->car->topSpeed * 0.5f));
        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->speedTitle, ALIGN_MIDDLE, &smallFont, 0,
            LANGUAGE_GetText("race:SPEED"));
        speed = (int)fabs(hud->car->speed) / 2;
        DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->speed, ALIGN_RIGHT | ALIGN_MIDDLE, &mediumFont, 0, "%d km/t",
            MIN(topSpeed, speed));
    }
    if (parts->map)
        race_DrawMap(hud);
    now = EVENT_GetTime();
    blinkTime = (blinkTime + lastHudTime - now) % 1000;
    hud->noticeTime -= MIN(hud->noticeTime, now - lastHudTime);
    if (blinkTime < -500) {
        if (hud->noticeTime && strlen(hud->noticeText))
            DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->notice, ALIGN_CENTER | ALIGN_MIDDLE, &mediumFont, 0,
                hud->noticeText);
        else if (hud->car->wrongWay)
            DRAW_PrintInRect(WINDRAW_GetBackBuffer(), &hud->notice, ALIGN_CENTER | ALIGN_MIDDLE, &mediumFont, 0,
                LANGUAGE_GetText("race:WRONGWAY"));
    }
    lastHudTime = now;
    if (SCENE_IsAdded(&hud->message))
        SCENE_InvalidateAnim(&hud->message, NULL);
    if (SCENE_IsAdded(&hud->item))
        SCENE_InvalidateAnim(&hud->item, NULL);
    if (SCENE_IsAdded(&hud->lights))
        SCENE_InvalidateAnim(&hud->lights, NULL);
}

static void race_DrawMap(Hud *hud)
{
    int i;

    for (i = 0; i < RACE_setup->carCount; i++) {
        int x = ROUNDF(RACE_drivers[i].car->position.x * 143.0f / RACE_track->width) + hud->map.defaultX;
        int y = ROUNDF(RACE_drivers[i].car->position.y * 92.0f / RACE_track->height) + hud->map.defaultY;

        SCENE_CenterAnim(&hud->dots[i], x, y);
    }
    SCENE_InvalidateAnim(&hud->map, NULL);
}

static void race_DrawView(Driver *driver)
{
    race_ScrollTo(driver->car);
    race_DrawTrack(WINDRAW_GetBackBuffer());
    race_DrawObjects();
    race_DrawItems(0);
    race_DrawCars();
    race_DrawOverlays(0);
    race_DrawItems(1);
    race_DrawOverlays(1);
}

static void race_DrawItems(int onTop)
{
    int i;

    for (i = 0; i < MAX_ITEMS; i++) {
        Item *item = &items[i];

        if (item->active) {
            ItemType *type = &itemTypes[item->type];

            if (type->onTop == onTop) {
                Point position;
                Rect area;

                position.x = item->x;
                position.y = item->y;
                area.left = type->sprite->width / type->frames * (int)item->frame;
                area.top = 0;
                area.right = (int)(item->frame + 1.0f) * (type->sprite->width / type->frames);
                area.bottom = type->sprite->height;
                race_ToScreen(&position);
                BITMAP_DrawSprite(WINDRAW_GetBackBuffer(), position.x, position.y, type->sprite, &area, VIEW_RECT, 0);
                area.left = item->x;
                area.top = item->y;
                area.right = type->sprite->width / type->frames + item->x;
                area.bottom = type->sprite->height + item->y;
                race_QueueOverlays(&area);
            }
        }
    }
}

static void race_DrawTrack(Surface *surface)
{
    DRAW_BltRect(surface, RACE_track->image, RACE_track->scrollX, RACE_track->scrollY, view.area.left, view.area.top,
        view.width, view.height, 0);
}

static void race_DrawOverlays(int onTop)
{
    int i;

    for (i = 0; i < MAX_OVERLAYS; i++) {
        QueuedOverlay *overlay = &overlayQueue[i];

        if (overlay->used && overlay->onTop == onTop)
            BITMAP_DrawSprite(WINDRAW_GetBackBuffer(), overlay->x, overlay->y, overlay->sprite, &overlay->source,
                (ClipRect *)&overlay->view, 0);
    }
}

static void race_DrawCars(void)
{
    int i;

    for (i = 0; i < RACE_setup->carCount; i++)
        race_DrawCar(RACE_drivers[i].car);
}

static void race_DrawObjects(void)
{
    int i;

    for (i = 0; i < MAX_OBJECTS; i++) {
        TrackObject *object = &objects[i];
        Point position;
        Rect area, source;

        position.x = ROUNDF(object->x);
        position.y = ROUNDF(object->y);
        if (object->active) {
            race_ToScreen(&position);
            if (object->sprite) {
                BITMAP_DrawWholeSprite(WINDRAW_GetBackBuffer(), position.x, position.y, object->sprite, VIEW_RECT, 0);
            } else {
                ItemType *type = &itemTypes[object->item];

                source.left = type->sprite->width - type->sprite->width / type->frames;
                source.top = 0;
                source.right = type->sprite->width;
                source.bottom = type->sprite->height;
                BITMAP_DrawSprite(WINDRAW_GetBackBuffer(), position.x, position.y, type->sprite, &source, VIEW_RECT, 0);
            }
            race_GetObjectRect(object, &area);
            race_QueueOverlays(&area);
        }
    }
}

static void race_DrawCar(Car *car)
{
    float x = car->position.x;
    float y = car->position.y;
    float centerX, centerY;
    SurfaceDesc desc;
    Rect area;
    unsigned short *screen;
    int pitch;

    race_ToScreenF(&x, &y);
    centerX = (float)((Unrounded)sin(car->angle) * car->sprite->width / 12.0 + x);
    centerY = (float)((Unrounded)cos(car->angle) * car->sprite->height / 12.0 + y);
    DRAW_LockSurface(WINDRAW_GetBackBuffer(), &desc);
    pitch = desc.pitch / 2;
    screen = desc.pixels;
    DRAW_LockSurface(shadowSurface, &desc);
    car->texture.pixels = desc.pixels;
    BLIT_DrawRotated(screen, &car->texture, centerX + 2.0f, centerY + 2.0f, car->angle, RACE_zoom, pitch, VIEW_RECT);
    WINDRAW_UnlockSurface(shadowSurface);
    DRAW_LockSurface(carSurface, &desc);
    car->texture.pixels = desc.pixels;
    BLIT_DrawRotated(screen, &car->texture, centerX, centerY, car->angle, RACE_zoom, pitch, VIEW_RECT);
    WINDRAW_UnlockSurface(carSurface);
    WINDRAW_UnlockSurface(WINDRAW_GetBackBuffer());
    COL_GetCarRect(car, &area);
    race_QueueOverlays(&area);
}

static void race_ToScreenF(float *x, float *y)
{
    *x = *x - RACE_track->scrollX + view.area.left;
    *y = *y - RACE_track->scrollY + view.area.top;
}

static void race_ScrollTo(Car *car)
{
    RACE_track->scrollX = ROUNDF(car->position.x - view.halfWidth);
    RACE_track->scrollY = ROUNDF(car->position.y - view.halfHeight);
    RACE_track->scrollX = CLAMP(RACE_track->scrollX, 0, RACE_track->width - view.width);
    RACE_track->scrollY = CLAMP(RACE_track->scrollY, 0, RACE_track->height - view.height);
}

static void race_UpdateShift(Car *car, int shift)
{
    if (shift) {
        int gears = car->boosting != 0.0f ? car->gearCount + 1 : car->gearCount;
        float top = car->reversing ? car->reverseSpeed : car->topSpeed;
        Unrounded delay = (car->revs / gears - car->speed / top) * 1.5f;

        car->shiftDelay = MAX(MAX(car->shiftDelay, delay), 0.0f);
    }
    if (car->shiftDelay != 0.0f)
        car->shiftDelay = MAX(car->shiftDelay - RACE_frameTime * 0.5f, 0.0f);
}

static void race_UpdateItems(void)
{
    int i;

    for (i = 0; i < MAX_ITEMS; i++) {
        if (items[i].active) {
            ItemType *type = &itemTypes[items[i].type];

            items[i].frame += (items[i].speed * 10.0f) * RACE_frameTime;
            if (items[i].frame >= type->frames) {
                switch (items[i].type) {
                case ITEM_OIL:
                case ITEM_SPIKES:
                    race_AddHazard(&items[i]);
                    break;
                }
                items[i].active = 0;
            } else {
                switch (items[i].type) {
                case ITEM_DAMAGE:
                case ITEM_SMOKE:
                    items[i].x += (int)(windX * RACE_frameTime);
                    items[i].y += (int)(windY * RACE_frameTime);
                    break;
                }
            }
        }
    }
}

static void race_UpdateTrackSounds(void)
{
    int i;

    if (RACE_track->sounds) {
        for (i = 0; i < RACE_track->sounds->count; i++) {
            TrackSound *sound = &RACE_track->sounds->items[i];
            Vector position;

            position.x = sound->x;
            position.y = sound->y;
            race_SetSoundPosition(&position, &sound->sound, sound->type + TRACK_SOUND_ID);
        }
    }
}

static void race_ClearOverlayQueue(void)
{
    int i;

    for (i = 0; i < MAX_OVERLAYS; i++)
        overlayQueue[i].used = 0;
}

static void race_QueueOverlays(Rect *rect)
{
    Rect area, bounds, common;
    int i;

    area.left = MAX(rect->left - OVERLAY_MARGIN, 0);
    area.top = MAX(rect->top - OVERLAY_MARGIN, 0);
    area.right = MIN(rect->right + OVERLAY_MARGIN, RACE_track->width - 1);
    area.bottom = MIN(rect->bottom + OVERLAY_MARGIN, RACE_track->height - 1);
    if (area.left < area.right && area.top < area.bottom) {
        for (i = 0; i < RACE_track->overlayCount; i++) {
            race_GetOverlayRect(&RACE_track->overlays[i], &bounds);
            if (RECT_Intersect(&common, &bounds, &area)) {
                Point position;
                int width, height, left, top;
                QueuedOverlay *entry;

                RECT_GetSize(&common, &width, &height);
                RECT_GetOrigin(&common, &position.x, &position.y);
                left = position.x - bounds.left;
                top = position.y - bounds.top;
                DRAW_BltRect(RACE_track->image, RACE_track->overlays[i].sprite->surface, left, top, position.x,
                    position.y, width, height, 1);
                entry = race_AllocOverlay();
                if (entry) {
                    RECT_Set(&entry->source, left, top, left + width, top + height);
                    race_ToScreen(&position);
                    entry->x = position.x;
                    entry->y = position.y;
                    entry->sprite = RACE_track->overlays[i].sprite;
                    entry->onTop = RACE_track->overlays[i].onTop;
                    entry->view = view;
                }
            }
        }
    }
}

static void race_GetOverlayRect(TrackOverlay *overlay, Rect *rect)
{
    rect->left = overlay->x;
    rect->top = overlay->y;
    rect->right = overlay->sprite->width + overlay->x;
    rect->bottom = overlay->sprite->height + overlay->y;
}

static QueuedOverlay *race_AllocOverlay(void)
{
    int i;

    for (i = 0; i < MAX_OVERLAYS; i++) {
        if (!overlayQueue[i].used) {
            overlayQueue[i].used = 1;
            return &overlayQueue[i];
        }
    }
    return NULL;
}

static void race_AddHazard(Item *item)
{
    TrackObject *object = race_AllocObject();

    if (object) {
        object->x = (float)item->x;
        object->y = (float)item->y;
        object->kind = OBJECT_HAZARD;
        object->item = item->type;
        object->sprite = NULL;
        object->node = NULL;
        object->car = item->car;
    }
}

static void race_UpdateCar(Driver *driver)
{
    Car *car = driver->car;

    if (raceState < STATE_FINISHED && !car->finished)
        car->time = EVENT_GetTime() - startTime;
    if (car->computer && (car->pickup == PICKUP_TURBO || RACE_setup->carCount > 1))
        race_UseTrick(car);
    race_UpdateDriver(driver);
    if (car->redraw) {
        WINDRAW_Blt(carSurface, (int)car->texture.u, (int)car->texture.v, car->sprite->surface, NULL, BLT_TRANSPARENT);
        car->redraw = 0;
    }
    if (raceState == STATE_COUNTDOWN) {
        if (car->computer) {
            if (driver->revTarget > car->revs)
                race_UpdateRevs(car, 1, 1, 0, 0.0f);
            else
                race_UpdateRevs(car, 0, 1, 0, 0.0f);
            if (car->revs == driver->revTarget) {
                if (driver->revTarget > 0.5f)
                    driver->revTarget = EVENT_Random(25) * 0.01f;
                else
                    driver->revTarget = EVENT_Random(25) * 0.01f + 0.75f;
            }
        } else {
            race_ReadControls(driver);
        }
    } else {
        if (car->damage > 0.25f) {
            car->damageSmokeTime -= RACE_frameTime;
            if (car->damageSmokeTime < 0.0f) {
                int x = EVENT_RandomRange(-(int)car->zoomedWidth, (int)car->zoomedWidth) / 2 + (int)car->position.x;
                int y = EVENT_RandomRange(-(int)car->zoomedWidth, (int)car->zoomedWidth) / 2 + (int)car->position.y;

                race_AddItem(x, y, ITEM_DAMAGE, car->number);
                car->damageSmokeTime = (1.0f - car->damage) * itemTypes[ITEM_DAMAGE].dropDelay;
            }
        }
        if (raceState <= STATE_FINISHED) {
            PATH_Drive(driver);
            if (!car->computer)
                race_ReadControls(driver);
        }
        switch (car->steering) {
        case RACE_STEER_LEFT:
            race_TurnLeft(car);
            break;
        case RACE_STEER_RIGHT:
            race_TurnRight(car);
            break;
        default:
            race_GoStraight(car);
            break;
        }
        COL_AddCarLines(RACE_track, car);
        race_UpdateDriverView(driver);
        race_UpdateMotion(car);
        race_CheckObjects(car);
        race_UpdateTrick(car);
        race_DrawTrackMarks(car);
    }
}

static void race_UpdateDriverView(Driver *driver)
{
    Car *car = driver->car;
    int width, height;
    Rect *area = &driver->view;

    area->top = ROUNDF(car->position.y - view.halfHeight);
    area->left = ROUNDF(car->position.x - view.halfWidth);
    area->top = MAX(area->top, 0);
    area->left = MAX(area->left, 0);
    area->right = view.width + area->left;
    area->bottom = view.height + area->top;
    area->right = MIN(area->right, RACE_track->width);
    area->bottom = MIN(area->bottom, RACE_track->height);
    width = area->right - area->left;
    height = area->bottom - area->top;
    if (width < view.width)
        area->left -= view.width - width;
    if (height < view.height)
        area->top -= view.height - height;
}

static void race_DrawTrackMarks(Car *car)
{
    SurfaceDesc desc;
    int i;

    if (!car->skidding) {
        race_ResetWheels(car);
        return;
    }
    race_StoreWheels(car);
    race_UpdateWheels(car);
    DRAW_LockSurface(RACE_track->image, &desc);
    for (i = 0; i < car->wheelCount; i++) {
        int x1 = (int)car->previousWheels[i].x;
        int y1 = (int)car->previousWheels[i].y;
        int x2 = (int)car->wheels[i].x;
        int y2 = (int)car->wheels[i].y;

        if (x1 >= 0 && y1 >= 0 && x1 < RACE_track->width && y1 < RACE_track->height && x2 >= 0 && y2 >= 0
            && x2 < RACE_track->width && y2 < RACE_track->height) {
            int width = trackMarkWidth;

            /* The second pixel lies above a horizontal mark or to the left of a vertical one. */
            if (abs(x2 - x1) > abs(y2 - y1) ? !y1 || !y2 : !x1 || !x2)
                width = 1;
            BITMAP_ShadeLine(desc.pixels, x1, y1, x2, y2, width, 2, desc.pitch);
        }
    }
    WINDRAW_UnlockSurface(RACE_track->image);
}

static void race_UpdateRevs(Car *car, int throttle, int gears, int moving, float topSpeed)
{
    float share = (float)(floor(car->revs) / (float)gears);
    Unrounded change = (1.0f - share) * 0.5f;

    change *= RACE_frameTime;

    if (throttle)
        car->revs = MIN(car->revs + change, (float)(gears - 0.01f));
    else
        car->revs = MAX(car->revs - change, 0.0f);
    if (moving) {
        Unrounded target = (Unrounded)fabs(car->speed) * gears / topSpeed;

        car->revs = MIN(car->revs, target);
    }
    if (throttle)
        SOUND_SetPitch(car->engineSample, race_GetEnginePitch(car->revs, gears, share, car->revs < gears - 1));
    else
        SOUND_SetPitch(car->engineSample, race_GetEnginePitch(car->revs, gears, share, 0));
}

static Unrounded race_GetEnginePitch(float revs, int gears, float share, int higherGear)
{
    float lengths[4];
    float pitches[5];
    Unrounded position;
    int i;

    pitches[1] = 1.5f;
    pitches[2] = 1.75f;
    pitches[3] = 1.5f;
    pitches[4] = 0.8f;
    lengths[0] = share * 0.6f + 0.4f;
    lengths[2] = (1.0f - share * 0.6f) * 0.05f;
    lengths[3] = (1.0f - share * 0.6f) * 0.05f;
    lengths[1] = 1.0f - lengths[0] - lengths[2] - lengths[3];
    pitches[0] = MIN((Unrounded)floor(revs) / gears, 0.8f) + 0.5f;
    position = (Unrounded)fmod(revs, 1.0);
    for (i = 0; i < 5; i++) {
        if (position < lengths[i])
            break;
        position -= lengths[i];
    }
    if (i >= 2 && !higherGear)
        return 1.75f;
    return position / lengths[i] * (pitches[i + 1] - pitches[i]) + pitches[i];
}

static void race_UpdateMotion(Car *car)
{
    race_Rotate(NULL, &car->speed, car->velocity.x, car->velocity.y, car->angle);
    race_UpdateShift(car, 0);
    race_UpdateEngine(car);
}

static void race_UpdateEngine(Car *car)
{
    if (car->reversing) {
        if (car->thrust >= 0.0f && car->speed != car->reverseSpeed)
            race_UpdateRevs(car, 0, 1, 1, -car->reverseSpeed);
        else
            race_UpdateRevs(car, 1, 1, 1, -car->reverseSpeed);
    } else {
        int gears = car->boosting != 0.0f ? car->gearCount + 1 : car->gearCount;

        if (car->thrust <= 0.0f && car->speed != car->topSpeed)
            race_UpdateRevs(car, 0, gears, 1, car->topSpeed);
        else
            race_UpdateRevs(car, 1, gears, 1, car->topSpeed);
    }
}

static void race_TurnLeft(Car *car)
{
    race_Steer(car, 1);
}

static void race_Steer(Car *car, int direction)
{
    float straighten = car->terrain->friction * car->grip * RACE_frameTime * 12.566371f;
    float turn = (direction * car->turning + car->spin) * RACE_frameTime;

    car->turnedBefore = car->turned;
    car->movingForward = !car->reversing;
    car->angle += turn;
    if (!COL_IsCarFree(car)) {
        car->angle -= turn;
        car->turned = 0;
    } else {
        car->turned = 1;
    }
    if (car->spin < 0.0f)
        car->spin = MIN(straighten + car->spin, 0.0f);
    else if (car->spin > 0.0f)
        car->spin = MAX(car->spin - straighten, 0.0f);
}

static void race_TurnRight(Car *car)
{
    race_Steer(car, -1);
}

static void race_GoStraight(Car *car)
{
    race_Steer(car, 0);
}

static void race_AddItem(int x, int y, int type, int car)
{
    int i, oldest;

    for (i = 0; i < MAX_ITEMS; i++) {
        if (!items[i].active)
            break;
    }
    if (i == MAX_ITEMS) {
        oldest = 0;
        for (i = 0; i < MAX_ITEMS; i++) {
            if (items[i].time < items[oldest].time)
                oldest = i;
        }
        i = oldest;
    }
    items[i].x = x - itemTypes[type].sprite->width / itemTypes[type].frames / 2;
    items[i].y = y - itemTypes[type].sprite->height / 2;
    items[i].active = 1;
    items[i].type = type;
    items[i].time = EVENT_GetTime();
    items[i].frame = 0.0f;
    items[i].car = car;
    items[i].speed = (rand() * INVERSE(32767.0f) - 0.5f) * itemTypes[type].spread + 1.0f;
}

static void race_CheckObjects(Car *car)
{
    CollisionLine lines[CAR_LINES];
    Rect carRect, area;
    int i;

    COL_GetCarLines(car, lines);
    COL_GetCarRect(car, &carRect);
    for (i = 0; i < MAX_OBJECTS; i++) {
        TrackObject *object = &objects[i];

        if (object->active) {
            race_GetObjectRect(object, &area);
            if (COL_RectsOverlap(&carRect, &area) && COL_LinesHitRect(lines, &area)) {
                switch (object->kind) {
                case OBJECT_HAZARD:
                    race_HitHazard(car, object);
                    break;
                case OBJECT_PICKUP:
                    RACE_PlayCarSound(car, CAR_SOUND_PICKUP);
                    if (object->pickup == PICKUP_SECRET) {
                        if (car->computer)
                            return;
                        race_FindSecret();
                    } else {
                        race_SetPickup(car, object->pickup);
                    }
                    race_RemovePickup(object);
                    break;
                }
            }
        }
    }
}

static void race_FindSecret(void)
{
    int found = 1;

    PROFILE_SetSectionData(RACE_track->id, &found, sizeof(found));
    secretFound = 1;
}

static void race_HitHazard(Car *car, TrackObject *object)
{
    switch (object->item) {
    case ITEM_OIL:
        if (car->speed >= 100.0f) {
            if (fabs(car->velocity.x) > fabs(car->push.x))
                car->push.x = (car->push.x + car->velocity.x);
            if (fabs(car->velocity.y) > fabs(car->push.y))
                car->push.y = (car->push.y + car->velocity.y);
            if (fabs(car->speed * 0.025f) > fabs(car->spin))
                car->spin = (EVENT_Random(2) ? -1 : 1) * car->speed * 0.025f;
            car->velocity.x = 0.0f;
            car->velocity.y = 0.0f;
        }
        break;
    case ITEM_SPIKES:
        RACE_PlayCarSound(car, CAR_SOUND_SPIKE);
        car->thrust = 0.0f;
        car->velocity.x *= 0.2f;
        car->velocity.y *= 0.2f;
        RACE_AddDamage(car, 0.075f);
        race_RemoveObject(object);
        break;
    }
}

static void race_RemoveObject(TrackObject *object)
{
    object->active = 0;
}

static void race_RemovePickup(TrackObject *object)
{
    race_RemoveObject(object);
    object->node->occupied = 0;
    pickupCount--;
}

static void race_UseTrick(Car *car)
{
    if (raceState <= STATE_PLAYER_DONE && car->pickup && !car->trick) {
        switch (car->pickup) {
        case PICKUP_TURBO:
            car->boost = turboBoost * 0.001f;
            car->boosting = 1.0f;
            car->trickCount = 1;
            car->trickDelay = 8.0f;
            race_ShowCarMessage(car, EVENT_Random(2) ? "turbo1" : "turbo2");
            break;
        case PICKUP_REPAIR:
            if (car->damage == 0.0f)
                return;
            race_Repair(car, 0.1f);
            break;
        case PICKUP_OIL:
        case PICKUP_SPIKES:
        case PICKUP_SMOKE: {
            ItemType *type = race_GetTrickItem(car->pickup);

            car->trickCount = type->drops;
            car->trickDelay = type->dropDelay;
            race_ShowCarMessage(car, "dirtytrick");
            break;
        }
        }
        car->trick = car->pickup;
        race_SetPickup(car, PICKUP_NONE);
        if (trickTypes[car->trick].sound)
            RACE_PlayCarSound(car, CAR_SOUND_TRICK);
    }
}

static void race_ShowCarMessage(Car *car, char *name)
{
    Hud *hud = race_GetHud(car);

    if (hud)
        race_ShowMessage(hud, name, 0);
}

static ItemType *race_GetTrickItem(int trick)
{
    switch (trick) {
    case PICKUP_OIL:
        return &itemTypes[ITEM_OIL];
    case PICKUP_SPIKES:
        return &itemTypes[ITEM_SPIKES];
    case PICKUP_SMOKE:
        return &itemTypes[ITEM_SMOKE];
    }
    return NULL;
}

static void race_UpdateTrick(Car *car)
{
    if (car->trick) {
        car->trickDelay -= RACE_frameTime;
        if (car->trickDelay < 0.0f) {
            ItemType *type = race_GetTrickItem(car->trick);

            car->trickCount--;
            if (type) {
                int x = ROUND(car->position.x - sin(car->angle) * car->sprite->height * 0.5);
                int y = ROUND(car->position.y - cos(car->angle) * car->sprite->height * 0.5);

                car->trickDelay = type->dropDelay;
                switch (car->trick) {
                case PICKUP_OIL:
                    race_AddItem(x, y, ITEM_OIL, car->number);
                    break;
                case PICKUP_SPIKES:
                    race_AddItem(x, y, ITEM_SPIKES, car->number);
                    break;
                case PICKUP_SMOKE:
                    x += EVENT_RandomRange(-(int)car->zoomedWidth, (int)car->zoomedWidth) / 2;
                    y += EVENT_RandomRange(-(int)car->zoomedWidth, (int)car->zoomedWidth) / 2;
                    race_AddItem(x, y, ITEM_SMOKE, car->number);
                    break;
                }
            }
        }
        if (car->trickCount <= 0) {
            race_StopCarSound(car, CAR_SOUND_TRICK);
            if (car->trick == PICKUP_TURBO) {
                car->boosting = 0.0f;
                car->boost = 1.0f;
            }
            car->trick = PICKUP_NONE;
        }
    }
}

/* A gamepad needs no setup and works along with the keyboard, unless the player has chosen it as a joystick. */
static int race_IsGamepadDown(const Driver *driver, GamepadCommand command)
{
    return driver->controls->device == JOYSTICK_KEYBOARD
        && GAMEPAD_IsDown(command, (int)(driver - RACE_drivers), RACE_setup->mode == RACE_SPLIT_SCREEN ? 2 : 1);
}

static void race_ReadControls(Driver *driver)
{
    int throttle = race_IsGamepadDown(driver, GAMEPAD_ACCELERATE);
    int accelerate = JOYSTICK_IsPressed(driver->controls->joystick, driver->controls->accelerate) || throttle
        || race_IsGamepadDown(driver, GAMEPAD_UP);
    /* A stick that steers can point a little down, which is not meant as braking. */
    int pull = race_IsGamepadDown(driver, GAMEPAD_DOWN) && !throttle;
    int reverse = JOYSTICK_IsPressed(driver->controls->joystick, driver->controls->reverse) || pull
        || race_IsGamepadDown(driver, GAMEPAD_BRAKE);
    int left = JOYSTICK_IsPressed(driver->controls->joystick, driver->controls->left)
        || race_IsGamepadDown(driver, GAMEPAD_LEFT);
    int right = JOYSTICK_IsPressed(driver->controls->joystick, driver->controls->right)
        || race_IsGamepadDown(driver, GAMEPAD_RIGHT);
    int trick = JOYSTICK_IsPressed(driver->controls->joystick, driver->controls->trick)
        || race_IsGamepadDown(driver, GAMEPAD_ACTION);
    int horn = JOYSTICK_IsPressed(driver->controls->joystick, driver->controls->horn)
        || race_IsGamepadDown(driver, GAMEPAD_HORN);

    if (raceState == STATE_COUNTDOWN) {
        Car *car = driver->car;

        if (accelerate)
            race_UpdateRevs(car, 1, 1, 0, 0.0f);
        else
            race_UpdateRevs(car, 0, 1, 0, 0.0f);
        return;
    }
    if (trick)
        race_UseTrick(driver->car);
    if (horn)
        RACE_PlayCarSound(driver->car, CAR_SOUND_HORN);
    else
        race_StopCarSound(driver->car, CAR_SOUND_HORN);
    if (left)
        driver->car->steering = RACE_STEER_LEFT;
    if (right)
        driver->car->steering = RACE_STEER_RIGHT;
    if (!left && !right)
        driver->car->steering = RACE_STEER_NONE;
    if (accelerate && !reverse)
        RACE_Accelerate(driver->car);
    else if (!accelerate && reverse)
        RACE_Brake(driver->car);
    else
        RACE_Coast(driver->car);
}

static void race_UpdateDriver(Driver *driver)
{
    Car *car = driver->car;
    Hud *hud = race_GetHud(car);
    float speed = car->speed;

    if (!race_MoveCar(car))
        return;
    race_UpdateTerrain(car);
    if (car->onTrigger) {
        char name[128];

        switch (car->triggerType) {
        case TRIGGER_LAP_SIGN:
            if (hud) {
                int left = RACE_setup->laps - car->pathLap;

                if (left > 0 && left < RACE_MAX_LAPS) {
                    sprintf(name, "lap%d_0", left);
                    race_ShowMessage(hud, name, 1);
                }
            }
            break;
        case TRIGGER_LAP_SIGN_END:
            if (hud) {
                int left = RACE_setup->laps - car->pathLap;

                if (left > 0 && left < RACE_MAX_LAPS) {
                    sprintf(name, "lap%d_0", left);
                    if (!strcmp(name, hud->message.name))
                        race_StopMessage(&hud->message);
                }
            }
            break;
        case TRIGGER_LAP:
            if (hud) {
                int left = RACE_setup->laps - car->pathLap + 1;

                if (left > 0 && left < RACE_MAX_LAPS) {
                    sprintf(name, "lap%d_0", left);
                    if (!strcmp(name, hud->message.name)) {
                        sprintf(name, "lap%d_1", left);
                        race_ShowMessage(hud, name, 0);
                    }
                }
            }
            race_UpdateLap(driver);
            break;
        case TRIGGER_ENDING:
            if (demo && hud)
                race_ShowMessage(hud, "ending", 0);
            break;
        }
    } else if (car->collided) {
        if (speed > 1.0f && EVENT_GetTime() - car->dustTime > 25) {
            race_AddItem(ROUNDF(car->hitPoint.x), ROUNDF(car->hitPoint.y),
                speed < car->topSpeed * 0.9 ? ITEM_SPARK : ITEM_CRASH, car->number);
            car->dustTime = EVENT_GetTime();
        }
        if (car->triggerType == LINE_CAR)
            RACE_PlayCarSound(car, CAR_SOUND_BUMP);
        else
            RACE_PlayCarSound(car, CAR_SOUND_CRASH);
    }
    if (car->skidding)
        RACE_PlayCarSound(car, CAR_SOUND_SKID);
    else
        race_StopCarSound(car, CAR_SOUND_SKID);
    race_UpdateCarSounds(car);
}

static void race_UpdateTerrain(Car *car)
{
    int width = RACE_track->width / 4;
    int height = RACE_track->height / 4;
    int x = ROUNDF(car->position.x * 0.25f);
    int y = ROUNDF(car->position.y * 0.25f);
    unsigned char index;
    Hud *hud;

    x = CLAMP(x, 0, width);
    y = CLAMP(y, 0, height);
    index = RACE_track->terrainMap->pixels[y * width + x];
    if (index >= RACE_TERRAINS)
        index = 0;
    car->terrain = &RACE_track->terrains[index];
    if (car->terrain->repair != 0.0f) {
        hud = race_GetHud(car);
        if (hud)
            race_ShowMessage(hud, "pitstop", 1);
        race_Repair(car, RACE_frameTime * car->terrain->repair * 0.1f);
    } else {
        hud = race_GetHud(car);
        if (hud && !strcmp(hud->message.name, "pitstop") && SCENE_IsPlaying(&hud->message))
            SCENE_RemoveAnim(&hud->message);
    }
}

static int race_MoveCar(Car *car)
{
    float x = (car->push.x + car->velocity.x) * RACE_frameTime;
    float y = (car->push.y + car->velocity.y) * RACE_frameTime;

    car->position.x += x;
    car->position.y += y;
    if (COL_IsCarFree(car))
        return 1;
    car->position.x -= x;
    car->position.y -= y;
    return 0;
}

static void race_UpdateCarSounds(Car *car)
{
    int i;

    race_UpdateCarSound(car, car->engineSample, CAR_SOUND_ENGINE);
    if (SOUND_IsPlaying(car->hornSample))
        race_UpdateCarSound(car, car->hornSample, CAR_SOUND_HORN);
    for (i = 0; i < CAR_SOUNDS; i++) {
        if (car->sounds[i].buffer && SOUND_IsPlaying(&car->sounds[i]))
            race_UpdateCarSound(car, &car->sounds[i], i);
    }
}

static void race_UpdateLap(Driver *driver)
{
    Car *car = driver->car;
    Hud *hud = race_GetHud(car);
    unsigned int time = EVENT_GetTime() - car->lapStart;

    if (raceState < STATE_FINISHED && driver->nextLap > car->lap) {
        if (car->lap > 0 && car->lap <= RACE_setup->laps)
            car->lapTimes[car->lap - 1] = time;
        if (time < car->bestLap) {
            car->bestLap = time;
            if (!car->computer && time < RACE_setup->bestLap) {
                strcpy(hud->noticeText, LANGUAGE_GetText("race:BESTLAP"));
                hud->noticeTime = 5000;
                RACE_setup->bestLap = car->bestLap;
            }
        }
        car->lap++;
        car->lapStart = EVENT_GetTime();
        if (!car->finished && car->lap > RACE_setup->laps) {
            raceState = STATE_PLAYER_DONE;
            car->finished = 1;
            if (hud) {
                race_ShowMessage(hud, "finish", 0);
                raceState = STATE_FINISHED;
                EVENT_RemoveTimer(raceTimer);
            }
        }
    }
}

static void race_UpdateFrameTime(void)
{
    int now = EVENT_GetTime();

    RACE_frameTime = (now - lastFrameTime) * 0.001f;
    if (RACE_frameTime < 0.0f)
        RACE_frameTime = 0.0f;
    else if (0.1f < RACE_frameTime)
        RACE_frameTime = 0.1f;
    lastFrameTime = now;
}

static void race_DrawWheel(void)
{
    Car *car;
    int frame;

    wheelPhase += RACE_frameTime * 15.0f;
    frame = (int)wheelPhase % 6;
    if (wheelSprite && viewDriver && (car = viewDriver->car) != NULL) {
        Rect source;
        int x, y;

        switch (car->steering) {
        case RACE_STEER_LEFT:
            frame = 6;
            break;
        case RACE_STEER_RIGHT:
            frame = 7;
            break;
        case RACE_STEER_NONE:
            break;
        }
        source.left = frame * WHEEL_SIZE;
        source.top = 0;
        source.right = (frame + 1) * WHEEL_SIZE;
        source.bottom = WHEEL_SIZE;
        x = CLAMP(playerScreen.x, 160, 480) - 50;
        y = CLAMP(playerScreen.y, 120, 360) + 20;
        BITMAP_DrawSprite(WINDRAW_GetBackBuffer(), x, y, wheelSprite, &source, VIEW_RECT, 0);
    }
}

static void race_BalanceDemoCars(void)
{
    Car *tempo = RACE_drivers[0].car;
    Car *rapido = RACE_drivers[1].car;

    if (tempo && rapido) {
        Unrounded lead = (tempo->progress - rapido->progress) * 10.0f - 0.053f;
        Unrounded factor;

        if (lead < 0.0f)
            lead *= 1.5f;
        factor = (Unrounded)(CLAMP(lead, -0.5f, 0.5f) + 1.0);
        rapido->baseTopSpeed = tempo->baseTopSpeed * factor;
        rapido->baseAcceleration = tempo->baseAcceleration * factor;
        rapido->grip = tempo->grip * factor;
        rapido->baseTopSpeed = CLAMP(rapido->baseTopSpeed, tempo->baseTopSpeed * 0.8f, tempo->baseTopSpeed * 1.011f);
        rapido->baseAcceleration =
            CLAMP(rapido->baseAcceleration, tempo->baseAcceleration * 0.9f, tempo->baseAcceleration * 1.011f);
        if (rapido->pathLap == RACE_setup->laps)
            rapido->sneakBias = 0.1f;
        SCENE_SetText(0, 0, "1.1f + 10 * (temp->complete(%f) - rapido->complete(%f)) = %f", tempo->progress,
            rapido->progress, (tempo->progress - rapido->progress) * 10.0f + 1.1f);
        SCENE_SetText(1, 0, "rapido_speed: %f", rapido->baseTopSpeed);
        SCENE_SetText(2, 0, "rapido_accel: %f", rapido->baseAcceleration);
    }
}

static void race_ShowHelp(void)
{
    if (demo && ++helpFrames == 2)
        HELP_Show();
}

static void race_HandleKey(int key)
{
    switch (key) {
    case VK_ESCAPE:
        if (RACE_setup->mode != RACE_DEMO
            && MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("race:CONFIRM"),
                   MSGDLG_YES | MSGDLG_NO)
                != MSGDLG_YES)
            return;
        raceState = STATE_ABORTED;
        race_Finish();
        break;
    case VK_PRIOR:
    case VK_NEXT:
        if (keyRepeatTime > EVENT_GetTime())
            return;
        keyRepeatTime = EVENT_GetTime() + 50;
        if (key == VK_PRIOR) {
            if (hudLevel > 0)
                hudLevel--;
        } else if (key == VK_NEXT) {
            if (hudLevel < HUD_LEVELS - 1)
                hudLevel++;
        }
        break;
    }
}

static void race_Pause(void)
{
    int opaque;

    race_SetPaused();
    race_Draw();
    EVENT_SetCursor(CURSOR_none);
    SCENE_Draw();
    WINDRAW_Flip();
    EVENT_SetCursor(CURSOR_default);
    opaque = LABEL_SetOpaque(1);
    LABEL_Create(&pauseLabel, 0, 0, VIEW_WIDTH, VIEW_HEIGHT, 4);
    WINDRAW_Blt(pauseLabel.surface, 0, 0, WINDRAW_GetBackBuffer(), NULL, 0);
    LABEL_SetOpaque(opaque);
}

static void race_SetPaused(void)
{
    paused = 1;
}

static void race_Resume(void)
{
    EVENT_SetCursor(CURSOR_none);
    LABEL_Destroy(&pauseLabel);
    race_Draw();
    SCENE_Draw();
    WINDRAW_Flip();
    race_SetRunning();
}

static void race_SetRunning(void)
{
    paused = 0;
}

void RACE_SetDefaultControls(ControlSet *set, int player, int device)
{
    const ControlSet *defaults = NULL;
    Joystick *joystick = NULL;

    switch (device) {
    case JOYSTICK_KEYBOARD:
        joystick = JOYSTICK_GetKeyboard();
        switch (player) {
        case 0:
            defaults = &keyboardControls[0];
            break;
        case 1:
            defaults = &keyboardControls[1];
            break;
        }
        break;
    case JOYSTICK_FIRST:
    case JOYSTICK_SECOND:
        switch (player) {
        case 0:
            defaults = &joystickControls[0];
            joystick = JOYSTICK_Get(0);
            break;
        case 1:
            defaults = &joystickControls[1];
            joystick = JOYSTICK_Get(1);
            break;
        }
        break;
    }
    *set = *defaults;
    set->device = device;
    set->joystick = joystick;
}
