#pragma once

#include "engine/types.h"

#define SLIDER_TRANSPARENT 1
#define SLIDER_VERTICAL 0x10
#define SLIDER_HORIZONTAL 0x100
#define SLIDER_INCREASE 0x1000
#define SLIDER_DECREASE 0x10000

void SLIDER_Init(void);
int SLIDER_Create(int id, int x, int y, int width, int height, char *thumb, int flags);
int SLIDER_Destroy(int id);
void SLIDER_AddButton(int id, int x, int y, char *normal, char *pressed, int flags);
void SLIDER_SetRange(int id, int min, int max);
int SLIDER_GetRange(int id);
void SLIDER_SetValue(int id, int value);
int SLIDER_GetValue(int id);
void SLIDER_SetStep(int id, int step);
void SLIDER_SetZ(int z);
int SLIDER_Click(int id, int x, int y);
void SLIDER_MouseDown(int hotspot, int x, int y);
void SLIDER_Drag(int hotspot, int x, int y, intptr_t data, intptr_t id);
void SLIDER_Drop(int hotspot, int x, int y, intptr_t data, intptr_t id);
void SLIDER_ButtonClick(int hotspot, int x, int y);
