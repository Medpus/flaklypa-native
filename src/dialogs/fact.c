#include "dialogs/fact.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/msgdlg.h"
#include "engine/handler.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/profile.h"
#include "engine/scene.h"

#define DATA_ID 100
#define HANDLER_PRIORITY -10
#define NAME_SIZE 256
#define TEXT_SIZE 2048
#define KEY_SIZE 32
#define EMPTY "<EMPTY>"

static Ini *ini;
static char **texts;
static int found;
static int first;
static int count;

static void fact_Free(void);
static int fact_HandleEvent(Event *event);
static void fact_MouseDown(int hotspot, int x, int y);
static int fact_GetAll(int bits);
static int fact_AddFound(int mask, int index);
static int fact_ShowFromFile(int hotspot);
static void fact_GetText(char *section, char *text);
static int fact_ShowFromTable(int index);
static void fact_EndScene(void);
static void fact_Unload(void);

void FACT_Load(void)
{
    fact_Free();
    ini = INI_Load(SCENE_GetPath("fact.ini"));
    if (ini)
        count = INI_GetSectionCount(ini);
    found = 0;
    PROFILE_GetSectionData(DATA_ID, &found, sizeof(found));
    HANDLER_Add(HANDLER_PRIORITY, fact_HandleEvent);
}

static void fact_Free(void)
{
    if (ini)
        INI_Free(ini);
    ini = NULL;
}

static int fact_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        fact_EndScene();
        break;
    case EVENT_MOUSE_DOWN:
        fact_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void fact_MouseDown(int hotspot, int x, int y)
{
    if (!MSGDLG_IsOpen()) {
        int index = ini ? fact_ShowFromFile(hotspot) : fact_ShowFromTable(hotspot);
        int all = fact_GetAll(count);

        if (index >= 0 && found != all) {
            found = fact_AddFound(found, index);
            if (found == all)
                AWARDDLG_ShowFact();
        }
    }
}

static int fact_GetAll(int bits)
{
    return (1 << bits) - 1;
}

static int fact_AddFound(int mask, int index)
{
    return mask | 1 << index;
}

static int fact_ShowFromFile(int hotspot)
{
    char section[NAME_SIZE];
    char text[TEXT_SIZE];
    int i;

    for (i = 0; i < count; i++) {
        INI_GetSectionName(ini, i, section);
        if (INI_GetInt(ini, section, "hotspot", -1) == hotspot) {
            fact_GetText(section, text);
            MSGDLG_Show(section, text, MSGDLG_OK);
            return i;
        }
    }
    return -1;
}

static void fact_GetText(char *section, char *text)
{
    char key[KEY_SIZE];
    int length = 0;
    int line = 0;

    sprintf(key, "text%d", line);
    INI_CopyString(ini, section, key, text, EMPTY);
    while (strcmp(text + length, EMPTY)) {
        length = strlen(text);
        text[length + 1] = '\n';
        text[length] = '\n';
        length += 2;
        sprintf(key, "text%d", ++line);
        INI_CopyString(ini, section, key, text + length, EMPTY);
    }
    text[MAX(length - 2, 0)] = '\0';
}

static int fact_ShowFromTable(int index)
{
    if (first <= index && index < first + count) {
        char *text = texts[index - first];

        MSGDLG_Show(LANGUAGE_GetText("fact:TITLE"), text, MSGDLG_OK);
        return index - first;
    }
    return -1;
}

static void fact_EndScene(void)
{
    fact_Unload();
}

static void fact_Unload(void)
{
    int saved = 0;

    fact_Free();
    first = 0;
    count = 0;
    texts = NULL;
    PROFILE_GetSectionData(DATA_ID, &saved, sizeof(saved));
    if (saved != found)
        PROFILE_SetSectionData(DATA_ID, &found, sizeof(found));
    HANDLER_Remove(HANDLER_PRIORITY, fact_HandleEvent);
}
