#include "racing/path.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/package.h"
#include "engine/platform.h"
#include "racing/collision.h"

#define PI 3.14159265f
#define HALF_PI 1.57079633f

#define ROUTE_TYPES 4
#define ROUTE_REPAIR 2

/* In path distance units */
#define SEARCH_DISTANCE 12
#define SKIP_DISTANCE 18
#define LAP_MARGIN 24

#define STUCK_SECONDS 2.5f
#define SIGHT_SPEED 350.0
#define STEER_THRESHOLD 0.0025

#define MIN_ZOOM 0.45f
#define MAX_ZOOM 1.45f

/* Seconds a computer car backs up after it has not turned for a while or has hit a car */
#define REVERSE_UNIT 0.01f
#define REVERSE_SPREAD 40
#define CRASH_REVERSE_SPREAD 10
#define REVERSE_MIN 0.1f

/* Hundredths of a second added at random to the shortest time without a new honk */
#define HORN_UNIT 0.01f
#define HORN_PAUSE_SPREAD 500
#define HORN_PAUSE_MIN 5.0f
#define HORN_SPREAD 75
#define HORN_MIN 0.25f

/* What the driver looks at ahead to decide whether to slow down */
#define BRAKE_SIGHT 200
#define BRAKE_SIGHT_SPEED_SHARE 0.8f
#define BRAKE_WEIGHT 1.0f
#define COAST_DISTANCE 0.75
#define COAST_SPEED 25.0f

#define MIN_SPEED_LIMIT 0.1f
#define BRAKE_MARGIN 0.25

#define BLOCKED_TURN 0.1f
#define STEERING_SCALE 0.05f
/* Nodes ahead to steer by at full speed, besides the next one */
#define STEER_NODES 8.0f

/* The narrow sight straight ahead and the wide one to the side */
#define SIDE_SIGHT 30
#define SIDE_SIGHT_SPEED_SHARE 0.25f
#define FRONT_SIGHT 150
#define FRONT_SIGHT_SPEED_SHARE 0.6f
#define FRONT_SIGHT_WEIGHT 0.75f
#define BLOCKED_THREAT 0.1f
#define THREAT_SCALE 25.0f

/* How near another car has to be to block a side */
#define SIDE_AHEAD 2.0f
#define SIDE_BEHIND 1.0f
#define SIDE_DISTANCE 50.0f

typedef struct {
    int x;
    int y;
    unsigned int order;
    float speedLimit;
} PathRecord;

static int path_CompareNodes(const void *a, const void *b);
static void path_UpdatePosition(Driver *driver);
static PathNode *path_GetNextNode(PathNode *node, Car *car);
static Unrounded path_GetNodeDistance(PathNode *node, Driver *driver);
static Unrounded path_GetDistance(int x1, int y1, int x2, int y2);
static void path_FollowSpeed(Driver *driver);
static int path_GetSightDistance(Car *car, int distance, float speedShare);
static int path_Look(Driver *driver, RaceHit *hit, float angle, int distance, int hazards, int pickups, int walls);
static Unrounded path_GetSteering(Driver *driver);
static void path_GetDirection(Driver *driver, Vector *direction);
static void path_Normalize(Vector *vector);
static Unrounded path_AvoidLeft(Driver *driver, int *type);
static Unrounded path_GetSightAngle(Car *car, float low, float high);
static Unrounded path_GetThreat(Driver *driver, float angle, int distance, int *carNumber);
static Unrounded path_AvoidRight(Driver *driver, int *type);
static int path_IsLeftFree(Driver *driver);
static int path_IsSideFree(Driver *driver, int side);
static int path_IsRightFree(Driver *driver);
static float path_GetZoom(void);
static Driver *path_GetDrivers(void);
static int path_GetCarCount(void);

static Path *loadedPath;

int PATH_LoadRacePath(char *file, Track *track)
{
    File *input;
    int header[2];
    PathRecord record;
    PathNode *node;
    int i;

    input = GAME_OpenFile(file);
    if (!input) {
        DEBUG_Warning("PATH_LoadRacePath(%s):\nGAME_OpenFile() failed", file);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), file);
    }
    FILE_Read(header, sizeof(header), 1, input);
    track->path.count = header[0];
    track->path.nodes = malloc(track->path.count * sizeof(PathNode));
    if (!track->path.nodes) {
        DEBUG_Warning("PATH_LoadRacePath(%s):\nUnable to allocate memory for node list!", file);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    memset(track->path.nodes, 0, track->path.count * sizeof(PathNode));
    for (i = 0; i < track->path.count; i++) {
        node = &track->path.nodes[i];
        FILE_Read(&record, sizeof(record), 1, input);
        node->value = record.speedLimit;
        node->x = record.x;
        node->y = record.y;
        node->distance = record.order >> 16;
        node->type = record.order & 0xffff;
    }
    FILE_Close(input);
    qsort(track->path.nodes, track->path.count, sizeof(PathNode), path_CompareNodes);
    track->path.length = track->path.nodes[track->path.count - 1].distance;
    for (i = 0; i < track->path.count; i++)
        track->path.nodes[i].index = i;
    loadedPath = &track->path;
    return 1;
}

static int path_CompareNodes(const void *a, const void *b)
{
    const PathNode *first = a;
    const PathNode *second = b;

    if (first->distance < second->distance)
        return -1;
    if (first->distance > second->distance)
        return 1;
    if (first->type < second->type)
        return -1;
    return first->type > second->type;
}

void PATH_FreeRacePath(Track *track)
{
    free(track->path.nodes);
    loadedPath = NULL;
}

void PATH_Drive(Driver *driver)
{
    RaceHit hit;
    float turn;
    Unrounded steering;
    float right;
    int leftType;
    int rightType;

    /* The original leaves these unset when a ray hits nothing, and what is left on the stack differs */
    leftType = INT_MIN;
    rightType = INT_MAX;
    path_UpdatePosition(driver);
    if (!driver->car->computer)
        return;
    if (driver->car->damage >= 1.0f) {
        RACE_Coast(driver->car);
        return;
    }
    if (driver->car->reverseTime <= 0.0f) {
        if (!driver->car->turned && !driver->car->turnedBefore)
            driver->car->reverseTime = EVENT_Random(REVERSE_SPREAD) * REVERSE_UNIT + REVERSE_MIN;
        if (driver->car->hitCar)
            driver->car->reverseTime = EVENT_Random(CRASH_REVERSE_SPREAD) * REVERSE_UNIT + REVERSE_MIN;
    }
    if (driver->car->reverseTime > 0.0f) {
        driver->car->reverseTime = MAX(driver->car->reverseTime - PATH_GetFrameTime(), 0.0f);
        driver->car->steering = RACE_STEER_NONE;
        if (driver->car->movingForward)
            RACE_Brake(driver->car);
        else
            RACE_Accelerate(driver->car);
        return;
    }
    driver->hornTime -= MIN(driver->hornTime, PATH_GetFrameTime());
    if (driver->hornTime == 0.0f && SOUND_IsPlaying(driver->car->hornSample)) {
        SOUND_Stop(driver->car->hornSample);
        driver->hornTime = EVENT_Random(HORN_PAUSE_SPREAD) * HORN_UNIT + HORN_PAUSE_MIN;
    }
    if (RACE_CanRepair(driver->car) && driver->car->terrain->repair > 0.0f) {
        RACE_Coast(driver->car);
    } else if (path_Look(driver, &hit, 0.0f, path_GetSightDistance(driver->car, BRAKE_SIGHT, BRAKE_SIGHT_SPEED_SHARE),
                   1, 0, 1)
        && driver->car->sightWeights[hit.type] >= BRAKE_WEIGHT) {
        if (hit.distance >= COAST_DISTANCE && driver->car->speed >= COAST_SPEED)
            RACE_Coast(driver->car);
        else
            RACE_Brake(driver->car);
    } else {
        path_FollowSpeed(driver);
    }

    turn = path_GetSteering(driver);
    right = path_AvoidRight(driver, &rightType);
    steering = right - path_AvoidLeft(driver, &leftType);
    if (leftType != rightType)
        steering += turn;
    else
        steering = turn;
    if (steering > STEER_THRESHOLD)
        driver->car->steering = RACE_STEER_RIGHT;
    else if (steering < -STEER_THRESHOLD)
        driver->car->steering = RACE_STEER_LEFT;
    else
        driver->car->steering = RACE_STEER_NONE;
}

static void path_UpdatePosition(Driver *driver)
{
    float best;
    Unrounded distance;
    float x;
    float y;
    int from;
    int to;
    int current;
    int previous;
    int i;

    from = (driver->node->distance + loadedPath->length - SEARCH_DISTANCE) % loadedPath->length;
    to = (driver->node->distance + SEARCH_DISTANCE) % loadedPath->length;
    best = FLT_MAX;
    for (i = 0; i < loadedPath->count; i++) {
        if (from < to) {
            if (loadedPath->nodes[i].distance < from || loadedPath->nodes[i].distance > to)
                continue;
        } else if (loadedPath->nodes[i].distance < from && loadedPath->nodes[i].distance > to) {
            continue;
        }
        distance = path_GetNodeDistance(&loadedPath->nodes[i], driver);
        if (distance < best) {
            best = distance;
            driver->node = &loadedPath->nodes[i];
        }
    }

    current = driver->node->distance;
    driver->node = path_GetNextNode(driver->node, driver->car);
    if (driver->node->distance != driver->nodeDistance) {
        if (driver->node->distance > driver->nodeDistance
            && driver->node->distance < driver->nodeDistance + SKIP_DISTANCE)
            driver->nodeDistance = driver->node->distance;
        if (driver->nodeDistance >= loadedPath->length - SKIP_DISTANCE && current > driver->node->distance) {
            driver->nodeDistance = driver->node->distance;
            driver->nextLap++;
        }
    }
    if (driver->node->distance != driver->car->pathDistance)
        driver->stuckTime = STUCK_SECONDS;
    if (driver->car->computer && driver->car->damage < 1.0f && !RACE_IsOnScreen(driver->car)) {
        driver->stuckTime -= PATH_GetFrameTime();
        if (driver->stuckTime <= 0.0f) {
            x = driver->car->position.x;
            y = driver->car->position.y;
            driver->car->position.x = (float)driver->node->x;
            driver->car->position.y = (float)driver->node->y;
            if (COL_IsCarFree(driver->car)) {
                RACE_PlayCarSound(driver->car, CAR_SOUND_TELEPORT);
            } else {
                driver->car->position.x = x;
                driver->car->position.y = y;
            }
            driver->stuckTime = STUCK_SECONDS;
        }
    }

    previous = driver->car->pathDistance;
    driver->car->pathDistance = driver->node->distance;
    if (previous >= loadedPath->length - LAP_MARGIN && driver->car->pathDistance <= LAP_MARGIN) {
        driver->car->pathLap++;
        return;
    }
    if (driver->car->pathDistance >= loadedPath->length - LAP_MARGIN && previous <= LAP_MARGIN)
        driver->car->pathLap--;
}

static PathNode *path_GetNextNode(PathNode *node, Car *car)
{
    int type;
    int i;

    type = RACE_CanRepair(car) ? ROUTE_REPAIR : node->type;
    for (i = node->index + 1; i < loadedPath->count; i++) {
        if (loadedPath->nodes[i].distance > node->distance + 1)
            break;
        if (loadedPath->nodes[i].distance > node->distance && loadedPath->nodes[i].type == type)
            return &loadedPath->nodes[i];
    }
    if (i == loadedPath->count) {
        for (i = 0; i < ROUTE_TYPES; i++) {
            if (loadedPath->nodes[i].type == type)
                return &loadedPath->nodes[i];
        }
    }
    for (i = node->index + 1; i < loadedPath->count; i++) {
        if (loadedPath->nodes[i].distance > node->distance && loadedPath->nodes[i].type == 0)
            return &loadedPath->nodes[i];
    }
    return loadedPath->nodes;
}

static Unrounded path_GetNodeDistance(PathNode *node, Driver *driver)
{
    return path_GetDistance(node->x, node->y, (int)driver->car->position.x, (int)driver->car->position.y)
        * (&driver->car->normalBias)[node->type];
}

static Unrounded path_GetDistance(int x1, int y1, int x2, int y2)
{
    return (Unrounded)sqrt((double)((x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2)));
}

static void path_FollowSpeed(Driver *driver)
{
    float limit;
    Unrounded over;

    limit = driver->node->value;
    over = -1.0f;
    if (limit > 0.0f)
        over = driver->car->speed / driver->car->topSpeed - CLAMP(limit, MIN_SPEED_LIMIT, 1.0f);
    if (over < 0.0f)
        RACE_Accelerate(driver->car);
    else if (over < BRAKE_MARGIN)
        RACE_Coast(driver->car);
    else
        RACE_Brake(driver->car);
}

static int path_GetSightDistance(Car *car, int distance, float speedShare)
{
    float length = (float)distance;

    return (int)((fabs(car->speed) * (length * speedShare) * (1.0 / SIGHT_SPEED) + (1.0f - speedShare) * length)
        * path_GetZoom());
}

static int path_Look(Driver *driver, RaceHit *hit, float angle, int distance, int hazards, int pickups, int walls)
{
    RaceRay ray;
    float length;

    length = (float)distance;
    ray.fromX = driver->car->position.x;
    ray.fromY = driver->car->position.y;
    ray.toX = (Unrounded)cos(driver->car->angle - HALF_PI + angle) * length + driver->car->position.x;
    ray.toY = driver->car->position.y - (Unrounded)sin(driver->car->angle - HALF_PI + angle) * length;
    ray.car = driver->car->number;
    ray.range = distance;
    ray.hazards = hazards;
    ray.pickups = pickups;
    ray.walls = walls;
    return RACE_CastRay(&ray, hit);
}

static Unrounded path_GetSteering(Driver *driver)
{
    Vector heading;
    Vector direction;
    Unrounded cross;
    float dot;
    Unrounded turn;

    heading.x = (float)cos(driver->car->angle - HALF_PI);
    heading.y = -(float)sin(driver->car->angle - HALF_PI);
    path_GetDirection(driver, &direction);
    cross = (Unrounded)direction.x * heading.y - (Unrounded)direction.y * heading.x;
    dot = (Unrounded)direction.x * heading.x + (Unrounded)direction.y * heading.y;
    if (cross < 0.0f)
        turn = (float)((1.0f - dot) * driver->car->trackWeight);
    else if (cross > 0.0f)
        turn = (float)-((1.0f - dot) * driver->car->trackWeight);
    else
        turn = 0.0f;
    if (turn > 0.0f && !path_IsRightFree(driver))
        turn = (float)(turn * BLOCKED_TURN);
    if (turn < 0.0f && !path_IsLeftFree(driver))
        turn *= BLOCKED_TURN;
    return turn * STEERING_SCALE;
}

static void path_GetDirection(Driver *driver, Vector *direction)
{
    Vector position;
    PathNode *node;
    int steps;
    int i;

    steps = 1 - (int)(driver->car->speed / driver->car->topSpeed * -STEER_NODES);
    position = driver->car->position;
    node = driver->node;
    direction->x = 0.0f;
    direction->y = 0.0f;
    for (i = 0; i < steps; i++) {
        direction->x += node->x - position.x;
        direction->y += node->y - position.y;
        node = path_GetNextNode(node, driver->car);
    }
    path_Normalize(direction);
}

static void path_Normalize(Vector *vector)
{
    Unrounded length;

    length = (Unrounded)sqrt((Unrounded)vector->x * vector->x + (Unrounded)vector->y * vector->y);
    vector->x /= length;
    vector->y /= length;
}

static Unrounded path_AvoidLeft(Driver *driver, int *type)
{
    float threat;

    threat = path_GetThreat(driver, -path_GetSightAngle(driver->car, PI / 3, PI / 2),
        path_GetSightDistance(driver->car, SIDE_SIGHT, SIDE_SIGHT_SPEED_SHARE), NULL);
    threat += path_GetThreat(driver, -path_GetSightAngle(driver->car, (float)(PI / 25), PI / 4),
                  path_GetSightDistance(driver->car, FRONT_SIGHT, FRONT_SIGHT_SPEED_SHARE), type)
        * FRONT_SIGHT_WEIGHT;
    if (!path_IsLeftFree(driver))
        return (Unrounded)threat * BLOCKED_THREAT;
    return threat;
}

static Unrounded path_GetSightAngle(Car *car, float low, float high)
{
    Unrounded angle;

    angle = (Unrounded)(high - fabs(car->speed) * (high - low) * (1.0 / SIGHT_SPEED));
    return CLAMP(angle, low, high);
}

static Unrounded path_GetThreat(Driver *driver, float angle, int distance, int *carNumber)
{
    RaceHit hit;

    if (!path_Look(driver, &hit, angle, distance, 1, 1, 1))
        return 0.0f;
    if (hit.type == RACE_HIT_CAR && hit.distance < driver->car->hornChance && driver->hornTime == 0.0f) {
        RACE_SoundHorn(driver->car);
        driver->hornTime = EVENT_Random(HORN_SPREAD) * HORN_UNIT + HORN_MIN;
    }
    if (carNumber)
        *carNumber = hit.car;
    return (1.0f - hit.distance) * (THREAT_SCALE / distance * driver->car->sightWeights[hit.type]);
}

static Unrounded path_AvoidRight(Driver *driver, int *type)
{
    float threat;

    threat = path_GetThreat(driver, path_GetSightAngle(driver->car, PI / 3, PI / 2),
        path_GetSightDistance(driver->car, SIDE_SIGHT, SIDE_SIGHT_SPEED_SHARE), NULL);
    threat += path_GetThreat(driver, path_GetSightAngle(driver->car, (float)(PI / 25), PI / 4),
                  path_GetSightDistance(driver->car, FRONT_SIGHT, FRONT_SIGHT_SPEED_SHARE), type)
        * FRONT_SIGHT_WEIGHT;
    if (!path_IsRightFree(driver))
        return (Unrounded)threat * BLOCKED_THREAT;
    return threat;
}

static int path_IsLeftFree(Driver *driver)
{
    return path_IsSideFree(driver, 1);
}

static int path_IsSideFree(Driver *driver, int side)
{
    Driver *drivers;
    Driver *other;
    Unrounded angle;
    Vector forward;
    float position;
    float behind;
    Unrounded distance;
    int count;
    int i;

    count = path_GetCarCount();
    drivers = path_GetDrivers();
    angle = side * HALF_PI + driver->car->angle;
    forward.x = (float)sin(angle);
    forward.y = (float)cos(angle);
    position = (Unrounded)cos(angle) * driver->car->position.y + (Unrounded)forward.x * driver->car->position.x;
    for (i = 0; i < count; i++) {
        other = &drivers[i];
        behind = (float)(driver->car->pathDistance - other->car->pathDistance);
        if (driver == other && behind <= SIDE_AHEAD && (behind <= 0.0f || driver->car->speed <= other->car->speed)
            && behind >= -SIDE_BEHIND && (behind >= 0.0f || driver->car->speed >= other->car->speed)) {
            distance = (Unrounded)forward.y * other->car->position.y + (Unrounded)forward.x * other->car->position.x
                - position;
            if (distance > 0.0f && distance < SIDE_DISTANCE)
                return 0;
        }
    }
    return 1;
}

static int path_IsRightFree(Driver *driver)
{
    return path_IsSideFree(driver, -1);
}

void PATH_SetZoom(float zoom)
{
    RACE_zoom = CLAMP(zoom, MIN_ZOOM, MAX_ZOOM);
    PATH_ZoomCars();
}

static float path_GetZoom(void)
{
    return RACE_zoom;
}

float PATH_GetFrameTime(void)
{
    return RACE_frameTime;
}

Track *PATH_GetTrack(void)
{
    return RACE_track;
}

static Driver *path_GetDrivers(void)
{
    return RACE_drivers;
}

static int path_GetCarCount(void)
{
    return RACE_setup->carCount;
}

void PATH_ZoomCars(void)
{
    Car *car;
    int i;

    if (RACE_setup) {
        for (i = 0; i < RACE_setup->carCount; i++) {
            car = RACE_drivers[i].car;
            if (car) {
                car->zoomedWidth = RACE_zoom * car->width;
                car->zoomedHeight = RACE_zoom * car->height;
            }
        }
    }
}
