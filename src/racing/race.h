#pragma once

#include "engine/joystick.h"
#include "engine/rect.h"
#include "engine/scene.h"
#include "engine/sound.h"
#include "engine/utils.h"
#include "racing/bitmap.h"
#include "racing/blit.h"

#define CONTROL_SETS 3

#define RACE_MAX_CARS 4
#define RACE_ORIGINAL_TRACKS 6
#define RACE_PLAYERS 2
#define RACE_MAX_LAPS 8
#define RACE_NAME_SIZE 32
#define RACE_WHEELS 4
#define RACE_TERRAINS 16
#define RACE_CAR_IMAGES 4
#define RACE_SIGHT_TYPES 5
#define RACE_TRACK_SOUND_TYPES 5
#define RACE_NO_TIME 0x7fffffff

typedef enum {
    RACE_SINGLE,
    RACE_DEMO,
    RACE_SPLIT_SCREEN
} RaceMode;

typedef enum {
    RACE_STEER_LEFT,
    RACE_STEER_RIGHT,
    RACE_STEER_NONE
} RaceSteering;

typedef enum {
    CAR_SOUND_CRASH,
    CAR_SOUND_BUMP,
    CAR_SOUND_PICKUP,
    CAR_SOUND_SKID,
    CAR_SOUND_SPIKE,
    CAR_SOUND_BRAKE,
    CAR_SOUND_TELEPORT,
    CAR_SOUND_TRICK,
    CAR_SOUND_HORN,
    CAR_SOUND_ENGINE,
    CAR_SOUNDS = CAR_SOUND_HORN
} CarSound;

typedef enum {
    RACE_HIT_NONE,
    RACE_HIT_PICKUP,
    RACE_HIT_CAR,
    RACE_HIT_WALL,
    RACE_HIT_HAZARD
} RaceHitType;

typedef struct {
    float x;
    float y;
} Vector;

typedef struct {
    int accelerate;
    int reverse;
    int left;
    int right;
    int trick;
    int horn;
    int device;
    Joystick *joystick;
} ControlSet;

typedef struct {
    ControlSet sets[CONTROL_SETS];
    int selected;
} Controls;

typedef struct {
    float friction;
    float pitch;
    float volume;
    float repair;
} Terrain;

typedef struct {
    int number;
    char *name;
    Sprite *sprite;
    Sprite *images[RACE_CAR_IMAGES];
    Sprite *shadow;
    Texture texture;
    int redraw;
    Sound *engineSample;
    Sound *hornSample;
    Sound sounds[CAR_SOUNDS];
    float baseAcceleration;
    float baseTopSpeed;
    float width;
    float height;
    float zoomedWidth;
    float zoomedHeight;
    float braking;
    float turning;
    float grip;
    float mass;
    float shield;
    int wheelCount;
    int gearCount;
    float revs;
    float acceleration;
    float topSpeed;
    float reverseAcceleration;
    float reverseSpeed;
    float normalBias;
    float sneakBias;
    float damagedBias;
    float secretBias;
    float sightWeights[RACE_SIGHT_TYPES];
    float trackWeight;
    float hornChance;
    Vector position;
    Vector velocity;
    float speed;
    float angle;
    float thrust;
    float boost;
    float boosting;
    float catchUp;
    float shiftDelay;
    float damage;
    float damageScale;
    float damageSmokeTime;
    Vector wheels[RACE_WHEELS];
    Vector previousWheels[RACE_WHEELS];
    int computer;
    int skidding;
    int reversing;
    int lap;
    int pathLap;
    int pathDistance;
    int place;
    const Terrain *terrain;
    int dustTime;
    RaceSteering steering;
    int finished;
    int wrongWay;
    int pickup;
    int trick;
    int trickCount;
    float trickDelay;
    unsigned int lapTimes[RACE_MAX_LAPS];
    unsigned int lapStart;
    unsigned int bestLap;
    unsigned int time;
    float progress;
    Vector push;
    float spin;
    int turned;
    int turnedBefore;
    float reverseTime;
    int movingForward;
    int hitCar;
    int collided;
    Vector hitPoint;
    int onTrigger;
    int triggerType;
    float difficulty;
} Car;

typedef struct {
    int x;
    int y;
    Sprite *sprite;
    int onTop;
} TrackOverlay;

typedef struct {
    Sound sound;
    int type;
    float x;
    float y;
} TrackSound;

typedef struct {
    TrackSound *items;
    int count;
    Sound *samples[RACE_TRACK_SOUND_TYPES];
} TrackSounds;

typedef struct {
    int x;
    int y;
    int index;
    int distance;
    int type;
    float value;
    int occupied;
} PathNode;

typedef struct {
    PathNode *nodes;
    int count;
    int length;
} Path;

typedef struct CollisionMap CollisionMap;

typedef struct {
    int id;
    int award;
    int width;
    int height;
    Surface *image;
    Surface *cleanImage;
    Surface *videoImage;
    int scrollX;
    int scrollY;
    int startX[RACE_MAX_CARS];
    int startY[RACE_MAX_CARS];
    float startAngle;
    int unused[2];
    int mapWidth;
    int mapHeight;
    Surface *map;
    CollisionMap *collision;
    Path path;
    TrackSounds *sounds;
    int overlayCount;
    TrackOverlay *overlays;
    Bitmap *terrainMap;
    Terrain terrains[RACE_TERRAINS];
    float difficulty;
    float speed;
} Track;

typedef struct {
    ControlSet *controls;
    Car *car;
    Rect view;
    int nodeDistance;
    int nextLap;
    PathNode *node;
    float stuckTime;
    float hornTime;
    float revTarget;
    int number;
} Driver;

typedef struct {
    char track[RACE_NAME_SIZE];
    char cars[RACE_MAX_CARS][RACE_NAME_SIZE];
    int laps;
    int carCount;
    RaceMode mode;
    unsigned int bestLap;
    int pickups;
    Controls controls[RACE_PLAYERS];
    int raceLevel;
    int lapLevel;
} RaceSetup;

typedef struct {
    float fromX;
    float fromY;
    float toX;
    float toY;
    int car;
    int range;
    int hazards;
    int pickups;
    int walls;
} RaceRay;

typedef struct {
    RaceHitType type;
    float distance;
    int x;
    int y;
    int car;
} RaceHit;

extern Scene RACE_scene;
extern RaceSetup *RACE_setup;
extern Track *RACE_track;
extern Driver RACE_drivers[RACE_MAX_CARS];
extern float RACE_zoom;
extern float RACE_frameTime;

void RACE_FormatTime(char *text, unsigned int time);
int RACE_IsOnScreen(Car *car);
void RACE_SanitizeCar(Car *car);
void RACE_SoundHorn(Car *car);
void RACE_Accelerate(Car *car);
void RACE_Brake(Car *car);
void RACE_Coast(Car *car);
void RACE_AddDamage(Car *car, float amount);
int RACE_CanRepair(Car *car);
void RACE_PlayCarSound(Car *car, CarSound sound);
int RACE_CastRay(RaceRay *ray, RaceHit *hit);
int RACE_LoadTrack(char *path);
Car *RACE_LoadCar(char *path, int computer);
void RACE_SetDefaultControls(ControlSet *set, int player, int device);
