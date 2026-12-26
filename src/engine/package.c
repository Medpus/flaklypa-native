#include "engine/package.h"

#include <stdlib.h>
#include <string.h>

#include "engine/path.h"
#include "engine/platform.h"
#include "engine/types.h"

#define ARCHIVE_SIGNATURE 0x41544144
#define INITIAL_CAPACITY 32

typedef struct {
    int signature;
    int version;
    int count;
} ArchiveHeader;

typedef struct {
    char name[MAX_PATH];
    int size;
} ArchiveFile;

typedef void (*FileCallback)(Package *package, char *name, int size);

static int package_CompareEntries(const void *a, const void *b);
static Package *package_Add(Package *package, char *directory, char *name, int unpacked);
static int package_Merge(Package *package, Package *added);
static Package *package_Load(char *directory, char *name, int unpacked);
static void package_ReadArchive(Package *package);
static void package_ScanDirectory(Package *package);
static void package_AddFile(Package *package, char *name, int size);
static void package_WalkDirectory(Package *package, char *directory, char *pattern, FileCallback callback);
static void package_FreeEntries(Package *package);
static File *package_OpenEntry(Package *package, char *name);

static void package_CopyName(char *dest, char *name)
{
    int i;

    strcpy(dest, name);
    for (i = 0; dest[i]; i++) {
        if (dest[i] == '/')
            dest[i] = '\\';
    }
}

static PackageEntry *package_FindEntry(Package *package, char *name)
{
    PackageEntry key = {0};
    char path[MAX_PATH];

    package_CopyName(path, name);
    key.name = path;
    return bsearch(&key, package->entries, package->count, sizeof(key), package_CompareEntries);
}

static int package_CompareEntries(const void *a, const void *b)
{
    return _strcmpi(((const PackageEntry *)a)->name, ((const PackageEntry *)b)->name);
}

Package *PACKAGE_Open(Package *package, char *directory, char *name, int unpacked)
{
    return package_Add(package, directory, name, unpacked);
}

static Package *package_Add(Package *package, char *directory, char *name, int unpacked)
{
    Package *added = package_Load(directory, name, unpacked);

    if (added && added->count) {
        if (!package)
            return added;
        package_Merge(package, added);
        PACKAGE_Close(added);
        return package;
    }
    PACKAGE_Close(added);
    return package;
}

static int package_Merge(Package *package, Package *added)
{
    PackageEntry **missing;
    PackageEntry *entries;
    int count = 0;
    int size;
    int i;

    if (package->directoryCount >= PACKAGE_MAX_DIRECTORIES)
        return 0;
    size = added->count * sizeof(*missing);
    missing = malloc(size);
    if (!missing)
        return 0;
    memset(missing, 0, size);
    for (i = 0; i < added->count; i++) {
        PackageEntry *entry = &added->entries[i];

        if (!package_FindEntry(package, entry->name))
            missing[count++] = entry;
    }
    if (count) {
        entries = realloc(package->entries, (package->count + count) * sizeof(*entries));
        if (entries) {
            package->entries = entries;
            for (i = 0; i < count; i++) {
                PackageEntry *source = missing[i];
                PackageEntry *entry = &package->entries[package->count + i];

                entry->directory = package->directoryCount;
                entry->name = _strdup(source->name);
                entry->offset = source->offset;
                entry->size = source->size;
            }
            package->directories[package->directoryCount] = _strdup(added->directories[0]);
            package->directoryCount++;
            package->capacity = package->count += count;
            qsort(package->entries, package->count, sizeof(*entries), package_CompareEntries);
        }
    }
    free(missing);
    return 1;
}

static Package *package_Load(char *directory, char *name, int unpacked)
{
    Package *package = malloc(sizeof(*package));

    if (!package)
        return NULL;
    memset(package, 0, sizeof(*package));
    strcpy(package->name, name);
    package->directories[0] = _strdup(directory);
    package->directoryCount++;
    package->unpacked = unpacked;
    switch (unpacked) {
    case TRUE:
        package_ScanDirectory(package);
        break;
    case FALSE:
        package_ReadArchive(package);
        break;
    }
    qsort(package->entries, package->count, sizeof(package->entries[0]), package_CompareEntries);
    return package;
}

static void package_ReadArchive(Package *package)
{
    ArchiveHeader header;
    ArchiveFile archived;
    char path[PATH_SIZE];
    FILE *stream;
    int failed = 0;
    int size;
    int i;

    PATH_Join(path, package->directories[0], package->name);
    strcat(path, ".bin");
    stream = fopen(path, "rb");
    if (!stream)
        goto error;
    fread(&header, sizeof(header), 1, stream);
    if (header.signature != ARCHIVE_SIGNATURE)
        goto error;
    package->count = header.count;
    package->capacity = header.count;
    size = package->count * sizeof(package->entries[0]);
    package->entries = malloc(size);
    if (!package->entries)
        goto error;
    memset(package->entries, 0, size);
    for (i = 0; i < package->count; i++) {
        PackageEntry *entry;

        fread(&archived, sizeof(archived), 1, stream);
        entry = &package->entries[i];
        entry->name = _strdup(archived.name);
        if (!entry->name)
            goto error;
        entry->directory = 0;
        entry->offset = ftell(stream);
        entry->size = archived.size;
        fseek(stream, archived.size, SEEK_CUR);
    }
    goto done;
error:
    failed = 1;
done:
    if (stream)
        fclose(stream);
    if (failed)
        package_FreeEntries(package);
}

static void package_ScanDirectory(Package *package)
{
    package_WalkDirectory(package, "", "*.*", package_AddFile);
}

static void package_AddFile(Package *package, char *name, int size)
{
    PackageEntry *entry;

    if (package->capacity <= package->count) {
        if (package->capacity <= 0)
            package->capacity = INITIAL_CAPACITY;
        else
            package->capacity *= 2;
        package->entries = realloc(package->entries, package->capacity * sizeof(*entry));
        memset(&package->entries[package->count], 0, (package->capacity - package->count) * sizeof(*entry));
    }
    entry = &package->entries[package->count];
    entry->directory = 0;
    entry->name = _strdup(name);
    entry->offset = 0;
    entry->size = size;
    package->count++;
}

static void package_WalkDirectory(Package *package, char *directory, char *pattern, FileCallback callback)
{
    char search[PATH_SIZE];
    char path[PATH_SIZE];
    struct _finddata_t data;
    intptr_t handle;

    PATH_Join(search, package->directories[0], package->name);
    PATH_Join(path, search, directory);
    PATH_Join(search, path, pattern);
    memset(&data, 0, sizeof(data));
    handle = _findfirst(search, &data);
    if (handle != -1) {
        do {
            if (strcmp(data.name, ".") && strcmp(data.name, "..")) {
                PATH_Join(path, directory, data.name);
                if (data.attrib & _A_SUBDIR)
                    package_WalkDirectory(package, path, pattern, callback);
                else
                    callback(package, path, data.size);
            }
        } while (!_findnext(handle, &data));
        _findclose(handle);
    }
}

static void package_FreeEntries(Package *package)
{
    int i;

    if (package && package->entries) {
        for (i = 0; i < package->count; i++) {
            PackageEntry *entry = &package->entries[i];

            if (entry->name)
                free(entry->name);
        }
        free(package->entries);
        package->entries = NULL;
        package->count = 0;
    }
}

void PACKAGE_Close(Package *package)
{
    int i;

    if (package) {
        package_FreeEntries(package);
        for (i = 0; i < package->directoryCount; i++) {
            if (package->directories[i])
                free(package->directories[i]);
        }
        free(package);
    }
}

File *PACKAGE_OpenFile(Package *package, char *name)
{
    return package_OpenEntry(package, name);
}

static File *package_OpenEntry(Package *package, char *name)
{
    char directory[PATH_SIZE];
    char path[PATH_SIZE];
    PackageEntry *entry = package_FindEntry(package, name);
    File *file;

    if (!entry)
        return NULL;
    file = malloc(sizeof(*file));
    if (!file)
        return NULL;
    PATH_Join(directory, package->directories[entry->directory], package->name);
    switch (package->unpacked) {
    case TRUE:
        PATH_Join(path, directory, name);
        break;
    case FALSE:
        sprintf(path, "%s.bin", directory);
        break;
    }
    file->stream = fopen(path, "rb");
    if (!file->stream) {
        free(file);
        return NULL;
    }
    file->offset = entry->offset;
    file->size = entry->size;
    fseek(file->stream, file->offset, SEEK_SET);
    return file;
}

void FILE_Close(File *file)
{
    if (file) {
        fclose(file->stream);
        free(file);
    }
}

char *FILE_ReadLine(char *buffer, int size, File *file)
{
    if (!file->stream)
        return NULL;
    return fgets(buffer, size, file->stream);
}

int FILE_Read(void *buffer, int size, int count, File *file)
{
    if (!file->stream)
        return 0;
    return fread(buffer, size, count, file->stream);
}

int FILE_Seek(File *file, int offset, int origin)
{
    if (!file)
        return -1;
    switch (origin) {
    default:
        return -1;
    case SEEK_END:
        if (fseek(file->stream, file->offset + file->size, SEEK_SET))
            return -1;
        return fseek(file->stream, offset, SEEK_CUR);
    case SEEK_CUR:
        return fseek(file->stream, offset, SEEK_CUR);
    case SEEK_SET:
        return fseek(file->stream, file->offset + offset, SEEK_SET);
    }
}

int FILE_Tell(File *file)
{
    int position;

    if (!file)
        return -1;
    position = ftell(file->stream);
    if (position == -1)
        return -1;
    return position - file->offset;
}

int FILE_AtEnd(File *file)
{
    if (FILE_Tell(file) > file->size || feof(file->stream))
        return -1;
    return 0;
}

int FILE_GetSize(File *file)
{
    return file->size;
}
