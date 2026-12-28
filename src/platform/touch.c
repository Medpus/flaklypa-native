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

/* Physical button sizes in Android dp (160 dp = 1 inch). They only shrink when a side is too tall for the safe area. */
#define BIG_DP 58.0f
#define SMALL_DP 46.0f
#define GAP_DP 10.0f
#define SMALL_TOP_RATIO 0.18f

#define CIRCLE_POINTS 48
#define DOUBLE_PRESS_TIME (500 * SDL_NS_PER_MS)
#define DOUBLE_PRESS_DISTANCE 0.045f
#define REVEAL_TIME (5 * SDL_NS_PER_SECOND)
#define LETTER_SIZE 0.6f
#define HINT_SIZE 0.035f

/* Virtual actions that are not game keys. Saved in touch.txt by their numeric ID. */
#define KEY_TOGGLE (-1)
#define KEY_KEYBOARD (-2)
#define KEY_MOVE (-3)
#define KEY_RIGHT_CLICK (-4)
#define KEY_DONE (-5)
#define KEY_RESET (-6)
#define KEY_RIGHT_MODE (-7)

typedef enum {
    SYMBOL_LEFT,
    SYMBOL_RIGHT,
    SYMBOL_UP,
    SYMBOL_DOWN,
    SYMBOL_TEXT
} Symbol;

/* Positive column counts from the left edge, negative from the right. Row counts from the bottom for large buttons
   and from the top of the side column for small buttons. The picture makes room for every column, so keep them few. */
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
    int needsKeyboard;
    Key keys[MAX_KEYS];
} Layout;

/* Scenes that share a button layout */
typedef struct {
    const char *scene;
    const char *layout;
} Share;

/* Button sizes in pixels, and how many rows and columns each side has. Index 0 is the left side. */
typedef struct {
    float big;
    float small;
    float gap;
    int bigRows[2];
    int bigColumns[2];
    int smallRows[2];
} Grid;

typedef struct {
    SDL_Texture *texture;
    float width;
    float height;
} Label;

/* Saved position of a moved button, normalized to the window size */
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
    /* NULL for fixed buttons such as FERDIG and NULLSTILL */
    Place *place;
    float grabX;
    float grabY;
    Label label;
} Button;

#define ARROW_LEFT {VK_LEFT, SYMBOL_LEFT, NULL, 1, 1, 0}
#define ARROW_RIGHT {VK_RIGHT, SYMBOL_RIGHT, NULL, 2, 1, 0}
#define ARROW_UP {VK_UP, SYMBOL_UP, NULL, -1, 2, 0}
#define ARROW_DOWN {VK_DOWN, SYMBOL_DOWN, NULL, -1, 1, 0}
#define SMALL(key, text, column, row) {key, SYMBOL_TEXT, text, column, row, 1}

/* Every scene has these on the left side, below the top-left help corner. */
static const Key commonKeys[] = {
    SMALL(KEY_TOGGLE, "SKJUL", 1, 0), SMALL(VK_ESCAPE, "ESC", 1, 1), SMALL(KEY_MOVE, "FLYTT", 1, 2)};

/* The first layout is the fallback for scenes not listed explicitly. */
static const Layout layouts[] = {
    {"menus", 0, {SMALL(VK_F1, "HJELP", -1, 0)}},
    /* Right-clicking anywhere in a room opens the navigation window. */
    {"rooms", 0,
        {SMALL(VK_SPACE, "HOPP", -1, 0), SMALL(KEY_RIGHT_CLICK, "NAVIGER", -1, 1), SMALL(VK_F1, "HJELP", -1, 2)}},
    {"films", 0, {SMALL(VK_SPACE, "HOPP", -1, 0)}},
    /* Standard keys for driver 1: arrows steer, CTRL does tricks, SHIFT honks. */
    {"racing", 0,
        {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {VK_CONTROL, SYMBOL_TEXT, "TRIKS", -1, 3, 0},
            {VK_SHIFT, SYMBOL_TEXT, "TUT", -1, 4, 0}, SMALL(VK_PRIOR, "INFO +", -1, 0),
            SMALL(VK_NEXT, "INFO -", -1, 1)}},
    {"mountain", 0, {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {VK_SPACE, SYMBOL_TEXT, "HOPP", -1, 3, 0}}},
    {"wheelbarrow", 0, {ARROW_LEFT, ARROW_RIGHT, {VK_UP, SYMBOL_UP, NULL, -1, 1, 0}}},
    {"beemaze", 0, {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN}},
    {"balloonhunt", 0,
        {ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN, {'A', SYMBOL_TEXT, "FORT", -1, 4, 0},
            {'Z', SYMBOL_TEXT, "SAKTE", -1, 3, 0}, {VK_PRIOR, SYMBOL_TEXT, "KART +", 1, 2, 0},
            {VK_NEXT, SYMBOL_TEXT, "KART -", 2, 2, 0}}},
    /* Single player shoots with SPACE; player 1 in multiplayer shoots with ENTER. */
    {"bugzzz", 0,
        {ARROW_LEFT, ARROW_RIGHT, {VK_SPACE, SYMBOL_TEXT, "SKYT", -1, 1, 0}, SMALL(VK_RETURN, "ENTER", -1, 0)}},
    /* Scenes where right-click targets a specific object use one-shot H.KLIKK mode. */
    {"jigsaw", 0, {ARROW_LEFT, ARROW_RIGHT, SMALL(KEY_RIGHT_MODE, "H.KLIKK", -1, 0)}},
    {"pipeline", 0, {SMALL(KEY_RIGHT_MODE, "H.KLIKK", -1, 0), SMALL(VK_F1, "HJELP", -1, 1)}},
    /* Fence deletes a note on SHIFT + right-click. */
    {"fence", 0,
        {SMALL(VK_SHIFT, "SHIFT", -1, 0), SMALL(KEY_RIGHT_MODE, "H.KLIKK", -1, 1), SMALL(VK_F1, "HJELP", -1, 2)}},
    {"activity", 0,
        {SMALL(VK_DELETE, "SLETT", -1, 0), SMALL(KEY_RIGHT_MODE, "H.KLIKK", -1, 1), SMALL(VK_F1, "HJELP", -1, 2)}},
    {"textinvader", 1, {SMALL(KEY_KEYBOARD, "ABC", -1, 0)}},
};

static const Share shares[] = {{"yard", "rooms"}, {"desk", "rooms"}, {"house", "rooms"}, {"pee", "rooms"},
    {"tvroom", "rooms"}, {"garage", "rooms"}, {"morning", "rooms"}, {"outtent", "rooms"}, {"intent", "rooms"},
    {"buildacar", "rooms"}, {"tvstation", "rooms"}, {"intro", "rooms"}, {"outro", "rooms"}, {"birthday", "rooms"},
    {"goodbye", "rooms"}, {"town", "films"}, {"gallery", "films"}};

#define COMMON_KEYS ((int)SDL_arraysize(commonKeys))
#define ALL_KEYS (COMMON_KEYS + MAX_KEYS)
#define LAYOUTS ((int)SDL_arraysize(layouts))
#define MAX_BUTTONS (ALL_KEYS + 2)

static const Key keyboardKey = SMALL(KEY_KEYBOARD, "ABC", 1, 0);

static char filePath[PATH_SIZE];
static Place places[LAYOUTS][ALL_KEYS];
static int isHidden[LAYOUTS];

static FT_Library ftLibrary;
static FT_Face ftFace;

/* Non-negative while a scene is active */
static int layout = -1;
/* The last active layout, so the picture keeps its place between scenes */
static int lastLayout = -1;
static Button buttons[MAX_BUTTONS];
static Label hint;
static int buttonCount;
static int dialogCount;
static int isTextDialog;
static int isMoving;
static int rightClickMode;
static int hasGamepad;
static int showsWithGamepad;
static Uint64 revealTime;
static float placedWidth;
static float placedHeight;
static SDL_FRect placedSafe;
static float placedScale;

static SDL_FingerID mouseFinger;
static float mouseX;
static float mouseY;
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
        isHidden[i] = 0;
        touch_ResetPlaces(i);
    }
    text = SDL_LoadFile(path, NULL);
    if (!text)
        return;
    for (line = SDL_strtok_r(text, "\r\n", &rest); line; line = SDL_strtok_r(NULL, "\r\n", &rest))
        touch_ReadLine(line);
    SDL_free(text);
}

void TOUCH_Close(void)
{
    touch_RemoveButtons();
    if (ftLibrary) {
        FT_Done_FreeType(ftLibrary);
        ftLibrary = NULL;
        ftFace = NULL;
    }
}

static void touch_Save(void)
{
    static char text[FILE_SIZE];
    char line[LINE_SIZE];
    int i, j;

    if (!*filePath)
        return;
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
    if (layout >= 0)
        lastLayout = layout;
    dialogCount = 0;
    isTextDialog = 0;
    isMoving = 0;
    rightClickMode = 0;
    placedWidth = 0;
    WINDOW_ShowKeyboard(layout >= 0 && layouts[layout].needsKeyboard);
}

void TOUCH_SetDialog(int isOpen)
{
    if (isOpen)
        TOUCH_ReleaseAll();
    dialogCount = SDL_max(0, dialogCount + (isOpen ? 1 : -1));
    rightClickMode = 0;
    placedWidth = 0;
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

void TOUCH_ResetTextures(void)
{
    int i;

    for (i = 0; i < buttonCount; i++)
        touch_ClearLabel(&buttons[i].label);
    touch_ClearLabel(&hint);
}

static float touch_GetSideHeight(const Grid *grid, int side)
{
    return grid->bigRows[side] * (grid->big + grid->gap) + grid->smallRows[side] * (grid->small + grid->gap)
        + grid->gap;
}

static void touch_ComputeGrid(int index, const SDL_FRect *safeArea, float scale, Grid *grid)
{
    float height, shrink;
    int i;

    SDL_zerop(grid);
    grid->big = BIG_DP * scale;
    grid->small = SMALL_DP * scale;
    grid->gap = GAP_DP * scale;
    for (i = 0; i < ALL_KEYS; i++) {
        const Key *key = touch_GetKey(index, i);
        int side;

        if (!key)
            continue;
        side = key->column < 0;
        if (key->isSmall) {
            grid->smallRows[side] = SDL_max(grid->smallRows[side], key->row + 1);
        } else {
            grid->bigRows[side] = SDL_max(grid->bigRows[side], key->row);
            grid->bigColumns[side] = SDL_max(grid->bigColumns[side], SDL_abs(key->column));
        }
    }
    height = SDL_max(touch_GetSideHeight(grid, 0), touch_GetSideHeight(grid, 1));
    shrink = SDL_min(1.0f, safeArea->h / height);
    grid->big *= shrink;
    grid->small *= shrink;
    grid->gap *= shrink;
}

void TOUCH_GetMargins(const SDL_FRect *safeArea, float scale, float *left, float *right)
{
    float margins[2] = {0, 0};
    Grid grid;
    int side;

    *left = 0;
    *right = 0;
    if (lastLayout < 0 || (hasGamepad && !showsWithGamepad && !isMoving && !isTextDialog))
        return;
    touch_ComputeGrid(lastLayout, safeArea, scale, &grid);
    for (side = 0; side < 2; side++) {
        if (grid.smallRows[side])
            margins[side] = grid.small + 2 * grid.gap;
        if (grid.bigColumns[side])
            margins[side] =
                SDL_max(margins[side], grid.bigColumns[side] * (grid.big + grid.gap) + grid.gap);
    }
    /* Only VIS is left when the buttons are hidden. */
    if (!hasGamepad && isHidden[lastLayout]) {
        margins[0] = grid.small + 2 * grid.gap;
        margins[1] = 0;
    }
    *left = margins[0];
    *right = margins[1];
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

/* Keep the entire button inside the safe area, even after rotation or layout changes. */
static void touch_KeepInside(Button *button, const SDL_FRect *safeArea)
{
    float minX = safeArea->x + button->radius;
    float maxX = safeArea->x + safeArea->w - button->radius;
    float minY = safeArea->y + button->radius;
    float maxY = safeArea->y + safeArea->h - button->radius;

    button->x = minX <= maxX ? SDL_clamp(button->x, minX, maxX) : safeArea->x + safeArea->w / 2;
    button->y = minY <= maxY ? SDL_clamp(button->y, minY, maxY) : safeArea->y + safeArea->h / 2;
}

static void touch_AddKey(const Key *key, Place *place, const char *text, float width, float height,
    const SDL_FRect *safeArea, float scale)
{
    float size, step, top, x, y;
    int side = key->column < 0;
    Grid grid;
    Button *button;

    touch_ComputeGrid(layout, safeArea, scale, &grid);
    size = key->isSmall ? grid.small : grid.big;
    step = size + grid.gap;
    x = grid.gap + size / 2 + (SDL_abs(key->column) - 1) * step;
    x = side ? safeArea->x + safeArea->w - x : safeArea->x + x;
    if (key->isSmall) {
        /* Tall sides start higher, so the small buttons end above the large ones. */
        top = SDL_min(safeArea->h * SMALL_TOP_RATIO, safeArea->h - touch_GetSideHeight(&grid, side) + grid.gap);
        y = safeArea->y + top + key->row * step + size / 2;
    } else {
        y = safeArea->y + safeArea->h - grid.gap - size / 2 - (key->row - 1) * step;
    }
    if (place && place->isMoved) {
        x = place->x * width;
        y = place->y * height;
    }
    button = touch_AddButton(key->key, key->symbol, text, x, y, size / 2);
    button->place = place;
    touch_KeepInside(button, safeArea);
}

static int touch_SameSafeArea(const SDL_FRect *a, const SDL_FRect *b)
{
    return a->x == b->x && a->y == b->y && a->w == b->w && a->h == b->h;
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

static void touch_PlaceButtons(float width, float height, const SDL_FRect *safeArea, float scale)
{
    int isShown;
    int i;

    if (revealTime && SDL_GetTicksNS() - revealTime > REVEAL_TIME && !touch_HoldsButton()) {
        revealTime = 0;
        placedWidth = 0;
    }
    if (width == placedWidth && height == placedHeight && scale == placedScale
        && touch_SameSafeArea(safeArea, &placedSafe))
        return;
    touch_RemoveButtons();
    placedWidth = width;
    placedHeight = height;
    placedSafe = *safeArea;
    placedScale = scale;
    if (layout < 0)
        return;
    if (dialogCount) {
        if (isTextDialog)
            touch_AddKey(&keyboardKey, NULL, keyboardKey.text, width, height, safeArea, scale);
        return;
    }
    if (hasGamepad && !showsWithGamepad && !revealTime && !isMoving)
        return;
    /* First buttons are hit-tested first and drawn on top. */
    if (isMoving) {
        float radius, topY;
        Grid grid;

        touch_ComputeGrid(layout, safeArea, scale, &grid);
        radius = grid.big / 2;
        topY = safeArea->y + grid.gap + radius;
        touch_AddButton(KEY_DONE, SYMBOL_TEXT, "FERDIG", safeArea->x + safeArea->w / 2 - 1.2f * radius, topY, radius);
        touch_AddButton(KEY_RESET, SYMBOL_TEXT, "NULLSTILL", safeArea->x + safeArea->w / 2 + 1.2f * radius, topY,
            radius);
    }
    isShown = hasGamepad ? showsWithGamepad : !isHidden[layout];
    for (i = 0; i < ALL_KEYS; i++) {
        const Key *key = touch_GetKey(layout, i);

        if (key && (isShown || key->key == KEY_TOGGLE))
            touch_AddKey(key, &places[layout][i], isShown ? key->text : "VIS", width, height, safeArea, scale);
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
    } else if (key == KEY_RIGHT_MODE) {
        rightClickMode = !rightClickMode;
    } else if (key == KEY_TOGGLE) {
        placedWidth = 0;
        rightClickMode = 0;
        if (hasGamepad) {
            showsWithGamepad = !showsWithGamepad;
            return;
        }
        isHidden[layout] = !isHidden[layout];
        touch_Save();
    } else if (key == KEY_MOVE) {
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
    if (mouseFinger) {
        mouseFinger = 0;
        if (!isMoving)
            WINDOW_PressPointer(SDL_BUTTON_LEFT, 0);
    }
    rightClickMode = 0;
}

/* A finger can slide from one steering/action button to another without lifting. */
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

static void touch_Drag(Button *button, float x, float y, float width, float height, const SDL_FRect *safeArea)
{
    int i;

    if (!button->place)
        return;
    button->x = x + button->grabX;
    button->y = y + button->grabY;
    /* Keep moved buttons clear of FERDIG and NULLSTILL at the top center. */
    for (i = 0; i < buttonCount; i++) {
        float distance = buttons[i].radius + button->radius;

        if (!buttons[i].place && SDL_fabsf(button->x - buttons[i].x) < distance)
            button->y = SDL_max(button->y, buttons[i].y + distance);
    }
    touch_KeepInside(button, safeArea);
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

static void touch_MoveButton(const SDL_TouchFingerEvent *finger, float x, float y, float width, float height,
    const SDL_FRect *safeArea)
{
    Button *button =
        finger->type == SDL_EVENT_FINGER_DOWN ? touch_FindButton(x, y) : touch_FindFinger(finger->fingerID);

    if (!button)
        return;
    if (finger->type == SDL_EVENT_FINGER_DOWN)
        touch_Grab(button, finger->fingerID, x, y);
    else if (finger->type == SDL_EVENT_FINGER_MOTION)
        touch_Drag(button, x, y, width, height, safeArea);
    else
        touch_Drop(button);
}

static TouchAction touch_PressMouse(const SDL_TouchFingerEvent *finger, float x, float y, float height, float *outX,
    float *outY)
{
    float limit = height * DOUBLE_PRESS_DISTANCE;
    int isDouble;

    if (rightClickMode) {
        rightClickMode = 0;
        *outX = x;
        *outY = y;
        return TOUCH_RIGHT_PRESS;
    }
    if (mouseFinger) {
        /* Second finger taps right-click at the first finger's position so drags do not jump. */
        *outX = mouseX;
        *outY = mouseY;
        return TOUCH_RIGHT_PRESS;
    }
    mouseFinger = finger->fingerID;
    mouseX = x;
    mouseY = y;
    *outX = x;
    *outY = y;
    isDouble = lastPress && finger->timestamp - lastPress < DOUBLE_PRESS_TIME && SDL_fabsf(x - lastX) < limit
        && SDL_fabsf(y - lastY) < limit;
    lastPress = isDouble ? 0 : finger->timestamp;
    lastX = x;
    lastY = y;
    return isDouble ? TOUCH_DOUBLE_PRESS : TOUCH_PRESS;
}

TouchAction TOUCH_HandleFinger(const SDL_TouchFingerEvent *finger, float width, float height, const SDL_FRect *safeArea,
    float scale, float *outX, float *outY)
{
    float x = finger->x * width;
    float y = finger->y * height;
    Button *button;

    *outX = x;
    *outY = y;
    touch_PlaceButtons(width, height, safeArea, scale);
    if (isMoving) {
        touch_MoveButton(finger, x, y, width, height, safeArea);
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
            return touch_PressMouse(finger, x, y, height, outX, outY);
        }
        touch_Press(button, finger->fingerID);
        return TOUCH_NOTHING;
    case SDL_EVENT_FINGER_MOTION:
        if (button)
            touch_Slide(button, x, y, finger->fingerID);
        if (finger->fingerID == mouseFinger) {
            mouseX = x;
            mouseY = y;
            return TOUCH_MOVE;
        }
        return TOUCH_NOTHING;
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
    if (!ftLibrary && !FT_Init_FreeType(&ftLibrary))
        FT_New_Memory_Face(ftLibrary, FONTDATA_bold, FONTDATA_boldSize, 0, &ftFace);
    return ftFace;
}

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
                ((Uint8 *)surface->pixels)[top * surface->pitch + 4 * left + 3] =
                    SDL_max(((Uint8 *)surface->pixels)[top * surface->pitch + 4 * left + 3],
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
    if (width <= 0.0f)
        return;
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

void TOUCH_Draw(SDL_Renderer *renderer, float width, float height, const SDL_FRect *safeArea, float scale)
{
    static const SDL_FColor ring = {1, 1, 1, 0.45f};
    static const SDL_FColor idle = {0, 0, 0, 0.48f};
    static const SDL_FColor held = {0.14f, 0.41f, 0.78f, 0.8f};
    static const SDL_FColor mark = {1, 1, 1, 0.92f};
    int i;

    touch_PlaceButtons(width, height, safeArea, scale);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    if (isMoving) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 150);
        SDL_RenderFillRect(renderer, NULL);
        touch_DrawText(renderer, &hint, "Dra knappene dit du vil ha dem", safeArea->x + safeArea->w / 2,
            safeArea->y + safeArea->h / 2, safeArea->w * 0.6f, safeArea->h * HINT_SIZE);
    }
    for (i = buttonCount - 1; i >= 0; i--) {
        Button *button = &buttons[i];
        int isActive = button->finger != 0 || (button->key == KEY_RIGHT_MODE && rightClickMode);

        touch_DrawCircle(renderer, button->x, button->y, button->radius, ring);
        touch_DrawCircle(renderer, button->x, button->y, button->radius * 0.95f, isActive ? held : idle);
        if (button->symbol == SYMBOL_TEXT)
            touch_DrawText(renderer, &button->label, button->text, button->x, button->y, button->radius * 1.75f,
                button->radius * LETTER_SIZE);
        else
            touch_DrawArrow(renderer, button, mark);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}
