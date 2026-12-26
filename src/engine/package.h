#pragma once

#include <stdio.h>

#define PACKAGE_NAME_SIZE 32
#define PACKAGE_MAX_DIRECTORIES 32

typedef struct File {
    FILE *stream;
    int offset;
    int size;
} File;

typedef struct {
    int directory;
    char *name;
    int offset;
    int size;
} PackageEntry;

typedef struct {
    int unpacked;
    char name[PACKAGE_NAME_SIZE];
    char *directories[PACKAGE_MAX_DIRECTORIES];
    int directoryCount;
    int count;
    int capacity;
    PackageEntry *entries;
} Package;

Package *PACKAGE_Open(Package *package, char *directory, char *name, int unpacked);
void PACKAGE_Close(Package *package);
File *PACKAGE_OpenFile(Package *package, char *name);
void FILE_Close(File *file);
char *FILE_ReadLine(char *buffer, int size, File *file);
int FILE_Read(void *buffer, int size, int count, File *file);
int FILE_Seek(File *file, int offset, int origin);
int FILE_Tell(File *file);
int FILE_AtEnd(File *file);
int FILE_GetSize(File *file);
