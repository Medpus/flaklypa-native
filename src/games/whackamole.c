#include "games/whackamole.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/help.h"
#include "dialogs/hiscore.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "gui/button.h"
#include "gui/label.h"
#include "menus/tournament.h"

#define HOUSES 12
#define RIGHT_SIDE_CHANCE 500
#define LEVEL_ROUNDING 5000
#define SCORE_PER_BIRD 13
#define SCORE_PER_PERCENT 29
#define REQUIRED_PERCENT 7000
#define HIDE_CURSOR_SCORE 15000
#define HIDE_CURSOR_MILLISECONDS 250
#define HOUSE_TRIES 10
#define CURSOR_OFFSET_X 25
#define CURSOR_OFFSET_Y 16
#define LABEL_Z 11
#define ANIM_Z 10
#define BUTTON_Z 200
#define CURSOR_Z 250

enum {
    HOTSPOT_HOUSE_FIRST = 1,
    HOTSPOT_EXIT = 0x20,
    HOTSPOT_HELP,
    HOTSPOT_START
};

typedef struct {
    int birds;
    int squirrels;
    int hits;
    int unused;
    int time;
} Level;

static int whackamole_HandleEvent(Event *event);
static void whackamole_MouseDown(int hotspot, int x, int y);
static void whackamole_PlaySound(char *name);
static Anim *whackamole_FindSquirrel(int house);
static Anim *whackamole_FindBird(int house);
static Anim *whackamole_FindBirdRight(int house);
static void whackamole_PrintScore(void);
static void whackamole_PrintPercent(void);
static Unrounded whackamole_GetPercent(void);
static void whackamole_StartGame(void);
static void whackamole_StartLevel(void);
static void whackamole_RemoveAll(void);
static void whackamole_RemoveAnims(Anim *anims);
static void whackamole_Begin(intptr_t data);
static void whackamole_End(void);
static void whackamole_AnimFinished(Anim *anim);
static int whackamole_GetHouse(Anim *anim, Anim *anims);
static void whackamole_Tick(void);
static int whackamole_ShowBird(void);
static int whackamole_PickHouse(void);
static int whackamole_IsHouseFree(int house);
static int whackamole_ShowSquirrel(void);
static void whackamole_PrintTime(void);
static void whackamole_EndLevel(void);
static void whackamole_GameOver(void);
static void whackamole_HideCursor(void);
static void whackamole_Timer(int position, intptr_t data);
static void whackamole_ButtonClick(int hotspot, int x, int y);
static void whackamole_MouseMove(int hotspot, int x, int y);

static const Rect scoreRect = {618, 175, 753, 204};
static const Rect percentRect = {619, 224, 754, 248};
static const Rect levelRect = {622, 271, 714, 288};
static const Rect timeRect = {620, 297, 717, 321};
static const int limits[HISCORE_LEVELS] = {2500, 5000, 10000, 20000};

static Anim birdsAppear[HOUSES] = {{"bird house 1a.lst", 1, 1, 1, 0, 1, 299, 90},
    {"bird house 2a.lst", 1, 1, 1, 0, 2, 379, 87}, {"bird house 3a", 1, 1, 1, 0, 3, 460, 203},
    {"bird house 4a", 1, 1, 1, 0, 4, 406, 304}, {"bird house 5a", 1, 1, 1, 0, 5, 490, 406},
    {"bird house 6a.lst", 1, 1, 1, 0, 6, 353, 474}, {"bird house 7a", 1, 1, 1, 0, 7, 718, 434},
    {"bird nest 1a.lst", 1, 1, 1, 0, 8, 0, 262}, {"bird nest 2a.lst", 1, 1, 1, 0, 9, 164, 146},
    {"bird nest 3a.lst", 1, 1, 1, 0, 10, 166, 463}, {"bird nest 4a.lst", 1, 1, 1, 0, 11, 557, 42},
    {"bird nest 5a.lst", 1, 1, 1, 0, 12, 533, 368}};
static Anim birdsReact1[HOUSES] = {{"bird house 1b1.lst", 1, 1, 1, 0, 1, 299, 90},
    {"bird house 2b1.lst", 1, 1, 1, 0, 2, 379, 87}, {"bird house 3b1", 1, 1, 1, 0, 3, 460, 203},
    {"bird house 4b1", 1, 1, 1, 0, 4, 406, 304}, {"bird house 5b1", 1, 1, 1, 0, 5, 490, 406},
    {"bird house 6b1.lst", 1, 1, 1, 0, 6, 353, 474}, {"bird house 7b1", 1, 1, 1, 0, 7, 718, 434},
    {"bird nest 1b1.lst", 1, 1, 1, 0, 8, 0, 262}, {"bird nest 2b1.lst", 1, 1, 1, 0, 9, 164, 146},
    {"bird nest 3b1.lst", 1, 1, 1, 0, 10, 166, 463}, {"bird nest 4b1.lst", 1, 1, 1, 0, 11, 557, 42},
    {"bird nest 5b1.lst", 1, 1, 1, 0, 12, 533, 368}};
static Anim birdsReact2[HOUSES] = {{"bird house 1b2.lst", 1, 1, 1, 0, 1, 299, 90},
    {"bird house 2b2.lst", 1, 1, 1, 0, 2, 381, 87}, {"bird house 3b2", 1, 1, 1, 0, 3, 460, 196},
    {"bird house 4b2", 1, 1, 1, 0, 4, 404, 293}, {"bird house 5b2", 1, 1, 1, 0, 5, 490, 400},
    {"bird house 6b2.lst", 1, 1, 1, 0, 6, 351, 474}, {"bird house 7b2", 1, 1, 1, 0, 7, 718, 434},
    {"bird nest 1b2.lst", 1, 1, 1, 0, 8, 0, 268}, {"bird nest 2b2.lst", 1, 1, 1, 0, 9, 166, 148},
    {"bird nest 3b2.lst", 1, 1, 1, 0, 10, 167, 465}, {"bird nest 4b2.lst", 1, 1, 1, 0, 11, 557, 41},
    {"bird nest 5b2.lst", 1, 1, 1, 0, 12, 533, 366}};
static Anim birdsReact3[HOUSES] = {{"bird house 1b3.lst", 1, 1, 1, 0, 1, 293, 91},
    {"bird house 2b3.lst", 1, 1, 1, 0, 2, 374, 86}, {"bird house 3b3", 1, 1, 1, 0, 3, 460, 203},
    {"bird house 4b3", 1, 1, 1, 0, 4, 404, 304}, {"bird house 5b3", 1, 1, 1, 0, 5, 490, 406},
    {"bird house 6b3.lst", 1, 1, 1, 0, 6, 352, 474}, {"bird house 7b3", 1, 1, 1, 0, 7, 718, 431},
    {"bird nest 1b3.lst", 1, 1, 1, 0, 8, 0, 264}, {"bird nest 2b3.lst", 1, 1, 1, 0, 9, 165, 146},
    {"bird nest 3b3.lst", 1, 1, 1, 0, 10, 167, 465}, {"bird nest 4b3.lst", 1, 1, 1, 0, 11, 564, 46},
    {"bird nest 5b3.lst", 1, 1, 1, 0, 12, 533, 370}};
static Anim birdsLeave[HOUSES] = {{"bird house 1c.lst", 1, 1, 1, 0, 1, 299, 90},
    {"bird house 2c.lst", 1, 1, 1, 0, 2, 379, 87}, {"bird house 3c", 1, 1, 1, 0, 3, 460, 203},
    {"bird house 4c", 1, 1, 1, 0, 4, 406, 304}, {"bird house 5c", 1, 1, 1, 0, 5, 490, 406},
    {"bird house 6c.lst", 1, 1, 1, 0, 6, 353, 474}, {"bird house 7c", 1, 1, 1, 0, 7, 718, 434},
    {"bird nest 1c.lst", 1, 1, 1, 0, 8, 0, 262}, {"bird nest 2c.lst", 1, 1, 1, 0, 9, 164, 146},
    {"bird nest 3c.lst", 1, 1, 1, 0, 10, 166, 463}, {"bird nest 4c.lst", 1, 1, 1, 0, 11, 557, 42},
    {"bird nest 5c.lst", 1, 1, 1, 0, 12, 533, 368}};
static Anim birdsAppearRight[HOUSES] = {{"bird house 1ar", 1, 1, 1, 0, 1, 299, 90},
    {"bird house 2ar", 1, 1, 1, 0, 2, 379, 87}, {"bird house 3ar", 1, 1, 1, 0, 3, 460, 203},
    {"bird house 4ar", 1, 1, 1, 0, 4, 406, 304}, {"bird house 5ar", 1, 1, 1, 0, 5, 490, 406},
    {"bird house 6ar", 1, 1, 1, 0, 6, 353, 474}, {"bird house 7ar", 1, 1, 1, 0, 7, 718, 434},
    {"bird nest 1ar", 1, 1, 1, 0, 8, 0, 262}, {"bird nest 2ar", 1, 1, 1, 0, 9, 164, 146},
    {"bird nest 3ar", 1, 1, 1, 0, 10, 166, 463}, {"bird nest 4ar", 1, 1, 1, 0, 11, 557, 42},
    {"bird nest 5ar", 1, 1, 1, 0, 12, 533, 368}};
static Anim birdsReact1Right[HOUSES] = {{"bird house 1b1r", 1, 1, 1, 0, 1, 299, 90},
    {"bird house 2b1r", 1, 1, 1, 0, 2, 379, 87}, {"bird house 3b1r", 1, 1, 1, 0, 3, 460, 203},
    {"bird house 4b1r", 1, 1, 1, 0, 4, 406, 304}, {"bird house 5b1r", 1, 1, 1, 0, 5, 490, 406},
    {"bird house 6b1r", 1, 1, 1, 0, 6, 353, 474}, {"bird house 7b1r", 1, 1, 1, 0, 7, 718, 434},
    {"bird nest 1b1r", 1, 1, 1, 0, 8, 0, 262}, {"bird nest 2b1r", 1, 1, 1, 0, 9, 164, 146},
    {"bird nest 3b1r", 1, 1, 1, 0, 10, 166, 463}, {"bird nest 4b1r", 1, 1, 1, 0, 11, 557, 42},
    {"bird nest 5b1r", 1, 1, 1, 0, 12, 533, 368}};
static Anim birdsReact2Right[HOUSES] = {{"bird house 1b2r", 1, 1, 1, 0, 1, 299, 90},
    {"bird house 2b2r", 1, 1, 1, 0, 2, 381, 87}, {"bird house 3b2r", 1, 1, 1, 0, 3, 460, 196},
    {"bird house 4b2r", 1, 1, 1, 0, 4, 404, 293}, {"bird house 5b2r", 1, 1, 1, 0, 5, 490, 400},
    {"bird house 6b2r", 1, 1, 1, 0, 6, 351, 474}, {"bird house 7b2r", 1, 1, 1, 0, 7, 718, 434},
    {"bird nest 1b2r", 1, 1, 1, 0, 8, 0, 268}, {"bird nest 2b2r", 1, 1, 1, 0, 9, 166, 148},
    {"bird nest 3b2r", 1, 1, 1, 0, 10, 167, 465}, {"bird nest 4b2r", 1, 1, 1, 0, 11, 557, 41},
    {"bird nest 5b2r", 1, 1, 1, 0, 12, 533, 366}};
static Anim birdsReact3Right[HOUSES] = {{"bird house 1b3r", 1, 1, 1, 0, 1, 293, 91},
    {"bird house 2b3r", 1, 1, 1, 0, 2, 374, 86}, {"bird house 3b3r", 1, 1, 1, 0, 3, 460, 203},
    {"bird house 4b3r", 1, 1, 1, 0, 4, 404, 304}, {"bird house 5b3r", 1, 1, 1, 0, 5, 490, 406},
    {"bird house 6b3r", 1, 1, 1, 0, 6, 352, 474}, {"bird house 7b3r", 1, 1, 1, 0, 7, 718, 431},
    {"bird nest 1b3r", 1, 1, 1, 0, 8, 0, 264}, {"bird nest 2b3r", 1, 1, 1, 0, 9, 165, 146},
    {"bird nest 3b3r", 1, 1, 1, 0, 10, 167, 465}, {"bird nest 4b3r", 1, 1, 1, 0, 11, 564, 46},
    {"bird nest 5b3r", 1, 1, 1, 0, 12, 533, 370}};
static Anim birdsLeaveRight[HOUSES] = {{"bird house 1cr", 1, 1, 1, 0, 1, 299, 90},
    {"bird house 2cr", 1, 1, 1, 0, 2, 379, 87}, {"bird house 3cr", 1, 1, 1, 0, 3, 460, 203},
    {"bird house 4cr", 1, 1, 1, 0, 4, 406, 304}, {"bird house 5cr", 1, 1, 1, 0, 5, 490, 406},
    {"bird house 6cr", 1, 1, 1, 0, 6, 353, 474}, {"bird house 7cr", 1, 1, 1, 0, 7, 718, 434},
    {"bird nest 1cr", 1, 1, 1, 0, 8, 0, 262}, {"bird nest 2cr", 1, 1, 1, 0, 9, 164, 146},
    {"bird nest 3cr", 1, 1, 1, 0, 10, 166, 463}, {"bird nest 4cr", 1, 1, 1, 0, 11, 557, 42},
    {"bird nest 5cr", 1, 1, 1, 0, 12, 533, 368}};
static Anim squirrelsAppear[HOUSES] = {{"squirrel house 1a", 1, 1, 1, 0, 1, 298, 91},
    {"squirrel house 2a", 1, 1, 1, 0, 2, 371, 82}, {"squirrel house 3a", 1, 1, 1, 0, 3, 460, 198},
    {"squirrel house 4a", 1, 1, 1, 0, 4, 421, 303}, {"squirrel house 5a", 1, 1, 1, 0, 5, 490, 409},
    {"squirrel house 6a", 1, 1, 1, 0, 6, 352, 477}, {"squirrel house 7a", 1, 1, 1, 0, 7, 677, 432},
    {"squirrel nest 1a", 1, 1, 1, 0, 8, 30, 273}, {"squirrel nest 2a", 1, 1, 1, 0, 9, 203, 157},
    {"squirrel nest 3a", 1, 1, 1, 0, 10, 198, 466}, {"squirrel nest 4a", 1, 1, 1, 0, 11, 603, 49},
    {"squirrel nest 5a", 1, 1, 1, 0, 12, 571, 368}};
static Anim squirrelsReact[HOUSES] = {{"squirrel house 1b1", 1, 1, 1, 0, 1, 298, 91},
    {"squirrel house 2b1", 1, 1, 1, 0, 2, 371, 82}, {"squirrel house 3b1", 1, 1, 1, 0, 3, 460, 198},
    {"squirrel house 4b1", 1, 1, 1, 0, 4, 421, 303}, {"squirrel house 5b1", 1, 1, 1, 0, 5, 490, 409},
    {"squirrel house 6b1", 1, 1, 1, 0, 6, 352, 477}, {"squirrel house 7b1", 1, 1, 1, 0, 7, 677, 432},
    {"squirrel nest 1b1", 1, 1, 1, 0, 8, 30, 273}, {"squirrel nest 2b1", 1, 1, 1, 0, 9, 203, 157},
    {"squirrel nest 3b1", 1, 1, 1, 0, 10, 198, 466}, {"squirrel nest 4b1", 1, 1, 1, 0, 11, 603, 49},
    {"squirrel nest 5b1", 1, 1, 1, 0, 12, 571, 368}};
static Anim squirrelsLeave[HOUSES] = {{"squirrel house 1c", 1, 1, 1, 0, 1, 298, 91},
    {"squirrel house 2c", 1, 1, 1, 0, 2, 371, 82}, {"squirrel house 3c", 1, 1, 1, 0, 3, 460, 198},
    {"squirrel house 4c", 1, 1, 1, 0, 4, 421, 303}, {"squirrel house 5c", 1, 1, 1, 0, 5, 490, 409},
    {"squirrel house 6c", 1, 1, 1, 0, 6, 352, 477}, {"squirrel house 7c", 1, 1, 1, 0, 7, 677, 432},
    {"squirrel nest 1c", 1, 1, 1, 0, 8, 30, 273}, {"squirrel nest 2c", 1, 1, 1, 0, 9, 203, 157},
    {"squirrel nest 3c", 1, 1, 1, 0, 10, 198, 466}, {"squirrel nest 4c", 1, 1, 1, 0, 11, 603, 49},
    {"squirrel nest 5c", 1, 1, 1, 0, 12, 571, 368}};
static Anim birdSounds[HOUSES] = {{"bird house 1b1.s", 1, 0, 0, 1}, {"bird house 2b1.s", 1, 0, 0, 1},
    {"bird house 3b1.s", 1, 0, 0, 1}, {"bird house 4b1.s", 1, 0, 0, 1}, {"bird house 5b1.s", 1, 0, 0, 1},
    {"bird house 6b1.s", 1, 0, 0, 1}, {"bird house 7b1.s", 1, 0, 0, 1}, {"bird nest 1b1.s", 1, 0, 0, 1},
    {"bird nest 2b1.s", 1, 0, 0, 1}, {"bird nest 3b1.s", 1, 0, 0, 1}, {"bird nest 4b1.s", 1, 0, 0, 1},
    {"bird nest 5b1.s", 1, 0, 0, 1}};
static const Level levels[] = {{21, 6, 3, 4, 60000}, {24, 9, 3, 4, 60000}, {27, 12, 3, 5, 60000}, {30, 9, 3, 5, 60000},
    {33, 12, 3, 6, 60000}, {36, 15, 3, 6, 60000}, {39, 18, 2, 7, 50000}, {42, 21, 2, 8, 50000}, {45, 24, 2, 9, 50000},
    {48, 27, 2, 12, 50000}, {51, 30, 2, 14, 50000}, {54, 33, 2, 15, 50000}, {57, 36, 1, 16, 40000},
    {60, 39, 1, 17, 40000}, {63, 42, 1, 18, 40000}, {66, 45, 1, 19, 40000}, {69, 48, 1, 20, 40000},
    {72, 51, 1, 21, 40000}};
static Anim sound = {" ", 1};
static Anim startButton = {"startbuttn", 0, 1, 1, 0, HOTSPOT_START, 203, 238};
static Anim cursor = {"cursor", 1, 1, 1, 1, 0, 203, 238};

Scene WHACKAMOLE_scene = {SCENE_SUBGAME, "whackamole", "house", "whackamole:GAMENAME", NULL,
    {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, whackamole_HandleEvent, 0};

static Anim timeLabel;
static int squirrelInterval;
static Anim scoreLabel;
static int mouseMode;
static int balance;
static int levelTime;
static int squirrelsShown;
static int birdsShown;
static Timer *cursorTimer;
static int level;
static Anim levelLabel;
static int fed;
static int nextBirdTime;
static int nextSquirrelTime;
static int mouseBlocking;
static int attempts;
static int birdInterval;
static int requiredPercent;
static const Level *current;
static int score;
static int cursorHidden;
static Anim percentLabel;
static int startTime;
static int occupied[HOUSES];
static int playing;
static int hitsLeft[HOUSES];
static Font font;

static int whackamole_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_MOUSE_MOVE:
    case EVENT_MOUSE_DRAG:
        whackamole_MouseMove(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BEGIN_SCENE:
        whackamole_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        whackamole_End();
        break;
    case EVENT_MOUSE_DOWN:
        whackamole_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        whackamole_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TICK:
        whackamole_Tick();
        break;
    case EVENT_TIMER:
        whackamole_Timer(event->position, event->data);
        break;
    case EVENT_BUTTON_CLICK:
        whackamole_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    }
    return 0;
}

static void whackamole_MouseDown(int hotspot, int x, int y)
{
    Anim *anim;

    if (playing) {
        if (hotspot > 0 && hotspot <= LENGTH(occupied) && !occupied[--hotspot]) {
            anim = whackamole_FindSquirrel(hotspot);
            if (anim) {
                if (anim != &squirrelsLeave[hotspot]) {
                    SCENE_RemoveAnim(anim);
                    occupied[hotspot] = 1;
                    SCENE_AddAnim(&squirrelsLeave[hotspot], -1, -1, ANIM_Z);
                    SCENE_StartAnim(&squirrelsLeave[hotspot]);
                }
                whackamole_PlaySound("false");
                balance--;
                attempts++;
                whackamole_PrintScore();
                whackamole_PrintPercent();
            } else if ((anim = whackamole_FindBird(hotspot)) != NULL) {
                if (anim != &birdsLeave[hotspot]) {
                    SCENE_RemoveAnim(anim);
                    if (SCENE_IsAdded(&birdSounds[hotspot]))
                        SCENE_RemoveAnim(&birdSounds[hotspot]);
                    occupied[hotspot] = 1;
                    SCENE_AddAnim(&birdsLeave[hotspot], -1, -1, ANIM_Z);
                    SCENE_StartAnim(&birdsLeave[hotspot]);
                }
                whackamole_PlaySound("thank you on bird language1");
                balance++;
                fed++;
                whackamole_HideCursor();
                score += SCORE_PER_BIRD;
                whackamole_PrintScore();
                whackamole_PrintPercent();
            } else if ((anim = whackamole_FindBirdRight(hotspot)) != NULL) {
                if (anim != &birdsLeaveRight[hotspot]) {
                    SCENE_RemoveAnim(anim);
                    if (SCENE_IsAdded(&birdSounds[hotspot]))
                        SCENE_RemoveAnim(&birdSounds[hotspot]);
                    occupied[hotspot] = 1;
                    SCENE_AddAnim(&birdsLeaveRight[hotspot], -1, -1, ANIM_Z);
                    SCENE_StartAnim(&birdsLeaveRight[hotspot]);
                }
                whackamole_PlaySound("thank you on bird language2");
                balance++;
                fed++;
                score += SCORE_PER_BIRD;
                whackamole_HideCursor();
                whackamole_PrintScore();
                whackamole_PrintPercent();
            }
        }
    } else if (hotspot == HOTSPOT_START) {
        whackamole_StartGame();
    }
}

static void whackamole_PlaySound(char *name)
{
    strcpy(sound.name, name);
    SCENE_PlayAnimClone(&sound);
}

static Anim *whackamole_FindSquirrel(int house)
{
    if (SCENE_IsAdded(&squirrelsAppear[house]))
        return &squirrelsAppear[house];
    if (SCENE_IsAdded(&squirrelsReact[house]))
        return &squirrelsReact[house];
    return SCENE_IsAdded(&squirrelsLeave[house]) ? &squirrelsLeave[house] : NULL;
}

static Anim *whackamole_FindBird(int house)
{
    if (SCENE_IsAdded(&birdsAppear[house]))
        return &birdsAppear[house];
    if (SCENE_IsAdded(&birdsReact1[house]))
        return &birdsReact1[house];
    if (SCENE_IsAdded(&birdsReact2[house]))
        return &birdsReact2[house];
    if (SCENE_IsAdded(&birdsReact3[house]))
        return &birdsReact3[house];
    return SCENE_IsAdded(&birdsLeave[house]) ? &birdsLeave[house] : NULL;
}

static Anim *whackamole_FindBirdRight(int house)
{
    if (SCENE_IsAdded(&birdsAppearRight[house]))
        return &birdsAppearRight[house];
    if (SCENE_IsAdded(&birdsReact1Right[house]))
        return &birdsReact1Right[house];
    if (SCENE_IsAdded(&birdsReact2Right[house]))
        return &birdsReact2Right[house];
    if (SCENE_IsAdded(&birdsReact3Right[house]))
        return &birdsReact3Right[house];
    return SCENE_IsAdded(&birdsLeaveRight[house]) ? &birdsLeaveRight[house] : NULL;
}

static void whackamole_PrintScore(void)
{
    char text[256];

    sprintf(text, "%s: %d", LANGUAGE_GetText("whackamole:POINTS"), score);
    LABEL_Print(&scoreLabel, &font, text, 1);
}

static void whackamole_PrintPercent(void)
{
    char text[256];

    sprintf(text, "%s: %d", LANGUAGE_GetText("whackamole:PERCENT"), (int)whackamole_GetPercent());
    LABEL_Print(&percentLabel, &font, text, 1);
}

static Unrounded whackamole_GetPercent(void)
{
    if (!attempts)
        return 0.0f;
    return fed * 100.0f / attempts;
}

static void whackamole_StartGame(void)
{
    SCENE_RemoveAnim(&startButton);
    whackamole_RemoveAll();
    level = 0;
    score = 0;
    GAME_SetInProgress(1);
    playing = 1;
    whackamole_PrintScore();
    whackamole_PrintPercent();
    whackamole_StartLevel();
}

static void whackamole_StartLevel(void)
{
    char text[256];
    int x;
    int y;
    int time;

    current = &levels[level % LENGTH(levels)];
    level++;
    if (level > LENGTH(levels)) {
        int factor = 2 - level / LENGTH(levels);

        if (factor < 1)
            factor = 1;
        time = current->time * factor / 2;
        time -= time % LEVEL_ROUNDING;
    } else {
        time = current->time;
    }
    levelTime = time;
    memset(occupied, 0, sizeof(occupied));
    birdInterval = time / (current->birds + 1);
    squirrelInterval = time / (current->squirrels + 1);
    birdsShown = 0;
    squirrelsShown = 0;
    startTime = EVENT_GetTime();
    nextBirdTime = EVENT_Random(birdInterval) + startTime;
    nextSquirrelTime = EVENT_Random(squirrelInterval) + startTime;
    balance = 0;
    fed = 0;
    attempts = 0;
    sprintf(text, "%s: %d", LANGUAGE_GetText("whackamole:LEVEL"), level);
    LABEL_Print(&levelLabel, &font, text, 1);
    mouseMode = MOUSE_SetMode(0);
    mouseBlocking = MOUSE_SetBlocking(0);
    SCENE_AddAnim(&cursor, -1, -1, CURSOR_Z);
    SCENE_PlayAnim(&cursor);
    cursorHidden = 0;
    EVENT_GetMousePosition(&x, &y);
    SCENE_MoveAnim(&cursor, x - CURSOR_OFFSET_X, y - CURSOR_OFFSET_Y);
    whackamole_PrintScore();
    whackamole_PrintPercent();
}

static void whackamole_RemoveAll(void)
{
    whackamole_RemoveAnims(birdsAppear);
    whackamole_RemoveAnims(birdsReact1);
    whackamole_RemoveAnims(birdsReact2);
    whackamole_RemoveAnims(birdsReact3);
    whackamole_RemoveAnims(birdsLeave);
    whackamole_RemoveAnims(birdSounds);
    whackamole_RemoveAnims(birdsAppearRight);
    whackamole_RemoveAnims(birdsReact1Right);
    whackamole_RemoveAnims(birdsReact2Right);
    whackamole_RemoveAnims(birdsReact3Right);
    whackamole_RemoveAnims(birdsLeaveRight);
    whackamole_RemoveAnims(squirrelsAppear);
    whackamole_RemoveAnims(squirrelsReact);
    whackamole_RemoveAnims(squirrelsLeave);
}

static void whackamole_RemoveAnims(Anim *anims)
{
    int i;

    for (i = 0; i < HOUSES; i++) {
        if (SCENE_IsAdded(&anims[i]))
            SCENE_RemoveAnim(&anims[i]);
    }
}

static void whackamole_Begin(intptr_t data)
{
    playing = 0;
    MUSIC_Stop();
    MUSIC_Play("ambient10", 1);
    BITFONT_Load(&font, "Amerigo BT_14_");
    LABEL_CreateInRect(&scoreLabel, (Rect *)&scoreRect, LABEL_Z);
    LABEL_CreateInRect(&levelLabel, (Rect *)&levelRect, LABEL_Z);
    LABEL_CreateInRect(&timeLabel, (Rect *)&timeRect, LABEL_Z);
    LABEL_CreateInRect(&percentLabel, (Rect *)&percentRect, LABEL_Z);
    BUTTON_Init();
    BUTTON_SetZ(BUTTON_Z);
    BUTTON_Create(HOTSPOT_HELP, 2, 1, "help out", "help in", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOTSPOT_EXIT, 726, 2, "exit out", "exit in", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    SCENE_AddAnim(&startButton, -1, -1, BUTTON_Z);
    requiredPercent = REQUIRED_PERCENT;
    if (TOURNAMENT_IsActive()) {
        TOURNAMENT_ShowPlayerReady();
        whackamole_MouseDown(HOTSPOT_START, 0, 0);
    }
}

static void whackamole_End(void)
{
    DRAW_DestroyFont(&font);
    BUTTON_Destroy(HOTSPOT_HELP);
    BUTTON_Destroy(HOTSPOT_EXIT);
    BUTTON_Destroy(HOTSPOT_START);
    LABEL_Destroy(&scoreLabel);
    LABEL_Destroy(&levelLabel);
    LABEL_Destroy(&timeLabel);
    LABEL_Destroy(&percentLabel);
    MUSIC_Stop();
}

static void whackamole_AnimFinished(Anim *anim)
{
    int house;
    Anim *react;

    SCENE_RemoveAnim(anim);
    house = whackamole_GetHouse(anim, squirrelsLeave);
    if (house != -1) {
        occupied[house] = 0;
        return;
    }
    house = whackamole_GetHouse(anim, birdsLeaveRight);
    if (house != -1) {
        occupied[house] = 0;
        return;
    }
    house = whackamole_GetHouse(anim, birdsLeave);
    if (house != -1) {
        occupied[house] = 0;
        return;
    }
    house = whackamole_GetHouse(anim, squirrelsAppear);
    house = MAX(whackamole_GetHouse(anim, squirrelsReact), house);
    if (house != -1) {
        if (hitsLeft[house] > 0) {
            SCENE_AddAnim(&squirrelsReact[house], -1, -1, ANIM_Z);
            SCENE_StartAnim(&squirrelsReact[house]);
            hitsLeft[house]--;
        } else {
            SCENE_AddAnim(&squirrelsLeave[house], -1, -1, ANIM_Z);
            SCENE_StartAnim(&squirrelsLeave[house]);
        }
        return;
    }
    house = whackamole_GetHouse(anim, birdsAppear);
    house = MAX(whackamole_GetHouse(anim, birdsReact1), house);
    house = MAX(whackamole_GetHouse(anim, birdsReact2), house);
    house = MAX(whackamole_GetHouse(anim, birdsReact3), house);
    if (house != -1) {
        if (hitsLeft[house] > 0) {
            switch (EVENT_Random(3)) {
            case 0:
                react = &birdsReact1[house];
                break;
            case 1:
                react = &birdsReact2[house];
                break;
            case 2:
                react = &birdsReact3[house];
                break;
            }
            SCENE_AddAnim(react, -1, -1, ANIM_Z);
            SCENE_StartAnim(react);
            SCENE_PlayAnim(&birdSounds[house]);
            hitsLeft[house]--;
        } else {
            SCENE_AddAnim(&birdsLeave[house], -1, -1, ANIM_Z);
            SCENE_StartAnim(&birdsLeave[house]);
            if (SCENE_IsAdded(&birdSounds[house]))
                SCENE_RemoveAnim(&birdSounds[house]);
        }
    } else {
        house = whackamole_GetHouse(anim, birdsAppearRight);
        house = MAX(whackamole_GetHouse(anim, birdsReact1Right), house);
        house = MAX(whackamole_GetHouse(anim, birdsReact2Right), house);
        house = MAX(whackamole_GetHouse(anim, birdsReact3Right), house);
        if (house != -1) {
            if (hitsLeft[house] > 0) {
                switch (EVENT_Random(3)) {
                case 0:
                    react = &birdsReact1Right[house];
                    break;
                case 1:
                    react = &birdsReact2Right[house];
                    break;
                case 2:
                    react = &birdsReact3Right[house];
                    break;
                }
                SCENE_AddAnim(react, -1, -1, ANIM_Z);
                SCENE_StartAnim(react);
                SCENE_PlayAnim(&birdSounds[house]);
                hitsLeft[house]--;
            } else {
                SCENE_AddAnim(&birdsLeaveRight[house], -1, -1, ANIM_Z);
                SCENE_StartAnim(&birdsLeaveRight[house]);
                if (SCENE_IsAdded(&birdSounds[house]))
                    SCENE_RemoveAnim(&birdSounds[house]);
            }
        }
    }
}

static int whackamole_GetHouse(Anim *anim, Anim *anims)
{
    int i;

    for (i = 0; i < LENGTH(occupied); i++) {
        if (anim == &anims[i])
            return i;
    }
    return -1;
}

static void whackamole_Tick(void)
{
    if (!playing)
        return;
    whackamole_PrintTime();
    if (EVENT_GetTime() > startTime + levelTime) {
        whackamole_EndLevel();
        return;
    }
    if (EVENT_GetTime() > nextBirdTime && birdsShown < current->birds) {
        if (whackamole_ShowBird()) {
            birdsShown++;
            nextBirdTime = birdInterval * birdsShown + (EVENT_Random(birdInterval) + startTime);
        }
    }
    if (EVENT_GetTime() > nextSquirrelTime && squirrelsShown < current->squirrels) {
        if (whackamole_ShowSquirrel()) {
            squirrelsShown++;
            nextSquirrelTime = squirrelInterval * squirrelsShown + (EVENT_Random(squirrelInterval) + startTime);
        }
    }
}

static int whackamole_ShowBird(void)
{
    int house = whackamole_PickHouse();

    if (house == -1)
        return 0;
    if (EVENT_Random(1000) < RIGHT_SIDE_CHANCE) {
        SCENE_AddAnim(&birdsAppear[house], -1, -1, ANIM_Z);
        SCENE_PlayAnim(&birdsAppear[house]);
    } else {
        SCENE_AddAnim(&birdsAppearRight[house], -1, -1, ANIM_Z);
        SCENE_PlayAnim(&birdsAppearRight[house]);
    }
    hitsLeft[house] = EVENT_Random(current->hits) + 1;
    attempts++;
    return 1;
}

static int whackamole_PickHouse(void)
{
    int i;

    for (i = 0; i < HOUSE_TRIES; i++) {
        int house = EVENT_Random(HOUSES);

        if (whackamole_IsHouseFree(house))
            return house;
    }
    return -1;
}

static int whackamole_IsHouseFree(int house)
{
    if (SCENE_IsAdded(&birdsAppear[house]))
        return 0;
    if (SCENE_IsAdded(&birdsReact1[house]))
        return 0;
    if (SCENE_IsAdded(&birdsReact2[house]))
        return 0;
    if (SCENE_IsAdded(&birdsReact3[house]))
        return 0;
    if (SCENE_IsAdded(&birdsLeave[house]))
        return 0;
    if (SCENE_IsAdded(&birdsAppearRight[house]))
        return 0;
    if (SCENE_IsAdded(&birdsReact1Right[house]))
        return 0;
    if (SCENE_IsAdded(&birdsReact2Right[house]))
        return 0;
    if (SCENE_IsAdded(&birdsReact3Right[house]))
        return 0;
    if (SCENE_IsAdded(&birdsLeaveRight[house]))
        return 0;
    if (SCENE_IsAdded(&squirrelsAppear[house]))
        return 0;
    if (SCENE_IsAdded(&squirrelsReact[house]))
        return 0;
    return !SCENE_IsAdded(&squirrelsLeave[house]);
}

static int whackamole_ShowSquirrel(void)
{
    int house = whackamole_PickHouse();

    if (house == -1)
        return 0;
    SCENE_AddAnim(&squirrelsAppear[house], -1, -1, ANIM_Z);
    SCENE_PlayAnim(&squirrelsAppear[house]);
    hitsLeft[house] = EVENT_Random(current->hits) + 1;
    return 1;
}

static void whackamole_PrintTime(void)
{
    char text[256];
    int left = levelTime / 1000 - (EVENT_GetTime() - startTime) / 1000;

    sprintf(text, "%s: %02d:%02d", LANGUAGE_GetText("whackamole:TIME"), left / 60, left % 60);
    LABEL_Print(&timeLabel, &font, text, 1);
}

static void whackamole_EndLevel(void)
{
    SCENE_RemoveAnim(&cursor);
    MOUSE_SetBlocking(mouseBlocking);
    MOUSE_SetMode(mouseMode);
    whackamole_RemoveAll();
    whackamole_PrintScore();
    whackamole_PrintPercent();
    if (whackamole_GetPercent() >= requiredPercent * 0.01f) {
        MSGDLG_Show(LANGUAGE_GetText("whackamole:WELLDONE"), LANGUAGE_GetText("whackamole:NEXTLEVEL"), MSGDLG_OK);
        score += (int)(whackamole_GetPercent() - requiredPercent * 0.01f) * SCORE_PER_PERCENT;
        whackamole_StartLevel();
    } else {
        whackamole_GameOver();
    }
}

static void whackamole_GameOver(void)
{
    playing = 0;
    GAME_SetInProgress(0);
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:GAMEOVER"), LANGUAGE_GetText("whackamole:GAMEOVER"), MSGDLG_OK);
    HISCORE_SubmitScore(NULL, score, (int *)limits, NULL);
    if (!TOURNAMENT_IsActive())
        SCENE_AddAnim(&startButton, -1, -1, BUTTON_Z);
}

static void whackamole_HideCursor(void)
{
    if (score < HIDE_CURSOR_SCORE) {
        volatile int delay = (HIDE_CURSOR_SCORE - score) * HIDE_CURSOR_MILLISECONDS / 10000;

        if (delay >= 0) {
            cursorHidden = 1;
            cursorTimer = EVENT_AddTimer(EVENT_GetTime() + HIDE_CURSOR_MILLISECONDS, 0, 0);
            SCENE_MoveAnim(&cursor, SCENE_WIDTH, SCENE_HEIGHT);
        }
    }
}

static void whackamole_Timer(int position, intptr_t data)
{
    cursorHidden = 0;
}

static void whackamole_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case HOTSPOT_EXIT:
        GAME_GoBack();
        break;
    case HOTSPOT_HELP:
        HELP_Show();
        break;
    }
}

static void whackamole_MouseMove(int hotspot, int x, int y)
{
    if (SCENE_IsAdded(&cursor)) {
        if (cursorHidden) {
            SCENE_MoveAnim(&cursor, SCENE_WIDTH, SCENE_HEIGHT);
            return;
        }
        SCENE_MoveAnim(&cursor, x - CURSOR_OFFSET_X, y - CURSOR_OFFSET_Y);
    }
}
