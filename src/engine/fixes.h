#pragma once

typedef enum {
    FIX_MOUNTAIN_LOOP,
    FIX_SCORE_SAVE,
    FIX_MAINSCORE_VISITED,
    FIX_TOURNAMENT_SETUP,
    FIX_TOURNAMENT_SCORE,
    FIX_COUNT
} GameFixId;

typedef struct {
    GameFixId id;
    const char *area;
    const char *summary;
} GameFix;

int FIXES_GetEnabled(void);
void FIXES_SetEnabled(int enabled);
int FIXES_IsEnabled(GameFixId id);
int FIXES_GetCount(void);
const GameFix *FIXES_Get(int index);
