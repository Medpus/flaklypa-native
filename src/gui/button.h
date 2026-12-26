#pragma once

#include "engine/draw.h"

#define BUTTON_TRANSPARENT 1

#define BUTTON_HINT 10
#define BUTTON_TEXT 11

enum {
    BUTTON_NORMAL,
    BUTTON_PRESSED,
    BUTTON_DISABLED,
    BUTTON_ALTERNATE,
    BUTTON_STATES
};

void BUTTON_Init(void);
void BUTTON_Exit(void);
int BUTTON_Destroy(int id);
int BUTTON_GetState(int id);
void BUTTON_SetState(int id, int state);
void BUTTON_MouseDown(int hotspot, int x, int y);
void BUTTON_MouseUp(int hotspot, int x, int y);
void BUTTON_Enter(int hotspot);
void BUTTON_Leave(int hotspot);
Font *BUTTON_SetFont(Font *font);
int BUTTON_SetZ(int z);
void BUTTON_SetProperty(int id, int property, char *value);
void BUTTON_SetGroupState(int group, int state);
void BUTTON_Create(int id, int x, int y, char *normal, char *pressed, char *disabled, char *alternate, char *text,
    char *hint, int flags);
void BUTTON_CreateRadio(int group, int id, int x, int y, char *normal, char *pressed, char *disabled, char *alternate,
    char *text, char *hint, int flags);
void BUTTON_CreateToggle(int id, int x, int y, char *normal, char *pressed, char *disabled, char *alternate, char *text,
    char *hint, int flags);
