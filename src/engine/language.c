#include "engine/language.h"

#include <string.h>

#include "engine/game.h"
#include "engine/ini.h"
#include "engine/norwegian.h"
#include "engine/path.h"
#include "engine/scene.h"

char LANGUAGE_code[LANGUAGE_CODE_SIZE];
Ini *LANGUAGE_strings;

void LANGUAGE_Load(void)
{
    LANGUAGE_strings =
        GAME_isOriginal ? INI_FromString(norwegian) : INI_Load(SCENE_GetPath("..\\common\\language.ini"));
}

void LANGUAGE_Unload(void)
{
    if (LANGUAGE_strings) {
        INI_Free(LANGUAGE_strings);
        LANGUAGE_strings = NULL;
    }
}

char *LANGUAGE_GetText(char *key)
{
    char section[48];
    char *colon = strchr(key, ':');
    int length;

    if (!colon)
        return key;
    length = colon - key;
    strncpy(section, key, length);
    section[length] = '\0';
    return INI_GetString(LANGUAGE_strings, section, colon + 1, key);
}

void LANGUAGE_GetCode(char *code)
{
    strcpy(code, LANGUAGE_code);
}

void LANGUAGE_SetCode(char *code)
{
    if (!_strcmpi(PATH_language, code)) {
        LANGUAGE_code[0] = '\0';
    } else {
        strncpy(LANGUAGE_code, code, LANGUAGE_CODE_SIZE);
        LANGUAGE_code[LANGUAGE_CODE_SIZE - 1] = '\0';
    }
}

int LANGUAGE_IsCode(char *code)
{
    if (!LANGUAGE_code[0] && !_strcmpi(PATH_language, code))
        return 1;
    return !_strcmpi(LANGUAGE_code, code);
}
