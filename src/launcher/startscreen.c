#include "launcher/startscreen.h"

#include "engine/fixes.h"
#include "launcher/canvas.h"
#include "launcher/controls.h"
#include "launcher/drives.h"
#include "launcher/gamefiles.h"
#include "launcher/import.h"
#include "launcher/picker.h"
#include "platform/gamepad.h"

#define TITLE "Flåklypa Grand Prix"
#define MESSAGE_SIZE 5120
#define MAX_BUTTONS 8
#define MAX_PATHS 256
#define WORKING_DELAY 50
#define DISCS 2
#define FIXES_PER_PAGE 3
#define MARGIN 32
#define INNER_WIDTH (CANVAS_WIDTH - 2 * MARGIN)
#define FOOTER 253
#define BUTTON_TOP 275
#define BUTTON_HEIGHT 36

#ifdef SDL_PLATFORM_ANDROID
#define HAS_DRIVES 0
#define DROP_HINT \
    "«Velg filer» åpner RAR, ZIP, 7z og CD-filer. «Velg mappe» trenger en egen mappe, ikke selve Nedlastinger."
#define NO_PICKER_HINT "Filvelgeren kunne ikke åpnes. Sjekk at appen Filer er slått på."
#else
#define HAS_DRIVES 1
#define DROP_HINT "Dra inn mappa, arkivet eller CD-filene."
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
    PAGE_FILES,
    PAGE_REPLACE,
    PAGE_FIXES
} Page;

typedef enum {
    ACTION_NONE,
    ACTION_FILES,
    ACTION_DIRECTORY,
    ACTION_DRIVES,
    ACTION_CANCEL,
    ACTION_CHECK,
    ACTION_MANAGE,
    ACTION_CONTROLS,
    ACTION_KEEP,
    ACTION_PLAY,
    ACTION_MODE_FIXED,
    ACTION_MODE_ORIGINAL,
    ACTION_FIXES,
    ACTION_PREV_PAGE,
    ACTION_NEXT_PAGE,
    ACTION_HELP,
    ACTION_BACK,
    ACTION_DETAILS,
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
    Action result;
} Screen;

static const SDL_Color white = {255, 255, 255, 255};
static const SDL_Color ink = {23, 26, 29, 255};
static const SDL_Color muted = {80, 88, 93, 255};
static const SDL_Color divider = {223, 226, 230, 255};
static const SDL_Color footer = {245, 246, 247, 255};
static const SDL_Color border = {183, 189, 195, 255};
static const SDL_Color blue = {36, 104, 200, 255};
static const SDL_Color darkBlue = {24, 81, 165, 255};
static const SDL_Color lightBlue = {229, 240, 255, 255};
static const SDL_Color green = {43, 128, 82, 255};
static const SDL_Color red = {173, 46, 32, 255};

static Uint32 selectionEvent;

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
    return screen->files && screen->page != PAGE_READY && screen->page != PAGE_FIXES && !screen->isChoosing
        && !screen->showsHelp && !screen->import;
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

    if (status->state == IMPORT_CANCELLED)
        return NULL;
    if (status->state == IMPORT_NOT_SAVED)
        return "Kunne ikke lagre. Sjekk ledig plass og skrivetilgang.";
    if (CANVAS_GetTextWidth(screen->message, CANVAS_REGULAR, 14) > INNER_WIDTH * 1.7f)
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

static void startscreen_Act(Screen *screen, Action action)
{
    switch (action) {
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
    case ACTION_MANAGE:
        screen->page = PAGE_FILES;
        screen->hovered = ACTION_NONE;
        screen->focused = ACTION_NONE;
        screen->notice = NULL;
        break;
    case ACTION_CONTROLS:
        if (!CONTROLS_Show(screen->renderer))
            screen->result = ACTION_QUIT;
        screen->hovered = ACTION_NONE;
        screen->focused = ACTION_CONTROLS;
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
    case ACTION_MODE_FIXED:
    case ACTION_MODE_ORIGINAL:
        if (screen->fixes)
            *screen->fixes = action == ACTION_MODE_FIXED;
        screen->notice = NULL;
        break;
    case ACTION_FIXES:
        screen->page = PAGE_FIXES;
        screen->fixPage = 0;
        screen->hovered = ACTION_NONE;
        screen->focused = ACTION_BACK;
        break;
    case ACTION_PREV_PAGE:
        if (screen->fixPage > 0)
            screen->fixPage--;
        if (screen->fixPage == 0 && screen->focused == ACTION_PREV_PAGE)
            screen->focused = startscreen_FixPageCount() > 1 ? ACTION_NEXT_PAGE : ACTION_BACK;
        break;
    case ACTION_NEXT_PAGE:
        if (screen->fixPage + 1 < startscreen_FixPageCount())
            screen->fixPage++;
        if (screen->fixPage + 1 >= startscreen_FixPageCount() && screen->focused == ACTION_NEXT_PAGE)
            screen->focused = screen->fixPage > 0 ? ACTION_PREV_PAGE : ACTION_BACK;
        break;
    case ACTION_HELP:
    case ACTION_BACK:
        screen->hovered = ACTION_NONE;
        if (action == ACTION_BACK && !screen->showsHelp && screen->page == PAGE_FIXES) {
            screen->page = PAGE_READY;
            screen->focused = ACTION_PLAY;
        } else {
            screen->showsHelp = action == ACTION_HELP;
            screen->focused = screen->showsHelp ? ACTION_BACK : screen->page == PAGE_READY ? ACTION_PLAY : ACTION_NONE;
        }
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
    Button *button = &screen->buttons[screen->buttonCount++];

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
        startscreen_AddButton(screen, ACTION_BACK, "Tilbake", 389, BUTTON_TOP, 131, BUTTON_HEIGHT);
        return;
    }
    if (screen->import) {
        startscreen_AddButton(screen, ACTION_CANCEL, "Avbryt", 389, BUTTON_TOP, 131, BUTTON_HEIGHT);
        return;
    }
    if (screen->page == PAGE_FIXES) {
        int pages = startscreen_FixPageCount();

        startscreen_AddButton(screen, ACTION_BACK, "Tilbake", 389, BUTTON_TOP, 131, BUTTON_HEIGHT);
        if (pages > 1 && screen->fixPage + 1 < pages)
            startscreen_AddButton(screen, ACTION_NEXT_PAGE, "Neste", 220, BUTTON_TOP, 78, BUTTON_HEIGHT);
        if (pages > 1 && screen->fixPage > 0)
            startscreen_AddButton(screen, ACTION_PREV_PAGE, "Forrige", 128, BUTTON_TOP, 84, BUTTON_HEIGHT);
        return;
    }
    if (screen->page == PAGE_READY) {
        startscreen_AddButton(screen, ACTION_PLAY, "Spill", 389, BUTTON_TOP, 131, BUTTON_HEIGHT);
        if (screen->files)
            startscreen_AddButton(screen, ACTION_MANAGE, "Spillfiler…", 260, BUTTON_TOP, 119, BUTTON_HEIGHT);
        startscreen_AddButton(screen, ACTION_CONTROLS, "Kontroll…", MARGIN, BUTTON_TOP, 114, BUTTON_HEIGHT);
        startscreen_AddButton(screen, ACTION_FIXES, "Se rettinger…", 394, 114, 126, 34);
        startscreen_AddButton(screen, ACTION_MODE_ORIGINAL, "Original", MARGIN + 116, 114, 96, 34);
        startscreen_AddButton(screen, ACTION_MODE_FIXED, "Forbedret", MARGIN, 114, 108, 34);
        return;
    }
    if (screen->canRetry) {
        startscreen_AddButton(screen, ACTION_CHECK, "Kontroller på nytt", 350, BUTTON_TOP, 170, BUTTON_HEIGHT);
    } else {
        startscreen_AddButton(screen, ACTION_DIRECTORY, "Velg mappe…", 389, BUTTON_TOP, 131, BUTTON_HEIGHT);
        startscreen_AddButton(screen, ACTION_FILES, "Velg filer…", 260, BUTTON_TOP, 119, BUTTON_HEIGHT);
        if (HAS_DRIVES)
            startscreen_AddButton(screen, ACTION_DRIVES, "Les fra CD", 140, BUTTON_TOP, 110, BUTTON_HEIGHT);
    }
    if (screen->warning && screen->warning != screen->message && *screen->message)
        startscreen_AddButton(screen, ACTION_DETAILS, "Detaljer", 432, 190, 88, 32);
    else if (screen->page == PAGE_FILES)
        startscreen_AddButton(screen, ACTION_CHECK, "Kontroller", 402, 190, 118, 32);
    if (screen->page == PAGE_FILES || screen->page == PAGE_REPLACE)
        startscreen_AddButton(screen, ACTION_KEEP, "Tilbake", MARGIN, BUTTON_TOP, 94, BUTTON_HEIGHT);
    else
        startscreen_AddButton(screen, ACTION_HELP, "?", 24, BUTTON_TOP, 36, BUTTON_HEIGHT);
}

static void startscreen_Circle(float x, float y, float radius, SDL_Color color)
{
    CANVAS_Box(x - radius, y - radius, 2 * radius, 2 * radius, radius, color);
}

static void startscreen_DrawButton(const Screen *screen, const Button *button)
{
    const SDL_FRect *r = &button->rect;
    int help = button->action == ACTION_HELP;
    int primary = button->action == ACTION_DIRECTORY || button->action == ACTION_PLAY
        || (button->action == ACTION_CHECK && screen->page != PAGE_FILES);
    int isMode = button->action == ACTION_MODE_FIXED || button->action == ACTION_MODE_ORIGINAL;
    int selected = isMode && screen->fixes
        && ((button->action == ACTION_MODE_FIXED && *screen->fixes)
            || (button->action == ACTION_MODE_ORIGINAL && !*screen->fixes));
    int focused = screen->focused == button->action && !screen->isChoosing;
    int hover = screen->hovered == button->action && !screen->isChoosing;
    int pressed = screen->pressed == button->action && hover;
    SDL_Color text = primary ? white : selected ? darkBlue : isMode && !hover ? muted : ink;
    SDL_Color fill = primary ? hover ? darkBlue : blue : selected || hover ? lightBlue : white;
    CanvasFont font = primary || help || selected ? CANVAS_BOLD : CANVAS_REGULAR;
    float x = r->x + r->w / 2;
    float y = r->y + r->h / 2;

    if (help) {
        startscreen_Circle(x, y, 12, hover || focused ? blue : border);
        startscreen_Circle(x, y, focused ? 10 : 11, fill);
    } else {
        if (focused) {
            CANVAS_Box(r->x - 3, r->y - 3, r->w + 6, r->h + 6, 9, blue);
            CANVAS_Box(r->x - 1, r->y - 1, r->w + 2, r->h + 2, 7, white);
        }
        if (primary) {
            CANVAS_Box(r->x, r->y, r->w, r->h, 6, fill);
        } else if (selected) {
            CANVAS_Box(r->x, r->y, r->w, r->h, 6, blue);
            CANVAS_Box(r->x + 1.5f, r->y + 1.5f, r->w - 3, r->h - 3, 4.5f, fill);
        } else {
            CANVAS_Box(r->x, r->y, r->w, r->h, 6, hover ? blue : border);
            CANVAS_Box(r->x + 1, r->y + 1, r->w - 2, r->h - 2, 5, fill);
        }
    }
    CANVAS_Write(button->text, x - CANVAS_GetTextWidth(button->text, font, 14) / 2,
        y - 14 * CANVAS_LINE_HEIGHT / 2 + pressed, font, 14, text);
}

static void startscreen_DrawHeader(const Screen *screen)
{
    const char *edition = screen->edition == &GAMEFILES_original ? "Vanlig utgave fra 2000" : "Gullutgave fra 2002";

    if ((screen->page == PAGE_INSTALL || screen->page == PAGE_REPLACE) && !screen->installed[0]
        && !screen->installed[1])
        edition = "Vanlig utgave fra 2000 eller Gullutgave fra 2002";
    CANVAS_DrawIcon(30, 30, 46);
    CANVAS_Write(TITLE, 91, 28, CANVAS_BOLD, 21, ink);
    CANVAS_Write(BRAND, CANVAS_WIDTH - MARGIN - CANVAS_GetTextWidth(BRAND, CANVAS_REGULAR, 12), 34, CANVAS_REGULAR, 12,
        muted);
    CANVAS_Write(edition, 91, 57, CANVAS_REGULAR, 14, muted);
    CANVAS_Fill(MARGIN, 99, INNER_WIDTH, 1, divider);
}

static void startscreen_DrawDiscs(const Screen *screen)
{
    int i;

    if ((screen->page == PAGE_INSTALL || screen->page == PAGE_REPLACE) && !screen->installed[0]
        && !screen->installed[1])
        return;
    for (i = 0; i < screen->edition->discs; i++) {
        int x = 42 + i * 168;
        int count = screen->installed[i];
        int complete = count == screen->total[i] && !screen->canRetry;
        char text[32];

        if (complete) {
            startscreen_Circle(x, 206, 8, green);
            CANVAS_Line(x - 4, 206, x - 1, 209, 1.8f, white);
            CANVAS_Line(x - 1, 209, x + 4, 203, 1.8f, white);
            SDL_strlcpy(text, "Klar", sizeof(text));
        } else {
            startscreen_Circle(x, 206, 8, border);
            startscreen_Circle(x, 206, 6.5f, white);
            if (count) {
                startscreen_Circle(x, 206, 4, blue);
                SDL_snprintf(text, sizeof(text), "%d av %d", count, screen->total[i]);
            } else {
                SDL_strlcpy(text, "Mangler", sizeof(text));
            }
        }
        CANVAS_Write(screen->edition->discs == 1 ? "CD" : i ? "CD 2" : "CD 1", x + 17, 196, CANVAS_BOLD, 14, ink);
        CANVAS_Write(text, x + 63, 196, CANVAS_REGULAR, 14, muted);
    }
}

static void startscreen_DrawHelp(void)
{
    CANVAS_Write("Hvor finner jeg spillfilene?", MARGIN, 23, CANVAS_BOLD, 20, ink);
    CANVAS_Write("Du trenger norsk utgave fra 2000 eller begge CD-ene fra 2002.", MARGIN, 56, CANVAS_REGULAR, 14,
        muted);
    CANVAS_Write("Sett av 650 MB for vanlig utgave eller 1,1 GB for Gullutgaven.", MARGIN, 77, CANVAS_REGULAR, 14,
        muted);
    CANVAS_Write("Velg mappe", MARGIN, 111, CANVAS_BOLD, 14, ink);
    CANVAS_WriteLines("Velg mappa med CD-filene eller mappa der spillet er installert.", 146, 111,
        CANVAS_WIDTH - 146 - MARGIN, CANVAS_REGULAR, 14, muted);
    CANVAS_Write("Velg filer", MARGIN, 160, CANVAS_BOLD, 14, ink);
    CANVAS_WriteLines("Velg ISO, BIN/CUE, IMG/CCD, MDF/MDS eller NRG. ZIP, 7z og RAR kan åpnes direkte.", 146, 160,
        CANVAS_WIDTH - 146 - MARGIN, CANVAS_REGULAR, 14, muted);
    if (HAS_DRIVES) {
        CANVAS_Write("Les fra CD", MARGIN, 206, CANVAS_BOLD, 14, ink);
        CANVAS_Write("Sett inn og les én plate om gangen.", 146, 206, CANVAS_REGULAR, 14, muted);
    } else {
        CANVAS_Write("Android", MARGIN, 206, CANVAS_BOLD, 14, ink);
        CANVAS_WriteLines("Kopier spillfilene til telefonen eller nettbrettet først, for eksempel med USB-kabel.", 146,
            206, CANVAS_WIDTH - 146 - MARGIN, CANVAS_REGULAR, 14, muted);
    }
}

static void startscreen_DrawFixes(const Screen *screen)
{
    int total = FIXES_GetCount();
    int pages = startscreen_FixPageCount();
    int start = screen->fixPage * FIXES_PER_PAGE;
    int end = SDL_min(start + FIXES_PER_PAGE, total);
    float y = 94;
    int i;

    CANVAS_Write("Rettinger utover originalen", MARGIN, 23, CANVAS_BOLD, 20, ink);
    CANVAS_Write("Gjelder i forbedret modus. Krasj- og lagringssikring er alltid på.", MARGIN, 53, CANVAS_REGULAR, 13,
        muted);
    CANVAS_Fill(MARGIN, 80, INNER_WIDTH, 1, divider);
    for (i = start; i < end; i++) {
        const GameFix *fix = FIXES_Get(i);
        float next;

        if (!fix)
            continue;
        CANVAS_Write(fix->area, MARGIN, y, CANVAS_BOLD, 13, ink);
        next = CANVAS_WriteLines(fix->summary, 186, y, CANVAS_WIDTH - 186 - MARGIN, CANVAS_REGULAR, 13, muted);
        y = SDL_max(next, y + 13 * CANVAS_LINE_HEIGHT) + 12;
    }
    if (pages > 1) {
        char text[32];

        SDL_snprintf(text, sizeof(text), "Side %d av %d", screen->fixPage + 1, pages);
        CANVAS_Write(text, MARGIN, 284, CANVAS_REGULAR, 13, muted);
    }
}

static void startscreen_DrawProgress(const Screen *screen)
{
    float progress = screen->status.progress;
    char text[32];

    CANVAS_Write(screen->page == PAGE_FILES ? "Kontrollerer spillfilene" : "Gjør spillet klart", MARGIN, 143,
        CANVAS_BOLD, 17, ink);
    SDL_snprintf(text, sizeof(text), "%d %%", (int)(progress * 100));
    CANVAS_Write(text, CANVAS_WIDTH - MARGIN - CANVAS_GetTextWidth(text, CANVAS_BOLD, 14), 146, CANVAS_BOLD, 14, ink);
    CANVAS_Box(MARGIN, 181, INNER_WIDTH, 8, 4, divider);
    if (progress > 0)
        CANVAS_Box(MARGIN, 181, INNER_WIDTH * progress, 8, 4, blue);
}

static void startscreen_DrawStatus(const Screen *screen)
{
    const char *title = "Legg til spillfilene";
    const char *hint = DROP_HINT;
    char modeText[128];
    Action action = screen->hovered ? screen->hovered : screen->focused;

    if (screen->page == PAGE_READY) {
        int count = FIXES_GetCount();
        int fixed = !screen->fixes || *screen->fixes;

        if (screen->notice) {
            hint = screen->notice;
        } else if (action == ACTION_MANAGE) {
            hint = "Kontroller spillfilene eller velg nye.";
        } else if (action == ACTION_CONTROLS) {
            hint = "Tilpass knapper for håndkontroll.";
        } else if (action == ACTION_FIXES) {
            hint = "Vis alle feilrettinger utover originalen.";
        } else if (action == ACTION_MODE_FIXED) {
            hint = "Spilles med rettinger av kjente feil fra originalen.";
        } else if (action == ACTION_MODE_ORIGINAL) {
            hint = "Spilles slik originalen oppførte seg, med kjente feil.";
        } else if (fixed) {
            SDL_snprintf(modeText, sizeof(modeText), "Forbedret modus: %d %s utover originalen.", count,
                count == 1 ? "retting" : "rettinger");
            hint = modeText;
        } else {
            hint = "Original modus: spilles slik originalen oppførte seg.";
        }
        CANVAS_WriteLines(hint, MARGIN, 158, INNER_WIDTH, CANVAS_REGULAR, 14, muted);
        return;
    }
    if (screen->page == PAGE_FILES) {
        title = screen->warning ? "Ingen filer ble byttet." : "Spillfiler";
        hint = "Velg nye filer for å bytte. Lagrede spill beholdes.";
    } else if (screen->canRetry) {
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
    else if (action == ACTION_MANAGE)
        hint = "Kontroller spillfilene eller velg nye.";
    else if (action == ACTION_CHECK && screen->page == PAGE_FILES)
        hint = "Sjekk om spillfiler mangler eller er skadet.";
    else if (action == ACTION_FILES)
        hint = "Velg CD-filer, ZIP, 7z eller RAR. Du kan velge flere filer samtidig.";
    else if (action == ACTION_DIRECTORY)
        hint = "Velg mappa med arkivet, CD-filene eller et installert spill.";
    else if (action == ACTION_DRIVES)
        hint = "Sett inn én plate om gangen.";
    else if (action == ACTION_HELP)
        hint = "Hjelp med spillfiler (F1)";
    else if (screen->page == PAGE_INSTALL && screen->status.state == IMPORT_CANCELLED)
        hint = "Avbrutt. Du kan fortsette der du slapp.";
    CANVAS_Write(title, MARGIN, 121, CANVAS_BOLD, 17, ink);
    if (hint)
        CANVAS_WriteLines(hint, MARGIN, 148, INNER_WIDTH, CANVAS_REGULAR, 14,
            screen->warning && !screen->isChoosing ? red : muted);
}

static void startscreen_Draw(Screen *screen)
{
    int i;

    if (!CANVAS_Begin(screen->renderer, white))
        return;
    CANVAS_Fill(-CANVAS_WIDTH, FOOTER, 3 * CANVAS_WIDTH, CANVAS_HEIGHT, footer);
    CANVAS_Fill(-CANVAS_WIDTH, FOOTER, 3 * CANVAS_WIDTH, 1, divider);
    if (screen->showsHelp) {
        startscreen_DrawHelp();
    } else if (screen->page == PAGE_FIXES) {
        startscreen_DrawFixes(screen);
    } else {
        startscreen_DrawHeader(screen);
        if (screen->import)
            startscreen_DrawProgress(screen);
        else if (screen->isDragging) {
            CANVAS_Box(MARGIN, 114, INNER_WIDTH, 64, 6, lightBlue);
            CANVAS_Write("Slipp mappa eller filene her", MARGIN + 16, 134, CANVAS_BOLD, 17, blue);
        } else
            startscreen_DrawStatus(screen);
        if (!screen->import)
            startscreen_DrawDiscs(screen);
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
    if (event->repeat && event->key != SDLK_TAB)
        return;
    screen->hovered = ACTION_NONE;
    switch (event->key) {
    case SDLK_F1:
        if (!screen->import)
            startscreen_Act(screen, screen->showsHelp ? ACTION_BACK : ACTION_HELP);
        break;
    case SDLK_TAB:
        startscreen_MoveFocus(screen, event->mod & SDL_KMOD_SHIFT ? -1 : 1);
        break;
    case SDLK_LEFT:
    case SDLK_DOWN:
        startscreen_MoveFocus(screen, 1);
        break;
    case SDLK_RIGHT:
    case SDLK_UP:
        startscreen_MoveFocus(screen, -1);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        if (!screen->focused && !screen->import) {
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
            (screen->showsHelp || screen->page == PAGE_FIXES)                  ? ACTION_BACK
                : screen->import                                               ? ACTION_CANCEL
                : (screen->page == PAGE_FILES || screen->page == PAGE_REPLACE) ? ACTION_KEEP
                                                                               : ACTION_QUIT);
        break;
    }
}

static void startscreen_HandleEvent(Screen *screen, const SDL_Event *event)
{
    GAMEPAD_HandleEvent(event);
    if (event->type == selectionEvent) {
        Selection *selection = event->user.data1;

        screen->isChoosing = 0;
        if (!event->user.code)
            startscreen_Complain(screen, NO_PICKER_HINT);
        startscreen_UseSelection(screen, selection);
        SDL_free(selection);
        return;
    }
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
    screen.window = window;
    screen.renderer = renderer;
    screen.directory = directory;
    screen.record = record;
    screen.files = files;
    screen.fixes = fixes;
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
    if (screen.import) {
        IMPORT_Cancel(screen.import);
        IMPORT_Close(screen.import);
    }
    if (screen.page == PAGE_REPLACE)
        REPLACEMENT_Discard(files);
    startscreen_ClearSelection(&screen.dropped);
    if (screen.result == ACTION_PLAY) {
        SDL_SetWindowResizable(window, true);
        SDL_SetWindowSize(window, windowWidth, windowHeight);
        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    SDL_SetRenderLogicalPresentation(renderer, width, height, presentation);
    CANVAS_Close();
    return screen.result == ACTION_PLAY;
}
