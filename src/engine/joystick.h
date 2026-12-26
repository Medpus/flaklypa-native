#pragma once

#define JOYSTICK_COUNT 2

#define JOYSTICK_KEYBOARD 1
#define JOYSTICK_FIRST 2
#define JOYSTICK_SECOND 3

#define JOYSTICK_BUTTON1 1
#define JOYSTICK_BUTTON2 2
#define JOYSTICK_BUTTON3 3
#define JOYSTICK_BUTTON4 4
#define JOYSTICK_LEFT 10
#define JOYSTICK_RIGHT 11
#define JOYSTICK_UP 12
#define JOYSTICK_DOWN 13

typedef struct {
    int type;
    int connected;
    int id;
} Joystick;

int JOYSTICK_Init(void *instance, void *window);
int JOYSTICK_Exit(void);
Joystick *JOYSTICK_GetKeyboard(void);
Joystick *JOYSTICK_Get(int index);
int JOYSTICK_IsPressed(Joystick *joystick, int input);
