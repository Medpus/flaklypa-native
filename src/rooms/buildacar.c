#include "rooms/buildacar.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/msgdlg.h"
#include "dialogs/navigate.h"
#include "engine/bitfont.h"
#include "engine/cheat.h"
#include "engine/config.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/rect.h"
#include "gui/button.h"
#include "gui/dialog.h"
#include "gui/label.h"
#include "gui/subtitle.h"
#include "gui/tooltip.h"

#define MAX_STAGE_PARTS 14
#define TOTAL_PARTS 62
#define TEXT_SIZE 32
#define TEXT_ALIGN (ALIGN_CENTER | ALIGN_MIDDLE)
#define FIRST_STAGE_PARTS 13
#define DATA_CAR 0
#define DATA_NARRATIONS 1
#define REWARD_RACE 20
#define REWARD_UPGRADE 21
#define STAGE_Z -10
#define PART_Z 5
#define MOUSE_PART_Z 100
#define SHADE_Z 149
#define FRAME_Z 150
#define FILM_Z 151
#define MENU_HOTSPOT 100
#define HINT_INTERVAL 200
#define HINT_BLINKS 3
#define MENU_PARTS(stage) CLAMP(car.partsWon - stageStart[stage] + 1, 0, stageParts[stage])

enum {
    BUTTON_HINT_PART = 5,
    BUTTON_NEXT,
    BUTTON_PREVIOUS,
    BUTTON_DEMOLISH
};

typedef struct {
    int partsWon;
    int partsBuilt;
    int stage;
    int finishedStages;
    int placed;
} Car;

typedef struct {
    int part;
    int category;
    int count;
    int flags;
} Reward;

static int buildacar_HandleEvent(Event *event);
static void buildacar_Begin(intptr_t data);
static void buildacar_PrintMissing(int count);
static void buildacar_InitMenuParts(void);
static void buildacar_InitParts(int animated, int visible, int transparent, int flags, int hotspot, int hotspotStep,
    int count, Anim *anims);
static void buildacar_InitCarParts(void);
static void buildacar_ShowStage(int stage);
static void buildacar_PlayNarration(int stage);
static void buildacar_StopNarration(void);
static void buildacar_PrintStage(int stage);
static void buildacar_PrintProgress(void);
static int buildacar_CountParts(void);
static void buildacar_PrintStagePercent(int percent);
static void buildacar_PrintTotalPercent(int percent);
static int buildacar_IsStageComplete(void);
static int buildacar_IsPlaced(int stage, int parts);
static void buildacar_ShowStageImage(int stage);
static void buildacar_ShowMenu(int stage);
static void buildacar_RemoveParts(int count, Anim *anims);
static int buildacar_IsPartPlaced(int stage, int part);
static void buildacar_ShowPlacedParts(int stage);
static void buildacar_AddPart(int part);
static void buildacar_SetPartImage(char *name, int part);
static int buildacar_IsSupportMissing(int part);
static void buildacar_RefreshSupported(int support);
static void buildacar_HideStageAnims(int stage);
static void buildacar_PlayStageAnims(int stage);
static void buildacar_CreateControls(void);
static void buildacar_ShowCar(void);
static int buildacar_IsShowingCar(void);
static void buildacar_End(void);
static void buildacar_ButtonClick(int button, int x, int y);
static void buildacar_ChangeStage(int step);
static void buildacar_ShowHint(void);
static void buildacar_HintPart(int part);
static void buildacar_HintNextPart(void);
static int buildacar_FindNextPart(void);
static void buildacar_Demolish(void);
static void buildacar_MouseDown(int hotspot, int x, int y);
static int buildacar_FindMenuPart(int x, int y);
static void buildacar_HideCar(void);
static void buildacar_Drop(int hotspot, int x, int y, Anim *anim, int part);
static void buildacar_PlaySound(char *name);
static void buildacar_PlacePart(int part);
static void buildacar_GiveRewards(int first, int count);
static int buildacar_FindReward(int part);
static void buildacar_ShowTooltip(int hotspot);
static void buildacar_Timer(int position, intptr_t part);
static void buildacar_RemovePart(int part);
static void buildacar_RightMouseDown(int hotspot, int x, int y);
static void buildacar_AnimFinished(Anim *anim);
static int buildacar_IsNarration(Anim *anim);
static void buildacar_KeyPress(int key);

static const int stageParts[] = {FIRST_STAGE_PARTS, 13, 14, 12, 10};
static const int stageStart[] = {1, 14, 27, 41, 53};
static const Rect stage1MenuRects[] = {{550, 487, 786, 531}, {330, 570, 506, 586}, {241, 490, 269, 574},
    {390, 484, 438, 552}, {338, 487, 382, 547}, {548, 548, 788, 596}, {170, 504, 222, 580}, {276, 488, 328, 576},
    {447, 496, 487, 556}, {498, 497, 542, 561}, {28, 536, 96, 580}, {115, 533, 159, 573}, {8, 490, 164, 522}};
static const Rect stage2MenuRects[] = {{341, 508, 417, 584}, {24, 483, 160, 579}, {590, 482, 634, 582},
    {654, 523, 682, 583}, {508, 531, 576, 575}, {690, 507, 778, 587}, {183, 483, 207, 547}, {233, 478, 309, 554},
    {318, 486, 470, 506}, {189, 558, 237, 590}, {463, 516, 487, 580}, {643, 477, 691, 509}, {499, 478, 571, 522}};
static const Rect stage3MenuRects[] = {{18, 480, 134, 552}, {715, 477, 783, 545}, {542, 518, 586, 590},
    {126, 569, 206, 585}, {593, 476, 705, 528}, {697, 552, 781, 592}, {452, 515, 520, 591}, {233, 491, 305, 587},
    {53, 556, 97, 588}, {155, 479, 223, 555}, {461, 479, 553, 519}, {606, 548, 686, 588}, {312, 475, 380, 547},
    {372, 529, 440, 597}};
static const Rect stage4MenuRects[] = {{387, 492, 515, 536}, {55, 491, 147, 535}, {299, 546, 391, 586},
    {645, 491, 725, 543}, {239, 489, 367, 553}, {163, 501, 211, 549}, {542, 493, 574, 525}, {68, 553, 144, 577},
    {648, 558, 724, 582}, {516, 523, 628, 583}, {408, 542, 504, 582}, {207, 545, 247, 589}};
static const Rect stage5MenuRects[] = {{29, 489, 229, 561}, {617, 491, 649, 583}, {251, 486, 295, 586},
    {513, 546, 605, 590}, {660, 487, 768, 531}, {539, 489, 579, 533}, {328, 483, 344, 587}, {379, 486, 491, 530},
    {374, 543, 486, 591}, {705, 536, 753, 588}};
static const Rect stage1CarRects[] = {{268, 244, 560, 328}, {412, 286, 516, 334}, {358, 293, 442, 357},
    {396, 285, 500, 353}, {398, 320, 462, 364}, {415, 259, 627, 371}, {535, 182, 627, 262}, {476, 206, 620, 294},
    {442, 203, 502, 259}, {423, 228, 475, 304}, {581, 230, 657, 282}, {291, 306, 319, 334}, {130, 321, 338, 425}};
static const Rect stage2CarRects[] = {{567, 157, 703, 297}, {352, 139, 564, 307}, {286, 138, 502, 294},
    {587, 169, 631, 269}, {509, 273, 677, 361}, {502, 147, 622, 347}, {461, 238, 509, 346}, {379, 254, 523, 418},
    {481, 242, 733, 438}, {580, 238, 704, 302}, {570, 296, 682, 392}, {535, 283, 627, 355}, {233, 109, 289, 193}};
static const Rect stage3CarRects[] = {{239, 131, 391, 275}, {495, 148, 639, 304}, {493, 109, 741, 313},
    {536, 161, 760, 205}, {233, 125, 589, 381}, {540, 162, 688, 322}, {561, 211, 765, 383}, {420, 29, 584, 265},
    {518, 222, 594, 298}, {483, 250, 691, 426}, {465, 200, 561, 352}, {382, 239, 602, 291}, {384, 176, 520, 412},
    {258, 249, 410, 433}};
static const Rect stage4CarRects[] = {{481, 87, 633, 195}, {445, 128, 577, 264}, {369, 193, 501, 305},
    {381, 125, 581, 269}, {147, 179, 483, 347}, {500, 223, 616, 319}, {429, 253, 473, 301}, {265, 270, 397, 330},
    {380, 214, 512, 270}, {129, 292, 397, 380}, {289, 286, 441, 362}, {154, 242, 238, 306}};
static const Rect stage5CarRects[] = {{233, 175, 545, 347}, {296, 248, 416, 312}, {228, 173, 536, 289},
    {132, 224, 244, 300}, {244, 126, 412, 214}, {226, 207, 266, 287}, {274, 178, 430, 302}, {249, 265, 381, 349},
    {263, 248, 499, 360}, {393, 177, 473, 261}};
static const int stage1Needs[] = {-1, -1, -1, -1, -1, -1, -1, -1, 7, -1, 7, -1, -1};
static const int stage2Needs[] = {-1, -1, 1, -1, -1, -1, -1, -1, 4, 4, 4, 4, -1};
static const int stage3Needs[] = {-1, -1, 4, 4, -1, 4, -1, 4, 4, -1, 4, 4, 4, -1};
static const int stage4Needs[] = {-1, -1, -1, 1, -1, -1, 4, 4, 4, -1, 7, 9};
static const int stage5Needs[] = {-1, 0, 0, -1, -1, 0, 0, 1, -1, 8};
static const int noSupports[] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static const int stage4Supports[] = {-1, -1, 1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static const Rect stageRect = {0, 455, 114, 472};
static const Rect percentRect = {115, 455, 332, 472};
static const Rect totalRect = {333, 455, 617, 472};
static const Rect missingRect = {618, 455, 799, 472};

static const Rect *menuRects[] = {stage1MenuRects, stage2MenuRects, stage3MenuRects, stage4MenuRects, stage5MenuRects};
static const Rect *carRects[] = {stage1CarRects, stage2CarRects, stage3CarRects, stage4CarRects, stage5CarRects};
static const int *needs[] = {stage1Needs, stage2Needs, stage3Needs, stage4Needs, stage5Needs};
static const int *supports[] = {noSupports, noSupports, noSupports, stage4Supports, noSupports};
static Reward rewards[] = {{4, AWARD_IMAGES, 1}, {9, AWARD_FILMCLIPS, 1}, {13, REWARD_RACE}, {17, AWARD_IMAGES, 1},
    {20, AWARD_CARS, 1}, {23, AWARD_FILMCLIPS, 1}, {25, AWARD_CARS, 1}, {26, REWARD_UPGRADE}, {28, AWARD_IMAGES, 1},
    {31, AWARD_FILMCLIPS, 1}, {33, AWARD_CARS, 1}, {35, AWARD_IMAGES, 1}, {37, AWARD_FILMCLIPS, 1}, {39, AWARD_CARS, 1},
    {40, REWARD_UPGRADE}, {42, AWARD_IMAGES, 1}, {44, AWARD_FILMCLIPS, 1}, {46, AWARD_CARS, 1}, {48, AWARD_IMAGES, 1},
    {50, AWARD_FILMCLIPS, 1}, {51, AWARD_CARS, 1}, {52, REWARD_UPGRADE}, {53, AWARD_IMAGES, 1},
    {54, AWARD_FILMCLIPS, 1}, {55, AWARD_IMAGES, 1}, {56, AWARD_FILMCLIPS, 1}, {57, AWARD_CARS, 1},
    {58, AWARD_IMAGES, 1}, {59, AWARD_FILMCLIPS, 1}, {60, AWARD_IMAGES, 1}, {61, AWARD_FILMCLIPS, 1},
    {62, REWARD_UPGRADE}};
static Anim frame = {"frame", 0, 1, 0, 1, 0, 173, 50};
static Anim iltempo = {"iltempo", 1, 1, 0, 1, 0, 208, 83};
static Anim fanfare1 = {"fanfare1", 1};
static Anim fanfare2 = {"fanfare2", 1};
static Anim narrator001 = {"S10AN-NAR-001", 1};
static Anim narrator002 = {"S10AN-NAR-002", 1};
static Anim narrator003 = {"S10AN-NAR-003", 1};
static Anim narrator004 = {"S10AN-NAR-004", 1};
static Anim narrator005 = {"S10AN-NAR-005", 1};
static Anim *narrators[] = {&narrator001, &narrator002, &narrator003, &narrator004, &narrator005};
static Anim stage1snd = {"stage1snd", 1, 0, 0, 1};
static Anim stage1b = {"stage1b", 1, 1, 1, 1, 0, 640, -1};
static Anim stage1c = {"stage1c", 1, 1, 1, 1, 0, 733, 53};
static Anim stage1d = {"stage1d", 1, 1, 1, 1, 0, 58};
static Anim stage1e = {"stage1e", 1, 1, 1, 1, 0, 331, 88};
static Anim stage3snd = {"stage3snd", 1, 0, 0, 1};
static Anim stage3a = {"stage3a", 1, 1, 1, 1, 0, 579, -1};
static Anim stage4snd = {"stage4snd", 1, 0, 0, 1};
static Anim stage4a = {"stage4a", 1, 1, 1, 1, 0, 200, -3};
static Anim stage4c = {"stage4c", 1, 1, 1, 1, 0, 779, 69};
static Anim stage4d = {"stage4d", 1, 1, 1, 1, 0, 460, 13};
static Anim stage5snd = {"stage5snd", 1, 0, 0, 1};
static Anim stage5b = {"stage5b", 1, 1, 1, 1, 0, 398, -1};
static Anim stage5c = {"stage5c", 1, 1, 1, 1, 0, 25};
static Anim *stage1Anims[] = {&stage1snd, &stage1b, &stage1c, &stage1d, &stage1e, NULL};
static Anim *stage3Anims[] = {&stage3snd, &stage3a, NULL};
static Anim *stage4Anims[] = {&stage4snd, &stage4a, &stage4c, &stage4d, NULL};
static Anim *stage5Anims[] = {&stage5snd, &stage5b, &stage5c, NULL};
static Anim **stageAnims[] = {stage1Anims, NULL, stage3Anims, stage4Anims, stage5Anims};
static Anim mousePart = {" ", 0, 1, 1};
static Anim stageImage = {" ", 0, 1};
static Anim unused = {" ", 0, 1, 1};

Scene BUILDACAR_scene = {SCENE_STORY, "buildacar", "menu", "buildacar:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, buildacar_HandleEvent, 0};

static int selectedPart;
static Anim totalLabel;
static Font font;
static Timer *hintTimer;
static Anim stageLabel;
static int hintBlinks;
static Anim missingLabel;
static Anim menuParts[MAX_STAGE_PARTS];
static int rectSet;
static Car car;
static Anim percentLabel;
static Anim carParts[MAX_STAGE_PARTS];

static int buildacar_GetPartsBuilt(void)
{
    Car saved = {0};

    PROFILE_GetData("buildacar", DATA_CAR, &saved, sizeof(saved));
    return saved.partsBuilt;
}

int BUILDACAR_GetStage(void)
{
    int parts = buildacar_GetPartsBuilt();
    int stage;

    for (stage = 0; stage < BUILDACAR_STAGES; stage++) {
        parts -= stageParts[stage];
        if (parts < 0)
            return stage;
    }
    return BUILDACAR_STAGES;
}

static int buildacar_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        buildacar_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        buildacar_End();
        break;
    case EVENT_MOUSE_DOWN:
        buildacar_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        buildacar_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        buildacar_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        buildacar_KeyPress(event->position);
        break;
    case EVENT_DROP:
        buildacar_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
        break;
    case EVENT_TIMER:
        buildacar_Timer(event->position, event->data);
        break;
    case EVENT_TOOLTIP:
        buildacar_ShowTooltip(event->position);
        break;
    case EVENT_ANIM_FINISHED:
        buildacar_AnimFinished((Anim *)event->data);
        break;
    }
    return 0;
}

static void buildacar_Begin(intptr_t data)
{
    CHEAT_Add("SHOWMETHECAR", buildacar_ShowCar, NULL, 0);
    memset(&car, 0, sizeof(car));
    PROFILE_GetSectionData(DATA_CAR, &car, sizeof(car));
    car.partsWon = AWARDDLG_CountUnlocked(AWARD_PARTS, AWARDDLG_Get(AWARD_PARTS));
    SUBTITLE_Load();
    TOOLTIP_Begin(NULL);
    BITFONT_Load(&font, "Amerigo BT_10_");
    hintTimer = NULL;
    buildacar_CreateControls();
    buildacar_InitMenuParts();
    buildacar_InitCarParts();
    buildacar_PrintMissing(TOTAL_PARTS - car.partsWon);
    buildacar_ShowStage(car.stage);
    MUSIC_Play("track11", 0);
}

static void buildacar_PrintMissing(int count)
{
    char text[TEXT_SIZE];

    sprintf(text, "%s: %2d", LANGUAGE_GetText("buildacar:MISSING"), count);
    LABEL_Print(&missingLabel, &font, text, TEXT_ALIGN);
}

static void buildacar_InitMenuParts(void)
{
    buildacar_InitParts(0, 1, 1, 0, MENU_HOTSPOT, 1, MAX_STAGE_PARTS, menuParts);
}

static void buildacar_InitParts(int animated, int visible, int transparent, int flags, int hotspot, int hotspotStep,
    int count, Anim *anims)
{
    int i;

    for (i = 0; i < count; i++) {
        Anim *anim = &anims[i];

        anim->animated = animated;
        anim->visible = visible;
        anim->transparent = transparent;
        anim->flags = flags;
        anim->hotspot = hotspot;
        hotspot += hotspotStep;
    }
}

static void buildacar_InitCarParts(void)
{
    CONFIG_GetUserHex(GAME_buildACarKey);
    buildacar_InitParts(0, 1, 1, 0, 0, 0, MAX_STAGE_PARTS, carParts);
    rectSet = 0;
}

static void buildacar_ShowStage(int stage)
{
    buildacar_HideStageAnims(car.stage);
    buildacar_PlayStageAnims(stage);
    car.stage = stage;
    selectedPart = -1;
    buildacar_ShowStageImage(stage);
    buildacar_ShowMenu(stage);
    buildacar_ShowPlacedParts(stage);
    buildacar_PrintStage(stage);
    buildacar_PrintProgress();
    buildacar_PlayNarration(stage);
    if (stage < BUILDACAR_STAGES - 1)
        BUTTON_Create(BUTTON_NEXT, 747, 421, "next_0", "next_1", "next_2", NULL, NULL, NULL, 0);
    else
        BUTTON_Create(BUTTON_NEXT, 747, 421, "car_0", "car_1", "car_2", NULL, NULL, NULL, 0);
    BUTTON_SetState(BUTTON_HINT_PART, buildacar_IsStageComplete() ? BUTTON_DISABLED : BUTTON_NORMAL);
    BUTTON_SetState(BUTTON_PREVIOUS, stage > 0 ? BUTTON_NORMAL : BUTTON_DISABLED);
    BUTTON_SetState(BUTTON_NEXT, buildacar_IsStageComplete() ? BUTTON_NORMAL : BUTTON_DISABLED);
}

static void buildacar_PlayNarration(int stage)
{
    int heard = 0;

    buildacar_StopNarration();
    PROFILE_GetSectionData(DATA_NARRATIONS, &heard, sizeof(heard));
    if (stage >= heard) {
        SCENE_PlayAnim(narrators[stage]);
        heard = stage + 1;
        PROFILE_SetSectionData(DATA_NARRATIONS, &heard, sizeof(heard));
    }
}

static void buildacar_StopNarration(void)
{
    int i;

    for (i = 0; i < (int)LENGTH(narrators); i++) {
        if (SCENE_IsPlaying(narrators[i]))
            SCENE_RemoveAnim(narrators[i]);
    }
}

static void buildacar_PrintStage(int stage)
{
    char text[TEXT_SIZE];

    sprintf(text, "%s: %d / %d", LANGUAGE_GetText("buildacar:STAGE"), stage + 1, BUILDACAR_STAGES);
    LABEL_Print(&stageLabel, &font, text, TEXT_ALIGN);
}

static void buildacar_PrintProgress(void)
{
    int count = buildacar_CountParts();
    float share = (stageStart[car.stage] + count - 1) / (float)TOTAL_PARTS;
    int total = (int)(share * 100.0f + 0.5f);

    buildacar_PrintStagePercent((int)(count / (float)stageParts[car.stage] * 100.0f + 0.5f));
    buildacar_PrintTotalPercent(total);
}

static int buildacar_CountParts(void)
{
    int count = 0;
    int i;

    for (i = 0; i < stageParts[car.stage]; i++) {
        if (SCENE_IsAdded(&carParts[i]))
            count++;
    }
    return count;
}

static void buildacar_PrintStagePercent(int percent)
{
    char text[TEXT_SIZE];

    sprintf(text, "%s: %3d %%", LANGUAGE_GetText("buildacar:STAGEPRCNT"), percent);
    LABEL_Print(&percentLabel, &font, text, TEXT_ALIGN);
}

static void buildacar_PrintTotalPercent(int percent)
{
    char text[TEXT_SIZE];

    sprintf(text, "%s: %3d %%", LANGUAGE_GetText("buildacar:TOTALPRCNT"), percent);
    LABEL_Print(&totalLabel, &font, text, TEXT_ALIGN);
}

static int buildacar_IsStageComplete(void)
{
    int parts = (1 << stageParts[car.stage]) - 1;

    return buildacar_IsPlaced(car.stage, parts);
}

static int buildacar_IsPlaced(int stage, int parts)
{
    if (car.finishedStages < stage)
        return 0;
    if (car.finishedStages == stage && (car.placed & parts) != parts)
        return 0;
    return 1;
}

static void buildacar_ShowStageImage(int stage)
{
    if (SCENE_IsAdded(&stageImage))
        SCENE_RemoveAnim(&stageImage);
    sprintf(stageImage.name, "stage%d", stage + 1);
    SCENE_AddAnim(&stageImage, -1, -1, STAGE_Z);
}

static void buildacar_ShowMenu(int stage)
{
    int first;
    int i;

    buildacar_RemoveParts(MAX_STAGE_PARTS, menuParts);
    first = stageStart[stage];
    for (i = 0; i < MENU_PARTS(stage); i++) {
        Anim *part = &menuParts[i];
        const Rect *rect = &menuRects[car.stage][i];

        sprintf(part->name, "menu_part_%02d", first + i);
        part->defaultX = rect->left;
        part->defaultY = rect->top;
        if (!buildacar_IsPartPlaced(stage, i)) {
            SCENE_AddAnim(part, -1, -1, 0);
            SCENE_SetAnimHotspot(part, HOTSPOT_RECT, 0, NULL);
        }
    }
}

static void buildacar_RemoveParts(int count, Anim *anims)
{
    int i;

    for (i = 0; i < count; i++) {
        if (SCENE_IsAdded(&anims[i]))
            SCENE_RemoveAnim(&anims[i]);
    }
}

static int buildacar_IsPartPlaced(int stage, int part)
{
    return buildacar_IsPlaced(stage, 1 << part);
}

static void buildacar_ShowPlacedParts(int stage)
{
    int i;

    buildacar_RemoveParts(MAX_STAGE_PARTS, carParts);
    for (i = 0; i < stageParts[stage]; i++) {
        Anim *part = &carParts[i];
        const Rect *rect = &carRects[car.stage + rectSet][i];

        part->defaultX = rect->left;
        part->defaultY = rect->top;

        if (buildacar_IsPartPlaced(stage, i))
            buildacar_AddPart(i);
    }
}

static void buildacar_AddPart(int part)
{
    Anim *anim = &carParts[part];

    buildacar_SetPartImage(anim->name, part);
    SCENE_AddAnim(anim, -1, -1, PART_Z + part);
    buildacar_RefreshSupported(part);
}

static void buildacar_SetPartImage(char *name, int part)
{
    int first = stageStart[car.stage];

    sprintf(name, "part_%02d%s", first + part, !buildacar_IsSupportMissing(part) ? "" : "b");
}

static int buildacar_IsSupportMissing(int part)
{
    int support = supports[car.stage][part];

    if (support == -1)
        return 0;
    return !SCENE_IsAdded(&carParts[support]);
}

static void buildacar_RefreshSupported(int support)
{
    int i;

    for (i = 0; i < stageParts[car.stage]; i++) {
        if (SCENE_IsAdded(&carParts[i]) && supports[car.stage][i] == support) {
            SCENE_RemoveAnim(&carParts[i]);
            buildacar_SetPartImage(carParts[i].name, i);
            SCENE_AddAnim(&carParts[i], -1, -1, PART_Z + i);
        }
    }
}

static void buildacar_HideStageAnims(int stage)
{
    int i;

    if (stageAnims[stage]) {
        for (i = 0; stageAnims[stage][i]; i++) {
            Anim *anim = stageAnims[stage][i];

            if (SCENE_IsAdded(anim))
                SCENE_RemoveAnim(anim);
        }
    }
}

static void buildacar_PlayStageAnims(int stage)
{
    int i;

    if (stageAnims[stage]) {
        for (i = 0; stageAnims[stage][i]; i++)
            SCENE_PlayAnim(stageAnims[stage][i]);
    }
}

static void buildacar_CreateControls(void)
{
    CONFIG_SetUserString(GAME_buildACarKey, "000000E5F72F23FD000000D5");
    LABEL_CreateInRect(&stageLabel, (Rect *)&stageRect, 0);
    LABEL_CreateInRect(&percentLabel, (Rect *)&percentRect, 0);
    LABEL_CreateInRect(&totalLabel, (Rect *)&totalRect, 0);
    LABEL_CreateInRect(&missingLabel, (Rect *)&missingRect, 0);
    BUTTON_Init();
    BUTTON_Create(BUTTON_HINT_PART, 0, 421, "hint_0", "hint_1", "hint_2", NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_NEXT, 747, 421, "next_0", "next_1", "next_2", NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_PREVIOUS, 704, 428, "prev_0", "prev_1", "prev_2", NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_DEMOLISH, 53, 428, "demolish_0", "demolish_1", NULL, NULL, NULL, NULL, 0);
}

static void buildacar_ShowCar(void)
{
    if (!buildacar_IsShowingCar()) {
        buildacar_StopNarration();
        MUSIC_Pause();
        DIALOG_ShowShade(NULL, SHADE_Z);
        SCENE_AddAnim(&frame, -1, -1, FRAME_Z);
        SCENE_AddAnim(&iltempo, -1, -1, FILM_Z);
        SCENE_StartAnim(&iltempo);
        SCENE_PlayAnim(&fanfare2);
    }
}

static int buildacar_IsShowingCar(void)
{
    return SCENE_IsPlaying(&iltempo) != 0;
}

static void buildacar_End(void)
{
    CHEAT_Remove("IAMLAZY");
    CHEAT_Remove("SHOWMETHECAR");
    PROFILE_SetSectionData(DATA_CAR, &car, sizeof(car));
    CONFIG_DeleteUserKey(GAME_buildACarKey);
    DRAW_DestroyFont(&font);
    LABEL_Destroy(&stageLabel);
    LABEL_Destroy(&percentLabel);
    LABEL_Destroy(&totalLabel);
    LABEL_Destroy(&missingLabel);
}

static void buildacar_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_HINT_PART:
        buildacar_ShowHint();
        break;
    case BUTTON_NEXT:
        buildacar_ChangeStage(1);
        break;
    case BUTTON_PREVIOUS:
        buildacar_ChangeStage(-1);
        break;
    case BUTTON_DEMOLISH:
        buildacar_Demolish();
        break;
    }
}

static void buildacar_ChangeStage(int step)
{
    int stage = CLAMP(car.stage + step, 0, BUILDACAR_STAGES);

    if (stage == BUILDACAR_STAGES)
        buildacar_ShowCar();
    else if (stage != car.stage)
        buildacar_ShowStage(stage);
}

static void buildacar_ShowHint(void)
{
    if (selectedPart >= 0 && selectedPart < stageParts[car.stage] && !SCENE_IsAdded(&carParts[selectedPart])) {
        int needed = needs[car.stage][selectedPart];

        if (needed != -1 && !SCENE_IsAdded(&carParts[needed]))
            buildacar_HintPart(needed);
        else
            buildacar_HintPart(selectedPart);
    } else {
        buildacar_HintNextPart();
    }
}

static void buildacar_HintPart(int part)
{
    buildacar_SetPartImage(carParts[part].name, part);
    hintBlinks = 0;
    hintTimer = EVENT_AddTimer(EVENT_GetTime(), HINT_INTERVAL, part);
    BUTTON_SetState(BUTTON_HINT_PART, BUTTON_DISABLED);
}

static void buildacar_HintNextPart(void)
{
    int part = buildacar_FindNextPart();

    if (part != -1)
        buildacar_HintPart(part);
}

static int buildacar_FindNextPart(void)
{
    int i;

    for (i = 0; i < MENU_PARTS(car.stage); i++) {
        int needed = needs[car.stage][i];

        if (needed != -1 && !SCENE_IsAdded(&carParts[needed]))
            return needed;
        if (!SCENE_IsAdded(&carParts[i]))
            return i;
    }
    return -1;
}

static void buildacar_Demolish(void)
{
    if (MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("buildacar:DEMOLISH"),
            MSGDLG_YES | MSGDLG_NO)
        == MSGDLG_YES) {
        car.finishedStages = 0;
        car.placed = 0;
        buildacar_ShowStage(0);
    }
}

static void buildacar_MouseDown(int hotspot, int x, int y)
{
    if (buildacar_IsShowingCar())
        buildacar_HideCar();
    if (!hintTimer) {
        int part = buildacar_FindMenuPart(x, y);

        if (part != -1) {
            selectedPart = part;
            SCENE_RemoveAnim(&menuParts[part]);
            sprintf(mousePart.name, "mouse_part_%02d", stageStart[car.stage] + part);
            SCENE_AddAnim(&mousePart, x, y, MOUSE_PART_Z);
            SCENE_CenterAnim(&mousePart, x, y);
            EVENT_BeginDrag(&mousePart, part);
        }
    }
}

static int buildacar_FindMenuPart(int x, int y)
{
    int i;

    for (i = 0; i < MENU_PARTS(car.stage); i++) {
        Rect *rect = (Rect *)&menuRects[car.stage][i];

        if (RECT_Contains(x, y, rect) && SCENE_IsAdded(&menuParts[i]))
            return i;
    }
    return -1;
}

static void buildacar_HideCar(void)
{
    if (buildacar_IsShowingCar()) {
        SCENE_RemoveAnim(&frame);
        SCENE_RemoveAnim(&iltempo);
        SCENE_RemoveAnim(&fanfare2);
        DIALOG_HideShade();
        MUSIC_Resume();
    }
}

static void buildacar_Drop(int hotspot, int x, int y, Anim *anim, int part)
{
    const Rect *rect = &carRects[car.stage + rectSet][part];

    SCENE_RemoveAnim(anim);
    if (!RECT_Contains(x, y, (Rect *)rect)) {
        SCENE_AddAnim(&menuParts[part], -1, -1, 0);
        buildacar_PlaySound("wrong");
    } else {
        int needed = needs[car.stage][part];

        if (needed != -1 && !SCENE_IsAdded(&carParts[needed])) {
            SCENE_AddAnim(&menuParts[part], -1, -1, 0);
            buildacar_PlaySound("notyet");
            buildacar_HintPart(needed);
        } else {
            buildacar_PlacePart(part);
            buildacar_PlaySound("right");
            buildacar_PrintProgress();
            if (buildacar_IsStageComplete()) {
                car.finishedStages++;
                car.placed = 0;
                BUTTON_SetState(BUTTON_HINT_PART, BUTTON_DISABLED);
                BUTTON_SetState(BUTTON_NEXT, BUTTON_NORMAL);
            }
        }
    }
}

static void buildacar_PlaySound(char *name)
{
    Anim sound = {" ", 1, 0, 0, 0};

    strcpy(sound.name, name);
    SCENE_PlayAnimClone(&sound);
}

static void buildacar_PlacePart(int part)
{
    int built;

    car.placed |= 1 << part;
    buildacar_AddPart(part);
    built = stageStart[car.stage] + buildacar_CountParts() - 1;
    if (built > car.partsBuilt) {
        buildacar_GiveRewards(car.partsBuilt + 1, built - car.partsBuilt);
        car.partsBuilt = built;
    }
}

static void buildacar_GiveRewards(int first, int count)
{
    int part;

    for (part = first; part < first + count; part++) {
        int i = buildacar_FindReward(part);

        if (i >= 0) {
            if (rewards[i].category >= REWARD_RACE && rewards[i].category <= REWARD_UPGRADE)
                MSGDLG_Show(LANGUAGE_GetText("buildacar:AWARD"),
                    rewards[i].category == REWARD_RACE ? LANGUAGE_GetText("buildacar:RACEGAME")
                                                       : LANGUAGE_GetText("buildacar:CARUPGRADE"),
                    MSGDLG_OK);
            else
                AWARDDLG_Show(rewards[i].category, NULL, NULL, rewards[i].count, rewards[i].flags);
        }
    }
}

static int buildacar_FindReward(int part)
{
    int i;

    for (i = 0; i < (int)LENGTH(rewards); i++) {
        if (rewards[i].part == part)
            return i;
    }
    return -1;
}

static void buildacar_ShowTooltip(int hotspot)
{
    if (hotspot >= MENU_HOTSPOT && hotspot < MENU_HOTSPOT + MAX_STAGE_PARTS)
        TOOLTIP_Show(AWARDDLG_GetName(AWARD_PARTS, stageStart[car.stage] + hotspot - MENU_HOTSPOT - 1));
}

static void buildacar_Timer(int position, intptr_t part)
{
    if (SCENE_IsAdded(&carParts[part])) {
        buildacar_RemovePart(part);
        hintBlinks++;
    } else {
        buildacar_AddPart(part);
    }
    if (hintBlinks >= HINT_BLINKS) {
        EVENT_RemoveTimer(hintTimer);
        hintTimer = NULL;
        BUTTON_SetState(BUTTON_HINT_PART, BUTTON_NORMAL);
    }
}

static void buildacar_RemovePart(int part)
{
    SCENE_RemoveAnim(&carParts[part]);
    buildacar_RefreshSupported(part);
}

static void buildacar_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show(car.partsBuilt >= FIRST_STAGE_PARTS ? "tvstation" : NULL, "intent", NULL);
}

static void buildacar_AnimFinished(Anim *anim)
{
    if (buildacar_IsNarration(anim))
        SCENE_RemoveAnim(anim);
}

static int buildacar_IsNarration(Anim *anim)
{
    int i;

    for (i = 0; i < (int)LENGTH(narrators); i++) {
        if (anim == narrators[i])
            return 1;
    }
    return 0;
}

static void buildacar_KeyPress(int key)
{
    if (key == ' ')
        buildacar_StopNarration();
}
