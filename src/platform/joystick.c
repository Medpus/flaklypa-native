#include <SDL3/SDL.h>

#include "platform/gamepad.h"
#include "platform/windows.h"

#define JOYSTICKS 2
#define AXIS_CENTER 32768
#define BUTTONS 4
#define JOYERR_UNPLUGGED 167

/* The game takes the smallest movement for a direction, and sticks do not rest exactly in the middle. */
#define DEAD_ZONE 12000

UINT joyGetNumDevs(void)
{
    return JOYSTICKS;
}

MMRESULT joySetThreshold(UINT joystick, UINT threshold)
{
    return JOYERR_NOERROR;
}

static UINT joystick_GetAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis, SDL_GamepadButton low, SDL_GamepadButton high)
{
    int value = SDL_GetGamepadAxis(gamepad, axis);

    if (SDL_GetGamepadButton(gamepad, low))
        return 0;
    if (SDL_GetGamepadButton(gamepad, high))
        return UINT16_MAX;
    return SDL_abs(value) < DEAD_ZONE ? AXIS_CENTER : value + AXIS_CENTER;
}

MMRESULT joyGetPos(UINT joystick, JOYINFO *info)
{
    static const SDL_GamepadButton buttons[BUTTONS] = {
        SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH};
    SDL_Gamepad *gamepad = GAMEPAD_Get(joystick);
    int i;

    if (!SDL_GamepadConnected(gamepad))
        return JOYERR_UNPLUGGED;
    GAMEPAD_SetRead(joystick);
    info->wXpos =
        joystick_GetAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    info->wYpos =
        joystick_GetAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    info->wZpos = AXIS_CENTER;
    info->wButtons = 0;
    for (i = 0; i < BUTTONS; i++) {
        if (SDL_GetGamepadButton(gamepad, buttons[i]))
            info->wButtons |= JOY_BUTTON1 << i;
    }
    return JOYERR_NOERROR;
}
