#pragma once

#define LANGUAGE_CODE_SIZE 8

extern char LANGUAGE_code[LANGUAGE_CODE_SIZE];

void LANGUAGE_Load(void);
void LANGUAGE_Unload(void);
char *LANGUAGE_GetText(char *key);
void LANGUAGE_GetCode(char *code);
void LANGUAGE_SetCode(char *code);
int LANGUAGE_IsCode(char *code);
