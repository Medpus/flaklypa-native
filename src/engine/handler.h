#pragma once

#include "engine/types.h"

typedef enum {
    EVENT_BEGIN_SCENE = 0x103,
    EVENT_END_SCENE,
    EVENT_MOUSE_DOWN,
    EVENT_MOUSE_UP,
    EVENT_RIGHT_MOUSE_DOWN,
    EVENT_MOUSE_MOVE,
    EVENT_MOUSE_DRAG,
    EVENT_DRAG,
    EVENT_DROP,
    EVENT_KEY_PRESS,
    EVENT_KEY_RELEASE,
    EVENT_ENTER_CHAR,
    EVENT_ANIM_STARTED,
    EVENT_ANIM_FINISHED,
    EVENT_TIMER,
    EVENT_TICK,
    EVENT_HOTSPOT_ENTER,
    EVENT_HOTSPOT_LEAVE,
    EVENT_BUTTON_CLICK = 0x116,
    EVENT_SLIDER_CHANGE,
    EVENT_FRAME_DRAWN = 0x119,
    EVENT_TOOLTIP,
    EVENT_DIALOG_OPEN,
    EVENT_DIALOG_CLOSE,
    EVENT_DOUBLE_CLICK,
    EVENT_NAVIGATE,
    EVENT_SEQUENCE_FINISHED = 0x11f
} EventType;

typedef struct Event {
    int type;
    int position;
    int hotspot;
    int unused[3];
    intptr_t data;
    intptr_t dragData;
} Event;

typedef int (*EventHandler)(Event *event);

#define EVENT_POSITION(x, y) ((unsigned short)(x) | (unsigned short)(y) << 16)
#define EVENT_X(event) ((unsigned short)(event)->position)
#define EVENT_Y(event) ((unsigned short)((unsigned int)(event)->position >> 16))

int HANDLER_Add(int priority, EventHandler handler);
int HANDLER_Remove(int priority, EventHandler handler);
int HANDLER_Dispatch(Event *event);
int HANDLER_Post(int type, int position, int hotspot, int unused1, int unused2, int unused3, intptr_t data,
    intptr_t dragData);
