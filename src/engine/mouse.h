#pragma once

#include "engine/scene.h"

typedef enum {
    CURSOR_MODE_HIDDEN,
    CURSOR_MODE_WAIT,
    CURSOR_MODE_IDLE,
    CURSOR_MODE_OFF,
    CURSOR_MODE_HOTSPOT
} CursorMode;

extern const char CURSOR_none[];
extern const char CURSOR_default[];
extern const char CURSOR_wait[];
extern const char CURSOR_character[];
extern const char CURSOR_factopedia[];
extern const char CURSOR_activity[];
extern const char CURSOR_subgame[];
extern const char CURSOR_sound[];
extern const char CURSOR_cycle[];
extern const char CURSOR_raceStart[];
extern const char CURSOR_handUp[];
extern const char CURSOR_handDown[];
extern const char CURSOR_handLeft[];
extern const char CURSOR_handRight[];
extern const char CURSOR_storyPage[];
extern const char CURSOR_storyGame[];

void MOUSE_Init(void);
void MOUSE_SetCursors(HotspotCursor *cursors);
int MOUSE_SetMode(int mode);
int MOUSE_GetMode(void);
void MOUSE_Refresh(void);
void MOUSE_SetAutoHide(int enabled);
int MOUSE_SetBlocking(int enabled);
