#include "platform/smackarea.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "platform/smackvideo.h"

#define CELL_BLOCKS 16
#define CELL_WIDTH (CELL_BLOCKS * VIDEO_BLOCK_SIZE)
#define ALIGNMENT 8

int AREA_Init(AreaFinder *finder, int width, int height)
{
    int blocks = width / VIDEO_BLOCK_SIZE * (height / VIDEO_BLOCK_SIZE);

    memset(finder, 0, sizeof(*finder));
    finder->width = width;
    finder->height = height;
    finder->cellCount = blocks / CELL_BLOCKS + 2;
    finder->cells = calloc(finder->cellCount, 1);
    return finder->cells != NULL;
}

void AREA_Free(AreaFinder *finder)
{
    free(finder->cells);
    memset(finder, 0, sizeof(*finder));
}

void AREA_Clear(AreaFinder *finder)
{
    memset(finder->cells, 0, finder->cellCount);
    finder->cell = finder->x = finder->y = 0;
    finder->isCut = finder->hasNext = finder->waitingCount = 0;
}

void AREA_MarkBlock(AreaFinder *finder, int block)
{
    finder->cells[block / CELL_BLOCKS] = 1;
}

static void area_SkipUnchanged(AreaFinder *finder)
{
    while (finder->y < finder->height && !finder->cells[finder->cell]) {
        finder->cell++;
        finder->x += CELL_WIDTH;
        while (finder->x >= finder->width && finder->y < finder->height) {
            finder->x -= finder->width;
            finder->y += VIDEO_BLOCK_SIZE;
        }
    }
}

/* Takes changed cells as far as they go in one row. A cell that is cut by the edge goes on in the next row, and leaves
   an empty area behind when it ends exactly at the edge there. */
static int area_TakeRun(AreaFinder *finder, Area *run)
{
    int wasCut = finder->isCut;

    if (!wasCut)
        area_SkipUnchanged(finder);
    if (finder->y >= finder->height)
        return 0;
    run->left = wasCut ? 0 : finder->x;
    run->top = finder->y;
    run->bottom = finder->y + VIDEO_BLOCK_SIZE;
    if (finder->x < finder->width) {
        if (!wasCut || finder->cells[finder->cell] || finder->cells[finder->cell + 1]) {
            do {
                finder->cell++;
                finder->x += CELL_WIDTH;
            } while (finder->x < finder->width && finder->cells[finder->cell]);
        }
        finder->isCut = finder->x > finder->width;
    }
    run->right = SDL_min(finder->x, finder->width);
    if (finder->x >= finder->width) {
        finder->x -= finder->width;
        finder->y += VIDEO_BLOCK_SIZE;
    }
    return 1;
}

static int area_GetSize(const Area *area)
{
    return (area->right - area->left) * (area->bottom - area->top);
}

static void area_Align(const AreaFinder *finder, Area *area)
{
    int width;

    if (area->left >= ALIGNMENT)
        area->left -= area->left % ALIGNMENT;
    width = (area->right - area->left + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT;
    if (area->left + width < finder->width)
        area->right = area->left + width;
}

/* Joins runs as long as the area around them is less than a quarter larger than the runs together. */
static int area_Join(AreaFinder *finder, Area *area)
{
    int limit;

    if (!finder->hasNext && !area_TakeRun(finder, &finder->next))
        return 0;
    *area = finder->next;
    limit = area_GetSize(area) * 5 / 4;
    while ((finder->hasNext = area_TakeRun(finder, &finder->next)) != 0) {
        Area joined = *area;

        joined.left = SDL_min(area->left, finder->next.left);
        joined.right = SDL_max(area->right, finder->next.right);
        joined.bottom = finder->next.bottom;
        limit += area_GetSize(&finder->next) * 5 / 4;
        if (area_GetSize(&joined) > limit)
            break;
        *area = joined;
    }
    area_Align(finder, area);
    return 1;
}

static int area_JoinNeighbour(Area *area, const Area *other)
{
    if (area->left == other->left && area->right == other->right) {
        if (area->bottom == other->top)
            area->bottom = other->bottom;
        else if (area->top == other->bottom)
            area->top = other->top;
        else
            return 0;
        return 1;
    }
    if (area->top != other->top || area->bottom != other->bottom)
        return 0;
    if (area->right == other->left)
        area->right = other->right;
    else if (area->left == other->right)
        area->left = other->left;
    else
        return 0;
    return 1;
}

static void area_Remove(AreaFinder *finder, int index)
{
    finder->waitingCount--;
    memmove(finder->waiting + index, finder->waiting + index + 1,
        (finder->waitingCount - index) * sizeof(*finder->waiting));
}

static void area_JoinLast(AreaFinder *finder)
{
    int joined = finder->waitingCount - 1;
    int i = 0;

    while (i < finder->waitingCount) {
        if (i != joined && area_JoinNeighbour(&finder->waiting[i], &finder->waiting[joined])) {
            area_Remove(finder, joined);
            joined = i;
            i = 0;
        } else
            i++;
    }
}

int AREA_Take(AreaFinder *finder, Area *area)
{
    while (finder->waitingCount < AREA_MAX_WAITING && area_Join(finder, &finder->waiting[finder->waitingCount])) {
        finder->waitingCount++;
        area_JoinLast(finder);
    }
    if (!finder->waitingCount)
        return 0;
    *area = finder->waiting[0];
    area_Remove(finder, 0);
    return 1;
}
