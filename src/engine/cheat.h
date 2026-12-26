#pragma once

typedef void (*CheatFunction)(void);

void CHEAT_Add(char *code, CheatFunction function, char *message, int enabled);
void CHEAT_Remove(char *code);
void CHEAT_PlaySound(void);
void CHEAT_EnterChar(int c);
void CHEAT_Init(void);
