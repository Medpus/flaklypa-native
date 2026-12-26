#include "dialogs/editbox.h"

#include <ctype.h>
#include <string.h>

#include "engine/macros.h"
#include "engine/platform.h"
#include "gui/label.h"

static int editbox_IsAllowed(EditBox *box, int c);
static int editbox_GetStart(Anim *label, Font *font, EditBox *box);
static int editbox_FindStart(Font *font, char *text, int end, int width);
static void editbox_DrawCursor(Anim *label, Font *font, EditBox *box);

void EDITBOX_Clear(EditBox *box)
{
    box->cursor = 0;
    box->start = 0;
    box->length = 0;
    memset(box->text, 0, sizeof(box->text));
}

void EDITBOX_SetText(EditBox *box, char *text)
{
    strncpy(box->text, text, box->maxLength);
    box->cursor = box->length = strlen(box->text);
}

static void editbox_MoveCursor(EditBox *box, int offset)
{
    int cursor = box->cursor + offset;

    cursor = MIN(cursor, box->length);
    box->cursor = MAX(cursor, 0);
}

int EDITBOX_AddChar(EditBox *box, int c)
{
    char *cursor;

    if (!editbox_IsAllowed(box, c))
        return 0;
    if (box->maxLength <= box->length)
        return 0;
    cursor = box->text + box->cursor;
    memmove(cursor + 1, cursor, box->length - box->cursor);
    *cursor = c;
    box->length++;
    box->cursor++;
    return 1;
}

static int editbox_IsAllowed(EditBox *box, int c)
{
    if ((box->flags & EDITBOX_ALPHANUMERIC) && isalnum(c))
        return 1;
    if ((box->flags & EDITBOX_DIGITS) && isdigit(c))
        return 1;
    if ((box->flags & EDITBOX_PUNCTUATION) && ispunct(c))
        return 1;
    if ((box->flags & EDITBOX_SPACES) && c == ' ')
        return 1;
    return 0;
}

static int editbox_Delete(EditBox *box, int count)
{
    int deleted;

    if (count >= 0) {
        deleted = MIN(count, box->length - box->cursor);
    } else {
        deleted = MIN(-count, box->cursor);
        editbox_MoveCursor(box, -deleted);
    }
    if (!deleted)
        return 0;
    box->length -= deleted;
    memmove(box->text + box->cursor, box->text + box->cursor + deleted, box->length - box->cursor);
    memset(box->text + box->length, 0, sizeof(box->text) - box->length);
    return 1;
}

int EDITBOX_KeyPress(EditBox *box, int key)
{
    switch (key) {
    case VK_LEFT:
        editbox_MoveCursor(box, -1);
        break;
    case VK_RIGHT:
        editbox_MoveCursor(box, 1);
        break;
    case VK_HOME:
        editbox_MoveCursor(box, -EDITBOX_MAX_LENGTH);
        break;
    case VK_END:
        editbox_MoveCursor(box, EDITBOX_MAX_LENGTH);
        break;
    case VK_DELETE:
        editbox_Delete(box, 1);
        break;
    case VK_BACK:
        editbox_Delete(box, -1);
        break;
    default:
        return 0;
    }
    return 1;
}

void EDITBOX_Draw(Anim *label, Font *font, EditBox *box)
{
    box->start = editbox_GetStart(label, font, box);
    LABEL_Print(label, font, box->text + box->start, ALIGN_MIDDLE);
    editbox_DrawCursor(label, font, box);
}

static int editbox_GetStart(Anim *label, Font *font, EditBox *box)
{
    Rect rect;
    Point size;
    Point text;

    SCENE_GetAnimRect(label, &rect);
    RECT_GetSize(&rect, &size.x, &size.y);
    DRAW_GetTextSize(&text.x, &text.y, font, box->text);
    if (text.x < size.x)
        return 0;
    if (box->cursor > box->start) {
        DRAW_GetTextExtent(font, box->text + box->start, box->cursor - box->start, &text.x, &text.y);
        if (text.x < size.x)
            return box->start;
        return editbox_FindStart(font, box->text, box->cursor, size.x);
    }
    return box->cursor;
}

static int editbox_FindStart(Font *font, char *text, int end, int width)
{
    int start = end;
    int i;

    for (i = end; i >= 0; i--) {
        Point size;

        DRAW_GetTextExtent(font, text + i, end - i, &size.x, &size.y);
        if (width <= size.x)
            break;
        start = i;
    }
    return start;
}

static void editbox_DrawCursor(Anim *label, Font *font, EditBox *box)
{
    SurfaceDesc desc;
    Rect rect;
    Point position;
    Point text;
    Point cursor;

    DRAW_GetTextExtent(font, box->text + box->start, box->cursor - box->start, &text.x, &text.y);
    DRAW_GetTextSize(&cursor.x, &cursor.y, font, "%c", '|');
    DRAW_GetSurfaceDesc(label->surface, &desc);
    RECT_Make(&rect, text.x, 0, cursor.x, desc.height);
    RECT_Align(&position.x, &position.y, cursor.y, cursor.y, &rect, ALIGN_CENTER | ALIGN_MIDDLE);
    DRAW_Print(label->surface, position.x, position.y, font, 0, "%c", '|');
}
