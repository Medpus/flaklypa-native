#include "launcher/startscreen.h"

#include "engine/fixes.h"
#include "launcher/canvas.h"
#include "launcher/controls.h"
#include "launcher/drives.h"
#include "launcher/gamefiles.h"
#include "launcher/import.h"
#include "launcher/picker.h"
#include "launcher/update.h"
#include "platform/gamepad.h"

#define TITLE "Flåklypa Grand Prix"
#define MESSAGE_SIZE 5120
#define MAX_BUTTONS 12
#define MAX_PATHS 256
#define WORKING_DELAY 50
#define DISCS 2
#define FIXES_PER_PAGE 6

/* Layout in logical 800x600 canvas units */
#define SIDEBAR_WIDTH 208
#define CONTENT_LEFT 240
#define CONTENT_WIDTH (CANVAS_WIDTH - CONTENT_LEFT - 32)
#define SETUP_MARGIN 48
#define SETUP_WIDTH (CANVAS_WIDTH - 2 * SETUP_MARGIN)
#define FOOTER 520
#define BUTTON_TOP 540
#define BUTTON_HEIGHT 40

#ifdef SDL_PLATFORM_ANDROID
#define HAS_DRIVES 0
#define DROP_HINT \
    "«Velg filer» åpner RAR, ZIP, 7z og CD-filer. «Velg mappe» trenger en egen mappe, ikke selve Nedlastinger."
#define NO_PICKER_HINT "Filvelgeren kunne ikke åpnes. Sjekk at appen Filer er slått på."
#else
#define HAS_DRIVES 1
#define DROP_HINT "Dra inn mappa, arkivet eller CD-filene, eller bruk knappene under."
#define NO_PICKER_HINT "Filvelgeren kunne ikke åpnes. Slipp filene eller mappene i vinduet i stedet."
#endif

#ifdef FLAKLYPA_VERSION
#define BRAND "Flåklypa Native " FLAKLYPA_VERSION
#else
#define BRAND "Flåklypa Native"
#endif

typedef enum {
    PAGE_INSTALL,
    PAGE_READY,
    PAGE_FIXES,
    PAGE_CONTROLS,
    PAGE_FILES,
    PAGE_REPLACE
} Page;

typedef enum {
    ACTION_NONE,
    ACTION_NAV_PLAY,
    ACTION_NAV_FIXES,
    ACTION_NAV_CONTROLS,
    ACTION_NAV_FILES,
    ACTION_FILES,
    ACTION_DIRECTORY,
    ACTION_DRIVES,
    ACTION_CANCEL,
    ACTION_CHECK,
    ACTION_KEEP,
    ACTION_PLAY,
    ACTION_MODE_FIXED,
    ACTION_MODE_ORIGINAL,
    ACTION_PREV_PAGE,
    ACTION_NEXT_PAGE,
    ACTION_HELP,
    ACTION_BACK,
    ACTION_DETAILS,
    ACTION_UPDATE,
    ACTION_QUIT
} Action;

typedef struct {
    Action action;
    const char *text;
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
    Replacement *files;
    Import *import;
    ImportStatus status;
    const GameEdition *edition;
    int total[DISCS];
    int installed[DISCS];
    Selection dropped;
    char message[MESSAGE_SIZE];
    const char *warning;
    const char *notice;
    Button buttons[MAX_BUTTONS];
    int buttonCount;
    Action hovered;
    Action pressed;
    Action focused;
    int isChoosing;
    int isDragging;
    int showsHelp;
    Page page;
    int canRetry;
    int startsWhenChecked;
    int *fixes;
    int fixPage;
    char updateVersion[32];
    ControlsPanel controls;
    Action result;
} Screen;

static const SDL_Color white = {255, 255, 255, 255};
static const SDL_Color ink = {23, 26, 29, 255};
static const SDL_Color muted = {80, 88, 93, 255};
static const SDL_Color divider = {223, 226, 230, 255};
static const SDL_Color surfaceBg = {245, 246, 247, 255};
static const SDL_Color hoverBg = {234, 237, 240, 255};
static const SDL_Color border = {183, 189, 195, 255};
static const SDL_Color blue = {36, 104, 200, 255};
static const SDL_Color darkBlue = {24, 81, 165, 255};
static const SDL_Color lightBlue = {229, 240, 255, 255};
static const SDL_Color green = {43, 128, 82, 255};
static const SDL_Color red = {173, 46, 32, 255};

static Uint32 selectionEvent;
static Uint32 updateEvent;

static int startscreen_HasSidebar(const Screen *screen)
{
    return !screen->showsHelp && screen->page != PAGE_INSTALL && screen->page != PAGE_REPLACE;
}

static void startscreen_AddPath(Selection *selection, const char *path)
{
    char *copy = path && *path && selection->count < MAX_PATHS ? SDL_strdup(path) : NULL;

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

    (void)data;
    (void)filter;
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
    screen->message[0] = '\0';
    screen->warning = text;
}

static void startscreen_Import(Screen *screen, const char *const *paths, int count)
{
    if (screen->import || (!screen->files && count))
        return;
    if (screen->page == PAGE_FILES && count) {
        if (!REPLACEMENT_Begin(screen->files)) {
            SDL_strlcpy(screen->message, SDL_GetError(), sizeof(screen->message));
            screen->warning = "Kunne ikke klargjøre filbyttet. Se «Detaljer».";
            return;
        }
        screen->directory = screen->files->incoming;
        screen->page = PAGE_REPLACE;
        SDL_zeroa(screen->installed);
    }
    screen->import =
        IMPORT_Start(paths, count, screen->directory, screen->page == PAGE_REPLACE ? NULL : screen->record);
    if (screen->import) {
        screen->warning = NULL;
        screen->notice = NULL;
        screen->hovered = ACTION_NONE;
        screen->focused = ACTION_NONE;
        screen->pressed = ACTION_NONE;
        screen->showsHelp = 0;
        IMPORT_GetStatus(screen->import, &screen->status);
    } else {
        SDL_strlcpy(screen->message, SDL_GetError(), sizeof(screen->message));
        screen->warning = "Kunne ikke starte importen.";
    }
}

static int startscreen_CanChoose(const Screen *screen)
{
    return screen->files && (screen->page == PAGE_INSTALL || screen->page == PAGE_FILES || screen->page == PAGE_REPLACE)
        && !screen->isChoosing && !screen->showsHelp && !screen->import;
}

static int startscreen_FixPageCount(void)
{
    int count = FIXES_GetCount();

    return count > 0 ? (count + FIXES_PER_PAGE - 1) / FIXES_PER_PAGE : 1;
}

static void startscreen_UseSelection(Screen *screen, Selection *selection)
{
    if (selection->count && startscreen_CanChoose(screen))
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
        startscreen_Complain(screen, "Fant ingen CD. Sett inn en plate eller velg en mappe.");
}

static const char *startscreen_Warning(const Screen *screen)
{
    const ImportStatus *status = &screen->status;
    float maxWidth = startscreen_HasSidebar(screen) ? CONTENT_WIDTH : SETUP_WIDTH;

    if (status->state == IMPORT_CANCELLED)
        return NULL;
    if (status->state == IMPORT_NOT_SAVED)
        return "Kunne ikke lagre. Sjekk ledig plass og skrivetilgang.";
    if (CANVAS_GetTextWidth(screen->message, CANVAS_REGULAR, 14) > maxWidth * 1.7f)
        return "Kunne ikke lese spillfilene. Velg «Detaljer» for mer informasjon.";
    return screen->message;
}

static void startscreen_SetEdition(Screen *screen, const GameEdition *edition)
{
    int i;

    screen->edition = edition;
    SDL_zeroa(screen->total);
    for (i = 0; i < edition->count; i++)
        screen->total[GAMEFILES_GetDisc(edition, &edition->files[i]) - 1]++;
}

static void startscreen_CountFiles(Screen *screen)
{
    int i;

    startscreen_SetEdition(screen, GAMEFILES_GetEdition(screen->directory));
    SDL_zeroa(screen->installed);
    for (i = 0; i < screen->edition->discs; i++)
        screen->installed[i] = screen->total[i] - GAMEFILES_CountMissing(screen->edition, screen->directory, i + 1);
}

static void startscreen_Inspect(Screen *screen, int play)
{
    screen->page = PAGE_INSTALL;
    screen->canRetry = !screen->files;
    screen->focused = ACTION_NONE;
    screen->hovered = ACTION_NONE;
    screen->notice = NULL;
    screen->warning = NULL;
    startscreen_CountFiles(screen);
    if (screen->installed[0] + screen->installed[1] == screen->edition->count) {
        screen->startsWhenChecked = play;
        startscreen_Import(screen, NULL, 0);
    }
}

static void startscreen_Ready(Screen *screen, const char *notice)
{
    startscreen_SetEdition(screen, GAMEFILES_GetEdition(screen->directory));
    screen->page = PAGE_READY;
    screen->canRetry = 0;
    screen->focused = ACTION_PLAY;
    screen->hovered = ACTION_NONE;
    screen->pressed = ACTION_NONE;
    screen->warning = NULL;
    screen->notice = notice;
    SDL_memcpy(screen->installed, screen->total, sizeof(screen->installed));
}

static void startscreen_Keep(Screen *screen)
{
    const char *notice = NULL;

    if (screen->page == PAGE_REPLACE) {
        REPLACEMENT_Discard(screen->files);
        screen->directory = screen->files->game;
        notice = "Du bruker fortsatt de samme spillfilene.";
    }
    if (IMPORT_IsNeeded(screen->directory, screen->record))
        startscreen_Inspect(screen, 0);
    else
        startscreen_Ready(screen, notice);
}

static void startscreen_FollowImport(Screen *screen)
{
    int i;

    IMPORT_GetStatus(screen->import, &screen->status);
    if (screen->status.state < IMPORT_DONE)
        return;
    IMPORT_Close(screen->import);
    screen->import = NULL;
    if (screen->status.edition)
        startscreen_SetEdition(screen, screen->status.edition);
    IMPORT_Describe(&screen->status, screen->directory, screen->message, sizeof(screen->message));
    SDL_Log("%s", screen->message);
    if (IMPORT_IsReady(&screen->status)) {
        if (screen->page == PAGE_REPLACE) {
            if (!REPLACEMENT_Commit(screen->files, screen->record)) {
                SDL_strlcpy(screen->message, SDL_GetError(), sizeof(screen->message));
                screen->warning = "Kunne ikke bytte spillfiler. Se «Detaljer».";
                startscreen_CountFiles(screen);
                screen->canRetry = 1;
                screen->focused = ACTION_CHECK;
                return;
            }
            screen->directory = screen->files->game;
            startscreen_Ready(screen, "De nye spillfilene er klare. Lagrede spill er beholdt.");
        } else {
            startscreen_Ready(screen, screen->page == PAGE_FILES ? "Alle spillfilene er i orden." : NULL);
        }
        if (screen->startsWhenChecked)
            screen->result = ACTION_PLAY;
        return;
    }
    screen->startsWhenChecked = 0;
    if (screen->status.state == IMPORT_CANCELLED) {
        if (screen->page == PAGE_REPLACE) {
            startscreen_Keep(screen);
            return;
        }
        if (screen->page == PAGE_FILES && !IMPORT_IsNeeded(screen->directory, screen->record)) {
            startscreen_Ready(screen, "Kontrollen ble avbrutt.");
            return;
        }
    }
    if (screen->page == PAGE_FILES)
        screen->page = PAGE_INSTALL;
    screen->canRetry = !screen->files
        || (screen->status.state == IMPORT_CANCELLED && !GAMEFILES_CountMissing(screen->edition, screen->directory, 0));
    screen->pressed = ACTION_NONE;
    screen->focused = screen->canRetry ? ACTION_CHECK : ACTION_NONE;
    screen->hovered = ACTION_NONE;
    if (screen->status.state == IMPORT_DONE) {
        for (i = 0; i < DISCS; i++)
            screen->installed[i] = screen->total[i] - screen->status.missing[i];
    } else {
        startscreen_CountFiles(screen);
    }
    if (screen->page == PAGE_REPLACE && !screen->installed[0] && !screen->installed[1]) {
        startscreen_Keep(screen);
        if (screen->page != PAGE_READY)
            return;
        screen->page = PAGE_FILES;
        screen->focused = ACTION_NONE;
    }
    screen->warning = IMPORT_HasFailed(&screen->status) ? startscreen_Warning(screen) : NULL;
}

static void startscreen_SwitchPage(Screen *screen, Page page)
{
    if (screen->import)
        return;
    screen->page = page;
    screen->showsHelp = 0;
    screen->hovered = ACTION_NONE;
    screen->pressed = ACTION_NONE;
    screen->warning = NULL;
    if (page == PAGE_FIXES)
        screen->fixPage = 0;
    if (page == PAGE_CONTROLS) {
        CONTROLS_Init(&screen->controls);
        screen->focused = ACTION_NONE;
    } else {
        screen->focused = page == PAGE_READY ? ACTION_PLAY : ACTION_NONE;
    }
}

static void startscreen_Act(Screen *screen, Action action)
{
    switch (action) {
    case ACTION_NAV_PLAY:
        startscreen_SwitchPage(screen, PAGE_READY);
        break;
    case ACTION_NAV_FIXES:
        startscreen_SwitchPage(screen, PAGE_FIXES);
        break;
    case ACTION_NAV_CONTROLS:
        startscreen_SwitchPage(screen, PAGE_CONTROLS);
        break;
    case ACTION_NAV_FILES:
        startscreen_SwitchPage(screen, PAGE_FILES);
        break;
    case ACTION_FILES:
        screen->isChoosing = 1;
        PICKER_ChooseFiles(screen->window, startscreen_FinishDialog);
        break;
    case ACTION_DIRECTORY:
        screen->isChoosing = 1;
        PICKER_ChooseDirectory(screen->window, startscreen_FinishDialog);
        break;
    case ACTION_DRIVES:
        startscreen_ReadDrives(screen);
        break;
    case ACTION_KEEP:
        startscreen_Keep(screen);
        break;
    case ACTION_CHECK:
        startscreen_Import(screen, NULL, 0);
        break;
    case ACTION_CANCEL:
        if (screen->import)
            IMPORT_Cancel(screen->import);
        break;
    case ACTION_DETAILS:
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, TITLE, screen->message, screen->window);
        break;
    case ACTION_UPDATE:
        UPDATE_OpenPage();
        break;
    case ACTION_MODE_FIXED:
    case ACTION_MODE_ORIGINAL:
        if (screen->fixes)
            *screen->fixes = action == ACTION_MODE_FIXED;
        screen->notice = NULL;
        break;
    case ACTION_PREV_PAGE:
        if (screen->fixPage > 0)
            screen->fixPage--;
        break;
    case ACTION_NEXT_PAGE:
        if (screen->fixPage + 1 < startscreen_FixPageCount())
            screen->fixPage++;
        break;
    case ACTION_HELP:
    case ACTION_BACK:
        screen->hovered = ACTION_NONE;
        screen->showsHelp = action == ACTION_HELP;
        screen->focused = screen->showsHelp ? ACTION_BACK : screen->page == PAGE_READY ? ACTION_PLAY : ACTION_NONE;
        break;
    case ACTION_QUIT:
        screen->result = ACTION_QUIT;
        break;
    case ACTION_PLAY:
        if (IMPORT_IsNeeded(screen->directory, screen->record))
            startscreen_Inspect(screen, 1);
        else
            screen->result = ACTION_PLAY;
        break;
    default:
        break;
    }
}

static void startscreen_AddButton(Screen *screen, Action action, const char *text, float x, float y, float w, float h)
{
    Button *button;

    if (screen->buttonCount >= MAX_BUTTONS)
        return;
    button = &screen->buttons[screen->buttonCount++];
    button->action = action;
    button->text = text;
    button->rect.x = x;
    button->rect.y = y;
    button->rect.w = w;
    button->rect.h = h;
}

static void startscreen_PlaceButtons(Screen *screen)
{
    screen->buttonCount = 0;
    if (screen->showsHelp) {
        startscreen_AddButton(screen, ACTION_BACK, "Tilbake", 612, BUTTON_TOP, 140, BUTTON_HEIGHT);
        return;
    }
    if (startscreen_HasSidebar(screen)) {
        /* Primary Play button is first so Enter starts the game quickly from overview tabs. */
        if (screen->import) {
            startscreen_AddButton(screen, ACTION_CANCEL, "Avbryt", 628, BUTTON_TOP, 140, BUTTON_HEIGHT);
            return;
        }
        if (!(screen->page == PAGE_CONTROLS && CONTROLS_IsWaiting(&screen->controls)))
            startscreen_AddButton(screen, ACTION_PLAY, "Spill", 628, BUTTON_TOP, 140, BUTTON_HEIGHT);

        /* Sidebar navigation items */
        startscreen_AddButton(screen, ACTION_NAV_PLAY, "Spill", 14, 124, 180, 42);
        startscreen_AddButton(screen, ACTION_NAV_FIXES, "Rettinger", 14, 172, 180, 42);
        startscreen_AddButton(screen, ACTION_NAV_CONTROLS, "Håndkontroll", 14, 220, 180, 42);
        if (screen->files)
            startscreen_AddButton(screen, ACTION_NAV_FILES, "Spillfiler", 14, 268, 180, 42);

        if (screen->page == PAGE_READY) {
            startscreen_AddButton(screen, ACTION_MODE_FIXED, "Forbedret", CONTENT_LEFT, 144, 256, 104);
            startscreen_AddButton(screen, ACTION_MODE_ORIGINAL, "Original", CONTENT_LEFT + 272, 144, 256, 104);
            if (!screen->notice && *screen->updateVersion)
                startscreen_AddButton(screen, ACTION_UPDATE, "Last ned", 644, 442, 112, 36);
        } else if (screen->page == PAGE_FIXES) {
            int pages = startscreen_FixPageCount();

            if (pages > 1 && screen->fixPage > 0)
                startscreen_AddButton(screen, ACTION_PREV_PAGE, "Forrige", 476, 466, 100, 36);
            if (pages > 1 && screen->fixPage + 1 < pages)
                startscreen_AddButton(screen, ACTION_NEXT_PAGE, "Neste", 668, 466, 100, 36);
        } else if (screen->page == PAGE_FILES) {
            startscreen_AddButton(screen, ACTION_CHECK, "Kontroller filer", 618, 114, 150, 38);
            startscreen_AddButton(screen, ACTION_DIRECTORY, "Velg mappe…", 260, 278, 148, 38);
            startscreen_AddButton(screen, ACTION_FILES, "Velg filer…", 418, 278, 140, 38);
            if (HAS_DRIVES)
                startscreen_AddButton(screen, ACTION_DRIVES, "Les fra CD", 568, 278, 140, 38);
            startscreen_AddButton(screen, ACTION_HELP, "Hjelp med spillfiler", CONTENT_LEFT, 362, 176, 38);
            if (screen->warning && screen->warning != screen->message && *screen->message)
                startscreen_AddButton(screen, ACTION_DETAILS, "Detaljer", 664, 362, 104, 38);
        }
        return;
    }

    /* Setup / Replace full-width shell */
    if (screen->import) {
        startscreen_AddButton(screen, ACTION_CANCEL, "Avbryt", 612, BUTTON_TOP, 140, BUTTON_HEIGHT);
        return;
    }
    if (screen->canRetry) {
        startscreen_AddButton(screen, ACTION_CHECK, "Kontroller på nytt", 562, BUTTON_TOP, 190, BUTTON_HEIGHT);
    } else {
        startscreen_AddButton(screen, ACTION_DIRECTORY, "Velg mappe…", 602, BUTTON_TOP, 150, BUTTON_HEIGHT);
        startscreen_AddButton(screen, ACTION_FILES, "Velg filer…", 452, BUTTON_TOP, 138, BUTTON_HEIGHT);
        if (HAS_DRIVES)
            startscreen_AddButton(screen, ACTION_DRIVES, "Les fra CD", 308, BUTTON_TOP, 132, BUTTON_HEIGHT);
    }
    if (screen->warning && screen->warning != screen->message && *screen->message)
        startscreen_AddButton(screen, ACTION_DETAILS, "Detaljer", 648, 396, 104, 36);
    if (screen->page == PAGE_REPLACE)
        startscreen_AddButton(screen, ACTION_KEEP, "Tilbake", SETUP_MARGIN, BUTTON_TOP, 112, BUTTON_HEIGHT);
    else
        startscreen_AddButton(screen, ACTION_HELP, "?", SETUP_MARGIN, BUTTON_TOP, 40, BUTTON_HEIGHT);
}

static void startscreen_Circle(float x, float y, float radius, SDL_Color color)
{
    CANVAS_Box(x - radius, y - radius, 2 * radius, 2 * radius, radius, color);
}

static int startscreen_IsNavAction(Action action)
{
    return action >= ACTION_NAV_PLAY && action <= ACTION_NAV_FILES;
}

static int startscreen_IsNavActive(const Screen *screen, Action action)
{
    return (action == ACTION_NAV_PLAY && screen->page == PAGE_READY)
        || (action == ACTION_NAV_FIXES && screen->page == PAGE_FIXES)
        || (action == ACTION_NAV_CONTROLS && screen->page == PAGE_CONTROLS)
        || (action == ACTION_NAV_FILES && screen->page == PAGE_FILES);
}

static void startscreen_DrawNavButton(const Screen *screen, const Button *button)
{
    SDL_FRect r = button->rect;
    int isActive = startscreen_IsNavActive(screen, button->action);
    int isHovered = !screen->isChoosing && screen->hovered == button->action;
    int isFocused = !screen->isChoosing && screen->focused == button->action;
    SDL_Color bg = isActive ? lightBlue : isHovered ? hoverBg : surfaceBg;
    SDL_Color fg = isActive ? darkBlue : ink;
    CanvasFont font = isActive ? CANVAS_BOLD : CANVAS_REGULAR;

    if (isFocused)
        CANVAS_Box(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 10, blue);
    if (isActive || isHovered || isFocused)
        CANVAS_Box(r.x, r.y, r.w, r.h, 8, bg);
    if (isActive)
        CANVAS_Box(r.x + 2, r.y + 9, 4, r.h - 18, 2, blue);
    CANVAS_Write(button->text, r.x + 16, r.y + (r.h - 15 * CANVAS_LINE_HEIGHT) / 2, font, 15, fg);
}

static void startscreen_DrawModeCard(const Screen *screen, const Button *button)
{
    SDL_FRect r = button->rect;
    int fixed = !screen->fixes || *screen->fixes;
    int isSelected = button->action == ACTION_MODE_FIXED ? fixed : !fixed;
    int isHovered = !screen->isChoosing && screen->hovered == button->action;
    int isFocused = !screen->isChoosing && screen->focused == button->action;
    SDL_Color edge = isSelected || isFocused ? blue : isHovered ? muted : divider;
    SDL_Color fill = isSelected ? lightBlue : isHovered ? surfaceBg : white;
    char summary[96];

    if (isFocused) {
        CANVAS_Box(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 12, blue);
        CANVAS_Box(r.x - 0.5f, r.y - 0.5f, r.w + 1, r.h + 1, 11, white);
    }
    CANVAS_Box(r.x, r.y, r.w, r.h, 10, edge);
    CANVAS_Box(r.x + (isSelected ? 2 : 1), r.y + (isSelected ? 2 : 1), r.w - (isSelected ? 4 : 2),
        r.h - (isSelected ? 4 : 2), isSelected ? 8 : 9, fill);

    /* Radio indicator in top-right corner */
    startscreen_Circle(r.x + r.w - 20, r.y + 22, 8, isSelected ? blue : border);
    startscreen_Circle(r.x + r.w - 20, r.y + 22, 6, isSelected ? blue : white);
    if (isSelected)
        startscreen_Circle(r.x + r.w - 20, r.y + 22, 3, white);

    CANVAS_Write(button->text, r.x + 16, r.y + 14, CANVAS_BOLD, 16, isSelected ? darkBlue : ink);
    if (button->action == ACTION_MODE_FIXED) {
        int count = FIXES_GetCount();

        SDL_snprintf(summary, sizeof(summary), "Spilles med %d %s av kjente feil fra originalen.", count,
            count == 1 ? "retting" : "rettinger");
        CANVAS_WriteLines(summary, r.x + 16, r.y + 44, r.w - 32, CANVAS_REGULAR, 13, muted);
    } else {
        CANVAS_WriteLines("Spilles slik originalen oppførte seg, med kjente feil.", r.x + 16, r.y + 44, r.w - 32,
            CANVAS_REGULAR, 13, muted);
    }
}

static void startscreen_DrawButton(const Screen *screen, const Button *button)
{
    SDL_FRect r = button->rect;
    int isPrimary = button->action == ACTION_PLAY
        || (!startscreen_HasSidebar(screen) && (button->action == ACTION_DIRECTORY || button->action == ACTION_CHECK));
    int isHovered = !screen->isChoosing && screen->hovered == button->action;
    int isPressed = !screen->isChoosing && screen->pressed == button->action && isHovered;
    int isFocused = !screen->isChoosing && screen->focused == button->action;
    int isRound = button->action == ACTION_HELP && r.w == r.h;
    float radius = isRound ? r.h / 2 : 7;
    SDL_Color fill = isPrimary ? (isPressed || isHovered ? darkBlue : blue)
                               : (isPressed          ? divider
                                         : isHovered ? surfaceBg
                                                     : white);
    SDL_Color edge = isPrimary ? fill : isHovered ? muted : border;
    CanvasFont font = isPrimary ? CANVAS_BOLD : CANVAS_REGULAR;
    float fontSize = button->action == ACTION_PLAY ? 15.0f : 14.0f;

    if (startscreen_IsNavAction(button->action)) {
        startscreen_DrawNavButton(screen, button);
        return;
    }
    if (button->action == ACTION_MODE_FIXED || button->action == ACTION_MODE_ORIGINAL) {
        startscreen_DrawModeCard(screen, button);
        return;
    }
    if (isFocused) {
        CANVAS_Box(r.x - 2.5f, r.y - 2.5f, r.w + 5, r.h + 5, radius + 2.5f, blue);
        CANVAS_Box(r.x - 1, r.y - 1, r.w + 2, r.h + 2, radius + 1, white);
    }
    CANVAS_Box(r.x, r.y, r.w, r.h, radius, edge);
    if (!isPrimary)
        CANVAS_Box(r.x + 1, r.y + 1, r.w - 2, r.h - 2, radius - 1, fill);
    CANVAS_Write(button->text, r.x + (r.w - CANVAS_GetTextWidth(button->text, font, fontSize)) / 2,
        r.y + (r.h - fontSize * CANVAS_LINE_HEIGHT) / 2, font, fontSize, isPrimary ? white : ink);
}

static void startscreen_DrawDiscs(const Screen *screen, float startX, float y)
{
    int i;

    if (screen->edition->discs == 2 && screen->page != PAGE_READY && screen->page != PAGE_FILES && !screen->installed[0]
        && !screen->installed[1])
        return;
    for (i = 0; i < screen->edition->discs; i++) {
        float x = startX + i * 190;
        int count = screen->installed[i];
        int complete = count == screen->total[i] && !screen->canRetry;
        char text[32];

        if (complete) {
            startscreen_Circle(x + 9, y + 10, 9, green);
            CANVAS_Line(x + 5, y + 10, x + 8, y + 13, 1.8f, white);
            CANVAS_Line(x + 8, y + 13, x + 13, y + 7, 1.8f, white);
            SDL_strlcpy(text, "Klar", sizeof(text));
        } else {
            startscreen_Circle(x + 9, y + 10, 9, border);
            startscreen_Circle(x + 9, y + 10, 7.5f, white);
            if (count) {
                startscreen_Circle(x + 9, y + 10, 4.5f, blue);
                SDL_snprintf(text, sizeof(text), "%d av %d", count, screen->total[i]);
            } else {
                SDL_strlcpy(text, "Mangler", sizeof(text));
            }
        }
        CANVAS_Write(screen->edition->discs == 1 ? "CD" : i ? "CD 2" : "CD 1", x + 26, y, CANVAS_BOLD, 14, ink);
        CANVAS_Write(text, x + 72, y, CANVAS_REGULAR, 14, muted);
    }
}

static void startscreen_DrawSidebar(const Screen *screen)
{
    const char *edition = screen->edition == &GAMEFILES_original ? "Vanlig utgave 2000" : "Gullutgave 2002";

    /* Extend sidebar tint smoothly to the left on widescreen displays. */
    CANVAS_Fill(-CANVAS_WIDTH, 0, CANVAS_WIDTH + SIDEBAR_WIDTH, CANVAS_HEIGHT, surfaceBg);
    CANVAS_Fill(SIDEBAR_WIDTH, 0, 1, CANVAS_HEIGHT, divider);
    CANVAS_DrawIcon(20, 26, 38);
    CANVAS_Write("Flåklypa", 68, 22, CANVAS_BOLD, 18, ink);
    CANVAS_Write("Grand Prix", 68, 46, CANVAS_REGULAR, 13, muted);
    CANVAS_Write(edition, 20, 78, CANVAS_REGULAR, 13, muted);
    CANVAS_Fill(16, 108, SIDEBAR_WIDTH - 32, 1, divider);
    CANVAS_Write(BRAND, 20, 560, CANVAS_REGULAR, 12, muted);
}

static void startscreen_DrawProgress(const Screen *screen, float x, float y, float width)
{
    float progress = screen->status.progress;
    char text[32];

    CANVAS_Write(screen->page == PAGE_FILES ? "Kontrollerer spillfilene" : "Gjør spillet klart", x, y, CANVAS_BOLD, 18,
        ink);
    SDL_snprintf(text, sizeof(text), "%d %%", (int)(progress * 100));
    CANVAS_Write(text, x + width - CANVAS_GetTextWidth(text, CANVAS_BOLD, 15), y + 3, CANVAS_BOLD, 15, ink);
    CANVAS_Box(x, y + 40, width, 10, 5, divider);
    if (progress > 0)
        CANVAS_Box(x, y + 40, width * progress, 10, 5, blue);
}

static void startscreen_DrawReadyPage(const Screen *screen)
{
    const char *edition = screen->edition == &GAMEFILES_original ? "Vanlig utgave fra 2000" : "Gullutgave fra 2002";
    char pads[256];

    CANVAS_Write("Klar til å spille", CONTENT_LEFT, 28, CANVAS_BOLD, 22, ink);
    CANVAS_Write(edition, CONTENT_LEFT, 62, CANVAS_REGULAR, 14, muted);
    CANVAS_Fill(CONTENT_LEFT, 94, CONTENT_WIDTH, 1, divider);

    CANVAS_Write("Spillmodus", CONTENT_LEFT, 114, CANVAS_BOLD, 15, ink);
    CANVAS_Write("Krasj- og lagringssikring er alltid på.", CONTENT_LEFT, 262, CANVAS_REGULAR, 13, muted);
    CANVAS_Fill(CONTENT_LEFT, 300, CONTENT_WIDTH, 1, divider);

    CANVAS_Write("Status", CONTENT_LEFT, 320, CANVAS_BOLD, 15, ink);
    startscreen_DrawDiscs(screen, CONTENT_LEFT, 354);
    CONTROLS_DescribeGamepads(pads, sizeof(pads), CONTENT_WIDTH, 14);
    CANVAS_Write(pads, CONTENT_LEFT, 394, CANVAS_REGULAR, 14, muted);

    if (screen->notice) {
        CANVAS_Box(CONTENT_LEFT, 438, CONTENT_WIDTH, 44, 8, lightBlue);
        CANVAS_Write(screen->notice, CONTENT_LEFT + 14, 450, CANVAS_REGULAR, 14, darkBlue);
    } else if (*screen->updateVersion) {
        char updateText[64];

        SDL_snprintf(updateText, sizeof(updateText), "Ny versjon %s er tilgjengelig.", screen->updateVersion);
        CANVAS_Box(CONTENT_LEFT, 434, CONTENT_WIDTH, 52, 8, lightBlue);
        CANVAS_Write(updateText, CONTENT_LEFT + 16, 450, CANVAS_BOLD, 14, darkBlue);
    }
}

static void startscreen_DrawFixesPage(const Screen *screen)
{
    int total = FIXES_GetCount();
    int pages = startscreen_FixPageCount();
    int start = screen->fixPage * FIXES_PER_PAGE;
    int end = SDL_min(start + FIXES_PER_PAGE, total);
    float y = 114;
    int i;

    CANVAS_Write("Rettinger utover originalen", CONTENT_LEFT, 28, CANVAS_BOLD, 22, ink);
    CANVAS_Write("Gjelder i forbedret modus. Krasj- og lagringssikring er alltid på.", CONTENT_LEFT, 62, CANVAS_REGULAR,
        14, muted);
    CANVAS_Fill(CONTENT_LEFT, 94, CONTENT_WIDTH, 1, divider);
    for (i = start; i < end; i++) {
        const GameFix *fix = FIXES_Get(i);
        float next;

        if (!fix)
            continue;
        CANVAS_Write(fix->area, CONTENT_LEFT, y, CANVAS_BOLD, 14, ink);
        next = CANVAS_WriteLines(fix->summary, CONTENT_LEFT + 172, y, CONTENT_WIDTH - 172, CANVAS_REGULAR, 14, muted);
        y = SDL_max(next, y + 14 * CANVAS_LINE_HEIGHT) + 14;
        if (i + 1 < end) {
            CANVAS_Fill(CONTENT_LEFT, y - 7, CONTENT_WIDTH, 1, surfaceBg);
        }
    }
    if (pages > 1) {
        char text[32];

        SDL_snprintf(text, sizeof(text), "Side %d av %d", screen->fixPage + 1, pages);
        CANVAS_Write(text, CONTENT_LEFT, 474, CANVAS_REGULAR, 13, muted);
    }
}

static void startscreen_DrawFilesPage(const Screen *screen)
{
    CANVAS_Write("Spillfiler", CONTENT_LEFT, 28, CANVAS_BOLD, 22, ink);
    CANVAS_Write("Kontroller eksisterende filer eller velg nye. Lagrede spill beholdes.", CONTENT_LEFT, 62,
        CANVAS_REGULAR, 14, muted);
    CANVAS_Fill(CONTENT_LEFT, 94, CONTENT_WIDTH, 1, divider);

    if (screen->import) {
        startscreen_DrawProgress(screen, CONTENT_LEFT, 160, CONTENT_WIDTH);
        return;
    }
    startscreen_DrawDiscs(screen, CONTENT_LEFT, 122);

    /* Action card for replacing game files */
    CANVAS_Box(CONTENT_LEFT, 176, CONTENT_WIDTH, 162, 10, screen->isDragging ? blue : divider);
    CANVAS_Box(CONTENT_LEFT + 1, 177, CONTENT_WIDTH - 2, 160, 9, screen->isDragging ? lightBlue : surfaceBg);
    CANVAS_Write("Bytt eller legg til spillfiler", CONTENT_LEFT + 20, 196, CANVAS_BOLD, 15, ink);
    CANVAS_WriteLines(screen->isChoosing ? "Venter på filvalg …" : DROP_HINT, CONTENT_LEFT + 20, 224,
        CONTENT_WIDTH - 40, CANVAS_REGULAR, 14, muted);

    if (screen->warning && !screen->isChoosing)
        CANVAS_WriteLines(screen->warning, CONTENT_LEFT, 420, CONTENT_WIDTH, CANVAS_REGULAR, 14, red);
}

static void startscreen_DrawFooterHint(const Screen *screen)
{
    const char *hint = NULL;
    Action action = screen->hovered ? screen->hovered : screen->focused;

    if (screen->page == PAGE_CONTROLS)
        return;
    if (action == ACTION_PLAY)
        hint = "Start spillet.";
    else if (action == ACTION_CHECK)
        hint = "Sjekk om spillfiler mangler eller er skadet.";
    else if (action == ACTION_FILES)
        hint = "Velg ISO, BIN/CUE, MDF/MDS, ZIP, 7z eller RAR.";
    else if (action == ACTION_DIRECTORY)
        hint = "Velg mappa med arkivet, CD-filene eller et installert spill.";
    else if (action == ACTION_DRIVES)
        hint = "Les direkte fra CD-stasjonen.";
    else if (action == ACTION_HELP)
        hint = "Vis hjelp med spillfiler (F1).";
    else if (action == ACTION_UPDATE)
        hint = "Åpner siste utgivelse på GitHub.";
    if (hint)
        CANVAS_WriteLines(hint, CONTENT_LEFT, 548, 370, CANVAS_REGULAR, 13, muted);
}

static void startscreen_DrawHelp(void)
{
    CANVAS_Write("Hvor finner jeg spillfilene?", SETUP_MARGIN, 36, CANVAS_BOLD, 24, ink);
    CANVAS_Write("Du trenger norsk utgave fra 2000 eller begge CD-ene fra Gullutgaven (2002).", SETUP_MARGIN, 74,
        CANVAS_REGULAR, 15, muted);
    CANVAS_Write("Sett av 650 MB for vanlig utgave eller 1,1 GB for Gullutgaven.", SETUP_MARGIN, 98, CANVAS_REGULAR, 15,
        muted);
    CANVAS_Fill(SETUP_MARGIN, 136, SETUP_WIDTH, 1, divider);

    CANVAS_Write("Velg mappe", SETUP_MARGIN, 166, CANVAS_BOLD, 15, ink);
    CANVAS_WriteLines("Velg mappa med CD-filene eller mappa der spillet allerede er installert.", SETUP_MARGIN + 150,
        166, SETUP_WIDTH - 150, CANVAS_REGULAR, 15, muted);

    CANVAS_Write("Velg filer", SETUP_MARGIN, 232, CANVAS_BOLD, 15, ink);
    CANVAS_WriteLines("Velg ISO, BIN/CUE, IMG/CCD, MDF/MDS eller NRG. ZIP, 7z og RAR åpnes direkte.",
        SETUP_MARGIN + 150, 232, SETUP_WIDTH - 150, CANVAS_REGULAR, 15, muted);

    if (HAS_DRIVES) {
        CANVAS_Write("Les fra CD", SETUP_MARGIN, 298, CANVAS_BOLD, 15, ink);
        CANVAS_WriteLines("Sett inn og les én plate om gangen.", SETUP_MARGIN + 150, 298, SETUP_WIDTH - 150,
            CANVAS_REGULAR, 15, muted);
    } else {
        CANVAS_Write("Android", SETUP_MARGIN, 298, CANVAS_BOLD, 15, ink);
        CANVAS_WriteLines(
            "Kopier spillfilene til en egen mappe på telefonen eller nettbrettet først. Android lar ikke apper velge "
            "selve Nedlastinger-mappa.",
            SETUP_MARGIN + 150, 298, SETUP_WIDTH - 150, CANVAS_REGULAR, 15, muted);
    }
}

static void startscreen_DrawSetup(const Screen *screen)
{
    const char *title = "Legg til spillfilene";
    const char *hint = DROP_HINT;
    const char *subtitle = "Vanlig utgave fra 2000 eller Gullutgave fra 2002";

    if (screen->edition->discs == 1 || screen->installed[0] || screen->installed[1])
        subtitle = screen->edition == &GAMEFILES_original ? "Vanlig utgave fra 2000" : "Gullutgave fra 2002";

    CANVAS_DrawIcon(SETUP_MARGIN, 34, 48);
    CANVAS_Write(TITLE, SETUP_MARGIN + 64, 32, CANVAS_BOLD, 24, ink);
    CANVAS_Write(subtitle, SETUP_MARGIN + 64, 66, CANVAS_REGULAR, 14, muted);
    CANVAS_Write(BRAND, CANVAS_WIDTH - SETUP_MARGIN - CANVAS_GetTextWidth(BRAND, CANVAS_REGULAR, 13), 40,
        CANVAS_REGULAR, 13, muted);
    CANVAS_Fill(SETUP_MARGIN, 108, SETUP_WIDTH, 1, divider);

    if (screen->import) {
        startscreen_DrawProgress(screen, SETUP_MARGIN, 200, SETUP_WIDTH);
        return;
    }

    if (screen->canRetry) {
        title = "Spillfilene må kontrolleres.";
        hint = "Velg «Kontroller på nytt» for å fortsette.";
    } else if (screen->edition->discs == 2
        && (screen->installed[0] == screen->total[0] || screen->installed[1] == screen->total[1])) {
        title = screen->installed[0] == screen->total[0] ? "Legg til CD 2." : "Legg til CD 1.";
        hint = "Du trenger bare å gjøre dette én gang.";
    }
    if (screen->page == PAGE_REPLACE && !screen->canRetry) {
        if (!screen->installed[0] && !screen->installed[1])
            title = "Velg nye spillfiler.";
        hint = "Du beholder de gamle filene til alle de nye er kontrollert.";
    }
    if (screen->isChoosing)
        hint = "Venter på filvalg …";
    else if (screen->warning)
        hint = screen->warning;
    else if (screen->page == PAGE_INSTALL && screen->status.state == IMPORT_CANCELLED)
        hint = "Avbrutt. Du kan fortsette der du slapp.";

    CANVAS_Write(title, SETUP_MARGIN, 152, CANVAS_BOLD, 20, ink);
    CANVAS_WriteLines(hint, SETUP_MARGIN, 188, SETUP_WIDTH, CANVAS_REGULAR, 15,
        screen->warning && !screen->isChoosing ? red : muted);
    startscreen_DrawDiscs(screen, SETUP_MARGIN, 286);
}

static void startscreen_Draw(Screen *screen)
{
    int i;

    if (!CANVAS_Begin(screen->renderer, screen->isDragging && !startscreen_HasSidebar(screen) ? lightBlue : white))
        return;

    if (startscreen_HasSidebar(screen)) {
        startscreen_DrawSidebar(screen);
        CANVAS_Fill(SIDEBAR_WIDTH + 1, FOOTER, 2 * CANVAS_WIDTH, CANVAS_HEIGHT - FOOTER, surfaceBg);
        CANVAS_Fill(SIDEBAR_WIDTH + 1, FOOTER, 2 * CANVAS_WIDTH, 1, divider);
        if (screen->page == PAGE_READY)
            startscreen_DrawReadyPage(screen);
        else if (screen->page == PAGE_FIXES)
            startscreen_DrawFixesPage(screen);
        else if (screen->page == PAGE_CONTROLS)
            CONTROLS_Draw(&screen->controls);
        else if (screen->page == PAGE_FILES)
            startscreen_DrawFilesPage(screen);
        startscreen_DrawFooterHint(screen);
    } else {
        CANVAS_Fill(-CANVAS_WIDTH, FOOTER, 3 * CANVAS_WIDTH, CANVAS_HEIGHT - FOOTER, surfaceBg);
        CANVAS_Fill(-CANVAS_WIDTH, FOOTER, 3 * CANVAS_WIDTH, 1, divider);
        if (screen->showsHelp)
            startscreen_DrawHelp();
        else
            startscreen_DrawSetup(screen);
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
    int i;

    if (!screen->buttonCount)
        return;
    for (i = 0; i < screen->buttonCount; i++) {
        if (screen->buttons[i].action == screen->focused) {
            screen->focused = screen->buttons[(i + step + screen->buttonCount) % screen->buttonCount].action;
            return;
        }
    }
    screen->focused = screen->buttons[0].action;
}

static void startscreen_PressKey(Screen *screen, const SDL_KeyboardEvent *event)
{
    if (event->repeat)
        return;
    switch (event->key) {
    case SDLK_F1:
        if (!screen->import && !screen->showsHelp)
            startscreen_Act(screen, ACTION_HELP);
        break;
    case SDLK_TAB:
        startscreen_MoveFocus(screen, event->mod & SDL_KMOD_SHIFT ? -1 : 1);
        break;
    case SDLK_LEFT:
    case SDLK_UP:
        startscreen_MoveFocus(screen, -1);
        break;
    case SDLK_RIGHT:
    case SDLK_DOWN:
        startscreen_MoveFocus(screen, 1);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        if (!screen->focused && !screen->import && screen->buttonCount) {
            startscreen_Act(screen, screen->buttons[0].action);
            break;
        }
        startscreen_Act(screen, screen->focused);
        break;
    case SDLK_SPACE:
        startscreen_Act(screen, screen->focused);
        break;
    case SDLK_ESCAPE:
    case SDLK_AC_BACK:
        startscreen_Act(screen,
            screen->showsHelp                  ? ACTION_BACK
                : screen->import               ? ACTION_CANCEL
                : screen->page == PAGE_REPLACE ? ACTION_KEEP
                : screen->page == PAGE_FIXES || screen->page == PAGE_CONTROLS || screen->page == PAGE_FILES
                ? ACTION_NAV_PLAY
                : ACTION_QUIT);
        break;
    }
}

static void startscreen_HandleEvent(Screen *screen, const SDL_Event *event)
{
    GAMEPAD_HandleEvent(event);
    if (event->type == updateEvent) {
        UPDATE_GetVersion(screen->updateVersion, sizeof(screen->updateVersion));
        return;
    }
    if (event->type == selectionEvent) {
        Selection *selection = event->user.data1;

        screen->isChoosing = 0;
        if (!event->user.code)
            startscreen_Complain(screen, NO_PICKER_HINT);
        startscreen_UseSelection(screen, selection);
        SDL_free(selection);
        return;
    }
    if (screen->page == PAGE_CONTROLS && !screen->showsHelp && !screen->import
        && CONTROLS_HandleEvent(&screen->controls, screen->renderer, event))
        return;
    switch (event->type) {
    case SDL_EVENT_QUIT:
        startscreen_Act(screen, ACTION_QUIT);
        break;
    case SDL_EVENT_DROP_BEGIN:
        screen->isDragging = startscreen_CanChoose(screen);
        break;
    case SDL_EVENT_DROP_FILE:
        startscreen_AddPath(&screen->dropped, event->drop.data);
        break;
    case SDL_EVENT_DROP_COMPLETE:
        screen->isDragging = 0;
        startscreen_UseSelection(screen, &screen->dropped);
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        screen->hovered = ACTION_NONE;
        break;
    case SDL_EVENT_MOUSE_MOTION:
        screen->hovered = startscreen_FindButton(screen, event->motion.x, event->motion.y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event->button.button != SDL_BUTTON_LEFT || screen->isChoosing)
            break;
        screen->focused = ACTION_NONE;
        screen->pressed = startscreen_FindButton(screen, event->button.x, event->button.y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event->button.button != SDL_BUTTON_LEFT)
            break;
        if (!screen->isChoosing && screen->pressed == startscreen_FindButton(screen, event->button.x, event->button.y))
            startscreen_Act(screen, screen->pressed);
        if (event->button.which == SDL_TOUCH_MOUSEID)
            screen->hovered = ACTION_NONE;
        screen->pressed = ACTION_NONE;
        break;
    case SDL_EVENT_KEY_DOWN:
        if (!screen->isChoosing)
            startscreen_PressKey(screen, &event->key);
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (!screen->isChoosing) {
            int input = GAMEPAD_GetPressed(event);
            SDL_Keycode code = input == GAMEPAD_NONE ? SDLK_UNKNOWN : GAMEPAD_GetMenuKey(input);

            if (code != SDLK_UNKNOWN) {
                SDL_KeyboardEvent key;

                SDL_zero(key);
                key.key = code;
                startscreen_PressKey(screen, &key);
            }
        }
        break;
    }
}

static void startscreen_Run(Screen *screen)
{
    SDL_Event event;

    startscreen_PlaceButtons(screen);
    while (!screen->result) {
        startscreen_Draw(screen);
        if (SDL_WaitEventTimeout(&event, screen->import ? WORKING_DELAY : -1)) {
            do {
                startscreen_HandleEvent(screen, &event);
                startscreen_PlaceButtons(screen);
            } while (!screen->result && SDL_PollEvent(&event));
        }
        if (screen->import && !screen->result) {
            startscreen_FollowImport(screen);
            startscreen_PlaceButtons(screen);
        }
    }
}

int STARTSCREEN_Show(SDL_Window *window, SDL_Renderer *renderer, const char *directory, const char *record,
    Replacement *files, int hasScene, int *fixes)
{
    static Screen screen;
    SDL_RendererLogicalPresentation presentation;
    int width, height, windowWidth, windowHeight;
    float density, scale;
    int verified = !IMPORT_IsNeeded(directory, record);

    SDL_zero(screen);
    if (verified && (!files || hasScene)) {
        /* A scene can ask for input before the first game frame, for example to choose a puzzle. */
        if (hasScene)
            SDL_ShowWindow(window);
        return 1;
    }
    if (!CANVAS_Open())
        return -1;
    if (!selectionEvent)
        selectionEvent = SDL_RegisterEvents(1);
    if (!updateEvent)
        updateEvent = SDL_RegisterEvents(1);
    screen.window = window;
    screen.renderer = renderer;
    screen.directory = directory;
    screen.record = record;
    screen.files = files;
    screen.fixes = fixes;
    CONTROLS_Init(&screen.controls);
    UPDATE_Start(updateEvent);
    UPDATE_GetVersion(screen.updateVersion, sizeof(screen.updateVersion));
    SDL_GetRenderLogicalPresentation(renderer, &width, &height, &presentation);
    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_GetWindowSize(window, &windowWidth, &windowHeight);
    density = SDL_GetWindowPixelDensity(window);
    scale = density > 0 ? SDL_max(1.0f, SDL_GetWindowDisplayScale(window) / density) : 1.0f;
    SDL_SetWindowResizable(window, false);
    SDL_SetWindowSize(window, (int)SDL_roundf(CANVAS_WIDTH * scale), (int)SDL_roundf(CANVAS_HEIGHT * scale));
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_SetWindowTitle(window, TITLE);
    /* Some OpenGL drivers resize the back buffer on the first swap. */
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderClear(renderer);
    SDL_RenderPresent(renderer);
    SDL_ShowWindow(window);
    if (verified)
        startscreen_Ready(&screen, NULL);
    else
        startscreen_Inspect(&screen, !files || hasScene);
    startscreen_Run(&screen);
    UPDATE_Stop();
    if (screen.import) {
        IMPORT_Cancel(screen.import);
        IMPORT_Close(screen.import);
    }
    if (screen.page == PAGE_REPLACE)
        REPLACEMENT_Discard(files);
    startscreen_ClearSelection(&screen.dropped);
    CANVAS_Close();
    SDL_SetWindowResizable(window, true);
    SDL_SetWindowSize(window, windowWidth, windowHeight);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_SetRenderLogicalPresentation(renderer, width, height, presentation);
    return screen.result == ACTION_PLAY;
}
