#pragma once

#include <stdint.h>

#define AREA_MAX_WAITING 4

typedef struct {
    int left;
    int top;
    int right;
    int bottom;
} Area;

/* Finds the areas a frame has changed, and divides them the way the original library does. Changes are marked in cells
   of sixteen blocks that run on from one row to the next. */
typedef struct {
    int width;
    int height;
    uint8_t *cells;
    int cellCount;
    int cell;
    int x;
    int y;
    int isCut;
    Area next;
    int hasNext;
    Area waiting[AREA_MAX_WAITING];
    int waitingCount;
} AreaFinder;

int AREA_Init(AreaFinder *finder, int width, int height);
void AREA_Free(AreaFinder *finder);
void AREA_Clear(AreaFinder *finder);
void AREA_MarkBlock(AreaFinder *finder, int block);
int AREA_Take(AreaFinder *finder, Area *area);
