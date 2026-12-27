#include "engine/joystick.h"

#include <stddef.h>

#include "engine/platform.h"
#include "platform/gamepad.h"

#define THRESHOLD 0x18
#define AXIS_LOW 0x7fff
#define AXIS_HIGH 0x8000
#define AXIS_CENTER 0x8000

static Joystick keyboard = {JOYSTICK_KEYBOARD};
static Joystick joysticks[JOYSTICK_COUNT] = {{JOYSTICK_FIRST}, {JOYSTICK_SECOND}};
static JOYINFO position = {AXIS_CENTER, AXIS_CENTER};

static int joystick_IsKeyDown(int key);

int JOYSTICK_Init(void *instance, void *window)
{
    int i;

    if (!joyGetNumDevs())
        return 1;
    for (i = 0; i < JOYSTICK_COUNT; i++) {
        joySetThreshold(i, THRESHOLD);
        joysticks[i].id = i;
    }
    return 1;
}

int JOYSTICK_Exit(void)
{
    return 1;
}

Joystick *JOYSTICK_GetKeyboard(void)
{
    return &keyboard;
}

Joystick *JOYSTICK_Get(int index)
{
    if (index >= JOYSTICK_COUNT)
        return NULL;
    /* It can be connected at any time, also after the race has been set up. */
    joysticks[index].connected = GAMEPAD_Get(index) != NULL;
    return &joysticks[index];
}

int JOYSTICK_IsPressed(Joystick *joystick, int input)
{
    if (!joystick)
        return 0;
    switch (joystick->type) {
    case JOYSTICK_KEYBOARD:
        return joystick_IsKeyDown(input);
    case JOYSTICK_FIRST:
    case JOYSTICK_SECOND:
        if (joyGetPos(joystick->id, &position) == JOYERR_NOERROR) {
            switch (input) {
            case JOYSTICK_UP:
                return (int)position.wYpos < AXIS_LOW;
            case JOYSTICK_DOWN:
                return (int)position.wYpos > AXIS_HIGH;
            case JOYSTICK_LEFT:
                return (int)position.wXpos < AXIS_LOW;
            case JOYSTICK_RIGHT:
                return (int)position.wXpos > AXIS_HIGH;
            case JOYSTICK_BUTTON1:
                return position.wButtons & JOY_BUTTON1;
            case JOYSTICK_BUTTON2:
                return position.wButtons & JOY_BUTTON2;
            case JOYSTICK_BUTTON3:
                return position.wButtons & JOY_BUTTON3;
            case JOYSTICK_BUTTON4:
                return position.wButtons & JOY_BUTTON4;
            }
        }
        break;
    }
    return 0;
}

static int joystick_IsKeyDown(int key)
{
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}
