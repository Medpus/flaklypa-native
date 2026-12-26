#pragma once

#include "activities/puzzle.h"

extern Scene MAHJONG_scene;

Unrounded MAHJONG_Ease(float from, float to, float value);
Unrounded MAHJONG_Length(float *vector);
void MAHJONG_DestroyTile(Board *board, Tile *tile);
