#pragma once

#define INPUTDLG_OK 1
#define INPUTDLG_CANCEL 2

int INPUTDLG_Show(int x, int y, char *title, char *text, int maxLength, int flags, char *answer);
