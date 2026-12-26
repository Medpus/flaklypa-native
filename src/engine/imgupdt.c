#include "engine/imgupdt.h"

#include <stdlib.h>

#include "engine/debug.h"
#include "engine/scene.h"

#define BLOCKS 10
#define BLOCK_NODES 1000
#define MAX_BUFFERS 2

typedef struct Node {
    int valid;
    Rect rect;
    int tag;
    struct Node *next;
} Node;

static Rect screenRect = {0, 0, SCENE_WIDTH, SCENE_HEIGHT};
static int bufferCount = MAX_BUFFERS;
static Node *freeNodes;
static Node *current;
static Node *blocks[BLOCKS];
static int blockCount;
static Node *lists[MAX_BUFFERS];

static Node *imgupdt_AllocNode(void);
static Node *imgupdt_AllocBlock(void);
static Node *imgupdt_Copy(Node *list);
static Node *imgupdt_Free(Node *list);
static int imgupdt_IsValid(Rect *rect);

void IMGUPDT_SetBufferCount(int count)
{
    bufferCount = count;
}

void IMGUPDT_SetScreenRect(Rect *rect)
{
    screenRect = *rect;
}

static Node *imgupdt_AddNode(Node *list, Rect *rect, int tag)
{
    Node *node = imgupdt_AllocNode();

    if (!node)
        return NULL;
    node->valid = 1;
    node->rect = *rect;
    node->tag = tag;
    node->next = list;
    return node;
}

static Node *imgupdt_AllocNode(void)
{
    Node *node;

    if (!freeNodes)
        freeNodes = imgupdt_AllocBlock();
    node = freeNodes;
    if (node)
        freeNodes = node->next;
    return node;
}

static Node *imgupdt_AllocBlock(void)
{
    Node *block;
    int i;

    if (blockCount >= BLOCKS)
        return NULL;
    block = malloc(BLOCK_NODES * sizeof(Node));
    if (!block)
        return NULL;
    blocks[blockCount++] = block;
    for (i = 0; i < BLOCK_NODES - 1; i++)
        block[i].next = &block[i + 1];
    block[BLOCK_NODES - 1].next = NULL;
    return block;
}

static Node *imgupdt_Add(Node *list, Rect *rect)
{
    return imgupdt_AddNode(list, rect, 0);
}

static Node *imgupdt_Simplify(Node *list)
{
    Node *node, *other, *result;
    Rect merged;

    for (node = list; node; node = node->next) {
        if (!node->valid)
            continue;
        for (other = list; other; other = other->next) {
            if (other->valid && node != other && RECT_IsInside(&other->rect, &node->rect))
                other->valid = 0;
        }
    }
    for (node = list; node; node = node->next) {
        if (!node->valid)
            continue;
        for (other = list; other; other = other->next) {
            if (other->valid && node != other && RECT_Merge(&merged, &node->rect, &other->rect)) {
                node->valid = 0;
                other->valid = 0;
                list = imgupdt_Add(list, &merged);
                break;
            }
        }
    }
    result = imgupdt_Copy(list);
    imgupdt_Free(list);
    return result;
}

static Node *imgupdt_Copy(Node *list)
{
    Node *copy = NULL;

    for (; list; list = list->next) {
        if (list->valid)
            copy = imgupdt_Add(copy, &list->rect);
    }
    return copy;
}

static Node *imgupdt_Free(Node *list)
{
    Node *node;

    while (list) {
        node = list;
        list = node->next;
        node->next = freeNodes;
        freeNodes = node;
    }
    return NULL;
}

void IMGUPDT_Rewind(void)
{
    current = lists[0];
}

void IMGUPDT_Begin(void)
{
    lists[0] = imgupdt_Simplify(lists[0]);
    IMGUPDT_Rewind();
}

int IMGUPDT_GetNextRect(Rect *rect)
{
    while (current) {
        int visible = RECT_Intersect(rect, &current->rect, &screenRect);

        if (visible && !imgupdt_IsValid(rect))
            DEBUG_Warning("IMGUPDT_GetNextRect: Rect passed is invalid (%d, %d, %d, %d)", rect->left, rect->top,
                rect->right, rect->bottom);
        current = current->next;
        if (visible)
            return 1;
    }
    return 0;
}

static int imgupdt_IsValid(Rect *rect)
{
    return rect->left < rect->right && rect->top < rect->bottom;
}

void IMGUPDT_End(void)
{
    int i;

    imgupdt_Free(lists[0]);
    for (i = 0; i < bufferCount - 1; i++)
        lists[i] = lists[i + 1];
    lists[bufferCount - 1] = NULL;
}

void IMGUPDT_AddRect(Rect *rect)
{
    int i;

    if (!imgupdt_IsValid(rect))
        return;
    for (i = 0; i < bufferCount; i++)
        lists[i] = imgupdt_Add(lists[i], rect);
}
