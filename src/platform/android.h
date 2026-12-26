#pragma once

/* The parts of Android that only can be reached through FlaklypaActivity. */

/* How many pixels of the window the keyboard on the screen covers */
int ANDROID_GetKeyboardHeight(void);

/* Opens the dialog for printers, which also can save the page in a place the user chooses. */
void ANDROID_PrintFile(const char *path);
