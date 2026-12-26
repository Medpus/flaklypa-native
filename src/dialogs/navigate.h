#pragma once

#include "engine/types.h"

#define NAVIGATE_PREVIOUS 2001
#define NAVIGATE_NEXT 2002
#define NAVIGATE_HELP 2003
#define NAVIGATE_EXIT 2004

void NAVIGATE_Show(char *next, char *previous, intptr_t *data);
void NAVIGATE_Go(int button);
void NAVIGATE_Close(void);
