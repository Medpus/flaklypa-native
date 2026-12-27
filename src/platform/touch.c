#include "platform/touch.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include "platform/fontdata.h"
#include "platform/window.h"
#include "platform/windows.h"

#define PATH_SIZE 4096
#define LINE_SIZE 128
#define NAME_SIZE 32
#define FILE_SIZE (16 * 1024)
#define MAX_KEYS 11
#define BUTTON_SIZE 0.135f
#define SMALL_SIZE 0.085f
#define SMALL_TOP 0.25f
#define GAP 0.015f
#define CIRCLE_POINTS 48
#define DOUBLE_PRESS_TIME (500 * SDL_NS_PER_MS)
#define DOUBLE_PRESS_DISTANCE 0.04f
#define LETTER_SIZE 0.6f
#define HINT_SIZE 0.035f

/* How long the button that shows the others stays after a touch when there is a gamepad */
#define REVEAL_TIME (4 * SDL_NS_PER_SECOND)

/* These are not keys of the game. The file of the player has the numbers of all of them. */
#define KEY_TOGGLE (-1)
#define KEY_KEYBOARD (-2)
#define KEY_MOVE (-3)
#define KEY_RIGHT_CLICK (-4)
#define KEY_DONE (-5)
#define KEY_RESET (-6)

typedef enum {
    SYMBOL_LEFT,
    SYMBOL_RIGHT,
    SYMBOL_UP,
    SYMBOL_DOWN,
    SYMBOL_TEXT
} Symbol;

/* The column counts from the left side, or from the right side when it is negative. The row counts from the bottom.
   Small buttons are above the others, in one column on each side, and their row counts from the top. */
typedef struct {
    int key;
    Symbol symbol;
    const char *text;
    int column;
    int row;
    int isSmall;
} Key;

typedef struct {
    const char *name;
    int startsHidden;
    int needsKeyboard;
    Key keys[MAX_KEYS];
} Layout;

/* The scenes that share a layout */
typedef struct {
    const char *scene;
    const char *layout;
} Share;

typedef struct {
    SDL_Texture *texture;
    float width;
    float height;
} Label;

/* Where the player has moved a button, in parts of the window */
typedef struct {
    int isMoved;
    float x;
    float y;
} Place;

typedef struct {
    int key;
    Symbol symbol;
    const char *text;
    float x;
    float y;
    float radius;
    SDL_FingerID finger;
    /* NULL for a button that stays where it is */
    Place *place;
    /* From the finger to the middle of the button while it is moved */
    float grabX;
    float grabY;
    Label label;
} Button;

#define ARROW_LEFT {VK_LEFT, SYMBOL_LEFT, NULL, 1, 1}
#define ARROW_RIGHT {VK_RIGHT, SYMBOL_RIGHT, NULL, 2, 1}
#define ARROW_UP {VK_UP, SYMBOL_UP, NULL, -1, 2}
#define ARROW_DOWN {VK_DOWN, SYMBOL_DOWN, NULL, -1, 1}
#define SMALL(key, text, column, row) {key, SYMBOL_TEXT, text, column, row, 1}

/* Every scene has these. The corners at the top hold the help and exit buttons of the game. */
static const Key commonKeys[] = {
    SMALL(KEY_TOGGLE, "SKJUL", 1, 0), SMALL(VK_ESCAPE, "ESC", 1, 1), SMALL(KEY_MOVE, "FLYTT", 1, 2)};

/* The first one is for the scenes that are not mentioned. */
static const Layout layouts[] = {
    {"menus", 0, 0, {SMALL(VK_F1, "HJELP", -1, 0)}},
    /* The right mouse button opens the window that leads to the next room. */
    {"rooms", 0, 0,
        {SMALL(VK_SPACE, "HOPP", -1, 0), SMALL(KEY_RIGHT_CLICK, "NAVIGER", -1, 1),
            SMALL(VK_F1, "HJELP", -1, 2)}},
    {"films", 0, 0, {SMALL(VK_SPACE, "HOPP", -1, 0)}},
    /* The standard keys of the first driver. The trick is CTRL and the horn is SHIFT. */
    {"racing", 0, 0,
        {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {VK_CONTROL, SYMBOL_TEXT, "TRIKS", -2, 1},
            {VK_SHIFT, SYMBOL_TEXT, "TUT", -2, 2}, SMALL(VK_PRIOR, "INFO +", -1, 0),
            SMALL(VK_NEXT, "INFO -", -1, 1)}},
    {"mountain", 0, 0, {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {VK_SPACE, SYMBOL_TEXT, "HOPP", -2, 1}}},
    {"wheelbarrow", 0, 0, {ARROW_LEFT, ARROW_RIGHT, {VK_UP, SYMBOL_UP, NULL, -1, 1}}},
    {"beemaze", 0, 0, {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN}},
    {"balloonhunt", 0, 0,
        {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {'A', SYMBOL_TEXT, "FORT", -2, 2},
            {'Z', SYMBOL_TEXT, "SAKTE", -2, 1}, {VK_PRIOR, SYMBOL_TEXT, "KART +", 1, 2},
            {VK_NEXT, SYMBOL_TEXT, "KART -", 2, 2}}},
    /* Alone the player shoots with the space key. The first of several players uses ENTER. */
    {"bugzzz", 0, 0,
        {ARROW_LEFT, ARROW_RIGHT, {VK_SPACE, SYMBOL_TEXT, "SKYT", -1, 1}, {VK_RETURN, SYMBOL_TEXT, "ENTER", -1, 2}}},
    {"jigsaw", 1, 0, {ARROW_LEFT, ARROW_RIGHT, SMALL(KEY_RIGHT_CLICK, "H.KLIKK", -1, 0)}},
    {"pipeline", 0, 0, {SMALL(KEY_RIGHT_CLICK, "H.KLIKK", -1, 0), SMALL(VK_F1, "HJELP", -1, 1)}},
    /* The game reads SHIFT together with the right mouse button. */
    {"fence", 0, 0,
        {SMALL(VK_SHIFT, "SHIFT", -1, 0), SMALL(KEY_RIGHT_CLICK, "H.KLIKK", -1, 1), SMALL(VK_F1, "HJELP", -1, 2)}},
    {"activity", 0, 0,
        {SMALL(VK_DELETE, "SLETT", -1, 0), SMALL(KEY_RIGHT_CLICK, "H.KLIKK", -1, 1), SMALL(VK_F1, "HJELP", -1, 2)}},
    {"textinvader", 0, 1, {SMALL(KEY_KEYBOARD, "ABC", -1, 0)}},
};

static const Share shares[] = {{"yard", "rooms"}, {"desk", "rooms"}, {"house", "rooms"}, {"pee", "rooms"},
    {"tvroom", "rooms"}, {"garage", "rooms"}, {"morning", "rooms"}, {"outtent", "rooms"}, {"intent", "rooms"},
    {"buildacar", "rooms"}, {"tvstation", "rooms"}, {"intro", "rooms"}, {"outro", "rooms"}, {"birthday", "rooms"},
    {"goodbye", "rooms"}, {"town", "films"}, {"gallery", "films"}};

#define COMMON_KEYS ((int)SDL_arraysize(commonKeys))
#define ALL_KEYS (COMMON_KEYS + MAX_KEYS)
#define LAYOUTS ((int)SDL_arraysize(layouts))

/* The player also gets the two buttons that end the moving. */
#define MAX_BUTTONS (ALL_KEYS + 2)

static const Key keyboardKey = SMALL(KEY_KEYBOARD, "ABC", 1, 0);

static char filePath[PATH_SIZE];
static Place places[LAYOUTS][ALL_KEYS];
static int isHidden[LAYOUTS];

/* The scene has a layout while this is not negative. */
static int layout = -1;
static Button buttons[MAX_BUTTONS];
static Label hint;
static int buttonCount;
static int dialogCount;
static int isTextDialog;
static int isMoving;
static float placedWidth;
static float placedHeight;

static int hasGamepad;
static int showsWithGamepad;
static Uint64 revealTime;

static SDL_FingerID mouseFinger;
static Uint64 lastPress;
static float lastX;
static float lastY;

static const Key *touch_GetKey(int index, int i)
{
    const Key *key = i < COMMON_KEYS ? &commonKeys[i] : &layouts[index].keys[i - COMMON_KEYS];

    return key->key ? key : NULL;
}

static int touch_FindLayout(const char *name)
{
    int i;

    for (i = 0; i < LAYOUTS; i++) {
        if (!SDL_strcmp(layouts[i].name, name))
            return i;
    }
    return -1;
}

static void touch_ResetPlaces(int index)
{
    SDL_zeroa(places[index]);
}

/* A line has a layout and whether it is hidden, or a layout, a key and the place of its button. */
static void touch_ReadLine(const char *line)
{
    char name[NAME_SIZE];
    int index, key, i;
    float x, y;

    if (SDL_sscanf(line, "%31s", name) != 1)
        return;
    index = touch_FindLayout(name);
    if (index < 0)
        return;
    line += SDL_strlen(name);
    if (SDL_sscanf(line, " hidden %d", &i) == 1) {
        isHidden[index] = i != 0;
        return;
    }
    /* Also leaves out what is not a number. */
    if (SDL_sscanf(line, " %d %f %f", &key, &x, &y) != 3 || !(x >= 0 && x <= 1 && y >= 0 && y <= 1))
        return;
    for (i = 0; i < ALL_KEYS; i++) {
        const Key *found = touch_GetKey(index, i);

        if (found && found->key == key) {
            places[index][i].isMoved = 1;
            places[index][i].x = x;
            places[index][i].y = y;
        }
    }
}

void TOUCH_Open(const char *path)
{
    char *text;
    char *rest = NULL;
    char *line;
    int i;

    SDL_strlcpy(filePath, path, sizeof(filePath));
    for (i = 0; i < LAYOUTS; i++) {
        isHidden[i] = layouts[i].startsHidden;
        touch_ResetPlaces(i);
    }
    text = SDL_LoadFile(path, NULL);
    if (!text)
        return;
    for (line = SDL_strtok_r(text, "\r\n", &rest); line; line = SDL_strtok_r(NULL, "\r\n", &rest))
        touch_ReadLine(line);
    SDL_free(text);
}

static void touch_Save(void)
{
    static char text[FILE_SIZE];
    char line[LINE_SIZE];
    int i, j;

    text[0] = '\0';
    for (i = 0; i < LAYOUTS; i++) {
        SDL_snprintf(line, sizeof(line), "%s hidden %d\n", layouts[i].name, isHidden[i]);
        SDL_strlcat(text, line, sizeof(text));
        for (j = 0; j < ALL_KEYS; j++) {
            const Key *key = touch_GetKey(i, j);

            if (!key || !places[i][j].isMoved)
                continue;
            SDL_snprintf(line, sizeof(line), "%s %d %.4f %.4f\n", layouts[i].name, key->key, places[i][j].x,
                places[i][j].y);
            SDL_strlcat(text, line, sizeof(text));
        }
    }
    if (!SDL_SaveFile(filePath, text, SDL_strlen(text)))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Kunne ikke lagre knappene. (%s)", SDL_GetError());
}

void TOUCH_SetScene(const char *name)
{
    int i;

    TOUCH_ReleaseAll();
    layout = name ? touch_FindLayout(name) : -1;
    for (i = 0; name && i < (int)SDL_arraysize(shares); i++) {
        if (!SDL_strcmp(shares[i].scene, name))
            layout = touch_FindLayout(shares[i].layout);
    }
    if (name && layout < 0)
        layout = 0;
    dialogCount = 0;
    isTextDialog = 0;
    placedWidth = 0;
    WINDOW_ShowKeyboard(layout >= 0 && layouts[layout].needsKeyboard);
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

void TOUCH_SetTextDialog(int isOpen)
{
    isTextDialog = isOpen;
    placedWidth = 0;
    WINDOW_ShowKeyboard(isOpen);
}

void TOUCH_SetGamepad(int isConnected)
{
    if (hasGamepad == isConnected)
        return;
    hasGamepad = isConnected;
    showsWithGamepad = 0;
    revealTime = 0;
    TOUCH_StopMoving();
    placedWidth = 0;
}

int TOUCH_IsMoving(void)
{
    return isMoving;
}

static void touch_SetMoving(int isStarted)
{
    TOUCH_ReleaseAll();
    isMoving = isStarted;
    placedWidth = 0;
}

void TOUCH_StopMoving(void)
{
    if (isMoving)
        touch_SetMoving(0);
}

static void touch_ClearLabel(Label *label)
{
    SDL_DestroyTexture(label->texture);
    SDL_zerop(label);
}

static void touch_RemoveButtons(void)
{
    int i;

    TOUCH_ReleaseAll();
    for (i = 0; i < buttonCount; i++)
        touch_ClearLabel(&buttons[i].label);
    touch_ClearLabel(&hint);
    buttonCount = 0;
}

void TOUCH_ResetTextures(void)
{
    int i;

    for (i = 0; i < buttonCount; i++)
        touch_ClearLabel(&buttons[i].label);
    touch_ClearLabel(&hint);
}

static Button *touch_AddButton(int key, Symbol symbol, const char *text, float x, float y, float radius)
{
    Button *button = &buttons[buttonCount++];

    SDL_zerop(button);
    button->key = key;
    button->symbol = symbol;
    button->text = text;
    button->x = x;
    button->y = y;
    button->radius = radius;
    return button;
}

/* The whole button stays on the screen, also when the window has another shape than when it was moved. */
static void touch_KeepInside(Button *button, float width, float height)
{
    button->x = SDL_clamp(button->x, button->radius, width - button->radius);
    button->y = SDL_clamp(button->y, button->radius, height - button->radius);
}

static void touch_AddKey(const Key *key, Place *place, const char *text, float width, float height)
{
    float size = height * (key->isSmall ? SMALL_SIZE : BUTTON_SIZE);
    float step = size + height * GAP;
    float x, y;
    Button *button;

    if (key->isSmall) {
        x = height * GAP + size / 2;
        y = height * SMALL_TOP + key->row * step;
        if (key->column < 0)
            x = width - x;
    } else {
        x = key->column > 0 ? (key->column - 0.5f) * step : width + (key->column + 0.5f) * step;
        y = height - (key->row - 0.5f) * step;
    }
    if (place && place->isMoved) {
        x = place->x * width;
        y = place->y * height;
    }
    button = touch_AddButton(key->key, key->symbol, text, x, y, size / 2);
    button->place = place;
    touch_KeepInside(button, width, height);
}

static int touch_HoldsButton(void)
{
    int i;

    for (i = 0; i < buttonCount; i++) {
        if (buttons[i].finger)
            return 1;
    }
    return 0;
}

static void touch_PlaceButtons(float width, float height)
{
    int isShown = !hasGamepad || showsWithGamepad;
    int i;

    /* A button that is about to be released stays that long. */
    if (revealTime && SDL_GetTicksNS() - revealTime > REVEAL_TIME && !touch_HoldsButton()) {
        revealTime = 0;
        placedWidth = 0;
    }
    if (width == placedWidth && height == placedHeight)
        return;
    touch_RemoveButtons();
    placedWidth = width;
    placedHeight = height;
    if (layout < 0 || (!isShown && !revealTime))
        return;
    if (dialogCount) {
        if (isTextDialog)
            touch_AddKey(&keyboardKey, NULL, keyboardKey.text, width, height);
        return;
    }
    /* The first ones are found first and drawn on top. */
    if (isMoving) {
        float radius = height * BUTTON_SIZE / 2;

        touch_AddButton(KEY_DONE, SYMBOL_TEXT, "FERDIG", width / 2 - 1.2f * radius, 1.2f * radius, radius);
        touch_AddButton(KEY_RESET, SYMBOL_TEXT, "NULLSTILL", width / 2 + 1.2f * radius, 1.2f * radius, radius);
    }
    if (!hasGamepad)
        isShown = !isHidden[layout];
    for (i = 0; i < ALL_KEYS; i++) {
        const Key *key = touch_GetKey(layout, i);

        if (key && (isShown || key->key == KEY_TOGGLE))
            touch_AddKey(key, &places[layout][i], isShown ? key->text : "VIS", width, height);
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

    for (i = 0; !isMoving && i < buttonCount; i++) {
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
    else if (button->key == KEY_RIGHT_CLICK)
        WINDOW_PressPointer(SDL_BUTTON_RIGHT, 1);
}

static void touch_Release(Button *button)
{
    int key = button->key;

    button->finger = 0;
    if (key > 0) {
        WINDOW_PressKey(key, 0);
    } else if (key == KEY_TOGGLE) {
        placedWidth = 0;
        if (hasGamepad) {
            showsWithGamepad = !showsWithGamepad;
            return;
        }
        isHidden[layout] = !isHidden[layout];
        touch_Save();
    } else if (key == KEY_MOVE) {
        /* The game would never hear that a finger on the picture was lifted. */
        if (!mouseFinger)
            touch_SetMoving(1);
    } else if (key == KEY_KEYBOARD) {
        WINDOW_ShowKeyboard(1);
    }
}

void TOUCH_ReleaseAll(void)
{
    int i;

    for (i = 0; i < buttonCount; i++) {
        if (buttons[i].finger && buttons[i].key > 0 && !isMoving)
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

static void touch_Grab(Button *button, SDL_FingerID finger, float x, float y)
{
    if (button->finger)
        return;
    button->finger = finger;
    button->grabX = button->x - x;
    button->grabY = button->y - y;
}

static void touch_Drag(Button *button, float x, float y, float width, float height)
{
    int i;

    if (!button->place)
        return;
    button->x = x + button->grabX;
    button->y = y + button->grabY;
    /* The buttons that end the moving would cover it. */
    for (i = 0; i < buttonCount; i++) {
        float distance = buttons[i].radius + button->radius;

        if (!buttons[i].place && SDL_fabsf(button->x - buttons[i].x) < distance)
            button->y = SDL_max(button->y, buttons[i].y + distance);
    }
    touch_KeepInside(button, width, height);
    button->place->isMoved = 1;
    button->place->x = button->x / width;
    button->place->y = button->y / height;
}

static void touch_Drop(Button *button)
{
    int key = button->key;

    button->finger = 0;
    if (key == KEY_RESET) {
        touch_ResetPlaces(layout);
        placedWidth = 0;
    }
    touch_Save();
    if (key == KEY_DONE)
        touch_SetMoving(0);
}

static void touch_MoveButton(const SDL_TouchFingerEvent *finger, float x, float y, float width, float height)
{
    Button *button = finger->type == SDL_EVENT_FINGER_DOWN ? touch_FindButton(x, y) : touch_FindFinger(finger->fingerID);

    if (!button)
        return;
    if (finger->type == SDL_EVENT_FINGER_DOWN)
        touch_Grab(button, finger->fingerID, x, y);
    else if (finger->type == SDL_EVENT_FINGER_MOTION)
        touch_Drag(button, x, y, width, height);
    else
        touch_Drop(button);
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

    touch_PlaceButtons(width, height);
    if (isMoving) {
        touch_MoveButton(finger, x, y, width, height);
        return TOUCH_NOTHING;
    }
    button = touch_FindFinger(finger->fingerID);
    switch (finger->type) {
    case SDL_EVENT_FINGER_DOWN:
        button = touch_FindButton(x, y);
        if (!button) {
            if (hasGamepad && !showsWithGamepad) {
                placedWidth = revealTime ? placedWidth : 0;
                revealTime = SDL_GetTicksNS();
            }
            return touch_PressMouse(finger, x, y, height);
        }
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

static FT_Face touch_GetFace(void)
{
    static FT_Library library;
    static FT_Face face;

    if (!library && !FT_Init_FreeType(&library))
        FT_New_Memory_Face(library, FONTDATA_bold, FONTDATA_boldSize, 0, &face);
    return face;
}

/* The width of the text when its letters are one pixel high */
static float touch_MeasureText(FT_Face face, const char *text)
{
    size_t length = SDL_strlen(text);
    float width = 0;

    while (length) {
        if (!FT_Load_Char(face, SDL_StepUTF8(&text, &length), FT_LOAD_NO_SCALE))
            width += (float)face->glyph->advance.x / face->units_per_EM;
    }
    return width;
}

static void touch_WriteLetter(SDL_Surface *surface, const FT_GlyphSlot glyph, int x, int y)
{
    int row, column;

    for (row = 0; row < (int)glyph->bitmap.rows; row++) {
        for (column = 0; column < (int)glyph->bitmap.width; column++) {
            int left = x + column;
            int top = y + row;

            if (left >= 0 && left < surface->w && top >= 0 && top < surface->h)
                ((Uint8 *)surface->pixels)[top * surface->pitch + 4 * left + 3]
                    = SDL_max(((Uint8 *)surface->pixels)[top * surface->pitch + 4 * left + 3],
                        glyph->bitmap.buffer[row * glyph->bitmap.pitch + column]);
        }
    }
}

static void touch_CreateLabel(SDL_Renderer *renderer, Label *label, const char *text, float maxWidth, float size)
{
    FT_Face face = touch_GetFace();
    SDL_Surface *surface;
    size_t length = SDL_strlen(text);
    float width, x;

    if (!face)
        return;
    width = touch_MeasureText(face, text);
    size = SDL_min(size, maxWidth / width);
    surface = SDL_CreateSurface((int)SDL_ceilf(width * size) + 2, (int)SDL_ceilf(size * 1.4f), SDL_PIXELFORMAT_RGBA32);
    if (!surface)
        return;
    SDL_FillSurfaceRect(surface, NULL, SDL_MapSurfaceRGBA(surface, 255, 255, 255, 0));
    FT_Set_Char_Size(face, 0, (FT_F26Dot6)(size * 64), 72, 72);
    for (x = 1; length; x += face->glyph->linearHoriAdvance / 65536.0f) {
        if (FT_Load_Char(face, SDL_StepUTF8(&text, &length), FT_LOAD_RENDER | FT_LOAD_NO_HINTING))
            break;
        touch_WriteLetter(surface, face->glyph, (int)SDL_roundf(x) + face->glyph->bitmap_left,
            (int)SDL_roundf(size * 1.06f) - face->glyph->bitmap_top);
    }
    label->texture = SDL_CreateTextureFromSurface(renderer, surface);
    label->width = (float)surface->w;
    label->height = (float)surface->h;
    SDL_DestroySurface(surface);
}

static void touch_DrawText(SDL_Renderer *renderer, Label *label, const char *text, float x, float y, float maxWidth,
    float size)
{
    SDL_FRect rect;

    if (!label->texture)
        touch_CreateLabel(renderer, label, text, maxWidth, size);
    if (!label->texture)
        return;
    rect.x = SDL_roundf(x - label->width / 2);
    rect.y = SDL_roundf(y - label->height / 2);
    rect.w = label->width;
    rect.h = label->height;
    SDL_RenderTexture(renderer, label->texture, NULL, &rect);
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
    if (isMoving) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 150);
        SDL_RenderFillRect(renderer, NULL);
        touch_DrawText(renderer, &hint, "Dra knappene dit du vil ha dem", width / 2, height / 2, width * 0.6f,
            height * HINT_SIZE);
    }
    for (i = buttonCount - 1; i >= 0; i--) {
        Button *button = &buttons[i];

        touch_DrawCircle(renderer, button->x, button->y, button->radius, ring);
        touch_DrawCircle(renderer, button->x, button->y, button->radius * 0.95f, button->finger ? held : idle);
        if (button->symbol == SYMBOL_TEXT)
            touch_DrawText(renderer, &button->label, button->text, button->x, button->y, button->radius * 1.75f,
                button->radius * LETTER_SIZE);
        else
            touch_DrawArrow(renderer, button, mark);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}
