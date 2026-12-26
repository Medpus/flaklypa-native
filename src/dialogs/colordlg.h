#pragma once

#include "engine/rect.h"

#define COLORDLG_OK 1
#define COLORDLG_CANCEL 2

int COLORDLG_Show(int *color);
void COLORDLG_GrowRect(const Rect *rect, int amount, Rect *grown);
