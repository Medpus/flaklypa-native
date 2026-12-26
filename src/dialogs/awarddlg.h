#pragma once

enum {
    AWARD_PARTS,
    AWARD_FILMCLIPS,
    AWARD_CARS,
    AWARD_TRACKS,
    AWARD_IMAGES,
    AWARD_CHARACTERS,
    AWARD_BONUS,
    AWARD_BUTTERFLIES,
    AWARD_CATEGORIES,
    AWARD_SCENES = AWARD_CATEGORIES,
    AWARD_ANAGLYPHS,
    AWARD_KINDS
};

#define AWARD_BY_INDEX 0x10

enum {
    AWARDDLG_NO_MEDAL,
    AWARDDLG_BRONZE,
    AWARDDLG_SILVER,
    AWARDDLG_GOLD,
    AWARDDLG_PLATINUM
};

enum {
    AWARDDLG_EASY,
    AWARDDLG_MEDIUM,
    AWARDDLG_HARD
};

int AWARDDLG_GetButterflyNumber(int index);
int AWARDDLG_IsPictureUnlocked(int picture);
char *AWARDDLG_GetPictureTitle(int picture);
int AWARDDLG_GetPictureFile(int picture, char *file);
int AWARDDLG_GetPictureCount(void);
int AWARDDLG_GetPictureRange(int category, int *first, int *end);
int AWARDDLG_Get(int category);
char *AWARDDLG_GetName(int category, int index);
int AWARDDLG_IsUnlocked(int category, int value, int index);
int AWARDDLG_GetCount(int category);
int AWARDDLG_CountUnlocked(int category, int value);
int AWARDDLG_Unlock(int category, int value, int index);
int AWARDDLG_Grant(int category, int count, int flags, int *indices);
int AWARDDLG_IsSceneUnlocked(int scene);
void AWARDDLG_Show(int type, char *title, char *text, int count, int flags);
void AWARDDLG_ShowGameWon(int difficulty, int count);
void AWARDDLG_ShowFact(void);
void AWARDDLG_ShowHidden(void);
void AWARDDLG_ShowJigsaw(void);
void AWARDDLG_ShowScene(int scene);
