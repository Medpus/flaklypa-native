#include "dialogs/awarddlg.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/scene.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"
#include "gui/tooltip.h"
#include "racing/race.h"

#define HANDLER_PRIORITY 50

#define DIALOG_Z 500
#define ICON_Z 501

#define DIALOG_WIDTH 317
#define DIALOG_HEIGHT 345

#define ICONS 5
#define MEDAL_ICON 4
#define FIRST_ICON_HOTSPOT 550
#define BUTTON_CLOSE 500

#define MEDAL_MASK 7
#define TEXT_SIZE 1024

#define ANAGLYPH_SECTION "anaglyph"
#define ANAGLYPH_DATA 100

#define PICTURE_GROUPS 5
#define BUTTERFLIES 15
#define FIRST_CAR_IMAGE 18

typedef struct {
    int points;
    int category;
    int count;
    int flags;
} Reward;

static const int initialAwards[AWARD_KINDS] = {0, 1, 1, 1, 255, 0, 0, 0, 0, 15};
static const int awardCounts[AWARD_KINDS] = {62, 18, 10, 8, 31, 6, 100, 15, 15, 15};
static const int butterflyNumbers[BUTTERFLIES] = {1, 0, 4, 3, 2, 5, 9, 8, 7, 10, 12, 11, 6, 13, 14};
static const Rect titleRect = {13, 8, 297, 39};
static const Rect textRect = {16, 55, 294, 221};
static const Rect iconArea = {10, 236, 297, 286};

static char *medalNames[AWARDDLG_PLATINUM + 1] = {
    "awarddlg:NONE", "awarddlg:BRONZE", "awarddlg:SILVER", "awarddlg:GOLD", "awarddlg:PLATINUM"};
static char *partNames[] = {"awarddlg:PART_1", "awarddlg:PART_2", "awarddlg:PART_3", "awarddlg:PART_4",
    "awarddlg:PART_5", "awarddlg:PART_6", "awarddlg:PART_7", "awarddlg:PART_8", "awarddlg:PART_9", "awarddlg:PART_10",
    "awarddlg:PART_11", "awarddlg:PART_12", "awarddlg:PART_13", "awarddlg:PART_14", "awarddlg:PART_15",
    "awarddlg:PART_16", "awarddlg:PART_17", "awarddlg:PART_18", "awarddlg:PART_19", "awarddlg:PART_20",
    "awarddlg:PART_21", "awarddlg:PART_22", "awarddlg:PART_23", "awarddlg:PART_24", "awarddlg:PART_25",
    "awarddlg:PART_26", "awarddlg:PART_27", "awarddlg:PART_28", "awarddlg:PART_29", "awarddlg:PART_30",
    "awarddlg:PART_31", "awarddlg:PART_32", "awarddlg:PART_33", "awarddlg:PART_34", "awarddlg:PART_35",
    "awarddlg:PART_36", "awarddlg:PART_37", "awarddlg:PART_38", "awarddlg:PART_39", "awarddlg:PART_40",
    "awarddlg:PART_41", "awarddlg:PART_42", "awarddlg:PART_43", "awarddlg:PART_44", "awarddlg:PART_45",
    "awarddlg:PART_46", "awarddlg:PART_47", "awarddlg:PART_48", "awarddlg:PART_49", "awarddlg:PART_50",
    "awarddlg:PART_51", "awarddlg:PART_52", "awarddlg:PART_53", "awarddlg:PART_54", "awarddlg:PART_55",
    "awarddlg:PART_56", "awarddlg:PART_57", "awarddlg:PART_58", "awarddlg:PART_59", "awarddlg:PART_60",
    "awarddlg:PART_61", "awarddlg:PART_62"};
static char *filmClipNames[] = {"awarddlg:FILM_1", "awarddlg:FILM_2", "awarddlg:FILM_3", "awarddlg:FILM_4",
    "awarddlg:FILM_5", "awarddlg:FILM_6", "awarddlg:FILM_7", "awarddlg:FILM_8", "awarddlg:FILM_9", "awarddlg:FILM_10",
    "awarddlg:FILM_11", "awarddlg:FILM_12", "awarddlg:FILM_13", "awarddlg:FILM_14", "awarddlg:FILM_15",
    "awarddlg:FILM_16", "awarddlg:FILM_17", "awarddlg:FILM_18"};
static char *carNames[] = {"awarddlg:CAR_1", "awarddlg:CAR_2", "awarddlg:CAR_3", "awarddlg:CAR_4", "awarddlg:CAR_5",
    "awarddlg:CAR_6", "awarddlg:CAR_7", "awarddlg:CAR_8", "awarddlg:CAR_9", "awarddlg:CAR_10"};
static char *butterflyNames[] = {"awarddlg:BUTTERFLY_1", "awarddlg:BUTTERFLY_2", "awarddlg:BUTTERFLY_3",
    "awarddlg:BUTTERFLY_4", "awarddlg:BUTTERFLY_5", "awarddlg:BUTTERFLY_6", "awarddlg:BUTTERFLY_7",
    "awarddlg:BUTTERFLY_8", "awarddlg:BUTTERFLY_9", "awarddlg:BUTTERFLY_10", "awarddlg:BUTTERFLY_11",
    "awarddlg:BUTTERFLY_12", "awarddlg:BUTTERFLY_13", "awarddlg:BUTTERFLY_14", "awarddlg:BUTTERFLY_15"};
static char *trackNames[] = {"awarddlg:TRACK_1", "awarddlg:TRACK_2", "awarddlg:TRACK_3", "awarddlg:TRACK_4",
    "awarddlg:TRACK_5", "awarddlg:TRACK_6", "awarddlg:TRACK_7", "awarddlg:TRACK_8"};
static char *imageNames[] = {"awarddlg:IMAGE_1", "awarddlg:IMAGE_2", "awarddlg:IMAGE_3", "awarddlg:IMAGE_4",
    "awarddlg:IMAGE_5", "awarddlg:IMAGE_6", "awarddlg:IMAGE_7", "awarddlg:IMAGE_8", "awarddlg:IMAGE_9",
    "awarddlg:IMAGE_10", "awarddlg:IMAGE_11", "awarddlg:IMAGE_12", "awarddlg:IMAGE_13", "awarddlg:IMAGE_14",
    "awarddlg:IMAGE_15", "awarddlg:IMAGE_16", "awarddlg:IMAGE_17", "awarddlg:IMAGE_18", "awarddlg:IMAGE_19",
    "awarddlg:IMAGE_20", "awarddlg:IMAGE_21", "awarddlg:IMAGE_22", "awarddlg:IMAGE_23", "awarddlg:IMAGE_24",
    "awarddlg:IMAGE_25", "awarddlg:IMAGE_26", "awarddlg:IMAGE_27", "awarddlg:IMAGE_28", "awarddlg:IMAGE_29",
    "awarddlg:IMAGE_30", "awarddlg:IMAGE_31"};
static char *characterNames[] = {"awarddlg:CHARACTER_1", "awarddlg:CHARACTER_2", "awarddlg:CHARACTER_3",
    "awarddlg:CHARACTER_4", "awarddlg:CHARACTER_5", "awarddlg:CHARACTER_6"};
static char *sceneNames[] = {"intro:SCENENAME", "anaglyph:SCENE_YARD", "desk:SCENENAME", "anaglyph:SCENE_PEE",
    "anaglyph:SCENE_HOUSE", "anaglyph:SCENE_TVROOM", "garage:SCENENAME", "morning:SCENENAME", "anaglyph:SCENE_OUTTENT",
    "anaglyph:SCENE_INTENT", "buildacar:SCENENAME", "tvstation:SCENENAME", "race:SCENENAME", "goodbye:SCENENAME",
    "anaglyph:SCENE_OUTRO"};
static char *anaglyphNames[] = {"awarddlg:3DIMAGE_1", "awarddlg:3DIMAGE_2", "awarddlg:3DIMAGE_3", "awarddlg:3DIMAGE_4",
    "awarddlg:3DIMAGE_5", "awarddlg:3DIMAGE_6", "awarddlg:3DIMAGE_7", "awarddlg:3DIMAGE_8", "awarddlg:3DIMAGE_9",
    "awarddlg:3DIMAGE_10", "awarddlg:3DIMAGE_11", "awarddlg:3DIMAGE_12", "awarddlg:3DIMAGE_13", "awarddlg:3DIMAGE_14",
    "awarddlg:3DIMAGE_15"};
static char *iconFiles[AWARD_KINDS] = {
    "part_%02d", "filmclip", "car", "track", "image", "character", "", "butterfly", "3dscene", "3dimage"};
static char **awardNames[] = {partNames, filmClipNames, carNames, trackNames, imageNames, characterNames, NULL,
    butterflyNames, sceneNames, anaglyphNames, NULL};
static Reward rewards[] = {{2, AWARD_IMAGES, 1, 0}, {4, AWARD_FILMCLIPS, 1, 0}, {6, AWARD_CARS, 1, 0},
    {8, AWARD_IMAGES, 1, 0}, {10, AWARD_FILMCLIPS, 1, 0}, {12, AWARD_IMAGES, 1, 0}, {14, AWARD_FILMCLIPS, 1, 0},
    {16, AWARD_CARS, 1, 0}, {18, AWARD_IMAGES, 1, 0}, {20, AWARD_FILMCLIPS, 1, 0}, {22, AWARD_IMAGES, 1, 0},
    {24, AWARD_FILMCLIPS, 1, 0}, {26, AWARD_CARS, 1, 0}, {28, AWARD_IMAGES, 1, 0}, {30, AWARD_FILMCLIPS, 1, 0},
    {32, AWARD_IMAGES, 1, 0}, {34, AWARD_FILMCLIPS, 1, 0}, {36, AWARD_CARS, 1, 0}, {38, AWARD_IMAGES, 1, 0},
    {40, AWARD_FILMCLIPS, 1, 0}, {42, AWARD_IMAGES, 1, 0}, {44, AWARD_FILMCLIPS, 1, 0}, {46, AWARD_CARS, 1, 0},
    {48, AWARD_IMAGES, 1, 0}, {50, AWARD_FILMCLIPS, 1, 0}};
static Dialog dialog = {"awarddlg", 1};
static int pictureCategories[PICTURE_GROUPS] = {
    AWARD_IMAGES, AWARD_CARS, AWARD_TRACKS, AWARD_BUTTERFLIES, AWARD_ANAGLYPHS};
static char *pictureFiles[PICTURE_GROUPS] = {"image_%02d", "car_%02d", "track_%02d", "butterfly_%02d", "3dimage_%02d"};

static Font smallFont;
static Font largeFont;
static char *tips[ICONS];
static Anim icons[ICONS];
static Anim titleLabel;
static int done;
static int result;

static int awarddlg_GetPictureGroup(int picture);
static int awarddlg_TestBit(int bits, int index);
static int awarddlg_UnlockNext(int category, int value, int *count, int *indices);
static int awarddlg_GrantBonus(int amount, int *category, int *count, int *indices);
static int awarddlg_GrantReward(int points, int *category, int *count, int *indices);
static int awarddlg_GrantScene(int *category, int *count, int flags, int *indices);
static void awarddlg_InitIcons(int x, int y);
static int awarddlg_ShowIcons(int category, int *indices, int count, int flags);
static void awarddlg_PrintText(int category, int count, char *title, char *text, int flags);
static void awarddlg_Create(int x, int y);
static int awarddlg_HandleEvent(Event *event);
static void awarddlg_MouseDown(int hotspot, int x, int y);
static void awarddlg_Enter(int hotspot);
static void awarddlg_ButtonClick(int button, int x, int y);
static void awarddlg_Close(int value);
static void awarddlg_Destroy(void);
static void awarddlg_ShowTip(int hotspot);
static void awarddlg_KeyPress(int key);
static void awarddlg_Cancel(void);

int AWARDDLG_GetButterflyNumber(int index)
{
    if (index >= 0 && index < BUTTERFLIES)
        return butterflyNumbers[index];
    return -1;
}

static int awarddlg_PictureStart(int group)
{
    int start = 0;
    int i;

    for (i = 0; i < group; i++)
        start += AWARDDLG_GetCount(pictureCategories[i]);
    return start;
}

int AWARDDLG_IsPictureUnlocked(int picture)
{
    int group = awarddlg_GetPictureGroup(picture);
    int category;

    if (group < 0)
        return 0;
    category = pictureCategories[group];
    if (category == AWARD_ANAGLYPHS)
        return 1;
    return AWARDDLG_IsUnlocked(category, AWARDDLG_Get(category), picture - awarddlg_PictureStart(group));
}

static int awarddlg_GetPictureGroup(int picture)
{
    int i;

    for (i = 0; i < PICTURE_GROUPS; i++)
        if (picture < awarddlg_PictureStart(i + 1))
            return i;
    return -1;
}

char *AWARDDLG_GetPictureTitle(int picture)
{
    int group = awarddlg_GetPictureGroup(picture);

    if (group < 0)
        return NULL;
    return AWARDDLG_GetName(pictureCategories[group], picture - awarddlg_PictureStart(group));
}

int AWARDDLG_GetPictureFile(int picture, char *file)
{
    int group = awarddlg_GetPictureGroup(picture);

    if (group < 0)
        return 0;
    sprintf(file, pictureFiles[group], picture - awarddlg_PictureStart(group) + 1);
    return 1;
}

int AWARDDLG_GetPictureCount(void)
{
    return awarddlg_PictureStart(PICTURE_GROUPS);
}

int AWARDDLG_GetPictureRange(int category, int *first, int *end)
{
    int start = 0;
    int stop = 0;
    int i;

    for (i = 0; i < PICTURE_GROUPS; i++)
        if (pictureCategories[i] == category)
            break;
    if (i < PICTURE_GROUPS) {
        start = awarddlg_PictureStart(i);
        stop = awarddlg_PictureStart(i + 1);
    }
    if (first)
        *first = start;
    if (end)
        *end = stop;
    return stop - start;
}

int AWARDDLG_Get(int category)
{
    int awards[AWARD_CATEGORIES] = {0};

    PROFILE_GetAwards(awards);
    return awards[category];
}

char *AWARDDLG_GetName(int category, int index)
{
    if (index >= 0 && index < AWARDDLG_GetCount(category)) {
        if (category == AWARD_BUTTERFLIES)
            index = AWARDDLG_GetButterflyNumber(index);
        return LANGUAGE_GetText(awardNames[category][index]);
    }
    return LANGUAGE_GetText("awarddlg:NONE");
}

int AWARDDLG_IsUnlocked(int category, int value, int index)
{
    switch (category) {
    case AWARD_PARTS:
    case AWARD_BONUS:
        return index < initialAwards[category] || index < value;
    case AWARD_FILMCLIPS:
    case AWARD_CARS:
    case AWARD_TRACKS:
    case AWARD_IMAGES:
    case AWARD_CHARACTERS:
    case AWARD_BUTTERFLIES:
        return awarddlg_TestBit(initialAwards[category], index) || awarddlg_TestBit(value, index);
    }
    return 0;
}

static int awarddlg_TestBit(int bits, int index)
{
    return (bits & (1 << index)) != 0;
}

int AWARDDLG_GetCount(int category)
{
    if (GAME_isOriginal) {
        if (category == AWARD_TRACKS)
            return RACE_ORIGINAL_TRACKS;
        if (category == AWARD_SCENES || category == AWARD_ANAGLYPHS)
            return 0;
    }
    return awardCounts[category];
}

int AWARDDLG_CountUnlocked(int category, int value)
{
    int count = 0;
    int i;

    for (i = 0; i < AWARDDLG_GetCount(category); i++)
        if (AWARDDLG_IsUnlocked(category, value, i))
            count++;
    return count;
}

int AWARDDLG_Unlock(int category, int value, int index)
{
    if (AWARDDLG_GetCount(category) > index) {
        switch (category) {
        case AWARD_PARTS:
        case AWARD_BONUS:
            if (value <= index)
                value = index + 1;
            break;
        case AWARD_FILMCLIPS:
        case AWARD_CARS:
        case AWARD_TRACKS:
        case AWARD_IMAGES:
        case AWARD_CHARACTERS:
        case AWARD_BUTTERFLIES:
            value |= 1 << index;
            break;
        }
    }
    return value;
}

int AWARDDLG_Grant(int category, int count, int flags, int *indices)
{
    int awards[AWARD_CATEGORIES] = {0};
    int granted[ICONS];
    int value;
    int i;

    if (!indices)
        indices = granted;
    PROFILE_GetAwards(awards);
    value = awards[category];
    switch (flags & AWARD_BY_INDEX) {
    case 0:
        awards[category] = awarddlg_UnlockNext(category, value, &count, indices);
        break;
    case AWARD_BY_INDEX:
        awards[category] = AWARDDLG_Unlock(category, value, count);
        *indices = count;
        count = 1;
        break;
    }
    if (category == AWARD_CARS) {
        for (i = 0; i < count; i++)
            awards[AWARD_IMAGES] = AWARDDLG_Unlock(AWARD_IMAGES, awards[AWARD_IMAGES], indices[i] + FIRST_CAR_IMAGE);
        PROFILE_SetAwards(awards);
        return count;
    }
    if (value != awards[category])
        PROFILE_SetAwards(awards);
    return count;
}

static int awarddlg_UnlockNext(int category, int value, int *count, int *indices)
{
    int found = 0;
    int i;

    for (i = 0; found < *count && i < AWARDDLG_GetCount(category); i++) {
        if (!AWARDDLG_IsUnlocked(category, value, i)) {
            value = AWARDDLG_Unlock(category, value, i);
            if (indices)
                indices[found] = i;
            found++;
        }
    }
    *count = found;
    return value;
}

int AWARDDLG_IsSceneUnlocked(int scene)
{
    int unlocked = 0;

    if (!AWARDDLG_GetCount(AWARD_SCENES))
        return 1;
    PROFILE_GetData(ANAGLYPH_SECTION, ANAGLYPH_DATA, &unlocked, sizeof(unlocked));
    return unlocked == (unlocked | (1 << scene));
}

static int awarddlg_Collect(int *category, int *count, int flags, int *indices)
{
    int granted;
    int bonus;

    if (*category == AWARD_SCENES)
        return awarddlg_GrantScene(category, count, flags, indices);
    if (*count == 0)
        return (flags & MEDAL_MASK) != 0;
    granted = AWARDDLG_Grant(*category, *count, flags, indices);
    if (granted != *count && *category == AWARD_PARTS) {
        bonus = awarddlg_GrantBonus(*count - granted, granted ? NULL : category, granted ? NULL : count,
            granted ? NULL : indices);
        if (granted)
            *count = granted;
        return granted > 0 || (flags & MEDAL_MASK) || bonus;
    }
    *count = granted;
    return granted || (flags & MEDAL_MASK);
}

static int awarddlg_GrantBonus(int amount, int *category, int *count, int *indices)
{
    int found = 0;
    int reached[ICONS];
    int granted;
    int i;

    granted = AWARDDLG_Grant(AWARD_BONUS, amount, 0, reached);
    if (granted > 0) {
        for (i = 0; i < granted; i++)
            if (awarddlg_GrantReward(reached[i], category, count, indices))
                found = 1;
    }
    return found;
}

static int awarddlg_GrantReward(int points, int *category, int *count, int *indices)
{
    int i;

    for (i = 0; i < (int)LENGTH(rewards); i++) {
        Reward *reward = &rewards[i];

        if (reward->points == points) {
            AWARDDLG_Grant(reward->category, reward->count, reward->flags, indices);
            if (category)
                *category = reward->category;
            if (count)
                *count = reward->count;
            return 1;
        }
    }
    return 0;
}

static int awarddlg_GrantScene(int *category, int *count, int flags, int *indices)
{
    int unlocked = 0;
    int updated;
    int scene;

    scene = indices[0] = *count;
    *count = 1;
    PROFILE_GetData(ANAGLYPH_SECTION, ANAGLYPH_DATA, &unlocked, sizeof(unlocked));
    updated = unlocked | (1 << scene);
    if (unlocked == updated)
        return 0;
    PROFILE_SetData(ANAGLYPH_SECTION, ANAGLYPH_DATA, &updated, sizeof(updated));
    return 1;
}

void AWARDDLG_Show(int type, char *title, char *text, int count, int flags)
{
    int indices[ICONS];
    SurfaceDesc desc;
    int x, y;

    if (awarddlg_Collect(&type, &count, flags, indices)) {
        GAME_Pause(1);
        DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
        x = (desc.width - DIALOG_WIDTH) / 2;
        y = (desc.height - DIALOG_HEIGHT) / 2;
        awarddlg_InitIcons(x, y);
        awarddlg_Create(x, y);
        awarddlg_ShowIcons(type, indices, count, flags);
        awarddlg_PrintText(type, count, title, text, flags);
        done = 0;
        result = IDOK;
        while (!done && GAME_Run())
            ;
        GAME_Pause(0);
    }
}

static void awarddlg_InitIcons(int x, int y)
{
    Point size;
    int i;

    RECT_GetSize((Rect *)&iconArea, &size.x, &size.y);
    for (i = 0; i < ICONS; i++) {
        Anim *icon = &icons[i];

        icon->animated = 0;
        icon->visible = 1;
        icon->transparent = 1;
        icon->flags = 0;
        icon->hotspot = FIRST_ICON_HOTSPOT + i;
        icon->defaultX = ROUNDF(i * ((float)size.x / ICONS)) + iconArea.left + x;
        icon->defaultY = iconArea.top + y;
    }
    memset(tips, 0, sizeof(tips));
}

static int awarddlg_ShowIcons(int category, int *indices, int count, int flags)
{
    char *medalFiles[] = {"none", "bronze", "silver", "gold", "platinum"};
    char file[64];
    int medal = flags & MEDAL_MASK;
    int limit = ICONS;
    int i;

    if (medal) {
        tips[MEDAL_ICON] = LANGUAGE_GetText(medalNames[medal]);
        sprintf(icons[MEDAL_ICON].name, "..\\..\\common\\bitmap\\award\\%s", medalFiles[medal]);
        SCENE_AddAnim(&icons[MEDAL_ICON], -1, -1, ICON_Z);
        SCENE_SetAnimHotspot(&icons[MEDAL_ICON], HOTSPOT_RECT, 0, NULL);
        limit = MEDAL_ICON;
    }
    count = CLAMP(count, 0, limit);
    for (i = 0; i < count; i++) {
        Anim *icon = &icons[i];

        tips[i] = AWARDDLG_GetName(category, indices[i]);
        sprintf(file, iconFiles[category], indices[i] + 1);
        sprintf(icon->name, "..\\..\\common\\bitmap\\award\\%s", file);
        SCENE_AddAnim(icon, -1, -1, ICON_Z);
        SCENE_SetAnimHotspot(icon, HOTSPOT_RECT, 0, NULL);
    }
    return count;
}

static void awarddlg_PrintText(int category, int count, char *title, char *text, int flags)
{
    char buffer[TEXT_SIZE] = {0};

    if (!title) {
        title = LANGUAGE_GetText("awarddlg:TITLE_DEFAULT");
        switch (category) {
        case AWARD_IMAGES:
            title = LANGUAGE_GetText("awarddlg:TITLE_IMAGE");
            break;
        case AWARD_FILMCLIPS:
            title = LANGUAGE_GetText("awarddlg:TITLE_FILMCLIP");
            break;
        case AWARD_CARS:
            title = LANGUAGE_GetText("awarddlg:TITLE_CAR");
            break;
        case AWARD_TRACKS:
            title = LANGUAGE_GetText("awarddlg:TITLE_TRACK");
            break;
        }
        switch (flags & MEDAL_MASK) {
        case AWARDDLG_BRONZE:
            title = LANGUAGE_GetText("awarddlg:TITLE_BRONZE");
            break;
        case AWARDDLG_SILVER:
            title = LANGUAGE_GetText("awarddlg:TITLE_SILVER");
            break;
        case AWARDDLG_GOLD:
            title = LANGUAGE_GetText("awarddlg:TITLE_GOLD");
            break;
        case AWARDDLG_PLATINUM:
            title = LANGUAGE_GetText("awarddlg:TITLE_PLATINUM");
            break;
        }
    }
    if (!text) {
        switch (category) {
        case AWARD_PARTS:
            text = LANGUAGE_GetText("awarddlg:DESC_CARPART");
            break;
        case AWARD_IMAGES:
            text = LANGUAGE_GetText("awarddlg:DESC_IMAGE");
            break;
        case AWARD_FILMCLIPS:
            text = LANGUAGE_GetText("awarddlg:DESC_FILMCLIP");
            break;
        case AWARD_CARS:
            text = LANGUAGE_GetText("awarddlg:DESC_CAR");
            break;
        case AWARD_TRACKS:
            text = LANGUAGE_GetText("awarddlg:DESC_TRACK");
            break;
        }
        switch (flags & MEDAL_MASK) {
        case AWARDDLG_BRONZE:
            text = LANGUAGE_GetText("awarddlg:DESC_BRONZE");
            break;
        case AWARDDLG_SILVER:
            text = LANGUAGE_GetText("awarddlg:DESC_SILVER");
            break;
        case AWARDDLG_GOLD:
            text = LANGUAGE_GetText("awarddlg:DESC_GOLD");
            break;
        case AWARDDLG_PLATINUM:
            text = LANGUAGE_GetText("awarddlg:DESC_PLATINUM");
            break;
        }
    }
    if (title)
        DIALOG_AddText(&dialog, &titleLabel, (Rect *)&titleRect, ICON_Z, &largeFont, title,
            ALIGN_CENTER | ALIGN_MIDDLE);
    if (text) {
        sprintf(buffer, "%s\n\n%s", text, LANGUAGE_GetText("awarddlg:AWARDBELOW"));
        DRAW_PrintWrapped(dialog.backdrop.surface, (Rect *)&textRect, &smallFont, 0, buffer);
    }
}

static void awarddlg_Create(int x, int y)
{
    Font *previousFont;
    int previousZ;

    BITFONT_Load(&smallFont, "Amerigo BT_10_");
    BITFONT_Load(&largeFont, "Amerigo BT_14_");
    previousFont = BUTTON_SetFont(&smallFont);
    previousZ = BUTTON_SetZ(ICON_Z);
    DIALOG_Open(&dialog, x, y, DIALOG_Z);
    DIALOG_AddButton(&dialog, BUTTON_CLOSE, 216, 297, "button_0", "button_1", NULL, NULL,
        LANGUAGE_GetText("interfaceh:CLOSE"), NULL, 0);
    BUTTON_SetFont(previousFont);
    BUTTON_SetZ(previousZ);
    HANDLER_Add(HANDLER_PRIORITY, awarddlg_HandleEvent);
}

void AWARDDLG_ShowGameWon(int difficulty, int count)
{
    char *title = NULL;
    char *text = NULL;

    switch (difficulty) {
    case AWARDDLG_EASY:
        title = LANGUAGE_GetText("awarddlg:TITLE_EASY");
        text = LANGUAGE_GetText("awarddlg:DESC_EASY");
        break;
    case AWARDDLG_MEDIUM:
        title = LANGUAGE_GetText("awarddlg:TITLE_MEDIUM");
        text = LANGUAGE_GetText("awarddlg:DESC_MEDIUM");
        break;
    case AWARDDLG_HARD:
        title = LANGUAGE_GetText("awarddlg:TITLE_HARD");
        text = LANGUAGE_GetText("awarddlg:DESC_HARD");
        break;
    }
    AWARDDLG_Show(AWARD_PARTS, title, text, count, 0);
}

void AWARDDLG_ShowFact(void)
{
    AWARDDLG_Show(AWARD_PARTS, LANGUAGE_GetText("awarddlg:TITLE_FACT"), LANGUAGE_GetText("awarddlg:DESC_FACT"), 1, 0);
}

void AWARDDLG_ShowHidden(void)
{
    AWARDDLG_Show(AWARD_PARTS, LANGUAGE_GetText("awarddlg:TITLE_HIDDEN"), LANGUAGE_GetText("awarddlg:DESC_HIDDEN"), 1,
        0);
}

void AWARDDLG_ShowJigsaw(void)
{
    AWARDDLG_Show(AWARD_PARTS, LANGUAGE_GetText("awarddlg:TITLE_JIGSAW"), LANGUAGE_GetText("awarddlg:DESC_JIGSAW"), 1,
        0);
}

void AWARDDLG_ShowScene(int scene)
{
    if (!AWARDDLG_GetCount(AWARD_SCENES))
        return;
    AWARDDLG_Show(AWARD_SCENES, LANGUAGE_GetText("awarddlg:TITLE_3DSCENE"), LANGUAGE_GetText("awarddlg:DESC_3DSCENE"),
        scene, AWARD_BY_INDEX);
}

static int awarddlg_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_MOUSE_DOWN:
    case EVENT_RIGHT_MOUSE_DOWN:
        awarddlg_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        BUTTON_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        awarddlg_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        awarddlg_KeyPress(event->position);
        break;
    case EVENT_TICK:
        TOOLTIP_Update();
        break;
    case EVENT_TOOLTIP:
        awarddlg_ShowTip(event->position);
        break;
    case EVENT_HOTSPOT_ENTER:
        awarddlg_Enter(event->hotspot);
        break;
    case EVENT_HOTSPOT_LEAVE:
        BUTTON_Leave(event->hotspot);
        break;
    case EVENT_END_SCENE:
        awarddlg_Cancel();
        return 0;
    }
    return 1;
}

static void awarddlg_MouseDown(int hotspot, int x, int y)
{
    BUTTON_MouseDown(hotspot, x, y);
    TOOLTIP_MouseDown(hotspot, x, y);
}

static void awarddlg_Enter(int hotspot)
{
    BUTTON_Enter(hotspot);
    TOOLTIP_Enter(hotspot);
}

static void awarddlg_ButtonClick(int button, int x, int y)
{
    if (button == BUTTON_CLOSE)
        awarddlg_Close(IDOK);
}

static void awarddlg_Close(int value)
{
    awarddlg_Destroy();
    done = 1;
    result = value;
}

static void awarddlg_Destroy(void)
{
    int i;

    for (i = 0; i < ICONS; i++)
        if (SCENE_IsAdded(&icons[i]))
            SCENE_RemoveAnim(&icons[i]);
    BUTTON_Destroy(BUTTON_CLOSE);
    LABEL_Destroy(&titleLabel);
    DRAW_DestroyFont(&smallFont);
    DRAW_DestroyFont(&largeFont);
    HANDLER_Remove(HANDLER_PRIORITY, awarddlg_HandleEvent);
    DIALOG_Close(&dialog);
}

static void awarddlg_ShowTip(int hotspot)
{
    if (hotspot >= FIRST_ICON_HOTSPOT && hotspot < FIRST_ICON_HOTSPOT + ICONS)
        TOOLTIP_Show(tips[hotspot - FIRST_ICON_HOTSPOT]);
}

static void awarddlg_KeyPress(int key)
{
    switch (key) {
    case VK_RETURN:
        awarddlg_Close(IDOK);
        break;
    case VK_ESCAPE:
        awarddlg_Close(IDCANCEL);
        break;
    }
}

static void awarddlg_Cancel(void)
{
    awarddlg_Close(IDCANCEL);
    TOOLTIP_Hide();
}
