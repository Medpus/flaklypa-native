#pragma once

#include "engine/rect.h"

void IMGUPDT_SetBufferCount(int count);
void IMGUPDT_SetScreenRect(Rect *rect);
void IMGUPDT_Rewind(void);
void IMGUPDT_Begin(void);
int IMGUPDT_GetNextRect(Rect *rect);
void IMGUPDT_End(void);
void IMGUPDT_AddRect(Rect *rect);
