#pragma once

void SUBTITLE_Load(void);
void SUBTITLE_SetLanguage(char *code);
void SUBTITLE_GetLanguage(char *code);
int SUBTITLE_IsEnabled(void);
int SUBTITLE_SetEnabled(int enable);
void SUBTITLE_Init(void);
void SUBTITLE_EndScene(void);
