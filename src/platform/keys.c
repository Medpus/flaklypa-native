#include "platform/keys.h"

#include "platform/gamepad.h"
#ifdef FLAKLYPA_TOUCH
#include "platform/touch.h"
#endif
#include "platform/windows.h"

#define KEY_DOWN_MASK 0x8000

static int keys_GetPadCode(SDL_Scancode scancode)
{
    static const int codes[] = {
        VK_END, VK_DOWN, VK_NEXT, VK_LEFT, 0, VK_RIGHT, VK_HOME, VK_UP, VK_PRIOR, VK_INSERT, VK_DELETE};

    return codes[scancode - SDL_SCANCODE_KP_1];
}

static int keys_GetPadNumber(SDL_Scancode scancode)
{
    if (scancode == SDL_SCANCODE_KP_PERIOD)
        return VK_DECIMAL;
    return scancode == SDL_SCANCODE_KP_0 ? VK_NUMPAD0 : VK_NUMPAD0 + 1 + scancode - SDL_SCANCODE_KP_1;
}

int KEYS_GetCode(SDL_Scancode scancode, SDL_Keycode key, SDL_Keymod modifiers)
{
    if (key >= SDLK_A && key <= SDLK_Z)
        return key - SDLK_A + 'A';
    if (key >= SDLK_0 && key <= SDLK_9)
        return key;
    if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12)
        return scancode - SDL_SCANCODE_F1 + VK_F1;
    if (scancode >= SDL_SCANCODE_KP_1 && scancode <= SDL_SCANCODE_KP_PERIOD)
        return modifiers & SDL_KMOD_NUM ? keys_GetPadNumber(scancode) : keys_GetPadCode(scancode);
    switch (scancode) {
    case SDL_SCANCODE_BACKSPACE:
        return VK_BACK;
    case SDL_SCANCODE_TAB:
        return VK_TAB;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        return VK_RETURN;
    case SDL_SCANCODE_LSHIFT:
    case SDL_SCANCODE_RSHIFT:
        return VK_SHIFT;
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL:
        return VK_CONTROL;
    case SDL_SCANCODE_ESCAPE:
    case SDL_SCANCODE_AC_BACK:
        return VK_ESCAPE;
    case SDL_SCANCODE_SPACE:
        return VK_SPACE;
    case SDL_SCANCODE_PAGEUP:
        return VK_PRIOR;
    case SDL_SCANCODE_PAGEDOWN:
        return VK_NEXT;
    case SDL_SCANCODE_END:
        return VK_END;
    case SDL_SCANCODE_HOME:
        return VK_HOME;
    case SDL_SCANCODE_LEFT:
        return VK_LEFT;
    case SDL_SCANCODE_UP:
        return VK_UP;
    case SDL_SCANCODE_RIGHT:
        return VK_RIGHT;
    case SDL_SCANCODE_DOWN:
        return VK_DOWN;
    case SDL_SCANCODE_INSERT:
        return VK_INSERT;
    case SDL_SCANCODE_DELETE:
        return VK_DELETE;
    case SDL_SCANCODE_KP_PLUS:
        return VK_ADD;
    case SDL_SCANCODE_KP_MINUS:
        return VK_SUBTRACT;
    default:
        return 0;
    }
}

short GetAsyncKeyState(int key)
{
    SDL_Keymod modifiers = SDL_GetModState();
    int count, i;
    const bool *pressed = SDL_GetKeyboardState(&count);

#ifdef FLAKLYPA_TOUCH
    if (TOUCH_IsKeyDown(key))
        return (short)KEY_DOWN_MASK;
#endif
    if (GAMEPAD_IsKeyDown(key))
        return (short)KEY_DOWN_MASK;
    for (i = 0; i < count; i++) {
        if (pressed[i] && KEYS_GetCode(i, SDL_GetKeyFromScancode(i, SDL_KMOD_NONE, true), modifiers) == key)
            return (short)KEY_DOWN_MASK;
    }
    return 0;
}
