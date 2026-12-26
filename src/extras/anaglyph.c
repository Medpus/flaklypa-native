#include "extras/anaglyph.h"

#include <stdio.h>
#include <stdlib.h>

#include "activities/activity.h"
#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/listdlg.h"
#include "dialogs/msgdlg.h"
#include "engine/bag.h"
#include "engine/bitfont.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/listbox.h"
#include "gui/slider.h"

#define BACKDROP_Z -10
#define BACKGROUND_Z -9
#define LABEL_Z 20
#define PUMP_Z 24
#define CLIP_Z 25
#define FOREGROUND_Z 40
#define DISABLED_Z 29
#define BUTTON_Z 30
#define HIGHLIGHT_COLOR 0x23234b
#define NORMAL_RATE 15
#define MAX_RATE 30
#define HIT_TEXT_SIZE 16
#define RATE_TEXT_SIZE 32
#define BALL_DIRECTIONS 3
#define MIN_DEMO_HITS 15
#define DEMO_HITS_END 50
#define SHORT_HIT_WINDOW 400
#define MIN_HIT_WINDOW 200
#define HISCORE_TABLES 3
#define DATA_SHOW 0

enum {
    SHOW_YARD = 1,
    SHOW_PEE = 3,
    SHOW_HOUSE,
    SHOW_TVROOM,
    SHOW_OUTTENT = 8,
    SHOW_INTENT,
    SHOW_OUTRO = 14,
    SHOW_PINGPONG,
    SHOW_RUBBERBALL,
    SHOW_CARS,
    SHOW_GALLERY,
    SHOW_JIGSAW
};

enum {
    BUTTON_HELP = 1,
    BUTTON_EXIT,
    BUTTON_PLAY,
    BUTTON_LOAD,
    BUTTON_STOP,
    BUTTON_PRINT = 7,
    BUTTON_FASTER,
    BUTTON_SLOWER,
    SLIDER_CLIPS = 12
};

enum {
    BALL_IDLE,
    BALL_START,
    BALL_HIT,
    BALL_MISS,
    BALL_PICK_UP
};

enum {
    BALL_DEMO,
    BALL_GAME
};

typedef struct {
    int id;
    char *title;
    int award;
    char **clips;
} Show;

static int anaglyph_HandleEvent(Event *event);
static void anaglyph_Begin(intptr_t data);
static void anaglyph_CreateControls(void);
static void anaglyph_Load(Show *show);
static void anaglyph_RemoveAnims(Anim **anims);
static void anaglyph_PrintHits(void);
static void anaglyph_PrintFrameRate(void);
static void anaglyph_Clear(void);
static void anaglyph_SetFrameRate(int rate);
static void anaglyph_Select(int index);
static void anaglyph_SelectYard(int index);
static void anaglyph_SelectPee(int index);
static void anaglyph_SelectHouse(int index);
static void anaglyph_SelectTVRoom(int index);
static void anaglyph_SelectOuttent(int index);
static void anaglyph_SelectIntent(int index);
static void anaglyph_SelectOutro(int index);
static void anaglyph_SelectCars(int index);
static void anaglyph_SelectPingPong(int index);
static void anaglyph_SelectRubberBall(int index);
static Anim *anaglyph_GetBallAnim(int state, int *direction);
static void anaglyph_ClearBall(void);
static void anaglyph_SelectGallery(int index);
static void anaglyph_Stop(void);
static void anaglyph_StopAnims(void);
static void anaglyph_LoadDialog(void);
static int anaglyph_ChooseScene(void);
static void anaglyph_End(void);
static void anaglyph_DestroyControls(void);
static void anaglyph_MouseDown(int hotspot, int x, int y);
static void anaglyph_ClickBall(void);
static void anaglyph_AnimStarted(Anim *anim);
static void anaglyph_AnimFinished(Anim *anim);
static void anaglyph_BallFinished(Anim *anim);
static int anaglyph_BallClicked(void);
static int anaglyph_BallHit(int time);
static void anaglyph_AddScore(void);
static int anaglyph_GetBallState(Anim *anim, int *direction);
static int anaglyph_IndexOf(Anim **anims, Anim *anim);
static void anaglyph_SceneFinished(Anim **anims, Anim *anim);
static void anaglyph_PlayNext(Anim **anims, Anim *anim);
static void anaglyph_FinishSequence(Anim **anims, Anim *anim);
static void anaglyph_SliderChange(int slider, int value);
static void anaglyph_ButtonClick(int button, int x, int y);
static void anaglyph_Help(void);
static void anaglyph_ShowHiscores(void);
static void anaglyph_Play(void);
static void anaglyph_PlayAnims(void);
static void anaglyph_PlaySequence(Anim **anims);
static void anaglyph_Print(void);
static int anaglyph_CompareAnims(const void *a, const void *b);
static int anaglyph_CountAnims(Anim **anims);

static Anim helpDisabled = {"help_2", 0, 1, 1, 0, 0, -1, -1};
static Anim exitDisabled = {"exit_2", 0, 1, 1, 0, 0, 717, -1};
static char *yardTitles[] = {"anaglyph:PLAYALL", "anaglyph:YARD1", "anaglyph:YARD2", "anaglyph:YARD3", NULL};
static char *peeTitles[] = {"anaglyph:PLAYALL", "anaglyph:PEE1", "anaglyph:PEE2", "anaglyph:PEE3", NULL};
static char *houseTitles[] = {"anaglyph:SCENE_HOUSE", NULL};
static char *tvroomTitles[] = {"anaglyph:PLAYALL", "anaglyph:TVROOM1", "anaglyph:TVROOM2", "anaglyph:TVROOM3", NULL};
static char *outtentTitles[] = {"anaglyph:SCENE_OUTTENT", NULL};
static char *intentTitles[] = {"anaglyph:SCENE_INTENT", NULL};
static char *outroTitles[] = {"anaglyph:SCENE_OUTRO", NULL};
static char *pingpongTitles[] = {"anaglyph:PINGPONG0", "anaglyph:PINGPONG1", "anaglyph:PINGPONG2", "anaglyph:PINGPONG3",
    "anaglyph:PINGPONG4", "anaglyph:PINGPONG5", "anaglyph:PINGPONG6", NULL};
static char *rubberballTitles[] = {"anaglyph:RUBBERBALL0", "anaglyph:RUBBERBALL1", NULL};
static char *carsTitles[] = {"anaglyph:CARS0", "anaglyph:CARS1", "anaglyph:CARS2", NULL};
static char *galleryTitles[] = {
    "anaglyph:GALLERY0", "anaglyph:GALLERY1", "anaglyph:GALLERY2", "anaglyph:GALLERY3", "anaglyph:GALLERY4", NULL};
static Show shows[] = {
    {SHOW_PINGPONG, "anaglyph:SCENE_PINGPONG", -1, pingpongTitles},
    {SHOW_RUBBERBALL, "anaglyph:SCENE_RUBBERBALL", -1, rubberballTitles},
    {SHOW_GALLERY, "anaglyph:SCENE_GALLERY", -1, galleryTitles},
    {SHOW_CARS, "anaglyph:SCENE_CARS", -1, carsTitles},
    {SHOW_JIGSAW, "anaglyph:SCENE_3DJIGSAW", -1, NULL},
    {SHOW_YARD, "anaglyph:SCENE_YARD", SHOW_YARD, yardTitles},
    {SHOW_PEE, "anaglyph:SCENE_PEE", SHOW_PEE, peeTitles},
    {SHOW_HOUSE, "anaglyph:SCENE_HOUSE", SHOW_HOUSE, houseTitles},
    {SHOW_TVROOM, "anaglyph:SCENE_TVROOM", SHOW_TVROOM, tvroomTitles},
    {SHOW_OUTTENT, "anaglyph:SCENE_OUTTENT", SHOW_OUTTENT, outtentTitles},
    {SHOW_INTENT, "anaglyph:SCENE_INTENT", SHOW_INTENT, intentTitles},
    {SHOW_OUTRO, "anaglyph:SCENE_OUTRO", SHOW_OUTRO, outroTitles},
};

static Anim rbIdle1 = {"rb_idle_1", 1, 1, 1, 0, 0, 191, 67, 0, 0, FOREGROUND_Z};
static Anim rbIdle2 = {"rb_idle_2", 1, 1, 1, 0, 0, 191, 67, 0, 0, FOREGROUND_Z};
static Anim rbIdle3 = {"rb_idle_3", 1, 1, 1, 0, 0, 190, 67, 0, 0, FOREGROUND_Z};
static Anim rbStartCenter = {"rb_start_center", 1, 1, 1, 0, 0, 188, 51, 0, 0, FOREGROUND_Z};
static Anim rbHitCenterCenter = {"rb_hit_center_center", 1, 1, 1, 0, 0, 198, 39, 0, 0, FOREGROUND_Z};
static Anim rbHitCenterDown = {"rb_hit_center_down", 1, 1, 1, 0, 0, 190, 59, 0, 0, FOREGROUND_Z};
static Anim rbHitCenterUp = {"rb_hit_center_up", 1, 1, 1, 0, 0, 197, -1, 0, 0, FOREGROUND_Z};
static Anim rbHitLeftCenter = {"rb_hit_left_center", 1, 1, 1, 0, 0, 10, 63, 0, 0, FOREGROUND_Z};
static Anim rbHitLeftDown = {"rb_hit_left_down", 1, 1, 1, 0, 0, 6, 62, 0, 0, FOREGROUND_Z};
static Anim rbHitLeftUp = {"rb_hit_left_up", 1, 1, 1, 0, 0, 7, 3, 0, 0, FOREGROUND_Z};
static Anim rbHitRightCenter = {"rb_hit_right_center", 1, 1, 1, 0, 0, 174, 59, 0, 0, FOREGROUND_Z};
static Anim rbHitRightDown = {"rb_hit_right_down", 1, 1, 1, 0, 0, 176, 62, 0, 0, FOREGROUND_Z};
static Anim rbHitRightUp = {"rb_hit_right_up", 1, 1, 1, 0, 0, 174, 3, 0, 0, FOREGROUND_Z};
static Anim rbNotHitCenter = {"rb_not_hit_center", 1, 1, 1, 0, 0, 195, 67, 0, 0, FOREGROUND_Z};
static Anim rbPickUp = {"rb_pick_up", 1, 1, 1, 0, 0, 189, 67, 0, 0, FOREGROUND_Z};
static Anim rubberballBackdrop = {"rubberball", 0, 1, 0, 0, 0, 0, 0, 0, 0, FOREGROUND_Z};
static Anim rbMusic = {"rb_music", 1, 0, 0, 1};
static Anim pingpong0 = {"pingpong_0", 1, 1, 0, 1, 0, 6};
static Anim pingpong1 = {"pingpong_1", 1, 1, 1, 1, 0, 0, 28};
static Anim pingpong2 = {"pingpong_2", 1, 1, 1, 1, 0, 28};
static Anim pingpong4 = {"pingpong_4", 1, 1, 1, 1, 0, 91, 32};
static Anim pingpong5 = {"pingpong_5", 1, 1, 1, 1, 0, 25, 120};
static Anim pingpong7 = {"pingpong_7", 1, 1, 1, 1, 0, -6, 34};
static Anim pingpong8 = {"pingpong_8", 1, 1, 1, 1, 0, 50, 152};
static Anim pingpong1Backdrop = {"pingpong_1", 0, 1};
static Anim pingpong2Backdrop = {"pingpong_2", 0, 1};
static Anim pingpong4Backdrop = {"pingpong_4", 0, 1};
static Anim pingpong5Backdrop = {"pingpong_5", 0, 1};
static Anim pingpong7Backdrop = {"pingpong_7", 0, 1};
static Anim pingpong8Backdrop = {"pingpong_8", 0, 1};
static Anim carsIltempo = {"cars_iltempo", 1, 1, 1, 1, 0, 0, 16, 0, 0, FOREGROUND_Z};
static Anim carsBoom = {"cars_boom", 1, 1, 1, 1, 0, 16, 52, 0, 0, FOREGROUND_Z};
static Anim carsRolls = {"cars_rolls", 1, 1, 1, 1, 0, 51, 24, 0, 0, FOREGROUND_Z};
static Anim carsBackdrop = {"cars", 0, 1};
static Anim carsMusic = {"cars_music", 1, 0, 0, 1};
static Anim gallery1 = {"gallery_1", 0, 1};
static Anim gallery2 = {"gallery_2", 0, 1};
static Anim gallery4 = {"gallery_4", 0, 1};
static Anim gallery5 = {"gallery_5", 0, 1};
static Anim gallery6 = {"gallery_6", 0, 1};
static Anim galleryMusic = {"gallery_music", 1, 0, 0, 1};
static Anim character1 = {"character_01", 1};
static Anim character2 = {"character_02", 1};
static Anim character4 = {"character_04", 1};
static Anim character5 = {"character_05", 1};
static Anim character6 = {"character_06", 1};
static Anim yardShock = {"yard_shock", 1, 1, 1, 0, 0, 23, 223, 0, 0, CLIP_Z};
static Anim yardSolan = {"yard_solan", 1, 1, 1, 0, 0, 18, 227, 0, 0, CLIP_Z};
static Anim yardDrown = {"yard_drown", 1, 1, 1, 0, 0, 20, 212, 0, 0, CLIP_Z};
static Anim yardPump = {"yard_pump", 1, 1, 1, 0, 0, 507, 202, 0, 0, PUMP_Z};
static Anim yardWindmill = {"yard_windmill", 1, 1, 1, 1, 0, 293, 0, 0, 0, CLIP_Z};
static Anim yardBackdrop = {"yard", 0, 1};
static Anim yardMusic = {"yard_music", 1, 0, 0, 1};
static Anim yardBirds = {"yard_birds", 1, 0, 0, 1};
static Anim peeLudvig = {"pee_ludvig", 1, 1, 1, 0, 0, 0, 228, 0, 0, CLIP_Z};
static Anim peeMagpie = {"pee_magpie", 1, 1, 1, 0, 0, 432, 0, 0, 0, CLIP_Z};
static Anim peeSolan1 = {"pee_solan1", 1, 1, 1, 0, 0, 0, 0, 0, 0, CLIP_Z};
static Anim peeSolan2 = {"pee_solan2", 1, 1, 1, 0, 0, 0, 16, 0, 0, CLIP_Z};
static Anim peeBackdrop = {"pee", 0, 1};
static Anim peeMusic = {"pee_music", 1, 0, 0, 1};
static Anim peeBirds = {"pee_birds", 1, 0, 0, 1};
static Anim house = {"house", 1, 1, 1, 0, 0, 0, 216};
static Anim houseWindmill = {"house_windmill", 1, 1, 1, 1, 0, 171, -1};
static Anim houseBackdrop = {"house", 0, 1};
static Anim houseMusic = {"house_music", 1, 0, 0, 1};
static Anim tvroomBoxing = {"tvroom_boxing", 1, 1, 1, 0, 0, -6, 192, 0, 0, CLIP_Z};
static Anim tvroomExercise = {"tvroom_exercise", 1, 1, 1, 0, 0, -6, 192, 0, 0, CLIP_Z};
static Anim tvroomLaugh = {"tvroom_laugh", 1, 1, 1, 0, 0, -6, 192, 0, 0, CLIP_Z};
static Anim tvroomTwist = {"tvroom_twist", 1, 1, 1, 0, 0, -6, 192, 0, 0, CLIP_Z};
static Anim tvroomLudvig = {"tvroom_ludvig", 1, 1, 1, 1, 0, 649, 301};
static Anim tvroomCandles = {"tvroom_candles", 1, 1, 1, 1, 0, 80, 132};
static Anim tvroomBackdrop = {"tvroom", 0, 1};
static Anim tvroomMusic = {"tvroom_music", 1, 0, 0, 1};
static Anim outtent = {"outtent", 1, 1, 1, 0, 0, 2, 20};
static Anim outtentBackdrop = {"outtent", 0, 1, 0, 0, 0, 2};
static Anim outtentMusic = {"outtent_music", 1, 0, 0, 1};
static Anim intent = {"intent", 1, 1, 1, 0, 0, 94, 92};
static Anim intentBackdrop = {"intent", 0, 1};
static Anim outro = {"outro", 1, 1, 1, 0, 0, 352, 251};
static Anim outroShot = {"outro_shot", 1, 1, 1, 0, 0, 45, 26, 0, 0, CLIP_Z};
static Anim outroWindmill = {"outro_windmill", 1, 1, 1, 1, 0, 595, 38};
static Anim outroBackdrop = {"outro", 0, 1};
static Anim *allAnims[] = {&rbIdle1, &rbIdle2, &rbIdle3, &rbStartCenter, &rbHitCenterCenter, &rbHitCenterDown,
    &rbHitCenterUp, &rbHitLeftCenter, &rbHitLeftDown, &rbHitLeftUp, &rbHitRightCenter, &rbHitRightDown, &rbHitRightUp,
    &rbNotHitCenter, &rbPickUp, &rubberballBackdrop, &pingpong0, &pingpong1, &pingpong2, &pingpong4, &pingpong5,
    &pingpong7, &pingpong8, &pingpong1Backdrop, &pingpong2Backdrop, &pingpong4Backdrop, &pingpong5Backdrop,
    &pingpong7Backdrop, &pingpong8Backdrop, &carsIltempo, &carsBoom, &carsRolls, &carsBackdrop, &gallery1, &gallery2,
    &gallery4, &gallery5, &gallery6, &character1, &character2, &character4, &character5, &character6, &yardShock,
    &yardSolan, &yardDrown, &yardPump, &yardWindmill, &yardBackdrop, &yardBirds, &peeLudvig, &peeMagpie, &peeSolan1,
    &peeSolan2, &peeBackdrop, &peeBirds, &house, &houseWindmill, &houseBackdrop, &tvroomBoxing, &tvroomExercise,
    &tvroomLaugh, &tvroomTwist, &tvroomLudvig, &tvroomCandles, &tvroomBackdrop, &outtent, &outtentBackdrop, &intent,
    &intentBackdrop, &outro, &outroShot, &outroWindmill, &outroBackdrop, NULL};
static Anim *musicAnims[] = {
    &rbMusic, &carsMusic, &galleryMusic, &yardMusic, &peeMusic, &houseMusic, &tvroomMusic, &outtentMusic, NULL};
static Anim *idleAnims[] = {&rbIdle1, &rbIdle2, &rbIdle3, NULL};
static Anim *hitAnims[] = {&rbHitCenterCenter, &rbHitCenterDown, &rbHitCenterUp, &rbHitLeftCenter, &rbHitLeftDown,
    &rbHitLeftUp, &rbHitRightCenter, &rbHitRightDown, &rbHitRightUp, NULL};
static Anim *yardAnims[] = {&yardShock, &yardSolan, &yardDrown, NULL};
static Anim *peeAnims[] = {&peeLudvig, &peeMagpie, &peeSolan1, &peeSolan2, NULL};
static Anim *tvroomAnims[] = {&tvroomLaugh, &tvroomTwist, &tvroomBoxing, &tvroomExercise, NULL};
static Anim *carAnims[] = {&carsIltempo, &carsBoom, &carsRolls, NULL};
static const Rect titleRect = {244, 514, 705, 535};
static const Rect captionRect = {717, 566, 788, 583};
static const Rect valueRect = {721, 515, 773, 550};
static const Rect listRect = {12, 512, 215, 587};

Scene ANAGLYPH_scene = {SCENE_ACTIVITY, "anaglyph", "sceneindex", "anaglyph:SCENENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, anaglyph_HandleEvent, 0};

static int clicks;
static int positions[HISCORE_TABLES];
static int frameRate;
static Anim titleLabel;
static Font lockedFont;
static Font font;
static ActivityArgs activity;
static int hitsDrawn;
static Anim captionLabel;
static int clickTime;
static int idlesDrawn;
static HiscoreEntry entry;
static Font titleFont;
static Listbox clipList;
static Anim valueLabel;
static int hitMask;
static int hits;
static int finished;
static int selected;
static int idleMask;
static int gamesPlayed;
static int demoHits;
static Show *currentShow;

static int anaglyph_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        anaglyph_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        anaglyph_End();
        break;
    case EVENT_MOUSE_DOWN:
        anaglyph_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        anaglyph_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_SLIDER_CHANGE:
        anaglyph_SliderChange(event->position, event->hotspot);
        break;
    case EVENT_ANIM_STARTED:
        anaglyph_AnimStarted((Anim *)event->data);
        break;
    case EVENT_ANIM_FINISHED:
        anaglyph_AnimFinished((Anim *)event->data);
        break;
    }
    return 0;
}

static void anaglyph_Begin(intptr_t data)
{
    MUSIC_Stop();
    anaglyph_CreateControls();
    currentShow = NULL;
    gamesPlayed = 0;
    anaglyph_Load(&shows[0]);
    anaglyph_LoadDialog();
}

static void anaglyph_CreateControls(void)
{
    BITFONT_Load(&font, "Amerigo BT_10_");
    BITFONT_Load(&titleFont, "Amerigo BT_12_");
    BITFONT_Load(&lockedFont, "Amerigo BT_12_grey");
    LABEL_CreateInRect(&titleLabel, (Rect *)&titleRect, LABEL_Z);
    LABEL_CreateInRect(&captionLabel, (Rect *)&captionRect, LABEL_Z);
    LABEL_CreateInRect(&valueLabel, (Rect *)&valueRect, LABEL_Z);
    BUTTON_Init();
    BUTTON_SetZ(BUTTON_Z);
    BUTTON_SetFont(&font);
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_LOAD, 242, 511, "buttonlong_0", "buttonlong_1", NULL, NULL, LANGUAGE_GetText("anaglyph:LOAD"),
        NULL, 0);
    BUTTON_Create(BUTTON_PLAY, 244, 553, "button_0", "button_1", NULL, NULL, LANGUAGE_GetText("anaglyph:PLAY"), NULL,
        0);
    BUTTON_Create(BUTTON_STOP, 411, 553, "button_0", "button_1", NULL, NULL, LANGUAGE_GetText("anaglyph:STOP"), NULL,
        0);
    BUTTON_Create(BUTTON_PRINT, 578, 553, "button_0", "button_1", NULL, NULL, LANGUAGE_GetText("anaglyph:PRINT"), NULL,
        0);
    BUTTON_Create(BUTTON_FASTER, 773, 515, NULL, "sizeinc_1", "sizeinc_2", NULL, NULL, NULL, 0);
    BUTTON_Create(BUTTON_SLOWER, 773, 534, NULL, "sizedec_1", "sizedec_2", NULL, NULL, NULL, 0);
    SCENE_AddAnim(&helpDisabled, -1, -1, DISABLED_Z);
    SCENE_AddAnim(&exitDisabled, -1, -1, DISABLED_Z);
    SLIDER_Init();
    SLIDER_SetZ(BUTTON_Z);
    LISTBOX_SetFont(&font);
    LISTBOX_CreateText(&clipList, (Rect *)&listRect, NULL, NULL, 0);
    LISTBOX_SetHighlightColor(&clipList, HIGHLIGHT_COLOR);
    SLIDER_Create(SLIDER_CLIPS, 221, 540, 14, 15, "scrolltab", SLIDER_VERTICAL);
    SLIDER_AddButton(SLIDER_CLIPS, 221, 510, "hup_0", "hup_1", SLIDER_DECREASE);
    SLIDER_AddButton(SLIDER_CLIPS, 221, 569, "hdown_0", "hdown_1", SLIDER_INCREASE);
    SLIDER_SetStep(SLIDER_CLIPS, 1);
}

static void anaglyph_Load(Show *show)
{
    int i;

    currentShow = show;
    LISTBOX_SetFont(&font);
    LISTBOX_Clear(&clipList);
    for (i = 0; show->clips[i]; i++)
        LISTBOX_AddText(&clipList, LANGUAGE_GetText(show->clips[i]), i);
    SLIDER_SetRange(SLIDER_CLIPS, 0, clipList.count - clipList.visibleRows);
    anaglyph_Clear();
    anaglyph_RemoveAnims(musicAnims);
    LABEL_Print(&captionLabel, &font, LANGUAGE_GetText("anaglyph:FRAMERATE"), ALIGN_CENTER | ALIGN_MIDDLE);
    anaglyph_SetFrameRate(NORMAL_RATE);
    anaglyph_PrintFrameRate();
    BUTTON_SetFont(&font);
    BUTTON_SetProperty(BUTTON_STOP, BUTTON_TEXT, LANGUAGE_GetText("anaglyph:STOP"));
    BUTTON_SetState(BUTTON_FASTER, BUTTON_NORMAL);
    BUTTON_SetState(BUTTON_SLOWER, BUTTON_NORMAL);
    switch (show->id) {
    case SHOW_YARD:
        SCENE_AddAnim(&yardBackdrop, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&yardWindmill, -1, -1, BACKGROUND_Z);
        SCENE_AddAnim(&yardBirds, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&yardMusic, -1, -1, BACKDROP_Z);
        PLAYER_SetVolume(yardMusic.player, MUSIC_GetMusicVolume(), 0);
        SCENE_PlayAnim(&yardMusic);
        break;
    case SHOW_PEE:
        SCENE_AddAnim(&peeBackdrop, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&peeBirds, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&peeMusic, -1, -1, BACKDROP_Z);
        PLAYER_SetVolume(peeMusic.player, MUSIC_GetMusicVolume(), 0);
        SCENE_PlayAnim(&peeMusic);
        break;
    case SHOW_HOUSE:
        SCENE_AddAnim(&houseBackdrop, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&houseWindmill, -1, -1, BACKGROUND_Z);
        SCENE_AddAnim(&houseMusic, -1, -1, BACKDROP_Z);
        PLAYER_SetVolume(houseMusic.player, MUSIC_GetMusicVolume(), 0);
        SCENE_PlayAnim(&houseMusic);
        break;
    case SHOW_TVROOM:
        SCENE_AddAnim(&tvroomLudvig, -1, -1, BACKGROUND_Z);
        SCENE_AddAnim(&tvroomCandles, -1, -1, BACKGROUND_Z);
        SCENE_AddAnim(&tvroomBackdrop, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&tvroomMusic, -1, -1, BACKDROP_Z);
        PLAYER_SetVolume(tvroomMusic.player, MUSIC_GetMusicVolume(), 0);
        SCENE_PlayAnim(&tvroomMusic);
        break;
    case SHOW_OUTTENT:
        SCENE_AddAnim(&outtentBackdrop, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&outtentMusic, -1, -1, BACKDROP_Z);
        PLAYER_SetVolume(outtentMusic.player, MUSIC_GetMusicVolume(), 0);
        SCENE_PlayAnim(&outtentMusic);
        break;
    case SHOW_INTENT:
        SCENE_AddAnim(&intentBackdrop, -1, -1, BACKDROP_Z);
        break;
    case SHOW_OUTRO:
        SCENE_AddAnim(&outroBackdrop, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&outroWindmill, -1, -1, BACKGROUND_Z);
        break;
    case SHOW_RUBBERBALL:
        LABEL_Print(&captionLabel, &font, LANGUAGE_GetText("anaglyph:HIT"), ALIGN_CENTER | ALIGN_MIDDLE);
        hits = 0;
        anaglyph_PrintHits();
        BUTTON_SetProperty(BUTTON_STOP, BUTTON_TEXT, LANGUAGE_GetText("anaglyph:HISCORE"));
        BUTTON_SetState(BUTTON_FASTER, BUTTON_DISABLED);
        BUTTON_SetState(BUTTON_SLOWER, BUTTON_DISABLED);
        SCENE_AddAnim(&rubberballBackdrop, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&rbMusic, -1, -1, BACKDROP_Z);
        PLAYER_SetVolume(rbMusic.player, MUSIC_GetMusicVolume(), 0);
        SCENE_PlayAnim(&rbMusic);
        break;
    case SHOW_CARS:
        SCENE_AddAnim(&carsBackdrop, -1, -1, BACKDROP_Z);
        SCENE_AddAnim(&carsMusic, -1, -1, BACKDROP_Z);
        PLAYER_SetVolume(carsMusic.player, MUSIC_GetMusicVolume(), 0);
        SCENE_PlayAnim(&carsMusic);
        break;
    case SHOW_GALLERY:
        SCENE_AddAnim(&galleryMusic, -1, -1, BACKDROP_Z);
        PLAYER_SetVolume(galleryMusic.player, MUSIC_GetMusicVolume(), 0);
        SCENE_PlayAnim(&galleryMusic);
        break;
    }
    if (i > 0)
        LISTBOX_Select(&clipList, 0);
    anaglyph_Select(0);
}

static void anaglyph_RemoveAnims(Anim **anims)
{
    int i;

    for (i = 0; anims[i]; i++) {
        if (SCENE_IsAdded(anims[i]))
            SCENE_RemoveAnim(anims[i]);
    }
}

static void anaglyph_PrintHits(void)
{
    char text[HIT_TEXT_SIZE];

    sprintf(text, "%d", hits);
    LABEL_Print(&valueLabel, &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void anaglyph_PrintFrameRate(void)
{
    char text[RATE_TEXT_SIZE];
    float rate = (float)frameRate / NORMAL_RATE;

    sprintf(text, "%3.0f %%", rate * 100.0f);
    LABEL_Print(&valueLabel, &font, text, ALIGN_CENTER | ALIGN_MIDDLE);
}

static void anaglyph_Clear(void)
{
    anaglyph_RemoveAnims(allAnims);
}

static void anaglyph_SetFrameRate(int rate)
{
    int i;

    if (rate < NORMAL_RATE)
        rate = NORMAL_RATE;
    else if (rate > MAX_RATE)
        rate = MAX_RATE;
    if (rate == frameRate)
        return;
    frameRate = rate;
    anaglyph_PrintFrameRate();
    PLAYER_SetFrameRate(frameRate);
    for (i = 0; i < (int)LENGTH(allAnims) - 1; i++) {
        Anim *anim = allAnims[i];
        Surface *copy = NULL;

        if (SCENE_IsAdded(anim) && anim->animated) {
            int x = anim->x;
            int y = anim->y;
            int z = anim->z;
            int playing = SCENE_IsPlaying(anim);
            int frame = PLAYER_GetFrame(anim->player);

            if (anim->visible && anim->surface) {
                Rect rect;
                Point size;

                SCENE_GetAnimRect(anim, &rect);
                RECT_GetSize(&rect, &size.x, &size.y);
                copy = DRAW_CreateSurface(size.x, size.y);
                WINDRAW_Blt(copy, 0, 0, anim->surface, NULL, 0);
            }
            SCENE_RemoveAnim(anim);
            SCENE_AddAnim(anim, x, y, z);
            if (copy) {
                WINDRAW_Blt(anim->surface, 0, 0, copy, NULL, 0);
                WINDRAW_DestroySurface(copy);
            }
            PLAYER_ShowFrame(anim->player, frame);
            if (playing)
                SCENE_LoopAnim(anim);
        }
    }
}

static void anaglyph_Select(int index)
{
    selected = index;
    finished = 0;
    anaglyph_Stop();
    switch (currentShow->id) {
    case SHOW_YARD:
        anaglyph_SelectYard(index);
        break;
    case SHOW_PEE:
        anaglyph_SelectPee(index);
        break;
    case SHOW_HOUSE:
        anaglyph_SelectHouse(index);
        break;
    case SHOW_TVROOM:
        anaglyph_SelectTVRoom(index);
        break;
    case SHOW_OUTTENT:
        anaglyph_SelectOuttent(index);
        break;
    case SHOW_INTENT:
        anaglyph_SelectIntent(index);
        break;
    case SHOW_OUTRO:
        anaglyph_SelectOutro(index);
        break;
    case SHOW_PINGPONG:
        anaglyph_SelectPingPong(index);
        break;
    case SHOW_RUBBERBALL:
        anaglyph_SelectRubberBall(index);
        break;
    case SHOW_CARS:
        anaglyph_SelectCars(index);
        break;
    case SHOW_GALLERY:
        anaglyph_SelectGallery(index);
        break;
    }
}

static void anaglyph_SelectYard(int index)
{
    Anim *anim = NULL;

    anaglyph_RemoveAnims(yardAnims);
    switch (index) {
    case 0:
    case 1:
        anim = yardAnims[0];
        break;
    case 3:
        anim = yardAnims[2];
        break;
    case 2:
        SCENE_AddAnim(&yardPump, -1, -1, yardPump.defaultZ);
        anim = yardAnims[1];
        break;
    }
    SCENE_AddAnim(anim, -1, -1, anim->defaultZ);
}

static void anaglyph_SelectPee(int index)
{
    Anim *anim = NULL;

    anaglyph_RemoveAnims(peeAnims);
    switch (index) {
    case 0:
    case 1:
        anim = peeAnims[0];
        break;
    case 2:
        anim = peeAnims[2];
        break;
    case 3:
        anim = peeAnims[3];
        break;
    }
    SCENE_AddAnim(anim, -1, -1, anim->defaultZ);
}

static void anaglyph_SelectHouse(int index)
{
    if (index == 0)
        SCENE_AddAnim(&house, -1, -1, CLIP_Z);
}

static void anaglyph_SelectTVRoom(int index)
{
    Anim *anim;

    anaglyph_RemoveAnims(tvroomAnims);
    switch (index) {
    case 0:
    case 1:
        anim = tvroomAnims[0];
        break;
    case 2:
        anim = tvroomAnims[1];
        break;
    case 3:
        anim = tvroomAnims[2];
        break;
    case 4:
        anim = tvroomAnims[3];
        break;
    }
    SCENE_AddAnim(anim, -1, -1, anim->defaultZ);
}

static void anaglyph_SelectOuttent(int index)
{
    if (index == 0)
        SCENE_AddAnim(&outtent, -1, -1, CLIP_Z);
}

static void anaglyph_SelectIntent(int index)
{
    if (index == 0)
        SCENE_AddAnim(&intent, -1, -1, CLIP_Z);
}

static void anaglyph_SelectOutro(int index)
{
    if (index == 0) {
        SCENE_AddAnim(&outro, -1, -1, CLIP_Z);
        SCENE_AddAnim(&outroShot, -1, -1, CLIP_Z);
    }
}

static void anaglyph_SelectCars(int index)
{
    Anim *anim = NULL;

    anaglyph_RemoveAnims(carAnims);
    switch (index) {
    case 0:
        anim = carAnims[0];
        break;
    case 1:
        anim = carAnims[1];
        break;
    case 2:
        anim = carAnims[2];
        break;
    }
    SCENE_AddAnim(anim, -1, -1, anim->defaultZ);
}

static void anaglyph_SelectPingPong(int index)
{
    anaglyph_Clear();
    switch (index) {
    case 0:
        SCENE_AddAnim(&pingpong0, -1, -1, CLIP_Z);
        break;
    case 1:
        SCENE_AddAnim(&pingpong1, -1, -1, CLIP_Z);
        SCENE_AddAnim(&pingpong1Backdrop, -1, -1, BACKDROP_Z);
        break;
    case 2:
        SCENE_AddAnim(&pingpong2, -1, -1, CLIP_Z);
        SCENE_AddAnim(&pingpong2Backdrop, -1, -1, BACKDROP_Z);
        break;
    case 3:
        SCENE_AddAnim(&pingpong4, -1, -1, CLIP_Z);
        SCENE_AddAnim(&pingpong4Backdrop, -1, -1, BACKDROP_Z);
        break;
    case 4:
        SCENE_AddAnim(&pingpong5, -1, -1, CLIP_Z);
        SCENE_AddAnim(&pingpong5Backdrop, -1, -1, BACKDROP_Z);
        break;
    case 5:
        SCENE_AddAnim(&pingpong7, -1, -1, CLIP_Z);
        SCENE_AddAnim(&pingpong7Backdrop, -1, -1, BACKDROP_Z);
        break;
    case 6:
        SCENE_AddAnim(&pingpong8, -1, -1, CLIP_Z);
        SCENE_AddAnim(&pingpong8Backdrop, -1, -1, BACKDROP_Z);
        break;
    }
}

static void anaglyph_SelectRubberBall(int index)
{
    anaglyph_ClearBall();
    if (index >= BALL_DEMO && index <= BALL_GAME)
        SCENE_PlayAnim(anaglyph_GetBallAnim(BALL_IDLE, NULL));
}

static Anim *anaglyph_GetBallAnim(int state, int *direction)
{
    Anim *anim = NULL;
    int index;

    switch (state) {
    case BALL_IDLE:
        anim = idleAnims[BAG_Draw(&idlesDrawn, &idleMask, LENGTH(idleAnims) - 1)];
        clicks = 0;
        break;
    case BALL_HIT:
        if (direction) {
            index = *direction * BALL_DIRECTIONS;
            index += EVENT_Random(BALL_DIRECTIONS);
        } else {
            index = BAG_Draw(&hitsDrawn, &hitMask, LENGTH(hitAnims) - 1);
        }
        anim = hitAnims[index];
        clicks = 0;
        break;
    case BALL_START:
        anim = &rbStartCenter;
        break;
    case BALL_MISS:
        anim = &rbNotHitCenter;
        break;
    case BALL_PICK_UP:
        anim = &rbPickUp;
        break;
    }
    return anim;
}

static void anaglyph_ClearBall(void)
{
    anaglyph_RemoveAnims(idleAnims);
    anaglyph_RemoveAnims(hitAnims);
    if (SCENE_IsAdded(&rbStartCenter))
        SCENE_RemoveAnim(&rbStartCenter);
    if (SCENE_IsAdded(&rbNotHitCenter))
        SCENE_RemoveAnim(&rbNotHitCenter);
    if (SCENE_IsAdded(&rbPickUp))
        SCENE_RemoveAnim(&rbPickUp);
}

static void anaglyph_SelectGallery(int index)
{
    anaglyph_Clear();
    switch (index) {
    case 0:
        SCENE_AddAnim(&gallery1, -1, -1, CLIP_Z);
        SCENE_AddAnim(&character1, -1, -1, BACKDROP_Z);
        break;
    case 1:
        SCENE_AddAnim(&gallery2, -1, -1, CLIP_Z);
        SCENE_AddAnim(&character2, -1, -1, BACKDROP_Z);
        break;
    case 2:
        SCENE_AddAnim(&gallery4, -1, -1, CLIP_Z);
        SCENE_AddAnim(&character4, -1, -1, BACKDROP_Z);
        break;
    case 3:
        SCENE_AddAnim(&gallery5, -1, -1, CLIP_Z);
        SCENE_AddAnim(&character5, -1, -1, BACKDROP_Z);
        break;
    case 4:
        SCENE_AddAnim(&gallery6, -1, -1, CLIP_Z);
        SCENE_AddAnim(&character6, -1, -1, BACKDROP_Z);
        break;
    }
}

static void anaglyph_Stop(void)
{
    if (currentShow->id != SHOW_RUBBERBALL)
        anaglyph_StopAnims();
}

static void anaglyph_StopAnims(void)
{
    int i;

    for (i = 0; i < (int)LENGTH(allAnims) - 1; i++) {
        Anim *anim = allAnims[i];

        if (SCENE_IsAdded(anim))
            SCENE_StopAnim(anim);
    }
}

static void anaglyph_LoadDialog(void)
{
    int index = anaglyph_ChooseScene();

    if (index >= 0) {
        Show *show = &shows[index];

        if (show->award >= 0 && !AWARDDLG_IsSceneUnlocked(show->award))
            MSGDLG_Show(LANGUAGE_GetText("anaglyph:NOTAVAILABLE"), LANGUAGE_GetText("anaglyph:NOTAVAILABLEDESC"),
                MSGDLG_OK);
        else if (show->id == SHOW_JIGSAW)
            GAME_SetScene("jigsaw", AWARD_ANAGLYPHS);
        else
            anaglyph_Load(show);
    }
}

static int anaglyph_ChooseScene(void)
{
    Point size = {238, 23};
    Surface *items[LENGTH(shows)];
    int i;
    int index;

    for (i = 0; i < (int)LENGTH(shows); i++) {
        Show *show = &shows[i];

        LISTBOX_SetFont(&titleFont);
        if (show->award >= 0 && !AWARDDLG_IsSceneUnlocked(show->award))
            LISTBOX_SetFont(&lockedFont);
        items[i] = LISTBOX_CreateTextSurface(LANGUAGE_GetText(show->title), &size);
    }
    index = LISTDLG_ShowAt(240, 10, LANGUAGE_GetText("anaglyph:LOADTITLE"), items, NULL, LENGTH(items), LISTDLG_CANCEL,
        NULL);
    for (i = 0; i < (int)LENGTH(items); i++)
        WINDRAW_DestroySurface(items[i]);
    return index;
}

static void anaglyph_End(void)
{
    PLAYER_SetFrameRate(-1);
    if (currentShow) {
        int index = currentShow - shows;

        PROFILE_SetSectionData(DATA_SHOW, &index, sizeof(index));
    }
    anaglyph_DestroyControls();
}

static void anaglyph_DestroyControls(void)
{
    LISTBOX_Destroy(&clipList);
    LABEL_Destroy(&titleLabel);
    LABEL_Destroy(&captionLabel);
    LABEL_Destroy(&valueLabel);
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&titleFont);
    DRAW_DestroyFont(&lockedFont);
}

static void anaglyph_MouseDown(int hotspot, int x, int y)
{
    int index;

    if (hotspot != BUTTON_PLAY) {
        SLIDER_MouseDown(hotspot, x, y);
        index = LISTBOX_Click(&clipList, x, y);
        if (index >= 0 && selected != index)
            anaglyph_Select(index);
    } else {
        anaglyph_ClickBall();
    }
}

static void anaglyph_ClickBall(void)
{
    if (!clicks)
        clickTime = EVENT_GetTime();
    clicks++;
}

static void anaglyph_AnimStarted(Anim *anim)
{
    switch (currentShow->id) {
    case SHOW_YARD:
        if (anim == &yardSolan)
            SCENE_PlayAnim(&yardPump);
        break;
    }
}

static void anaglyph_AnimFinished(Anim *anim)
{
    switch (currentShow->id) {
    case SHOW_YARD:
        if (anim == &yardPump)
            SCENE_RemoveAnim(anim);
        anaglyph_SceneFinished(yardAnims, anim);
        break;
    case SHOW_PEE:
        anaglyph_SceneFinished(peeAnims, anim);
        break;
    case SHOW_TVROOM:
        anaglyph_SceneFinished(tvroomAnims, anim);
        break;
    case SHOW_RUBBERBALL:
        anaglyph_BallFinished(anim);
        break;
    case SHOW_OUTRO:
        if (anim == &outroShot)
            break;
        /* fall through */
    case SHOW_HOUSE:
    case SHOW_OUTTENT:
    case SHOW_INTENT:
    case SHOW_PINGPONG:
    case SHOW_CARS:
    case SHOW_GALLERY:
        anaglyph_StopAnims();
        finished = 1;
        break;
    }
}

static void anaglyph_BallFinished(Anim *anim)
{
    int direction = 0;
    int *nextDirection = NULL;
    int state = anaglyph_GetBallState(anim, &direction);
    int next;

    if (state == -1)
        return;
    next = state;
    switch (state) {
    case BALL_IDLE:
        if (anaglyph_BallClicked()) {
            next = BALL_START;
            demoHits = EVENT_RandomRange(MIN_DEMO_HITS, DEMO_HITS_END);
            hits = 0;
            anaglyph_PrintHits();
        }
        break;
    case BALL_START:
        next = BALL_HIT;
        nextDirection = &direction;
        break;
    case BALL_HIT:
        if (anaglyph_BallHit(EVENT_GetTime())) {
            hits++;
            anaglyph_PrintHits();
        } else {
            next = BALL_MISS;
            nextDirection = &direction;
        }
        break;
    case BALL_MISS:
        next = BALL_PICK_UP;
        anaglyph_AddScore();
        break;
    case BALL_PICK_UP:
        next = BALL_IDLE;
        break;
    }
    SCENE_RemoveAnim(anim);
    SCENE_PlayAnim(anaglyph_GetBallAnim(next, nextDirection));
}

static int anaglyph_BallClicked(void)
{
    return clicks > 0;
}

static int anaglyph_BallHit(int time)
{
    int limit;

    switch (selected) {
    case BALL_DEMO:
        time = hits < demoHits;
        break;
    case BALL_GAME:
        time -= clickTime;
        limit = (100 - hits) * 20;
        if (limit < SHORT_HIT_WINDOW)
            limit = (160 - hits) * 5;
        if (limit < MIN_HIT_WINDOW)
            limit = MIN_HIT_WINDOW;
        time = time <= limit;
        break;
    }
    return time;
}

static void anaglyph_AddScore(void)
{
    switch (selected) {
    case BALL_GAME:
        HISCORE_Add(0, hits, NULL, HISCORE_POINTS, &entry, positions);
        gamesPlayed++;
        break;
    }
}

static int anaglyph_GetBallState(Anim *anim, int *direction)
{
    int index;

    if (direction)
        *direction = 0;
    if (anaglyph_IndexOf(idleAnims, anim) >= 0)
        return BALL_IDLE;
    index = anaglyph_IndexOf(hitAnims, anim);
    if (index >= 0) {
        if (direction)
            *direction = index / BALL_DIRECTIONS;
        return BALL_HIT;
    }
    if (anim == &rbStartCenter) {
        if (direction)
            *direction = 0;
        return BALL_START;
    }
    if (anim == &rbNotHitCenter)
        return BALL_MISS;
    if (anim == &rbPickUp)
        return BALL_PICK_UP;
    return -1;
}

static int anaglyph_IndexOf(Anim **anims, Anim *anim)
{
    int i;

    for (i = 0; anims[i]; i++) {
        if (anims[i] == anim)
            return i;
    }
    return -1;
}

static void anaglyph_SceneFinished(Anim **anims, Anim *anim)
{
    if (selected == 0)
        anaglyph_PlayNext(anims, anim);
    else
        anaglyph_FinishSequence(anims, anim);
}

static void anaglyph_PlayNext(Anim **anims, Anim *anim)
{
    int index = anaglyph_IndexOf(anims, anim);

    if (index >= 0) {
        index++;
        if (index < anaglyph_CountAnims(anims)) {
            SCENE_RemoveAnim(anim);
            SCENE_PlayAnim(anims[index]);
        } else {
            anaglyph_StopAnims();
            finished = 1;
        }
    }
}

static void anaglyph_FinishSequence(Anim **anims, Anim *anim)
{
    if (anaglyph_IndexOf(anims, anim) >= 0) {
        anaglyph_StopAnims();
        finished = 1;
    }
}

static void anaglyph_SliderChange(int slider, int value)
{
    if (slider == SLIDER_CLIPS)
        LISTBOX_SetTop(&clipList, value);
}

static void anaglyph_ButtonClick(int button, int x, int y)
{
    switch (button) {
    case BUTTON_HELP:
        anaglyph_Help();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_LOAD:
        anaglyph_LoadDialog();
        break;
    case BUTTON_PLAY:
        anaglyph_Play();
        break;
    case BUTTON_STOP:
        anaglyph_Stop();
        anaglyph_ShowHiscores();
        break;
    case BUTTON_PRINT:
        anaglyph_Print();
        break;
    case BUTTON_FASTER:
        if (currentShow->id != SHOW_RUBBERBALL)
            anaglyph_SetFrameRate(frameRate + 1);
        break;
    case BUTTON_SLOWER:
        if (currentShow->id != SHOW_RUBBERBALL)
            anaglyph_SetFrameRate(frameRate - 1);
        break;
    }
}

static void anaglyph_Help(void)
{
    if (currentShow->id != SHOW_RUBBERBALL)
        HELP_Show();
    else
        HELP_ShowFile("rubberball.ini");
}

static void anaglyph_ShowHiscores(void)
{
    if (currentShow->id == SHOW_RUBBERBALL) {
        HiscoreEntry *last = NULL;
        int *ranks = NULL;
        char *title = LANGUAGE_GetText("anaglyph:SCENE_RUBBERBALL");

        if (gamesPlayed > 0) {
            last = &entry;
            ranks = positions;
        }
        HISCORE_Show(title, 0, last, ranks, HISCORE_POINTS);
    }
}

static void anaglyph_Play(void)
{
    switch (currentShow->id) {
    case SHOW_YARD:
        anaglyph_PlaySequence(yardAnims);
        break;
    case SHOW_PEE:
        anaglyph_PlaySequence(peeAnims);
        break;
    case SHOW_TVROOM:
        anaglyph_PlaySequence(tvroomAnims);
        break;
    case SHOW_RUBBERBALL:
        break;
    default:
        anaglyph_PlayAnims();
        break;
    }
}

static void anaglyph_PlayAnims(void)
{
    int i;

    for (i = 0; i < (int)LENGTH(allAnims) - 1; i++) {
        Anim *anim = allAnims[i];

        if (SCENE_IsAdded(anim) && !SCENE_IsPlaying(anim)) {
            if (finished)
                SCENE_StartAnim(anim);
            else
                SCENE_LoopAnim(anim);
            SCENE_InvalidateAnim(anim, NULL);
        }
    }
    finished = 0;
}

static void anaglyph_PlaySequence(Anim **anims)
{
    if (finished && selected == 0) {
        anaglyph_RemoveAnims(anims);
        SCENE_AddAnim(anims[0], -1, -1, anims[0]->defaultZ);
    }
    anaglyph_PlayAnims();
}

static void anaglyph_Print(void)
{
    Anim *visible[LENGTH(allAnims) - 1];
    int count = 0;
    int i;
    Rect bounds;
    Rect rect;
    Point size;
    Surface *picture;

    if (MSGDLG_Show(LANGUAGE_GetText("anaglyph:ACTIVITY_TITLE"), LANGUAGE_GetText("anaglyph:ACTIVITY_TEXT"),
            MSGDLG_YES | MSGDLG_NO)
        != MSGDLG_YES)
        return;
    for (i = 0; i < (int)LENGTH(allAnims) - 1; i++) {
        Anim *anim = allAnims[i];

        if (SCENE_IsAdded(anim) && anim->visible) {
            SCENE_GetAnimRect(anim, &rect);
            if (count > 0)
                RECT_Union(&bounds, &bounds, &rect);
            else
                bounds = rect;
            visible[count++] = anim;
        }
    }
    RECT_GetSize(&bounds, &size.x, &size.y);
    picture = DRAW_CreateSurface(size.x, size.y);
    WINDRAW_FillRect(picture, NULL, 0);
    qsort(visible, count, sizeof(visible[0]), anaglyph_CompareAnims);
    for (i = 0; i < count; i++) {
        Anim *anim = visible[i];
        Point pos;

        SCENE_GetAnimRect(anim, &rect);
        pos.x = rect.left - bounds.left;
        pos.y = rect.top - bounds.top;
        WINDRAW_Blt(picture, pos.x, pos.y, anim->surface, NULL, anim->transparent ? BLT_TRANSPARENT : 0);
    }
    activity.data = 0;
    activity.scene = "anaglyph";
    activity.picture = picture;
    GAME_SetScene("activity", (intptr_t)&activity);
}

static int anaglyph_CompareAnims(const void *a, const void *b)
{
    return (*(Anim **)a)->z - (*(Anim **)b)->z;
}

static int anaglyph_CountAnims(Anim **anims)
{
    int count;

    for (count = 0; anims[count]; count++)
        ;
    return count;
}
