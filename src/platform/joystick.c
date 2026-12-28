#include <SDL3/SDL.h>

#include "platform/windows.h"

#define JOYSTICKS 2
#define AXIS_CENTER 32768
#define BUTTONS 4
#define JOYERR_UNPLUGGED 167

static SDL_Gamepad *gamepads[JOYSTICKS];

static void joystick_Open(void)
{
    int count = 0;
    int i;
    SDL_JoystickID *ids;

    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        return;
    ids = SDL_GetGamepads(&count);
    for (i = 0; i < SDL_min(count, JOYSTICKS); i++)
        gamepads[i] = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
}

UINT joyGetNumDevs(void)
{
    if (!SDL_WasInit(SDL_INIT_GAMEPAD))
        joystick_Open();
    return JOYSTICKS;
}

MMRESULT joySetThreshold(UINT joystick, UINT threshold)
{
    return JOYERR_NOERROR;
}

static UINT joystick_GetAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis, SDL_GamepadButton low, SDL_GamepadButton high)
{
    if (SDL_GetGamepadButton(gamepad, low))
        return 0;
    if (SDL_GetGamepadButton(gamepad, high))
        return UINT16_MAX;
    return SDL_GetGamepadAxis(gamepad, axis) + AXIS_CENTER;
}

MMRESULT joyGetPos(UINT joystick, JOYINFO *info)
{
    static const SDL_GamepadButton buttons[BUTTONS] = {
        SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH};
    SDL_Gamepad *gamepad = gamepads[joystick];
    int i;

    if (!SDL_GamepadConnected(gamepad))
        return JOYERR_UNPLUGGED;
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
