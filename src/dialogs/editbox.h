#pragma once

#include "engine/draw.h"
#include "engine/scene.h"

#define EDITBOX_MAX_LENGTH 256

#define EDITBOX_ALPHANUMERIC 0x11
#define EDITBOX_DIGITS 0x02
#define EDITBOX_PUNCTUATION 0x04
#define EDITBOX_SPACES 0x08

typedef struct {
    char text[EDITBOX_MAX_LENGTH + 1];
    int maxLength;
    int cursor;
    int start;
    int length;
    int flags;
} EditBox;

void EDITBOX_Clear(EditBox *box);
void EDITBOX_SetText(EditBox *box, char *text);
int EDITBOX_AddChar(EditBox *box, int c);
int EDITBOX_KeyPress(EditBox *box, int key);
void EDITBOX_Draw(Anim *label, Font *font, EditBox *box);
