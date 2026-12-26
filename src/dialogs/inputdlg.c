#include "dialogs/inputdlg.h"

#include <stddef.h>
#include <string.h>

#include "dialogs/editbox.h"
#include "engine/bitfont.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"
#include "platform/window.h"

#define HANDLER_PRIORITY 50

#define DIALOG_Z 500
#define BUTTON_Z (DIALOG_Z + 5)
#define LABEL_Z (DIALOG_Z + 10)

#define LABEL_LEFT 11
#define LABEL_WIDTH 281
#define TITLE_TOP 5
#define TITLE_HEIGHT 18
#define TEXT_TOP 30
#define TEXT_HEIGHT 33

#define OK_LEFT 15
#define CANCEL_LEFT 204
#define BUTTON_TOP 69

#define OK_BUTTON 201
#define CANCEL_BUTTON 202

#define KEY_ENTER 13
#define KEY_ESCAPE 27

static Dialog dialog = {"name", 1};

static Anim textLabel;
static EditBox editBox;
static Anim titleLabel;
static Font largeFont;
static Font smallFont;
static int result;
static int done;

static void inputdlg_Open(int x, int y, char *title, char *text, int maxLength, int flags);
static void inputdlg_CreateButtons(void);
static int inputdlg_HandleEvent(Event *event);
static void inputdlg_EnterChar(int c);
static void inputdlg_KeyPress(int key);
static void inputdlg_Answer(int answer);
static void inputdlg_Close(void);
static void inputdlg_ButtonClick(int hotspot, int x, int y);
static void inputdlg_Cancel(void);

int INPUTDLG_Show(int x, int y, char *title, char *text, int maxLength, int flags, char *answer)
{
    GAME_Pause(1);
    inputdlg_Open(x, y, title, text, maxLength, flags);
    done = 0;
    result = INPUTDLG_CANCEL;
    do {
    } while (GAME_Run() && !done);
    if (result == INPUTDLG_OK)
        strncpy(answer, editBox.text, maxLength);
    GAME_Pause(0);
    return result;
}

static void inputdlg_Open(int x, int y, char *title, char *text, int maxLength, int flags)
{
    EDITBOX_Clear(&editBox);
    editBox.maxLength = MIN(maxLength, EDITBOX_MAX_LENGTH);
    editBox.flags = flags;
    if (text)
        EDITBOX_SetText(&editBox, text);
    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&largeFont, "Amerigo BT_14_");
    DIALOG_Open(&dialog, x, y, DIALOG_Z);
    DIALOG_AddLabel(&dialog, &titleLabel, LABEL_LEFT, TITLE_TOP, LABEL_WIDTH, TITLE_HEIGHT, LABEL_Z);
    DIALOG_AddLabel(&dialog, &textLabel, LABEL_LEFT, TEXT_TOP, LABEL_WIDTH, TEXT_HEIGHT, LABEL_Z);
    inputdlg_CreateButtons();
    LABEL_Print(&titleLabel, &smallFont, title, ALIGN_MIDDLE);
    EDITBOX_Draw(&textLabel, &largeFont, &editBox);
    HANDLER_Add(HANDLER_PRIORITY, inputdlg_HandleEvent);
    WINDOW_ShowKeyboard(1);
}

static void inputdlg_CreateButtons(void)
{
    BUTTON_SetFont(&smallFont);
    BUTTON_SetZ(BUTTON_Z);
    DIALOG_AddButton(&dialog, OK_BUTTON, OK_LEFT, BUTTON_TOP, NULL, "ok_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:OK"), NULL, 0);
    DIALOG_AddButton(&dialog, CANCEL_BUTTON, CANCEL_LEFT, BUTTON_TOP, NULL, "cancel_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:CANCEL"), NULL, 0);
}

static int inputdlg_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_END_SCENE:
        inputdlg_Cancel();
        return 0;
    case EVENT_HOTSPOT_ENTER:
        BUTTON_Enter(event->hotspot);
        return 0;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        return 0;
    case EVENT_MOUSE_DOWN:
        BUTTON_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        inputdlg_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        inputdlg_KeyPress(event->position);
        break;
    case EVENT_ENTER_CHAR:
        inputdlg_EnterChar(event->position);
        break;
    }
    return 1;
}

static void inputdlg_EnterChar(int c)
{
    if (EDITBOX_AddChar(&editBox, c))
        EDITBOX_Draw(&textLabel, &largeFont, &editBox);
}

static void inputdlg_KeyPress(int key)
{
    if (EDITBOX_KeyPress(&editBox, key))
        EDITBOX_Draw(&textLabel, &largeFont, &editBox);
    switch (key) {
    case KEY_ENTER:
        inputdlg_Answer(INPUTDLG_OK);
        break;
    case KEY_ESCAPE:
        inputdlg_Answer(INPUTDLG_CANCEL);
        break;
    }
}

static void inputdlg_Answer(int answer)
{
    inputdlg_Close();
    done = 1;
    result = answer;
}

static void inputdlg_Close(void)
{
    if (DIALOG_IsOpen(&dialog)) {
        DRAW_DestroyFont(&smallFont);
        DRAW_DestroyFont(&largeFont);
        BUTTON_Destroy(OK_BUTTON);
        BUTTON_Destroy(CANCEL_BUTTON);
        LABEL_Destroy(&titleLabel);
        LABEL_Destroy(&textLabel);
        WINDOW_ShowKeyboard(0);
        HANDLER_Remove(HANDLER_PRIORITY, inputdlg_HandleEvent);
        DIALOG_Close(&dialog);
    }
}

static void inputdlg_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case OK_BUTTON:
        inputdlg_Answer(INPUTDLG_OK);
        break;
    case CANCEL_BUTTON:
        inputdlg_Answer(INPUTDLG_CANCEL);
        break;
    }
}

static void inputdlg_Cancel(void)
{
    inputdlg_Answer(INPUTDLG_CANCEL);
}
