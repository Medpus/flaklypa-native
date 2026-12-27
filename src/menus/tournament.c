#include "menus/tournament.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/listdlg.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/fixes.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/listbox.h"

#define MAX_SUBGAMES 20
#define SUBGAME_NAME_SIZE 32
#define LEVEL_COUNT 3
#define LEVEL_DEFAULT 1
#define LEVEL_MARGIN 3
#define ROW_SPACING 2
#define BUTTON_Z 10
#define NAME_LENGTH 24

enum {
    BUTTON_ADD_PLAYER = 1,
    BUTTON_REMOVE_PLAYER,
    BUTTON_CLEAR_PLAYERS,
    BUTTON_ADD_GAME,
    BUTTON_REMOVE_GAME,
    BUTTON_CLEAR_GAMES,
    BUTTON_PLAYER_UP,
    BUTTON_PLAYER_DOWN,
    BUTTON_GAME_UP,
    BUTTON_GAME_DOWN,
    BUTTON_START,
    BUTTON_HELP = 200,
    BUTTON_EXIT
};

typedef struct {
    int active;
    char name[PROFILE_NAME_SIZE];
    Surface *surface;
    int level;
} TournamentPlayer;

typedef struct {
    char name[SUBGAME_NAME_SIZE];
    char *title;
    int version;
    int available;
} Subgame;

static struct {
    char profile[PROFILE_NAME_SIZE];
    TournamentPlayer *players[TOURNAMENT_MAX_PLAYERS];
    int playerCount;
    int currentPlayer;
    Subgame *games[TOURNAMENT_MAX_GAMES];
    int gameCount;
    int currentGame;
    int active;
} tournament;

static void tournament_Abort(void);
static int tournament_HandleEvent(Event *event);
static void tournament_Begin(intptr_t data);
static void tournament_LoadLists(void);
static void tournament_DrawLevel(TournamentPlayer *player, int level);
static void tournament_CreateButtons(void);
static void tournament_End(void);
static void tournament_FreePlayers(void);
static void tournament_ButtonClick(int button, int x, int y);
static void tournament_AddGame(void);
static void tournament_AddPlayer(void);
static TournamentPlayer *tournament_FindFreePlayer(void);
static int tournament_GetUnusedNames(char **names);
static int tournament_IsPlayer(char *name);
static void tournament_RemovePlayer(void);
static void tournament_RemoveAllPlayers(void);
static void tournament_Start(void);
static void tournament_MouseDown(int hotspot, int x, int y);

static Anim logo = {"logo", 0, 1, 1, 0, 0, 231, 28};

static const Rect playerArea = {44, 200, 239, 550};
static const Rect gameArea = {562, 200, 756, 550};
static const Rect titleArea = {202, 25, 584, 71};
static const Rect playersArea = {37, 106, 246, 138};
static const Rect gamesArea = {555, 106, 761, 138};

Scene TOURNAMENT_scene = {SCENE_MENU, "tournament", "menu", "tournament:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, tournament_HandleEvent, 0};

static HiscoreTable scores[TOURNAMENT_MAX_GAMES];

static int subgameCount;
static Font rowFont;
static char *profileNames[PROFILE_MAX_PROFILES];
static Anim playersLabel;
static Anim gamesLabel;
static Profile profiles[PROFILE_MAX_PROFILES];
static Anim titleLabel;
static TournamentPlayer players[TOURNAMENT_MAX_PLAYERS];
static Font buttonFont;
static Listbox gameList;
static int profileCount;
static Surface *levelSurfaces[LEVEL_COUNT];
static Subgame subgames[MAX_SUBGAMES];
static Listbox playerList;
static Font titleFont;

void TOURNAMENT_ConfirmAbort(void)
{
    if (MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("tournament:ABORT"),
            MSGDLG_YES | MSGDLG_NO)
        == MSGDLG_YES)
        tournament_Abort();
}

static void tournament_Abort(void)
{
    tournament.active = 0;
    GAME_StartScene("tournament", 0);
}

int TOURNAMENT_IsLastGame(void)
{
    return tournament.currentGame == tournament.gameCount - 1;
}

int TOURNAMENT_IsActive(void)
{
    return tournament.active;
}

int TOURNAMENT_GetPlayer(char **name, int *level)
{
    TournamentPlayer *player;

    if (!TOURNAMENT_IsActive())
        return -1;
    player = tournament.players[tournament.currentPlayer];
    if (name)
        *name = player->name;
    if (level)
        *level = player->level;
    return tournament.currentPlayer;
}

int TOURNAMENT_GetGame(int index, char **name, char **title, int *version)
{
    if (TOURNAMENT_IsActive() && index >= 0 && index < tournament.gameCount) {
        if (name)
            *name = tournament.games[index]->name;
        if (title)
            *title = tournament.games[index]->title;
        if (version)
            *version = tournament.games[index]->version;
        return tournament.currentGame;
    }
    return -1;
}

int TOURNAMENT_GetCurrentGame(char **name, int *version)
{
    return TOURNAMENT_GetGame(tournament.currentGame, name, NULL, version);
}

int TOURNAMENT_GetScores(int index, HiscoreTable *table)
{
    if (TOURNAMENT_IsActive() && index >= 0 && index < tournament.gameCount) {
        *table = scores[index];
        return table->count;
    }
    return 0;
}

int TOURNAMENT_GetPlayers(char **names, int *levels, int count)
{
    int i;

    if (!TOURNAMENT_IsActive())
        return 0;
    if (tournament.playerCount < count)
        count = tournament.playerCount;
    for (i = 0; i < count; i++) {
        TournamentPlayer *player = tournament.players[i];

        if (names)
            names[i] = player->name;
        if (levels)
            levels[i] = player->level;
    }
    return tournament.playerCount;
}

int TOURNAMENT_GetGameNames(char **names, int count)
{
    int i;

    if (!TOURNAMENT_IsActive())
        return 0;
    if (names) {
        if (tournament.gameCount < count)
            count = tournament.gameCount;
        for (i = 0; i < count; i++)
            names[i] = tournament.games[i]->name;
    }
    return tournament.gameCount;
}

void TOURNAMENT_ShowPlayerReady(void)
{
    char text[256];
    TournamentPlayer *player;

    if (TOURNAMENT_IsActive()) {
        player = tournament.players[tournament.currentPlayer];
        sprintf(text, LANGUAGE_GetText("tournament:PLAYERREADY"), player->name);
        MSGDLG_Show(LANGUAGE_GetText("tournament:SCENENAME"), text, MSGDLG_OK);
    }
}

void TOURNAMENT_AddScore(int score)
{
    HiscoreEntry entry;

    if (TOURNAMENT_IsActive()) {
        strcpy(entry.name, tournament.players[tournament.currentPlayer]->name);
        entry.date = 0;
        entry.score = score;
        HISCORE_Insert(&scores[tournament.currentGame], &entry, HISCORE_POINTS);
    }
}

void TOURNAMENT_NextPlayer(void)
{
    char *scene = "tourneyscore";
    int version = 0;

    if (TOURNAMENT_IsActive()) {
        tournament.currentPlayer++;
        tournament.currentPlayer %= tournament.playerCount;
        if (tournament.currentPlayer > 0) {
            scene = tournament.games[tournament.currentGame]->name;
            version = tournament.games[tournament.currentGame]->version;
        }
        GAME_StartScene(scene, version);
    }
}

void TOURNAMENT_NextGame(void)
{
    if (TOURNAMENT_IsActive()) {
        tournament.currentGame = (tournament.currentGame + 1) % tournament.gameCount;
        if (tournament.currentGame > 0)
            GAME_StartScene(tournament.games[tournament.currentGame]->name,
                tournament.games[tournament.currentGame]->version);
        else
            tournament_Abort();
    }
}

static int tournament_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        tournament_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        tournament_End();
        break;
    case EVENT_BUTTON_CLICK:
        tournament_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_DOWN:
        tournament_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void tournament_Begin(intptr_t data)
{
    Font font;

    MUSIC_Play("theme", 0);
    BITFONT_Load(&buttonFont, "Amerigo BT_10_");
    BITFONT_Load(&rowFont, "Amerigo BT_14_");
    BITFONT_Load(&titleFont, "Amerigo BT_18_");
    SCENE_AddAnim(&logo, -1, -1, 0);
    LABEL_CreateText(&titleLabel, (Rect *)&titleArea, 1, &titleFont, GAME_GetTitle(), ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&playersLabel, (Rect *)&playersArea, 1, &rowFont, LANGUAGE_GetText("tournament:PLAYERS"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&gamesLabel, (Rect *)&gamesArea, 1, &rowFont, LANGUAGE_GetText("tournament:GAME"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    BITFONT_Load(&font, "Small Fonts_07_");
    levelSurfaces[0] = SCENE_LoadSurface("easy");
    levelSurfaces[1] = SCENE_LoadSurface("medium");
    levelSurfaces[2] = SCENE_LoadSurface("hard");
    DRAW_PrintInRect(levelSurfaces[0], NULL, ALIGN_CENTER | ALIGN_MIDDLE, &font, 0, "%s",
        LANGUAGE_GetText("tournament:EASY"));
    DRAW_PrintInRect(levelSurfaces[1], NULL, ALIGN_CENTER | ALIGN_MIDDLE, &font, 0, "%s",
        LANGUAGE_GetText("tournament:MEDIUM"));
    DRAW_PrintInRect(levelSurfaces[2], NULL, ALIGN_CENTER | ALIGN_MIDDLE, &font, 0, "%s",
        LANGUAGE_GetText("tournament:HARD"));
    DRAW_DestroyFont(&font);
    tournament_CreateButtons();
    tournament_LoadLists();
}

static void tournament_LoadLists(void)
{
    Ini *ini = GAME_isOriginal ? NULL : INI_Load(SCENE_GetPath("subgame.ini"));
    int limit = GAME_isOriginal ? GAME_sceneCount : MAX_SUBGAMES;
    Visit visit;
    Point size;
    int i;

    subgameCount = 0;
    for (i = 0; i < limit && subgameCount < MAX_SUBGAMES; i++) {
        Subgame *game = &subgames[subgameCount];
        char *name = "";
        char key[32];
        char title[32];

        if (GAME_isOriginal) {
            if (GAME_scenes[i]->type != SCENE_SUBGAME)
                continue;
            name = GAME_scenes[i]->name;
        }
        sprintf(key, "game%d", i);
        INI_CopyString(ini, "subgame", key, game->name, name);
        if (!game->name[0])
            break;
        sprintf(key, "version%d", i);
        game->version = INI_GetInt(ini, "subgame", key, 0);
        sprintf(key, "name%d", i);
        INI_CopyString(ini, "subgame", key, title, "");
        if (!title[0])
            game->title = GAME_GetSceneTitle(game->name);
        else
            game->title = LANGUAGE_GetText(title);
        memset(&visit, 0, sizeof(visit));
        PROFILE_GetVisit(game->name, &visit);
        sprintf(key, "state%d", i);
        visit.count = INI_GetInt(ini, "subgame", key, visit.count);
        if (FIXES_IsEnabled(FIX_TOURNAMENT_SETUP)) {
            game->available = visit.count > 0;
            subgameCount++;
        } else if (visit.count > 0) {
            game->available = 1;
            subgameCount++;
        }
    }
    INI_Free(ini);
    profileCount = PROFILE_Find(NULL, profiles, PROFILE_MAX_PROFILES);
    for (i = 0; i < profileCount; i++)
        profileNames[i] = profiles[i].name;
    LISTBOX_SetFont(&rowFont);
    LISTBOX_Create(&playerList, (Rect *)&playerArea, NULL, NULL, 0, LISTBOX_SHARED_SURFACES);
    LISTBOX_CreateText(&gameList, (Rect *)&gameArea, NULL, NULL, 0);
    RECT_GetSize((Rect *)&playerArea, &size.x, &size.y);
    size.y = rowFont.largestSize.y + ROW_SPACING;
    if (strcmp(tournament.profile, PROFILE_GetName())) {
        memset(&tournament, 0, sizeof(tournament));
        strcpy(tournament.profile, PROFILE_GetName());
    }
    for (i = 0; i < tournament.playerCount; i++) {
        TournamentPlayer *player = tournament.players[i];
        int j;

        if (FIXES_IsEnabled(FIX_TOURNAMENT_SETUP)) {
            for (j = 0; j < profileCount; j++) {
                if (!_strcmpi(player->name, profileNames[j]))
                    break;
            }
            if (j == profileCount)
                continue;
        }
        player->active = 1;
        player->surface = LISTBOX_CreateTextSurface(player->name, &size);
        tournament_DrawLevel(player, player->level);
        LISTBOX_Add(&playerList, player->surface, (intptr_t)player);
    }
    for (i = 0; i < tournament.gameCount; i++) {
        Subgame *game = tournament.games[i];

        if (!FIXES_IsEnabled(FIX_TOURNAMENT_SETUP) || game->available)
            LISTBOX_AddText(&gameList, game->title, (intptr_t)game);
    }
}

static void tournament_SaveLists(void)
{
    tournament.playerCount = LISTBOX_GetValues(&playerList, (intptr_t *)tournament.players, TOURNAMENT_MAX_PLAYERS);
    tournament.gameCount = LISTBOX_GetValues(&gameList, (intptr_t *)tournament.games, TOURNAMENT_MAX_GAMES);
}

static void tournament_DrawLevel(TournamentPlayer *player, int level)
{
    Surface *surface;
    SurfaceDesc nameDesc;
    SurfaceDesc levelDesc;
    Rect rect;
    Point position;

    player->level = level % LEVEL_COUNT;
    surface = levelSurfaces[player->level];
    DRAW_GetSurfaceDesc(player->surface, &nameDesc);
    DRAW_GetSurfaceDesc(surface, &levelDesc);
    RECT_Make(&rect, 0, 0, nameDesc.width, nameDesc.height);
    RECT_Align(&position.x, &position.y, levelDesc.width, levelDesc.height, &rect, ALIGN_RIGHT | ALIGN_MIDDLE);
    WINDRAW_Blt(player->surface, position.x - LEVEL_MARGIN, position.y, surface, NULL, 0);
}

static void tournament_CreateButtons(void)
{
    BUTTON_Init();
    BUTTON_SetFont(&buttonFont);
    BUTTON_SetZ(BUTTON_Z);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_ADD_PLAYER, 256, 199, NULL, "standard_1", NULL, NULL, LANGUAGE_GetText("tournament:ADD"), NULL,
        0);
    BUTTON_Create(BUTTON_REMOVE_PLAYER, 256, 252, NULL, "standard_1", NULL, NULL, LANGUAGE_GetText("tournament:REMOVE"),
        NULL, 0);
    BUTTON_Create(BUTTON_CLEAR_PLAYERS, 256, 305, NULL, "standard_1", NULL, NULL, LANGUAGE_GetText("tournament:CLEAR"),
        NULL, 0);
    BUTTON_Create(BUTTON_PLAYER_UP, 152, 158, NULL, "sortV_opp_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_PLAYER_DOWN, 192, 158, NULL, "sortV_ned_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_ADD_GAME, 437, 199, NULL, "standard_1", NULL, NULL, LANGUAGE_GetText("tournament:ADD"), NULL,
        0);
    BUTTON_Create(BUTTON_REMOVE_GAME, 437, 252, NULL, "standard_1", NULL, NULL, LANGUAGE_GetText("tournament:REMOVE"),
        NULL, 0);
    BUTTON_Create(BUTTON_CLEAR_GAMES, 437, 305, NULL, "standard_1", NULL, NULL, LANGUAGE_GetText("tournament:CLEAR"),
        NULL, 0);
    BUTTON_Create(BUTTON_GAME_UP, 557, 158, NULL, "sortV_opp_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_GAME_DOWN, 597, 158, NULL, "sortV_ned_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_START, 341, 438, NULL, "start_1", NULL, NULL, LANGUAGE_GetText("tournament:START"), NULL, 0);
}

static void tournament_End(void)
{
    if (FIXES_IsEnabled(FIX_TOURNAMENT_SETUP) && !tournament.active && (tournament.playerCount || tournament.gameCount))
        tournament_SaveLists();
    LABEL_Destroy(&playersLabel);
    LABEL_Destroy(&gamesLabel);
    WINDRAW_DestroySurface(levelSurfaces[0]);
    WINDRAW_DestroySurface(levelSurfaces[1]);
    WINDRAW_DestroySurface(levelSurfaces[2]);
    LISTBOX_Destroy(&playerList);
    LISTBOX_Destroy(&gameList);
    tournament_FreePlayers();
    DRAW_DestroyFont(&buttonFont);
    DRAW_DestroyFont(&rowFont);
    DRAW_DestroyFont(&titleFont);
}

static void tournament_FreePlayers(void)
{
    int i;

    for (i = 0; i < TOURNAMENT_MAX_PLAYERS; i++) {
        TournamentPlayer *player = &players[i];

        if (player->active) {
            player->active = 0;
            WINDRAW_DestroySurface(player->surface);
        }
    }
}

static void tournament_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_ADD_PLAYER:
        tournament_AddPlayer();
        break;
    case BUTTON_REMOVE_PLAYER:
        tournament_RemovePlayer();
        break;
    case BUTTON_CLEAR_PLAYERS:
        tournament_RemoveAllPlayers();
        break;
    case BUTTON_PLAYER_UP:
        LISTBOX_MoveSelected(&playerList, -1);
        break;
    case BUTTON_PLAYER_DOWN:
        LISTBOX_MoveSelected(&playerList, 1);
        break;
    case BUTTON_ADD_GAME:
        tournament_AddGame();
        break;
    case BUTTON_REMOVE_GAME:
        LISTBOX_RemoveSelected(&gameList);
        break;
    case BUTTON_CLEAR_GAMES:
        LISTBOX_Clear(&gameList);
        break;
    case BUTTON_GAME_UP:
        LISTBOX_MoveSelected(&gameList, -1);
        break;
    case BUTTON_GAME_DOWN:
        LISTBOX_MoveSelected(&gameList, 1);
        break;
    case BUTTON_START:
        tournament_Start();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_HELP:
        HELP_Show();
        break;
    }
}

static void tournament_AddGame(void)
{
    char *titles[MAX_SUBGAMES];
    Subgame *available[MAX_SUBGAMES];
    int count = 0;
    int selected;
    int i;

    for (i = 0; i < subgameCount; i++) {
        if (subgames[i].available) {
            available[count] = &subgames[i];
            titles[count++] = subgames[i].title;
        }
    }
    if (!count) {
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("tournament:NOSUBGAME"), MSGDLG_OK);
        return;
    }
    if (LISTBOX_GetValues(&gameList, NULL, 0) >= TOURNAMENT_MAX_GAMES) {
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("tournament:MAXSUBGAME"), MSGDLG_OK);
        return;
    }
    selected =
        LISTDLG_Show(LANGUAGE_GetText("tournament:NEWGAME"), titles, NULL, count, LISTDLG_TEXT | LISTDLG_CANCEL, NULL);
    if (selected >= 0)
        LISTBOX_AddText(&gameList, titles[selected], (intptr_t)available[selected]);
}

static void tournament_AddPlayer(void)
{
    char *names[PROFILE_MAX_PROFILES];
    Point size;
    TournamentPlayer *player = tournament_FindFreePlayer();
    int count;
    int selected;

    if (!player) {
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("tournament:MAXPLAYER"), MSGDLG_OK);
        return;
    }
    count = tournament_GetUnusedNames(names);
    if (count <= 0) {
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("tournament:MAXPROFILE"), MSGDLG_OK);
        return;
    }
    selected =
        LISTDLG_Show(LANGUAGE_GetText("tournament:NEWPLAYER"), names, NULL, count, LISTDLG_TEXT | LISTDLG_CANCEL, NULL);
    if (selected < 0)
        return;
    RECT_GetSize((Rect *)&playerArea, &size.x, &size.y);
    size.y = rowFont.largestSize.y + ROW_SPACING;
    player->active = 1;
    strncpy(player->name, names[selected], NAME_LENGTH);
    player->surface = LISTBOX_CreateTextSurface(player->name, &size);
    tournament_DrawLevel(player, LEVEL_DEFAULT);
    LISTBOX_Add(&playerList, player->surface, (intptr_t)player);
}

static TournamentPlayer *tournament_FindFreePlayer(void)
{
    int i;

    for (i = 0; i < TOURNAMENT_MAX_PLAYERS; i++) {
        TournamentPlayer *player = &players[i];

        if (!player->active)
            return player;
    }
    return NULL;
}

static int tournament_GetUnusedNames(char **names)
{
    int count = 0;
    int i;

    for (i = 0; i < profileCount; i++) {
        if (!tournament_IsPlayer(profileNames[i]))
            names[count++] = profileNames[i];
    }
    return count;
}

static int tournament_IsPlayer(char *name)
{
    int i;

    for (i = 0; i < TOURNAMENT_MAX_PLAYERS; i++) {
        TournamentPlayer *player = &players[i];

        if (player->active && !_strcmpi(player->name, name))
            return 1;
    }
    return 0;
}

static void tournament_RemovePlayer(void)
{
    int selected = LISTBOX_GetSelected(&playerList);

    if (selected >= 0) {
        TournamentPlayer *player;

        LISTBOX_GetItem(&playerList, selected, NULL, (intptr_t *)&player);
        player->active = 0;
        WINDRAW_DestroySurface(player->surface);
        player->surface = NULL;
        LISTBOX_RemoveSelected(&playerList);
    }
}

static void tournament_RemoveAllPlayers(void)
{
    tournament_FreePlayers();
    LISTBOX_Clear(&playerList);
}

static void tournament_Start(void)
{
    tournament_SaveLists();
    if (tournament.playerCount <= 0) {
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("tournament:NOPLAYER"), MSGDLG_OK);
        return;
    }
    if (tournament.gameCount <= 0) {
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("tournament:NOGAME"), MSGDLG_OK);
        return;
    }
    tournament.currentPlayer = 0;
    tournament.currentGame = 0;
    memset(scores, 0, sizeof(scores));
    tournament.active = 1;
    GAME_StartScene(tournament.games[0]->name, tournament.games[0]->version);
}

static void tournament_MouseDown(int hotspot, int x, int y)
{
    int selected;

    LISTBOX_Click(&gameList, x, y);
    selected = LISTBOX_GetSelected(&playerList);
    if (selected >= 0 && selected == LISTBOX_Click(&playerList, x, y)) {
        TournamentPlayer *player;

        LISTBOX_GetItem(&playerList, selected, NULL, (intptr_t *)&player);
        tournament_DrawLevel(player, player->level + 1);
        LISTBOX_SetItem(&playerList, selected, player->surface, (intptr_t)player);
    }
}
