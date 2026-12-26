#pragma once

#include "engine/draw.h"
#include "engine/scene.h"

void LABEL_Init(void);
int LABEL_SetColor(int color);
int LABEL_SetOpaque(int opaque);
void LABEL_Destroy(Anim *label);
void LABEL_Clear(Anim *label);
void LABEL_Invalidate(Anim *label);
void LABEL_Create(Anim *label, int x, int y, int width, int height, int z);
void LABEL_CreateInRect(Anim *label, Rect *rect, int z);
void LABEL_Print(Anim *label, Font *font, char *text, int align);
void LABEL_SetText(Anim *label, Font *font, char *text);
void LABEL_CreateText(Anim *label, Rect *rect, int z, Font *font, char *text, int align);
