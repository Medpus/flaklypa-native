#pragma once

#define DRIVES_PATH_SIZE 1024
#define DRIVES_MAX 8

/* Finds the CDs of the game among the drives of the machine. Returns how many there are. */
int DRIVES_Find(char paths[DRIVES_MAX][DRIVES_PATH_SIZE]);
