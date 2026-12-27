#pragma once

#include <SDL3/SDL.h>

/* Lets the game be played with fingers. The first finger is the mouse and a second one is its right button. The parts
   of the game that need a keyboard get buttons on top of the picture. */

/* What a finger does with the mouse */
typedef enum {
    TOUCH_NOTHING,
    TOUCH_PRESS,
    TOUCH_DOUBLE_PRESS,
    TOUCH_RIGHT_PRESS,
    TOUCH_MOVE,
    TOUCH_RELEASE
} TouchAction;

/* Shows the buttons that belong to a scene. The name is NULL between scenes. */
void TOUCH_SetScene(const char *name);

/* Dialogs only need the mouse, so the buttons make way for them. A dialog can open another one. */
void TOUCH_SetDialog(int isOpen);
int TOUCH_HasDialog(void);

/* The buttons are also in the way of those who play with a gamepad. They return when the screen is touched. */
void TOUCH_SetGamepad(int isUsed);

/* The position of the finger is in parts of the window, and width and height are the size of the window. Fingers on
   buttons press keys through WINDOW_PressKey. */
TouchAction TOUCH_HandleFinger(const SDL_TouchFingerEvent *finger, float width, float height);
void TOUCH_ReleaseAll(void);
int TOUCH_IsKeyDown(int key);

/* Draws the buttons in the pixels of the window. */
void TOUCH_Draw(SDL_Renderer *renderer, float width, float height);
