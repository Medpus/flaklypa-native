#include "rooms/yard.h"

#include "dialogs/awarddlg.h"
#include "dialogs/fact.h"
#include "dialogs/navigate.h"
#include "engine/animseq.h"
#include "engine/bag.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/handler.h"
#include "engine/mouse.h"
#include "engine/music.h"
#include "engine/profile.h"
#include "gui/subtitle.h"

#define SOLAN 0x01
#define LUDVIG 0x02
#define DATA_CAR_PART 0
#define ITEM_Z -10
#define WEIGHT_Z -5
#define BUSH_Z 15
#define ANAGLYPH_SCENE 1
#define GREETING_COUNT 3
#define SECOND_GREETING 4
#define AFTER_GREETING 9
#define NARRATOR_DELAY 2000
#define REMINDER_DELAY 8000

#define POWER_MASK 0x30
#define POWER_OFF 0x00
#define POWER_STOPPED 0x10
#define POWER_STARTED 0x20
#define POWER_RUNNING 0x30
#define WEIGHT_PULLED 0x02
#define TUB_FILLED 0x04

enum {
    HOTSPOT_MAILBOX = 1,
    HOTSPOT_TREE_HOLLOW,
    HOTSPOT_PUZZLE_PIECE,
    HOTSPOT_PLUG = 55,
    HOTSPOT_LEAVES,
    HOTSPOT_MAILBOX_POST,
    HOTSPOT_TUB,
    HOTSPOT_PUMP,
    HOTSPOT_BUTTON,
    HOTSPOT_STUMP = 99,
    HOTSPOT_BIRDHOUSE = 112,
    HOTSPOT_WEIGHT,
    HOTSPOT_WEIGHT_DOWN,
    HOTSPOT_SOLAN = 251,
    HOTSPOT_LUDVIG,
    HOTSPOT_GLASSES = 254,
    HOTSPOT_CAR_PART
};

typedef enum {
    TIMER_NARRATOR,
    TIMER_REMINDER
} YardTimer;

typedef enum {
    YARD_ENTER_NEW,
    YARD_ENTER_BACK
} YardEntry;

static int yard_HandleEvent(Event *event);
static void yard_Begin(intptr_t data);
static void yard_UpdateProps(void);
static int yard_GetPower(void);
static void yard_UpdateCursors(void);
static int yard_HasFlags(int flags);
static void yard_Greet(void);
static void yard_StartTimer(int id, int time);
static void yard_StopTimer(void);
static void yard_RightMouseDown(int hotspot, int x, int y);
static void yard_AnimFinished(Anim *anim);
static void yard_Timer(int position, intptr_t id);
static void yard_KeyPress(int key);
static void yard_MouseDown(int hotspot, int x, int y);
static void yard_ClickTub(void);
static void yard_ClickEmptyTub(void);
static void yard_ClickFullTub(void);
static void yard_ClickButton(void);
static void yard_ClickStump(void);
static void yard_ClickWeight(void);
static void yard_ClickPump(void);

static Anim clip001b1 = {"S01AN-SS-001b1", 1, 1, 1, 0, 0, 491, 156};
static Anim clip001a1 = {"S01AN-SS-001a1", 1, 1, 1, 0, 0, 472, 159};
static Anim clip001c1 = {"S01AN-SS-001c1", 1, 1, 1, 0, 0, 499, 172};
static Anim clip001a2 = {"S01AN-SS-001a2", 1, 1, 1, 0, 0, 415};
static Anim clip001c2 = {"S01AN-SS-001c2", 1, 1, 1, 0, 0, 481, 156};
static Anim clip001a3 = {"S01AN-SS-001a3", 1, 1, 1, 0, 0, 415, 129};
static Anim clip001a4 = {"S01AN-SS-001a4", 1, 1, 1, 0, 0, 488, 160};
static Anim clip001b2 = {"S01AN-SS-001b2", 1, 1, 1, 0, 0, 491, 160};
static Anim clip008a = {"S01AN-SS-008a", 1, 1, 1, 0, 0, 534, 258, 0, SOLAN};
static Anim clip008c = {"S01AN-SS-008c", 1, 1, 1, 0, 0, 499, 256, 0, SOLAN};
static Anim clip008b = {"S01AN-SS-008b", 1, 1, 1, 0, 0, 0, 266, 0, LUDVIG};
static Anim clip008d = {"S01AN-SS-008d", 1, 1, 1, 0, 0, 70, 258, 0, LUDVIG};
static Anim mailboxClips1 = {"S01AN-SS-009a2", 1, 1, 1, 0, 0, 94, 259, 0, LUDVIG};
static Anim mailboxClips2 = {"S01AN-SS-009b", 1, 1, 1, 0, 0, 94, 243, 0, LUDVIG, 4};
static Anim openMailbox = {"S01AN-SS-009b2", 1, 1, 1, 0, 0, 320, 0, 0, LUDVIG, 4};
static Anim mailboxClips4 = {"S01AN-SS-009c", 1, 1, 1, 0, 0, 317, 249, 0, SOLAN | LUDVIG};
static Anim mailboxClips5 = {"S01AN-SS-009e", 1, 1, 1, 0, 0, 317, 197, 0, SOLAN | LUDVIG};
static Anim closeMailbox = {"S01AN-SS-009f", 1, 1, 1, 0, 0, 317, 247, 0, SOLAN | LUDVIG};
static Anim mailboxClips7 = {"S01AN-SS-009e2", 1, 1, 1, 0, 0, 337, 196, 0, SOLAN | LUDVIG};
static Anim mailboxClips8 = {"S01AN-SS-009h", 1, 1, 1, 0, 0, 81, 147, 0, SOLAN | LUDVIG};
static Anim mailboxClips9 = {"S01AN-SS-009i", 1, 1, 1, 0, 0, 391, 239, 0, SOLAN};
static Anim mailboxClips10 = {"S01AN-SS-009j", 1, 1, 1, 0, 0, 510, 248, 0, SOLAN};
static Anim emptyTubClips1 = {"S01AN-SS-015a1", 1, 1, 1, 0, 0, 94, 258, 0, SOLAN | LUDVIG};
static Anim emptyTubClips2 = {"S01AN-SS-015a", 1, 1, 1, 0, 0, 67, 258, 0, LUDVIG};
static Anim emptyTubClips3 = {"S01AN-SS-015d", 1, 1, 1, 0, 0, 287, 251, 0, LUDVIG};
static Anim emptyTubClips4 = {"S01AN-SS-015e2", 1, 1, 1, 0, 0, 93, 257, 0, LUDVIG};
static Anim tubAgain = {"S01AN-SS-015d1", 1, 1, 1, 0, 0, 94, 258, 0, SOLAN | LUDVIG};
static Anim startClips1 = {"S01AN-SS-014a", 1, 1, 1, 0, 0, 21, 255, 0, LUDVIG};
static Anim startClips2 = {"S01AN-SS-014b", 1, 1, 1, 0, 0, 0, 184, 0, LUDVIG};
static Anim startClips3 = {"S01AN-SS-014c", 1, 1, 1, 0, 0, 24, 258, 0, LUDVIG};
static Anim startClips4 = {"S01AN-SS-014d1", 1, 1, 1, 0, 0, 94, 258, 0, LUDVIG};
static Anim startClips5 = {"S01AN-SS-014d2", 1, 1, 1, 0, 0, 534, 261, 0, SOLAN};
static Anim pressButton = {"S01AN-SS-014a2", 1, 1, 1, 0, 0, 6, 254, 0, SOLAN};
static Anim startClips7 = {"S01AN-SS-014b2", 1, 1, 1, 0, 0, 0, 255, 0, SOLAN};
static Anim startClips8 = {"S01AN-SS-014c2", 1, 1, 1, 0, 0, 0, 258, 0, SOLAN};
static Anim runClips1 = {"S01AN-SS-014d3", 1, 1, 1, 0, 0, 501, 258, 0, SOLAN};
static Anim runClips2 = {"S01AN-SS-014a3", 1, 1, 1, 0, 0, 21, 255, 0, LUDVIG};
static Anim releaseButton = {"S01AN-SS-014e1", 1, 1, 1, 0, 0, 34, 258, 0, LUDVIG};
static Anim runClips4 = {"S01AN-SS-014e2", 1, 1, 1, 0, 0, 33, 255, 0, LUDVIG};
static Anim runClips5 = {"S01AN-SS-014c3", 1, 1, 1, 0, 0, 24, 258, 0, LUDVIG};
static Anim fillClips1 = {"S01AN-SS-012d", 1, 1, 1, 0, 0, 94, 258, 0, LUDVIG};
static Anim fillClips2 = {"S01AN-SS-012a2", 1, 1, 1, 0, 0, 529, 258, 0, SOLAN};
static Anim weightClips1 = {"S01AN-SS-012a", 1, 1, 1, 0, 0, 6, 254, 0, SOLAN};
static Anim pullWeight = {"S01AN-SS-012b", 1, 1, 1, 0, 0, 0, 224, 0, SOLAN};
static Anim weightClips3 = {"S01AN-SS-012c", 1, 1, 1, 0, 0, 0, 258, 0, SOLAN};
static Anim tubFull = {"S01AN-SS-012d2", 1, 1, 1, 0, 0, 91, 266, 0, LUDVIG};
static Anim fullTubClips11 = {"S01AN-SS-015a3", 1, 1, 1, 0, 0, 67, 258, 0, LUDVIG};
static Anim fullTubClips12 = {"S01AN-SS-015b", 1, 1, 1, 0, 0, 272, 256, 0, LUDVIG};
static Anim fullTubClips22 = {"S01AN-SS-015c", 1, 1, 1, 0, 0, 274, 242, 0, LUDVIG};
static Anim fullTubClips23 = {"S01AN-SS-015e", 1, 1, 1, 0, 0, 93, 257, 0, LUDVIG};
static Anim stumpClips11 = {"S01AN-SS-010a", 1, 1, 1, 0, 0, 94, 258, 0, SOLAN | LUDVIG};
static Anim stumpClips12 = {"S01AN-SS-010b", 1, 1, 1, 0, 0, 104, 259, 0, SOLAN | LUDVIG};
static Anim stumpClips13 = {"S01AN-SS-010d2", 1, 1, 1, 0, 0, 104, 260, 0, SOLAN | LUDVIG};
static Anim stumpClips14 = {"S01AN-SS-010c", 1, 1, 1, 0, 0, 91, 257, 0, SOLAN | LUDVIG};
static Anim stumpClips23 = {"S01AN-SS-010e2", 1, 1, 1, 0, 0, 94, 258, 0, SOLAN | LUDVIG};
static Anim stumpClips24 = {"S01AN-SS-011a", 1, 1, 1, 0, 0, 80, 267, 0, SOLAN | LUDVIG};
static Anim stumpClips25 = {"S01AN-SS-011b2", 1, 1, 1, 0, 0, 448, 268, 0, SOLAN | LUDVIG};
static Anim stumpClips26 = {"S01AN-SS-011c2", 1, 1, 1, 0, 0, 80, 259, 0, SOLAN | LUDVIG};
static Anim stumpClips27 = {"S01AN-SS-010f", 1, 1, 1, 0, 0, 94, 258, 0, SOLAN | LUDVIG};
static Anim birdhouse = {"S01AN-SS-001a2b", 1, 1, 1, 0, 0, 647, 90};
static Anim waterpump = {"waterpump", 1, 1, 1, 0, 0, 5, 194};
static Anim narrator1 = {"S01AN-NAR-001", 1};
static Anim narrator2a = {"S01AN-NAR-002a", 1};
static Anim narrator2b = {"S01AN-NAR-002b", 1};
static Anim narrator2c = {"S01AN-NAR-002c", 1};
static Anim narrator2d = {"S01AN-NAR-002d", 1};
static Anim narrator3 = {"S01AN-NAR-003", 1};
static Anim glasses = {"3dglasses", 0, 1, 1, 0, HOTSPOT_GLASSES, 754, 323};
static Anim carPart = {"carpart", 0, 1, 1, 0, HOTSPOT_CAR_PART, 766, 398};
static Anim button0 = {"button_0", 0, 1, 1, 0, 0, 20, 315};
static Anim button1 = {"button_1", 0, 1, 1, 0, 0, 25, 326};
static Anim weight0 = {"weight_0", 0, 1, 1, 0, HOTSPOT_WEIGHT, 6, 236};
static Anim weight1 = {"weight_1", 0, 1, 1, 0, HOTSPOT_WEIGHT_DOWN, 6, 236};
static Anim mailbox = {"mailbox_1", 0, 1, 1, 0, 0, 420, 176};
static Anim bush = {"bush", 0, 1, 1, 0, 0, 515, 484};
static Anim wind = {"wind", 1};
static Anim electric = {"electric", 1};
static Anim silence1 = {"..\\..\\common\\animation\\blank1", 1};
static Anim silence2 = {"..\\..\\common\\animation\\blank2", 1};
static Anim silence3 = {"..\\..\\common\\animation\\blank3", 1};
static Anim ludvigStill1 = {"S01AN-LUD-B01", 1, 1, 1, 0, 0, 93, 263};
static Anim ludvigStill2 = {"S01AN-LUD-B02", 1, 1, 1, 0, 0, 93, 263};
static Anim ludvigStill3 = {"S01AN-LUD-B03", 1, 1, 1, 0, 0, 93, 263};
static Anim solanStill1 = {"S01AN-SOL-B01", 1, 1, 1, 0, 0, 534, 258};
static Anim solanStill2 = {"S01AN-SOL-B02", 1, 1, 1, 0, 0, 533, 258};
static Anim solanStill3 = {"S01AN-SOL-B03", 1, 1, 1, 0, 0, 528, 258};
static Anim solanStill4 = {"S01AN-SOL-B04", 1, 1, 1, 0, 0, 526, 258};
static Anim solanClicked1 = {"S01AN-SOL-002", 1, 1, 1, 0, 0, 510, 253};
static Anim solanClicked2 = {"S01AN-SOL-003", 1, 1, 1, 0, 0, 507, 220};
static Anim solanClicked3 = {"S01AN-SOL-009", 1, 1, 1, 0, 0, 338, 254};
static Anim solanClicked4 = {"S01AN-SOL-011", 1, 1, 1, 0, 0, 161, 258};
static Anim ludvigClicked1 = {"S01AN-LUD-021", 1, 1, 1, 0, 0, 0, -2};
static Anim ludvigClicked2 = {"S01AN-LUD-022", 1, 1, 1, 0, 0, 0, 0, 0, SOLAN | LUDVIG};
static Anim ludvigBored1 = {"S01AN-LUD-001", 1, 1, 1, 0, 0, 93, 268};
static Anim ludvigBored2 = {"S01AN-LUD-002", 1, 1, 1, 0, 0, 68, 254};
static Anim ludvigBored3 = {"S01AN-LUD-005", 1, 1, 1, 0, 0, 79, 258};
static Anim ludvigBored4 = {"S01AN-LUD-006", 1, 1, 1, 0, 0, 71, 256};
static Anim ludvigBored5 = {"S01AN-LUD-007", 1, 1, 1, 0, 0, 87, 260};
static Anim ludvigBored6 = {"S01AN-LUD-008", 1, 1, 1, 0, 0, 94, 254};
static Anim ludvigBored7 = {"S01AN-LUD-013", 1, 1, 1, 0, 0, 69, 262};
static Anim ludvigBored8 = {"S01AN-LUD-014", 1, 1, 1, 0, 0, 74, 262};
static Anim ludvigBored9 = {"S01AN-LUD-015", 1, 1, 1, 0, 0, 83, 263};
static Anim ludvigBored10 = {"S01AN-LUD-016", 1, 1, 1, 0, 0, 89, 268};
static Anim ludvigBored11 = {"S01AN-LUD-017", 1, 1, 1, 0, 0, 92, 262};
static Anim ludvigBored12 = {"S01AN-LUD-018", 1, 1, 1, 0, 0, 90, 259};
static Anim ludvigBored13 = {"S01AN-LUD-020", 1, 1, 1, 0, 0, 86, 263};
static Anim solanBored1 = {"S01AN-SOL-001", 1, 1, 1, 0, 0, 528, 248};
static Anim solanBored2 = {"S01AN-SOL-004", 1, 1, 1, 0, 0, 529, 250};
static Anim solanBored3 = {"S01AN-SOL-005", 1, 1, 1, 0, 0, 487, 257};
static Anim solanBored4 = {"S01AN-SOL-006", 1, 1, 1, 0, 0, 507, 248};
static Anim solanBored5 = {"S01AN-SOL-007", 1, 1, 1, 0, 0, 533, 258};
static Anim solanBored6 = {"S01AN-SOL-008", 1, 1, 1, 0, 0, 534, 258};
static Anim solanBored7 = {"S01AN-SOL-013", 1, 1, 1, 0, 0, 528, 254};
static Anim solanBored8 = {"S01AN-SOL-014", 1, 1, 1, 0, 0, 519, 258};
static Anim solanBored9 = {"S01AN-SOL-015", 1, 1, 1, 0, 0, 494, 251};
static Anim solanBored10 = {"S01AN-SOL-016", 1, 1, 1, 0, 0, 504, 254};
static Anim solanBored11 = {"S01AN-SOL-017", 1, 1, 1, 0, 0, 510, 252};
static Anim solanBored12 = {"S01AN-SOL-019", 1, 1, 1, 0, 0, 523, 250};
static Anim *greeting1[] = {&clip001b1, &clip001a2, &clip001a3, &clip001a4, NULL};
static Anim *greeting2[] = {&clip001a1, &clip001a2, &clip001a3, &clip001b2, &clip001c1, &silence3, &clip001c2,
    &clip001a3, &clip001a4, &narrator2a, &silence2, &clip008a, &clip008c, &silence1, &clip008b, &clip008d, &narrator2d,
    &ludvigBored2, NULL};
static Anim *mailboxClips[] = {&mailboxClips1, &mailboxClips2, &openMailbox, &mailboxClips4, &mailboxClips5,
    &closeMailbox, &mailboxClips7, &mailboxClips8, &mailboxClips9, &mailboxClips10, NULL};
static Anim *emptyTubClips[] = {&emptyTubClips1, &emptyTubClips2, &emptyTubClips3, &emptyTubClips4, NULL};
static Anim *startClips[] = {&startClips1, &startClips2, &startClips3, &startClips4, &startClips5, &pressButton,
    &startClips7, &startClips8, NULL};
static Anim *weightClips[] = {&weightClips1, &pullWeight, &weightClips3, NULL};
static Anim *fillClips[] = {&fillClips1, &fillClips2, &weightClips1, &pullWeight, &weightClips3, NULL};
static Anim *runClips[] = {&runClips1, &runClips2, &releaseButton, &runClips4, &runClips5, NULL};
static Anim *stumpClips1[] = {&stumpClips11, &stumpClips12, &stumpClips13, &stumpClips14, NULL};
static Anim *stumpClips2[] = {
    &stumpClips11, &stumpClips12, &stumpClips23, &stumpClips24, &stumpClips25, &stumpClips26, &stumpClips27, NULL};
static Anim *fullTubClips1[] = {&fullTubClips11, &fullTubClips12, &emptyTubClips4, NULL};
static Anim *fullTubClips2[] = {&fullTubClips11, &fullTubClips22, &fullTubClips23, NULL};
static Anim *ludvigStill[] = {&ludvigStill1, &ludvigStill2, &ludvigStill3, NULL};
static Anim *ludvigBored[] = {&ludvigBored1, &ludvigBored2, &ludvigBored3, &ludvigBored4, &ludvigBored5, &ludvigBored6,
    &ludvigBored7, &ludvigBored8, &ludvigBored9, &ludvigBored10, &ludvigBored11, &ludvigBored12, &ludvigBored13, NULL};
static Anim *solanStill[] = {&solanStill1, &solanStill2, &solanStill3, &solanStill4, NULL};
static Anim *solanBored[] = {&solanBored1, &solanBored2, &solanBored3, &solanBored4, &solanBored5, &solanBored6,
    &solanBored7, &solanBored8, &solanBored9, &solanBored10, &solanBored11, &solanBored12, NULL};
static Anim *ludvigClicked[] = {&ludvigClicked1, &ludvigClicked2, NULL};
static Anim *solanClicked[] = {&solanClicked1, &solanClicked2, &solanClicked3, &solanClicked4, NULL};
static HotspotCursor cursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_SOLAN, CURSOR_character},
    {HOTSPOT_LUDVIG, CURSOR_character},
    {HOTSPOT_MAILBOX_POST, CURSOR_character},
    {HOTSPOT_TUB, CURSOR_character},
    {HOTSPOT_BUTTON, CURSOR_character},
    {HOTSPOT_STUMP, CURSOR_character},
    {HOTSPOT_BIRDHOUSE, CURSOR_character},
    {HOTSPOT_PLUG, CURSOR_sound},
    {HOTSPOT_LEAVES, CURSOR_sound},
    {151, CURSOR_factopedia},
    {152, CURSOR_factopedia},
    {153, CURSOR_factopedia},
    {154, CURSOR_factopedia},
    {155, CURSOR_factopedia},
    {156, CURSOR_factopedia},
    {157, CURSOR_factopedia},
    {158, CURSOR_factopedia},
    {159, CURSOR_factopedia},
    {160, CURSOR_factopedia},
    {161, CURSOR_factopedia},
    {162, CURSOR_factopedia},
    {163, CURSOR_factopedia},
    {164, CURSOR_factopedia},
    {165, CURSOR_factopedia},
    {166, CURSOR_factopedia},
    {167, CURSOR_factopedia},
    {168, CURSOR_factopedia},
    {169, CURSOR_factopedia},
    {170, CURSOR_factopedia},
    {171, CURSOR_factopedia},
    {HOTSPOT_MAILBOX, CURSOR_subgame},
    {HOTSPOT_TREE_HOLLOW, CURSOR_subgame},
    {HOTSPOT_PUZZLE_PIECE, CURSOR_activity},
    {-1, CURSOR_default},
};
static HotspotCursor startedCursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_SOLAN, CURSOR_character},
    {HOTSPOT_LUDVIG, CURSOR_character},
    {HOTSPOT_MAILBOX_POST, CURSOR_character},
    {HOTSPOT_TUB, CURSOR_character},
    {HOTSPOT_BUTTON, CURSOR_character},
    {HOTSPOT_STUMP, CURSOR_character},
    {HOTSPOT_BIRDHOUSE, CURSOR_character},
    {HOTSPOT_WEIGHT, CURSOR_character},
    {HOTSPOT_PLUG, CURSOR_sound},
    {HOTSPOT_LEAVES, CURSOR_sound},
    {151, CURSOR_factopedia},
    {152, CURSOR_factopedia},
    {153, CURSOR_factopedia},
    {154, CURSOR_factopedia},
    {155, CURSOR_factopedia},
    {156, CURSOR_factopedia},
    {157, CURSOR_factopedia},
    {158, CURSOR_factopedia},
    {159, CURSOR_factopedia},
    {160, CURSOR_factopedia},
    {161, CURSOR_factopedia},
    {162, CURSOR_factopedia},
    {163, CURSOR_factopedia},
    {164, CURSOR_factopedia},
    {165, CURSOR_factopedia},
    {166, CURSOR_factopedia},
    {167, CURSOR_factopedia},
    {168, CURSOR_factopedia},
    {169, CURSOR_factopedia},
    {170, CURSOR_factopedia},
    {171, CURSOR_factopedia},
    {HOTSPOT_MAILBOX, CURSOR_subgame},
    {HOTSPOT_TREE_HOLLOW, CURSOR_subgame},
    {HOTSPOT_PUZZLE_PIECE, CURSOR_activity},
    {-1, CURSOR_default},
};
static HotspotCursor runningCursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_SOLAN, CURSOR_character},
    {HOTSPOT_LUDVIG, CURSOR_character},
    {HOTSPOT_MAILBOX_POST, CURSOR_character},
    {HOTSPOT_PUMP, CURSOR_character},
    {HOTSPOT_STUMP, CURSOR_character},
    {HOTSPOT_BIRDHOUSE, CURSOR_character},
    {HOTSPOT_WEIGHT, CURSOR_character},
    {HOTSPOT_PLUG, CURSOR_sound},
    {HOTSPOT_LEAVES, CURSOR_sound},
    {151, CURSOR_factopedia},
    {152, CURSOR_factopedia},
    {153, CURSOR_factopedia},
    {154, CURSOR_factopedia},
    {155, CURSOR_factopedia},
    {156, CURSOR_factopedia},
    {157, CURSOR_factopedia},
    {158, CURSOR_factopedia},
    {159, CURSOR_factopedia},
    {160, CURSOR_factopedia},
    {161, CURSOR_factopedia},
    {162, CURSOR_factopedia},
    {163, CURSOR_factopedia},
    {164, CURSOR_factopedia},
    {165, CURSOR_factopedia},
    {166, CURSOR_factopedia},
    {167, CURSOR_factopedia},
    {168, CURSOR_factopedia},
    {169, CURSOR_factopedia},
    {170, CURSOR_factopedia},
    {171, CURSOR_factopedia},
    {HOTSPOT_MAILBOX, CURSOR_subgame},
    {HOTSPOT_TREE_HOLLOW, CURSOR_subgame},
    {HOTSPOT_PUZZLE_PIECE, CURSOR_activity},
    {-1, CURSOR_default},
};
static HotspotCursor filledCursors[] = {
    {0, CURSOR_default},
    {HOTSPOT_SOLAN, CURSOR_character},
    {HOTSPOT_LUDVIG, CURSOR_character},
    {HOTSPOT_MAILBOX_POST, CURSOR_character},
    {HOTSPOT_TUB, CURSOR_character},
    {HOTSPOT_PUMP, CURSOR_character},
    {HOTSPOT_STUMP, CURSOR_character},
    {HOTSPOT_BIRDHOUSE, CURSOR_character},
    {HOTSPOT_WEIGHT, CURSOR_character},
    {HOTSPOT_PLUG, CURSOR_sound},
    {HOTSPOT_LEAVES, CURSOR_sound},
    {151, CURSOR_factopedia},
    {152, CURSOR_factopedia},
    {153, CURSOR_factopedia},
    {154, CURSOR_factopedia},
    {155, CURSOR_factopedia},
    {156, CURSOR_factopedia},
    {157, CURSOR_factopedia},
    {158, CURSOR_factopedia},
    {159, CURSOR_factopedia},
    {160, CURSOR_factopedia},
    {161, CURSOR_factopedia},
    {162, CURSOR_factopedia},
    {163, CURSOR_factopedia},
    {164, CURSOR_factopedia},
    {165, CURSOR_factopedia},
    {166, CURSOR_factopedia},
    {167, CURSOR_factopedia},
    {168, CURSOR_factopedia},
    {169, CURSOR_factopedia},
    {170, CURSOR_factopedia},
    {171, CURSOR_factopedia},
    {HOTSPOT_MAILBOX, CURSOR_subgame},
    {HOTSPOT_TREE_HOLLOW, CURSOR_subgame},
    {HOTSPOT_PUZZLE_PIECE, CURSOR_activity},
    {-1, CURSOR_default},
};

Scene YARD_scene = {
    SCENE_STORY, "yard", "menu", "yard:SCENENAME", cursors, {0, 0, SCENE_WIDTH, SCENE_HEIGHT}, yard_HandleEvent, 0};

static Timer *timer;
static int emptyTubTurn;
static int state;
static int greetingDrawn;
static int fullTubTurn;
static int greetingMask;
static int stumpTurn;

static int yard_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        yard_Begin(event->data);
        break;
    case EVENT_MOUSE_DOWN:
        yard_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_RIGHT_MOUSE_DOWN:
        yard_RightMouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_KEY_PRESS:
        yard_KeyPress(event->position);
        break;
    case EVENT_ANIM_FINISHED:
        yard_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        yard_Timer(event->position, event->data);
        break;
    }
    return 0;
}

static void yard_Begin(intptr_t data)
{
    int found;

    MUSIC_Play("track1", 0);
    MUSIC_StartAmbient();
    FACT_Load();
    SUBTITLE_Load();
    ANIMSEQ_Init();
    timer = NULL;
    ANIMSEQ_AddActor(SOLAN, HOTSPOT_SOLAN);
    ANIMSEQ_SetZ(SOLAN, 5);
    ANIMSEQ_SetSequences(SOLAN, solanStill, solanBored, solanClicked);
    ANIMSEQ_AddActor(LUDVIG, HOTSPOT_LUDVIG);
    ANIMSEQ_SetZ(LUDVIG, 10);
    ANIMSEQ_SetSequences(LUDVIG, ludvigStill, ludvigBored, ludvigClicked);
    SCENE_AddAnim(&bush, -1, -1, BUSH_Z);
    found = 0;
    PROFILE_GetSectionData(DATA_CAR_PART, &found, sizeof(found));
    if (!found)
        SCENE_AddAnim(&carPart, -1, -1, ITEM_Z);
    if (!AWARDDLG_IsSceneUnlocked(ANAGLYPH_SCENE))
        SCENE_AddAnim(&glasses, -1, -1, ITEM_Z);
    switch (data) {
    case YARD_ENTER_NEW:
        yard_Greet();
        break;
    case YARD_ENTER_BACK:
        ANIMSEQ_Reset();
        break;
    }
    yard_UpdateProps();
    yard_UpdateCursors();
}

static void yard_UpdateProps(void)
{
    if (SCENE_IsAdded(&mailbox))
        SCENE_RemoveAnim(&mailbox);
    if (SCENE_IsAdded(&weight0))
        SCENE_RemoveAnim(&weight0);
    if (SCENE_IsAdded(&weight1))
        SCENE_RemoveAnim(&weight1);
    if (SCENE_IsAdded(&button0))
        SCENE_RemoveAnim(&button0);
    if (SCENE_IsAdded(&button1))
        SCENE_RemoveAnim(&button1);
    if (state & WEIGHT_PULLED)
        SCENE_AddAnim(&weight1, -1, -1, WEIGHT_Z);
    else
        SCENE_AddAnim(&weight0, -1, -1, WEIGHT_Z);
    switch (yard_GetPower()) {
    case POWER_OFF:
    case POWER_STOPPED:
        SCENE_AddAnim(&button0, -1, -1, ITEM_Z);
        break;
    case POWER_STARTED:
        SCENE_AddAnim(&button1, -1, -1, ITEM_Z);
        break;
    }
}

static int yard_GetPower(void)
{
    return state & POWER_MASK;
}

static void yard_UpdateCursors(void)
{
    int weightPulled = yard_HasFlags(WEIGHT_PULLED);
    int tubFilled = yard_HasFlags(TUB_FILLED);
    HotspotCursor *list;

    switch (yard_GetPower()) {
    case POWER_STARTED:
        list = startedCursors;
        break;
    case POWER_RUNNING:
        if (!tubFilled && !weightPulled)
            list = runningCursors;
        else
            list = filledCursors;
        break;
    default:
        list = cursors;
        break;
    }
    MOUSE_SetCursors(list);
}

static int yard_HasFlags(int flags)
{
    return (state & flags) == flags;
}

static void yard_Greet(void)
{
    state = 0;
    yard_StartTimer(TIMER_NARRATOR, EVENT_GetTime() + NARRATOR_DELAY);
    switch (BAG_Draw(&greetingDrawn, &greetingMask, GREETING_COUNT)) {
    case 0:
        ANIMSEQ_Play(greeting1);
        break;
    case 1:
        ANIMSEQ_Play(greeting2);
        break;
    case 2:
        ANIMSEQ_Play(&greeting2[SECOND_GREETING]);
        break;
    }
}

static void yard_StartTimer(int id, int time)
{
    yard_StopTimer();
    timer = EVENT_AddTimer(time, 0, id);
}

static void yard_StopTimer(void)
{
    if (timer) {
        EVENT_RemoveTimer(timer);
        timer = NULL;
    }
}

static void yard_RightMouseDown(int hotspot, int x, int y)
{
    NAVIGATE_Show("desk", NULL, NULL);
}

static void yard_AnimFinished(Anim *anim)
{
    if (anim == &clip001a4 || anim == &clip001b2) {
        ANIMSEQ_Play(&greeting2[AFTER_GREETING]);
    } else if (anim == &narrator1 || anim == &narrator2b || anim == &narrator2c || anim == &narrator3) {
        SCENE_RemoveAnim(anim);
    } else if (anim == &narrator2a) {
        SCENE_PlayAnim(&narrator2b);
    } else if (anim == &clip008c) {
        SCENE_PlayAnim(&narrator2c);
    } else if (anim == &narrator2d) {
        Visit visit = {0};

        PROFILE_GetVisit(PROFILE_GetSection(), &visit);
        if (visit.count <= 1)
            yard_StartTimer(TIMER_REMINDER, EVENT_GetTime() + REMINDER_DELAY);
    } else if (anim == &openMailbox) {
        SCENE_AddAnim(&mailbox, -1, -1, ITEM_Z);
    } else if (anim == &closeMailbox) {
        if (SCENE_IsAdded(&mailbox))
            SCENE_RemoveAnim(&mailbox);
    } else if (anim == &pressButton) {
        if (SCENE_IsAdded(&button0))
            SCENE_RemoveAnim(&button0);
        SCENE_AddAnim(&button1, -1, -1, ITEM_Z);
    } else if (anim == &releaseButton) {
        if (SCENE_IsAdded(&button1))
            SCENE_RemoveAnim(&button1);
    } else if (anim == &pullWeight) {
        if (SCENE_IsAdded(&weight0))
            SCENE_RemoveAnim(&weight0);
        SCENE_AddAnim(&weight1, -1, -1, WEIGHT_Z);
    }
}

static void yard_Timer(int position, intptr_t id)
{
    switch (id) {
    case TIMER_NARRATOR:
        SCENE_PlayAnim(&narrator1);
        break;
    case TIMER_REMINDER:
        ANIMSEQ_PlayAnim(&narrator3);
        break;
    }
    timer = NULL;
}

static void yard_KeyPress(int key)
{
    yard_StopTimer();
    if (key == ' ') {
        if (SCENE_IsAdded(&narrator1))
            SCENE_RemoveAnim(&narrator1);
        if (SCENE_IsAdded(&narrator2b))
            SCENE_RemoveAnim(&narrator2b);
        if (SCENE_IsAdded(&narrator2c))
            SCENE_RemoveAnim(&narrator2c);
        if (SCENE_IsAdded(&mailbox))
            SCENE_RemoveAnim(&mailbox);
        yard_UpdateProps();
        yard_UpdateCursors();
    }
}

static void yard_MouseDown(int hotspot, int x, int y)
{
    yard_StopTimer();
    switch (hotspot) {
    case HOTSPOT_CAR_PART: {
        int found = 1;

        PROFILE_SetSectionData(DATA_CAR_PART, &found, sizeof(found));
        AWARDDLG_ShowHidden();
        SCENE_RemoveAnim(&carPart);
        break;
    }
    case HOTSPOT_GLASSES:
        AWARDDLG_ShowScene(ANAGLYPH_SCENE);
        SCENE_RemoveAnim(&glasses);
        break;
    case HOTSPOT_BIRDHOUSE:
        ANIMSEQ_PlayAnim(&birdhouse);
        break;
    case HOTSPOT_MAILBOX_POST:
        ANIMSEQ_Play(mailboxClips);
        break;
    case HOTSPOT_STUMP:
        yard_ClickStump();
        break;
    case HOTSPOT_WEIGHT:
        yard_ClickWeight();
        break;
    case HOTSPOT_PUMP:
        yard_ClickPump();
        break;
    case HOTSPOT_TUB:
        yard_ClickTub();
        break;
    case HOTSPOT_BUTTON:
        yard_ClickButton();
        break;
    case HOTSPOT_LEAVES:
        ANIMSEQ_PlayAnim(&wind);
        break;
    case HOTSPOT_PLUG:
        ANIMSEQ_PlayAnim(&electric);
        break;
    case HOTSPOT_MAILBOX:
        GAME_SetScene("lettersort", 0);
        break;
    case HOTSPOT_TREE_HOLLOW:
        GAME_SetScene("bugzzz", 0);
        break;
    case HOTSPOT_PUZZLE_PIECE:
        GAME_SetScene("jigsaw", 0);
        break;
    }
}

static void yard_ClickTub(void)
{
    if (yard_HasFlags(TUB_FILLED)) {
        yard_ClickFullTub();
    } else if (yard_GetPower() == POWER_RUNNING) {
        if (yard_HasFlags(WEIGHT_PULLED))
            ANIMSEQ_PlayAnim(&tubFull);
    } else {
        yard_ClickEmptyTub();
    }
}

static void yard_ClickEmptyTub(void)
{
    switch (emptyTubTurn) {
    case 0:
        ANIMSEQ_Play(emptyTubClips);
        break;
    case 1:
        ANIMSEQ_PlayAnim(&tubAgain);
        break;
    }
    emptyTubTurn++;
    emptyTubTurn %= 2;
}

static void yard_ClickFullTub(void)
{
    switch (fullTubTurn) {
    case 0:
        ANIMSEQ_Play(fullTubClips1);
        break;
    case 1:
        ANIMSEQ_Play(fullTubClips2);
        break;
    }
    fullTubTurn++;
    fullTubTurn %= 2;
}

static void yard_ClickButton(void)
{
    int power;

    switch (yard_GetPower()) {
    case POWER_OFF:
        ANIMSEQ_Play(startClips);
        power = POWER_STARTED;
        break;
    case POWER_STARTED:
        ANIMSEQ_Play(runClips);
        power = POWER_RUNNING;
        break;
    default:
        return;
    }
    state = (state & ~POWER_MASK) | power;
    yard_UpdateCursors();
}

static void yard_ClickStump(void)
{
    switch (stumpTurn) {
    case 0:
        ANIMSEQ_Play(stumpClips1);
        break;
    case 1:
        ANIMSEQ_Play(stumpClips2);
        break;
    }
    stumpTurn++;
    stumpTurn %= 2;
}

static void yard_ClickWeight(void)
{
    switch (yard_GetPower()) {
    case POWER_STARTED:
    case POWER_RUNNING:
        ANIMSEQ_Play(weightClips);
        state |= WEIGHT_PULLED;
        break;
    }
}

static void yard_ClickPump(void)
{
    if (yard_GetPower() == POWER_RUNNING) {
        if (yard_HasFlags(WEIGHT_PULLED)) {
            ANIMSEQ_PlayAnim(&waterpump);
            state |= TUB_FILLED;
        } else {
            ANIMSEQ_Play(fillClips);
            state |= WEIGHT_PULLED;
        }
    }
}
