#include "engine/fixes.h"

#include <stddef.h>

static int fixesEnabled = 1;

static const GameFix fixes[FIX_COUNT] = {
    {FIX_MOUNTAIN_LOOP, "Sykkeltur", "Syklisten setter seg ikke fast i veikryss når du holder inne pil opp."},
    {FIX_SCORE_SAVE, "Poeng og medaljer",
        "Poeng og medaljer lagres før premien vises, så du beholder dem om du avslutter da."},
    {FIX_MAINSCORE_VISITED, "Rekordliste",
        "Besøkte minispill vises i rekordlista selv om du ikke har egne poeng ennå."},
    {FIX_TOURNAMENT_SETUP, "Turnering",
        "Valgte spill og spillere beholdes når flere spill låses opp, og avbrudd bekreftes alltid."},
    {FIX_TOURNAMENT_SCORE, "Turneringsresultater", "Delt førsteplass vises riktig, og rullefeltet for spill virker."},
};

int FIXES_GetEnabled(void)
{
    return fixesEnabled;
}

void FIXES_SetEnabled(int enabled)
{
    fixesEnabled = enabled != 0;
}

int FIXES_IsEnabled(GameFixId id)
{
    (void)id;
    return fixesEnabled;
}

int FIXES_GetCount(void)
{
    return FIX_COUNT;
}

const GameFix *FIXES_Get(int index)
{
    if (index < 0 || index >= FIX_COUNT)
        return NULL;
    return &fixes[index];
}
