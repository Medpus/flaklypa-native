#pragma once

#include <time.h>

#include "engine/handler.h"
#include "engine/scene.h"

typedef struct Timer Timer;

void EVENT_Init(void);
void EVENT_SetScene(Scene *scene);
int EVENT_SetMousePosition(int x, int y);
void EVENT_BeginDrag(Anim *anim, intptr_t data);
void EVENT_CancelDrop(void);
void EVENT_Drop(void);
int EVENT_IsDragging(void);
void EVENT_RefreshCursor(int unused);
void EVENT_SetCursor(const char *name);
time_t EVENT_GetDate(time_t *seconds, struct tm *date);
void EVENT_StopTime(void);
void EVENT_StartTime(void);
int EVENT_GetTime(void);
Timer *EVENT_AddTimer(int time, int interval, intptr_t data);
void EVENT_RemoveTimer(Timer *timer);
void EVENT_RemoveAllTimers(void);
void EVENT_SkipTimers(void);
int EVENT_Random(int count);
int EVENT_RandomRange(int first, int end);
int EVENT_OneIn(int count);
void EVENT_MouseDown(int x, int y);
void EVENT_DoubleClick(int x, int y);
void EVENT_RightMouseDown(int x, int y);
void EVENT_MouseMove(int x, int y);
void EVENT_MouseDrag(int x, int y);
void EVENT_MouseUp(int x, int y);
void EVENT_KeyPress(int key);
void EVENT_EnterChar(int c);
void EVENT_KeyRelease(int key);
void EVENT_AnimStarted(Anim *anim);
void EVENT_AnimFinished(Anim *anim);
void EVENT_BeginScene(intptr_t data);
void EVENT_EndScene(void);
void EVENT_Tick(void);
void EVENT_FrameDrawn(void);
void EVENT_GetMousePosition(int *x, int *y);
void EVENT_GetHotspot(int *hotspot);
int EVENT_IsKeyDown(int key);
