#pragma once

#include <SDL3/SDL.h>

/* Lets the game be played with gamepads. They are found as they are connected, and the player decides what each button
   does in the launcher. A button can have one meaning while a game is played and another in menus and rooms. */

#define GAMEPAD_COUNT 4
#define GAMEPAD_SLOTS 3
#define GAMEPAD_NONE (-1)

/* A button, a trigger or one direction of a stick */
#define GAMEPAD_AXIS_INPUT(axis, isPositive) (SDL_GAMEPAD_BUTTON_COUNT + 2 * (axis) + (isPositive))
#define GAMEPAD_INPUTS GAMEPAD_AXIS_INPUT(SDL_GAMEPAD_AXIS_COUNT, 0)

typedef enum {
    /* While a game is played */
    GAMEPAD_LEFT,
    GAMEPAD_RIGHT,
    GAMEPAD_UP,
    GAMEPAD_DOWN,
    GAMEPAD_ACCELERATE,
    GAMEPAD_BRAKE,
    GAMEPAD_ACTION,
    GAMEPAD_HORN,
    GAMEPAD_PREVIOUS,
    GAMEPAD_NEXT,
    /* In menus, rooms and dialogs, or when a game has no use for the button */
    GAMEPAD_MOUSE_LEFT,
    GAMEPAD_MOUSE_RIGHT,
    GAMEPAD_MOUSE_UP,
    GAMEPAD_MOUSE_DOWN,
    GAMEPAD_CLICK,
    GAMEPAD_RIGHT_CLICK,
    GAMEPAD_ESCAPE,
    GAMEPAD_ENTER,
    GAMEPAD_SKIP,
    GAMEPAD_HELP,
    GAMEPAD_KEYBOARD,
    GAMEPAD_COMMANDS
} GamepadCommand;

/* The path is the file that keeps the choices of the player. */
void GAMEPAD_Open(const char *path);
void GAMEPAD_Close(void);

/* Every loop that reads events passes them on here, so gamepads can come and go. */
void GAMEPAD_HandleEvent(const SDL_Event *event);

/* Players keep their gamepad when another one is disconnected. NULL when there is none. */
SDL_Gamepad *GAMEPAD_Get(int index);
const char *GAMEPAD_GetName(int index);
SDL_GamepadButtonLabel GAMEPAD_GetFaceLabel(int input);

/* The input that an event has pressed, or GAMEPAD_NONE */
int GAMEPAD_GetPressed(const SDL_Event *event);

/* The key that does the same in the launcher. It is fixed, so no choice can lock the player out. */
SDL_Keycode GAMEPAD_GetMenuKey(int input);

/* Choices. An input that is taken from another command is reported through previous. */
int GAMEPAD_GetInput(GamepadCommand command, int slot);
void GAMEPAD_SetInput(GamepadCommand command, int slot, int input, GamepadCommand *previous);
void GAMEPAD_Reset(void);
int GAMEPAD_Save(void);

/* Notifications from the game via HOST_* in window.c */
void GAMEPAD_SetScene(const char *name);
void GAMEPAD_SetInProgress(int isStarted);
void GAMEPAD_SetDialog(int isOpen);

/* Turns what is held down into keys and mouse movements. */
void GAMEPAD_Update(void);
void GAMEPAD_ReleaseAll(void);
int GAMEPAD_IsKeyDown(int key);

/* The game reads the gamepad itself, as a joystick, so it is not to press keys as well. */
void GAMEPAD_SetRead(int index);
