#pragma once

/* Notifications from the game to platform input layers (gamepad and optional touch overlay). */
void HOST_SetScene(const char *name);
void HOST_SetDialog(int isOpen);
void HOST_SetInProgress(int isStarted);
void HOST_SetTextInput(int isOpen);
