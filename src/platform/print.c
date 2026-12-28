/* The one printer there is: the page is saved as a PDF file and opened in the program the user has for such files. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "platform/crt.h"
#include "platform/files.h"
#include "platform/gdi.h"
#include "platform/jpeg.h"
#ifdef SDL_PLATFORM_ANDROID
#include "platform/android.h"
#endif

#define PRINTS_FOLDER FILES_USER_DRIVE "\\Prints"
#define MAX_PRINTS 10000
#define PATH_SIZE 4096
#define DPI 300
#define A4_WIDTH 210
#define A4_HEIGHT 297
#define TENTHS 10
#define POINTS_PER_INCH 72
#define COLOR_BYTES 3
#define JPEG_QUALITY 92
#define PDF_OBJECTS 5
#define PRINTER_NAME "PDF"
#define PRINTER_DRIVER "winspool"

/* A4 in pixels, standing. */
#define PAGE_WIDTH ((A4_WIDTH * DPI * TENTHS + 127) / 254)
#define PAGE_HEIGHT ((A4_HEIGHT * DPI * TENTHS + 127) / 254)

typedef struct {
    Raster raster;
    uint8_t *pixels;
    int isStarted;
} Page;

typedef struct {
    DEVNAMES header;
    char driver[sizeof(PRINTER_DRIVER)];
    char device[sizeof(PRINTER_NAME)];
    char output[sizeof(PRINTS_FOLDER)];
} PrinterNames;

/* The game never frees these, so they are not allocated. */
static DEVMODE deviceMode;
static PrinterNames printerNames;

BOOL PageSetupDlg(PAGESETUPDLG *dialog)
{
    /* There is no dialog to show. */
    if (!(dialog->Flags & PSD_RETURNDEFAULT))
        return FALSE;
    memset(&deviceMode, 0, sizeof(deviceMode));
    memcpy(deviceMode.dmDeviceName, PRINTER_NAME, sizeof(PRINTER_NAME));
    deviceMode.dmSize = sizeof(deviceMode);
    deviceMode.dmFields = DM_ORIENTATION | DM_PAPERSIZE | DM_PAPERLENGTH | DM_PAPERWIDTH | DM_COPIES | DM_COLOR;
    deviceMode.dmOrientation = DMORIENT_PORTRAIT;
    deviceMode.dmPaperSize = DMPAPER_A4;
    deviceMode.dmPaperLength = A4_HEIGHT * TENTHS;
    deviceMode.dmPaperWidth = A4_WIDTH * TENTHS;
    deviceMode.dmCopies = 1;
    deviceMode.dmColor = DMCOLOR_COLOR;
    memset(&printerNames, 0, sizeof(printerNames));
    printerNames.header.wDriverOffset = offsetof(PrinterNames, driver);
    printerNames.header.wDeviceOffset = offsetof(PrinterNames, device);
    printerNames.header.wOutputOffset = offsetof(PrinterNames, output);
    memcpy(printerNames.driver, PRINTER_DRIVER, sizeof(PRINTER_DRIVER));
    memcpy(printerNames.device, PRINTER_NAME, sizeof(PRINTER_NAME));
    memcpy(printerNames.output, PRINTS_FOLDER, sizeof(PRINTS_FOLDER));
    dialog->hDevMode = &deviceMode;
    dialog->hDevNames = &printerNames;
    dialog->ptPaperSize.x = A4_WIDTH * 100;
    dialog->ptPaperSize.y = A4_HEIGHT * 100;
    return TRUE;
}

LPVOID GlobalLock(HGLOBAL memory)
{
    return memory;
}

BOOL GlobalUnlock(HGLOBAL memory)
{
    return TRUE;
}

static void print_Dispose(void *owner)
{
    Page *page = owner;

    free(page->pixels);
    free(page);
}

HDC CreateDC(LPCSTR driver, LPCSTR device, LPCSTR output, const DEVMODE *mode)
{
    int isLandscape = mode && mode->dmOrientation == DMORIENT_LANDSCAPE;
    int width = isLandscape ? PAGE_HEIGHT : PAGE_WIDTH;
    int height = isLandscape ? PAGE_WIDTH : PAGE_HEIGHT;
    int pitch = width * COLOR_BYTES;
    Page *page = calloc(1, sizeof(*page));
    HDC context;

    if (!page)
        return NULL;
    page->pixels = malloc((size_t)pitch * height);
    page->raster.pixels = page->pixels;
    page->raster.pitch = pitch;
    page->raster.width = width;
    page->raster.height = height;
    page->raster.depth = COLOR_BYTES * 8;
    context = page->pixels ? GDI_CreateContext(&page->raster) : NULL;
    if (!context) {
        print_Dispose(page);
        return NULL;
    }
    memset(page->pixels, 0xff, (size_t)pitch * height);
    context->device.horizontalSize = isLandscape ? A4_HEIGHT : A4_WIDTH;
    context->device.verticalSize = isLandscape ? A4_WIDTH : A4_HEIGHT;
    context->device.width = width;
    context->device.height = height;
    context->device.dpi = DPI;
    context->device.isPage = 1;
    context->owner = page;
    context->dispose = print_Dispose;
    return context;
}

static Page *print_GetPage(HDC context)
{
    return context && context->dispose == print_Dispose ? context->owner : NULL;
}

int StartDoc(HDC context, const DOCINFO *document)
{
    Page *page = print_GetPage(context);

    if (!page)
        return SP_ERROR;
    page->isStarted = 1;
    return 1;
}

int StartPage(HDC context)
{
    Page *page = print_GetPage(context);

    return page && page->isStarted ? 1 : SP_ERROR;
}

int EndPage(HDC context)
{
    Page *page = print_GetPage(context);

    return page && page->isStarted ? 1 : SP_ERROR;
}

/* One page with one picture that fills it. */
static int print_WritePdf(FILE *file, const Page *page)
{
    const Raster *raster = &page->raster;
    double width = (double)raster->width * POINTS_PER_INCH / DPI;
    double height = (double)raster->height * POINTS_PER_INCH / DPI;
    char content[128];
    int64_t offsets[PDF_OBJECTS];
    int64_t lengthAt, start, end, table;
    int i;

    /* SDL writes numbers with a point in every language. */
    SDL_snprintf(content, sizeof(content), "q %.2f 0 0 %.2f 0 0 cm /Page Do Q", width, height);
    fputs("%PDF-1.4\n%\xe2\xe3\xcf\xd3\n", file);
    offsets[0] = ftell(file);
    fputs("1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n", file);
    offsets[1] = ftell(file);
    fputs("2 0 obj\n<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n", file);
    offsets[2] = ftell(file);
    {
        char box[256];

        SDL_snprintf(box, sizeof(box),
            "3 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.2f %.2f] /Contents 4 0 R"
            " /Resources << /XObject << /Page 5 0 R >> >> >>\nendobj\n",
            width, height);
        fputs(box, file);
    }
    offsets[3] = ftell(file);
    fprintf(file, "4 0 obj\n<< /Length %d >>\nstream\n%s\nendstream\nendobj\n", (int)strlen(content), content);
    offsets[4] = ftell(file);
    fprintf(file,
        "5 0 obj\n<< /Type /XObject /Subtype /Image /Width %d /Height %d /ColorSpace /DeviceRGB"
        " /BitsPerComponent 8 /Filter /DCTDecode /Length ",
        raster->width, raster->height);
    /* The length is filled in when the picture is written. */
    lengthAt = ftell(file);
    fputs("0000000000 >>\nstream\n", file);
    start = ftell(file);
    if (!JPEG_Write(file, raster->width, raster->height, -raster->pitch,
            raster->pixels + (raster->height - 1) * raster->pitch, JPEG_QUALITY))
        return 0;
    end = ftell(file);
    fputs("\nendstream\nendobj\n", file);
    table = ftell(file);
    fprintf(file, "xref\n0 %d\n0000000000 65535 f \n", PDF_OBJECTS + 1);
    for (i = 0; i < PDF_OBJECTS; i++)
        fprintf(file, "%010" SDL_PRIs64 " 00000 n \n", offsets[i]);
    fprintf(file, "trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%" SDL_PRIs64 "\n%%%%EOF\n", PDF_OBJECTS + 1, table);
    if (start < 0 || end < start || fseek(file, (int)lengthAt, SEEK_SET))
        return 0;
    fprintf(file, "%010d", (int)(end - start));
    return !ferror(file);
}

#ifdef SDL_PLATFORM_ANDROID

/* Other apps cannot read files inside private app storage directly. */
static void print_Open(const char *path)
{
    char real[PATH_SIZE];

    if (SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "FGP_NO_OPEN") || !FILES_Resolve(path, real, sizeof(real)))
        return;
    ANDROID_PrintFile(real);
}

#else

/* A file URL wants the whole path, with forward slashes and everything unusual written as numbers. */
static void print_Open(const char *path)
{
    static const char digits[] = "0123456789ABCDEF";
    char real[PATH_SIZE];
    char full[PATH_SIZE];
    char url[3 * PATH_SIZE + 16];
    const char *next;
    size_t length;

    if (SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "FGP_NO_OPEN") || !FILES_Resolve(path, real, sizeof(real)))
        return;
    if (real[0] == '/' || real[0] == '\\' || (real[0] && real[1] == ':')) {
        SDL_strlcpy(full, real, sizeof(full));
    } else {
        char *directory = SDL_GetCurrentDirectory();

        if (!directory)
            return;
        SDL_snprintf(full, sizeof(full), "%s%s", directory, real);
        SDL_free(directory);
    }
    length = SDL_strlcpy(url, full[0] == '/' ? "file://" : "file:///", sizeof(url));
    for (next = full; *next && length + 4 < sizeof(url); next++) {
        unsigned char letter = *next == '\\' ? '/' : (unsigned char)*next;

        if (SDL_isalnum(letter) || strchr("/-_.~:", letter)) {
            url[length++] = (char)letter;
        } else {
            url[length++] = '%';
            url[length++] = digits[letter >> 4];
            url[length++] = digits[letter & 15];
        }
    }
    url[length] = '\0';
    SDL_OpenURL(url);
}

#endif

int EndDoc(HDC context)
{
    Page *page = print_GetPage(context);
    char path[64];
    struct _stat status;
    FILE *file;
    int isSaved, i;

    if (!page || !page->isStarted)
        return SP_ERROR;
    page->isStarted = 0;
    _mkdir(PRINTS_FOLDER);
    for (i = 1; i < MAX_PRINTS; i++) {
        SDL_snprintf(path, sizeof(path), PRINTS_FOLDER "\\Print%04d.pdf", i);
        if (_stat(path, &status))
            break;
    }
    if (i == MAX_PRINTS)
        return SP_ERROR;
    file = fopen(path, "wbx");
    if (!file)
        return SP_ERROR;
    isSaved = print_WritePdf(file, page);
    if (fclose(file))
        isSaved = 0;
    if (!isSaved) {
        remove(path);
        return SP_ERROR;
    }
    print_Open(path);
    return 1;
}
