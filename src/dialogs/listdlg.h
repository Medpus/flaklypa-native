#pragma once

#include "engine/types.h"

#define LISTDLG_CANCEL 0x002
#define LISTDLG_TEXT 0x100

int LISTDLG_ShowAt(int x, int y, char *title, void *items, intptr_t *values, int count, int flags, intptr_t *value);
int LISTDLG_Show(char *title, void *items, intptr_t *values, int count, int flags, intptr_t *value);
