#pragma once

#include "engine/draw.h"

#define MSGDLG_OK 1
#define MSGDLG_CANCEL 2
#define MSGDLG_YES 4
#define MSGDLG_NO 8
#define MSGDLG_CLOSE 16

int MSGDLG_Show(char *title, char *text, int buttons);
int MSGDLG_IsOpen(void);
Surface *MSGDLG_CreateFrame(int width, int height, Surface *tiles, const Rect *margins);
