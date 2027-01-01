#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "engine/fixes.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "launcher/gamefiles.h"
#include "launcher/import.h"
#include "launcher/instance.h"
#include "launcher/profiles.h"
#include "launcher/replacement.h"
#include "launcher/settings.h"
#include "launcher/startscreen.h"
#include "platform/files.h"
#include "platform/gamepad.h"
#include "platform/host.h"
#include "platform/registry.h"
#ifdef FLAKLYPA_TOUCH
#include "platform/touch.h"
#endif
#include "platform/window.h"
#include "platform/windows.h"

#define DIRECTORY_NAME "flaklypa"
#define TITLE "Flåklypa Grand Prix"
#define PATH_SIZE 4096
#define TEXT_SIZE 1024
#define SW_SHOWNORMAL 1
#define POLL_DELAY 50
#define DIALOG_OBSERVER_PRIORITY 200

/* Observes modal dialog lifecycle without modifying dialog.c or msgdlg.c. */
static int main_ObserveDialog(Event *event)
{
    if (event->type == EVENT_DIALOG_OPEN)
        HOST_SetDialog(1);
    else if (event->type == EVENT_DIALOG_CLOSE)
        HOST_SetDialog(0);
    return 0;
}

typedef enum {
    MODE_SAVED,
    MODE_ORIGINAL,
    MODE_FIXES
} RunMode;

typedef struct {
    const char *user;
    const char *game;
    const char *scene;
    const char *const *imports;
    int importCount;
    RunMode mode;
} Options;

static void main_SetDefaults(void)
{
    REGISTRY_SetText("Resource Path", FILES_GAME_DRIVE);
    REGISTRY_SetText("Data Path", FILES_USER_DRIVE);
    REGISTRY_SetNumber("Packed", 1);
    REGISTRY_SetNumber("SysMem", 0);
    REGISTRY_SetNumber("Windowed", 0);
    REGISTRY_SetNumber("Swapsize max", 128000000);
    REGISTRY_SetNumber("Swapfile max", 5000000);
    REGISTRY_SetNumber("Sound Bits", 16);
    REGISTRY_SetNumber("Sound Rate", 22050);
    REGISTRY_SetNumber("Sound Volume", 0);
    REGISTRY_SetNumber("Debug Dialogs", 0);
    REGISTRY_SetNumber("Debug Log", 1);
    REGISTRY_SetText("Log File", FILES_USER_DRIVE "\\log.txt");
}

static int main_ReadOptions(Options *options, int argc, char *argv[])
{
    int i;

    SDL_memset(options, 0, sizeof(*options));
    options->scene = "";
    for (i = 1; i < argc; i++) {
        if (!SDL_strcmp(argv[i], "--data") || !SDL_strcmp(argv[i], "--game")) {
            const char **path = !SDL_strcmp(argv[i], "--data") ? &options->user : &options->game;

            if (*path || i + 1 == argc || !*argv[i + 1] || !SDL_strncmp(argv[i + 1], "--", 2))
                return 0;
            *path = argv[++i];
        } else if (!SDL_strcmp(argv[i], "--original") || !SDL_strcmp(argv[i], "--fixes")) {
            if (options->mode)
                return 0;
            options->mode = !SDL_strcmp(argv[i], "--fixes") ? MODE_FIXES : MODE_ORIGINAL;
        } else if (!SDL_strcmp(argv[i], "--import")) {
            if (options->game || *options->scene || options->mode)
                return 0;
            options->imports = (const char *const *)&argv[i + 1];
            options->importCount = argc - i - 1;
            for (i++; i < argc; i++) {
                if (!*argv[i] || !SDL_strncmp(argv[i], "--", 2))
                    return 0;
            }
            return 1;
        } else {
            if (*options->scene || SDL_strlen(argv[i]) >= MAX_PATH || !GAME_FindScene(argv[i]))
                return 0;
            options->scene = argv[i];
        }
    }
    return 1;
}

/* Imports the files without a window. */
static int main_Import(const Options *options, const char *directory, const char *record)
{
    Import *import;
    ImportStatus status;
    char text[TEXT_SIZE];

    if (!IMPORT_IsNeeded(directory, record)) {
        SDL_Log("Alle spillfilene er på plass.");
        return 0;
    }
    import = IMPORT_Start(options->imports, options->importCount, directory, record);
    if (!import) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Kunne ikke starte importen. (%s)", SDL_GetError());
        return 1;
    }
    do {
        SDL_Delay(POLL_DELAY);
        IMPORT_GetStatus(import, &status);
    } while (status.state < IMPORT_DONE);
    IMPORT_Close(import);
    IMPORT_Describe(&status, directory, text, sizeof(text));
    SDL_Log("%s", text);
    return !IMPORT_IsReady(&status);
}

static int main_CreateUserDirectories(const char *user)
{
    static const char *const names[] = {"Profiles", "Layouts", "ScreenShot"};
    char path[PATH_SIZE];
    int i;

    for (i = 0; i < (int)SDL_arraysize(names); i++) {
        SDL_snprintf(path, sizeof(path), "%s/%s", user, names[i]);
        if (!SDL_CreateDirectory(path))
            return 0;
    }
    return 1;
}

static int main_FindDirectories(const Options *options, char user[PATH_SIZE], char game[PATH_SIZE])
{
    char *standard = options->user ? NULL : SDL_GetPrefPath(NULL, DIRECTORY_NAME);

    if (!options->user && !standard)
        return 0;
    if (SDL_strlcpy(user, options->user ? options->user : standard, PATH_SIZE) >= PATH_SIZE - MAX_PATH
        || (options->game && SDL_strlen(options->game) >= PATH_SIZE - MAX_PATH)) {
        SDL_free(standard);
        return SDL_SetError("Stien er for lang. Velg en mappe nærmere roten av disken.");
    }
    SDL_free(standard);
    if (!main_CreateUserDirectories(user))
        return 0;
    if (options->game)
        SDL_strlcpy(game, options->game, PATH_SIZE);
    else
        SDL_snprintf(game, PATH_SIZE, "%s/game", user);
    return 1;
}

static int main_Fail(const char *text, int dialog)
{
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", text);
    if (dialog)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, text, NULL);
    return 1;
}

static void main_Warn(const char *text)
{
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, TITLE, text, NULL);
}

static int main_CheckProfiles(const char *user)
{
    char directory[PATH_SIZE];
    char text[TEXT_SIZE];

    SDL_snprintf(directory, sizeof(directory), "%s/Profiles", user);
    if (!PROFILES_Check(directory, text, sizeof(text)))
        return main_Fail(text, 1);
    if (*text)
        main_Warn(text);
    return 0;
}

/* Scores and visits must only count activities present in this edition. */
static void main_SelectScenes(const GameEdition *edition)
{
    int i;
    int count = 0;

    for (i = 0; i < GAME_sceneCount; i++) {
        char path[GAMEFILES_PATH_SIZE];

        SDL_snprintf(path, sizeof(path), "Data/%s.bin", GAME_scenes[i]->name);
        if (GAMEFILES_Find(edition, path))
            GAME_scenes[count++] = GAME_scenes[i];
    }
    GAME_sceneCount = count;
}

static int main_Play(const Options *options, const char *user, const char *game, const char *record,
    const char *settingsPath, Replacement *files)
{
    char text[TEXT_SIZE];
    char profileRoot[PATH_SIZE];
    LauncherSettings settings;
    int fixes;
    int before;
    int ready;
    int missing = options->game ? GAMEFILES_CountMissing(GAMEFILES_GetEdition(game), game, 0) : 0;

    if (missing) {
        SDL_snprintf(text, sizeof(text), "%d av spillfilene mangler i %s.", missing, game);
        return main_Fail(text, 1);
    }
    SETTINGS_Load(settingsPath, &settings);
    fixes = options->mode ? options->mode == MODE_FIXES : settings.fixes;
    before = fixes;
    if (!WINDOW_Open()) {
        SDL_snprintf(text, sizeof(text), "Vinduet kunne ikke åpnes. (%s)", SDL_GetError());
        return main_Fail(text, 1);
    }
    {
        char gamepadPath[PATH_SIZE];

        SDL_snprintf(gamepadPath, sizeof(gamepadPath), "%s/gamepad.txt", user);
        GAMEPAD_Open(gamepadPath);
    }
#ifdef FLAKLYPA_TOUCH
    {
        char touchPath[PATH_SIZE];

        SDL_snprintf(touchPath, sizeof(touchPath), "%s/touch.txt", user);
        TOUCH_Open(touchPath);
    }
#endif
    ready = STARTSCREEN_Show(WINDOW_Get(), WINDOW_GetRenderer(), game, record, files, *options->scene != 0, &fixes);
    if (fixes != before) {
        settings.fixes = fixes;
        if (!SETTINGS_Save(settingsPath, &settings))
            main_Warn("Kunne ikke lagre spillmodusen. Velg spillmodus på nytt neste gang.");
    }
    if (ready < 0)
        return main_Fail("Kunne ikke vise startvinduet.", 1);
    if (!ready)
        return 0;
    FIXES_SetEnabled(fixes);
    if (GAMEFILES_GetEdition(game) == &GAMEFILES_original) {
        GAME_isOriginal = 1;
        main_SelectScenes(&GAMEFILES_original);
        if (*options->scene && !GAME_FindScene((char *)options->scene))
            return main_Fail("Denne aktiviteten er ikke med i utgaven fra 2000.", 1);
        SDL_snprintf(profileRoot, sizeof(profileRoot), "%s/2000", user);
        if (!main_CreateUserDirectories(profileRoot))
            return main_Fail(SDL_GetError(), 1);
        user = profileRoot;
    }
    if (main_CheckProfiles(user))
        return 1;
    FILES_SetDirectories(game, user);
    main_SetDefaults();
    HANDLER_Add(DIALOG_OBSERVER_PRIORITY, main_ObserveDialog);
    return WinMain(NULL, NULL, (char *)options->scene, SW_SHOWNORMAL);
}

int main(int argc, char *argv[])
{
    Options options;
    Replacement files;
    char user[PATH_SIZE];
    char game[PATH_SIZE];
    char record[PATH_SIZE];
    char settingsPath[PATH_SIZE];
    char text[TEXT_SIZE];
    int result;

    if (!main_ReadOptions(&options, argc, argv))
        return main_Fail("Bruk flaklypa-native [--data mappe] [--game mappe] [--original | --fixes] [scene] eller "
                         "flaklypa-native [--data mappe] --import [kilder ...]",
            0);
    if (!main_FindDirectories(&options, user, game)) {
        SDL_snprintf(text, sizeof(text), "Mappa for spillet kunne ikke lages. (%s)", SDL_GetError());
        return main_Fail(text, !options.imports);
    }
    if (!INSTANCE_Lock(user))
        return main_Fail(SDL_GetError(), !options.imports);
    if (!options.game && !REPLACEMENT_Recover(&files, game))
        return main_Fail(SDL_GetError(), !options.imports);
    SDL_snprintf(record, sizeof(record), "%s/checked.txt", user);
    SDL_snprintf(settingsPath, sizeof(settingsPath), "%s/settings.txt", user);
    if (options.imports)
        return main_Import(&options, game, record);
    result = main_Play(&options, user, game, record, settingsPath, options.game ? NULL : &files);
    GAMEPAD_Close();
#ifdef FLAKLYPA_TOUCH
    TOUCH_Close();
#endif
    WINDOW_Close();
    SDL_Quit();
    return result;
}
