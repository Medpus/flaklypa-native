#include "menus/menu.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/calendar.h"
#include "dialogs/editbox.h"
#include "dialogs/help.h"
#include "dialogs/inputdlg.h"
#include "dialogs/msgdlg.h"
#include "dialogs/sounddlg.h"
#include "engine/bitfont.h"
#include "engine/cheat.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/profile.h"
#include "engine/protect.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/subtitle.h"
#include "gui/tooltip.h"
#include "menus/birthday.h"

#define NAME_BUFFER_SIZE PROFILE_NAME_SIZE

#define BUTTON_Z 10
#define IDLE_DELAY 5000
#define SPECIFIC_DELAY 30000
#define RACE_PARTS_NEEDED 8
#define BUILD_DATA_SIZE 5
#define BUILD_PARTS 1

enum {
    AMP_LOW,
    AMP_MEDIUM,
    AMP_HIGH
};

enum {
    HOTSPOT_HELP = 1,
    HOTSPOT_EXIT,
    HOTSPOT_OPTIONS,
    HOTSPOT_HIGHSCORE,
    HOTSPOT_START,
    HOTSPOT_INDEX,
    HOTSPOT_TOURNAMENT,
    HOTSPOT_RACE,
    HOTSPOT_CREATE,
    HOTSPOT_REMOVE,
    HOTSPOT_PREVIOUS,
    HOTSPOT_NEXT,
    HOTSPOT_CREDITS,
    HOTSPOT_HORN
};

static int menu_HandleEvent(Event *event);
static void menu_Begin(intptr_t data);
static void menu_LoadProfiles(int selectLatest);
static void menu_ShowProfile(int index);
static void menu_CreateButtons(void);
static void menu_CreateProfile(void);
static int menu_IsNameUsed(char *name);
static int menu_ImportProfile(char *name);
static void menu_End(void);
static void menu_AnimFinished(Anim *anim);
static int menu_IsAmp(Anim *anim);
static void menu_ResetIdleTime(void);
static int menu_IsIdleTimeUp(void);
static void menu_ConfirmQuit(void);
static void menu_HotspotEnter(int hotspot);
static void menu_PlayAmp(int level);
static int menu_GetAmpLevel(void);
static void menu_MouseDown(int hotspot, int x, int y);
static void menu_MouseMove(int hotspot, int x, int y);
static void menu_ButtonClick(int hotspot, int x, int y);
static void menu_Scroll(int delta);
static void menu_RemoveProfile(void);
static void menu_OpenScene(char *name);
static void menu_Start(void);
static void menu_Race(void);
static void menu_ShowOptions(void);

static const Tooltip tooltips[] = {
    {HOTSPOT_START, "menu:START"},
    {HOTSPOT_INDEX, "menu:INDEX"},
    {HOTSPOT_RACE, "menu:RACE"},
    {HOTSPOT_TOURNAMENT, "menu:TOURNAMENT"},
    {HOTSPOT_CREATE, "menu:PROFILE_NEW"},
    {HOTSPOT_REMOVE, "menu:PROFILE_REMOVE"},
    {HOTSPOT_NEXT, "menu:PROFILE_NEXT"},
    {HOTSPOT_PREVIOUS, "menu:PROFILE_PREV"},
    {HOTSPOT_HIGHSCORE, "menu:HIGHSCORE"},
    {HOTSPOT_OPTIONS, "menu:OPTIONS"},
    {HOTSPOT_CREDITS, "menu:CREDITS"},
    {HOTSPOT_HELP, "interfaceh:HELP"},
    {HOTSPOT_EXIT, "menu:EXIT"},
    {-1, NULL},
};

static char *bundledProfiles[] = {"capmar", "Simon fra Floden", "BigFriendlyGiant", "SnuppeLuppa", "Ca2",
    "demo profile", "One", "Nr 2", "Three Amigos", "customer 01"};

static Anim title = {"title", 0, 1, 1, 0, 0, 298, 77};
static Anim demo = {"demo", 0, 1, 1, 0, 0, 149, 23};
static Anim wind = {"wind", 1, 1, 1, 1, 0, 304, 105};
static Anim birds = {"birds", 1, 1, 1, 1, 0, 382, 88};
static Anim horn = {"horn", 1};
static Anim wheel1 = {"wheel_1", 1, 1, 1, 1, 0, 407, 325};
static Anim wheel2 = {"wheel_2", 1, 1, 1, 1, 0, 571, 263};
static Anim radar = {"radar", 1, 1, 1, 1, 0, 508, 177};
static Anim idle = {"idle", 1, 1, 1, 0, 0, 443, 233};
static Anim specific = {"specific", 1, 1, 1, 0, 0, 434, 233};
static Anim fuse = {"fuse", 1, 1, 1, 0, 0, 675, 83};
static Anim ampLow = {"amp_0", 1, 1, 1, 0, 0, 651, 441};
static Anim ampMedium = {"amp_1", 1, 1, 1, 0, 0, 651, 441};
static Anim ampHigh = {"amp_2", 1, 1, 1, 0, 0, 651, 441};
static Anim *amps[] = {&ampLow, &ampMedium, &ampHigh};

Scene MENU_scene = {
    SCENE_MENU, "menu", NULL, "menu:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, menu_HandleEvent, 0};

static Profile profiles[PROFILE_MAX_PROFILES];
static Font nameFont;
static int profileCount;
static Font smallFont;
static Anim nameLabel;
static int idleTime;
static int selectedProfile;

static int menu_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        menu_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        menu_End();
        break;
    case EVENT_MOUSE_DOWN:
        menu_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        menu_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_MOVE:
        menu_MouseMove(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_HOTSPOT_ENTER:
        menu_HotspotEnter(event->hotspot);
        break;
    case EVENT_ANIM_FINISHED:
        menu_AnimFinished((Anim *)event->data);
        break;
    case EVENT_KEY_PRESS:
        if (event->position == '\x1b') {
            menu_ConfirmQuit();
            return 1;
        }
        break;
    }
    return 0;
}

static void menu_Begin(intptr_t data)
{
    MUSIC_Play("theme", 0);
    TOOLTIP_Begin((Tooltip *)tooltips);
    BITFONT_Load(&nameFont, "Amerigo BT_18_");
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    SCENE_AddAnim(&title, -1, -1, 10);
    LABEL_Create(&nameLabel, 288, 512, 224, 58, 40);
    menu_CreateButtons();
    SCENE_PlayAnim(&wind);
    SCENE_PlayAnim(&radar);
    SCENE_PlayAnim(&wheel1);
    SCENE_PlayAnim(&wheel2);
    idleTime = EVENT_GetTime() + IDLE_DELAY;
    SCENE_PlayAnim(&idle);
    menu_LoadProfiles(1);
}

static void menu_LoadProfiles(int selectLatest)
{
    int selected;

    profileCount = PROFILE_Find(NULL, profiles, PROFILE_MAX_PROFILES);
    selected = 0;
    if (selectLatest)
        selected = PROFILE_FindLatest(profiles, profileCount);
    if (!profileCount)
        menu_CreateProfile();
    else
        menu_ShowProfile(selected);
}

static void menu_ShowProfile(int index)
{
    selectedProfile = index;
    LABEL_Print(&nameLabel, &nameFont, profiles[index].name, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void menu_CreateButtons(void)
{
    BUTTON_Init();
    BUTTON_SetZ(BUTTON_Z);
    BUTTON_Create(HOTSPOT_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_START, 62, 121, NULL, "start_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_INDEX, 42, 196, NULL, "index_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_TOURNAMENT, 50, 280, NULL, "tournament_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_RACE, 89, 352, NULL, "race_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_HIGHSCORE, 712, 196, NULL, "score_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_OPTIONS, 708, 281, NULL, "options_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_CREDITS, 671, 354, NULL, "credits_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_CREATE, 300, 470, NULL, "create_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_REMOVE, 457, 470, NULL, "remove_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_PREVIOUS, 240, 519, NULL, "prev_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_NEXT, 515, 518, NULL, "next_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
}

static void menu_CreateProfile(void)
{
    char name[NAME_BUFFER_SIZE] = {0};
    int month = 0;
    int day = 1;

    if (profileCount >= PROFILE_MAX_PROFILES) {
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("menu:MAXPROFILES"), MSGDLG_OK);
        return;
    }
    if (INPUTDLG_Show(249, 247, LANGUAGE_GetText("menu:ENTERNAME"), NULL, 16,
            EDITBOX_ALPHANUMERIC | EDITBOX_DIGITS | EDITBOX_SPACES, name)
            == INPUTDLG_OK
        && name[0]) {
        if (menu_IsNameUsed(name)) {
            char message[256];

            sprintf(message, LANGUAGE_GetText("menu:NAMEUSED"), name);
            MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), message, MSGDLG_OK);
        } else if (!menu_ImportProfile(name)) {
            if (CALENDAR_Show(250, 157, &month, &day) == 1) {
                if (!PROFILE_Create(name, month, day)) {
                    MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"),
                        "Kunne ikke lagre spilleren. Pr\xf8v et annet navn eller sjekk at det er plass p\xe5 disken.",
                        MSGDLG_OK);
                    return;
                }
                menu_LoadProfiles(1);
                if (BIRTHDAY_IsBirthday(month, day, NULL))
                    GAME_SetScene("birthday", 0);
            }
        }
    }
}

static int menu_IsNameUsed(char *name)
{
    int i;

    for (i = 0; i < profileCount; i++) {
        if (_strcmpi(name, profiles[i].name) == 0)
            return 1;
    }
    return 0;
}

static int menu_ImportProfile(char *name)
{
    int i;

    for (i = 0; i < (int)LENGTH(bundledProfiles); i++) {
        if (_strcmpi(name, bundledProfiles[i]) == 0) {
            char source[PATH_SIZE];
            char dest[PATH_SIZE];

            sprintf(source, "%s/common/profiles/%s.pfl", PATH_resources, name);
            sprintf(dest, "%s/%s.pfl", PATH_profiles, name);
            if (GAME_CopyFile(source, dest)) {
                CHEAT_PlaySound();
                PROFILE_Load(name);
                menu_LoadProfiles(1);
                return 1;
            }
        }
    }
    return 0;
}

static void menu_End(void)
{
    DRAW_DestroyFont(&nameFont);
    DRAW_DestroyFont(&smallFont);
    PROTECT_Check();
    LABEL_Destroy(&nameLabel);
}

static void menu_AnimFinished(Anim *anim)
{
    if (!menu_IsAmp(anim) && anim != &fuse) {
        if (anim == &specific) {
            SCENE_RemoveAnim(anim);
            SCENE_PlayAnim(&idle);
            menu_ResetIdleTime();
        } else if (anim == &idle) {
            if (menu_IsIdleTimeUp()) {
                SCENE_RemoveAnim(anim);
                SCENE_PlayAnim(&specific);
            } else {
                SCENE_PlayAnim(anim);
            }
        }
    } else {
        SCENE_RemoveAnim(anim);
    }
}

static int menu_IsAmp(Anim *anim)
{
    int i;

    for (i = 0; i < (int)LENGTH(amps); i++) {
        if (amps[i] == anim)
            return 1;
    }
    return 0;
}

static void menu_ResetIdleTime(void)
{
    idleTime = EVENT_GetTime() + SPECIFIC_DELAY;
}

static int menu_IsIdleTimeUp(void)
{
    return idleTime <= EVENT_GetTime();
}

static void menu_ConfirmQuit(void)
{
    if (MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("menu:QUIT"), MSGDLG_YES | MSGDLG_NO)
        == MSGDLG_YES)
        GAME_Quit();
}

static void menu_HotspotEnter(int hotspot)
{
    if (hotspot > HOTSPOT_NONE && hotspot <= HOTSPOT_CREDITS)
        menu_PlayAmp(AMP_MEDIUM);
}

static void menu_PlayAmp(int level)
{
    int current = menu_GetAmpLevel();

    if (level > current) {
        if (current >= 0) {
            SCENE_StopAnim(amps[current]);
            SCENE_RemoveAnim(amps[current]);
        }
        SCENE_PlayAnim(amps[level]);
        if (level >= AMP_HIGH)
            SCENE_PlayAnim(&fuse);
    }
}

static int menu_GetAmpLevel(void)
{
    int i;

    for (i = LENGTH(amps) - 1; i >= 0; i--) {
        if (SCENE_IsPlaying(amps[i]))
            return i;
    }
    return -1;
}

static void menu_MouseDown(int hotspot, int x, int y)
{
    menu_PlayAmp(AMP_HIGH);
    if (hotspot == HOTSPOT_HORN)
        SCENE_PlayAnimClone(&horn);
}

static void menu_MouseMove(int hotspot, int x, int y)
{
}

static void menu_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_START:
        menu_Start();
        break;
    case HOTSPOT_INDEX:
        menu_OpenScene("sceneindex");
        break;
    case HOTSPOT_RACE:
        menu_Race();
        break;
    case HOTSPOT_TOURNAMENT:
        menu_OpenScene("tournament");
        break;
    case HOTSPOT_HIGHSCORE:
        menu_OpenScene("mainscore");
        break;
    case HOTSPOT_OPTIONS:
        menu_ShowOptions();
        break;
    case HOTSPOT_CREDITS:
        menu_OpenScene("credits");
        break;
    case HOTSPOT_CREATE:
        menu_CreateProfile();
        break;
    case HOTSPOT_REMOVE:
        menu_RemoveProfile();
        break;
    case HOTSPOT_NEXT:
        menu_Scroll(1);
        break;
    case HOTSPOT_PREVIOUS:
        menu_Scroll(-1);
        break;
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    case HOTSPOT_EXIT:
        menu_ConfirmQuit();
        break;
    }
}

static void menu_Scroll(int delta)
{
    int index;

    if (profileCount) {
        index = selectedProfile + delta;
        while (index < 0)
            index += profileCount;
        menu_ShowProfile(index % profileCount);
    }
}

static void menu_RemoveProfile(void)
{
    char message[256];

    sprintf(message, LANGUAGE_GetText("menu:REMOVEPROFILE"), profiles[selectedProfile].name);
    if (MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), message, MSGDLG_YES | MSGDLG_NO) == MSGDLG_YES) {
        if (_strcmpi(profiles[selectedProfile].name, PROFILE_GetName()) == 0)
            PROFILE_Unload();
        if (!PROFILE_Delete(profiles[selectedProfile].name))
            MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"),
                "Kunne ikke fjerne spilleren. Sjekk skrivetilgangen til profilmappa.", MSGDLG_OK);
        menu_LoadProfiles(0);
    }
}

static void menu_OpenScene(char *name)
{
    GAME_Login(profiles[selectedProfile].name);
    GAME_SetScene(name, 0);
}

static void menu_Start(void)
{
    char *scene;

    GAME_Login(profiles[selectedProfile].name);
    scene = GAME_GetLastVisited(SCENE_STORY, NULL);
    GAME_SetScene(scene, 0);
}

static void menu_Race(void)
{
    int buildData[BUILD_DATA_SIZE] = {0};

    GAME_Login(profiles[selectedProfile].name);
    PROFILE_GetData("buildacar", 0, buildData, sizeof(buildData));
    if (buildData[BUILD_PARTS] < RACE_PARTS_NEEDED)
        MSGDLG_Show(LANGUAGE_GetText("menu:RACE_TITLE"), LANGUAGE_GetText("menu:RACE_LOCKED"), MSGDLG_OK);
    else
        GAME_SetScene("racemenu", 0);
}

static void menu_ShowOptions(void)
{
    int subtitles;
    char code[LANGUAGE_CODE_SIZE];
    char subtitleLanguage[LANGUAGE_CODE_SIZE];
    char languages[2 * LANGUAGE_CODE_SIZE + 8];

    GAME_Login(profiles[selectedProfile].name);
    if (GAME_isOriginal) {
        if (SOUNDDLG_Show(0, NULL, NULL) == SOUNDDLG_OK)
            MUSIC_SaveSettings();
        return;
    }
    subtitles = SUBTITLE_IsEnabled();
    SUBTITLE_GetLanguage(subtitleLanguage);
    LANGUAGE_GetCode(code);
    strcpy(languages, subtitleLanguage);
    if (strlen(code)) {
        strcat(languages, ";");
        strcat(languages, code);
    }
    if (SOUNDDLG_Show(SOUNDDLG_SUBTITLES, &subtitles, languages) == SOUNDDLG_OK) {
        char *separator;

        memset(subtitleLanguage, 0, sizeof(subtitleLanguage));
        memset(code, 0, sizeof(code));
        separator = strchr(languages, ';');
        if (separator) {
            strncpy(subtitleLanguage, languages, separator - languages);
            strcpy(code, separator + 1);
        }
        SUBTITLE_SetEnabled(subtitles);
        SUBTITLE_SetLanguage(subtitleLanguage);
        MUSIC_SaveSettings();
        if (!LANGUAGE_IsCode(code)) {
            LANGUAGE_SetCode(code);
            MUSIC_SaveSettings();
            GAME_LoadLanguage();
            GAME_SetScene("menu", 0);
        }
    }
}
