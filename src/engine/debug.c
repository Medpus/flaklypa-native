#include "engine/debug.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "engine/bitfont.h"
#include "engine/config.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/platform.h"
#include "engine/scene.h"
#include "gui/label.h"

#define HANDLER_PRIORITY 100
#define TEXT_SIZE 1024
#define FONT_NAME "Arial Black 08"
#define FPS_WIDTH 100
#define FPS_HEIGHT 20
#define FPS_Z 255
#define FPS_AVERAGE_TIME 250

enum {
    FPS_HIDDEN,
    FPS_EXACT,
    FPS_AVERAGE
};

static Font font;
static int logging;
static Anim counter;
static int showing;
static FILE *logFile;
static int dialogs;
static char fpsMode;
static DWORD fpsTime;
static int frames;

static int debug_HandleEvent(Event *event);
static void debug_HandleKey(int key);
static void debug_ShowFps(void);
static void debug_ShowDialog(char *text, char *title, UINT type);

void DEBUG_Init(void)
{
    char path[TEXT_SIZE];

    HANDLER_Add(HANDLER_PRIORITY, debug_HandleEvent);
    CONFIG_GetInt("Debug Log", &logging);
    CONFIG_GetInt("Debug Dialogs", &dialogs);
    if (logging && CONFIG_GetString("Log File", path, sizeof(path)))
        logFile = fopen(path, "wt");
}

static int debug_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        BITFONT_Load(&font, FONT_NAME);
        break;
    case EVENT_TICK:
        debug_ShowFps();
        break;
    case EVENT_KEY_PRESS:
        debug_HandleKey(event->position);
        break;
    case EVENT_END_SCENE:
        LABEL_Destroy(&counter);
        DRAW_DestroyFont(&font);
        break;
    }
    return 0;
}

static void debug_HandleKey(int key)
{
}

static void debug_ShowFps(void)
{
    char text[64];
    DWORD now = timeGetTime();

    if (!fpsTime)
        fpsTime = timeGetTime();
    switch (fpsMode) {
    case FPS_HIDDEN:
        if (SCENE_IsAdded(&counter))
            LABEL_Destroy(&counter);
        break;
    case FPS_EXACT:
        if (!SCENE_IsAdded(&counter))
            LABEL_Create(&counter, 0, 0, FPS_WIDTH, FPS_HEIGHT, FPS_Z);
        if (fpsTime < now) {
            sprintf(text, "FPS: %.2f", 1000.0f / (now - fpsTime));
            LABEL_SetText(&counter, &font, text);
        }
        fpsTime = now;
        break;
    case FPS_AVERAGE:
        if (!SCENE_IsAdded(&counter))
            LABEL_Create(&counter, 0, 0, FPS_WIDTH, FPS_HEIGHT, FPS_Z);
        frames++;
        if (fpsTime <= now) {
            sprintf(text, "FPS: %d", frames * (1000 / FPS_AVERAGE_TIME));
            LABEL_SetText(&counter, &font, text);
            fpsTime = now + FPS_AVERAGE_TIME;
            frames = 0;
        }
        break;
    }
}

void DEBUG_Exit(void)
{
    HANDLER_Remove(HANDLER_PRIORITY, debug_HandleEvent);
    if (logging && logFile) {
        fclose(logFile);
        logFile = NULL;
    }
}

void DEBUG_Log(char *format, ...)
{
    if (logging && logFile) {
        va_list arguments;

        va_start(arguments, format);
        vfprintf(logFile, format, arguments);
        fputc('\n', logFile);
        fflush(logFile);
    }
}

void DEBUG_Message(char *format, ...)
{
    char text[TEXT_SIZE];
    va_list arguments;

    va_start(arguments, format);
    vsprintf(text, format, arguments);
    DEBUG_Log("%s", text);
    if (dialogs)
        debug_ShowDialog(text, LANGUAGE_GetText("debug:TITLE_MESSAGE"), MB_ICONASTERISK);
}

static void debug_ShowDialog(char *text, char *title, UINT type)
{
    int ready = DRAW_IsReady();

    if (!showing) {
        int result;

        showing = 1;
        MessageBeep(MB_ICONEXCLAMATION);
        if (ready)
            DRAW_Suspend();
        result = MessageBox(GAME_GetWindow(), text, title, type);
        if (ready)
            DRAW_Resume();
        showing = 0;
        if (result == IDCANCEL)
            exit(1);
    }
}

void DEBUG_Warning(char *format, ...)
{
    char text[TEXT_SIZE];
    va_list arguments;

    va_start(arguments, format);
    vsprintf(text, format, arguments);
    DEBUG_Log("%s", text);
    if (dialogs)
        debug_ShowDialog(text, LANGUAGE_GetText("debug:TITLE_WARNING"), MB_OKCANCEL | MB_ICONEXCLAMATION);
}

void DEBUG_Error(char *format, ...)
{
    char text[TEXT_SIZE];
    va_list arguments;

    va_start(arguments, format);
    vsprintf(text, format, arguments);
    DEBUG_Log("%s", text);
    debug_ShowDialog(text, LANGUAGE_GetText("debug:TITLE_ERROR"), MB_ICONHAND);
    exit(1);
}
