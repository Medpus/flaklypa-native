#include "platform/touch.h"

#include "platform/window.h"
#include "platform/windows.h"

#define MAX_BUTTONS 12
#define MAX_KEYS 10
#define BUTTON_SIZE 0.135f
#define SMALL_SIZE 0.085f
#define GAP 0.015f
#define CIRCLE_POINTS 32
#define DOUBLE_PRESS_TIME (500 * SDL_NS_PER_MS)
#define DOUBLE_PRESS_DISTANCE 0.04f
#define LETTER_SIZE 8

/* These are not keys of the game. */
#define KEY_TOGGLE (-1)
#define KEY_KEYBOARD (-2)

typedef enum {
    SYMBOL_LEFT,
    SYMBOL_RIGHT,
    SYMBOL_UP,
    SYMBOL_DOWN,
    SYMBOL_TEXT
} Symbol;

/* The column counts from the left side, or from the right side when it is negative. The row counts from the bottom. */
typedef struct {
    int key;
    Symbol symbol;
    const char *text;
    int column;
    int row;
} Key;

typedef struct {
    const char *scene;
    int startsHidden;
    int needsKeyboard;
    Key keys[MAX_KEYS];
} Layout;

typedef struct {
    int key;
    Symbol symbol;
    const char *text;
    float x;
    float y;
    float radius;
    SDL_FingerID finger;
} Button;

#define ARROW_LEFT {VK_LEFT, SYMBOL_LEFT, NULL, 1, 1}
#define ARROW_RIGHT {VK_RIGHT, SYMBOL_RIGHT, NULL, 2, 1}
#define ARROW_UP {VK_UP, SYMBOL_UP, NULL, -1, 2}
#define ARROW_DOWN {VK_DOWN, SYMBOL_DOWN, NULL, -1, 1}

static const Layout layouts[] = {
    /* The standard keys of the first driver. The trick is CTRL and the horn is SHIFT. */
    {"racing", 0, 0,
        {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {VK_CONTROL, SYMBOL_TEXT, "TRIKS", -2, 1},
            {VK_SHIFT, SYMBOL_TEXT, "TUT", -2, 2}}},
    {"mountain", 0, 0, {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {VK_SPACE, SYMBOL_TEXT, "HOPP", -2, 1}}},
    {"wheelbarrow", 0, 0, {ARROW_LEFT, ARROW_RIGHT, {VK_UP, SYMBOL_UP, NULL, -1, 1}}},
    {"beemaze", 0, 0, {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN}},
    {"balloonhunt", 0, 0,
        {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {'A', SYMBOL_TEXT, "FORT", -2, 2},
            {'Z', SYMBOL_TEXT, "SAKTE", -2, 1}, {VK_PRIOR, SYMBOL_TEXT, "KART+", 1, 2},
            {VK_NEXT, SYMBOL_TEXT, "KART-", 2, 2}}},
    /* Alone the player shoots with the space key. The first of several players uses ENTER. */
    {"bugzzz", 0, 0,
        {ARROW_LEFT, ARROW_RIGHT, {VK_SPACE, SYMBOL_TEXT, "SKYT", -1, 1}, {VK_RETURN, SYMBOL_TEXT, "ENTER", -1, 2}}},
    {"jigsaw", 1, 0, {ARROW_LEFT, ARROW_RIGHT}},
    {"textinvader", 0, 1, {{0}}},
};

static const Layout *layout;
static Button buttons[MAX_BUTTONS];
static int buttonCount;
static int isHidden;
static int dialogCount;
static int usesGamepad;
static float placedWidth;
static float placedHeight;

static SDL_FingerID mouseFinger;
static Uint64 lastPress;
static float lastX;
static float lastY;

void TOUCH_SetScene(const char *name)
{
    int i;

    TOUCH_ReleaseAll();
    layout = NULL;
    for (i = 0; name && i < (int)SDL_arraysize(layouts); i++) {
        if (!SDL_strcmp(layouts[i].scene, name))
            layout = &layouts[i];
    }
    isHidden = layout && layout->startsHidden;
    dialogCount = 0;
    placedWidth = 0;
    WINDOW_ShowKeyboard(layout && layout->needsKeyboard);
}

void TOUCH_SetDialog(int isOpen)
{
    dialogCount = SDL_max(0, dialogCount + (isOpen ? 1 : -1));
    placedWidth = 0;
}

int TOUCH_HasDialog(void)
{
    return dialogCount > 0;
}

void TOUCH_SetGamepad(int isUsed)
{
    if (usesGamepad == isUsed)
        return;
    usesGamepad = isUsed;
    placedWidth = 0;
}

static void touch_AddButton(int key, Symbol symbol, const char *text, float x, float y, float radius)
{
    Button *button = &buttons[buttonCount++];

    button->key = key;
    button->symbol = symbol;
    button->text = text;
    button->x = x;
    button->y = y;
    button->radius = radius;
    button->finger = 0;
}

static void touch_PlaceButtons(float width, float height)
{
    float size = height * BUTTON_SIZE;
    float step = size + height * GAP;
    float small = height * SMALL_SIZE;
    float edge = height * GAP + small / 2;
    int i;

    if (width == placedWidth && height == placedHeight)
        return;
    TOUCH_ReleaseAll();
    placedWidth = width;
    placedHeight = height;
    buttonCount = 0;
    if (!layout || dialogCount || usesGamepad)
        return;
    /* The corners at the top hold the help and exit buttons of the game. */
    if (layout->needsKeyboard) {
        touch_AddButton(KEY_KEYBOARD, SYMBOL_TEXT, "ABC", edge, height * 0.25f, small / 2);
        return;
    }
    touch_AddButton(KEY_TOGGLE, SYMBOL_TEXT, isHidden ? "VIS" : "SKJUL", edge, height * 0.25f, small / 2);
    if (isHidden)
        return;
    touch_AddButton(VK_ESCAPE, SYMBOL_TEXT, "ESC", edge, height * 0.25f + small + height * GAP, small / 2);
    for (i = 0; i < MAX_KEYS && layout->keys[i].key; i++) {
        const Key *key = &layout->keys[i];
        float x = key->column > 0 ? (key->column - 0.5f) * step : width + (key->column + 0.5f) * step;

        touch_AddButton(key->key, key->symbol, key->text, x, height - (key->row - 0.5f) * step, size / 2);
    }
}

static Button *touch_FindButton(float x, float y)
{
    int i;

    for (i = 0; i < buttonCount; i++) {
        float dx = x - buttons[i].x;
        float dy = y - buttons[i].y;

        if (dx * dx + dy * dy <= buttons[i].radius * buttons[i].radius)
            return &buttons[i];
    }
    return NULL;
}

static Button *touch_FindFinger(SDL_FingerID finger)
{
    int i;

    for (i = 0; i < buttonCount; i++) {
        if (buttons[i].finger == finger)
            return &buttons[i];
    }
    return NULL;
}

int TOUCH_IsKeyDown(int key)
{
    int i;

    for (i = 0; i < buttonCount; i++) {
        if (buttons[i].finger && buttons[i].key == key)
            return 1;
    }
    return 0;
}

static void touch_Press(Button *button, SDL_FingerID finger)
{
    if (button->finger)
        return;
    button->finger = finger;
    if (button->key > 0)
        WINDOW_PressKey(button->key, 1);
}

static void touch_Release(Button *button)
{
    int key = button->key;

    button->finger = 0;
    if (key > 0) {
        WINDOW_PressKey(key, 0);
    } else if (key == KEY_TOGGLE) {
        isHidden = !isHidden;
        placedWidth = 0;
    } else if (key == KEY_KEYBOARD) {
        WINDOW_ShowKeyboard(1);
    }
}

void TOUCH_ReleaseAll(void)
{
    int i;

    for (i = 0; i < buttonCount; i++) {
        if (buttons[i].finger && buttons[i].key > 0)
            WINDOW_PressKey(buttons[i].key, 0);
        buttons[i].finger = 0;
    }
}

/* A finger can slide from one button to the next, for example to steer the other way. */
static void touch_Slide(Button *from, float x, float y, SDL_FingerID finger)
{
    Button *to = touch_FindButton(x, y);

    if (!to || to == from || to->finger || to->key <= 0 || from->key <= 0 || to->key == VK_ESCAPE
        || from->key == VK_ESCAPE)
        return;
    touch_Release(from);
    touch_Press(to, finger);
}

static TouchAction touch_PressMouse(const SDL_TouchFingerEvent *finger, float x, float y, float height)
{
    float limit = height * DOUBLE_PRESS_DISTANCE;
    int isDouble;

    if (mouseFinger)
        return TOUCH_RIGHT_PRESS;
    mouseFinger = finger->fingerID;
    isDouble = lastPress && finger->timestamp - lastPress < DOUBLE_PRESS_TIME && SDL_fabsf(x - lastX) < limit
        && SDL_fabsf(y - lastY) < limit;
    lastPress = isDouble ? 0 : finger->timestamp;
    lastX = x;
    lastY = y;
    return isDouble ? TOUCH_DOUBLE_PRESS : TOUCH_PRESS;
}

TouchAction TOUCH_HandleFinger(const SDL_TouchFingerEvent *finger, float width, float height)
{
    float x = finger->x * width;
    float y = finger->y * height;
    Button *button;

    if (finger->type == SDL_EVENT_FINGER_DOWN)
        TOUCH_SetGamepad(0);
    touch_PlaceButtons(width, height);
    button = touch_FindFinger(finger->fingerID);
    switch (finger->type) {
    case SDL_EVENT_FINGER_DOWN:
        button = touch_FindButton(x, y);
        if (!button)
            return touch_PressMouse(finger, x, y, height);
        touch_Press(button, finger->fingerID);
        return TOUCH_NOTHING;
    case SDL_EVENT_FINGER_MOTION:
        if (button)
            touch_Slide(button, x, y, finger->fingerID);
        return finger->fingerID == mouseFinger ? TOUCH_MOVE : TOUCH_NOTHING;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        if (button)
            touch_Release(button);
        if (finger->fingerID != mouseFinger)
            return TOUCH_NOTHING;
        mouseFinger = 0;
        return TOUCH_RELEASE;
    default:
        return TOUCH_NOTHING;
    }
}

static void touch_DrawCircle(SDL_Renderer *renderer, float x, float y, float radius, SDL_FColor color)
{
    SDL_Vertex vertices[CIRCLE_POINTS + 1];
    int indices[3 * CIRCLE_POINTS];
    int i;

    SDL_zeroa(vertices);
    vertices[CIRCLE_POINTS].position.x = x;
    vertices[CIRCLE_POINTS].position.y = y;
    vertices[CIRCLE_POINTS].color = color;
    for (i = 0; i < CIRCLE_POINTS; i++) {
        float angle = 2 * SDL_PI_F * i / CIRCLE_POINTS;

        vertices[i].position.x = x + SDL_cosf(angle) * radius;
        vertices[i].position.y = y + SDL_sinf(angle) * radius;
        vertices[i].color = color;
        indices[3 * i] = CIRCLE_POINTS;
        indices[3 * i + 1] = i;
        indices[3 * i + 2] = (i + 1) % CIRCLE_POINTS;
    }
    SDL_RenderGeometry(renderer, NULL, vertices, SDL_arraysize(vertices), indices, SDL_arraysize(indices));
}

static void touch_DrawArrow(SDL_Renderer *renderer, const Button *button, SDL_FColor color)
{
    static const SDL_FPoint directions[] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    SDL_FPoint direction = directions[button->symbol];
    float size = button->radius * 0.5f;
    SDL_Vertex vertices[3];
    int i;

    SDL_zeroa(vertices);
    for (i = 0; i < 3; i++) {
        float along = i ? -0.6f : 1.0f;
        float across = i ? 2.0f * i - 3 : 0;

        vertices[i].position.x = button->x + (direction.x * along - direction.y * across) * size;
        vertices[i].position.y = button->y + (direction.y * along + direction.x * across) * size;
        vertices[i].color = color;
    }
    SDL_RenderGeometry(renderer, NULL, vertices, 3, NULL, 0);
}

static void touch_DrawText(SDL_Renderer *renderer, const Button *button)
{
    float width = (float)SDL_strlen(button->text) * LETTER_SIZE;
    float scale = SDL_max(1.0f, SDL_floorf(button->radius * 1.7f / width));

    /* Short texts would otherwise become much larger than the long ones. */
    scale = SDL_min(scale, SDL_max(1.0f, SDL_floorf(button->radius * 0.6f / LETTER_SIZE)));
    SDL_SetRenderScale(renderer, scale, scale);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 230);
    SDL_RenderDebugText(renderer, button->x / scale - width / 2, button->y / scale - LETTER_SIZE / 2.0f, button->text);
    SDL_SetRenderScale(renderer, 1, 1);
}

void TOUCH_Draw(SDL_Renderer *renderer, float width, float height)
{
    static const SDL_FColor ring = {1, 1, 1, 0.45f};
    static const SDL_FColor idle = {0, 0, 0, 0.45f};
    static const SDL_FColor held = {0.14f, 0.41f, 0.78f, 0.75f};
    static const SDL_FColor mark = {1, 1, 1, 0.9f};
    int i;

    touch_PlaceButtons(width, height);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (i = 0; i < buttonCount; i++) {
        const Button *button = &buttons[i];

        touch_DrawCircle(renderer, button->x, button->y, button->radius, ring);
        touch_DrawCircle(renderer, button->x, button->y, button->radius * 0.95f, button->finger ? held : idle);
        if (button->symbol == SYMBOL_TEXT)
            touch_DrawText(renderer, button);
        else
            touch_DrawArrow(renderer, button, mark);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}
