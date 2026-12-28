#pragma once

/* The parts of Android that can only be reached through FlaklypaActivity. */

/* How many pixels of the window the on-screen keyboard covers */
int ANDROID_GetKeyboardHeight(void);

/* Insets in pixels to keep controls clear of display cutouts and edge gestures */
void ANDROID_GetSafeInsets(int *left, int *top, int *right, int *bottom);

/* Opens the system print dialog, which can also save the page as PDF. */
void ANDROID_PrintFile(const char *path);

/* Performs an HTTP HEAD request without following redirects and copies the Location header. */
int ANDROID_FetchRedirect(const char *url, char *location, size_t size);
