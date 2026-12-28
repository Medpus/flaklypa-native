#pragma once

#include <SDL3/SDL.h>

/* Lets the game be played with fingers. The first finger acts as the mouse and a second finger sends a right-click at
   the first finger's position. Scenes that need keys or right-click get movable on-screen buttons. */

typedef enum {
    TOUCH_NOTHING,
    TOUCH_PRESS,
    TOUCH_DOUBLE_PRESS,
    TOUCH_RIGHT_PRESS,
    TOUCH_MOVE,
    TOUCH_RELEASE
} TouchAction;

/* The path is the file that keeps button positions and visibility per layout. */
void TOUCH_Open(const char *path);
void TOUCH_Close(void);

/* Shows the buttons that belong to a scene. The name is NULL between scenes. */
void TOUCH_SetScene(const char *name);

/* Dialogs only need the mouse, so game buttons make way for them. Dialogs can nest. */
void TOUCH_SetDialog(int isOpen);

/* For a dialog that needs text. The keyboard can be dismissed, so a button brings it back. */
void TOUCH_SetTextDialog(int isOpen);

/* While a gamepad is connected, on-screen buttons hide until the player taps VIS. */
void TOUCH_SetGamepad(int isConnected);

/* While the player moves buttons, fingers only drag buttons and the game stays paused. */
int TOUCH_IsMoving(void);
void TOUCH_StopMoving(void);

/* Handles a touch event in window pixels. Writes the picture-space source pixel coordinates into outX and outY when a
   mouse action is returned. Fingers on buttons press keys through WINDOW_PressKey. */
TouchAction TOUCH_HandleFinger(const SDL_TouchFingerEvent *finger, float width, float height, const SDL_FRect *safeArea,
    float scale, float *outX, float *outY);
void TOUCH_ReleaseAll(void);
int TOUCH_IsKeyDown(int key);

/* How much of each side of safeArea the picture must leave to the buttons. The margins stay the same while a dialog is
   open, so the picture does not move. */
void TOUCH_GetMargins(const SDL_FRect *safeArea, float scale, float *left, float *right);

/* Draws the buttons in the pixels of the window, keeping them inside safeArea. */
void TOUCH_Draw(SDL_Renderer *renderer, float width, float height, const SDL_FRect *safeArea, float scale);

/* The renderer has lost its textures. */
void TOUCH_ResetTextures(void);
