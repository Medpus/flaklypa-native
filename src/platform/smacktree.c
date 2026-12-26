#include "platform/smacktree.h"

#include <stdlib.h>
#include <string.h>

#define BRANCH 0x80000000u
#define RECENT 0x40000000u
#define MAX_DEPTH 512
#define MAX_NODES 0x40000

typedef struct {
    Tree low;
    Tree high;
    uint32_t escapes[3];
} ValueTrees;

static int tree_AddNode(Tree *tree)
{
    if (tree->count == tree->capacity) {
        int capacity = tree->capacity ? tree->capacity * 2 : 256;
        uint32_t *nodes = capacity <= MAX_NODES ? realloc(tree->nodes, capacity * sizeof(*nodes)) : NULL;

        if (!nodes)
            return -1;
        tree->nodes = nodes;
        tree->capacity = capacity;
    }
    tree->nodes[tree->count] = 0;
    return tree->count++;
}

static uint32_t tree_LoadLeaf(const ValueTrees *values, BitReader *bits)
{
    uint32_t value;
    uint32_t i;

    if (!values)
        return BITS_Read(bits, 8);
    value = TREE_Read(&values->low, bits);
    value |= TREE_Read(&values->high, bits) << 8;
    for (i = 0; i < 3; i++) {
        if (value == values->escapes[i])
            return RECENT | i;
    }
    return value;
}

static int tree_LoadNode(Tree *tree, BitReader *bits, const ValueTrees *values, int depth)
{
    int node = tree_AddNode(tree);

    if (node < 0 || depth > MAX_DEPTH || BITS_IsPastEnd(bits))
        return 0;
    if (!BITS_Read(bits, 1)) {
        tree->nodes[node] = tree_LoadLeaf(values, bits);
        return 1;
    }
    if (!tree_LoadNode(tree, bits, values, depth + 1))
        return 0;
    tree->nodes[node] = BRANCH | tree->count;
    return tree_LoadNode(tree, bits, values, depth + 1);
}

static int tree_LoadNodes(Tree *tree, BitReader *bits, const ValueTrees *values)
{
    if (!tree_LoadNode(tree, bits, values, 0))
        return 0;
    BITS_Read(bits, 1);
    return 1;
}

int TREE_Load(Tree *tree, BitReader *bits)
{
    memset(tree, 0, sizeof(*tree));
    return BITS_Read(bits, 1) ? tree_LoadNodes(tree, bits, NULL) : tree_AddNode(tree) >= 0;
}

int TREE_LoadLarge(LargeTree *tree, BitReader *bits)
{
    ValueTrees values;
    int loaded, i;

    memset(tree, 0, sizeof(*tree));
    if (!BITS_Read(bits, 1))
        return tree_AddNode(&tree->tree) >= 0;
    memset(&values, 0, sizeof(values));
    loaded = TREE_Load(&values.low, bits) && TREE_Load(&values.high, bits);
    if (loaded) {
        for (i = 0; i < 3; i++)
            values.escapes[i] = BITS_Read(bits, 16);
        loaded = tree_LoadNodes(&tree->tree, bits, &values);
    }
    TREE_Free(&values.low);
    TREE_Free(&values.high);
    return loaded;
}

void TREE_Free(Tree *tree)
{
    free(tree->nodes);
    memset(tree, 0, sizeof(*tree));
}

static uint32_t tree_FindLeaf(const Tree *tree, BitReader *bits)
{
    const uint32_t *node = tree->nodes;

    while (*node & BRANCH)
        node = BITS_Read(bits, 1) ? tree->nodes + (*node & ~BRANCH) : node + 1;
    return *node;
}

int TREE_Read(const Tree *tree, BitReader *bits)
{
    return tree_FindLeaf(tree, bits);
}

int TREE_ReadLarge(LargeTree *tree, BitReader *bits)
{
    uint32_t leaf = tree_FindLeaf(&tree->tree, bits);
    int value = leaf & RECENT ? tree->recent[leaf & ~RECENT] : (int)leaf;

    if (value != tree->recent[0]) {
        tree->recent[2] = tree->recent[1];
        tree->recent[1] = tree->recent[0];
        tree->recent[0] = value;
    }
    return value;
}

void TREE_ForgetRecent(LargeTree *tree)
{
    memset(tree->recent, 0, sizeof(tree->recent));
}
