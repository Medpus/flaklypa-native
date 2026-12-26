#include <locale.h>

#include "engine/config.h"
#include "engine/debug.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/path.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/scene.h"
#include "engine/windraw.h"

#define TITLE "Fl\xe5klypa Grand Prix"
#define ICON_ID 102
#define MAX_PERIOD 1000

static char *title = TITLE;
static HWND window;
static HINSTANCE instance;

static int main_Start(char *commandLine);
static int main_Login(void);
static void main_Exit(void);
static int main_RegisterClass(HINSTANCE handle);
static LRESULT CALLBACK main_WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam);

int WINAPI WinMain(HINSTANCE handle, HINSTANCE previous, LPSTR commandLine, int showCommand)
{
    HANDLE mutex;
    int period = 1;
    int windowed = 0;

    instance = handle;
    mutex = CreateMutex(NULL, TRUE, TITLE);
    if (GetLastError() == ERROR_ALREADY_EXISTS || !main_RegisterClass(handle))
        DEBUG_Error(LANGUAGE_GetText("main:RUNNING"));
    CONFIG_GetInt("Windowed", &windowed);
    window = CreateWindowEx(windowed ? 0 : WS_EX_TOPMOST, title, title, windowed ? WS_SYSMENU : WS_POPUP, CW_USEDEFAULT,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, NULL, NULL, handle, NULL);
    if (window) {
        while (timeBeginPeriod(period) == TIMERR_NOCANDO && period < MAX_PERIOD)
            period++;
        OutputDebugString(PATH_Format("timeBeginPeriod() using period %d.\n", period));
        ShowCursor(FALSE);
        main_Start(commandLine);
        ShowWindow(window, showCommand);
        while (GAME_Run())
            ;
        main_Exit();
        ShowCursor(TRUE);
        timeEndPeriod(period);
        ReleaseMutex(mutex);
    }
    return 0;
}

static int main_Start(char *commandLine)
{
    int loggedIn;

    setlocale(LC_CTYPE, "Russian_Russia.1251");
    GAME_Init(instance, window);
    loggedIn = main_Login();
    if (commandLine && *commandLine && loggedIn)
        return GAME_Start(commandLine);
    return GAME_Start("logo");
}

static int main_Login(void)
{
    Profile profiles[PROFILE_MAX_PROFILES];
    int count;

    PATH_Init();
    count = PROFILE_Find(NULL, profiles, LENGTH(profiles));
    if (!count)
        return 0;
    GAME_Login(profiles[PROFILE_FindLatest(profiles, count)].name);
    return 1;
}

static void main_Exit(void)
{
    GAME_Exit();
}

static int main_RegisterClass(HINSTANCE handle)
{
    WNDCLASSEX windowClass;

    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS;
    windowClass.lpfnWndProc = main_WindowProc;
    windowClass.cbClsExtra = 0;
    windowClass.cbWndExtra = 0;
    windowClass.hInstance = handle;
    windowClass.hIcon = LoadIcon(handle, MAKEINTRESOURCE(ICON_ID));
    windowClass.hCursor = NULL;
    windowClass.hbrBackground = GetStockObject(BLACK_BRUSH);
    windowClass.lpszMenuName = NULL;
    windowClass.lpszClassName = title;
    windowClass.hIconSm = LoadIcon(handle, MAKEINTRESOURCE(ICON_ID));
    return RegisterClassEx(&windowClass);
}

static LRESULT CALLBACK main_WindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE)
            GAME_SetActive(0);
        else if (!HIWORD(wParam))
            GAME_SetActive(1);
        return 0;
    case WM_ACTIVATEAPP:
        if (wParam && GAME_IsActive()) {
            DRAW_RestoreSurfaces();
            DRAW_Invalidate(0, 0, SCENE_WIDTH, SCENE_HEIGHT);
            EVENT_RefreshCursor(1);
            GAME_DrawFrame();
        }
        return 0;
    case WM_MOVE:
        WINDRAW_UpdateClientRect();
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_KEYDOWN:
        EVENT_KeyPress(wParam);
        return 0;
    case WM_KEYUP:
        EVENT_KeyRelease(wParam);
        return 0;
    case WM_CHAR:
        if (GAME_IsActive())
            EVENT_EnterChar(wParam);
        break;
    case WM_LBUTTONDOWN:
        if (GAME_IsActive())
            EVENT_MouseDown(LOWORD(lParam), HIWORD(lParam));
        break;
    case WM_LBUTTONDBLCLK:
        if (GAME_IsActive()) {
            EVENT_MouseDown(LOWORD(lParam), HIWORD(lParam));
            EVENT_DoubleClick(LOWORD(lParam), HIWORD(lParam));
        }
        break;
    case WM_RBUTTONDOWN:
        if (GAME_IsActive())
            EVENT_RightMouseDown(LOWORD(lParam), HIWORD(lParam));
        break;
    case WM_RBUTTONDBLCLK:
        if (GAME_IsActive())
            EVENT_RightMouseDown(LOWORD(lParam), HIWORD(lParam));
        break;
    case WM_MOUSEMOVE:
        if (GAME_IsActive()) {
            SCENE_MoveCursor(LOWORD(lParam), HIWORD(lParam));
            if (wParam & MK_LBUTTON)
                EVENT_MouseDrag(LOWORD(lParam), HIWORD(lParam));
            else
                EVENT_MouseMove(LOWORD(lParam), HIWORD(lParam));
        }
        break;
    case WM_LBUTTONUP:
        if (GAME_IsActive())
            EVENT_MouseUp(LOWORD(lParam), HIWORD(lParam));
        break;
    default:
        return DefWindowProc(handle, message, wParam, lParam);
    }
    return 0;
}
