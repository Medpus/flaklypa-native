#include "engine/handler.h"

#include <stdlib.h>
#include <string.h>

#include "engine/array.h"
#include "engine/oldscene.h"

#define MAX_HANDLERS 16

typedef struct {
    int priority;
    EventHandler function;
} Handler;

static int handlerCount;
static Handler handlers[MAX_HANDLERS];

static int handler_Compare(const void *a, const void *b);
static int handler_Find(EventHandler function);

int HANDLER_Add(int priority, EventHandler function)
{
    Handler *handler;
    int index;

    if (handlerCount >= MAX_HANDLERS)
        return 0;
    index = handler_Find(function);
    if (index < 0)
        index = handlerCount++;
    handler = &handlers[index];
    handler->function = function;
    handler->priority = priority;
    qsort(handlers, handlerCount, sizeof(handlers[0]), handler_Compare);
    return 1;
}

static int handler_Compare(const void *a, const void *b)
{
    return ((Handler *)b)->priority - ((Handler *)a)->priority;
}

static int handler_Find(EventHandler function)
{
    int i;

    for (i = 0; i < handlerCount; i++) {
        if (handlers[i].function == function)
            return i;
    }
    return -1;
}

int HANDLER_Remove(int priority, EventHandler function)
{
    int index = handler_Find(function);

    if (index < 0)
        return 0;
    handlerCount = ARRAY_Remove(handlers, handlerCount, sizeof(handlers[0]), index);
    return 1;
}

int HANDLER_Dispatch(Event *event)
{
    Handler current[MAX_HANDLERS];
    int count, i;

    memcpy(current, handlers, sizeof(current));
    count = handlerCount;
    for (i = 0; i < count; i++) {
        if (current[i].function(event) == 1)
            return 0;
    }
    return 1;
}

static void handler_SetEvent(Event *event, int type, int position, int hotspot, int unused1, int unused2, int unused3,
    intptr_t data, intptr_t dragData)
{
    event->type = type;
    event->position = position;
    event->hotspot = hotspot;
    event->unused[0] = unused1;
    event->unused[1] = unused2;
    event->unused[2] = unused3;
    event->data = data;
    event->dragData = dragData;
}

int HANDLER_Post(int type, int position, int hotspot, int unused1, int unused2, int unused3, intptr_t data,
    intptr_t dragData)
{
    Event event;

    handler_SetEvent(&event, type, position, hotspot, unused1, unused2, unused3, data, dragData);
    return HANDLER_Dispatch(&event);
}

int OLDSCENE_HandleEvent(Event *event, OldScene *scene)
{
    if (scene) {
        switch (event->type) {
        case EVENT_BEGIN_SCENE:
            if (scene->begin)
                scene->begin(event->data);
            break;
        case EVENT_END_SCENE:
            if (scene->end)
                scene->end();
            break;
        case EVENT_MOUSE_DOWN:
            if (scene->mouseDown)
                scene->mouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
            break;
        case EVENT_MOUSE_UP:
            if (scene->mouseUp)
                scene->mouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
            break;
        case EVENT_RIGHT_MOUSE_DOWN:
            if (scene->rightMouseDown)
                scene->rightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
            break;
        case EVENT_MOUSE_MOVE:
            if (scene->rightMouseUp)
                scene->rightMouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
            break;
        case EVENT_MOUSE_DRAG:
            if (scene->mouseMove)
                scene->mouseMove(event->hotspot, EVENT_X(event), EVENT_Y(event));
            break;
        case EVENT_DRAG:
            if (scene->drag)
                scene->drag(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
            break;
        case EVENT_DROP:
            if (scene->drop)
                scene->drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
            break;
        case EVENT_KEY_PRESS:
            if (scene->keyPress)
                scene->keyPress(event->position);
            break;
        case EVENT_KEY_RELEASE:
            if (scene->keyRelease)
                scene->keyRelease(event->position);
            break;
        case EVENT_ENTER_CHAR:
            if (scene->enterChar)
                scene->enterChar(event->position);
            break;
        case EVENT_ANIM_STARTED:
            if (scene->animStarted)
                scene->animStarted((Anim *)event->data);
            break;
        case EVENT_ANIM_FINISHED:
            if (scene->animFinished)
                scene->animFinished((Anim *)event->data);
            break;
        case EVENT_TIMER:
            if (scene->timer)
                scene->timer(event->position, event->data);
            break;
        case EVENT_TICK:
            if (scene->tick)
                scene->tick();
            break;
        case EVENT_HOTSPOT_ENTER:
            if (scene->hotspotEnter)
                scene->hotspotEnter(event->hotspot);
            break;
        case EVENT_HOTSPOT_LEAVE:
            if (scene->hotspotLeave)
                scene->hotspotLeave(event->hotspot);
            break;
        }
    }
    return 0;
}
