#include "engine/cheat.h"

#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/msgdlg.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/scene.h"
#include "engine/windraw.h"

#define MAX_CHEATS 100

typedef struct {
    int used;
    char code[256];
    char message[256];
    CheatFunction function;
    int matched;
} Cheat;

static Cheat cheats[MAX_CHEATS];
static Anim cheatSound = {"../../common/sound/cheat", 1};

void CHEAT_Add(char *code, CheatFunction function, char *message, int enabled)
{
    int i;

    for (i = 0; i < MAX_CHEATS; i++) {
        Cheat *cheat = &cheats[i];

        if (cheat->used && _strcmpi(code, cheat->code) == 0)
            return;
        if (!cheat->used) {
            strcpy(cheat->code, code);
            if (message)
                strcpy(cheat->message, message);
            else
                cheat->message[0] = 0;
            cheat->used = 1;
            cheat->function = function;
            cheat->matched = 0;
            return;
        }
    }
}

void CHEAT_Remove(char *code)
{
    int i;

    for (i = 0; i < MAX_CHEATS; i++) {
        if (cheats[i].used && _strcmpi(cheats[i].code, code) == 0)
            cheats[i].used = 0;
    }
}

void CHEAT_PlaySound(void)
{
    SCENE_PlayAnimClone(&cheatSound);
}

void CHEAT_EnterChar(int c)
{
    int i;

    for (i = 0; i < MAX_CHEATS; i++) {
        Cheat *cheat = &cheats[i];

        if (!cheat->used)
            continue;
        if (c == cheat->code[cheat->matched])
            cheat->matched++;
        else
            cheat->matched = 0;
        if (cheat->matched == (int)strlen(cheat->code)) {
            cheat->matched = 0;
            CHEAT_PlaySound();
            if (cheat->function)
                cheat->function();
            if (cheat->message[0])
                MSGDLG_Show(LANGUAGE_GetText("cheat:TITLE"), cheat->message, MSGDLG_OK);
        }
    }
}

static void cheat_NoMoreDishes(void)
{
    AWARDDLG_Show(0, NULL, NULL, 3, 0);
}

static void cheat_HotWheels(void)
{
    AWARDDLG_Show(2, NULL, NULL, 1, 0);
}

static void cheat_GimmeTracks(void)
{
    AWARDDLG_Show(3, NULL, NULL, 1, 0);
}

static void cheat_ZoomIn(void)
{
    WINDRAW_SetZoom(1, 2.5f, 0);
}

static void cheat_ZoomOut(void)
{
    WINDRAW_SetZoom(0, 1.0f, 0);
}

static void cheat_ShowMeHeaven(void)
{
    AWARDDLG_Show(4, NULL, NULL, 1, 0);
}

static void cheat_BlowMeAway(void)
{
    AWARDDLG_Show(1, NULL, NULL, 1, 0);
}

void CHEAT_Init(void)
{
    CHEAT_Add("ZOOMIN", cheat_ZoomIn, NULL, 1);
    CHEAT_Add("ZOOMOUT", cheat_ZoomOut, NULL, 1);
    CHEAT_Add("HOTWHEELS", cheat_HotWheels, NULL, 1);
    CHEAT_Add("GIMMETRACKS", cheat_GimmeTracks, NULL, 1);
    CHEAT_Add("NOMOREDISHES", cheat_NoMoreDishes, NULL, 1);
    CHEAT_Add("BLOWMEAWAY", cheat_BlowMeAway, NULL, 1);
    CHEAT_Add("SHOWMEHEAVEN", cheat_ShowMeHeaven, NULL, 1);
    CHEAT_Add("ASSISTANCE", GAME_VisitSubgames, LANGUAGE_GetText("cheat:SUBGAMES"), 1);
    CHEAT_Add("BEDTIMESTORY", GAME_VisitStoryPages, LANGUAGE_GetText("cheat:STORYPAGES"), 1);
    CHEAT_Add("CVG", GAME_VisitActivities, LANGUAGE_GetText("cheat:ACTIVITIES"), 1);
    CHEAT_Add("NOMORETWEAKS", GAME_VisitAll, NULL, 1);
}
