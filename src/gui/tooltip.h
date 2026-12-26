#pragma once

#define TOOLTIP_DELAY 1500

typedef struct {
    int hotspot;
    char *key;
} Tooltip;

void TOOLTIP_Begin(Tooltip *tips);
void TOOLTIP_SetDelay(int delay);
void TOOLTIP_Hide(void);
void TOOLTIP_Show(char *text);
void TOOLTIP_Enter(int hotspot);
void TOOLTIP_MouseDown(int hotspot, int x, int y);
void TOOLTIP_Update(void);
