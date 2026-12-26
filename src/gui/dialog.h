#pragma once

#include "engine/draw.h"
#include "engine/rect.h"
#include "engine/scene.h"

typedef struct {
    char name[64];
    int shaded;
    int unused;
    Rect rect;
    Anim backdrop;
} Dialog;

void DIALOG_Open(Dialog *dialog, int x, int y, int z);
void DIALOG_Close(Dialog *dialog);
int DIALOG_IsOpen(Dialog *dialog);
void DIALOG_Center(int *x, int *y, int width, int height, int align);
void DIALOG_ShowShade(Rect *viewport, int z);
void DIALOG_HideShade(void);
void DIALOG_Exit(void);
void DIALOG_AddButton(Dialog *dialog, int id, int x, int y, char *normal, char *pressed, char *disabled,
    char *alternate, char *text, char *hint, int flags);
void DIALOG_AddRadioButton(Dialog *dialog, int group, int id, int x, int y, char *normal, char *pressed, char *disabled,
    char *alternate, char *text, char *hint, int flags);
void DIALOG_AddLabel(Dialog *dialog, Anim *label, int x, int y, int width, int height, int z);
void DIALOG_AddText(Dialog *dialog, Anim *label, const Rect *rect, int z, Font *font, char *text, int align);
void DIALOG_AddSlider(Dialog *dialog, int id, int x, int y, int width, int height, char *thumb, int flags);
void DIALOG_AddScrollButton(Dialog *dialog, int slider, int x, int y, char *normal, char *pressed, int flags);
