#include "launcher/startscreen.h"

#include "launcher/canvas.h"
#include "launcher/drives.h"
#include "launcher/gamefiles.h"
#include "launcher/import.h"

#define TITLE "Flåklypa Grand Prix"
#define MESSAGE_SIZE 5120
#define LINE_SIZE 128
#define MAX_BUTTONS 8
#define MAX_PATHS 256
#define WORKING_DELAY 50
#define DISCS 2

#define MARGIN 60
#define INNER_WIDTH (CANVAS_WIDTH - 2 * MARGIN)
#define FLAG_SQUARE 16
#define FLAG_MARGIN 100
#define TITLE_TOP 54
#define TITLE_SIZE 38
#define TEXT_TOP 118
#define TEXT_SIZE 17
#define SMALL_SIZE 14
#define DISC_TOP 186
#define DISC_HEIGHT 48
#define DISC_SPACING 56
#define DISC_INDENT 20
#define STATUS_TOP 320
#define PROGRESS_TOP 354
#define PROGRESS_HEIGHT 14
#define BUTTON_TOP 430
#define BUTTON_HEIGHT 46
#define BUTTON_SPACING 20
#define BUTTON_WIDTH ((INNER_WIDTH - 2 * BUTTON_SPACING) / 3)
#define HINT_TOP 488
#define FOOTER_TOP 540
#define LINK_HEIGHT 32
#define LINK_SIZE 15

typedef enum {
    ACTION_NONE,
    ACTION_FILES,
    ACTION_DIRECTORY,
    ACTION_DRIVES,
    ACTION_CANCEL,
    ACTION_CHECK,
    ACTION_PLAY,
    ACTION_HELP,
    ACTION_BACK,
    ACTION_QUIT
} Action;

typedef struct {
    Action action;
    const char *text;
    int isLink;
    SDL_FRect rect;
} Button;

typedef struct {
    char *paths[MAX_PATHS];
    int count;
} Selection;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    const char *directory;
    const char *record;
    Import *import;
    ImportStatus status;
    Selection dropped;
    char message[MESSAGE_SIZE];
    SDL_Color messageColor;
    Button buttons[MAX_BUTTONS];
    int buttonCount;
    Action hovered;
    Action pressed;
    Action focused;
    int isChoosing;
    int showsHelp;
    int readOnly;
    int canRetry;
    int startsWhenChecked;
    int isReady;
    int isDone;
} Screen;

static const SDL_Color paper = {244, 236, 216, 255};
static const SDL_Color card = {252, 248, 236, 255};
static const SDL_Color ink = {52, 38, 28, 255};
static const SDL_Color faded = {110, 92, 76, 255};
static const SDL_Color border = {204, 188, 160, 255};
static const SDL_Color red = {160, 44, 30, 255};
static const SDL_Color darkRed = {126, 30, 18, 255};
static const SDL_Color green = {48, 100, 50, 255};

static const char introText[] =
    "Programmet trenger filene fra begge CD-ene i den norske gullutgaven fra 2002. De kopieres hit én gang. "
    "Du trenger 1,1 GB ledig plass.";
static const char checkText[] =
    "Spillfilene i mappa du valgte, må være fra den norske gullutgaven fra 2002. Filene blir ikke endret.";
static const char hintText[] = "Du kan også slippe filer og mapper i vinduet.";
static const char helpText[] =
    "Flåklypa Grand Prix Gullutgave kom på to CD-er i 2002, og programmet trenger filene fra begge. De følger ikke "
    "med, fordi spillet fortsatt er beskyttet av opphavsrett.\n"
    "\n"
    "Har du CD-ene, setter du inn CD 1 og velger «Les fra CD». Gjør det samme med CD 2.\n"
    "\n"
    "Har du CD-ene som ISO- eller BIN-filer, velger du begge med «Velg filer». Ligger de i en ZIP- eller 7z-fil, må "
    "du pakke den ut først.\n"
    "\n"
    "Har du spillet installert, velger du mappa det ligger i med «Velg mappe».\n"
    "\n"
    "Filene må være fra den norske gullutgaven. Den vanlige utgaven har andre filer, og de passer ikke.";

static Uint32 selectionEvent;

static void startscreen_AddPath(Selection *selection, const char *path)
{
    char *copy = selection->count < MAX_PATHS ? SDL_strdup(path) : NULL;

    if (copy)
        selection->paths[selection->count++] = copy;
}

static void startscreen_ClearSelection(Selection *selection)
{
    while (selection->count)
        SDL_free(selection->paths[--selection->count]);
}

/* The dialogs can answer on a thread of their own, so the answer is sent as an event. */
static void SDLCALL startscreen_FinishDialog(void *data, const char *const *paths, int filter)
{
    Selection *selection = SDL_calloc(1, sizeof(*selection));
    SDL_Event event;

    if (!selection)
        return;
    SDL_zero(event);
    event.type = selectionEvent;
    event.user.code = paths != NULL;
    event.user.data1 = selection;
    for (; paths && *paths; paths++)
        startscreen_AddPath(selection, *paths);
    if (!SDL_PushEvent(&event)) {
        startscreen_ClearSelection(selection);
        SDL_free(selection);
    }
}

static void startscreen_Complain(Screen *screen, const char *text)
{
    SDL_strlcpy(screen->message, text, sizeof(screen->message));
    screen->messageColor = red;
}

static void startscreen_Import(Screen *screen, const char *const *paths, int count)
{
    if (screen->import || (screen->readOnly && count))
        return;
    screen->import = IMPORT_Start(paths, count, screen->directory, screen->record);
    if (screen->import) {
        screen->focused = ACTION_NONE;
        screen->pressed = ACTION_NONE;
        screen->showsHelp = 0;
        IMPORT_GetStatus(screen->import, &screen->status);
    } else {
        startscreen_Complain(screen, SDL_GetError());
    }
}

static void startscreen_UseSelection(Screen *screen, Selection *selection)
{
    if (selection->count && !screen->import && !screen->isReady && !screen->readOnly)
        startscreen_Import(screen, (const char *const *)selection->paths, selection->count);
    startscreen_ClearSelection(selection);
}

static void startscreen_ReadDrives(Screen *screen)
{
    static char found[DRIVES_MAX][DRIVES_PATH_SIZE];
    const char *paths[DRIVES_MAX];
    int count = DRIVES_Find(found);
    int i;

    for (i = 0; i < count; i++)
        paths[i] = found[i];
    if (count)
        startscreen_Import(screen, paths, count);
    else
        startscreen_Complain(screen,
            "Fant ingen av CD-ene. Åpne CD-en i filbehandleren og prøv igjen, eller finn den med «Velg mappe».");
}

/* The import ends by itself. Then the user is told how it went. */
static void startscreen_FollowImport(Screen *screen)
{
    if (!screen->import)
        return;
    IMPORT_GetStatus(screen->import, &screen->status);
    if (screen->status.state < IMPORT_DONE)
        return;
    IMPORT_Close(screen->import);
    screen->import = NULL;
    IMPORT_Describe(&screen->status, screen->directory, screen->message, sizeof(screen->message));
    SDL_Log("%s", screen->message);
    screen->isReady = IMPORT_IsReady(&screen->status);
    screen->canRetry =
        screen->readOnly || (screen->status.state == IMPORT_CANCELLED && !GAMEFILES_CountMissing(screen->directory, 0));
    screen->pressed = ACTION_NONE;
    screen->focused = screen->isReady ? ACTION_PLAY : screen->canRetry ? ACTION_CHECK : ACTION_NONE;
    screen->messageColor = screen->isReady ? green : IMPORT_HasFailed(&screen->status) ? red : ink;
    if (screen->isReady && screen->startsWhenChecked)
        screen->isDone = 1;
    screen->startsWhenChecked = 0;
}

static void startscreen_Act(Screen *screen, Action action)
{
    static const SDL_DialogFileFilter filters[] = {
        {"Diskavbildninger", "iso;bin;cue;img;ccd;mdf;mds;nrg"},
        {"Alle filer", "*"},
    };

    switch (action) {
    case ACTION_FILES:
        screen->isChoosing = 1;
        SDL_ShowOpenFileDialog(startscreen_FinishDialog, NULL, screen->window, filters, SDL_arraysize(filters), NULL,
            true);
        break;
    case ACTION_DIRECTORY:
        screen->isChoosing = 1;
        SDL_ShowOpenFolderDialog(startscreen_FinishDialog, NULL, screen->window, NULL, true);
        break;
    case ACTION_DRIVES:
        startscreen_ReadDrives(screen);
        break;
    case ACTION_CHECK:
        startscreen_Import(screen, NULL, 0);
        break;
    case ACTION_CANCEL:
        if (screen->import)
            IMPORT_Cancel(screen->import);
        break;
    case ACTION_HELP:
    case ACTION_BACK:
        screen->showsHelp = action == ACTION_HELP;
        screen->focused = screen->showsHelp ? ACTION_BACK : ACTION_HELP;
        break;
    case ACTION_QUIT:
        screen->isReady = 0;
        screen->isDone = 1;
        break;
    case ACTION_PLAY:
        screen->isDone = 1;
        break;
    default:
        break;
    }
}

static void startscreen_AddButton(Screen *screen, Action action, const char *text, int column)
{
    Button *button = &screen->buttons[screen->buttonCount++];

    button->action = action;
    button->text = text;
    button->isLink = 0;
    button->rect.x = MARGIN + (float)column * (BUTTON_WIDTH + BUTTON_SPACING);
    button->rect.y = screen->showsHelp ? FOOTER_TOP - BUTTON_HEIGHT / 2.0f : BUTTON_TOP;
    button->rect.w = BUTTON_WIDTH;
    button->rect.h = BUTTON_HEIGHT;
}

static void startscreen_AddLink(Screen *screen, Action action, const char *text, int isRight)
{
    Button *button = &screen->buttons[screen->buttonCount++];

    button->action = action;
    button->text = text;
    button->isLink = 1;
    button->rect.w = CANVAS_GetTextWidth(text, CANVAS_REGULAR, LINK_SIZE);
    button->rect.h = LINK_HEIGHT;
    button->rect.x = isRight ? CANVAS_WIDTH - MARGIN - button->rect.w : MARGIN;
    button->rect.y = FOOTER_TOP;
}

static void startscreen_PlaceButtons(Screen *screen)
{
    screen->buttonCount = 0;
    if (screen->showsHelp) {
        startscreen_AddButton(screen, ACTION_BACK, "Tilbake", 0);
        return;
    }
    if (screen->import) {
        startscreen_AddButton(screen, ACTION_CANCEL, "Avbryt", 0);
    } else if (screen->isReady) {
        startscreen_AddButton(screen, ACTION_PLAY, "Spill", 0);
    } else if (screen->canRetry) {
        startscreen_AddButton(screen, ACTION_CHECK, "Kontroller på nytt", 0);
    } else {
        startscreen_AddButton(screen, ACTION_FILES, "Velg filer", 0);
        startscreen_AddButton(screen, ACTION_DIRECTORY, "Velg mappe", 1);
        startscreen_AddButton(screen, ACTION_DRIVES, "Les fra CD", 2);
        startscreen_AddLink(screen, ACTION_HELP, "Hvor finner jeg filene?", 0);
    }
    startscreen_AddLink(screen, ACTION_QUIT, "Avslutt", 1);
}

/* A window that is wider than the picture has flag all the way across too. */
static void startscreen_DrawFlag(void)
{
    int row, column;

    for (row = 0; row < 2; row++) {
        for (column = row - FLAG_MARGIN; column * FLAG_SQUARE < CANVAS_WIDTH + FLAG_MARGIN * FLAG_SQUARE; column += 2)
            CANVAS_Fill((float)column * FLAG_SQUARE, (float)row * FLAG_SQUARE, FLAG_SQUARE, FLAG_SQUARE, ink);
    }
}

static void startscreen_DrawDisc(const Screen *screen, int disc)
{
    float y = DISC_TOP + (disc - 1.0f) * DISC_SPACING;
    float textTop = y + (DISC_HEIGHT - TEXT_SIZE * CANVAS_LINE_HEIGHT) / 2;
    int missing = screen->status.state == IMPORT_DONE ? screen->status.missing[disc - 1]
                                                      : GAMEFILES_CountMissing(screen->directory, disc);
    char text[LINE_SIZE];

    CANVAS_Fill(MARGIN, y, INNER_WIDTH, DISC_HEIGHT, card);
    CANVAS_Frame(MARGIN, y, INNER_WIDTH, DISC_HEIGHT, 1, border);
    SDL_snprintf(text, sizeof(text), "CD %d", disc);
    CANVAS_Write(text, MARGIN + DISC_INDENT, textTop, CANVAS_BOLD, TEXT_SIZE, ink);
    if (missing == 1)
        SDL_strlcpy(text, "1 fil mangler", sizeof(text));
    else if (missing)
        SDL_snprintf(text, sizeof(text), "%d filer mangler", missing);
    else if (screen->import && screen->status.state == IMPORT_CHECKING)
        SDL_strlcpy(text, "Kontrolleres", sizeof(text));
    else if (screen->canRetry && !screen->isReady)
        SDL_strlcpy(text, "Ikke kontrollert", sizeof(text));
    else
        SDL_strlcpy(text, "På plass", sizeof(text));
    CANVAS_Write(text, CANVAS_WIDTH - MARGIN - DISC_INDENT - CANVAS_GetTextWidth(text, CANVAS_REGULAR, TEXT_SIZE),
        textTop, CANVAS_REGULAR, TEXT_SIZE, missing ? faded : green);
}

static void startscreen_DrawProgress(const Screen *screen)
{
    char text[LINE_SIZE];

    SDL_snprintf(text, sizeof(text), "%s … %d %%",
        screen->status.state == IMPORT_CHECKING ? "Kontrollerer filene" : "Kopierer filene",
        (int)(screen->status.progress * 100));
    CANVAS_Write(text, MARGIN, STATUS_TOP, CANVAS_REGULAR, TEXT_SIZE, ink);
    CANVAS_Fill(MARGIN, PROGRESS_TOP, INNER_WIDTH, PROGRESS_HEIGHT, border);
    CANVAS_Fill(MARGIN, PROGRESS_TOP, INNER_WIDTH * screen->status.progress, PROGRESS_HEIGHT, red);
}

static void startscreen_DrawButton(const Screen *screen, const Button *button)
{
    const SDL_FRect *rect = &button->rect;
    int isMain = button->action == ACTION_PLAY;
    int isHovered = button->action == screen->hovered && !screen->isChoosing;
    float size = button->isLink ? LINK_SIZE : TEXT_SIZE;
    CanvasFont font = button->isLink ? CANVAS_REGULAR : CANVAS_BOLD;
    float width = CANVAS_GetTextWidth(button->text, font, size);
    float x = rect->x + (button->isLink ? 0 : (rect->w - width) / 2);
    float y = rect->y + (rect->h - size * CANVAS_LINE_HEIGHT) / 2;

    if (isMain) {
        CANVAS_Fill(rect->x, rect->y, rect->w, rect->h, isHovered ? darkRed : red);
    } else if (!button->isLink) {
        CANVAS_Fill(rect->x, rect->y, rect->w, rect->h, isHovered ? border : card);
        CANVAS_Frame(rect->x, rect->y, rect->w, rect->h, 1.5f, ink);
    }
    CANVAS_Write(button->text, x, y, font, size, isMain ? card : button->isLink && !isHovered ? faded : ink);
    if (button->isLink)
        CANVAS_Fill(x, y + size * CANVAS_LINE_HEIGHT, width, 1, isHovered ? ink : faded);
    if (button->action == screen->focused)
        CANVAS_Frame(rect->x - 5, rect->y - 5, rect->w + 10, rect->h + 10, 2, red);
}

static void startscreen_Draw(Screen *screen)
{
    int i;

    if (!CANVAS_Begin(screen->renderer, paper))
        return;
    startscreen_DrawFlag();
    CANVAS_Write(screen->showsHelp ? "Hvor finner jeg filene?" : TITLE, MARGIN, TITLE_TOP, CANVAS_BOLD, TITLE_SIZE,
        red);
    if (screen->showsHelp) {
        CANVAS_WriteLines(helpText, MARGIN, TEXT_TOP, INNER_WIDTH, CANVAS_REGULAR, TEXT_SIZE, ink);
    } else {
        CANVAS_WriteLines(screen->readOnly ? checkText : introText, MARGIN, TEXT_TOP, INNER_WIDTH, CANVAS_REGULAR,
            TEXT_SIZE, ink);
        for (i = 1; i <= DISCS; i++)
            startscreen_DrawDisc(screen, i);
        if (screen->import)
            startscreen_DrawProgress(screen);
        else
            CANVAS_WriteLines(screen->message, MARGIN, STATUS_TOP, INNER_WIDTH, CANVAS_REGULAR, TEXT_SIZE,
                screen->messageColor);
        if (!screen->import && !screen->isReady && !screen->canRetry)
            CANVAS_Write(hintText, MARGIN, HINT_TOP, CANVAS_REGULAR, SMALL_SIZE, faded);
    }
    for (i = 0; i < screen->buttonCount; i++)
        startscreen_DrawButton(screen, &screen->buttons[i]);
    CANVAS_End(screen->renderer);
}

static Action startscreen_FindButton(const Screen *screen, float x, float y)
{
    SDL_FPoint point = CANVAS_GetPosition(screen->renderer, x, y);
    int i;

    for (i = 0; i < screen->buttonCount; i++) {
        if (SDL_PointInRectFloat(&point, &screen->buttons[i].rect))
            return screen->buttons[i].action;
    }
    return ACTION_NONE;
}

static void startscreen_MoveFocus(Screen *screen, int step)
{
    int i = 0;

    while (i < screen->buttonCount && screen->buttons[i].action != screen->focused)
        i++;
    if (i == screen->buttonCount)
        i = step > 0 ? 0 : screen->buttonCount - 1;
    else
        i = (i + step + screen->buttonCount) % screen->buttonCount;
    screen->focused = screen->buttons[i].action;
}

static void startscreen_PressKey(Screen *screen, const SDL_KeyboardEvent *event)
{
    switch (event->key) {
    case SDLK_TAB:
        startscreen_MoveFocus(screen, event->mod & SDL_KMOD_SHIFT ? -1 : 1);
        break;
    case SDLK_RIGHT:
    case SDLK_DOWN:
        startscreen_MoveFocus(screen, 1);
        break;
    case SDLK_LEFT:
    case SDLK_UP:
        startscreen_MoveFocus(screen, -1);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
        startscreen_Act(screen, screen->focused);
        break;
    case SDLK_ESCAPE:
        startscreen_Act(screen, screen->showsHelp ? ACTION_BACK : screen->import ? ACTION_CANCEL : ACTION_QUIT);
        break;
    }
}

static void startscreen_HandleEvent(Screen *screen, const SDL_Event *event)
{
    if (event->type == selectionEvent) {
        Selection *selection = event->user.data1;

        screen->isChoosing = 0;
        if (!event->user.code)
            startscreen_Complain(screen,
                "Filvelgeren kunne ikke åpnes. Slipp filene eller mappene i vinduet i stedet.");
        startscreen_UseSelection(screen, selection);
        SDL_free(selection);
        return;
    }
    switch (event->type) {
    case SDL_EVENT_QUIT:
        startscreen_Act(screen, ACTION_QUIT);
        break;
    case SDL_EVENT_DROP_FILE:
        startscreen_AddPath(&screen->dropped, event->drop.data);
        break;
    case SDL_EVENT_DROP_COMPLETE:
        startscreen_UseSelection(screen, &screen->dropped);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        screen->hovered = startscreen_FindButton(screen, event->motion.x, event->motion.y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        screen->focused = ACTION_NONE;
        screen->pressed = startscreen_FindButton(screen, event->button.x, event->button.y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (!screen->isChoosing && screen->pressed == startscreen_FindButton(screen, event->button.x, event->button.y))
            startscreen_Act(screen, screen->pressed);
        break;
    case SDL_EVENT_KEY_DOWN:
        if (!screen->isChoosing)
            startscreen_PressKey(screen, &event->key);
        break;
    }
}

static void startscreen_Run(Screen *screen)
{
    SDL_Event event;

    while (!screen->isDone) {
        startscreen_PlaceButtons(screen);
        startscreen_Draw(screen);
        if (SDL_WaitEventTimeout(&event, screen->import ? WORKING_DELAY : -1)) {
            do
                startscreen_HandleEvent(screen, &event);
            while (!screen->isDone && SDL_PollEvent(&event));
        }
        if (!screen->isDone)
            startscreen_FollowImport(screen);
    }
}

int STARTSCREEN_Show(SDL_Window *window, SDL_Renderer *renderer, const char *directory, const char *record,
    int readOnly)
{
    static Screen screen;
    SDL_RendererLogicalPresentation presentation;
    int width, height;

    if (!CANVAS_Open())
        return -1;
    if (!selectionEvent)
        selectionEvent = SDL_RegisterEvents(1);
    SDL_zero(screen);
    screen.window = window;
    screen.renderer = renderer;
    screen.directory = directory;
    screen.record = record;
    screen.readOnly = readOnly;
    screen.canRetry = readOnly;
    SDL_GetRenderLogicalPresentation(renderer, &width, &height, &presentation);
    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetWindowTitle(window, TITLE);
    SDL_ShowWindow(window);
    if (!GAMEFILES_CountMissing(directory, 0)) {
        screen.startsWhenChecked = 1;
        startscreen_Import(&screen, NULL, 0);
    }
    startscreen_Run(&screen);
    if (screen.import) {
        IMPORT_Cancel(screen.import);
        IMPORT_Close(screen.import);
    }
    startscreen_ClearSelection(&screen.dropped);
    SDL_SetRenderLogicalPresentation(renderer, width, height, presentation);
    CANVAS_Close();
    return screen.isReady;
}
