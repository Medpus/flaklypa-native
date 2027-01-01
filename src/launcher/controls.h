#pragma once

#include <SDL3/SDL.h>

#define CONTROLS_MESSAGE_SIZE 160

/* Embedded gamepad configuration panel drawn inside the 800x600 launcher content area. */
typedef struct {
    int tab;
    int focusedRow;
    int focusedColumn;
    int pressedRow;
    int pressedColumn;
    int showsFocus;
    int isWaiting;
    int confirmingReset;
    char message[CONTROLS_MESSAGE_SIZE];
} ControlsPanel;

void CONTROLS_Init(ControlsPanel *panel);
int CONTROLS_IsWaiting(const ControlsPanel *panel);
void CONTROLS_Draw(const ControlsPanel *panel);
/* Returns 1 if the event was handled by the panel. */
int CONTROLS_HandleEvent(ControlsPanel *panel, SDL_Renderer *renderer, const SDL_Event *event);
/* Formats a short summary of connected controllers, trimmed to maxWidth canvas units. */
void CONTROLS_DescribeGamepads(char *text, size_t size, float maxWidth, float fontSize);
