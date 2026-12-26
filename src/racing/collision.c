#include "racing/collision.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "engine/debug.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/package.h"
#include "engine/platform.h"
#include "racing/path.h"

#define PI 3.14159265f

/* The type of a line: cars and walls block, positive types only trigger */
#define LINE_CAR -3
#define LINE_SOFT_WALL -2
#define LINE_WALL -1

/* The ends of a line as points */
#define START(line) ((Vector *)&(line)->x0)
#define END(line) ((Vector *)&(line)->x1)

#define BOX_CORNERS 4

#define SPARE_LINES 16
#define NO_SIDE -1
#define MAX_BOUNCES 3

#define SPRITE_WIDTHS_PER_OFFSET 12.0f
#define INNER_WIDTH_MARGIN 10.0f
#define INNER_HEIGHT_MARGIN 20.0f

#define WEIGHT_SCALE 350.0f
/* The share of the difference in speed along the cars that is evened out in a hit */
#define CAR_FRICTION 0.05f
#define CAR_DAMAGE 0.000125f

#define SOFT_WALL_DAMAGE 0.000125f
#define WALL_DAMAGE 0.00025f
#define MIN_WALL_DAMAGE 0.0025f
/* The length of the direction a car is projected along after hitting a wall, which is normalized anyway */
#define WALL_DIRECTION_SCALE 0.05f

#define MIN_LENGTH_SQUARED 0.0001f
/* How squarely a side has to face the way the car moves to be checked */
#define MIN_FACING 0.001f
#define SHORT_STEP_SQUARED 625.0f
/* Stop a little short of what is hit */
#define BACK_OFF 0.8f

#define MATRIX_SIZE 3

typedef struct {
    int x;
    int y;
    int unused[2];
} PointRecord;

typedef struct {
    int from;
    int to;
    int type;
} LineRecord;

/* A point is inside when its dot product with normal is at least distance */
typedef struct {
    Vector normal;
    float distance;
} Plane;

/* The area a side of a car sweeps over in one step */
typedef struct {
    Vector corners[BOX_CORNERS];
    Plane sides[BOX_CORNERS];
    Vector axisU;
    Vector axisV;
    Vector backU;
    Vector backV;
    Vector normalU;
    Vector normalV;
    Vector origin;
    float inverseLengthU;
    float inverseLengthV;
    float matrix[MATRIX_SIZE][MATRIX_SIZE];
    float inverse[MATRIX_SIZE][MATRIX_SIZE];
} Box;

typedef struct {
    Vector min;
    Vector max;
    Plane sides[BOX_CORNERS];
} Bounds;

/* In a box, x runs across the side of the car and y along the step */
typedef struct {
    float x;
    float y;
    int side;
} BoxPoint;

typedef struct {
    int blocked;
    int triggered;
    float distance;
    Vector point;
    Vector normal;
    CollisionLine *line;
    int trigger;
} Hit;

static void col_GetBoxCorners(Car *car, Vector *corners, float width, float height);
static void col_Rotate(Vector *result, float angle, float x, float y);
static void col_MakeCarLines(Car *car, Vector *corners, CollisionLine *lines);
static int col_IsOnLine(CollisionLine *line, Vector *point);
static void col_Slide(Car *car, Vector *wall, float damagePerImpact);
static void col_Project(float *x, float *y, float directionX, float directionY);
static Unrounded col_GetGlancing(Vector *a, Vector *b);
static Unrounded col_GetCosine(Vector *a, Vector *b);
static void col_HitCar(Car *car, Car *other, Vector *normal, Track *track);
static void col_SetCarMotion(Car *car, Vector motion);

static Plane boxEdges[] = {
    {{1.0f, 0.0f}, 0.0f},
    {{0.0f, -1.0f}, -1.0f},
    {{-1.0f, 0.0f}, -1.0f},
};

void COL_Normalize(Vector *vector)
{
    Unrounded length;

    length = (Unrounded)sqrt((Unrounded)vector->x * vector->x + (Unrounded)vector->y * vector->y);
    vector->x /= length;
    vector->y /= length;
}

CollisionMap *COL_LoadCollisionData(char *path)
{
    File *file;
    CollisionMap *map;
    Vector *points;
    PointRecord point;
    LineRecord line;
    int header[2];
    int i;

    file = GAME_OpenFile(path);
    if (!file) {
        DEBUG_Warning("COL_LoadCollisionData(%s):\nGAME_OpenFile() failed", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:FAILEDLOAD"), path);
    }
    FILE_Read(header, sizeof(header), 1, file);
    map = malloc(sizeof(CollisionMap));
    if (!map) {
        DEBUG_Warning("COL_LoadCollisionData(%s):\nUnable to allocate memory for collision data!", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    memset(map, 0, sizeof(CollisionMap));
    points = malloc(header[0] * sizeof(Vector));
    if (!points) {
        DEBUG_Warning("COL_LoadCollisionData(%s):\nUnable to allocate memory for point list!", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    map->lines = malloc((header[1] + SPARE_LINES) * sizeof(CollisionLine));
    memset(map->lines, 0, (header[1] + SPARE_LINES) * sizeof(CollisionLine));
    if (!map->lines) {
        DEBUG_Warning("COL_LoadCollisionData(%s):\nUnable to allocate memory for collision lines!", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    map->nearby = malloc((header[1] + SPARE_LINES) * sizeof(CollisionLine));
    if (!map->nearby) {
        DEBUG_Warning("COL_LoadCollisionData(%s):\nUnable to allocate memory for collision lines!", path);
        DEBUG_Error(LANGUAGE_GetText("gameh:OUTOFMEMORY"));
    }
    for (i = 0; i < header[0]; i++) {
        FILE_Read(&point, sizeof(point), 1, file);
        points[i].x = (float)point.x;
        points[i].y = (float)point.y;
    }
    for (i = 0; i < header[1]; i++) {
        FILE_Read(&line, sizeof(line), 1, file);
        *START(&map->lines[i]) = points[line.from];
        *END(&map->lines[i]) = points[line.to];
        map->lines[i].type = line.type;
        map->lines[i].id = -1 - i;
        map->lines[i].unused = 0;
    }
    FILE_Close(file);
    free(points);
    map->count = header[1];
    map->fixedCount = header[1];
    map->nearbyCount = 0;
    map->capacity = header[1] + SPARE_LINES;
    return map;
}

void COL_FreeCollisionData(CollisionMap *map)
{
    free(map->lines);
    free(map->nearby);
    free(map);
}

static void col_GetCarCorners(Car *car, Vector *corners)
{
    col_GetBoxCorners(car, corners, car->zoomedWidth, car->zoomedHeight);
}

static void col_GetBoxCorners(Car *car, Vector *corners, float width, float height)
{
    Vector box[BOX_CORNERS];
    float halfWidth;
    float halfHeight;
    float offset;
    float y;
    int i;

    halfWidth = width * 0.5f;
    box[0].x = -halfWidth;
    halfHeight = height * 0.5f;
    offset = car->sprite->width * INVERSE(SPRITE_WIDTHS_PER_OFFSET);
    box[0].y = -halfHeight - offset;
    box[1].x = halfWidth;
    box[1].y = -halfHeight - offset;
    box[2].x = halfWidth;
    box[2].y = halfHeight - offset;
    box[3].x = -halfWidth;
    box[3].y = halfHeight - offset;
    for (i = 0; i < BOX_CORNERS; i++) {
        col_Rotate(&corners[i], -(car->angle + PI), box[i].x, box[i].y);
        corners[i].x += car->position.x;
        y = car->position.y;
        corners[i].y += y;
    }
}

static void col_Rotate(Vector *result, float angle, float x, float y)
{
    double cosine = cos(angle);
    double sine = sin(angle);

    result->x = (float)(x * cosine - y * sine);
    result->y = (float)(x * sine + y * cosine);
}

static void col_GetInnerCarCorners(Car *car, Vector *corners)
{
    col_GetBoxCorners(car, corners, car->zoomedWidth - INNER_WIDTH_MARGIN, car->zoomedHeight - INNER_HEIGHT_MARGIN);
}

void COL_GetCarRect(Car *car, Rect *rect)
{
    Vector corners[BOX_CORNERS];
    float left;
    float top;
    float right;
    float bottom;
    int i;

    col_GetCarCorners(car, corners);
    left = corners[0].x;
    for (i = 1; i < BOX_CORNERS; i++)
        if (left > corners[i].x)
            left = corners[i].x;
    top = corners[0].y;
    for (i = 1; i < BOX_CORNERS; i++)
        if (top > corners[i].y)
            top = corners[i].y;
    right = corners[0].x;
    for (i = 1; i < BOX_CORNERS; i++)
        if (right < corners[i].x)
            right = corners[i].x;
    bottom = corners[0].y;
    for (i = 1; i < BOX_CORNERS; i++)
        if (bottom < corners[i].y)
            bottom = corners[i].y;
    rect->left = ROUNDF(left);
    rect->top = ROUNDF(top);
    rect->right = ROUNDF(right);
    rect->bottom = ROUNDF(bottom);
}

void COL_GetLineRect(CollisionLine *line, Rect *rect)
{
    if (line->x0 < line->x1) {
        rect->left = ROUNDF(line->x0);
        rect->right = ROUNDF(line->x1);
    } else {
        rect->right = ROUNDF(line->x0);
        rect->left = ROUNDF(line->x1);
    }
    if (line->y0 < line->y1) {
        rect->top = ROUNDF(line->y0);
        rect->bottom = ROUNDF(line->y1);
    } else {
        rect->bottom = ROUNDF(line->y0);
        rect->top = ROUNDF(line->y1);
    }
}

int COL_RectsOverlap(Rect *a, Rect *b)
{
    if (b->right >= a->left && b->bottom >= a->top && b->left <= a->right && b->top <= a->bottom)
        return 1;
    return 0;
}

void COL_GetCarLines(Car *car, CollisionLine *lines)
{
    Vector corners[BOX_CORNERS];

    col_GetCarCorners(car, corners);
    col_MakeCarLines(car, corners, lines);
}

static void col_MakeCarLines(Car *car, Vector *corners, CollisionLine *lines)
{
    int i;

    for (i = 0; i < CAR_LINES; i++) {
        lines[i].car = car;
        lines[i].x0 = corners[i].x;
        lines[i].y0 = corners[i].y;
        lines[i].x1 = corners[(i + 1) & (CAR_LINES - 1)].x;
        lines[i].y1 = corners[(i + 1) & (CAR_LINES - 1)].y;
        lines[i].type = LINE_CAR;
        lines[i].id = car->number;
    }
}

void COL_GetInnerCarLines(Car *car, CollisionLine *lines)
{
    Vector corners[BOX_CORNERS];

    col_GetInnerCarCorners(car, corners);
    col_MakeCarLines(car, corners, lines);
}

int COL_IntersectLines(CollisionLine *a, CollisionLine *b, Point *point)
{
    Vector crossing;
    Unrounded widthA;
    float widthB;
    Unrounded heightB;
    float slopeA;
    float slopeB;
    float interceptA;
    float interceptB;
    Unrounded x;
    Unrounded y;

    widthA = a->x1 - a->x0;
    widthB = b->x1 - b->x0;
    heightB = b->y1 - b->y0;
    if (widthA != 0.0f)
        slopeA = (a->y1 - a->y0) / widthA;
    else
        slopeA = 0.0f;
    if (widthB != 0.0f)
        slopeB = heightB / widthB;
    else
        slopeB = 0.0f;
    if (slopeA == slopeB)
        return 0;
    interceptA = a->y0 - slopeA * a->x0;
    interceptB = b->y0 - slopeB * b->x0;
    if (widthA == 0.0f) {
        x = a->x0;
        y = x * slopeB + interceptB;
    } else if (widthB == 0.0f) {
        x = b->x0;
        y = x * slopeA + interceptA;
    } else {
        x = (interceptB - interceptA) / (slopeA - slopeB);
        y = x * slopeA + interceptA;
    }
    crossing.x = x;
    crossing.y = y;
    if (!col_IsOnLine(a, &crossing) || !col_IsOnLine(b, &crossing))
        return 0;
    if (point) {
        point->x = ROUNDF(crossing.x);
        point->y = ROUNDF(crossing.y);
    }
    return 1;
}

static int col_IsOnLine(CollisionLine *line, Vector *point)
{
    Unrounded along;
    Unrounded length;

    along = point->x - line->x0;
    length = line->x1 - line->x0;
    if (length == 0.0f) {
        along = point->y - line->y0;
        length = line->y1 - line->y0;
    }
    along /= length;
    if (along <= 1.0f && along >= 0.0f)
        return 1;
    return 0;
}

int COL_LineHitsRect(CollisionLine *line, Rect *rect)
{
    Vector topLeft;
    Vector topRight;
    Vector bottomRight;
    Vector bottomLeft;
    CollisionLine top;
    CollisionLine bottom;
    CollisionLine right;
    CollisionLine left;

    topLeft.x = (float)rect->left;
    topLeft.y = (float)rect->top;
    topRight.x = (float)rect->right;
    topRight.y = (float)rect->top;
    bottomRight.x = (float)rect->right;
    bottomRight.y = (float)rect->bottom;
    bottomLeft.x = (float)rect->left;
    bottomLeft.y = (float)rect->bottom;
    *START(&top) = topLeft;
    *END(&top) = topRight;
    *START(&right) = topRight;
    *END(&right) = bottomRight;
    *START(&bottom) = bottomRight;
    *END(&bottom) = bottomLeft;
    *START(&left) = bottomLeft;
    *END(&left) = topLeft;
    if (COL_IntersectLines(line, &top, NULL) || COL_IntersectLines(line, &right, NULL)
        || COL_IntersectLines(line, &bottom, NULL) || COL_IntersectLines(line, &left, NULL))
        return 1;
    return 0;
}

int COL_LinesHitRect(CollisionLine *lines, Rect *rect)
{
    if (COL_LineHitsRect(&lines[0], rect) || COL_LineHitsRect(&lines[1], rect) || COL_LineHitsRect(&lines[2], rect)
        || COL_LineHitsRect(&lines[3], rect))
        return 1;
    return 0;
}

void COL_ClearAddedLines(Track *track)
{
    track->collision->addedCount = 0;
}

static void col_Subtract(Vector *result, Vector *a, Vector *b)
{
    result->x = a->x - b->x;
    result->y = a->y - b->y;
}

static void col_Add(Vector *result, Vector *a, Vector *b)
{
    result->x = a->x + b->x;
    result->y = a->y + b->y;
}

static Unrounded col_GetLengthSquared(Vector *vector)
{
    Unrounded length;

    length = (Unrounded)vector->x * vector->x + (Unrounded)vector->y * vector->y;
    return MAX(length, MIN_LENGTH_SQUARED);
}

Unrounded COL_GetLength(Vector *vector)
{
    return (Unrounded)sqrt(col_GetLengthSquared(vector));
}

static void col_GetUnit(Vector *result, Vector *vector)
{
    Unrounded scale;

    scale = 1.0f / COL_GetLength(vector);
    result->x = scale * vector->x;
    result->y = scale * vector->y;
}

static Unrounded col_Dot(Vector *a, Vector *b)
{
    return a->x * b->x + a->y * b->y;
}

static void col_GetNormal(Vector *normal, Vector *points)
{
    Unrounded scale;

    normal->x = points[1].y - points[0].y;
    normal->y = -(points[1].x - points[0].x);
    scale = 1.0f / (Unrounded)sqrt(col_GetLengthSquared(normal));
    normal->x *= scale;
    normal->y *= scale;
}

static void col_GetPlane(Plane *plane, Vector *points)
{
    col_GetNormal(&plane->normal, points);
    plane->distance = col_Dot(&plane->normal, points);
}

static void col_GetEdgePlane(Plane *plane, Vector *from, Vector *to)
{
    CollisionLine line;

    line.x0 = from->x;
    line.y0 = from->y;
    line.x1 = to->x;
    line.y1 = to->y;
    col_GetPlane(plane, START(&line));
}

static int col_IsInside(Vector *point, Plane *plane)
{
    if (col_Dot(point, &plane->normal) < plane->distance)
        return 0;
    return 1;
}

/* The divisor and the factor are read again after the loops have changed them, so the result is wrong */
static int col_InvertMatrix(float (*inverse)[MATRIX_SIZE], float (*matrix)[MATRIX_SIZE])
{
    float swap[MATRIX_SIZE];
    int column;
    int pivot;
    int row;
    int i;

    for (row = 0; row < MATRIX_SIZE; row++) {
        for (i = 0; i < MATRIX_SIZE; i++) {
            if (row == i)
                inverse[row][i] = 1.0f;
            else
                inverse[row][i] = 0.0f;
        }
    }
    for (column = 0; column < MATRIX_SIZE; column++) {
        pivot = column;
        for (row = column + 1; row < MATRIX_SIZE; row++) {
            if (fabs(matrix[row][column]) > fabs(matrix[pivot][column]))
                pivot = row;
        }
        memcpy(swap, matrix[pivot], sizeof(swap));
        memcpy(matrix[pivot], matrix[column], sizeof(swap));
        memcpy(matrix[column], swap, sizeof(swap));
        memcpy(swap, inverse[pivot], sizeof(swap));
        memcpy(inverse[pivot], inverse[column], sizeof(swap));
        memcpy(inverse[column], swap, sizeof(swap));
        if (matrix[column][column] == 0.0f)
            return 0;
        for (i = 0; i < MATRIX_SIZE; i++) {
            inverse[column][i] /= matrix[column][column];
            matrix[column][i] /= matrix[column][column];
        }
        for (row = 0; row < MATRIX_SIZE; row++) {
            if (row != column) {
                for (i = 0; i < MATRIX_SIZE; i++) {
                    inverse[row][i] -= inverse[column][i] * matrix[row][column];
                    matrix[row][i] -= matrix[column][i] * matrix[row][column];
                }
            }
        }
    }
    return 1;
}

static void col_BuildBox(Box *box)
{
    Vector side[BOX_CORNERS];

    col_GetEdgePlane(&box->sides[0], &box->corners[0], &box->corners[1]);
    col_GetEdgePlane(&box->sides[1], &box->corners[1], &box->corners[2]);
    col_GetEdgePlane(&box->sides[2], &box->corners[2], &box->corners[3]);
    col_GetEdgePlane(&box->sides[3], &box->corners[3], &box->corners[0]);
    col_Subtract(&box->axisV, &box->corners[1], &box->corners[0]);
    col_Subtract(&box->axisU, &box->corners[3], &box->corners[0]);
    box->origin = box->corners[0];
    box->inverseLengthU = 1.0f / col_GetLengthSquared(&box->axisU);
    box->inverseLengthV = 1.0f / col_GetLengthSquared(&box->axisV);
    side[0].x = 0.0f;
    side[0].y = 0.0f;
    side[1] = box->axisV;
    col_GetNormal(&box->normalV, side);
    side[1] = box->axisU;
    col_GetNormal(&box->normalU, side);
    box->backU.x = -box->axisU.x;
    box->backU.y = -box->axisU.y;
    box->backV.x = -box->axisV.x;
    box->backV.y = -box->axisV.y;
    box->matrix[0][0] = box->axisU.x;
    box->matrix[0][1] = box->axisU.y;
    box->matrix[0][2] = 0.0f;
    box->matrix[1][0] = box->axisV.x;
    box->matrix[1][1] = box->axisV.y;
    box->matrix[1][2] = 0.0f;
    box->matrix[2][0] = 0.0f;
    box->matrix[2][1] = 0.0f;
    box->matrix[2][2] = 1.0f;
    col_InvertMatrix(box->inverse, box->matrix);
}

static void col_GetBounds(Bounds *bounds, Box *boxes, int count)
{
    int i;
    int j;

    bounds->max = boxes[0].corners[0];
    bounds->min = boxes[0].corners[0];
    for (i = 0; i < count; i++) {
        for (j = 0; j < BOX_CORNERS; j++) {
            if (boxes[i].corners[j].x < bounds->min.x)
                bounds->min.x = boxes[i].corners[j].x;
            if (boxes[i].corners[j].x > bounds->max.x)
                bounds->max.x = boxes[i].corners[j].x;
            if (boxes[i].corners[j].y < bounds->min.y)
                bounds->min.y = boxes[i].corners[j].y;
            if (boxes[i].corners[j].y > bounds->max.y)
                bounds->max.y = boxes[i].corners[j].y;
        }
    }
    bounds->sides[0].normal.x = 1.0f;
    bounds->sides[0].normal.y = 0.0f;
    bounds->sides[0].distance = bounds->min.x;
    bounds->sides[1].normal.x = 0.0f;
    bounds->sides[1].normal.y = 1.0f;
    bounds->sides[1].distance = bounds->min.y;
    bounds->sides[2].normal.x = -1.0f;
    bounds->sides[2].normal.y = 0.0f;
    bounds->sides[2].distance = -bounds->max.x;
    bounds->sides[3].normal.x = 0.0f;
    bounds->sides[3].normal.y = -1.0f;
    bounds->sides[3].distance = -bounds->max.y;
}

static int col_IsLineInBounds(CollisionLine *line, Bounds *bounds)
{
    int i;

    for (i = 0; i < BOX_CORNERS; i++) {
        if (!col_IsInside(START(line), &bounds->sides[i]) && !col_IsInside(END(line), &bounds->sides[i]))
            return 0;
    }
    return 1;
}

static void col_ToBoxSpace(Vector *result, Vector *point, Box *box)
{
    Vector relative;
    Vector alongV;
    Vector alongU;
    float distance;
    float numerator;

    col_Subtract(&relative, point, &box->origin);
    col_Add(&alongV, &relative, &box->backV);
    distance = col_Dot(&box->normalU, &relative);
    numerator = -distance;
    result->y = numerator / (col_Dot(&box->normalU, &alongV) - distance);
    col_Add(&alongU, &relative, &box->backU);
    distance = col_Dot(&box->normalV, &relative);
    numerator = -distance;
    result->x = numerator / (col_Dot(&box->normalV, &alongU) - distance);
}

static int col_ClipToBox(BoxPoint *from, BoxPoint *to, Vector *start, Vector *end)
{
    float fromDistance;
    Unrounded toDistance;
    Unrounded t;
    int i;

    for (i = 0; i < (int)LENGTH(boxEdges); i++) {
        fromDistance = col_Dot((Vector *)from, &boxEdges[i].normal) - boxEdges[i].distance;
        toDistance = col_Dot((Vector *)to, &boxEdges[i].normal) - boxEdges[i].distance;
        if (fromDistance <= 0.0f) {
            if (toDistance <= 0.0f)
                return 0;
            t = -(fromDistance / (toDistance - fromDistance));
            from->x = (to->x - from->x) * t + from->x;
            from->y = (to->y - from->y) * t + from->y;
            start->x = (end->x - start->x) * t + start->x;
            start->y = (end->y - start->y) * t + start->y;
            from->side = i;
        }
    }
    return 1;
}

/* A box without area gives NaN, which the original counts as below zero */
static int col_CrossesBox(BoxPoint *from, BoxPoint *to)
{
    if (!(from->x >= 0.0f) && !(to->x >= 0.0f))
        return 0;
    if (from->x > 1.0f && to->x > 1.0f)
        return 0;
    if (!(from->y >= 0.0f) && !(to->y >= 0.0f))
        return 0;
    if (from->y > 1.0f && to->y > 1.0f)
        return 0;
    return 1;
}

static void col_HitLine(Hit *hit, CollisionLine *line, Box *box)
{
    Vector start;
    Vector end;
    BoxPoint from;
    BoxPoint to;
    BoxPoint *nearest;
    Vector *point;

    if (!line->type)
        return;
    start = *START(line);
    end = *END(line);
    col_ToBoxSpace((Vector *)&from, START(line), box);
    col_ToBoxSpace((Vector *)&to, END(line), box);
    from.side = NO_SIDE;
    to.side = NO_SIDE;
    if (!col_CrossesBox(&from, &to))
        return;
    col_ClipToBox(&from, &to, &start, &end);
    col_ClipToBox(&to, &from, &end, &start);
    if (!col_CrossesBox(&from, &to))
        return;
    nearest = from.y < to.y ? &from : &to;
    point = from.y < to.y ? &start : &end;
    if (nearest->y < hit->distance) {
        if (line->type < 0) {
            hit->line = line;
            hit->distance = nearest->y;
            hit->blocked = 1;
            hit->point.x = point->x;
            hit->point.y = point->y;
        } else {
            hit->triggered = 1;
            hit->trigger = line->type;
        }
        if (nearest->side == NO_SIDE) {
            hit->normal = box->axisU;
            col_GetUnit(&hit->normal, &hit->normal);
        } else {
            hit->normal.x = line->x0 - line->x1;
            hit->normal.y = line->y0 - line->y1;
            col_GetUnit(&hit->normal, &hit->normal);
        }
    }
}

int COL_AddFixedCarLines(Track *track, Car *car)
{
    CollisionLine lines[CAR_LINES];
    int i;

    COL_GetCarLines(car, lines);
    for (i = 0; i < CAR_LINES; i++) {
        track->collision->lines[track->collision->count] = lines[i];
        track->collision->count++;
    }
    return 1;
}

int COL_AddCarLines(Track *track, Car *car)
{
    CollisionLine lines[CAR_LINES];
    int i;

    COL_GetCarLines(car, lines);
    for (i = 0; i < CAR_LINES; i++) {
        track->collision->lines[track->collision->fixedCount + track->collision->addedCount] = lines[i];
        track->collision->addedCount++;
    }
    return 1;
}

int COL_MoveCar(Car *car)
{
    Track *track;
    CollisionMap *map;
    CollisionLine lines[CAR_LINES];
    Box boxes[CAR_LINES];
    Bounds bounds;
    Vector normal;
    Vector direction;
    Vector move;
    int bounces;
    int i;
    int j;

    track = PATH_GetTrack();
    map = track->collision;
    car->hitCar = 0;
    bounces = 0;
    car->collided = 0;
    car->onTrigger = 0;
    for (;;) {
        int boxCount = 0;
        Hit hit = {0, 0, FLT_MAX};

        move.x = PATH_GetFrameTime() * (car->velocity.x + car->push.x);
        move.y = PATH_GetFrameTime() * (car->velocity.y + car->push.y);
        col_GetUnit(&direction, &move);
        if (direction.x == 0.0f && direction.y == 0.0f)
            return 1;
        COL_GetCarLines(car, lines);
        for (i = 0; i < CAR_LINES; i++) {
            col_GetNormal(&normal, START(&lines[i]));
            if (col_Dot(&direction, &normal) > MIN_FACING) {
                boxes[boxCount].corners[0] = *START(&lines[i]);
                col_Add(&boxes[boxCount].corners[1], START(&lines[i]), &move);
                col_Add(&boxes[boxCount].corners[2], END(&lines[i]), &move);
                boxes[boxCount].corners[3] = *END(&lines[i]);
                col_BuildBox(&boxes[boxCount]);
                boxCount++;
            }
        }

        col_GetBounds(&bounds, boxes, boxCount);
        map->nearbyCount = 0;
        for (i = 0; i < map->count; i++) {
            if (map->lines[i].id != car->number && col_IsLineInBounds(&map->lines[i], &bounds))
                map->nearby[map->nearbyCount++] = &map->lines[i];
        }
        if (map->nearbyCount) {
            for (j = 0; j < boxCount; j++) {
                for (i = 0; i < map->nearbyCount; i++)
                    col_HitLine(&hit, map->nearby[i], &boxes[j]);
            }

            if (hit.triggered) {
                car->onTrigger = 1;
                car->triggerType = hit.trigger;
            }
            if (hit.blocked) {
                if (!car->collided) {
                    car->hitPoint = hit.point;
                    car->triggerType = hit.line->type;
                    car->collided = 1;
                }
                if (move.x * move.x + move.y * move.y < SHORT_STEP_SQUARED)
                    hit.distance = 0.0f;
                else
                    hit.distance *= BACK_OFF;
                if (hit.distance > 1.0f)
                    break;
                car->position.x += move.x * hit.distance;
                car->position.y += move.y * hit.distance;
                switch (hit.line->type) {
                case LINE_CAR:
                    car->hitCar = 1;
                    col_HitCar(car, hit.line->car, &hit.normal, track);
                    break;
                case LINE_SOFT_WALL:
                    col_Slide(car, &hit.normal, SOFT_WALL_DAMAGE);
                    break;
                case LINE_WALL:
                    col_Slide(car, &hit.normal, WALL_DAMAGE);
                    break;
                default:
                    car->velocity.x = 0.0f;
                    car->velocity.y = 0.0f;
                    car->push.x = 0.0f;
                    car->push.y = 0.0f;
                    break;
                }
            }
        }
        if (!hit.blocked || bounces++ >= MAX_BOUNCES)
            break;
    }
    RACE_SanitizeCar(car);
    return car->collided == 0;
}

static void col_Slide(Car *car, Vector *wall, float damagePerImpact)
{
    Vector velocity;
    Unrounded damage;

    velocity.x = car->velocity.x + car->push.x;
    velocity.y = car->velocity.y + car->push.y;
    damage = (Unrounded)(fabs(car->speed) * car->mass) * col_GetGlancing(&velocity, wall) * damagePerImpact;
    if (damage > MIN_WALL_DAMAGE)
        RACE_AddDamage(car, damage);
    col_Project(&car->velocity.x, &car->velocity.y, wall->x * WALL_DIRECTION_SCALE, wall->y * WALL_DIRECTION_SCALE);
    col_Project(&car->push.x, &car->push.y, wall->x * WALL_DIRECTION_SCALE, wall->y * WALL_DIRECTION_SCALE);
}

static void col_Project(float *x, float *y, float directionX, float directionY)
{
    Vector direction;
    Unrounded length;

    direction.x = directionX;
    direction.y = directionY;
    COL_Normalize(&direction);
    length = (Unrounded)direction.x * *x + (Unrounded)direction.y * *y;
    *x = length * direction.x;
    *y = length * direction.y;
}

static Unrounded col_GetGlancing(Vector *a, Vector *b)
{
    return 1.0f - (Unrounded)fabs(col_GetCosine(a, b));
}

static Unrounded col_GetCosine(Vector *a, Vector *b)
{
    Vector unitA;
    Vector unitB;

    col_GetUnit(&unitA, a);
    col_GetUnit(&unitB, b);
    return (Unrounded)unitA.x * unitB.x + (Unrounded)unitA.y * unitB.y;
}

static void col_HitCar(Car *car, Car *other, Vector *normal, Track *track)
{
    Vector otherVelocity;
    Vector tangent;
    Vector result;
    Vector otherResult;
    Unrounded velocityX;
    Unrounded velocityY;
    float across;
    float otherAcross;
    float along;
    float otherAlong;
    float newAlong;
    Unrounded newOtherAlong;
    Unrounded mass;
    Unrounded otherMass;
    float momentum;
    float damage;

    velocityX = car->push.x + car->velocity.x;
    velocityY = car->push.y + car->velocity.y;
    otherVelocity.x = other->push.x + other->velocity.x;
    otherVelocity.y = other->push.y + other->velocity.y;
    tangent.x = normal->y;
    tangent.y = -normal->x;
    across = velocityX * normal->x + velocityY * normal->y;
    otherAcross = (Unrounded)otherVelocity.x * normal->x + (Unrounded)otherVelocity.y * normal->y;
    along = velocityX * tangent.x + velocityY * tangent.y;
    otherAlong = (Unrounded)otherVelocity.x * tangent.x + (Unrounded)otherVelocity.y * tangent.y;
    mass = car->mass * WEIGHT_SCALE;
    otherMass = other->mass * WEIGHT_SCALE;
    momentum = mass * along + otherMass * otherAlong;
    newAlong = ((mass * along - otherMass * otherAlong) * CAR_FRICTION + momentum) / (mass * 2.0f);
    newOtherAlong = (momentum - mass * newAlong) / otherMass;
    result.x = (Unrounded)across * normal->x + (Unrounded)newAlong * tangent.x;
    result.y = (Unrounded)across * normal->y + (Unrounded)newAlong * tangent.y;
    otherResult.x = (Unrounded)otherAcross * normal->x + newOtherAlong * tangent.x;
    otherResult.y = (Unrounded)otherAcross * normal->y + newOtherAlong * tangent.y;
    if (result.x < 0.0f)
        result.x = MAX(result.x, otherResult.x);
    else
        result.x = MIN(result.x, otherResult.x);
    if (result.y < 0.0f)
        result.y = MAX(result.y, otherResult.y);
    else
        result.y = MIN(result.y, otherResult.y);
    col_SetCarMotion(car, result);
    col_SetCarMotion(other, otherResult);
    damage = (along - otherAlong) * CAR_DAMAGE;
    RACE_AddDamage(car, other->mass / car->mass * damage);
    RACE_AddDamage(other, car->mass / other->mass * damage);
}

static void col_SetCarMotion(Car *car, Vector motion)
{
    Vector heading;

    heading.x = (float)sin(car->angle);
    heading.y = (float)cos(car->angle);
    car->velocity.x = heading.x;
    car->velocity.y = heading.y;
    col_Project(&car->velocity.x, &car->velocity.y, motion.x, motion.y);
    car->push.x = motion.x - car->velocity.x;
    car->push.y = motion.y - car->velocity.y;
}

int COL_IsCarFree(Car *car)
{
    CollisionMap *map;
    CollisionLine lines[CAR_LINES];
    int i;
    int j;

    map = PATH_GetTrack()->collision;
    COL_GetCarLines(car, lines);
    for (i = 0; i < map->count; i++) {
        if (map->lines[i].type < 0 && map->lines[i].id != car->number) {
            for (j = 0; j < CAR_LINES; j++) {
                if (COL_IntersectLines(&lines[j], &map->lines[i], NULL))
                    return 0;
            }
        }
    }
    return 1;
}
