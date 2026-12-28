#include "launcher/controls.h"

#include "launcher/canvas.h"
#include "platform/gamepad.h"

#define MARGIN 32
#define INNER_WIDTH (CANVAS_WIDTH - 2 * MARGIN)
#define FOOTER 253
#define BUTTON_TOP 275
#define BUTTON_HEIGHT 36
#define TAB_TOP 74
#define TAB_WIDTH 119
#define TAB_HEIGHT 26
#define TAB_GAP 4
#define ROW_TOP 107
#define ROW_HEIGHT 24
#define CELL_LEFT 193
#define CELL_WIDTH 107
#define CELL_HEIGHT 21
#define CELL_GAP 3
#define MAX_ROWS 6
#define MESSAGE_SIZE 160

/* The rows of the focus above and below the commands */
#define TAB_ROW (-1)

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
    GamepadCommand command;
    const char *name;
} Row;

typedef struct {
    const char *name;
    const char *hint;
    int rowCount;
    Row rows[MAX_ROWS];
} Tab;

/* A place on the screen: a tab, a choice or a button below them */
typedef struct {
    int row;
    int column;
} Place;

typedef struct {
    SDL_Renderer *renderer;
    int tab;
    Place focused;
    Place pressed;
    int showsFocus;
    int isWaiting;
    int isDone;
    int hasQuit;
    char message[MESSAGE_SIZE];
} Screen;

static const Tab tabs[] = {
    {"Styring", "Gjelder mens du spiller.", 6,
        {{GAMEPAD_LEFT, "Venstre"}, {GAMEPAD_RIGHT, "Høyre"}, {GAMEPAD_UP, "Opp"}, {GAMEPAD_DOWN, "Ned"},
            {GAMEPAD_ACCELERATE, "Gass"}, {GAMEPAD_BRAKE, "Brems og rygg"}}},
    {"Handlinger", "Gjelder mens du spiller.", 4,
        {{GAMEPAD_ACTION, "Triks, hopp og skyt"}, {GAMEPAD_HORN, "Tut"}, {GAMEPAD_PREVIOUS, "Forrige, zoom ut"},
            {GAMEPAD_NEXT, "Neste, zoom inn"}}},
    {"Musepeker", "Gjelder i menyer og rom.", 6,
        {{GAMEPAD_MOUSE_LEFT, "Peker venstre"}, {GAMEPAD_MOUSE_RIGHT, "Peker høyre"}, {GAMEPAD_MOUSE_UP, "Peker opp"},
            {GAMEPAD_MOUSE_DOWN, "Peker ned"}, {GAMEPAD_CLICK, "Klikk"}, {GAMEPAD_RIGHT_CLICK, "Høyreklikk"}}},
#ifdef SDL_PLATFORM_ANDROID
    {"Taster", "Gjelder når spillet ikke bruker knappen.", 5,
#else
    {"Taster", "Gjelder når spillet ikke bruker knappen.", 4,
#endif
        {{GAMEPAD_ESCAPE, "Tilbake (ESC)"}, {GAMEPAD_ENTER, "OK (ENTER)"}, {GAMEPAD_SKIP, "Hopp over (Space)"},
            {GAMEPAD_HELP, "Hjelp (F1)"}, {GAMEPAD_KEYBOARD, "Vis tastatur"}}},
};

static const SDL_Color white = {255, 255, 255, 255};
static const SDL_Color ink = {23, 26, 29, 255};
static const SDL_Color muted = {80, 88, 93, 255};
static const SDL_Color divider = {223, 226, 230, 255};
static const SDL_Color footer = {245, 246, 247, 255};
static const SDL_Color border = {183, 189, 195, 255};
static const SDL_Color blue = {36, 104, 200, 255};
static const SDL_Color lightBlue = {229, 240, 255, 255};

static const char *controls_GetFaceName(int input)
{
    switch (GAMEPAD_GetFaceLabel(input)) {
    case SDL_GAMEPAD_BUTTON_LABEL_A:
        return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B:
        return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X:
        return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y:
        return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS:
        return "Kryss";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE:
        return "Sirkel";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE:
        return "Firkant";
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE:
        return "Trekant";
    default:
        return input == SOUTH ? "A" : input == EAST ? "B" : input == WEST ? "X" : "Y";
    }
}

static const char *controls_GetInputName(int input)
{
    static char name[64];

    switch (input) {
    case GAMEPAD_NONE:
        return "";
    case SOUTH:
    case EAST:
    case WEST:
    case NORTH:
        return controls_GetFaceName(input);
    case PAD_LEFT:
        return "D-pad venstre";
    case PAD_RIGHT:
        return "D-pad høyre";
    case PAD_UP:
        return "D-pad opp";
    case PAD_DOWN:
        return "D-pad ned";
    case LOW(LEFTX):
        return "V. spak venstre";
    case HIGH(LEFTX):
        return "V. spak høyre";
    case LOW(LEFTY):
        return "V. spak opp";
    case HIGH(LEFTY):
        return "V. spak ned";
    case LOW(RIGHTX):
        return "H. spak venstre";
    case HIGH(RIGHTX):
        return "H. spak høyre";
    case LOW(RIGHTY):
        return "H. spak opp";
    case HIGH(RIGHTY):
        return "H. spak ned";
    case HIGH(LEFT_TRIGGER):
        return "L2";
    case HIGH(RIGHT_TRIGGER):
        return "R2";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return "L1";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return "R1";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK:
        return "L3";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
        return "R3";
    case SDL_GAMEPAD_BUTTON_BACK:
        return "Select";
    case SDL_GAMEPAD_BUTTON_START:
        return "Start";
    case SDL_GAMEPAD_BUTTON_GUIDE:
        return "Home";
    default:
        SDL_snprintf(name, sizeof(name), "Knapp %d", input + 1);
        return name;
    }
}

static int controls_IsAt(Place place, int row, int column)
{
    return place.row == row && place.column == column;
}

static int controls_GetColumns(const Screen *screen, int row)
{
    if (row == TAB_ROW)
        return (int)SDL_arraysize(tabs);
    return row == tabs[screen->tab].rowCount ? 2 : GAMEPAD_SLOTS;
}

static SDL_FRect controls_GetRect(const Screen *screen, int row, int column)
{
    SDL_FRect rect;

    if (row == TAB_ROW) {
        rect.x = (float)(MARGIN + column * (TAB_WIDTH + TAB_GAP));
        rect.y = TAB_TOP;
        rect.w = TAB_WIDTH;
        rect.h = TAB_HEIGHT;
    } else if (row == tabs[screen->tab].rowCount) {
        rect.x = column ? 389 : 240;
        rect.y = BUTTON_TOP;
        rect.w = column ? 131 : 139;
        rect.h = BUTTON_HEIGHT;
    } else {
        rect.x = (float)(CELL_LEFT + column * (CELL_WIDTH + CELL_GAP));
        rect.y = (float)(ROW_TOP + row * ROW_HEIGHT);
        rect.w = CELL_WIDTH;
        rect.h = CELL_HEIGHT;
    }
    return rect;
}

static const char *controls_GetText(const Screen *screen, int row, int column)
{
    if (row == TAB_ROW)
        return tabs[column].name;
    if (row == tabs[screen->tab].rowCount) {
        if (screen->isWaiting)
            return column ? "Avbryt" : "Fjern valget";
        return column ? "Ferdig" : "Nullstill alle";
    }
    if (screen->isWaiting && controls_IsAt(screen->focused, row, column))
        return "Trykk nå …";
    return controls_GetInputName(GAMEPAD_GetInput(tabs[screen->tab].rows[row].command, column));
}

static void controls_DrawPlace(const Screen *screen, int row, int column)
{
    SDL_FRect r = controls_GetRect(screen, row, column);
    const char *text = controls_GetText(screen, row, column);
    int isFocused = screen->showsFocus && controls_IsAt(screen->focused, row, column);
    int isFilled = row == TAB_ROW ? column == screen->tab : row == tabs[screen->tab].rowCount && column;
    int isWaiting = screen->isWaiting && controls_IsAt(screen->focused, row, column);
    CanvasFont font = isFilled ? CANVAS_BOLD : CANVAS_REGULAR;
    float size = row >= 0 && row < tabs[screen->tab].rowCount ? 12 : 14;

    if (isFocused) {
        CANVAS_Box(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 7, blue);
        CANVAS_Box(r.x - 0.5f, r.y - 0.5f, r.w + 1, r.h + 1, 6, white);
    }
    CANVAS_Box(r.x, r.y, r.w, r.h, 5, isFilled || isWaiting ? blue : border);
    CANVAS_Box(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 4, isFilled ? blue : isWaiting ? lightBlue : white);
    CANVAS_Write(text, r.x + (r.w - CANVAS_GetTextWidth(text, font, size)) / 2,
        r.y + (r.h - size * CANVAS_LINE_HEIGHT) / 2, font, size, isFilled ? white : ink);
}

static void controls_DescribeGamepads(char *text, size_t size)
{
    int i;
    int count = 0;

    SDL_strlcpy(text, "Ingen håndkontroll er koblet til. Du kan koble til når som helst.", size);
    for (i = 0; i < GAMEPAD_COUNT; i++) {
        const char *name = GAMEPAD_GetName(i);

        if (!name)
            continue;
        if (count++)
            SDL_strlcat(text, ", ", size);
        else
            SDL_strlcpy(text, "Koblet til: ", size);
        SDL_strlcat(text, *name ? name : "Ukjent håndkontroll", size);
    }
    /* Leaves out the end of long names, at a whole letter. */
    while (CANVAS_GetTextWidth(text, CANVAS_REGULAR, 14) > INNER_WIDTH) {
        size_t length = SDL_strlen(text) - 1;

        while (length && (text[length] & 0xc0) == 0x80)
            length--;
        text[length] = '\0';
    }
}

static void controls_Draw(const Screen *screen)
{
    const Tab *tab = &tabs[screen->tab];
    char text[512];
    int row, column;

    if (!CANVAS_Begin(screen->renderer, white))
        return;
    CANVAS_Fill(-CANVAS_WIDTH, FOOTER, 3 * CANVAS_WIDTH, CANVAS_HEIGHT, footer);
    CANVAS_Fill(-CANVAS_WIDTH, FOOTER, 3 * CANVAS_WIDTH, 1, divider);
    CANVAS_Write("Håndkontroll", MARGIN, 14, CANVAS_BOLD, 20, ink);
    controls_DescribeGamepads(text, sizeof(text));
    CANVAS_Write(text, MARGIN, 44, CANVAS_REGULAR, 14, muted);
    for (row = 0; row < tab->rowCount; row++)
        CANVAS_Write(tab->rows[row].name, MARGIN, ROW_TOP + row * ROW_HEIGHT + 0.7f, CANVAS_REGULAR, 14, ink);
    for (row = TAB_ROW; row <= tab->rowCount; row++) {
        for (column = 0; column < controls_GetColumns(screen, row); column++)
            controls_DrawPlace(screen, row, column);
    }
    CANVAS_WriteLines(screen->isWaiting ? "Trykk på knappen du vil bruke."
            : *screen->message          ? screen->message
                                        : tab->hint,
        MARGIN, 270, 198, CANVAS_REGULAR, 12, muted);
    CANVAS_End(screen->renderer);
}

static void controls_Save(Screen *screen)
{
    if (!GAMEPAD_Save())
        SDL_strlcpy(screen->message, "Valgene kunne ikke lagres.", sizeof(screen->message));
}

static const char *controls_GetName(GamepadCommand command)
{
    int i, row;

    for (i = 0; i < (int)SDL_arraysize(tabs); i++) {
        for (row = 0; row < tabs[i].rowCount; row++) {
            if (tabs[i].rows[row].command == command)
                return tabs[i].rows[row].name;
        }
    }
    return "Vis tastatur";
}

static void controls_Choose(Screen *screen, int input)
{
    GamepadCommand previous;

    screen->isWaiting = 0;
    screen->message[0] = '\0';
    GAMEPAD_SetInput(tabs[screen->tab].rows[screen->focused.row].command, screen->focused.column, input, &previous);
    if (previous != GAMEPAD_COMMANDS)
        SDL_snprintf(screen->message, sizeof(screen->message), "%s er flyttet fra «%s».", controls_GetInputName(input),
            controls_GetName(previous));
    controls_Save(screen);
}

static void controls_SetTab(Screen *screen, int tab)
{
    screen->tab = (tab + (int)SDL_arraysize(tabs)) % (int)SDL_arraysize(tabs);
    screen->focused.row = TAB_ROW;
    screen->focused.column = screen->tab;
    screen->message[0] = '\0';
}

static void controls_Activate(Screen *screen, Place place)
{
    if (place.row == tabs[screen->tab].rowCount) {
        if (screen->isWaiting) {
            if (place.column)
                screen->isWaiting = 0;
            else
                controls_Choose(screen, GAMEPAD_NONE);
        } else if (place.column) {
            screen->isDone = 1;
        } else {
            GAMEPAD_Reset();
            SDL_strlcpy(screen->message, "Alle knappene er satt tilbake.", sizeof(screen->message));
            controls_Save(screen);
        }
        return;
    }
    if (screen->isWaiting) {
        screen->isWaiting = 0;
        return;
    }
    if (place.row == TAB_ROW) {
        controls_SetTab(screen, place.column);
        return;
    }
    screen->focused = place;
    screen->isWaiting = 1;
}

static void controls_MoveFocus(Screen *screen, int x, int y)
{
    int rows = tabs[screen->tab].rowCount + 2;
    int columns;

    if (!screen->showsFocus)
        return;
    if (x) {
        columns = controls_GetColumns(screen, screen->focused.row);
        screen->focused.column = (screen->focused.column + x + columns) % columns;
        if (screen->focused.row == TAB_ROW)
            controls_SetTab(screen, screen->focused.column);
        return;
    }
    screen->focused.row = (screen->focused.row + y - TAB_ROW + rows) % rows + TAB_ROW;
    columns = controls_GetColumns(screen, screen->focused.row);
    screen->focused.column =
        screen->focused.row == TAB_ROW ? screen->tab : SDL_min(screen->focused.column, columns - 1);
}

static void controls_PressKey(Screen *screen, SDL_Keycode key)
{
    if (screen->isWaiting) {
        if (key == SDLK_ESCAPE || key == SDLK_AC_BACK)
            screen->isWaiting = 0;
        else if (key == SDLK_DELETE || key == SDLK_BACKSPACE)
            controls_Choose(screen, GAMEPAD_NONE);
        return;
    }
    switch (key) {
    case SDLK_LEFT:
        controls_MoveFocus(screen, -1, 0);
        break;
    case SDLK_RIGHT:
    case SDLK_TAB:
        controls_MoveFocus(screen, 1, 0);
        break;
    case SDLK_UP:
        controls_MoveFocus(screen, 0, -1);
        break;
    case SDLK_DOWN:
        controls_MoveFocus(screen, 0, 1);
        break;
    case SDLK_PAGEUP:
        controls_SetTab(screen, screen->tab - 1);
        break;
    case SDLK_PAGEDOWN:
        controls_SetTab(screen, screen->tab + 1);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
        if (screen->showsFocus)
            controls_Activate(screen, screen->focused);
        break;
    case SDLK_DELETE:
    case SDLK_BACKSPACE:
        if (screen->showsFocus && screen->focused.row >= 0 && screen->focused.row < tabs[screen->tab].rowCount)
            controls_Choose(screen, GAMEPAD_NONE);
        break;
    case SDLK_ESCAPE:
    case SDLK_AC_BACK:
        screen->isDone = 1;
        break;
    }
    screen->showsFocus = 1;
}

static Place controls_FindPlace(const Screen *screen, float x, float y)
{
    static const Place nowhere = {TAB_ROW - 1, 0};
    SDL_FPoint point = CANVAS_GetPosition(screen->renderer, x, y);
    Place place;

    for (place.row = TAB_ROW; place.row <= tabs[screen->tab].rowCount; place.row++) {
        for (place.column = 0; place.column < controls_GetColumns(screen, place.row); place.column++) {
            SDL_FRect rect = controls_GetRect(screen, place.row, place.column);

            if (SDL_PointInRectFloat(&point, &rect))
                return place;
        }
    }
    return nowhere;
}

static void controls_HandleEvent(Screen *screen, const SDL_Event *event)
{
    Place place;
    int input;

    GAMEPAD_HandleEvent(event);
    switch (event->type) {
    case SDL_EVENT_QUIT:
        screen->hasQuit = 1;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        input = GAMEPAD_GetPressed(event);
        if (input == GAMEPAD_NONE)
            break;
        if (screen->isWaiting)
            controls_Choose(screen, input);
        else
            controls_PressKey(screen, GAMEPAD_GetMenuKey(input));
        break;
    case SDL_EVENT_KEY_DOWN:
        if (!event->key.repeat)
            controls_PressKey(screen, event->key.key);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event->button.button == SDL_BUTTON_LEFT)
            screen->pressed = controls_FindPlace(screen, event->button.x, event->button.y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event->button.button != SDL_BUTTON_LEFT)
            break;
        place = controls_FindPlace(screen, event->button.x, event->button.y);
        if (place.row >= TAB_ROW && controls_IsAt(screen->pressed, place.row, place.column)) {
            screen->showsFocus = 0;
            controls_Activate(screen, place);
        }
        screen->pressed.row = TAB_ROW - 1;
        break;
    }
}

int CONTROLS_Show(SDL_Renderer *renderer)
{
    Screen screen;
    SDL_Event event;

    SDL_zero(screen);
    screen.renderer = renderer;
    screen.showsFocus = 1;
    screen.pressed.row = TAB_ROW - 1;
    controls_SetTab(&screen, 0);
    while (!screen.isDone && !screen.hasQuit) {
        controls_Draw(&screen);
        if (!SDL_WaitEvent(&event))
            continue;
        do
            controls_HandleEvent(&screen, &event);
        while (!screen.isDone && !screen.hasQuit && SDL_PollEvent(&event));
    }
    return !screen.hasQuit;
}
