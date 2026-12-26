#pragma once

#include "activities/puzzle3d.h"
#include "engine/scene.h"

#define PUZZLE_TILE_COUNT 144
#define PUZZLE_PATH_POINTS 4
#define PUZZLE_PICK_WIDTH 375
#define PUZZLE_PICK_HEIGHT 200
#define PUZZLE_PICK_SIZE (PUZZLE_PICK_WIDTH * PUZZLE_PICK_HEIGHT * 2)
#define PUZZLE_BOARD_LEFT 25
#define PUZZLE_BOARD_TOP 100
#define PUZZLE_BOARD_WIDTH 750
#define PUZZLE_BOARD_HEIGHT 400

typedef struct {
    int x;
    int y;
    int layer;
    Vector3 position;
    Object3d *box;
    Material *front;
    Material *sides;
    unsigned char type;
    unsigned char variant;
    int present;
    int selected;
    Vector3 path[PUZZLE_PATH_POINTS];
    Vector3 spin;
    float time;
    unsigned char removing;
    int blinking;
    int wasSelected;
    char blinkCount;
    unsigned char blinkPhase;
    float blinkTime;
} Tile;

typedef struct {
    Tile *first;
    Tile *second;
} TilePair;

typedef struct {
    Tile tiles[PUZZLE_TILE_COUNT];
    unsigned char tileCount;
    TilePair undo[PUZZLE_TILE_COUNT / 2];
    unsigned char undoCount;
    Tile *list[PUZZLE_TILE_COUNT];
    unsigned char listCount;
    unsigned char remaining;
    unsigned short *buffer;
    unsigned short *background;
    Scene3d *scene;
} Board;

#define PUZZLE_MESH_COUNT 9

extern Scene PUZZLE_scene;
extern MeshData PUZZLE_meshes[PUZZLE_MESH_COUNT];

Board *PUZZLE_CreateBoard(unsigned char layout, Anim *anim);
Unrounded PUZZLE_Bezier(float t, float *points);
void PUZZLE_DrawBoard(Board *board, float delta, Anim *anim, float tiltX, float tiltY, unsigned char *pickMap);
void PUZZLE_DestroyBoard(Board *board);
void PUZZLE_SelectTile(Tile *tile);
void PUZZLE_DeselectTile(Tile *tile);
int PUZZLE_Matches(Tile *first, Tile *second);
int PUZZLE_IsBlocked(Board *board, Tile *tile);
char PUZZLE_Hint(Board *board, int show);
void PUZZLE_RemovePair(Board *board, Tile *first, Tile *second);
void PUZZLE_Undo(Board *board);
void PUZZLE_Init(void);
void PUZZLE_Exit(void);
int PUZZLE_IsCleared(Board *board);
unsigned short PUZZLE_Rgb(unsigned char red, unsigned char green, unsigned char blue);
unsigned short PUZZLE_AddColors(unsigned short first, unsigned short second);
void PUZZLE_DrawLine(int x0, int y0, int x1, int y1, unsigned short *pixels);
int PUZZLE_FixedDiv(int value, int divisor);
int PUZZLE_FixedMul(int first, int second);
int PUZZLE_FixedCeil(int value);
void PUZZLE_DrawColorLine(int x0, int y0, int x1, int y1, unsigned short *pixels, int red, int green, int blue);
void PUZZLE_DrawColorLine555(int x0, int y0, int x1, int y1, unsigned short *pixels, int red, int green, int blue);
