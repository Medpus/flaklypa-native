#include "platform/gamepad.h"

#include "platform/files.h"
#include "platform/window.h"
#include "platform/windows.h"

#define PATH_SIZE 4096
#define LINE_SIZE 256
#define FILE_SIZE (GAMEPAD_COMMANDS * LINE_SIZE)
#define FIRST_MENU_COMMAND GAMEPAD_MOUSE_LEFT

#define PRESS_LEVEL 0.5f
#define RELEASE_LEVEL 0.35f
#define DEAD_ZONE 0.18f

/* Pixels of the picture for each second */
#define MOUSE_SPEED 620.0f
#define SLOW_MOUSE_SPEED 130.0f
#define RAMP_TIME 0.6f

#define UPDATE_TIME (4 * SDL_NS_PER_MS)
#define MAX_UPDATE_TIME (50 * SDL_NS_PER_MS)

/* The game reads a WinMM joystick every frame while racing, and not at all in menus. */
#define PLAYING_TIME (250 * SDL_NS_PER_MS)

#define SOUTH SDL_GAMEPAD_BUTTON_SOUTH
#define EAST SDL_GAMEPAD_BUTTON_EAST
#define WEST SDL_GAMEPAD_BUTTON_WEST
#define NORTH SDL_GAMEPAD_BUTTON_NORTH
#define PAD_LEFT SDL_GAMEPAD_BUTTON_DPAD_LEFT
#define PAD_RIGHT SDL_GAMEPAD_BUTTON_DPAD_RIGHT
#define PAD_UP SDL_GAMEPAD_BUTTON_DPAD_UP
#define PAD_DOWN SDL_GAMEPAD_BUTTON_DPAD_DOWN
#define LOW(axis) GAMEPAD_AXIS_INPUT(SDL_GAMEPAD_AXIS_##axis, 0)
#define HIGH(axis) GAMEPAD_AXIS_INPUT(SDL_GAMEPAD_AXIS_##axis, 1)

typedef struct {
    SDL_Gamepad *gamepad;
    SDL_JoystickID id;
    int isPressed[GAMEPAD_INPUTS];
    /* What the input did when it was pressed is undone when it is released, whatever it would do by then. */
    int command[GAMEPAD_INPUTS];
    int key[GAMEPAD_INPUTS];
    /* Does nothing until it has been released */
    int isSpent[GAMEPAD_INPUTS];
    float holdTime[GAMEPAD_INPUTS];
    int isLatched[GAMEPAD_INPUTS];
    Uint64 readTime;
} Pad;

/* Scene key mappings. Multiplayer scenes map each connected gamepad to a distinct player key set. */
typedef struct {
    const char *name;
    int isAlwaysPlayed;
    int playerCount;
    int suppressDownWithAccel;
    int keys[GAMEPAD_COUNT][FIRST_MENU_COMMAND];
} Scene;

typedef struct {
    const char *name;
    int inputs[GAMEPAD_SLOTS];
} Command;

static const Command commands[GAMEPAD_COMMANDS] = {
    [GAMEPAD_LEFT] = {"left", {LOW(LEFTX), PAD_LEFT, GAMEPAD_NONE}},
    [GAMEPAD_RIGHT] = {"right", {HIGH(LEFTX), PAD_RIGHT, GAMEPAD_NONE}},
    [GAMEPAD_UP] = {"up", {LOW(LEFTY), PAD_UP, GAMEPAD_NONE}},
    [GAMEPAD_DOWN] = {"down", {HIGH(LEFTY), PAD_DOWN, GAMEPAD_NONE}},
    [GAMEPAD_ACCELERATE] = {"accelerate", {HIGH(RIGHT_TRIGGER), GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_BRAKE] = {"brake", {HIGH(LEFT_TRIGGER), EAST, GAMEPAD_NONE}},
    [GAMEPAD_ACTION] = {"action", {SOUTH, GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_HORN] = {"horn", {WEST, GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_PREVIOUS] = {"previous", {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_NEXT] = {"next", {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_MOUSE_LEFT] = {"mouse-left", {LOW(LEFTX), LOW(RIGHTX), PAD_LEFT}},
    [GAMEPAD_MOUSE_RIGHT] = {"mouse-right", {HIGH(LEFTX), HIGH(RIGHTX), PAD_RIGHT}},
    [GAMEPAD_MOUSE_UP] = {"mouse-up", {LOW(LEFTY), LOW(RIGHTY), PAD_UP}},
    [GAMEPAD_MOUSE_DOWN] = {"mouse-down", {HIGH(LEFTY), HIGH(RIGHTY), PAD_DOWN}},
    [GAMEPAD_CLICK] = {"click", {SOUTH, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_STICK}},
    [GAMEPAD_RIGHT_CLICK] = {"right-click", {WEST, GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_ESCAPE] = {"escape", {EAST, SDL_GAMEPAD_BUTTON_START, GAMEPAD_NONE}},
    [GAMEPAD_ENTER] = {"enter", {NORTH, GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_SKIP] = {"skip", {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_HELP] = {"help", {SDL_GAMEPAD_BUTTON_BACK, GAMEPAD_NONE, GAMEPAD_NONE}},
    [GAMEPAD_KEYBOARD] = {"keyboard", {SDL_GAMEPAD_BUTTON_LEFT_STICK, GAMEPAD_NONE, GAMEPAD_NONE}},
};

static const Scene scenes[] = {
    {"racing", 1, 2, 1,
        {
            /* Player 1 default keyboard controls in race.c */
            {[GAMEPAD_LEFT] = VK_LEFT,
                [GAMEPAD_RIGHT] = VK_RIGHT,
                [GAMEPAD_UP] = VK_UP,
                [GAMEPAD_DOWN] = VK_DOWN,
                [GAMEPAD_ACCELERATE] = VK_UP,
                [GAMEPAD_BRAKE] = VK_DOWN,
                [GAMEPAD_ACTION] = VK_CONTROL,
                [GAMEPAD_HORN] = VK_SHIFT,
                [GAMEPAD_PREVIOUS] = VK_PRIOR,
                [GAMEPAD_NEXT] = VK_NEXT},
            /* Player 2 default keyboard controls in race.c */
            {[GAMEPAD_LEFT] = 'F',
                [GAMEPAD_RIGHT] = 'H',
                [GAMEPAD_UP] = 'T',
                [GAMEPAD_DOWN] = 'G',
                [GAMEPAD_ACCELERATE] = 'T',
                [GAMEPAD_BRAKE] = 'G',
                [GAMEPAD_ACTION] = 'A',
                [GAMEPAD_HORN] = 'Z'},
        }},
    {"bugzzz", 0, 4, 0,
        {
            /* Fixed 4-player keys in bugzzz.c (Green, Blue, Yellow, Red) */
            {[GAMEPAD_LEFT] = VK_LEFT, [GAMEPAD_RIGHT] = VK_RIGHT, [GAMEPAD_ACTION] = VK_RETURN},
            {[GAMEPAD_LEFT] = 'A', [GAMEPAD_RIGHT] = 'S', [GAMEPAD_ACTION] = VK_CONTROL},
            {[GAMEPAD_LEFT] = 'J', [GAMEPAD_RIGHT] = 'K', [GAMEPAD_ACTION] = VK_SPACE},
            {[GAMEPAD_LEFT] = VK_MULTIPLY, [GAMEPAD_RIGHT] = VK_SUBTRACT, [GAMEPAD_ACTION] = VK_DIVIDE},
        }},
    {"mountain", 0, 1, 0,
        {{[GAMEPAD_LEFT] = VK_LEFT,
            [GAMEPAD_RIGHT] = VK_RIGHT,
            [GAMEPAD_UP] = VK_UP,
            [GAMEPAD_DOWN] = VK_DOWN,
            [GAMEPAD_ACCELERATE] = VK_RIGHT,
            [GAMEPAD_BRAKE] = VK_LEFT,
            [GAMEPAD_ACTION] = VK_SPACE}}},
    {"wheelbarrow", 0, 1, 0, {{[GAMEPAD_LEFT] = VK_LEFT, [GAMEPAD_RIGHT] = VK_RIGHT, [GAMEPAD_UP] = VK_UP}}},
    {"beemaze", 0, 1, 0,
        {{[GAMEPAD_LEFT] = VK_LEFT, [GAMEPAD_RIGHT] = VK_RIGHT, [GAMEPAD_UP] = VK_UP, [GAMEPAD_DOWN] = VK_DOWN}}},
    {"balloonhunt", 0, 1, 0,
        {{[GAMEPAD_LEFT] = VK_LEFT,
            [GAMEPAD_RIGHT] = VK_RIGHT,
            [GAMEPAD_UP] = VK_UP,
            [GAMEPAD_DOWN] = VK_DOWN,
            [GAMEPAD_ACCELERATE] = 'A',
            [GAMEPAD_BRAKE] = 'Z',
            [GAMEPAD_PREVIOUS] = VK_NEXT,
            [GAMEPAD_NEXT] = VK_PRIOR}}},
    /* The mouse does the rest here. */
    {"jigsaw", 1, 1, 0, {{[GAMEPAD_PREVIOUS] = VK_LEFT, [GAMEPAD_NEXT] = VK_RIGHT}}},
    {"fence", 1, 1, 0, {{[GAMEPAD_PREVIOUS] = VK_LEFT, [GAMEPAD_NEXT] = VK_RIGHT}}},
};

static Pad pads[GAMEPAD_COUNT];
static int inputs[GAMEPAD_COMMANDS][GAMEPAD_SLOTS];
static char filePath[PATH_SIZE];
static const Scene *scene;
static int isInProgress;
static int dialogCount;
static int isGamepadActive;
static Uint64 lastUpdate;

static int gamepad_IsRecent(Uint64 time)
{
    return time && SDL_GetTicksNS() - time < PLAYING_TIME;
}

static int gamepad_IsMenuCommand(int command)
{
    return command >= FIRST_MENU_COMMAND;
}

/* The names that SDL uses for its own mappings. Directions of a stick have a sign in front. */
static void gamepad_GetToken(int input, char *token, size_t size)
{
    int axis = (input - SDL_GAMEPAD_BUTTON_COUNT) / 2;

    if (input < 0)
        token[0] = '\0';
    else if (input < SDL_GAMEPAD_BUTTON_COUNT)
        SDL_strlcpy(token, SDL_GetGamepadStringForButton(input), size);
    else
        SDL_snprintf(token, size, "%c%s", input % 2 == GAMEPAD_AXIS_INPUT(0, 1) % 2 ? '+' : '-',
            SDL_GetGamepadStringForAxis(axis));
}

static int gamepad_FindToken(const char *token)
{
    char name[LINE_SIZE];
    int i;

    for (i = 0; i < GAMEPAD_INPUTS; i++) {
        gamepad_GetToken(i, name, sizeof(name));
        if (!SDL_strcmp(name, token))
            return i;
    }
    return GAMEPAD_NONE;
}

static void gamepad_ReadLine(char *line, int isListed[GAMEPAD_COMMANDS])
{
    char *rest = NULL;
    char *name = SDL_strtok_r(line, " =\t\r", &rest);
    char *token;
    int i;
    int slot = 0;

    for (i = 0; name && i < GAMEPAD_COMMANDS; i++) {
        if (SDL_strcmp(name, commands[i].name))
            continue;
        isListed[i] = 1;
        for (slot = 0; slot < GAMEPAD_SLOTS; slot++)
            inputs[i][slot] = GAMEPAD_NONE;
        slot = 0;
        while (slot < GAMEPAD_SLOTS && (token = SDL_strtok_r(NULL, " =,\t\r", &rest)) != NULL) {
            int input = gamepad_FindToken(token);

            if (input != GAMEPAD_NONE)
                inputs[i][slot++] = input;
        }
        return;
    }
}

/* A command that is newer than the file keeps its standard inputs, but not those the player uses for something else. */
static void gamepad_YieldInputs(int command, const int isListed[GAMEPAD_COMMANDS])
{
    int i, j, slot;

    for (i = 0; i < GAMEPAD_COMMANDS; i++) {
        if (!isListed[i] || gamepad_IsMenuCommand(i) != gamepad_IsMenuCommand(command))
            continue;
        for (j = 0; j < GAMEPAD_SLOTS; j++) {
            for (slot = 0; slot < GAMEPAD_SLOTS; slot++) {
                if (inputs[command][slot] == inputs[i][j])
                    inputs[command][slot] = GAMEPAD_NONE;
            }
        }
    }
}

static void gamepad_Load(void)
{
    int isListed[GAMEPAD_COMMANDS] = {0};
    int i;
    char *text = SDL_LoadFile(filePath, NULL);
    char *rest = NULL;
    char *line;

    if (!text)
        return;
    for (line = SDL_strtok_r(text, "\n", &rest); line; line = SDL_strtok_r(NULL, "\n", &rest))
        gamepad_ReadLine(line, isListed);
    SDL_free(text);
    for (i = 0; i < GAMEPAD_COMMANDS; i++) {
        if (!isListed[i])
            gamepad_YieldInputs(i, isListed);
    }
}

int GAMEPAD_Save(void)
{
    static char text[FILE_SIZE];
    char token[LINE_SIZE];
    int i, slot;

    if (!*filePath)
        return 0;
    text[0] = '\0';
    for (i = 0; i < GAMEPAD_COMMANDS; i++) {
        SDL_strlcat(text, commands[i].name, sizeof(text));
        SDL_strlcat(text, " =", sizeof(text));
        for (slot = 0; slot < GAMEPAD_SLOTS; slot++) {
            if (inputs[i][slot] == GAMEPAD_NONE)
                continue;
            gamepad_GetToken(inputs[i][slot], token, sizeof(token));
            SDL_strlcat(text, " ", sizeof(text));
            SDL_strlcat(text, token, sizeof(text));
        }
        SDL_strlcat(text, "\n", sizeof(text));
    }
    return FILES_SaveSettings(filePath, text);
}

void GAMEPAD_Reset(void)
{
    int i;

    for (i = 0; i < GAMEPAD_COMMANDS; i++)
        SDL_memcpy(inputs[i], commands[i].inputs, sizeof(inputs[i]));
}

void GAMEPAD_Open(const char *path)
{
    SDL_strlcpy(filePath, path, sizeof(filePath));
    GAMEPAD_Reset();
    gamepad_Load();
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not initialize gamepad subsystem: %s", SDL_GetError());
}

void GAMEPAD_Close(void)
{
    int i;

    GAMEPAD_ReleaseAll();
    for (i = 0; i < GAMEPAD_COUNT; i++) {
        SDL_CloseGamepad(pads[i].gamepad);
        SDL_zero(pads[i]);
    }
    if (isGamepadActive) {
        isGamepadActive = 0;
        WINDOW_SetGamepadConnected(0);
    }
}

static Pad *gamepad_Find(SDL_JoystickID id)
{
    int i;

    for (i = 0; i < GAMEPAD_COUNT; i++) {
        if (pads[i].gamepad && pads[i].id == id)
            return &pads[i];
    }
    return NULL;
}

static float gamepad_GetValue(const Pad *pad, int input);

/* What is held already, or never rests at zero, is not a choice of the player. */
static void gamepad_Spend(Pad *pad)
{
    int i;

    for (i = 0; i < GAMEPAD_INPUTS; i++)
        pad->isSpent[i] = pad->gamepad && gamepad_GetValue(pad, i) > RELEASE_LEVEL;
}

static void gamepad_Connect(SDL_JoystickID id)
{
    int i = 0;

    if (gamepad_Find(id))
        return;
    while (i < GAMEPAD_COUNT && pads[i].gamepad)
        i++;
    if (i == GAMEPAD_COUNT)
        return;
    SDL_zero(pads[i]);
    pads[i].gamepad = SDL_OpenGamepad(id);
    if (!pads[i].gamepad)
        return;
    pads[i].id = id;
    gamepad_Spend(&pads[i]);
}

/* SDL does not know every gamepad. Most of them have their first buttons in the same order. */
static void gamepad_ConnectUnknown(SDL_JoystickID id)
{
    SDL_JoystickType type = SDL_GetJoystickTypeForID(id);
    SDL_Joystick *joystick;
    int isSuitable;

    if (SDL_IsGamepad(id) || (type != SDL_JOYSTICK_TYPE_GAMEPAD && type != SDL_JOYSTICK_TYPE_UNKNOWN))
        return;
    joystick = SDL_OpenJoystick(id);
    if (!joystick)
        return;
    isSuitable = SDL_GetNumJoystickAxes(joystick) >= 2 && SDL_GetNumJoystickButtons(joystick) >= 4;
    if (isSuitable
        && SDL_SetGamepadMapping(id,
            "none,*,a:b0,b:b1,x:b2,y:b3,leftshoulder:b4,rightshoulder:b5,back:b6,start:b7,leftx:a0,lefty:a1,"
            "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,"))
        gamepad_Connect(id);
    SDL_CloseJoystick(joystick);
}

static void gamepad_ReleaseInput(Pad *pad, int input);

static void gamepad_Disconnect(SDL_JoystickID id)
{
    Pad *pad = gamepad_Find(id);
    int i;

    if (!pad)
        return;
    for (i = 0; i < GAMEPAD_INPUTS; i++)
        gamepad_ReleaseInput(pad, i);
    SDL_CloseGamepad(pad->gamepad);
    SDL_zero(*pad);
}

static int gamepad_CountConnected(void)
{
    int i;
    int count = 0;

    for (i = 0; i < GAMEPAD_COUNT; i++) {
        if (pads[i].gamepad)
            count++;
    }
    return count;
}

void GAMEPAD_HandleEvent(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_JOYSTICK_ADDED:
        gamepad_ConnectUnknown(event->jdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        gamepad_Connect(event->gdevice.which);
        break;
    case SDL_EVENT_JOYSTICK_REMOVED:
        gamepad_Disconnect(event->jdevice.which);
        if (isGamepadActive && !gamepad_CountConnected()) {
            isGamepadActive = 0;
            WINDOW_SetGamepadConnected(0);
        }
        break;
    default:
        return;
    }
}

SDL_Gamepad *GAMEPAD_Get(int index)
{
    return index >= 0 && index < GAMEPAD_COUNT ? pads[index].gamepad : NULL;
}

const char *GAMEPAD_GetName(int index)
{
    SDL_Gamepad *gamepad = GAMEPAD_Get(index);
    const char *name = gamepad ? SDL_GetGamepadName(gamepad) : NULL;

    /* The fallback mapping uses a star for a name. */
    if (name && !SDL_strcmp(name, "*"))
        name = SDL_GetJoystickName(SDL_GetGamepadJoystick(gamepad));
    return gamepad ? (name ? name : "") : NULL;
}

SDL_GamepadButtonLabel GAMEPAD_GetFaceLabel(int input)
{
    SDL_GamepadButtonLabel label = SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
    int i;

    for (i = 0; i < GAMEPAD_COUNT && label == SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN; i++) {
        if (pads[i].gamepad)
            label = SDL_GetGamepadButtonLabel(pads[i].gamepad, input);
    }
    return label;
}

int GAMEPAD_GetPressed(const SDL_Event *event)
{
    Pad *pad;
    float value;
    int i;
    int result = GAMEPAD_NONE;

    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && gamepad_Find(event->gbutton.which))
        return event->gbutton.button;
    if (event->type != SDL_EVENT_GAMEPAD_AXIS_MOTION)
        return GAMEPAD_NONE;
    pad = gamepad_Find(event->gaxis.which);
    if (!pad)
        return GAMEPAD_NONE;
    value = event->gaxis.value / (float)SDL_JOYSTICK_AXIS_MAX;
    for (i = 0; i < 2; i++) {
        int input = GAMEPAD_AXIS_INPUT(event->gaxis.axis, i);
        float level = i ? value : -value;

        if (level > PRESS_LEVEL && !pad->isLatched[input]) {
            pad->isLatched[input] = 1;
            result = input;
        } else if (level < RELEASE_LEVEL) {
            pad->isLatched[input] = 0;
        }
    }
    return result;
}

SDL_Keycode GAMEPAD_GetMenuKey(int input)
{
    switch (input) {
    case PAD_LEFT:
    case LOW(LEFTX):
        return SDLK_LEFT;
    case PAD_RIGHT:
    case HIGH(LEFTX):
        return SDLK_RIGHT;
    case PAD_UP:
    case LOW(LEFTY):
        return SDLK_UP;
    case PAD_DOWN:
    case HIGH(LEFTY):
        return SDLK_DOWN;
    case SOUTH:
    case SDL_GAMEPAD_BUTTON_START:
        return SDLK_RETURN;
    case EAST:
        return SDLK_ESCAPE;
    case WEST:
        return SDLK_DELETE;
    case SDL_GAMEPAD_BUTTON_BACK:
        return SDLK_F1;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return SDLK_PAGEUP;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return SDLK_PAGEDOWN;
    default:
        return SDLK_UNKNOWN;
    }
}

int GAMEPAD_GetInput(GamepadCommand command, int slot)
{
    return inputs[command][slot];
}

void GAMEPAD_SetInput(GamepadCommand command, int slot, int input, GamepadCommand *previous)
{
    int i, j;

    *previous = GAMEPAD_COMMANDS;
    for (i = 0; input != GAMEPAD_NONE && i < GAMEPAD_COMMANDS; i++) {
        if (gamepad_IsMenuCommand(i) != gamepad_IsMenuCommand(command))
            continue;
        for (j = 0; j < GAMEPAD_SLOTS; j++) {
            if (inputs[i][j] != input)
                continue;
            inputs[i][j] = GAMEPAD_NONE;
            if (i != (int)command)
                *previous = i;
        }
    }
    inputs[command][slot] = input;
}

void GAMEPAD_SetScene(const char *name)
{
    int i;

    GAMEPAD_ReleaseAll();
    scene = NULL;
    isInProgress = 0;
    dialogCount = 0;
    for (i = 0; name && i < (int)SDL_arraysize(scenes); i++) {
        if (!SDL_strcmp(scenes[i].name, name))
            scene = &scenes[i];
    }
}

void GAMEPAD_SetInProgress(int isStarted)
{
    if (isInProgress != (isStarted != 0)) {
        GAMEPAD_ReleaseAll();
        isInProgress = isStarted != 0;
    }
}

void GAMEPAD_SetDialog(int isOpen)
{
    if (isOpen)
        GAMEPAD_ReleaseAll();
    dialogCount = SDL_max(0, dialogCount + (isOpen ? 1 : -1));
}

static int gamepad_GetPlayer(const Pad *pad)
{
    int i;
    int player = 0;

    if (!scene || scene->playerCount <= 1 || gamepad_CountConnected() <= 1)
        return 0;
    for (i = 0; i < GAMEPAD_COUNT; i++) {
        if (&pads[i] == pad)
            return player;
        if (pads[i].gamepad)
            player++;
    }
    return 0;
}

static int gamepad_GetSceneKey(const Pad *pad, int command)
{
    int player;

    if (!scene || command < 0 || gamepad_IsMenuCommand(command))
        return 0;
    player = gamepad_GetPlayer(pad);
    return player < scene->playerCount ? scene->keys[player][command] : 0;
}

static int gamepad_IsPlaying(const Pad *pad, int command)
{
    if (dialogCount > 0 || !scene)
        return 0;
    return gamepad_GetSceneKey(pad, command) != 0 && (scene->isAlwaysPlayed || isInProgress);
}

static int gamepad_FindCommand(int input, int first, int last)
{
    int i, slot;

    for (i = first; i < last; i++) {
        for (slot = 0; slot < GAMEPAD_SLOTS; slot++) {
            if (inputs[i][slot] == input)
                return i;
        }
    }
    return GAMEPAD_NONE;
}

/* What an input does right now for this pad */
static int gamepad_GetCommand(const Pad *pad, int input)
{
    int command = gamepad_FindCommand(input, 0, FIRST_MENU_COMMAND);

    if (command != GAMEPAD_NONE) {
        if (gamepad_IsPlaying(pad, command))
            return command;
        /* Steering to the side is seldom straight, and the mouse should not move along. */
        if (command <= GAMEPAD_DOWN
            && (gamepad_IsPlaying(pad, GAMEPAD_LEFT) || gamepad_IsPlaying(pad, GAMEPAD_RIGHT)
                || gamepad_IsPlaying(pad, GAMEPAD_UP) || gamepad_IsPlaying(pad, GAMEPAD_DOWN)))
            return GAMEPAD_NONE;
    }
    return gamepad_FindCommand(input, FIRST_MENU_COMMAND, GAMEPAD_COMMANDS);
}

static int gamepad_IsCommandHeld(const Pad *pad, int command)
{
    int i;

    for (i = 0; i < GAMEPAD_INPUTS; i++) {
        if (pad->isPressed[i] && pad->command[i] == command)
            return 1;
    }
    return 0;
}

static int gamepad_GetKey(const Pad *pad, int command)
{
    switch (command) {
    case GAMEPAD_ESCAPE:
        return VK_ESCAPE;
    case GAMEPAD_ENTER:
        return VK_RETURN;
    case GAMEPAD_SKIP:
        return VK_SPACE;
    case GAMEPAD_HELP:
        return VK_F1;
    default:
        /* In racing, a steering stick tilted slightly down should not brake while holding the gas trigger. */
        if (command == GAMEPAD_DOWN && scene && scene->suppressDownWithAccel
            && gamepad_IsCommandHeld(pad, GAMEPAD_ACCELERATE))
            return 0;
        return gamepad_GetSceneKey(pad, command);
    }
}

static int gamepad_IsKeyHeld(int key)
{
    int i, input;

    for (i = 0; i < GAMEPAD_COUNT; i++) {
        for (input = 0; input < GAMEPAD_INPUTS; input++) {
            if (pads[i].key[input] == key)
                return 1;
        }
    }
    return 0;
}

static void gamepad_ClearDownKey(Pad *pad)
{
    int i;

    for (i = 0; i < GAMEPAD_INPUTS; i++) {
        if (pad->isPressed[i] && pad->command[i] == GAMEPAD_DOWN && pad->key[i]) {
            int key = pad->key[i];

            pad->key[i] = 0;
            if (!gamepad_IsKeyHeld(key))
                WINDOW_PressKey(key, 0);
        }
    }
}

static void gamepad_MarkActive(void)
{
    if (!isGamepadActive) {
        isGamepadActive = 1;
        WINDOW_SetGamepadConnected(1);
    }
}

static void gamepad_PressInput(Pad *pad, int input)
{
    int command = gamepad_GetCommand(pad, input);
    int key;

    gamepad_MarkActive();
    if (command == GAMEPAD_ACCELERATE && scene && scene->suppressDownWithAccel)
        gamepad_ClearDownKey(pad);
    key = gamepad_GetKey(pad, command);
    pad->command[input] = command;
    if (key && !gamepad_IsKeyHeld(key))
        WINDOW_PressKey(key, 1);
    pad->key[input] = key;
    if (command == GAMEPAD_CLICK)
        WINDOW_PressPointer(SDL_BUTTON_LEFT, 1);
    else if (command == GAMEPAD_RIGHT_CLICK)
        WINDOW_PressPointer(SDL_BUTTON_RIGHT, 1);
    else if (command == GAMEPAD_KEYBOARD)
        WINDOW_ToggleKeyboard();
}

static void gamepad_ReleaseInput(Pad *pad, int input)
{
    int key = pad->key[input];

    if (!pad->isPressed[input])
        return;
    pad->isPressed[input] = 0;
    pad->holdTime[input] = 0;
    pad->key[input] = 0;
    if (key && !gamepad_IsKeyHeld(key))
        WINDOW_PressKey(key, 0);
    if (pad->command[input] == GAMEPAD_CLICK)
        WINDOW_PressPointer(SDL_BUTTON_LEFT, 0);
    pad->command[input] = GAMEPAD_NONE;
}

void GAMEPAD_ReleaseAll(void)
{
    int i, input;

    for (i = 0; i < GAMEPAD_COUNT; i++) {
        for (input = 0; input < GAMEPAD_INPUTS; input++)
            gamepad_ReleaseInput(&pads[i], input);
        gamepad_Spend(&pads[i]);
    }
}

static float gamepad_GetValue(const Pad *pad, int input)
{
    int axis = (input - SDL_GAMEPAD_BUTTON_COUNT) / 2;
    float value;

    if (input < SDL_GAMEPAD_BUTTON_COUNT)
        return SDL_GetGamepadButton(pad->gamepad, input) ? 1.0f : 0.0f;
    value = SDL_GetGamepadAxis(pad->gamepad, axis) / (float)SDL_JOYSTICK_AXIS_MAX;
    return SDL_clamp(input == GAMEPAD_AXIS_INPUT(axis, 1) ? value : -value, 0.0f, 1.0f);
}

/* The inputs that the game sees when it reads a WinMM joystick */
static int gamepad_IsJoystickInput(int input)
{
    return input <= NORTH || (input >= PAD_UP && input <= PAD_RIGHT) || (input >= LOW(LEFTX) && input <= HIGH(LEFTY));
}

/* A stick decides the speed. A button starts slowly, so that it can hit small targets. */
static float gamepad_GetSpeed(Pad *pad, int input, float value, float time)
{
    if (input >= SDL_GAMEPAD_BUTTON_COUNT) {
        value = SDL_max(0.0f, (value - DEAD_ZONE) / (1.0f - DEAD_ZONE));
        return value * value * MOUSE_SPEED;
    }
    if (value == 0.0f)
        return 0;
    pad->holdTime[input] += time;
    return SLOW_MOUSE_SPEED + (MOUSE_SPEED - SLOW_MOUSE_SPEED) * SDL_min(1.0f, pad->holdTime[input] / RAMP_TIME);
}

static void gamepad_UpdateInput(Pad *pad, int input, float time, float *x, float *y)
{
    float value = gamepad_GetValue(pad, input);
    int isPressed = value > (pad->isPressed[input] ? RELEASE_LEVEL : PRESS_LEVEL);
    float speed;

    if (gamepad_IsRecent(pad->readTime) && gamepad_IsJoystickInput(input)) {
        gamepad_ReleaseInput(pad, input);
        pad->isSpent[input] = 1;
        return;
    }
    if (pad->isSpent[input]) {
        if (value > RELEASE_LEVEL)
            return;
        pad->isSpent[input] = 0;
    }
    if (isPressed && !pad->isPressed[input]) {
        gamepad_PressInput(pad, input);
        pad->isPressed[input] = 1;
    } else if (!isPressed) {
        gamepad_ReleaseInput(pad, input);
    }
    if (value == 0.0f)
        return;
    switch (gamepad_GetCommand(pad, input)) {
    case GAMEPAD_MOUSE_LEFT:
        speed = gamepad_GetSpeed(pad, input, value, time);
        *x = SDL_min(*x, -speed);
        break;
    case GAMEPAD_MOUSE_RIGHT:
        speed = gamepad_GetSpeed(pad, input, value, time);
        *x = SDL_max(*x, speed);
        break;
    case GAMEPAD_MOUSE_UP:
        speed = gamepad_GetSpeed(pad, input, value, time);
        *y = SDL_min(*y, -speed);
        break;
    case GAMEPAD_MOUSE_DOWN:
        speed = gamepad_GetSpeed(pad, input, value, time);
        *y = SDL_max(*y, speed);
        break;
    }
}

void GAMEPAD_Update(void)
{
    Uint64 now = SDL_GetTicksNS();
    Uint64 elapsed = now - lastUpdate;
    float time;
    float x = 0;
    float y = 0;
    int i, input;

    if (elapsed < UPDATE_TIME)
        return;
    lastUpdate = now;
    time = SDL_min(elapsed, MAX_UPDATE_TIME) / (float)SDL_NS_PER_SECOND;
    for (i = 0; i < GAMEPAD_COUNT; i++) {
        for (input = 0; pads[i].gamepad && input < GAMEPAD_INPUTS; input++)
            gamepad_UpdateInput(&pads[i], input, time, &x, &y);
    }
    if (x != 0.0f || y != 0.0f) {
        gamepad_MarkActive();
        WINDOW_MovePointer(x * time, y * time);
    }
}

int GAMEPAD_IsKeyDown(int key)
{
    return gamepad_IsKeyHeld(key);
}

void GAMEPAD_SetRead(int index)
{
    if (index >= 0 && index < GAMEPAD_COUNT)
        pads[index].readTime = SDL_GetTicksNS();
}
