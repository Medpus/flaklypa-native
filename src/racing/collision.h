#pragma once

#include "engine/platform.h"
#include "racing/race.h"

#define CAR_LINES 4

typedef struct {
    float x0;
    float y0;
    float x1;
    float y1;
    int type;
    int id;
    int unused;
    Car *car;
} CollisionLine;

struct CollisionMap {
    CollisionLine *lines;
    int count;
    int capacity;
    int fixedCount;
    CollisionLine **nearby;
    int nearbyCount;
    int unused;
    int addedCount;
};

void COL_Normalize(Vector *vector);
CollisionMap *COL_LoadCollisionData(char *path);
void COL_FreeCollisionData(CollisionMap *map);
void COL_GetCarRect(Car *car, Rect *rect);
void COL_GetLineRect(CollisionLine *line, Rect *rect);
int COL_RectsOverlap(Rect *a, Rect *b);
void COL_GetCarLines(Car *car, CollisionLine *lines);
void COL_GetInnerCarLines(Car *car, CollisionLine *lines);
int COL_IntersectLines(CollisionLine *a, CollisionLine *b, Point *point);
int COL_LineHitsRect(CollisionLine *line, Rect *rect);
int COL_LinesHitRect(CollisionLine *lines, Rect *rect);
void COL_ClearAddedLines(Track *track);
Unrounded COL_GetLength(Vector *vector);
int COL_AddFixedCarLines(Track *track, Car *car);
int COL_AddCarLines(Track *track, Car *car);
int COL_MoveCar(Car *car);
int COL_IsCarFree(Car *car);
