#pragma once

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <malloc.h>
#include <sys/stat.h>
#endif

int PLATFORM_CompareNoCase(const char *a, const char *b);
int PLATFORM_CompareNoCaseCount(const char *a, const char *b, size_t count);
char *PLATFORM_CopyString(char *to, const char *from);
char *PLATFORM_Lowercase(char *text);
char *PLATFORM_Uppercase(char *text);
int PLATFORM_FormatList(char *text, size_t size, const char *format, va_list arguments);
int PLATFORM_Format(char *text, size_t size, const char *format, ...);
FILE *PLATFORM_OpenFile(const char *path, const char *mode);
int PLATFORM_DeleteFile(const char *path);
int PLATFORM_RenameFile(const char *from, const char *to);
int PLATFORM_CreateDirectory(const char *path);
char *PLATFORM_IntToString(int value, char *text, int radix);
int PLATFORM_Random(void);
void PLATFORM_SeedRandom(unsigned int seed);
int PLATFORM_IsLetter(int letter);
int PLATFORM_IsPunctuation(int letter);
int PLATFORM_ToLower(int letter);
int PLATFORM_ToUpper(int letter);

/* Equal elements end up in the same order as with Visual C++ 6.0. The game draws its pictures in that order. */
void PLATFORM_Sort(void *elements, size_t count, size_t size, int (*compare)(const void *, const void *));

/* A file handle is the stream itself. */
#define _fileno(stream) (stream)
#define _get_osfhandle(stream) ((intptr_t)(stream))
#define _strcmpi PLATFORM_CompareNoCase
#define _stricmp PLATFORM_CompareNoCase
#define _strnicmp PLATFORM_CompareNoCaseCount
#define _strlwr PLATFORM_Lowercase
#define _strupr PLATFORM_Uppercase
#define _vsnprintf PLATFORM_FormatList
#define _snprintf PLATFORM_Format
#define _strdup strdup
#define _mkdir PLATFORM_CreateDirectory
#ifndef _WIN32
#define _alloca __builtin_alloca
#define _isnan isnan
#define _itoa PLATFORM_IntToString
#endif
#define _unlink PLATFORM_DeleteFile
#define fopen PLATFORM_OpenFile
#define remove PLATFORM_DeleteFile
#define rename PLATFORM_RenameFile
#undef strcpy
#undef isalpha
#undef isalnum
#undef ispunct
#undef tolower
#undef toupper
#define strcpy PLATFORM_CopyString
#define isalpha PLATFORM_IsLetter
#define isalnum(letter) (PLATFORM_IsLetter(letter) || isdigit(letter))
#define ispunct PLATFORM_IsPunctuation
#define tolower PLATFORM_ToLower
#define toupper PLATFORM_ToUpper
#define rand PLATFORM_Random
#define srand PLATFORM_SeedRandom
#define qsort PLATFORM_Sort
#undef RAND_MAX
#define RAND_MAX 0x7fff

struct PLATFORM_Stat {
    uint32_t st_mode;
    uint32_t st_size;
    uint32_t st_atime;
    uint32_t st_mtime;
    uint32_t st_ctime;
};

#undef _stat
#define _stat PLATFORM_Stat
int PLATFORM_Stat(const char *path, struct PLATFORM_Stat *status);

#define _A_SUBDIR 0x10

struct PLATFORM_FoundFile {
    unsigned int attrib;
    uint32_t time_create;
    uint32_t time_access;
    uint32_t time_write;
    uint32_t size;
    char name[260];
};

#undef _finddata_t
#undef _findfirst
#undef _findnext
#define _finddata_t PLATFORM_FoundFile
#define _findfirst PLATFORM_FindFirst
#define _findnext PLATFORM_FindNext
#define _findclose PLATFORM_CloseFind
intptr_t PLATFORM_FindFirst(const char *pattern, struct PLATFORM_FoundFile *data);
int PLATFORM_FindNext(intptr_t handle, struct PLATFORM_FoundFile *data);
int PLATFORM_CloseFind(intptr_t handle);
