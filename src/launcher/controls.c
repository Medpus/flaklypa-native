#include "launcher/controls.h"

#include "launcher/canvas.h"
#include "platform/gamepad.h"

#define CONTENT_LEFT 240
#define CONTENT_WIDTH 528
#define FOOTER 520
#define BUTTON_TOP 540
#define BUTTON_HEIGHT 40
#define TAB_TOP 108
#define TAB_WIDTH 126
#define TAB_HEIGHT 34
#define TAB_GAP 8
#define ROW_TOP 162
#define ROW_HEIGHT 46
#define CELL_LEFT 408
#define CELL_WIDTH 116
#define CELL_HEIGHT 34
#define CELL_GAP 6
#define MAX_ROWS 6

/* Focus rows: TAB_ROW above the command rows, and tab->rowCount for the footer buttons. */
#define TAB_ROW (-1)
#define NOWHERE_ROW (-2)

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

typedef struct {
    int row;
    int column;
} Place;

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

void CONTROLS_DescribeGamepads(char *text, size_t size, float maxWidth, float fontSize)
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
    /* Trim long controller names on a whole UTF-8 character boundary. */
    while (CANVAS_GetTextWidth(text, CANVAS_REGULAR, fontSize) > maxWidth && *text) {
        size_t length = SDL_strlen(text) - 1;

        while (length && (text[length] & 0xc0) == 0x80)
            length--;
        text[length] = '\0';
    }
}

void CONTROLS_Init(ControlsPanel *panel)
{
    SDL_zerop(panel);
    panel->focusedRow = TAB_ROW;
    panel->pressedRow = NOWHERE_ROW;
}

int CONTROLS_IsWaiting(const ControlsPanel *panel)
{
    return panel->isWaiting || panel->confirmingReset;
}

static int controls_GetColumns(const ControlsPanel *panel, int row)
{
    if (row == TAB_ROW)
        return (int)SDL_arraysize(tabs);
    if (row == tabs[panel->tab].rowCount)
        return CONTROLS_IsWaiting(panel) ? 2 : 1;
    return GAMEPAD_SLOTS;
}

static SDL_FRect controls_GetRect(const ControlsPanel *panel, int row, int column)
{
    SDL_FRect rect;

    if (row == TAB_ROW) {
        rect.x = (float)(CONTENT_LEFT + column * (TAB_WIDTH + TAB_GAP));
        rect.y = TAB_TOP;
        rect.w = TAB_WIDTH;
        rect.h = TAB_HEIGHT;
    } else if (row == tabs[panel->tab].rowCount) {
        rect.x = column ? 628.0f : 476.0f;
        rect.y = BUTTON_TOP;
        rect.w = 140.0f;
        rect.h = BUTTON_HEIGHT;
    } else {
        rect.x = (float)(CELL_LEFT + column * (CELL_WIDTH + CELL_GAP));
        rect.y = (float)(ROW_TOP + row * ROW_HEIGHT);
        rect.w = CELL_WIDTH;
        rect.h = CELL_HEIGHT;
    }
    return rect;
}

static const char *controls_GetText(const ControlsPanel *panel, int row, int column)
{
    if (row == TAB_ROW)
        return tabs[column].name;
    if (row == tabs[panel->tab].rowCount) {
        if (panel->isWaiting)
            return column ? "Avbryt" : "Fjern valget";
        if (panel->confirmingReset)
            return column ? "Nullstill" : "Avbryt";
        return "Nullstill alle";
    }
    if (panel->isWaiting && panel->focusedRow == row && panel->focusedColumn == column)
        return "Trykk nå …";
    return controls_GetInputName(GAMEPAD_GetInput(tabs[panel->tab].rows[row].command, column));
}

static void controls_DrawPlace(const ControlsPanel *panel, int row, int column)
{
    SDL_FRect r = controls_GetRect(panel, row, column);
    const char *text = controls_GetText(panel, row, column);
    int isFocused = panel->showsFocus && panel->focusedRow == row && panel->focusedColumn == column;
    int isFilled =
        row == TAB_ROW ? column == panel->tab : row == tabs[panel->tab].rowCount && panel->isWaiting && column == 1;
    int isWaiting = panel->isWaiting && panel->focusedRow == row && panel->focusedColumn == column;
    CanvasFont font = isFilled ? CANVAS_BOLD : CANVAS_REGULAR;
    float size = row >= 0 && row < tabs[panel->tab].rowCount ? 13.0f : 14.0f;

    if (isFocused) {
        CANVAS_Box(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 8, blue);
        CANVAS_Box(r.x - 0.5f, r.y - 0.5f, r.w + 1, r.h + 1, 7, white);
    }
    CANVAS_Box(r.x, r.y, r.w, r.h, 6, isFilled || isWaiting ? blue : border);
    CANVAS_Box(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 5, isFilled ? blue : isWaiting ? lightBlue : white);
    CANVAS_Write(text, r.x + (r.w - CANVAS_GetTextWidth(text, font, size)) / 2,
        r.y + (r.h - size * CANVAS_LINE_HEIGHT) / 2, font, size, isFilled ? white : ink);
}

void CONTROLS_Draw(const ControlsPanel *panel)
{
    const Tab *tab = &tabs[panel->tab];
    char text[512];
    int row, column;

    CANVAS_Write("Håndkontroll", CONTENT_LEFT, 28, CANVAS_BOLD, 22, ink);
    CONTROLS_DescribeGamepads(text, sizeof(text), CONTENT_WIDTH, 14);
    CANVAS_Write(text, CONTENT_LEFT, 62, CANVAS_REGULAR, 14, muted);
    CANVAS_Fill(CONTENT_LEFT, 94, CONTENT_WIDTH, 1, divider);
    for (row = 0; row < tab->rowCount; row++) {
        float y = ROW_TOP + row * ROW_HEIGHT + (CELL_HEIGHT - 14.0f * CANVAS_LINE_HEIGHT) / 2;

        CANVAS_Write(tab->rows[row].name, CONTENT_LEFT, y, CANVAS_REGULAR, 14, ink);
    }
    for (row = TAB_ROW; row <= tab->rowCount; row++) {
        for (column = 0; column < controls_GetColumns(panel, row); column++)
            controls_DrawPlace(panel, row, column);
    }
    CANVAS_WriteLines(panel->confirmingReset ? "Nullstille knappene på alle faner?"
            : panel->isWaiting               ? "Trykk på knappen du vil bruke."
            : *panel->message                ? panel->message
                                             : tab->hint,
        CONTENT_LEFT, 542, 224, CANVAS_REGULAR, 13, muted);
}

static void controls_Save(ControlsPanel *panel)
{
    if (!GAMEPAD_Save())
        SDL_strlcpy(panel->message, "Valgene kunne ikke lagres.", sizeof(panel->message));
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

static void controls_Choose(ControlsPanel *panel, int input)
{
    GamepadCommand previous;

    panel->isWaiting = 0;
    panel->message[0] = '\0';
    GAMEPAD_SetInput(tabs[panel->tab].rows[panel->focusedRow].command, panel->focusedColumn, input, &previous);
    if (previous != GAMEPAD_COMMANDS)
        SDL_snprintf(panel->message, sizeof(panel->message), "%s er flyttet fra «%s».", controls_GetInputName(input),
            controls_GetName(previous));
    controls_Save(panel);
}

static void controls_SetTab(ControlsPanel *panel, int tab)
{
    panel->tab = (tab + (int)SDL_arraysize(tabs)) % (int)SDL_arraysize(tabs);
    panel->focusedRow = TAB_ROW;
    panel->focusedColumn = panel->tab;
    panel->message[0] = '\0';
}

static void controls_Activate(ControlsPanel *panel, int row, int column)
{
    if (panel->confirmingReset) {
        panel->confirmingReset = 0;
        panel->focusedColumn = 0;
        if (row == tabs[panel->tab].rowCount && column == 1) {
            GAMEPAD_Reset();
            SDL_strlcpy(panel->message, "Alle knappene er satt tilbake.", sizeof(panel->message));
            controls_Save(panel);
        }
        return;
    }
    if (row == tabs[panel->tab].rowCount) {
        if (panel->isWaiting) {
            if (column)
                panel->isWaiting = 0;
            else
                controls_Choose(panel, GAMEPAD_NONE);
        } else {
            panel->confirmingReset = 1;
            panel->focusedRow = row;
            panel->focusedColumn = 0;
            panel->showsFocus = 1;
        }
        return;
    }
    if (panel->isWaiting) {
        panel->isWaiting = 0;
        return;
    }
    if (row == TAB_ROW) {
        controls_SetTab(panel, column);
        return;
    }
    panel->focusedRow = row;
    panel->focusedColumn = column;
    panel->isWaiting = 1;
}

static void controls_MoveFocus(ControlsPanel *panel, int dx, int dy)
{
    int rows = tabs[panel->tab].rowCount + 2;
    int columns;

    if (!panel->showsFocus) {
        panel->showsFocus = 1;
        return;
    }
    if (dx) {
        columns = controls_GetColumns(panel, panel->focusedRow);
        panel->focusedColumn = (panel->focusedColumn + dx + columns) % columns;
        if (panel->focusedRow == TAB_ROW)
            controls_SetTab(panel, panel->focusedColumn);
        return;
    }
    panel->focusedRow = (panel->focusedRow + dy - TAB_ROW + rows) % rows + TAB_ROW;
    columns = controls_GetColumns(panel, panel->focusedRow);
    panel->focusedColumn = panel->focusedRow == TAB_ROW ? panel->tab : SDL_min(panel->focusedColumn, columns - 1);
}

static int controls_PressKey(ControlsPanel *panel, SDL_Keycode key)
{
    if (panel->confirmingReset) {
        if (key == SDLK_ESCAPE || key == SDLK_AC_BACK)
            controls_Activate(panel, panel->focusedRow, 0);
        else if (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_TAB)
            panel->focusedColumn = 1 - panel->focusedColumn;
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE)
            controls_Activate(panel, panel->focusedRow, panel->focusedColumn);
        return 1;
    }
    if (panel->isWaiting) {
        if (key == SDLK_ESCAPE || key == SDLK_AC_BACK)
            panel->isWaiting = 0;
        else if (key == SDLK_DELETE || key == SDLK_BACKSPACE)
            controls_Choose(panel, GAMEPAD_NONE);
        return 1;
    }
    switch (key) {
    case SDLK_LEFT:
        controls_MoveFocus(panel, -1, 0);
        return 1;
    case SDLK_RIGHT:
    case SDLK_TAB:
        controls_MoveFocus(panel, 1, 0);
        return 1;
    case SDLK_UP:
        controls_MoveFocus(panel, 0, -1);
        return 1;
    case SDLK_DOWN:
        controls_MoveFocus(panel, 0, 1);
        return 1;
    case SDLK_PAGEUP:
        controls_SetTab(panel, panel->tab - 1);
        panel->showsFocus = 1;
        return 1;
    case SDLK_PAGEDOWN:
        controls_SetTab(panel, panel->tab + 1);
        panel->showsFocus = 1;
        return 1;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
        if (panel->showsFocus) {
            controls_Activate(panel, panel->focusedRow, panel->focusedColumn);
            return 1;
        }
        return 0;
    case SDLK_DELETE:
    case SDLK_BACKSPACE:
        if (panel->showsFocus && panel->focusedRow >= 0 && panel->focusedRow < tabs[panel->tab].rowCount) {
            controls_Choose(panel, GAMEPAD_NONE);
            return 1;
        }
        return 0;
    default:
        return 0;
    }
}

static Place controls_FindPlace(const ControlsPanel *panel, SDL_Renderer *renderer, float x, float y)
{
    Place nowhere = {NOWHERE_ROW, 0};
    SDL_FPoint point = CANVAS_GetPosition(renderer, x, y);
    Place place;

    for (place.row = TAB_ROW; place.row <= tabs[panel->tab].rowCount; place.row++) {
        for (place.column = 0; place.column < controls_GetColumns(panel, place.row); place.column++) {
            SDL_FRect rect = controls_GetRect(panel, place.row, place.column);

            if (SDL_PointInRectFloat(&point, &rect))
                return place;
        }
    }
    return nowhere;
}

int CONTROLS_HandleEvent(ControlsPanel *panel, SDL_Renderer *renderer, const SDL_Event *event)
{
    Place place;
    int input;

    switch (event->type) {
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        input = GAMEPAD_GetPressed(event);
        if (input == GAMEPAD_NONE)
            return 0;
        if (panel->isWaiting) {
            controls_Choose(panel, input);
            return 1;
        }
        return controls_PressKey(panel, GAMEPAD_GetMenuKey(input));
    case SDL_EVENT_KEY_DOWN:
        if (event->key.repeat)
            return panel->isWaiting;
        return controls_PressKey(panel, event->key.key);
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event->button.button != SDL_BUTTON_LEFT)
            return 0;
        place = controls_FindPlace(panel, renderer, event->button.x, event->button.y);
        panel->pressedRow = place.row;
        panel->pressedColumn = place.column;
        return place.row != NOWHERE_ROW || CONTROLS_IsWaiting(panel);
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event->button.button != SDL_BUTTON_LEFT)
            return 0;
        place = controls_FindPlace(panel, renderer, event->button.x, event->button.y);
        if (place.row != NOWHERE_ROW && place.row == panel->pressedRow && place.column == panel->pressedColumn) {
            panel->showsFocus = 0;
            controls_Activate(panel, place.row, place.column);
            panel->pressedRow = NOWHERE_ROW;
            return 1;
        }
        panel->pressedRow = NOWHERE_ROW;
        if (CONTROLS_IsWaiting(panel)) {
            controls_Activate(panel, NOWHERE_ROW, 0);
            return 1;
        }
        return 0;
    default:
        return 0;
    }
}
