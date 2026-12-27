#include "platform/window.h"

#include "platform/audio.h"
#include "platform/gamepad.h"
#include "platform/keys.h"
#include "platform/text.h"
#include "platform/touch.h"
#include "platform/windows.h"
#ifdef SDL_PLATFORM_ANDROID
#include "platform/android.h"
#endif

#define PICTURE_WIDTH 800
#define PICTURE_HEIGHT 600
#define FRAME_RATE 60
#define SLOW_FRAME_RATE 62
#define FAST_DISPLAY 61.0f
#define MAX_MESSAGES 256
#define TITLE_SIZE 256
#define MESSAGE_SIZE 4096
#define DOUBLE_PRESS_TIME (500 * SDL_NS_PER_MS)
#define DOUBLE_PRESS_DISTANCE 16

#ifdef SDL_PLATFORM_ANDROID
#define WINDOW_FLAGS SDL_WINDOW_FULLSCREEN

/* InputType: text over several lines, so ENTER is a key, where every letter arrives as it is typed */
#define KEYBOARD_TYPE (0x1 | 0x20000 | 0x80000 | 0x90)
#else
#define WINDOW_FLAGS SDL_WINDOW_RESIZABLE
#endif

extern const unsigned char ICON_png[];
extern const unsigned int ICON_pngSize;

static SDL_Window *window;
static SDL_Surface *icon;
static SDL_Renderer *renderer;
static SDL_Texture *picture;
static int pictureWidth;
static int pictureHeight;
static uint64_t nextFrame;

static WNDPROC windowProc;
static MSG messages[MAX_MESSAGES];
static int firstMessage;
static int messageCount;
static int hasQuit;
static int isShown;
static int isActive;
static int cursorCount;

/* Where the mouse was last, so a gamepad can move it on from there */
static float pointerX = PICTURE_WIDTH / 2.0f;
static float pointerY = PICTURE_HEIGHT / 2.0f;
static int isPointerHeld;

int WINDOW_Open(void)
{
    if (window)
        return 1;
#ifdef SDL_PLATFORM_ANDROID
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        return 0;
    if (!SDL_CreateWindowAndRenderer("", PICTURE_WIDTH, PICTURE_HEIGHT,
            SDL_WINDOW_HIDDEN | WINDOW_FLAGS | SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer))
        return 0;
    SDL_SetRenderVSync(renderer, 1);
    icon = SDL_LoadPNG_IO(SDL_IOFromConstMem(ICON_png, ICON_pngSize), true);
#ifdef SDL_PLATFORM_LINUX
    if (icon)
        SDL_SetWindowIcon(window, icon);
#endif
    return WINDOW_SetPictureSize(PICTURE_WIDTH, PICTURE_HEIGHT);
}

void WINDOW_Close(void)
{
    SDL_DestroyTexture(picture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_DestroySurface(icon);
    icon = NULL;
    picture = NULL;
    renderer = NULL;
    window = NULL;
}

SDL_Window *WINDOW_Get(void)
{
    return window;
}

SDL_Surface *WINDOW_GetIcon(void)
{
    return icon;
}

SDL_Renderer *WINDOW_GetRenderer(void)
{
    return renderer;
}

int WINDOW_IsFullscreen(void)
{
    return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
}

void WINDOW_ToggleFullscreen(void)
{
    SDL_SetWindowFullscreen(window, !WINDOW_IsFullscreen());
}

static int window_CreatePicture(void)
{
    SDL_DestroyTexture(picture);
    picture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, pictureWidth,
        pictureHeight);
    return picture != NULL;
}

int WINDOW_SetPictureSize(int width, int height)
{
    if (picture && width == pictureWidth && height == pictureHeight)
        return 1;
    pictureWidth = width;
    pictureHeight = height;
#ifndef SDL_PLATFORM_ANDROID
    SDL_SetRenderLogicalPresentation(renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
#endif
    return window_CreatePicture();
}

#ifdef SDL_PLATFORM_ANDROID

/* The picture moves up and shrinks when the keyboard covers a part of the screen. */
static void window_GetPictureRect(SDL_FRect *rect)
{
    int width, height;
    float scale;

    SDL_GetRenderOutputSize(renderer, &width, &height);
    height = SDL_max(height - ANDROID_GetKeyboardHeight(), height / 4);
    scale = SDL_min((float)width / pictureWidth, (float)height / pictureHeight);
    rect->w = pictureWidth * scale;
    rect->h = pictureHeight * scale;
    rect->x = (width - rect->w) / 2;
    rect->y = (height - rect->h) / 2;
}

static void window_DrawPicture(void)
{
    SDL_FRect rect;
    int width, height;

    window_GetPictureRect(&rect);
    SDL_RenderTexture(renderer, picture, NULL, &rect);
    SDL_GetRenderOutputSize(renderer, &width, &height);
    TOUCH_Draw(renderer, (float)width, (float)height);
}

#else

static void window_DrawPicture(void)
{
    SDL_RenderTexture(renderer, picture, NULL, NULL);
}

#endif

static void window_Draw(void)
{
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer);
    window_DrawPicture();
    SDL_RenderPresent(renderer);
}

/* The display sets the pace unless it is faster than the ones the game was made for. */
static void window_WaitForFrame(void)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    uint64_t now = SDL_GetTicksNS();

    nextFrame += SDL_NS_PER_SECOND / (mode && mode->refresh_rate > FAST_DISPLAY ? FRAME_RATE : SLOW_FRAME_RATE);
    if (nextFrame > now)
        SDL_DelayPrecise(nextFrame - now);
    else
        nextFrame = now;
}

void WINDOW_Present(const void *pixels, int pitch)
{
    SDL_UpdateTexture(picture, NULL, pixels, pitch);
    window_Draw();
    window_WaitForFrame();
}

/* The game only cares about where the mouse is now, so a new movement takes the place of one it has not read. */
static void window_Post(UINT message, WPARAM wParam, LPARAM lParam)
{
    MSG *last = messageCount ? &messages[(firstMessage + messageCount - 1) % MAX_MESSAGES] : NULL;

    if (!last || message != WM_MOUSEMOVE || last->message != WM_MOUSEMOVE) {
        if (messageCount == MAX_MESSAGES)
            return;
        last = &messages[(firstMessage + messageCount++) % MAX_MESSAGES];
    }
    last->message = message;
    last->wParam = wParam;
    last->lParam = lParam;
}

static void window_SetActive(int active)
{
    if (!isShown || active == isActive)
        return;
    isActive = active;
    if (!active) {
        TOUCH_ReleaseAll();
        GAMEPAD_ReleaseAll();
    }
    AUDIO_Pause(!active);
    window_Post(WM_ACTIVATE, active, 0);
}

void WINDOW_Activate(void)
{
    if (isActive)
        return;
    isActive = 1;
    windowProc(NULL, WM_ACTIVATE, WA_ACTIVE, 0);
}

static void window_PostKey(int code)
{
    window_Post(WM_KEYDOWN, code, 0);
    if (code == VK_BACK || code == VK_TAB || code == VK_RETURN || code == VK_ESCAPE)
        window_Post(WM_CHAR, code, 0);
}

void WINDOW_PressKey(int code, int isPressed)
{
    if (isPressed)
        window_PostKey(code);
    else
        window_Post(WM_KEYUP, code, 0);
}

void WINDOW_ShowKeyboard(int isShown)
{
#ifdef SDL_PLATFORM_ANDROID
    if (isShown) {
        SDL_PropertiesID properties = SDL_CreateProperties();

        SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_ANDROID_INPUTTYPE_NUMBER, KEYBOARD_TYPE);
        SDL_StartTextInputWithProperties(window, properties);
        SDL_DestroyProperties(properties);
    } else {
        SDL_StopTextInput(window);
    }
#endif
}

void WINDOW_ToggleKeyboard(void)
{
#ifdef SDL_PLATFORM_ANDROID
    WINDOW_ShowKeyboard(!SDL_ScreenKeyboardShown(window));
#endif
}

static void window_PressKey(const SDL_KeyboardEvent *event)
{
    int code = KEYS_GetCode(event->scancode, event->key, event->mod);

    if (event->key == SDLK_RETURN && event->mod & SDL_KMOD_ALT) {
        if (!event->repeat)
            WINDOW_ToggleFullscreen();
        return;
    }
    if (!code || event->mod & (SDL_KMOD_LALT | SDL_KMOD_GUI))
        return;
    window_PostKey(code);
}

static void window_EnterText(const char *text)
{
    char converted[MAX_PATH];
    const char *c;

    TEXT_FromUtf8(text, converted, sizeof(converted));
    for (c = converted; *c; c++)
        window_Post(WM_CHAR, (BYTE)*c, 0);
}

static void window_MoveMouse(UINT message, float x, float y, SDL_MouseButtonFlags buttons)
{
    pointerX = SDL_clamp(x, 0.0f, pictureWidth - 1.0f);
    pointerY = SDL_clamp(y, 0.0f, pictureHeight - 1.0f);
    window_Post(message, buttons & SDL_BUTTON_LMASK ? MK_LBUTTON : 0, MAKELONG((int)pointerX, (int)pointerY));
}

void WINDOW_MovePointer(float x, float y)
{
    window_MoveMouse(WM_MOUSEMOVE, pointerX + x, pointerY + y, isPointerHeld ? SDL_BUTTON_LMASK : 0);
}

void WINDOW_PressPointer(int button, int isPressed)
{
    static Uint64 lastPress;
    static float lastX, lastY;
    Uint64 now = SDL_GetTicksNS();
    int isDouble;

    if (button == SDL_BUTTON_RIGHT) {
        if (isPressed)
            window_MoveMouse(WM_RBUTTONDOWN, pointerX, pointerY, 0);
        return;
    }
    isPointerHeld = isPressed;
    if (!isPressed) {
        window_MoveMouse(WM_LBUTTONUP, pointerX, pointerY, 0);
        return;
    }
    isDouble = lastPress && now - lastPress < DOUBLE_PRESS_TIME && SDL_fabsf(pointerX - lastX) < DOUBLE_PRESS_DISTANCE
        && SDL_fabsf(pointerY - lastY) < DOUBLE_PRESS_DISTANCE;
    lastPress = isDouble ? 0 : now;
    lastX = pointerX;
    lastY = pointerY;
    window_MoveMouse(isDouble ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN, pointerX, pointerY, SDL_BUTTON_LMASK);
}

static void window_PressButton(const SDL_MouseButtonEvent *event)
{
    int isDouble = event->clicks % 2 == 0;

    if (event->button == SDL_BUTTON_LEFT)
        window_MoveMouse(isDouble ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN, event->x, event->y, SDL_BUTTON_LMASK);
    else if (event->button == SDL_BUTTON_RIGHT)
        window_MoveMouse(isDouble ? WM_RBUTTONDBLCLK : WM_RBUTTONDOWN, event->x, event->y, 0);
}

#ifdef SDL_PLATFORM_ANDROID

static void window_ScaleToPicture(float *x, float *y)
{
    SDL_FRect rect;

    window_GetPictureRect(&rect);
    *x = (*x - rect.x) * pictureWidth / rect.w;
    *y = (*y - rect.y) * pictureHeight / rect.h;
}

static void window_HandleFinger(const SDL_TouchFingerEvent *finger)
{
    int width, height;
    float x, y;
    TouchAction action;

    SDL_GetRenderOutputSize(renderer, &width, &height);
    action = TOUCH_HandleFinger(finger, (float)width, (float)height);
    x = finger->x * width;
    y = finger->y * height;
    window_ScaleToPicture(&x, &y);
    switch (action) {
    case TOUCH_PRESS:
    case TOUCH_DOUBLE_PRESS:
        /* The mouse has not passed over what the finger lands on. */
        window_MoveMouse(WM_MOUSEMOVE, x, y, 0);
        window_MoveMouse(action == TOUCH_PRESS ? WM_LBUTTONDOWN : WM_LBUTTONDBLCLK, x, y, SDL_BUTTON_LMASK);
        break;
    case TOUCH_RIGHT_PRESS:
        window_MoveMouse(WM_RBUTTONDOWN, x, y, 0);
        break;
    case TOUCH_MOVE:
        window_MoveMouse(WM_MOUSEMOVE, x, y, SDL_BUTTON_LMASK);
        break;
    case TOUCH_RELEASE:
        window_MoveMouse(WM_LBUTTONUP, x, y, 0);
        break;
    default:
        break;
    }
}

/* The game stands still while the player moves the buttons, as when another app is used. */
static void window_FollowTouch(void)
{
    static int wasMoving;

    if (TOUCH_IsMoving() == wasMoving)
        return;
    wasMoving = !wasMoving;
    if (wasMoving) {
        window_SetActive(0);
        window_Draw();
    } else if (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) {
        window_SetActive(1);
    }
}

/* Returns whether the event was one for the buttons that the player is moving. */
static int window_HandleMoving(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_KEY_DOWN:
        if (event->key.key == SDLK_ESCAPE || event->key.key == SDLK_AC_BACK)
            TOUCH_StopMoving();
        return 1;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        return 1;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        /* The screen would stay black afterwards, as only the game draws it again. */
        TOUCH_StopMoving();
        return 0;
    default:
        return 0;
    }
}

/* Returns whether the event was one that only comes from Android. */
static int window_HandleAndroidEvent(SDL_Event *event)
{
    if (TOUCH_IsMoving() && window_HandleMoving(event))
        return 1;
    switch (event->type) {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        window_HandleFinger(&event->tfinger);
        return 1;
    case SDL_EVENT_RENDER_DEVICE_RESET:
        TOUCH_ResetTextures();
        window_CreatePicture();
        return 1;
    case SDL_EVENT_MOUSE_MOTION:
        window_ScaleToPicture(&event->motion.x, &event->motion.y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        window_ScaleToPicture(&event->button.x, &event->button.y);
        break;
    }
    return 0;
}

#endif

static void window_HandleEvent(SDL_Event *event)
{
    GAMEPAD_HandleEvent(event);
#ifdef SDL_PLATFORM_ANDROID
    int isHandled = window_HandleAndroidEvent(event);

    window_FollowTouch();
    if (isHandled)
        return;
#else
    SDL_ConvertEventToRenderCoordinates(renderer, event);
#endif
    switch (event->type) {
    case SDL_EVENT_QUIT:
        window_Post(WM_CLOSE, 0, 0);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        window_SetActive(1);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        window_SetActive(0);
        break;
    case SDL_EVENT_KEY_DOWN:
        window_PressKey(&event->key);
        break;
    case SDL_EVENT_KEY_UP:
        window_Post(WM_KEYUP, KEYS_GetCode(event->key.scancode, event->key.key, event->key.mod), 0);
        break;
    case SDL_EVENT_TEXT_INPUT:
        window_EnterText(event->text.text);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        window_MoveMouse(WM_MOUSEMOVE, event->motion.x, event->motion.y, event->motion.state);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        window_PressButton(&event->button);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event->button.button == SDL_BUTTON_LEFT)
            window_MoveMouse(WM_LBUTTONUP, event->button.x, event->button.y, 0);
        break;
    }
}

#ifndef SDL_PLATFORM_ANDROID
/* The system asks for a new picture when the window has been covered or changes its size. */
static bool SDLCALL window_WatchEvent(void *data, SDL_Event *event)
{
    if (event->type == SDL_EVENT_WINDOW_EXPOSED)
        window_Draw();
    return true;
}
#endif

static void window_ReadEvents(void)
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
        window_HandleEvent(&event);
    if (isActive)
        GAMEPAD_Update();
}

BOOL PeekMessage(MSG *message, HWND handle, UINT first, UINT last, UINT flags)
{
    window_ReadEvents();
    if (messageCount) {
        *message = messages[firstMessage];
        if (flags & PM_REMOVE) {
            firstMessage = (firstMessage + 1) % MAX_MESSAGES;
            messageCount--;
        }
        return TRUE;
    }
    message->message = WM_QUIT;
    return hasQuit;
}

BOOL WaitMessage(void)
{
    SDL_Event event;

    while (!messageCount && !hasQuit && SDL_WaitEvent(&event)) {
        window_HandleEvent(&event);
#ifdef SDL_PLATFORM_ANDROID
        /* The game does not draw now, but the buttons follow the fingers. */
        while (TOUCH_IsMoving() && SDL_PollEvent(&event))
            window_HandleEvent(&event);
        if (TOUCH_IsMoving())
            window_Draw();
#endif
    }
    return TRUE;
}

BOOL GetMessage(MSG *message, HWND handle, UINT first, UINT last)
{
    WaitMessage();
    PeekMessage(message, handle, first, last, PM_REMOVE);
    return message->message != WM_QUIT;
}

BOOL TranslateMessage(const MSG *message)
{
    return FALSE;
}

LRESULT DispatchMessage(const MSG *message)
{
    return windowProc(NULL, message->message, message->wParam, message->lParam);
}

BOOL PostMessage(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    window_Post(message, wParam, lParam);
    return TRUE;
}

void PostQuitMessage(int code)
{
    hasQuit = 1;
}

LRESULT DefWindowProc(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    return message == WM_CLOSE ? windowProc(handle, WM_DESTROY, 0, 0) : 0;
}

ATOM RegisterClassEx(const WNDCLASSEX *windowClass)
{
    windowProc = windowClass->lpfnWndProc;
    return 1;
}

HWND CreateWindowEx(DWORD extendedStyle, LPCSTR className, LPCSTR title, DWORD style, int x, int y, int width,
    int height, HWND parent, HANDLE menu, HINSTANCE instance, void *param)
{
    if (!WINDOW_Open())
        return NULL;
    SetWindowText(NULL, title);
#ifdef SDL_PLATFORM_ANDROID
    /* The size changes on another thread here, and text input would cover the game with a keyboard. */
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
#else
    SDL_AddEventWatch(window_WatchEvent, NULL);
    SDL_StartTextInput(window);
#endif
    return (HWND)window;
}

BOOL ShowWindow(HWND handle, int command)
{
    SDL_ShowWindow(window);
    isShown = 1;
    window_SetActive(1);
    return TRUE;
}

BOOL SetWindowText(HWND handle, LPCSTR text)
{
    char title[TITLE_SIZE];

    TEXT_ToUtf8(text, title, sizeof(title));
    return SDL_SetWindowTitle(window, title);
}

BOOL MoveWindow(HWND handle, int x, int y, int width, int height, BOOL repaint)
{
    return TRUE;
}

BOOL GetClientRect(HWND handle, RECT *rect)
{
    rect->left = 0;
    rect->top = 0;
    rect->right = pictureWidth;
    rect->bottom = pictureHeight;
    return TRUE;
}

BOOL ClientToScreen(HWND handle, POINT *point)
{
    return TRUE;
}

int GetSystemMetrics(int index)
{
    return 0;
}

int MessageBox(HWND handle, LPCSTR text, LPCSTR caption, UINT type)
{
    static const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, IDOK, "OK"},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, IDCANCEL, "Avbryt"},
    };
    SDL_MessageBoxData data = {0};
    char title[TITLE_SIZE];
    char message[MESSAGE_SIZE];
    int answer = IDOK;

    TEXT_ToUtf8(caption, title, sizeof(title));
    TEXT_ToUtf8(text, message, sizeof(message));
    data.flags = type & MB_ICONASTERISK ? SDL_MESSAGEBOX_INFORMATION : SDL_MESSAGEBOX_ERROR;
    data.window = isShown ? window : NULL;
    data.title = title;
    data.message = message;
    data.numbuttons = type & MB_OKCANCEL ? 2 : 1;
    data.buttons = buttons;
    if (!SDL_ShowMessageBox(&data, &answer))
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s: %s", title, message);
    return answer;
}

BOOL MessageBeep(UINT type)
{
    return TRUE;
}

void OutputDebugString(LPCSTR text)
{
}

int ShowCursor(BOOL show)
{
    cursorCount += show ? 1 : -1;
    if (cursorCount < 0)
        SDL_HideCursor();
    else
        SDL_ShowCursor();
    return cursorCount;
}

HCURSOR SetCursor(HCURSOR cursor)
{
    return NULL;
}

HCURSOR LoadCursor(HINSTANCE instance, LPCSTR name)
{
    return NULL;
}

HICON LoadIcon(HINSTANCE instance, LPCSTR name)
{
    return NULL;
}
