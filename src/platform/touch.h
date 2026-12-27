#pragma once

#include <SDL3/SDL.h>

/* Lets the game be played with fingers. The first finger is the mouse and a second one is its right button. The parts
   of the game that need a keyboard get buttons on top of the picture, and the player can move them. */

/* What a finger does with the mouse */
typedef enum {
    TOUCH_NOTHING,
    TOUCH_PRESS,
    TOUCH_DOUBLE_PRESS,
    TOUCH_RIGHT_PRESS,
    TOUCH_MOVE,
    TOUCH_RELEASE
} TouchAction;

/* The path is the file that keeps where the player wants the buttons. */
void TOUCH_Open(const char *path);

/* Shows the buttons that belong to a scene. The name is NULL between scenes. */
void TOUCH_SetScene(const char *name);

/* Dialogs only need the mouse, so the buttons make way for them. A dialog can open another one. */
void TOUCH_SetDialog(int isOpen);
int TOUCH_HasDialog(void);

/* For a dialog that needs text. The keyboard can be closed, so there is a button that opens it again. */
void TOUCH_SetTextDialog(int isOpen);

/* A gamepad does the same as the buttons, so they are hidden while one is connected. A touch of the screen shows the
   button that brings them back for a moment. */
void TOUCH_SetGamepad(int isConnected);

/* While the player moves the buttons, fingers only do that, and the game is to be paused. */
int TOUCH_IsMoving(void);
void TOUCH_StopMoving(void);

/* The position of the finger is in parts of the window, and width and height are the size of the window. Fingers on
   buttons press keys through WINDOW_PressKey. */
TouchAction TOUCH_HandleFinger(const SDL_TouchFingerEvent *finger, float width, float height);
void TOUCH_ReleaseAll(void);
int TOUCH_IsKeyDown(int key);

/* Draws the buttons in the pixels of the window. */
void TOUCH_Draw(SDL_Renderer *renderer, float width, float height);

/* The renderer has lost its textures. */
void TOUCH_ResetTextures(void);
