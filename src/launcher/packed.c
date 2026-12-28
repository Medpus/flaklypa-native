#include "launcher/packed.h"

#include <archive.h>
#include <archive_entry.h>
#include <locale.h>

#include "launcher/disc.h"
#include "launcher/picker.h"

#define BLOCK_SIZE 65536
#define MAX_ENTRIES 16384
#define MAX_IMAGE_SIZE (1024 * 1024 * 1024)
#define MAX_PATH_SIZE 4096

#ifdef SDL_PLATFORM_ANDROID

/* The archive reads from the document file descriptor, which must stay open while the archive is open. */
static int packed_Open(struct archive *archive, const char *path, SDL_IOStream **document)
{
    Sint64 file;

    archive_read_support_format_zip_seekable(archive);
    archive_read_support_format_7zip(archive);
    archive_read_support_format_rar(archive);
    archive_read_support_format_rar5(archive);
    *document = PICKER_Open(path);
    if (!*document)
        return 0;
    file = SDL_GetNumberProperty(SDL_GetIOProperties(*document), SDL_PROP_IOSTREAM_FILE_DESCRIPTOR_NUMBER, -1);
    return file >= 0 && archive_read_open_fd(archive, (int)file, BLOCK_SIZE) == ARCHIVE_OK;
}

#else

static int packed_Open(struct archive *archive, const char *path, SDL_IOStream **document)
{
    (void)document;
    archive_read_support_format_zip_seekable(archive);
    archive_read_support_format_7zip(archive);
    archive_read_support_format_rar(archive);
    archive_read_support_format_rar5(archive);
#ifdef _WIN32
    {
        wchar_t *wide = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", path, SDL_strlen(path) + 1);
        int result = wide ? archive_read_open_filename_w(archive, wide, BLOCK_SIZE) : ARCHIVE_FATAL;

        SDL_free(wide);
        return result == ARCHIVE_OK;
    }
#else
    return archive_read_open_filename(archive, path, BLOCK_SIZE) == ARCHIVE_OK;
#endif
}

#endif

static size_t SDLCALL packed_Read(void *data, void *buffer, size_t size, SDL_IOStatus *status)
{
    la_ssize_t count = archive_read_data(data, buffer, size);

    if (count < 0) {
        *status = SDL_IO_STATUS_ERROR;
        return 0;
    }
    if (!count)
        *status = SDL_IO_STATUS_EOF;
    return (size_t)count;
}

static const char *packed_Name(const char *path)
{
    const char *name = path + SDL_strlen(path);

    while (name > path && name[-1] != '/' && name[-1] != '\\')
        name--;
    return name;
}

static int packed_EndsWith(const char *path, size_t length, const char *suffix)
{
    size_t size = SDL_strlen(suffix);

    return length >= size && (length == size || path[length - size - 1] == '/')
        && !SDL_strcasecmp(path + length - size, suffix);
}

static const GameFile *packed_FindFile(const char *path)
{
    size_t length = SDL_strlen(path);
    const char *name = packed_Name(path);
    int i;

    for (i = 0; i < GAMEFILES_count; i++) {
        const GameFile *file = &GAMEFILES_list[i];
        char onDisc[GAMEFILES_PATH_SIZE];

        if (SDL_strcasecmp(name, packed_Name(file->path)))
            continue;
        GAMEFILES_GetPathOnDisc(file, onDisc);
        if (packed_EndsWith(path, length, file->path) || packed_EndsWith(path, length, onDisc))
            return file;
    }
    return NULL;
}

static int packed_GetEntry(struct archive_entry *header, PackedEntry *entry, char path[MAX_PATH_SIZE])
{
    const char *name = archive_entry_pathname_utf8(header);
    char *p;

    if (!name)
        name = archive_entry_pathname(header);
    if (!name || archive_entry_filetype(header) != AE_IFREG || archive_entry_hardlink(header)
        || SDL_strlcpy(path, name, MAX_PATH_SIZE) >= MAX_PATH_SIZE)
        return 0;
    for (p = path; *p; p++) {
        if (*p == '\\')
            *p = '/';
    }
    if (*path == '/' || SDL_strchr(path, ':') || !SDL_strncmp(path, "../", 3) || SDL_strstr(path, "/../"))
        return 0;
    entry->size = archive_entry_size(header);
    entry->name = packed_Name(path);
    entry->file = packed_FindFile(path);
    return entry->file
        || (entry->size <= MAX_IMAGE_SIZE && DISC_IsDataName(entry->name)
            && !DISC_IsInstallerLayout(entry->name, entry->size));
}

void PACKED_Visit(const char *path, SDL_AtomicInt *isCancelled, PackedVisitor visit, void *data, char *problem,
    size_t size)
{
    const char *name = packed_Name(path);
    struct archive *archive;
    struct archive_entry *header;
    SDL_IOStreamInterface functions;
    SDL_IOStream *document = NULL;
    PackedEntry entry;
    int result = ARCHIVE_FATAL;
    int found = 0;
    int count = 0;

#ifndef _WIN32
    /* libarchive converts member names to the current locale. Only change the importer thread. */
    locale_t utf8 = newlocale(LC_CTYPE_MASK, "C.UTF-8", NULL);
    locale_t previous;

    if (!utf8)
        utf8 = newlocale(LC_CTYPE_MASK, "UTF-8", NULL);
    previous = utf8 ? uselocale(utf8) : NULL;
#endif
    archive = archive_read_new();
    SDL_INIT_INTERFACE(&functions);
    functions.read = packed_Read;
    entry.stream = SDL_OpenIO(&functions, archive);
    if (archive && entry.stream && packed_Open(archive, path, &document)) {
        while (!SDL_GetAtomicInt(isCancelled)) {
            char member[MAX_PATH_SIZE];

            result = archive_read_next_header(archive, &header);
            if ((result != ARCHIVE_OK && result != ARCHIVE_WARN) || !header || ++count > MAX_ENTRIES)
                break;
            if (!packed_GetEntry(header, &entry, member))
                continue;
            if (archive_entry_is_encrypted(header))
                break;
            found = 1;
            if (!visit(data, &entry))
                break;
        }
    }
    if (!*problem && !SDL_GetAtomicInt(isCancelled)) {
        if (archive && archive_read_has_encrypted_entries(archive) > 0)
            SDL_snprintf(problem, size, "%s er passordbeskyttet. Pakk ut filene og velg mappa.", name);
        else if (count > MAX_ENTRIES)
            SDL_snprintf(problem, size, "For mange filer i %s. Velg bare CD-filene.", name);
        else if (result != ARCHIVE_EOF)
            SDL_snprintf(problem, size, "Kunne ikke pakke ut %s. Sjekk at filen er komplett.", name);
        else if (!found)
            SDL_snprintf(problem, size, "Fant ingen spillfiler i %s. Velg norsk utgave fra 2000 eller 2002.", name);
    }
    if (entry.stream)
        SDL_CloseIO(entry.stream);
    if (archive)
        archive_read_free(archive);
    if (document)
        SDL_CloseIO(document);
#ifndef _WIN32
    if (previous)
        uselocale(previous);
    if (utf8)
        freelocale(utf8);
#endif
}
