#pragma once

#include <time.h>

#define HISCORE_ENTRIES 10
#define HISCORE_LEVELS 4

#define HISCORE_POINTS 0
#define HISCORE_HOURS 1
#define HISCORE_HUNDREDTHS 2
#define HISCORE_TIMED (HISCORE_HOURS | HISCORE_HUNDREDTHS)
#define HISCORE_FORMAT_MASK 0xff
#define HISCORE_LOWEST_FIRST 0x100

#define HISCORE_CLOSED 0x10

typedef struct {
    char name[28];
    int date;
    int score;
} HiscoreEntry;

typedef struct {
    int level;
    int count;
    HiscoreEntry entries[HISCORE_ENTRIES];
    int position;
} HiscoreTable;

int HISCORE_Insert(HiscoreTable *table, HiscoreEntry *entry, int order);
void HISCORE_Load(char *section, int level, HiscoreTable *own, HiscoreTable *all, HiscoreTable *best, int order);
void HISCORE_Get(char *section, HiscoreTable *own, HiscoreTable *all, HiscoreTable *best, int order);
void HISCORE_SplitTime(int time, int *hours, int *minutes, int *seconds, int *hundredths);
void HISCORE_FormatDate(time_t date, char *text, int size);
void HISCORE_FormatScore(int score, int order, char *text, int size);
int HISCORE_Add(int level, int score, int *limits, int order, HiscoreEntry *entry, int *positions);
int HISCORE_ShowSection(char *section, char *title, int level, HiscoreEntry *entry, int *positions, int order);
int HISCORE_Show(char *title, int level, HiscoreEntry *entry, int *positions, int order);
void HISCORE_Submit(char *title, int level, int score, int *limits, int order, void (*callback)(int));
void HISCORE_SubmitScore(char *title, int score, int *limits, void (*callback)(int));
void HISCORE_SubmitQuizScore(char *title, int score, int *limits);
