#include "activities/fence.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dialogs/awarddlg.h"
#include "dialogs/editbox.h"
#include "dialogs/help.h"
#include "dialogs/inputdlg.h"
#include "dialogs/listdlg.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/debug.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/ini.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/path.h"
#include "engine/profile.h"
#include "gui/button.h"
#include "gui/label.h"
#include "gui/listbox.h"
#include "gui/slider.h"

#define PITCHES 18
#define PAGE_SIZE 16
#define MAX_NOTES 1024
#define MAX_SOUNDS 1024
#define MAX_TUNES 128
#define MAX_INSTRUMENTS 24
#define KEY_SIZE 32
#define TUNE_NAME_SIZE 1024
#define TUNE_SIGNATURE 255
#define NAME_LIMIT 32
#define NAME_FLAGS (EDITBOX_ALPHANUMERIC | EDITBOX_SPACES)
#define MIN_BPM 60
#define DEFAULT_BPM 120
#define MAX_BPM 240
#define BPM_STEP 10
#define MS_PER_MINUTE 60000
#define MS_PER_SECOND 1000
#define MARKER_TIME 250
#define FIRST_NOTE_X 50
#define NOTE_SPACING 43
#define NOTE_CENTER 42.0
#define STEM_DOWN 8
#define HIGH_LINE 14
#define TOP_LINE 16
#define LOW_LINE 2
#define BOTTOM_LINE 0
#define TRASH_PITCH (-1)
#define NO_DRAG (-1)
#define LINE_COUNT 4
#define LETTER 2
#define FIRST_NOTE 34
#define LAST_NOTE (FIRST_NOTE + PAGE_SIZE - 1)
#define PART_Z (-10)
#define CURSOR_Z 1
#define LINE_Z 2
#define LABEL_Z 3
#define NOTE_Z 4
#define MARKER_Z 5
#define BIRD_Z 6
#define EXIT_X 728
#define FASTER_X 249
#define SLOWER_X 191
#define INSTRUMENT_X 483
#define FILE_X 553
#define LOAD_Y 546
#define BUTTON_Y 548
#define SAVE_Y 573
#define SLIDER_X 40
#define SLIDER_Y 230
#define SLIDER_WIDTH 715
#define SLIDER_HEIGHT 35
#define FREE_X 274
#define PLAY_X 339
#define RECORD_X 402
#define PLAY_Y 549
#define RECORD_Y 547
#define DIALOG_X 249
#define DIALOG_Y 247
#define MIN_STEPS 10
#define EXTRA_STEPS 10
#define VERTICAL_JITTER 10
#define LAND_DISTANCE 150
#define TAKEOFF_DISTANCE 100
#define RANDOM_OFFSET (0.5f - rand() * INVERSE(RAND_MAX))
#define PROFILE_PART 0

enum {
    HOT_PART = -1,
    KEY_A1 = 1,
    KEY_B1,
    KEY_C1,
    KEY_D1,
    KEY_E1,
    KEY_F1,
    KEY_G1,
    KEY_A2,
    KEY_B2,
    KEY_C2,
    KEY_D2,
    KEY_E2,
    KEY_F2,
    KEY_G2,
    KEY_A3,
    KEY_B3,
    KEY_C3,
    KEY_D3,
    HOT_FREE,
    HOT_PLAY,
    HOT_RECORD,
    HOT_TUNES = 23,
    HOT_INSTRUMENT,
    HOT_LETTERS,
    HOT_NEW,
    HOT_FASTER,
    HOT_SLOWER,
    BTN_LOAD,
    BTN_SAVE,
    BTN_HELP,
    BTN_EXIT,
    SLIDER_PAGE
};

enum {
    ARRIVING,
    DEPARTING,
    FREE,
    PLAY,
    RECORD
};

enum {
    QUAVER,
    DOTTED_QUAVER,
    CROTCHET,
    DOTTED_CROTCHET,
    MINIM,
    DOTTED_MINIM,
    SEMIBREVE,
    DOTTED_SEMIBREVE,
    DURATIONS
};

enum {
    WAIT_TO_LAND,
    FLY_IN,
    APPROACH,
    LAND,
    PERCHED,
    WAIT_TO_LEAVE,
    TAKE_OFF,
    FLY_OUT
};

enum {
    TIMER_PLAY,
    TIMER_MARKER
};

typedef struct {
    int pitch, duration;
} Note;

typedef struct {
    Anim anim;
    Note note;
    int count;
    Point path[MIN_STEPS + EXTRA_STEPS + 1];
    float time, speed, delay;
    int state;
} Bird;

static int fence_HandleEvent(Event *event);
static void fence_Drop(int hotspot, int x, int y, Anim *anim, intptr_t data);
static void fence_ScrollToCursor(void);
static void fence_UpdateSlider(void);
static void fence_UpdateCursor(void);
static void fence_RefreshNotes(void);
static void fence_DrawNotes(void);
static int fence_NoteY(int x, int pitch);
static double fence_StaffY(double x);
static void fence_Drag(int hotspot, int x, int y, Anim *anim, intptr_t data);
static void fence_SliderChange(int id, int value);
static void fence_Begin(intptr_t data);
static void fence_LoadInstrument(int index);
static void fence_LoadTune(char *path);
static void fence_FlyAway(void);
static void fence_AddDepartingBird(int x, int y, Note *note);
static int fence_ReadTune(char *path);
static void fence_SetTempo(int tempo);
static void fence_InitNotes(void);
static void fence_FreePlay(void);
static void fence_Rewind(void);
static void fence_ShowMode(int id);
static void fence_EndFreePlay(void);
static void fence_Stop(void);
static void fence_EndRecord(void);
static void fence_End(void);
static void fence_CleanupSound(int all);
static void fence_FreeSound(Sound *sound);
static void fence_MouseDown(int hotspot, int x, int y);
static void fence_ChooseInstrument(void);
static void fence_ChooseTune(void);
static void fence_Strike(int pitch);
static int fence_Advance(void);
static int fence_NextPage(void);
static void fence_PlayNote(int pitch);
static Sound *fence_AllocSound(void);
static void fence_Play(void);
static int fence_PlayNext(void);
static void fence_Record(void);
static void fence_BeginDrag(int slot);
static void fence_RightMouseDown(int hotspot, int x, int y);
static void fence_ButtonClick(int id, int x, int y);
static int fence_SaveTune(char *path, char *name);
static void fence_KeyPress(int key);
static void fence_Timer(int time, intptr_t data);
static void fence_Tick(void);
static void fence_UpdateBirds(float delta);
static void fence_FlyIn(void);
static void fence_AddArrivingBird(int x, int y, Note *note);
static int fence_MoveBird(Bird *bird, float delta);

static const Rect freeRect = {273, 547, 333, 583};
static const Rect playRect = {339, 547, 399, 583};
static const Rect recordRect = {404, 547, 464, 583};
static const Rect bpmRect = {212, 548, 243, 578};
static const int lengths[DURATIONS] = {4, 6, 8, 12, 16, 24, 32, 48};
static const float flightSpeed = 0.4f;
static const float speedRange = 0.2f;
static const float arrivalDelay = 2.0f;
static const float arrivalRange = 4.0f;
static const float departureDelay = 1.5f;
static const float departureRange = 3.0f;
static const int arrivalWidth = 400;
static const int arrivalHeight = 300;
static const int departureWidth = 825;
static const int departureHeight = 200;

static char *instrumentSection = "instrument";
static char *noteNames[DURATIONS] = {
    "quaver", "quaver-dot", "crotchet", "crotchet-dot", "minim", "minim-dot", "semibreve", "semibreve-dot"};
static char *sampleNames[PITCHES] = {
    "A1", "B1", "C1", "D1", "E1", "F1", "G1", "A2", "B2", "C2", "D2", "E2", "F2", "G2", "A3", "B3", "C3", "D3"};
static char *pitchNames[PITCHES] = {
    "A", "B", "C", "D", "E", "F", "G", "A", "B", "C", "D", "E", "F", "G", "A", "B", "C", "D"};
static char *directions[] = {"up", "down"};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOT_PART, 0, 536};
static Anim marker = {"<unknown>", 0, 1, 1};
static Anim letters = {"letters", 0, 1, 1, 0, 0, 0, 450};
static Anim modeButton = {"<unknown>", 0, 1, 1};
static Anim microphone = {"mike", 0, 1, 1, 0, 0, 4, 441};
static Anim player = {"player", 0, 1, 1, 0, 0, 47, 484};
static Anim cursor = {"cursor", 0, 1, 1};
static Anim trash = {"trash", 0, 1, 1};
static Point landingUp = {0, 9}, landingDown = {0, 3};
static Point perchUp = {9, -7}, perchDown = {-9, -1};
static char *perchNames[DURATIONS] = {
    "crotchet", "crotchet", "crotchet", "crotchet", "minim", "minim", "semibreve", "semibreve"};
static double curve = -6.0, center = 395.0, radius = 367.0, baseline = 182.0, pitchStep = 8.5;
static HotspotCursor cursors[] = {{HOT_FREE, CURSOR_handUp}, {HOT_PLAY, CURSOR_handUp}, {HOT_RECORD, CURSOR_handUp},
    {BTN_LOAD, CURSOR_handUp}, {BTN_SAVE, CURSOR_handUp}, {HOT_FASTER, CURSOR_handUp}, {HOT_SLOWER, CURSOR_handUp},
    {HOT_LETTERS, CURSOR_handUp}, {SLIDER_PAGE, CURSOR_handUp}, {HOT_NEW, CURSOR_handUp}, {HOT_TUNES, CURSOR_handUp},
    {HOT_INSTRUMENT, CURSOR_handUp}, {KEY_A1, CURSOR_sound}, {KEY_B1, CURSOR_sound}, {KEY_C1, CURSOR_sound},
    {KEY_D1, CURSOR_sound}, {KEY_E1, CURSOR_sound}, {KEY_F1, CURSOR_sound}, {KEY_G1, CURSOR_sound},
    {KEY_A2, CURSOR_sound}, {KEY_B2, CURSOR_sound}, {KEY_C2, CURSOR_sound}, {KEY_D2, CURSOR_sound},
    {KEY_E2, CURSOR_sound}, {KEY_F2, CURSOR_sound}, {KEY_G2, CURSOR_sound}, {KEY_A3, CURSOR_sound},
    {KEY_B3, CURSOR_sound}, {KEY_C3, CURSOR_sound}, {KEY_D3, CURSOR_sound}, {-1, CURSOR_default}};
Scene FENCE_scene = {SCENE_ACTIVITY, "fence", "pee", "fence:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    fence_HandleEvent, 0};

static Anim playLabel, freeLabel, recordLabel, bpmLabel;
static Ini *instruments;
static Sound sounds[MAX_SOUNDS];
static int birdCount, jitter, instrument;
static Timer *markerTimer, *playTimer;
static Bird birds[PAGE_SIZE];
static int current;
static Font listFont, font;
static Sound *samples[PITCHES], *birdSound;
static Anim notes[PAGE_SIZE], lines[PAGE_SIZE][LINE_COUNT];
static unsigned int lastTime;
static int previousMode, showLetters, first, mode;
static Note tune[MAX_NOTES];
static int count, bpm;
static char title[TUNE_NAME_SIZE];
static int dragged;

static int fence_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        fence_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        fence_End();
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        fence_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_DRAG:
        fence_Drag(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
        break;
    case EVENT_DROP:
        fence_Drop(event->hotspot, EVENT_X(event), EVENT_Y(event), (Anim *)event->data, event->dragData);
        break;
    case EVENT_KEY_PRESS:
        fence_KeyPress(event->position);
        break;
    case EVENT_TIMER:
        fence_Timer(event->position, event->data);
        break;
    case EVENT_TICK:
        fence_Tick();
        break;
    case EVENT_SLIDER_CHANGE:
        fence_SliderChange(event->position, event->hotspot);
        break;
    case EVENT_BUTTON_CLICK:
        fence_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_DOWN:
        fence_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        if (mode == PLAY)
            return 1;
        break;
    }
    return 0;
}

static void fence_Drop(int hotspot, int x, int y, Anim *anim, intptr_t data)
{
    if (SCENE_IsAdded(&trash)) {
        int i;

        count--;
        for (i = first + dragged; i < count; i++) {
            Note *note = &tune[i];
            *note = tune[i + 1];
        }
        if (current > 0) {
            if (current >= count)
                current = count - 1;
        } else
            current = 0;
        fence_ScrollToCursor();
        SCENE_RemoveAnim(&trash);
    }
    dragged = NO_DRAG;
    fence_RefreshNotes();
    fence_UpdateCursor();
}

static void fence_ScrollToCursor(void)
{
    while (current < first)
        first -= PAGE_SIZE;
    while (current >= first + PAGE_SIZE)
        first += PAGE_SIZE;
    first = MAX(first, 0);
    fence_UpdateSlider();
}

static void fence_UpdateSlider(void)
{
    SLIDER_SetRange(SLIDER_PAGE, 0, (count - PAGE_SIZE) / PAGE_SIZE + 1);
    SLIDER_SetValue(SLIDER_PAGE, first / PAGE_SIZE);
}

static void fence_UpdateCursor(void)
{
    if (mode == FREE || mode == RECORD) {
        int end = MIN(first + PAGE_SIZE, count);
        if (current >= first && current < end) {
            Anim *note = &notes[current - first];
            if (!SCENE_IsAdded(&cursor))
                SCENE_AddAnim(&cursor, note->x, note->y, CURSOR_Z);
            else
                SCENE_MoveAnim(&cursor, note->x, note->y);
            return;
        }
    }
    if (SCENE_IsAdded(&cursor))
        SCENE_RemoveAnim(&cursor);
}

static void fence_RefreshNotes(void)
{
    int i, j;

    for (i = 0; i < PAGE_SIZE; i++) {
        for (j = 0; j < LINE_COUNT; j++)
            if (SCENE_IsAdded(&lines[i][j]))
                SCENE_RemoveAnim(&lines[i][j]);
        if (SCENE_IsAdded(&notes[i]))
            SCENE_RemoveAnim(&notes[i]);
    }
    if (mode == PLAY)
        fence_DrawNotes();
    else
        fence_DrawNotes();
}

static void fence_DrawNotes(void)
{
    int i, end = MIN(first + PAGE_SIZE, count);

    for (i = first; i < end; i++) {
        int slot = i - first;
        int x = FIRST_NOTE_X + slot * NOTE_SPACING;
        Note *note = &tune[i];

        sprintf(notes[slot].name, "%s-%s", noteNames[note->duration], directions[note->pitch >= STEM_DOWN]);
        SCENE_AddAnim(&notes[slot], x, fence_NoteY(x, note->pitch), NOTE_Z);
        SCENE_SetAnimHotspot(&notes[slot], HOTSPOT_RECT, 0, NULL);
        if (showLetters) {
            strcpy(lines[slot][LETTER].name, pitchNames[note->pitch]);
            SCENE_AddAnim(&lines[slot][LETTER], x, fence_NoteY(x, note->pitch), LABEL_Z);
        }
        if (note->pitch >= HIGH_LINE) {
            SCENE_AddAnim(&lines[slot][0], x, fence_NoteY(x, HIGH_LINE), LINE_Z);
            if (note->pitch >= TOP_LINE)
                SCENE_AddAnim(&lines[slot][1], x, fence_NoteY(x, TOP_LINE), LINE_Z);
        }
        if (note->pitch <= LOW_LINE) {
            SCENE_AddAnim(&lines[slot][0], x, fence_NoteY(x, LOW_LINE), LINE_Z);
            if (note->pitch <= BOTTOM_LINE)
                SCENE_AddAnim(&lines[slot][1], x, fence_NoteY(x, BOTTOM_LINE), LINE_Z);
        }
    }
}

static int fence_NoteY(int x, int pitch)
{
    return (int)(fence_StaffY(x) - pitch * pitchStep - NOTE_CENTER);
}

static double fence_StaffY(double x)
{
    double t = (x - center) / radius;

    return curve * (t * t) + baseline;
}

static void fence_Drag(int hotspot, int x, int y, Anim *anim, intptr_t data)
{
    if (dragged >= 0) {
        Note *note = &tune[first + dragged];
        int left = FIRST_NOTE_X + dragged * NOTE_SPACING;
        int top = y - anim->height / 2;
        int i;
        for (i = 0; i < PITCHES; i++)
            if (top > fence_NoteY(left, i))
                break;
        note->pitch = MIN(i, PITCHES - 1);
        SCENE_RemoveAnim(anim);
        sprintf(anim->name, "%s-%s", noteNames[note->duration], note->pitch < STEM_DOWN ? "up" : "down");
        SCENE_AddAnim(anim, left, fence_NoteY(left, note->pitch), LINE_Z);
        if (top <= fence_NoteY(left, TRASH_PITCH)) {
            for (i = 0; i < LINE_COUNT; i++)
                if (SCENE_IsAdded(&lines[dragged][i]))
                    SCENE_RemoveAnim(&lines[dragged][i]);
            if (SCENE_IsAdded(&trash))
                SCENE_RemoveAnim(&trash);
            if (showLetters) {
                strcpy(lines[dragged][LETTER].name, pitchNames[note->pitch]);
                SCENE_AddAnim(&lines[dragged][LETTER], left, fence_NoteY(left, note->pitch), LABEL_Z);
            }
            if (note->pitch >= HIGH_LINE) {
                SCENE_AddAnim(&lines[dragged][0], left, fence_NoteY(left, HIGH_LINE), LINE_Z);
                if (note->pitch >= TOP_LINE)
                    SCENE_AddAnim(&lines[dragged][1], left, fence_NoteY(left, TOP_LINE), LINE_Z);
            }
            if (note->pitch <= LOW_LINE) {
                SCENE_AddAnim(&lines[dragged][0], left, fence_NoteY(left, LOW_LINE), LINE_Z);
                if (note->pitch <= BOTTOM_LINE)
                    SCENE_AddAnim(&lines[dragged][1], left, fence_NoteY(left, BOTTOM_LINE), LINE_Z);
            }
        } else {
            if (!SCENE_IsAdded(&trash))
                SCENE_AddAnim(&trash, x, y, MARKER_Z);
            SCENE_CenterAnim(anim, x, y);
            SCENE_CenterAnim(&trash, x, y);
        }
    }
}

static void fence_SliderChange(int id, int value)
{
    first = value * PAGE_SIZE;
    fence_RefreshNotes();
    fence_UpdateCursor();
}

static void fence_Begin(intptr_t data)
{
    int found;

    MUSIC_Stop();
    birdSound = SCENE_LoadSound("birds");
    birdCount = 0;
    lastTime = EVENT_GetTime();
    first = 0;
    current = 0;
    playTimer = NULL;
    markerTimer = NULL;
    showLetters = 0;
    dragged = NO_DRAG;
    if (GAME_isOriginal) {
        instruments = INI_FromString("[instrument]\n"
                                     "resource0=piano\nname0=Piano\n"
                                     "resource1=glockenspiel\nname1=Klokkespill\n"
                                     "resource2=guitar\nname2=Gitar\n"
                                     "resource3=musicbox\nname3=Spilled\xe5se\n"
                                     "resource4=tubular bells\nname4=R\xf8rklokker\n"
                                     "resource5=organ\nname5=Orgel\n"
                                     "resource6=acordian\nname6=Trekkspill\n"
                                     "resource7=boing\nname7=Sprett\n"
                                     "resource8=pizz\nname8=Pizzicato\n"
                                     "resource9=ludvig\nname9=Ludvig\n");
    } else {
        instruments = INI_Load(SCENE_GetPath("instrument.ini"));
    }
    fence_InitNotes();
    jitter = VERTICAL_JITTER;
    fence_LoadInstrument(0);
    fence_FreePlay();

    BITFONT_Load(&font, "Amerigo BT_10_");
    BITFONT_Load(&listFont, "Amerigo BT_14_");
    LISTBOX_SetFont(&listFont);

    BUTTON_Init();
    BUTTON_SetFont(&font);
    BUTTON_SetZ(0);
    BUTTON_Create(BTN_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BTN_EXIT, EXIT_X, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOT_FASTER, FASTER_X, LOAD_Y, "bpminc_0", "bpminc_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOT_SLOWER, SLOWER_X, BUTTON_Y, "bpmdec_0", "bpmdec_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(HOT_INSTRUMENT, INSTRUMENT_X, BUTTON_Y, "instruments_0", "instruments_1", NULL, NULL, NULL, NULL,
        BUTTON_TRANSPARENT);
    BUTTON_Create(BTN_LOAD, FILE_X, LOAD_Y, "load_0", "load_1", NULL, NULL, LANGUAGE_GetText("fence:LOAD"), NULL,
        BUTTON_TRANSPARENT);
    BUTTON_Create(BTN_SAVE, FILE_X, SAVE_Y, "save_0", "save_1", NULL, NULL, LANGUAGE_GetText("fence:SAVE"), NULL,
        BUTTON_TRANSPARENT);

    SLIDER_Init();
    SLIDER_Create(SLIDER_PAGE, SLIDER_X, SLIDER_Y, SLIDER_WIDTH, SLIDER_HEIGHT, "sock",
        SLIDER_HORIZONTAL | SLIDER_TRANSPARENT);
    fence_UpdateSlider();
    LABEL_CreateText(&freeLabel, (Rect *)&freeRect, LABEL_Z, &font, LANGUAGE_GetText("fence:FREE"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&playLabel, (Rect *)&playRect, LABEL_Z, &font, LANGUAGE_GetText("fence:PLAY"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateText(&recordLabel, (Rect *)&recordRect, LABEL_Z, &font, LANGUAGE_GetText("fence:RECORD"),
        ALIGN_CENTER | ALIGN_MIDDLE);
    LABEL_CreateInRect(&bpmLabel, (Rect *)&bpmRect, LINE_Z);
    fence_LoadTune(NULL);
    found = 0;
    PROFILE_GetSectionData(PROFILE_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, PART_Z);
}

static void fence_LoadInstrument(int index)
{
    char key[KEY_SIZE], *resource;
    int i;

    instrument = index;
    sprintf(key, "resource%d", index);
    resource = INI_GetString(instruments, instrumentSection, key, "piano");
    for (i = 0; i < PITCHES; i++) {
        if (samples[i])
            SOUND_Destroy(samples[i]);
        samples[i] = SCENE_LoadSound(PATH_Format("%s-%s", resource, sampleNames[i]));
    }
}

static void fence_LoadTune(char *path)
{
    int i, j;
    char message[MAX_PATH];

    switch (mode) {
    case FREE:
        fence_EndFreePlay();
        break;
    case PLAY:
        fence_Stop();
        break;
    case RECORD:
        fence_EndRecord();
        break;
    }
    fence_FlyAway();
    if (path) {
        if (!fence_ReadTune(path)) {
            sprintf(message, LANGUAGE_GetText("fence:IOERR"), path);
            MSGDLG_Show(LANGUAGE_GetText("fence:IOERR_TITLE"), message, MSGDLG_OK);
            return;
        }
    } else {
        count = 0;
        fence_SetTempo(DEFAULT_BPM);
        strcpy(title, LANGUAGE_GetText("fence:DEFTUNE"));
    }
    current = 0;
    first = 0;
    fence_UpdateSlider();
    for (i = 0; i < PAGE_SIZE; i++) {
        for (j = 0; j < LINE_COUNT; j++)
            if (SCENE_IsAdded(&lines[i][j]))
                SCENE_RemoveAnim(&lines[i][j]);
        if (SCENE_IsAdded(&notes[i]))
            SCENE_RemoveAnim(&notes[i]);
    }
    if (SCENE_IsAdded(&marker))
        SCENE_RemoveAnim(&marker);
    if (SCENE_IsAdded(&cursor))
        SCENE_RemoveAnim(&cursor);
}

static void fence_FlyAway(void)
{
    int i;

    birdCount = 0;
    for (i = 0; i < PAGE_SIZE; i++) {
        if (SCENE_IsAdded(&notes[i]))
            fence_AddDepartingBird(notes[i].x, notes[i].y, &tune[first + i]);
    }
    EVENT_SetCursor(CURSOR_wait);
    SCENE_PlaySound(birdSound, 1);
    mode = DEPARTING;
}

static void fence_AddDepartingBird(int x, int y, Note *note)
{
    Bird *bird = &birds[birdCount];
    int up = note->pitch < STEM_DOWN;
    int i;

    bird->count = MIN_STEPS + EVENT_Random(EXTRA_STEPS);
    for (i = 0; i <= bird->count; i++) {
        float t = i / (float)(bird->count - 1);
        bird->path[i].x = x - (int)((up ? departureWidth : -departureWidth) * pow(t, 2.0));
        bird->path[i].y = y - (int)(departureHeight * t + RANDOM_OFFSET * jitter);
    }
    bird->path[0].x = x;
    bird->path[0].y = y;
    bird->note = *note;
    bird->time = 0.0f;
    bird->speed = flightSpeed + RANDOM_OFFSET * speedRange;
    bird->delay = departureDelay + RANDOM_OFFSET * departureRange;
    bird->state = WAIT_TO_LEAVE;
    bird->anim.animated = 0;
    bird->anim.transparent = 1;
    bird->anim.hotspot = 0;
    bird->anim.hotspotBitmap = NULL;
    bird->anim.flags = 1;
    bird->anim.visible = 1;
    sprintf(bird->anim.name, "%s-%s", noteNames[note->duration], note->pitch < STEM_DOWN ? "up" : "down");
    SCENE_AddAnim(&bird->anim, bird->path[0].x, bird->path[0].y, BIRD_Z + birdCount);
    birdCount++;
}

static int fence_ReadTune(char *path)
{
    FILE *file = fopen(path, "rb");
    int tempo, n;

    if (!file)
        return 0;
    if (fgetc(file) != TUNE_SIGNATURE)
        return 0;
    if (fread(title, 1, sizeof(title), file) != sizeof(title))
        return 0;
    tempo = fgetc(file);
    if (tempo == EOF)
        return 0;
    n = fgetc(file);
    if (n == EOF)
        return 0;
    count = 0;
    bpm = DEFAULT_BPM;
    if (fread(tune, sizeof(*tune), n, file) != (size_t)n)
        return 0;
    count = n;
    fence_SetTempo(tempo);
    return 1;
}

static void fence_SetTempo(int tempo)
{
    if (tempo >= MAX_BPM)
        tempo = MAX_BPM;
    else if (tempo <= MIN_BPM)
        tempo = MIN_BPM;
    bpm = tempo;
    LABEL_Print(&bpmLabel, &font, PATH_Format("%d", bpm), ALIGN_CENTER | ALIGN_MIDDLE);
}

static void fence_InitNotes(void)
{
    int i, j;

    for (i = 0; i < PAGE_SIZE; i++) {
        for (j = 0; j < LINE_COUNT; j++) {
            Anim *line = &lines[i][j];
            if (j == 0 || j == 1)
                strcpy(line->name, "line");
            line->visible = 1;
            line->transparent = 1;
        }
        {
            Anim *note = &notes[i];

            note->hotspot = FIRST_NOTE + i;
            note->visible = 1;
            note->transparent = 1;
        }
    }
    memset(samples, 0, sizeof(samples));
}

static void fence_FreePlay(void)
{
    mode = FREE;
    fence_ShowMode(HOT_FREE);
    fence_Rewind();
}

static void fence_Rewind(void)
{
    first = 0;
    current = 0;
    fence_UpdateSlider();
    fence_RefreshNotes();
    fence_UpdateCursor();
}

static void fence_ShowMode(int id)
{
    if (SCENE_IsAdded(&modeButton))
        SCENE_RemoveAnim(&modeButton);
    switch (id) {
    case HOT_FREE:
        strcpy(modeButton.name, "free_1");
        SCENE_AddAnim(&modeButton, FREE_X, BUTTON_Y, LINE_Z);
        break;
    case HOT_PLAY:
        strcpy(modeButton.name, "play_1");
        SCENE_AddAnim(&modeButton, PLAY_X, PLAY_Y, LINE_Z);
        break;
    case HOT_RECORD:
        strcpy(modeButton.name, "edit_1");
        SCENE_AddAnim(&modeButton, RECORD_X, RECORD_Y, LINE_Z);
        break;
    }
}

static void fence_EndFreePlay(void)
{
    previousMode = FREE;
    fence_ShowMode(-1);
}

static void fence_Stop(void)
{
    fence_ShowMode(-1);
    if (SCENE_IsAdded(&player))
        SCENE_RemoveAnim(&player);
    if (playTimer) {
        EVENT_RemoveTimer(playTimer);
        playTimer = NULL;
    }
}

static void fence_EndRecord(void)
{
    previousMode = RECORD;
    fence_ShowMode(-1);
    if (SCENE_IsAdded(&microphone))
        SCENE_RemoveAnim(&microphone);
}

static void fence_End(void)
{
    DRAW_DestroyFont(&font);
    DRAW_DestroyFont(&listFont);
    LABEL_Destroy(&bpmLabel);
    LABEL_Destroy(&freeLabel);
    LABEL_Destroy(&playLabel);
    LABEL_Destroy(&recordLabel);
    fence_CleanupSound(1);
    INI_Free(instruments);
}

static void fence_CleanupSound(int all)
{
    int i;

    for (i = 0; i < MAX_SOUNDS; i++) {
        if (sounds[i].buffer) {
            if (SOUND_IsPlaying(&sounds[i])) {
                if (!all)
                    continue;
                SOUND_Stop(&sounds[i]);
            }
            fence_FreeSound(&sounds[i]);
        }
    }
    if (all) {
        for (i = 0; i < PITCHES; i++) {
            if (!SOUND_Destroy(samples[i]))
                DEBUG_Warning("fence_CleanupSound: SOUND_SoundRelease failed.");
            samples[i] = NULL;
        }
        if (SOUND_IsPlaying(birdSound))
            SOUND_Stop(birdSound);
        SOUND_Destroy(birdSound);
        birdSound = NULL;
    }
}

static void fence_FreeSound(Sound *sound)
{
    if (!SOUND_Release(sound))
        DEBUG_Warning("fence_FreeSound: SOUND_SoundRelease failed.");
}

static void fence_MouseDown(int hotspot, int x, int y)
{
    if (mode < FREE)
        return;
    switch (hotspot) {
    case KEY_A1:
    case KEY_B1:
    case KEY_C1:
    case KEY_D1:
    case KEY_E1:
    case KEY_F1:
    case KEY_G1:
    case KEY_A2:
    case KEY_B2:
    case KEY_C2:
    case KEY_D2:
    case KEY_E2:
    case KEY_F2:
    case KEY_G2:
    case KEY_A3:
    case KEY_B3:
    case KEY_C3:
    case KEY_D3:
        fence_Strike(hotspot - KEY_A1);
        break;
    case FIRST_NOTE:
    case FIRST_NOTE + 1:
    case FIRST_NOTE + 2:
    case FIRST_NOTE + 3:
    case FIRST_NOTE + 4:
    case FIRST_NOTE + 5:
    case FIRST_NOTE + 6:
    case FIRST_NOTE + 7:
    case FIRST_NOTE + 8:
    case FIRST_NOTE + 9:
    case FIRST_NOTE + 10:
    case FIRST_NOTE + 11:
    case FIRST_NOTE + 12:
    case FIRST_NOTE + 13:
    case FIRST_NOTE + 14:
    case LAST_NOTE:
        if (mode == RECORD) {
            int index = first + hotspot - FIRST_NOTE;
            fence_BeginDrag(hotspot - FIRST_NOTE);
            current = index;
            fence_UpdateCursor();
        }
        break;
    case HOT_TUNES:
        if (mode == FREE || mode == RECORD)
            fence_ChooseTune();
        break;
    case HOT_INSTRUMENT:
        if (mode == FREE || mode == RECORD)
            fence_ChooseInstrument();
        break;
    case HOT_LETTERS:
        if (mode == FREE || mode == RECORD) {
            showLetters = !showLetters;
            if (showLetters)
                SCENE_AddAnim(&letters, -1, -1, LINE_Z);
            else if (SCENE_IsAdded(&letters))
                SCENE_RemoveAnim(&letters);
            fence_RefreshNotes();
        }
        break;
    case HOT_NEW:
        if (mode == FREE || mode == RECORD)
            fence_LoadTune(NULL);
        break;
    case HOT_FASTER:
        fence_SetTempo(bpm + BPM_STEP);
        break;
    case HOT_SLOWER:
        fence_SetTempo(bpm - BPM_STEP);
        break;
    case HOT_FREE:
    case HOT_PLAY:
    case HOT_RECORD:
        switch (mode) {
        case FREE:
            fence_EndFreePlay();
            break;
        case PLAY:
            fence_Stop();
            break;
        case RECORD:
            fence_EndRecord();
            break;
        }
        switch (hotspot) {
        case HOT_FREE:
            fence_FreePlay();
            break;
        case HOT_PLAY:
            fence_Play();
            break;
        case HOT_RECORD:
            fence_Record();
            break;
        }
        break;
    case HOT_PART: {
        int found = 1;

        PROFILE_SetSectionData(PROFILE_PART, &found, sizeof(found));
        AWARDDLG_ShowHidden();
        SCENE_RemoveAnim(&carPart);
        break;
    }
    }
}

static void fence_ChooseInstrument(void)
{
    char key[KEY_SIZE], *names[MAX_INSTRUMENTS];
    int i, selected;

    for (i = 0; i < MAX_INSTRUMENTS; i++) {
        char *name;
        sprintf(key, "name%d", i);
        name = INI_GetString(instruments, instrumentSection, key, NULL);
        if (!name)
            break;
        names[i] = LANGUAGE_GetText(name);
    }
    selected = LISTDLG_Show(LANGUAGE_GetText("fence:INSTRUMENTS"), names, NULL, i, LISTDLG_TEXT, NULL);
    if (selected >= 0)
        fence_LoadInstrument(selected);
}

static void fence_ChooseTune(void)
{
    struct _finddata_t data;
    intptr_t handle;
    char path[PATH_SIZE], titles[MAX_TUNES][TUNE_NAME_SIZE], paths[MAX_TUNES][PATH_SIZE], *items[MAX_TUNES];
    int n = 0;

    handle = _findfirst(SCENE_GetPath("tunes/*.tun"), &data);
    if (handle != -1) {
        do {
            if (data.name[0] != '.') {
                FILE *file;
                sprintf(path, SCENE_GetPath("tunes/%s"), data.name);
                strcpy(paths[n], path);
                file = fopen(path, "rb");
                if (fgetc(file) == TUNE_SIGNATURE)
                    fread(titles[n], 1, sizeof(titles[n]), file);
                fclose(file);
                items[n] = titles[n];
                n++;
            }
        } while (!_findnext(handle, &data));
        _findclose(handle);
    }
    if (n > 0) {
        int selected = LISTDLG_Show(LANGUAGE_GetText("fence:TUNES"), items, NULL, n, LISTDLG_TEXT, NULL);

        if (selected >= 0)
            fence_LoadTune(paths[selected]);
    } else
        MSGDLG_Show(LANGUAGE_GetText("fence:NOTUNES_TITLE"), LANGUAGE_GetText("fence:NOTUNES"), MSGDLG_OK);
}

static void fence_Strike(int pitch)
{
    if (mode < FREE)
        return;
    switch (mode) {
    case FREE:
        fence_PlayNote(pitch);
        if (current < count && pitch == tune[current].pitch)
            fence_Advance();
        break;
    case PLAY:
        fence_PlayNote(pitch);
        break;
    case RECORD:
        if (count < MAX_NOTES) {
            int i, pos;

            if (count > 0)
                current++;
            else
                current = 0;
            fence_ScrollToCursor();
            pos = current;
            for (i = count; i > pos; i--) {
                Note *note = &tune[i];
                *note = tune[i - 1];
            }
            count++;
            tune[pos].pitch = pitch;
            tune[pos].duration = CROTCHET;
            fence_PlayNote(pitch);
            fence_RefreshNotes();
            fence_UpdateCursor();
        }
        break;
    }
}

static int fence_Advance(void)
{
    current++;
    if (current >= count) {
        if (SCENE_IsAdded(&marker))
            SCENE_RemoveAnim(&marker);
        return 0;
    }
    if (current >= first + PAGE_SIZE)
        return fence_NextPage();
    fence_UpdateCursor();
    return 1;
}

static int fence_NextPage(void)
{
    first += PAGE_SIZE;
    if (first >= count) {
        first = 0;
        current = 0;
    }
    if (SCENE_IsAdded(&marker)) {
        if (current - first == 0)
            SCENE_RemoveAnim(&marker);
        else {
            int x = FIRST_NOTE_X + (current - first - 1) * NOTE_SPACING;

            SCENE_MoveAnim(&marker, x, fence_NoteY(x, tune[current - 1].pitch));
        }
    }
    fence_UpdateSlider();
    fence_RefreshNotes();
    fence_UpdateCursor();
    return first != 0;
}

static void fence_PlayNote(int pitch)
{
    int x;

    if (samples[pitch]) {
        Sound *sound = fence_AllocSound();

        if (!SOUND_Duplicate(sound, samples[pitch])) {
            DEBUG_Warning("fence_PlayNote: SOUND_DuplicateSound failed.");
            return;
        }
        SCENE_PlaySound(sound, 0);
    }
    if (SCENE_IsAdded(&marker))
        SCENE_RemoveAnim(&marker);
    x = FIRST_NOTE_X + (current > first ? current - first : 0) * NOTE_SPACING;
    sprintf(marker.name, "marker-%s", directions[pitch >= STEM_DOWN]);
    SCENE_AddAnim(&marker, x, fence_NoteY(x, pitch), MARKER_Z);
    if (markerTimer)
        EVENT_RemoveTimer(markerTimer);
    markerTimer = EVENT_AddTimer(EVENT_GetTime() + MARKER_TIME, 0, TIMER_MARKER);
}

static Sound *fence_AllocSound(void)
{
    int i;

    for (i = 0; i < MAX_SOUNDS; i++)
        if (!sounds[i].buffer)
            return &sounds[i];
    DEBUG_Warning("fence_AllocSound: Unable to allocate sound slot.");
    return NULL;
}

static void fence_Play(void)
{
    if (mode == PLAY) {
        switch (previousMode) {
        case FREE:
            fence_FreePlay();
            return;
        case RECORD:
            fence_Record();
            return;
        }
    }
    mode = PLAY;
    fence_ShowMode(HOT_PLAY);
    if (!SCENE_IsAdded(&player))
        SCENE_AddAnim(&player, -1, -1, LINE_Z);
    fence_Rewind();
    current = 0;
    fence_PlayNext();
}

static int fence_PlayNext(void)
{
    int time;

    fence_PlayNote(tune[current].pitch);
    time = EVENT_GetTime() + MS_PER_MINUTE * lengths[tune[current].duration] / lengths[CROTCHET] / bpm;
    if (!fence_Advance()) {
        if (mode == PLAY) {
            fence_Stop();
            if (previousMode == FREE)
                fence_FreePlay();
            else
                fence_Record();
        }
        return 0;
    }
    if (playTimer)
        EVENT_RemoveTimer(playTimer);
    playTimer = EVENT_AddTimer(time, 0, TIMER_PLAY);
    return 1;
}

static void fence_Record(void)
{
    mode = RECORD;
    fence_ShowMode(HOT_RECORD);
    if (!SCENE_IsAdded(&microphone))
        SCENE_AddAnim(&microphone, -1, -1, LINE_Z);
    fence_ScrollToCursor();
    fence_RefreshNotes();
    fence_UpdateCursor();
}

static void fence_BeginDrag(int slot)
{
    dragged = slot;
    EVENT_BeginDrag(&notes[slot], 0);
}

static void fence_RightMouseDown(int hotspot, int x, int y)
{
    if (mode < FREE)
        return;
    if (hotspot >= FIRST_NOTE && hotspot <= LAST_NOTE && mode == RECORD) {
        Note *note;
        current = first + hotspot - FIRST_NOTE;
        note = &tune[current];
        if (EVENT_IsKeyDown(VK_SHIFT))
            note->duration += note->duration % 2 ? -1 : 1;
        else
            note->duration = (note->duration + 2) % DURATIONS;
        fence_RefreshNotes();
        fence_UpdateCursor();
    }
}

static void fence_ButtonClick(int id, int x, int y)
{
    char name[TUNE_NAME_SIZE], path[PATH_SIZE];

    if (mode == FREE || mode == RECORD) {
        switch (id) {
        case BTN_EXIT:
            GAME_GoBack();
            break;
        case BTN_HELP:
            HELP_Show();
            break;
        case BTN_LOAD:
            fence_ChooseTune();
            break;
        case BTN_SAVE:
            if (INPUTDLG_Show(DIALOG_X, DIALOG_Y, LANGUAGE_GetText("fence:SAVETITLE"), title, NAME_LIMIT, NAME_FLAGS,
                    name)
                    == INPUTDLG_OK
                && name[0]) {
                int i = 0;
                FILE *file;

                do {
                    strcpy(path, SCENE_GetPath(PATH_Format("tunes/tune%d.tun", i)));
                    file = fopen(path, "rb");
                    if (file) {
                        fclose(file);
                        i++;
                    }
                } while (file);
                fence_SaveTune(path, name);
            }
            break;
        }
    }
}

static int fence_SaveTune(char *path, char *name)
{
    char message[MAX_PATH];
    FILE *file = fopen(path, "wb");

    if (!file)
        return 0;
    fputc(TUNE_SIGNATURE, file);
    fwrite(name, 1, TUNE_NAME_SIZE, file);
    fputc(bpm, file);
    fputc(count, file);
    fwrite(tune, sizeof(*tune), count, file);
    fclose(file);
    sprintf(message, LANGUAGE_GetText("fence:SAVED"), path);
    MSGDLG_Show(LANGUAGE_GetText("fence:SAVETITLE"), message, MSGDLG_OK);
    return 1;
}

static void fence_KeyPress(int key)
{
    int offset;

    if (mode < FREE)
        return;
    if (EVENT_IsKeyDown(VK_LEFT))
        offset = 0;
    else if (EVENT_IsKeyDown(VK_RIGHT))
        offset = KEY_C2 - KEY_A1;
    else
        offset = KEY_C1 - KEY_A1;
    if (key >= '1' && key <= '9')
        fence_Strike(offset + key - '1');
}

static void fence_Timer(int time, intptr_t data)
{
    if (data == TIMER_PLAY) {
        playTimer = NULL;
        fence_PlayNext();
    } else {
        markerTimer = NULL;
        if (SCENE_IsAdded(&marker))
            SCENE_RemoveAnim(&marker);
    }
}

static void fence_Tick(void)
{
    unsigned int time = EVENT_GetTime();

    if (mode < FREE)
        fence_UpdateBirds((time - lastTime) * INVERSE(MS_PER_SECOND));
    lastTime = time;
    fence_CleanupSound(0);
}

static void fence_UpdateBirds(float delta)
{
    int active = 0, i;

    for (i = 0; i < birdCount; i++) {
        Bird *bird = &birds[i];
        switch (bird->state) {
        case APPROACH:
        case LAND:
        case WAIT_TO_LEAVE:
            if (fence_MoveBird(bird, delta))
                active++;
            break;
        default:
            if (SCENE_IsPlaying(&bird->anim) && fence_MoveBird(bird, delta))
                active++;
            break;
        }
    }
    if (!active) {
        switch (mode) {
        case DEPARTING:
            fence_FlyIn();
            break;
        case ARRIVING:
            for (i = 0; i < birdCount; i++)
                if (SCENE_IsAdded(&birds[i].anim))
                    SCENE_RemoveAnim(&birds[i].anim);
            birdCount = 0;
            EVENT_SetCursor(NULL);
            if (SOUND_IsPlaying(birdSound))
                SOUND_Stop(birdSound);
            fence_FreePlay();
            break;
        }
    }
}

static void fence_FlyIn(void)
{
    int i, x = FIRST_NOTE_X;

    birdCount = 0;
    for (i = 0; i < PAGE_SIZE; i++) {
        if (i >= count)
            break;
        fence_AddArrivingBird(x, fence_NoteY(x, tune[i].pitch), &tune[i]);
        x += NOTE_SPACING;
    }
    if (!SOUND_IsPlaying(birdSound))
        SCENE_PlaySound(birdSound, 1);
    mode = ARRIVING;
}

static void fence_AddArrivingBird(int x, int y, Note *note)
{
    Bird *bird = &birds[birdCount];
    int dx = arrivalWidth + (int)(RANDOM_OFFSET * (arrivalWidth / 2));
    int dy = arrivalHeight + (int)(RANDOM_OFFSET * (arrivalHeight / 2));
    int up = note->pitch < STEM_DOWN;
    int i;

    if (up) {
        x += landingUp.x + perchUp.x;
        y += landingUp.y + perchUp.y;
    } else {
        x += landingDown.x + perchDown.x;
        y += landingDown.y + perchDown.y;
    }
    bird->count = MIN_STEPS + EVENT_Random(EXTRA_STEPS);
    for (i = 0; i < bird->count; i++) {
        float t = 1.0f - i / (float)(bird->count - 1);
        bird->path[i].x = x - (int)((up ? -dx : dx) * t);
        bird->path[i].y = y - (int)(dy * pow(t, 2.0));
    }
    bird->path[bird->count].x = x;
    bird->path[bird->count - 1].x = x;
    bird->path[bird->count].y = y;
    bird->path[bird->count - 1].y = y;
    bird->note = *note;
    bird->time = 0.0f;
    bird->speed = flightSpeed + RANDOM_OFFSET * speedRange;
    bird->delay = arrivalDelay + RANDOM_OFFSET * arrivalRange;
    bird->state = WAIT_TO_LAND;
    bird->anim.animated = 1;
    bird->anim.transparent = 1;
    bird->anim.hotspot = 0;
    bird->anim.flags = 1;
    bird->anim.visible = 1;
    strcpy(bird->anim.name, up ? "fly-up" : "fly-down");
    SCENE_AddAnim(&bird->anim, bird->path[0].x, bird->path[0].y, BIRD_Z + birdCount);
    SCENE_StartAnim(&bird->anim);
    birdCount++;
}

static int fence_MoveBird(Bird *bird, float delta)
{
    int remaining = abs(bird->anim.x - bird->path[bird->count - 1].x);
    int moved = abs(bird->path[0].x - bird->anim.x);
    float position;
    int i;
    double t;

    if (!SCENE_IsAdded(&bird->anim))
        return 0;
    switch (bird->state) {
    case WAIT_TO_LAND:
        if ((bird->delay -= delta) <= 0.0f)
            bird->state = FLY_IN;
        break;
    case FLY_IN:
        if (bird->time < 1.0f)
            bird->time += delta * bird->speed;
        if (remaining < LAND_DISTANCE) {
            SCENE_RemoveAnim(&bird->anim);
            bird->anim.flags = 0;
            strcpy(bird->anim.name, bird->note.pitch < STEM_DOWN ? "land-init-up" : "land-init-down");
            SCENE_PlayAnim(&bird->anim);
            bird->state = APPROACH;
        }
        break;
    case APPROACH:
        if (bird->time < 1.0f)
            bird->time += delta * bird->speed;
        if (remaining == 0) {
            SCENE_RemoveAnim(&bird->anim);
            bird->anim.flags = 0;
            if (bird->note.pitch < STEM_DOWN) {
                strcpy(bird->anim.name, "land-up");
                bird->path[bird->count - 1].x -= landingUp.x;
                bird->path[bird->count].x = bird->path[bird->count - 1].x;
                bird->path[bird->count - 1].y -= landingUp.y;
                bird->path[bird->count].y = bird->path[bird->count - 1].y;
            } else {
                strcpy(bird->anim.name, "land-down");
                bird->path[bird->count - 1].x -= landingDown.x;
                bird->path[bird->count].x = bird->path[bird->count - 1].x;
                bird->path[bird->count - 1].y -= landingDown.y;
                bird->path[bird->count].y = bird->path[bird->count - 1].y;
            }
            SCENE_PlayAnim(&bird->anim);
            bird->state = LAND;
        }
        break;
    case LAND:
        if (remaining == 0 && !SCENE_IsPlaying(&bird->anim)) {
            SCENE_RemoveAnim(&bird->anim);
            bird->anim.flags = 0;
            if (bird->note.pitch < STEM_DOWN) {
                sprintf(bird->anim.name, "%s-up", perchNames[bird->note.duration]);
                bird->path[bird->count - 1].x -= perchUp.x;
                bird->path[bird->count].x = bird->path[bird->count - 1].x;
                bird->path[bird->count - 1].y -= perchUp.y;
                bird->path[bird->count].y = bird->path[bird->count - 1].y;
            } else {
                sprintf(bird->anim.name, "%s-down", perchNames[bird->note.duration]);
                bird->path[bird->count - 1].x -= perchDown.x;
                bird->path[bird->count].x = bird->path[bird->count - 1].x;
                bird->path[bird->count - 1].y -= perchDown.y;
                bird->path[bird->count].y = bird->path[bird->count - 1].y;
            }
            SCENE_PlayAnim(&bird->anim);
            bird->state = PERCHED;
        }
        break;
    case PERCHED:
        return 1;
    case WAIT_TO_LEAVE:
        if ((bird->delay -= delta) <= 0.0f) {
            SCENE_RemoveAnim(&bird->anim);
            bird->anim.animated = 1;
            bird->anim.flags = 1;
            if (bird->note.pitch < STEM_DOWN) {
                strcpy(bird->anim.name, "land-init-up");
                bird->path[0].x -= landingUp.x + perchUp.x;
                bird->path[0].y -= landingUp.y + perchUp.y;
            } else {
                strcpy(bird->anim.name, "land-init-down");
                bird->path[0].x -= landingDown.x + perchDown.x;
                bird->path[0].y -= landingDown.y + perchDown.y;
            }
            SCENE_PlayAnim(&bird->anim);
            bird->state = TAKE_OFF;
        }
        break;
    case TAKE_OFF:
        if (bird->time < 1.0f)
            bird->time += delta * bird->speed;
        if (moved > TAKEOFF_DISTANCE) {
            SCENE_RemoveAnim(&bird->anim);
            strcpy(bird->anim.name, bird->note.pitch < STEM_DOWN ? "fly-up" : "fly-down");
            SCENE_PlayAnim(&bird->anim);
            bird->state = FLY_OUT;
        }
        break;
    case FLY_OUT:
        if (bird->time < 1.0f)
            bird->time += delta * bird->speed;
        if (bird->time >= 1.0f) {
            SCENE_RemoveAnim(&bird->anim);
            return 0;
        }
        break;
    }
    position = (bird->count - 1) * bird->time;
    i = (int)position;
    t = fmod(position, 1.0);
    SCENE_MoveAnim(&bird->anim, bird->path[i].x + (int)((bird->path[i + 1].x - bird->path[i].x) * t),
        bird->path[i].y + (int)((bird->path[i + 1].y - bird->path[i].y) * t));
    return 1;
}
