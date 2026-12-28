#pragma once

/* Notifications from the game to optional platform input overlays.
   Compiles to no-ops on desktop builds without an overlay. */

#ifdef FLAKLYPA_TOUCH
void HOST_SetScene(const char *name);
void HOST_SetDialog(int isOpen);
void HOST_SetTextInput(int isOpen);
#else
#define HOST_SetScene(name) ((void)(name))
#define HOST_SetDialog(isOpen) ((void)(isOpen))
#define HOST_SetTextInput(isOpen) ((void)(isOpen))
#endif
