#include "gui/slider.h"

#include <stddef.h>
#include <string.h>

#include "engine/draw.h"
#include "engine/event.h"
#include "engine/handler.h"
#include "engine/macros.h"
#include "engine/rect.h"
#include "engine/scene.h"
#include "gui/button.h"

#define MAX_SLIDERS 32
#define FIRST_BUTTON_ID 2000
#define HANDLER_PRIORITY -10

typedef struct {
    int id;
    int active;
    int x;
    int y;
    int width;
    int height;
    int min;
    int max;
    int value;
    int range;
    int direction;
    int increaseButton;
    int decreaseButton;
    int step;
    Anim thumb;
} Slider;

static Slider sliders[MAX_SLIDERS];
static int depth;
static int nextButtonId = FIRST_BUTTON_ID;

static int slider_HandleEvent(Event *event);
static void slider_Exit(void);
static int slider_Remove(Slider *slider);
static Slider *slider_Find(int id);
static void slider_MoveThumb(Slider *slider, int position);
static Slider *slider_FindFree(void);

void SLIDER_Init(void)
{
    nextButtonId = FIRST_BUTTON_ID;
    depth = 0;
    memset(sliders, 0, sizeof(sliders));
    HANDLER_Add(HANDLER_PRIORITY, slider_HandleEvent);
}

static int slider_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_MOUSE_DOWN:
        SLIDER_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DRAG:
        SLIDER_Drag(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
        break;
    case EVENT_DROP:
        SLIDER_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), event->data, event->dragData);
    case EVENT_BUTTON_CLICK:
        SLIDER_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_END_SCENE:
        slider_Exit();
        break;
    }
    return 0;
}

static void slider_Exit(void)
{
    int i;

    for (i = 0; i < MAX_SLIDERS; i++)
        slider_Remove(&sliders[i]);
    HANDLER_Remove(HANDLER_PRIORITY, slider_HandleEvent);
}

static int slider_Remove(Slider *slider)
{
    if (!slider)
        return 0;
    if (SCENE_IsAdded(&slider->thumb))
        SCENE_RemoveAnim(&slider->thumb);
    if (slider->increaseButton)
        BUTTON_Destroy(slider->increaseButton);
    if (slider->decreaseButton)
        BUTTON_Destroy(slider->decreaseButton);
    slider->active = 0;
    return 1;
}

void SLIDER_SetRange(int id, int min, int max)
{
    Slider *slider = slider_Find(id);

    if (slider) {
        slider->min = min;
        slider->max = MAX(max, min);
        slider->range = slider->max - min;
    }
}

static Slider *slider_Find(int id)
{
    int i;

    for (i = 0; i < MAX_SLIDERS; i++)
        if (sliders[i].id == id && sliders[i].active)
            return &sliders[i];
    return NULL;
}

int SLIDER_GetRange(int id)
{
    Slider *slider = slider_Find(id);

    if (!slider)
        return 0;
    return slider->range;
}

void SLIDER_SetValue(int id, int value)
{
    Slider *slider = slider_Find(id);

    if (slider) {
        if (value < slider->min)
            value = slider->min;
        if (value > slider->max)
            value = slider->max;
        if (slider->range > 0) {
            if (slider->direction == SLIDER_HORIZONTAL)
                slider_MoveThumb(slider, value * slider->width / slider->range + slider->x);
            else
                slider_MoveThumb(slider, value * slider->height / slider->range + slider->y);
        } else {
            slider_MoveThumb(slider, 0);
        }
    }
}

static void slider_MoveThumb(Slider *slider, int position)
{
    Rect rect;
    int previous;
    int x, y;

    if (!slider)
        return;
    if (!SCENE_IsAdded(&slider->thumb))
        SCENE_AddAnim(&slider->thumb, -1, -1, depth);
    SCENE_GetAnimRect(&slider->thumb, &rect);
    if (position < 0)
        position = 0;
    previous = slider->value;
    if (slider->direction == SLIDER_HORIZONTAL) {
        if (position > slider->x + slider->width)
            position = slider->x + slider->width;
        x = position;
        if (x < slider->x)
            x = slider->x;
        if (x > slider->x + slider->width)
            x = slider->x + slider->width;
        y = slider->height / 2 + slider->y;
        if (!slider->width)
            slider->value = 0;
        else
            slider->value = ROUNDF((float)((x - slider->x) * slider->range) / slider->width);
    } else {
        if (position > slider->y + slider->height)
            position = slider->y + slider->height;
        x = slider->width / 2 + slider->x;
        y = position;
        if (y < slider->y)
            y = slider->y;
        if (y > slider->y + slider->height)
            y = slider->y + slider->height;
        if (!slider->height)
            slider->value = 0;
        else
            slider->value = ROUNDF((float)((y - slider->y) * slider->range) / slider->height);
    }
    SCENE_CenterAnim(&slider->thumb, x, y);
    DRAW_Invalidate(slider->x, slider->y, slider->x + slider->width, slider->y + slider->height);
    if (slider->value != previous)
        HANDLER_Post(EVENT_SLIDER_CHANGE, slider->id, slider->value, 0, 0, 0, 0, 0);
}

int SLIDER_GetValue(int id)
{
    Slider *slider = slider_Find(id);

    if (!slider)
        return -1;
    return slider->value;
}

void SLIDER_SetStep(int id, int step)
{
    Slider *slider = slider_Find(id);

    if (slider)
        slider->step = step;
}

int SLIDER_Create(int id, int x, int y, int width, int height, char *thumb, int flags)
{
    Slider *slider = slider_FindFree();
    Anim *anim;

    if (!slider)
        return 0;
    memset(slider, 0, sizeof(*slider));
    slider->x = x;
    slider->y = y;
    slider->width = width;
    slider->height = height;
    slider->active = 1;
    if (flags & SLIDER_VERTICAL)
        slider->direction = SLIDER_VERTICAL;
    else
        slider->direction = SLIDER_HORIZONTAL;
    anim = &slider->thumb;
    anim->visible = 1;
    anim->transparent = flags & SLIDER_TRANSPARENT;
    anim->animated = 0;
    anim->hotspot = id;
    strcpy(anim->name, thumb);
    slider->id = id;
    SLIDER_SetRange(id, 0, 0);
    SLIDER_SetValue(id, 0);
    SLIDER_SetStep(id, 1);
    return 1;
}

static Slider *slider_FindFree(void)
{
    int i;

    for (i = 0; i < MAX_SLIDERS; i++)
        if (!sliders[i].active)
            return &sliders[i];
    return NULL;
}

int SLIDER_Destroy(int id)
{
    Slider *slider = slider_Find(id);

    if (!slider)
        return 0;
    return slider_Remove(slider);
}

void SLIDER_AddButton(int id, int x, int y, char *normal, char *pressed, int flags)
{
    Slider *slider = slider_Find(id);

    if (slider) {
        BUTTON_Create(nextButtonId, x, y, normal, pressed, NULL, NULL, NULL, NULL, flags & SLIDER_TRANSPARENT);
        if (flags & SLIDER_INCREASE) {
            slider->increaseButton = nextButtonId;
            nextButtonId++;
        } else {
            slider->decreaseButton = nextButtonId;
            nextButtonId++;
        }
    }
}

void SLIDER_Drag(int hotspot, int x, int y, intptr_t data, intptr_t id)
{
    Slider *slider = slider_Find(id);

    if (slider) {
        if (slider->direction == SLIDER_HORIZONTAL)
            slider_MoveThumb(slider, x);
        else
            slider_MoveThumb(slider, y);
    }
}

void SLIDER_Drop(int hotspot, int x, int y, intptr_t data, intptr_t id)
{
    SLIDER_SetValue(id, SLIDER_GetValue(id));
}

int SLIDER_Click(int id, int x, int y)
{
    Slider *slider = slider_Find(id);
    Rect thumbRect = {0};
    Rect track;

    if (slider && slider->active) {
        if (slider->direction == SLIDER_HORIZONTAL)
            RECT_Make(&track, slider->x - slider->thumb.width / 2, slider->y, slider->width + slider->thumb.width,
                slider->height);
        else
            RECT_Make(&track, slider->x - slider->thumb.width / 2, slider->y, slider->width + slider->thumb.width,
                slider->height);
        if (SCENE_IsAdded(&slider->thumb))
            SCENE_GetAnimRect(&slider->thumb, &thumbRect);
        if (RECT_Contains(x, y, &track) || RECT_Contains(x, y, &thumbRect)) {
            slider_MoveThumb(slider, slider->direction == SLIDER_HORIZONTAL ? x : y);
            EVENT_BeginDrag(&slider->thumb, slider->id);
            return 1;
        }
    }
    return 0;
}

void SLIDER_MouseDown(int hotspot, int x, int y)
{
    Slider *slider = slider_Find(hotspot);
    int i;

    if (slider) {
        EVENT_BeginDrag(&slider->thumb, hotspot);
        return;
    }
    for (i = 0; i < MAX_SLIDERS; i++)
        if (SLIDER_Click(sliders[i].id, x, y))
            break;
}

void SLIDER_ButtonClick(int hotspot, int x, int y)
{
    int i;

    if (hotspot >= FIRST_BUTTON_ID && hotspot < nextButtonId) {
        for (i = 0; i < MAX_SLIDERS; i++) {
            Slider *slider = &sliders[i];

            if (slider->active) {
                if (hotspot == slider->increaseButton)
                    SLIDER_SetValue(slider->id, slider->value + slider->step);
                if (hotspot == slider->decreaseButton)
                    SLIDER_SetValue(slider->id, slider->value - slider->step);
            }
        }
    }
}

void SLIDER_SetZ(int z)
{
    depth = z;
}
