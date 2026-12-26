#pragma once

#include "platform/bits.h"

/* A Huffman tree in the order it is stored: the first branch of a node follows right after it. */
typedef struct {
    uint32_t *nodes;
    int count;
    int capacity;
} Tree;

/* A tree of 16-bit values, where three of the leaves stand for the values that were read last. */
typedef struct {
    Tree tree;
    int recent[3];
} LargeTree;

int TREE_Load(Tree *tree, BitReader *bits);
int TREE_LoadLarge(LargeTree *tree, BitReader *bits);
void TREE_Free(Tree *tree);
int TREE_Read(const Tree *tree, BitReader *bits);
int TREE_ReadLarge(LargeTree *tree, BitReader *bits);
void TREE_ForgetRecent(LargeTree *tree);
