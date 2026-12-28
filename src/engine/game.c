#include "engine/game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/cheat.h"
#include "engine/config.h"
#include "engine/crypt.h"
#include "engine/debug.h"
#include "engine/event.h"
#include "engine/fixes.h"
#include "engine/imgupdt.h"
#include "engine/joystick.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/print.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "gui/dialog.h"
#include "gui/label.h"
#include "gui/subtitle.h"
#include "menus/tournament.h"
#include "platform/host.h"
#include "racing/race.h"

#define VERSION "1.03"
#define BUILD_DATE "May 10 2010"
#define TIME_AWARD_SECONDS (3 * 60 * 60)
#define KEY_SIZE 16

char GAME_raceKey[KEY_SIZE];
char GAME_letterSortKey[KEY_SIZE];
char GAME_buildACarKey[KEY_SIZE];
char GAME_activityKey[KEY_SIZE];
char GAME_animSeqKey[KEY_SIZE];
char GAME_unusedKey[KEY_SIZE];
char GAME_sceneIndexKey[KEY_SIZE];
char GAME_mountainKey[KEY_SIZE];
int GAME_isOriginal;

static int pauseCount = 1;
static int swapSize = 128000000;
static int swapFileSize = 5000000;
static int loginTime = -1;
static Scene *currentScene;
static void *instance;
static void *window;
static int active;
static Package *commonPackage;
static Package *scenePackage;
static int inProgress;

static int game_AbortSubgame(void);
static char *game_GetTitle(Scene *scene);
static void game_CloseCommon(void);
static int game_InitSound(void);
static int game_HandleEvent(Event *event);
static void game_KeyPress(int key);
static void game_CaptureLost(void);
static void game_Tick(void);
static Package *game_OpenPackage(char *name);
static int game_LoadPackage(char *name);
static void game_ClosePackages(void);

void *GAME_GetWindow(void)
{
    return window;
}

static int game_GetVisitTime(char *name)
{
    Visit visit;

    memset(&visit, 0, sizeof(visit));
    PROFILE_GetVisit(name, &visit);
    return visit.time;
}

char *GAME_GetLastVisited(SceneType type, int *time)
{
    char *name;
    int latest = -1;
    int i;

    for (i = 0; i < GAME_sceneCount; i++) {
        Scene *scene = GAME_scenes[i];

        if (scene->type == type) {
            int visited = game_GetVisitTime(scene->name);

            if (latest < visited) {
                name = scene->name;
                latest = visited;
            }
        }
    }
    if (time)
        *time = latest;
    return name;
}

void GAME_ShowLoading(void)
{
    Rect textRect = {13, 9, 106, 27};
    Rect rect;
    SurfaceDesc desc;
    Surface *surface;
    int width, height;

    MUSIC_Pause();
    surface = DRAW_LoadBitmap(PATH_Format("%s/common/bitmap/loading.bmp", PATH_resources), 2);
    WINDRAW_SetColorKey(surface, WINDRAW_GetPixel(surface, 0, 0));
    DRAW_PrintInRect(surface, &textRect, ALIGN_CENTER | ALIGN_MIDDLE, DRAW_GetFont(), 0,
        LANGUAGE_GetText("gamec:LOADING"));
    DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
    width = desc.width;
    height = desc.height;
    DRAW_GetSurfaceDesc(surface, &desc);
    RECT_Make(&rect, width - desc.width - 5, height - desc.height - 5, desc.width, desc.height);
    WINDRAW_Blt(WINDRAW_GetBackBuffer(), rect.left, rect.top, surface, NULL, 4);
    WINDRAW_Flip();
    WINDRAW_DestroySurface(surface);
    DRAW_Invalidate(rect.left, rect.top, rect.right, rect.bottom);
}

void GAME_GoBack(void)
{
    Scene *parent;
    int data = 0;

    if (!currentScene)
        return;
    parent = GAME_FindScene(currentScene->parent);
    if (!parent)
        return;
    switch (parent->type) {
    case SCENE_STORY:
        data = 1;
        break;
    default:
        break;
    }
    GAME_SetScene(currentScene->parent, data);
}

Scene *GAME_FindScene(char *name)
{
    int i;

    if (name) {
        for (i = 0; i < GAME_sceneCount; i++) {
            Scene *scene = GAME_scenes[i];

            if (!_strcmpi(scene->name, name))
                return scene;
        }
        DEBUG_Warning("GAME_FindScene: Scene '%s' not found", name);
    }
    return NULL;
}

void GAME_StartScene(char *name, intptr_t data)
{
    Scene *scene = GAME_FindScene(name);

    if (scene) {
        if (scene->flags & SCENE_SHOWS_LOADING)
            GAME_ShowLoading();
        GAME_EndScene();
        currentScene = scene;
        HOST_SetScene(currentScene->name);
        game_LoadPackage(name);
        SCENE_Begin(currentScene);
        MOUSE_SetAutoHide(currentScene->flags & SCENE_HIDES_CURSOR);
        PROFILE_AddVisit(name);
        MUSIC_LoadSceneVolumes();
        EVENT_SetScene(currentScene);
        EVENT_BeginScene(data);
    }
}

void GAME_EndScene(void)
{
    if (currentScene) {
        HOST_SetScene(NULL);
        EVENT_EndScene();
        SCENE_End();
        currentScene = NULL;
    }
}

void GAME_SetScene(char *name, intptr_t data)
{
    if (!game_AbortSubgame())
        GAME_StartScene(name, data);
}

static int game_AbortSubgame(void)
{
    int answer;

    if (!FIXES_IsEnabled(FIX_TOURNAMENT_SETUP) && (!currentScene || currentScene->type != SCENE_SUBGAME))
        return 0;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ConfirmAbort();
        return 1;
    }
    if (!currentScene || currentScene->type != SCENE_SUBGAME || !inProgress)
        return 0;
    answer = MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("gamec:SUBGAMEABORT"),
        MSGDLG_YES | MSGDLG_NO);
    inProgress = answer != MSGDLG_YES;
    return inProgress;
}

char *GAME_GetSceneTitle(char *name)
{
    return game_GetTitle(GAME_FindScene(name));
}

static char *game_GetTitle(Scene *scene)
{
    if (!scene)
        return LANGUAGE_GetText("gamec:SCENENOTFOUND");
    if (scene->type == SCENE_OLD)
        return LANGUAGE_GetText("gamec:OLDSCENE");
    if (!scene->title)
        return LANGUAGE_GetText("gamec:NOTAVAILABLE");
    return LANGUAGE_GetText(scene->title);
}

char *GAME_GetTitle(void)
{
    return game_GetTitle(currentScene);
}

static void game_InitCheatCodes(void)
{
    char prefix[12];

    CRYPT_Xor("a8dn=z", ".h71dJ", prefix);
    sprintf(GAME_raceKey, "%s%d", prefix, 1);
    sprintf(GAME_letterSortKey, "%s%d", prefix, 2);
    sprintf(GAME_buildACarKey, "%s%d", prefix, 3);
    sprintf(GAME_activityKey, "%s%d", prefix, 4);
    sprintf(GAME_animSeqKey, "%s%d", prefix, 5);
    sprintf(GAME_unusedKey, "%s%d", prefix, 6);
    sprintf(GAME_sceneIndexKey, "%s%d", prefix, 7);
    sprintf(GAME_mountainKey, "%s%d", prefix, 8);
}

void GAME_LoadLanguage(void)
{
    LANGUAGE_Unload();
    game_CloseCommon();
    LANGUAGE_Load();
    SetWindowText(window, LANGUAGE_GetText("main:NAME"));
}

static void game_CloseCommon(void)
{
    if (commonPackage) {
        PACKAGE_Close(commonPackage);
        commonPackage = NULL;
    }
}

int GAME_Init(void *gameInstance, void *gameWindow)
{
    instance = gameInstance;
    window = gameWindow;
    PATH_Init();
    DEBUG_Init();
    game_InitCheatCodes();
    GAME_LoadLanguage();
    CONFIG_GetInt("Swapsize max", &swapSize);
    CONFIG_GetInt("Swapfile max", &swapFileSize);
    JOYSTICK_Init(gameInstance, gameWindow);
    DRAW_Init(gameWindow, SCENE_WIDTH, SCENE_HEIGHT);
    game_InitSound();
    PLAYER_Init(SOUND_GetDevice());
    EVENT_Init();
    SCENE_Init();
    LABEL_Init();
    SUBTITLE_Init();
    CHEAT_Init();
    return 1;
}

static int game_InitSound(void)
{
    int rate, bits, volume;

    bits = 16;
    rate = 22050;
    volume = 100;
    if (!SOUND_Init()) {
        DEBUG_Warning("game_InitSound: SOUND_Init failed");
        return 0;
    }
    CONFIG_GetInt("Sound Bits", &bits);
    CONFIG_GetInt("Sound Rate", &rate);
    SOUND_SetFormat(bits, rate);
    CONFIG_GetInt("Sound Volume", &volume);
    SOUND_SetMasterVolume(-volume);
    return 1;
}

int GAME_Start(char *name)
{
    GAME_SetScene(name, 0);
    GAME_DrawFrame();
    HANDLER_Add(-100, game_HandleEvent);
    return 1;
}

int GAME_DrawFrame(void)
{
    SOUND_Update();
    MUSIC_Update();
    EVENT_Tick();
    if (!GAME_IsPaused())
        SCENE_Update();
    SCENE_Draw();
    EVENT_FrameDrawn();
    WINDRAW_Flip();
    return 1;
}

void GAME_Quit(void)
{
    PostMessage(window, WM_CLOSE, 0, 0);
}

void GAME_Exit(void)
{
    MUSIC_Stop();
    GAME_EndScene();
    game_ClosePackages();
    JOYSTICK_Exit();
    PROFILE_Exit();
    DIALOG_Exit();
    WINDRAW_Exit();
    SOUND_Exit();
    DEBUG_Exit();
    PLAYER_Exit();
    LANGUAGE_Unload();
    HANDLER_Remove(-100, game_HandleEvent);
}

int GAME_Run(void)
{
    MSG message;

    if (PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE)) {
        if (message.message == WM_QUIT)
            return 0;
        GetMessage(&message, NULL, 0, 0);
        TranslateMessage(&message);
        DispatchMessage(&message);
        return 1;
    }
    if (GAME_IsActive() && DRAW_IsReady())
        return GAME_DrawFrame();
    WaitMessage();
    return 1;
}

int GAME_IsActive(void)
{
    return active;
}

int GAME_IsPaused(void)
{
    return pauseCount > 0;
}

void GAME_Pause(int paused)
{
    if (paused) {
        if (!pauseCount)
            EVENT_StopTime();
        pauseCount++;
    } else {
        if (!--pauseCount)
            EVENT_StartTime();
    }
}

void GAME_SetActive(int isActive)
{
    active = isActive;
    GAME_Pause(!isActive);
}

static int game_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_DIALOG_OPEN:
        game_CaptureLost();
        break;
    case EVENT_TICK:
        game_Tick();
        break;
    case EVENT_KEY_PRESS:
        game_KeyPress(event->position);
        break;
    }
    return 0;
}

static void game_KeyPress(int key)
{
    char text[1024];

    CHEAT_EnterChar(key);
    switch (key) {
    case VK_F1:
        HELP_Show();
        break;
    case VK_F2:
        PRINT_SaveScreenshot();
        break;
    case VK_F5:
        DRAW_Invalidate(0, 0, SCENE_WIDTH, SCENE_HEIGHT);
        break;
    case VK_F8:
        sprintf(text, LANGUAGE_GetText("gamec:VERSIONMESSAGE"), BUILD_DATE, VERSION);
        MSGDLG_Show(LANGUAGE_GetText("gamec:VERSION"), text, MSGDLG_OK);
        break;
    case 'P':
        MSGDLG_Show(LANGUAGE_GetText("gamec:PAUSE"), LANGUAGE_GetText("gamec:PAUSEMESSAGE"), MSGDLG_OK);
        break;
    case VK_ESCAPE:
        GAME_GoBack();
        break;
    case VK_TAB:
        GAME_SetScene("sceneindex", 0);
        break;
    }
}

static void game_CaptureLost(void)
{
    Point mouse;

    if (EVENT_IsDragging()) {
        EVENT_GetMousePosition(&mouse.x, &mouse.y);
        EVENT_MouseUp(mouse.x, mouse.y);
    }
}

static void game_Tick(void)
{
    int awarded;

    if (GAME_IsPaused()) {
        GAME_Pause(0);
        DEBUG_Log("GAME: frame_tick: Received frametick yet remained paused!");
    }
    if (!inProgress && loginTime >= 0 && time(NULL) - loginTime >= TIME_AWARD_SECONDS) {
        awarded = 0;
        PROFILE_GetData("timeaward", 0, &awarded, sizeof(awarded));
        if (!awarded) {
            awarded = 1;
            PROFILE_SetData("timeaward", 0, &awarded, sizeof(awarded));
            AWARDDLG_Show(0, LANGUAGE_GetText("gamec:TIME_TITLE"), LANGUAGE_GetText("gamec:TIME_DESC"), 1, 0);
        }
        loginTime = -1;
    }
}

File *GAME_OpenFile(char *path)
{
    char packageName[1024];
    char fullPath[1024];
    char packagePath[1024];
    char *start, *end, *name;
    Package *package;
    File *file;

    memset(packageName, 0, sizeof(packageName));
    PATH_Normalize(fullPath, path);
    start = fullPath + strlen(PATH_resources) + 1;
    end = strchr(start, '\\');
    strncpy(packageName, start, end - start);
    strcat(packageName, ".bin");
    name = end + 1;
    if (!_strcmpi(packageName, "COMMON.BIN")) {
        if (!commonPackage) {
            commonPackage = game_OpenPackage("common");
            if (!commonPackage) {
                DEBUG_Warning("GAME_OpenFile(%s):\nFailed to open package %s", path, packagePath);
                return NULL;
            }
        }
        package = commonPackage;
    } else {
        package = scenePackage;
    }
    file = PACKAGE_OpenFile(package, name);
    if (!file) {
        if (PATH_IsPacked()) {
            DEBUG_Warning("GAME_OpenFile(%s):\nFailed to open file in package %s", path, fullPath);
            return NULL;
        }
        DEBUG_Warning("GAME_OpenFile(%s):\nFailed to open file", path);
        return NULL;
    }
    return file;
}

static Package *game_OpenPackage(char *name)
{
    char code[8];
    char path[1024];
    Package *package = NULL;
    int unpacked = !PATH_IsPacked();
    int i, count;

    if (GAME_isOriginal)
        return PACKAGE_Open(NULL, PATH_resources, name, unpacked);
    LANGUAGE_GetCode(code);
    for (i = PATH_GetUpdateCount(); i > 0; i--) {
        sprintf(path, "%s%d\\%s", PATH_languages, i, PATH_language);
        package = PACKAGE_Open(package, path, name, unpacked);
        sprintf(path, "%s%d", PATH_resources, i);
        package = PACKAGE_Open(package, path, name, unpacked);
    }
    PATH_Join(path, PATH_languages, PATH_language);
    package = PACKAGE_Open(package, path, name, unpacked);
    count = 0;
    if (package)
        count = package->directoryCount;
    package = PACKAGE_Open(package, PATH_resources, name, unpacked);
    if (!package || count == package->directoryCount)
        package = PACKAGE_Open(package, PATH_cdResources, name, unpacked);
    return package;
}

static int game_LoadPackage(char *name)
{
    if (scenePackage) {
        PACKAGE_Close(scenePackage);
        scenePackage = NULL;
    }
    scenePackage = game_OpenPackage(name);
    if (!scenePackage) {
        DEBUG_Error(LANGUAGE_GetText("gamec:PACKNOTFOUND"), name);
        return 0;
    }
    return 1;
}

static void game_ClosePackages(void)
{
    if (scenePackage) {
        PACKAGE_Close(scenePackage);
        scenePackage = NULL;
    }
    game_CloseCommon();
}

void GAME_Login(char *name)
{
    Profile profile;

    PROFILE_Load(name);
    MUSIC_LoadSettings();
    PROFILE_Find(name, &profile, 1);
    loginTime = time(NULL);
}

void GAME_SetInProgress(int isInProgress)
{
    HOST_SetInProgress(isInProgress);
    inProgress = isInProgress;
}

void GAME_VisitSubgames(void)
{
    int i;

    for (i = 0; i < GAME_sceneCount; i++) {
        if (GAME_scenes[i]->type == SCENE_SUBGAME)
            PROFILE_AddVisit(GAME_scenes[i]->name);
    }
    PROFILE_AddVisit(currentScene->name);
}

void GAME_VisitStoryPages(void)
{
    int i;

    for (i = 0; i < GAME_sceneCount; i++) {
        if (GAME_scenes[i]->type == SCENE_STORY)
            PROFILE_AddVisit(GAME_scenes[i]->name);
    }
    PROFILE_AddVisit(currentScene->name);
}

void GAME_VisitActivities(void)
{
    int i;

    for (i = 0; i < GAME_sceneCount; i++) {
        if (GAME_scenes[i]->type == SCENE_ACTIVITY)
            PROFILE_AddVisit(GAME_scenes[i]->name);
    }
    PROFILE_AddVisit(currentScene->name);
}

void GAME_VisitAll(void)
{
    GAME_VisitSubgames();
    GAME_VisitStoryPages();
    GAME_VisitActivities();
}

int GAME_GetLowestLevel(void)
{
    int lowest = 0x7fffffff;
    int i;

    for (i = 0; i < GAME_sceneCount; i++) {
        Scene *scene = GAME_scenes[i];

        if (scene->type == SCENE_SUBGAME) {
            HiscoreTable table;

            memset(&table, 0, sizeof(table));
            HISCORE_Get(scene->name, &table, NULL, NULL, 0);
            lowest = MIN(lowest, table.level);
        }
    }
    return lowest;
}

int GAME_CopyFile(char *source, char *dest)
{
    File *file;
    FILE *output;
    void *buffer;
    int size;

    file = GAME_OpenFile(source);
    if (!file)
        return 0;
    output = fopen(dest, "wb");
    if (!output) {
        FILE_Close(file);
        return 0;
    }
    size = FILE_GetSize(file);
    buffer = malloc(size);
    if (FILE_Read(buffer, size, 1, file) != 1) {
        free(buffer);
        fclose(output);
        FILE_Close(file);
        return 0;
    }
    if (fwrite(buffer, size, 1, output) != 1) {
        free(buffer);
        fclose(output);
        FILE_Close(file);
        return 0;
    }
    free(buffer);
    fclose(output);
    FILE_Close(file);
    return 1;
}
