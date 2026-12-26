#pragma once

void DEBUG_Init(void);
void DEBUG_Exit(void);
void DEBUG_Log(char *format, ...);
void DEBUG_Message(char *format, ...);
void DEBUG_Warning(char *format, ...);
void DEBUG_Error(char *format, ...);
