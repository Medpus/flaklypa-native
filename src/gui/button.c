#include "gui/button.h"

#include <stddef.h>
#include <string.h>

#include "engine/event.h"
#include "engine/handler.h"
#include "engine/macros.h"
#include "engine/rect.h"
#include "engine/scene.h"
#include "gui/label.h"

#define MAX_BUTTONS 32
#define HANDLER_PRIORITY -10

enum {
    BUTTON_PUSH = 1,
    BUTTON_RADIO,
    BUTTON_TOGGLE
};

typedef struct {
    int id;
    int active;
    int type;
    int group;
    int width;
    int height;
    int z;
    Anim anim;
    Anim text;
    char images[BUTTON_STATES][64];
    char *hint;
    int state;
    int hover;
} Button;

static Button buttons[MAX_BUTTONS];
static Font *font;
static int depth;

static Button *button_FindFree(void);
static Button *button_Find(int id);
static void button_Remove(Button *button);
static void button_RemoveAll(void);
static void button_ChangeState(Button *button, int state);
static void button_Update(Button *button);
static char *button_GetImage(Button *button, int state, int hover);
static char *button_GetStateImage(Button *button, int state, int hover);
static void button_SetText(Button *button, char *text);
static void button_GetRect(Button *button, Rect *rect);
static int button_Toggle(Button *button, int x, int y);
static int button_Press(Button *button, int x, int y);
static int button_Select(Button *button, int x, int y);
static int button_Release(Button *button, int x, int y);
static void button_SetHover(int hotspot, int hover);
static int button_HandleEvent(Event *event);

static int button_Add(int id, int x, int y, int z, int hotspot, int flags)
{
    Button *button;
    Anim *anim;

    if (button_Find(id))
        return 0;
    button = button_FindFree();
    if (!button)
        return 0;
    memset(button, 0, sizeof(*button));
    anim = &button->anim;
    anim->defaultX = x;
    anim->defaultY = y;
    anim->visible = 1;
    anim->transparent = flags & BUTTON_TRANSPARENT;
    anim->hotspot = hotspot;
    anim->animated = 0;
    button->id = id;
    button->active = 1;
    button->type = BUTTON_PUSH;
    button->state = BUTTON_NORMAL;
    button->z = z;
    return 1;
}

static Button *button_FindFree(void)
{
    int i;

    for (i = 0; i < MAX_BUTTONS; i++) {
        Button *button = &buttons[i];

        if (!button->active)
            return button;
    }
    return NULL;
}

static Button *button_Find(int id)
{
    int i;

    for (i = 0; i < MAX_BUTTONS; i++) {
        Button *button = &buttons[i];

        if (button->active && button->id == id)
            return button;
    }
    return NULL;
}

int BUTTON_Destroy(int id)
{
    Button *button = button_Find(id);

    if (!button)
        return 0;
    button_Remove(button);
    return 1;
}

static void button_Remove(Button *button)
{
    if (SCENE_IsAdded(&button->anim))
        SCENE_RemoveAnim(&button->anim);
    if (SCENE_IsAdded(&button->text))
        LABEL_Destroy(&button->text);
    button->active = 0;
}

void BUTTON_Init(void)
{
    HANDLER_Add(HANDLER_PRIORITY, button_HandleEvent);
    depth = 1;
}

void BUTTON_Exit(void)
{
    font = NULL;
    button_RemoveAll();
    HANDLER_Remove(HANDLER_PRIORITY, button_HandleEvent);
}

static void button_RemoveAll(void)
{
    int i;

    for (i = 0; i < MAX_BUTTONS; i++)
        if (buttons[i].active)
            button_Remove(&buttons[i]);
}

int BUTTON_GetState(int id)
{
    Button *button = button_Find(id);

    if (!button)
        return -1;
    return button->state;
}

void BUTTON_SetState(int id, int state)
{
    Button *button = button_Find(id);

    if (button)
        button_ChangeState(button, state);
}

static void button_ChangeState(Button *button, int state)
{
    if (button->state != state) {
        button->state = state;
        button_Update(button);
    }
}

static void button_Update(Button *button)
{
    Anim *anim = &button->anim;
    char *image = button_GetImage(button, button->state, button->hover);

    if (SCENE_IsAdded(anim)) {
        if (*image && !strcmp(anim->name, image))
            return;
        SCENE_RemoveAnim(anim);
    }
    if (*image) {
        strcpy(anim->name, image);
        SCENE_AddAnim(anim, -1, -1, button->z);
    }
}

static char *button_GetImage(Button *button, int state, int hover)
{
    char *image;

    switch (button->type) {
    case BUTTON_PUSH:
        image = button_GetStateImage(button, state, hover);
        break;
    default:
        image = button->images[state];
        break;
    }
    return image;
}

static char *button_GetStateImage(Button *button, int state, int hover)
{
    switch (state) {
    case BUTTON_PRESSED:
        if (hover)
            return button->images[BUTTON_PRESSED];
        return button->images[BUTTON_NORMAL];
    default:
        return button->images[state];
    }
}

static void button_SetType(int id, int type)
{
    Button *button = button_Find(id);

    if (button)
        button->type = type;
}

Font *BUTTON_SetFont(Font *newFont)
{
    Font *previous = font;

    font = newFont;
    return previous;
}

static void button_SetImage(int id, int state, char *image)
{
    Button *button = button_Find(id);

    if (button) {
        strcpy(button->images[state], image);
        if (button->state == state)
            button_Update(button);
    }
}

void BUTTON_SetProperty(int id, int property, char *value)
{
    Button *button = button_Find(id);

    if (button) {
        switch (property) {
        case BUTTON_HINT:
            button->hint = value;
            break;
        case BUTTON_TEXT:
            button_SetText(button, value);
            break;
        }
    }
}

static void button_SetText(Button *button, char *text)
{
    Rect rect;

    if (SCENE_IsAdded(&button->text))
        LABEL_Destroy(&button->text);
    if (text) {
        button_GetRect(button, &rect);
        LABEL_CreateText(&button->text, &rect, button->z + 1, font, text, ALIGN_CENTER | ALIGN_MIDDLE);
    }
}

static void button_GetRect(Button *button, Rect *rect)
{
    Anim *anim = &button->anim;
    int i;

    if (!button->width && !button->height) {
        if (SCENE_IsAdded(anim)) {
            SCENE_GetAnimRect(anim, rect);
            RECT_GetSize(rect, &button->width, &button->height);
            return;
        }
        for (i = 0; i < BUTTON_STATES; i++) {
            char *image = button->images[i];

            if (*image) {
                strcpy(anim->name, image);
                SCENE_AddAnim(anim, -1, -1, button->z);
                SCENE_GetAnimRect(anim, rect);
                SCENE_RemoveAnim(anim);
                RECT_GetSize(rect, &button->width, &button->height);
                return;
            }
        }
    } else {
        RECT_Make(rect, anim->defaultX, anim->defaultY, button->width, button->height);
    }
}

static void button_SetGroup(int id, int group)
{
    Button *button = button_Find(id);

    if (button)
        button->group = group;
}

void BUTTON_SetGroupState(int group, int state)
{
    int i;

    for (i = 0; i < MAX_BUTTONS; i++)
        if (buttons[i].active && buttons[i].group == group)
            button_ChangeState(&buttons[i], state);
}

static void button_ResetGroup(int group, int state)
{
    int i;

    for (i = 0; i < MAX_BUTTONS; i++)
        if (buttons[i].state != BUTTON_DISABLED && buttons[i].active && buttons[i].group == group)
            button_ChangeState(&buttons[i], state);
}

void BUTTON_MouseDown(int hotspot, int x, int y)
{
    Rect rect;
    int handled = 0;
    int i;

    for (i = 0; i < MAX_BUTTONS; i++) {
        Button *button = &buttons[i];

        if (button->active) {
            button_GetRect(button, &rect);
            if (RECT_Contains(x, y, &rect) && button->anim.hotspot == hotspot) {
                switch (button->type) {
                case BUTTON_PUSH:
                    handled = button_Press(button, x, y);
                    break;
                case BUTTON_RADIO:
                    handled = button_Select(button, x, y);
                    break;
                case BUTTON_TOGGLE:
                    handled = button_Toggle(button, x, y);
                    break;
                }
                if (handled)
                    break;
            }
        }
    }
}

static int button_Toggle(Button *button, int x, int y)
{
    if (button->state >= BUTTON_NORMAL && button->state <= BUTTON_PRESSED) {
        button_ChangeState(button, button->state == BUTTON_NORMAL);
        HANDLER_Post(EVENT_BUTTON_CLICK, EVENT_POSITION(x, y), button->anim.hotspot, 0, 0, 0, 0, 0);
        return 1;
    }
    return 0;
}

static int button_Press(Button *button, int x, int y)
{
    if (button->state != BUTTON_NORMAL)
        return 0;
    button_ChangeState(button, BUTTON_PRESSED);
    return 1;
}

static int button_Select(Button *button, int x, int y)
{
    if (button->state != BUTTON_NORMAL)
        return 0;
    button_ResetGroup(button->group, BUTTON_NORMAL);
    button_ChangeState(button, BUTTON_PRESSED);
    HANDLER_Post(EVENT_BUTTON_CLICK, EVENT_POSITION(x, y), button->anim.hotspot, 0, 0, 0, 0, 0);
    return 1;
}

void BUTTON_MouseUp(int hotspot, int x, int y)
{
    int handled = 0;
    int i;

    for (i = 0; i < MAX_BUTTONS; i++) {
        Button *button = &buttons[i];

        if (button->active) {
            switch (button->type) {
            case BUTTON_PUSH:
                handled = button_Release(button, x, y);
                break;
            }
            if (handled)
                break;
        }
    }
}

static int button_Release(Button *button, int x, int y)
{
    if (button->state != BUTTON_PRESSED)
        return 0;
    button_ChangeState(button, BUTTON_NORMAL);
    if (!button->hover)
        return 0;
    HANDLER_Post(EVENT_BUTTON_CLICK, EVENT_POSITION(x, y), button->anim.hotspot, 0, 0, 0, 0, 0);
    return 1;
}

void BUTTON_Leave(int hotspot)
{
    button_SetHover(hotspot, 0);
}

static void button_SetHover(int hotspot, int hover)
{
    int i;

    for (i = 0; i < MAX_BUTTONS; i++) {
        if (buttons[i].active && buttons[i].anim.hotspot == hotspot) {
            buttons[i].hover = hover;
            button_Update(&buttons[i]);
        }
    }
}

void BUTTON_Enter(int hotspot)
{
    button_SetHover(hotspot, 1);
}

static int button_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_MOUSE_DOWN:
        BUTTON_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        break;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        break;
    case EVENT_END_SCENE:
        BUTTON_Exit();
        break;
    }
    return 0;
}

int BUTTON_SetZ(int z)
{
    int previous = depth;

    depth = z;
    return previous;
}

void BUTTON_Create(int id, int x, int y, char *normal, char *pressed, char *disabled, char *alternate, char *text,
    char *hint, int flags)
{
    int hotspot;

    button_Add(id, x, y, depth, id, flags);
    if (normal && *normal)
        button_SetImage(id, BUTTON_NORMAL, normal);
    if (pressed && *pressed)
        button_SetImage(id, BUTTON_PRESSED, pressed);
    if (disabled && *disabled)
        button_SetImage(id, BUTTON_DISABLED, disabled);
    if (alternate && *alternate)
        button_SetImage(id, BUTTON_ALTERNATE, alternate);
    if (text && *text)
        BUTTON_SetProperty(id, BUTTON_TEXT, text);
    if (hint && *hint)
        BUTTON_SetProperty(id, BUTTON_HINT, hint);
    EVENT_GetHotspot(&hotspot);
    button_SetHover(hotspot, 1);
}

void BUTTON_CreateRadio(int group, int id, int x, int y, char *normal, char *pressed, char *disabled, char *alternate,
    char *text, char *hint, int flags)
{
    BUTTON_Create(id, x, y, normal, pressed, disabled, alternate, text, hint, flags);
    button_SetGroup(id, group);
    button_SetType(id, BUTTON_RADIO);
}

void BUTTON_CreateToggle(int id, int x, int y, char *normal, char *pressed, char *disabled, char *alternate, char *text,
    char *hint, int flags)
{
    BUTTON_Create(id, x, y, normal, pressed, disabled, alternate, text, hint, flags);
    button_SetType(id, BUTTON_TOGGLE);
}
