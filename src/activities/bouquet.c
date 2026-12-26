#include "activities/bouquet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "activities/activity.h"
#include "dialogs/awarddlg.h"
#include "dialogs/help.h"
#include "dialogs/msgdlg.h"
#include "engine/bitfont.h"
#include "engine/draw.h"
#include "engine/event.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/music.h"
#include "engine/platform.h"
#include "engine/profile.h"
#include "engine/rect.h"
#include "engine/windraw.h"
#include "gui/button.h"
#include "gui/label.h"

#define BUTTON_HELP 1
#define BUTTON_EXIT 2
#define BUTTON_PRINT 3
#define BUTTON_PREVIOUS 30
#define BUTTON_NEXT 31
#define BUTTON_CLEAR 32
#define HOTSPOT_CARPART 4
#define HOTSPOT_FLOWER 100
#define HOTSPOT_ITEM 1000
#define SECTION_CARPART 0
#define FLOWERS 22
#define SLOTS 5
#define ITEMS 30
#define VASES 18
#define NO_SLOT (-1)
#define ITEM_Z 50
#define LEAF_Z 400
#define LOOSE_Z 450
#define VASE_Z 300
#define CARPART_Z (-10)
#define FIRST_GREEN 9
#define LAST_GREEN 10
#define BOAT_DELAY_MINIMUM 60000
#define BOAT_DELAY_MAXIMUM 180000
#define NAME_SIZE 128

typedef struct {
    int active;
    int flower;
    int slot;
    int offsetX;
    int offsetY;
    int order;
    Anim anim;
} Item;

typedef struct {
    int vase;
    int count;
    int flowers[ITEMS];
    int slots[ITEMS];
} Bouquet;

static int bouquet_HandleEvent(Event *event);
static void bouquet_Begin(intptr_t data);
static void bouquet_InitItems(void);
static void bouquet_SetVase(int index);
static void bouquet_GetPosition(Item *item, int *x, int *y);
static void bouquet_Load(void);
static void bouquet_Raise(Item *item);
static int bouquet_GetZ(Item *item);
static Item *bouquet_AddFlower(int flower, int slot, int x, int y);
static int bouquet_FindFree(void);
static void bouquet_SetSlot(int slot, int x, int y, Item *item);
static void bouquet_LoadPictures(void);
static void bouquet_End(void);
static void bouquet_Save(void);
static int bouquet_GetPlaced(Item **list);
static int bouquet_CompareZ(const void *a, const void *b);
static void bouquet_FreePictures(void);
static void bouquet_MouseDrag(int hotspot, int x, int y);
static int bouquet_MoveToSlot(int x, int y, Item *item);
static int bouquet_FindSlot(int x, int y);
static void bouquet_MouseUp(int hotspot, int x, int y);
static void bouquet_Remove(Item *item);
static void bouquet_RemoveOthers(Item *item);
static void bouquet_MouseDown(int hotspot, int x, int y);
static void bouquet_Hold(Item *item);
static int bouquet_PickFlower(int hotspot, int x, int y);
static void bouquet_ButtonClick(int hotspot, int x, int y);
static void bouquet_Clear(void);
static void bouquet_TurnVase(int step);
static Surface *bouquet_CreatePicture(void);
static void bouquet_AnimFinished(Anim *anim);
static void bouquet_Tick(int time, intptr_t data);

static const Rect slotRects[SLOTS] = {
    {442, 104, 513, 460}, {513, 104, 568, 460}, {568, 104, 621, 460}, {621, 104, 679, 460}, {679, 104, 756, 460}};

static const Point vaseOrigin = {499, 360};

static const Point vasePositions[VASES] = {{30, 12}, {28, 5}, {27, 8}, {27, 17}, {25, -13}, {27, -1}, {23, -17},
    {26, -11}, {26, -13}, {26, -13}, {30, -1}, {30, -1}, {30, -1}, {26, -3}, {29, -19}, {28, 8}, {23, 5}, {24, -4}};

static const Point flowerOrigin = {376, 137};

/* Where each flower is drawn in each place, relative to the vase. */
static const Point flowerPositions[FLOWERS][SLOTS] = {{{48, 67}, {87, 34}, {132, 22}, {150, 26}, {172, 50}},
    {{72, 154}, {87, 130}, {150, 74}, {189, 90}, {190, 138}}, {{95, 106}, {121, 90}, {153, 82}, {187, 90}, {189, 150}},
    {{35, 78}, {54, 26}, {106, 22}, {143, 2}, {205, 78}}, {{77, 162}, {51, 102}, {170, 6}, {183, 50}, {185, 154}},
    {{72, 146}, {74, 102}, {138, 70}, {156, 106}, {178, 154}}, {{61, 146}, {89, 94}, {142, 62}, {159, 70}, {194, 138}},
    {{89, 186}, {138, 138}, {170, 98}, {193, 122}, {193, 162}}, {{2, 46}, {74, 42}, {142, 2}, {199, 11}, {200, 50}},
    {{24, 204}, {73, 210}, {147, 208}, {184, 206}, {213, 211}},
    {{29, 218}, {89, 216}, {177, 217}, {193, 214}, {205, 219}},
    {{153, 102}, {36, 102}, {179, 70}, {188, 78}, {196, 110}}, {{108, 89}, {75, 38}, {128, 14}, {158, 26}, {196, 114}},
    {{1, 102}, {82, 2}, {129, 2}, {144, 30}, {147, 118}}, {{120, 43}, {94, 39}, {169, 38}, {163, 51}, {145, 58}},
    {{28, 115}, {90, 64}, {161, 45}, {192, 46}, {200, 53}}, {{94, 98}, {113, 58}, {167, 34}, {196, 90}, {201, 127}},
    {{120, 150}, {73, 150}, {147, 150}, {180, 142}, {180, 142}},
    {{103, 158}, {135, 119}, {162, 115}, {185, 143}, {203, 175}},
    {{80, 206}, {110, 154}, {174, 138}, {195, 158}, {196, 207}},
    {{111, 126}, {128, 118}, {189, 90}, {198, 134}, {201, 178}},
    {{91, 146}, {102, 118}, {179, 74}, {196, 82}, {196, 122}}};

static const Rect titleRect = {295, 3, 503, 36};

static char *flowerNames[FLOWERS] = {"red_rose", "red_rosebuds", "violet_tulip", "orange_rose", "orange_lupin",
    "orange_marigold", "yellow_rose", "yellow_daffodil", "yellow_sunflower", "green_fern", "green_evergreen",
    "green_ivy", "blue_rose", "blue_lupin", "blue_bluebells", "violet_violet", "violet_orchid", "violet_lupin",
    "white_rose", "white_daisy", "blue_tulip", "yellow_tulip"};

static Anim sailboatAnim = {"sailboat", 1, 1, 1, 0, 0, 122, 262, 0, 0, -10};
static Anim raceboatAnim = {"raceboat", 1, 1, 1, 0, 0, 177, 276, 0, 0, -10};
static Anim carpartAnim = {"carpart", 0, 1, 1, 0, HOTSPOT_CARPART, 442, 408};
static Anim vaseAnim = {" ", 0, 1, 1, 0, 2000};

Scene BOUQUET_scene = {SCENE_ACTIVITY, "bouquet", "desk", "bouquet:SCENENAME", NULL, {0, 0, SCENE_WIDTH, SCENE_HEIGHT},
    bouquet_HandleEvent, SCENE_SHOWS_LOADING};

static int boat;
static Anim title;
static int raised;
static Font font;
static Item items[ITEMS];
static Surface *pictures[FLOWERS][SLOTS];
static Item *held;
static ActivityArgs drawing;
static int vase;

static int bouquet_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_BEGIN_SCENE:
        bouquet_Begin(event->data);
        break;
    case EVENT_END_SCENE:
        bouquet_End();
        break;
    case EVENT_MOUSE_DOWN:
        bouquet_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_UP:
        bouquet_MouseUp(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_MOUSE_DRAG:
        bouquet_MouseDrag(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_BUTTON_CLICK:
        bouquet_ButtonClick(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        bouquet_AnimFinished((Anim *)event->data);
        break;
    case EVENT_TIMER:
        bouquet_Tick(event->position, event->data);
        break;
    }
    return 0;
}

static void bouquet_Begin(intptr_t data)
{
    int found;

    held = NULL;
    raised = 0;
    bouquet_SetVase(0);
    bouquet_InitItems();
    bouquet_LoadPictures();
    bouquet_Load();
    EVENT_AddTimer(EVENT_RandomRange(BOAT_DELAY_MINIMUM, BOAT_DELAY_MAXIMUM) + EVENT_GetTime(), BOAT_DELAY_MAXIMUM, 0);
    BITFONT_Load(&font, "Amerigo BT_14_");
    LABEL_CreateText(&title, (Rect *)&titleRect, 0, &font, GAME_GetTitle(), 0x101);
    BUTTON_Init();
    BUTTON_Create(BUTTON_HELP, 0, 0, "help_0", "help_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_EXIT, 728, 0, "exit_0", "exit_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_PRINT, 0, 528, "print_0", "print_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_PREVIOUS, 520, 539, "prev_0", "prev_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_NEXT, 640, 539, "next_0", "next_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    BUTTON_Create(BUTTON_CLEAR, 747, 520, "clear_0", "clear_1", NULL, NULL, NULL, NULL, BUTTON_TRANSPARENT);
    found = 0;
    PROFILE_GetSectionData(SECTION_CARPART, &found, sizeof(found));
    if (!found) {
        SCENE_AddAnim(&carpartAnim, -1, -1, CARPART_Z);
    }
    MUSIC_Play("activity2", 0);
}

static void bouquet_InitItems(void)
{
    int i;

    for (i = 0; i < ITEMS; i++) {
        Anim *anim = &items[i].anim;

        items[i].active = 0;
        memset(anim, 0, sizeof(*anim));
        anim->animated = 0;
        anim->visible = 1;
        anim->transparent = 1;
        anim->flags = 0;
        anim->hotspot = HOTSPOT_ITEM + i;
    }
}

static void bouquet_SetVase(int index)
{
    Point position;
    int i;

    vase = index;
    if (SCENE_IsAdded(&vaseAnim)) {
        SCENE_RemoveAnim(&vaseAnim);
    }
    sprintf(vaseAnim.name, "vases\\big_%d", index + 1);
    position.x = vasePositions[vase].x + vaseOrigin.x;
    position.y = vasePositions[vase].y + vaseOrigin.y;
    SCENE_AddAnim(&vaseAnim, position.x, position.y, VASE_Z);
    for (i = 0; i < ITEMS; i++) {
        if (items[i].active) {
            bouquet_GetPosition(&items[i], &position.x, &position.y);
            SCENE_MoveAnim(&items[i].anim, position.x, position.y);
        }
    }
}

static void bouquet_GetPosition(Item *item, int *x, int *y)
{
    *x = flowerPositions[item->flower][item->slot].x + vasePositions[vase].x + item->offsetX + flowerOrigin.x;
    *y = flowerPositions[item->flower][item->slot].y + vasePositions[vase].y + item->offsetY + flowerOrigin.y;
}

int BOUQUET_IsValid(const void *data, int size)
{
    Bouquet saved;
    int i;

    if (size != sizeof(saved))
        return 0;
    memcpy(&saved, data, sizeof(saved));
    if (saved.count < 0 || saved.count > ITEMS || saved.vase < 0 || saved.vase >= VASES)
        return 0;
    for (i = 0; i < saved.count; i++) {
        if (saved.flowers[i] < 0 || saved.flowers[i] >= FLOWERS || saved.slots[i] < 0 || saved.slots[i] >= SLOTS)
            return 0;
    }
    return 1;
}

static void bouquet_Load(void)
{
    Bouquet saved = {0};
    int i;

    PROFILE_GetSectionData(BOUQUET_DATA, &saved, sizeof(saved));
    if (!BOUQUET_IsValid(&saved, sizeof(saved)))
        return;
    for (i = 0; i < saved.count; i++) {
        Item *item = bouquet_AddFlower(saved.flowers[i], saved.slots[i], 0, 0);

        if (item) {
            bouquet_Raise(item);
        }
    }
    bouquet_SetVase(saved.vase);
}

static void bouquet_Raise(Item *item)
{
    int i;

    if (raised > ITEMS) {
        for (i = 0; i < ITEMS; i++) {
            if (items[i].active && &items[i] != item) {
                items[i].order -= ITEMS;
                SCENE_SetAnimZ(&items[i].anim, bouquet_GetZ(&items[i]));
            }
        }
        raised -= ITEMS;
    }
    item->order = raised;
    raised++;
    SCENE_SetAnimZ(&item->anim, bouquet_GetZ(item));
}

static int bouquet_GetZ(Item *item)
{
    int z = item->order + ITEM_Z;

    if ((item->flower == FIRST_GREEN || item->flower == LAST_GREEN)
        && (item->slot == 1 || item->slot == 2 || item->slot == 3)) {
        z = item->order + LEAF_Z;
    }
    return z;
}

static Item *bouquet_AddFlower(int flower, int slot, int x, int y)
{
    int i = bouquet_FindFree();
    Item *item;

    if (i < 0) {
        return NULL;
    }
    item = &items[i];
    item->offsetX = 0;
    item->offsetY = 0;
    item->flower = flower;
    item->active = 1;
    bouquet_SetSlot(slot, x, y, item);
    return item;
}

static int bouquet_FindFree(void)
{
    int i;

    for (i = 0; i < ITEMS; i++) {
        if (!items[i].active) {
            return i;
        }
    }
    return -1;
}

static void bouquet_SetSlot(int slot, int x, int y, Item *item)
{
    int z = LOOSE_Z;

    item->slot = slot;
    if (SCENE_IsAdded(&item->anim)) {
        SCENE_RemoveAnim(&item->anim);
    }
    if (slot >= 0) {
        bouquet_GetPosition(item, &x, &y);
        z = bouquet_GetZ(item);
        strcpy(item->anim.name, "");
        item->anim.surface = pictures[item->flower][item->slot];
    } else {
        sprintf(item->anim.name, "small\\%s", flowerNames[item->flower]);
    }
    SCENE_AddAnim(&item->anim, x, y, z);
}

static void bouquet_LoadPictures(void)
{
    char name[NAME_SIZE];
    int i;
    int j;

    for (i = 0; i < FLOWERS; i++) {
        for (j = 0; j < SLOTS; j++) {
            sprintf(name, "flowers\\%s_%d", flowerNames[i], j + 1);
            pictures[i][j] = SCENE_LoadSurface(name);
        }
    }
}

static void bouquet_End(void)
{
    bouquet_FreePictures();
    bouquet_Save();
    LABEL_Destroy(&title);
    DRAW_DestroyFont(&font);
}

static void bouquet_Save(void)
{
    Bouquet saved = {0};
    Item *list[ITEMS];
    int count = bouquet_GetPlaced(list);
    int i;

    for (i = 0; i < count; i++) {
        saved.flowers[i] = list[i]->flower;
        saved.slots[i] = list[i]->slot;
    }
    saved.count = count;
    saved.vase = vase;
    PROFILE_SetSectionData(BOUQUET_DATA, &saved, sizeof(saved));
}

/* The flowers that stand in the vase, the ones in front last. */
static int bouquet_GetPlaced(Item **list)
{
    int count = 0;
    int i;

    for (i = 0; i < ITEMS; i++) {
        if (items[i].active && items[i].slot >= 0) {
            list[count++] = &items[i];
        }
    }
    qsort(list, count, sizeof(*list), bouquet_CompareZ);
    return count;
}

static int bouquet_CompareZ(const void *a, const void *b)
{
    return (*(Item *const *)a)->anim.z - (*(Item *const *)b)->anim.z;
}

static void bouquet_FreePictures(void)
{
    int i;
    int j;

    for (i = 0; i < FLOWERS; i++) {
        for (j = 0; j < SLOTS; j++) {
            if (pictures[i][j]) {
                WINDRAW_DestroySurface(pictures[i][j]);
                pictures[i][j] = NULL;
            }
        }
    }
}

static void bouquet_MouseDrag(int hotspot, int x, int y)
{
    if (held && bouquet_MoveToSlot(x, y, held) < 0) {
        SCENE_CenterAnim(&held->anim, x, y);
    }
}

static int bouquet_MoveToSlot(int x, int y, Item *item)
{
    int slot = bouquet_FindSlot(x, y);

    if (item->slot != slot) {
        bouquet_SetSlot(slot, x, y, item);
    }
    return slot;
}

static int bouquet_FindSlot(int x, int y)
{
    int i;

    for (i = 0; i < SLOTS; i++) {
        if (RECT_Contains(x, y, (Rect *)&slotRects[i])) {
            return i;
        }
    }
    return NO_SLOT;
}

static void bouquet_MouseUp(int hotspot, int x, int y)
{
    if (held) {
        if (bouquet_FindSlot(x, y) >= 0) {
            bouquet_RemoveOthers(held);
            held = NULL;
        } else {
            bouquet_Remove(held);
            held = NULL;
        }
    }
}

static void bouquet_Remove(Item *item)
{
    if (SCENE_IsAdded(&item->anim)) {
        SCENE_RemoveAnim(&item->anim);
    }
    item->active = 0;
}

static void bouquet_RemoveOthers(Item *item)
{
    int i;

    for (i = 0; i < ITEMS; i++) {
        if (&items[i] != item && items[i].active && items[i].flower == item->flower && items[i].slot == item->slot) {
            bouquet_Remove(&items[i]);
        }
    }
}

static void bouquet_MouseDown(int hotspot, int x, int y)
{
    if (hotspot == HOTSPOT_CARPART) {
        int found = 1;

        PROFILE_SetSectionData(SECTION_CARPART, &found, sizeof(found));
        AWARDDLG_ShowHidden();
        SCENE_RemoveAnim(&carpartAnim);
    } else if (hotspot >= HOTSPOT_FLOWER && hotspot < HOTSPOT_FLOWER + FLOWERS) {
        if (!bouquet_PickFlower(hotspot, x, y)) {
            MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), LANGUAGE_GetText("bouquet:FLOWERSMAX"), MSGDLG_OK);
        }
    } else if (hotspot >= HOTSPOT_ITEM && hotspot < HOTSPOT_ITEM + ITEMS) {
        bouquet_Hold(&items[hotspot - HOTSPOT_ITEM]);
    }
}

static void bouquet_Hold(Item *item)
{
    bouquet_Raise(item);
    held = item;
}

static int bouquet_PickFlower(int hotspot, int x, int y)
{
    Item *item = bouquet_AddFlower(hotspot - HOTSPOT_FLOWER, NO_SLOT, x, y);

    if (!item) {
        return 0;
    }
    SCENE_CenterAnim(&item->anim, x, y);
    bouquet_Hold(item);
    return 1;
}

static void bouquet_ButtonClick(int hotspot, int x, int y)
{
    switch (hotspot) {
    case BUTTON_HELP:
        HELP_Show();
        break;
    case BUTTON_EXIT:
        GAME_GoBack();
        break;
    case BUTTON_PREVIOUS:
        bouquet_TurnVase(-1);
        break;
    case BUTTON_NEXT:
        bouquet_TurnVase(1);
        break;
    case BUTTON_PRINT:
        drawing.scene = "bouquet";
        drawing.data = 0;
        drawing.picture = bouquet_CreatePicture();
        GAME_SetScene("activity", (intptr_t)&drawing);
        break;
    case BUTTON_CLEAR:
        bouquet_Clear();
        break;
    }
}

static void bouquet_Clear(void)
{
    int i;

    for (i = 0; i < ITEMS; i++) {
        if (items[i].active) {
            bouquet_Remove(&items[i]);
        }
    }
}

static void bouquet_TurnVase(int step)
{
    bouquet_SetVase((vase + VASES + step) % VASES);
}

static Surface *bouquet_CreatePicture(void)
{
    Item *list[ITEMS];
    Rect bounds;
    int count = bouquet_GetPlaced(list);
    Point size;
    Surface *picture;
    int i;

    SCENE_GetAnimRect(&vaseAnim, &bounds);
    for (i = 0; i < count; i++) {
        Rect rect;

        SCENE_GetAnimRect(&list[i]->anim, &rect);
        RECT_Union(&bounds, &bounds, &rect);
    }
    RECT_GetSize(&bounds, &size.x, &size.y);
    picture = DRAW_CreateSurface(size.x, size.y);
    if (!picture) {
        return NULL;
    }
    WINDRAW_FillRect(picture, NULL, WINDRAW_GetCompatibleColor(picture, 0xffffff));
    for (i = 0; i < count; i++) {
        WINDRAW_Blt(picture, list[i]->anim.x - bounds.left, list[i]->anim.y - bounds.top, list[i]->anim.surface, NULL,
            4);
    }
    WINDRAW_Blt(picture, vaseAnim.x - bounds.left, vaseAnim.y - bounds.top, vaseAnim.surface, NULL, 4);
    return picture;
}

static void bouquet_AnimFinished(Anim *anim)
{
    if (anim == &sailboatAnim || anim == &raceboatAnim) {
        SCENE_RemoveAnim(anim);
    }
}

static void bouquet_Tick(int time, intptr_t data)
{
    switch (boat) {
    case 0:
        SCENE_PlayAnim(&sailboatAnim);
        break;
    case 1:
        SCENE_PlayAnim(&raceboatAnim);
        break;
    }
    boat = (boat + 1) % 2;
}
