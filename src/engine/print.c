#include "engine/print.h"

#include <stdio.h>
#include <string.h>

#include "dialogs/msgdlg.h"
#include "engine/debug.h"
#include "engine/game.h"
#include "engine/language.h"
#include "engine/path.h"
#include "engine/utils.h"
#include "engine/windraw.h"
#include "engine/winload.h"

#define BITMAP_DEPTH 24
#define MAX_SCREENSHOTS 10000

static int printed;

static void print_DoPrint(HDC context, PrintCallback draw, void *data);
static void print_LogDevMode(DEVNAMES *names, DEVMODE *mode);
static char *print_GetPaperName(int paper);
static char *print_GetSourceName(int source);
static char *print_GetQualityName(int quality);
static char *print_GetDuplexName(int duplex);
static char *print_GetTrueTypeName(int option);

static int print_SaveImage(char *path, Surface *surface)
{
    HBITMAP bitmap = WINLOAD_GetBitmap(surface, NULL, BITMAP_DEPTH);
    int saved = 0;

    if (!bitmap) {
        DEBUG_Warning("PRINT_SaveSurface: DRAW_GetBitmap failed");
    } else {
        saved = UTILS_SaveBitmapJPG(bitmap, path);
        if (!saved)
            DEBUG_Warning("PRINT_SaveSurface: UTILS_SaveBitmapJPG(%s) failed", path);
        if (!DeleteObject(bitmap))
            DEBUG_Warning("PRINT_SaveSurface: DeleteObject failed");
    }
    return saved;
}

static void print_ShowError(void)
{
    MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"),
        "Kunne ikke lagre bildet. Sjekk filnavnet, tilgangen til mappa og at det er plass p\xe5 disken.", MSGDLG_OK);
}

void PRINT_SaveSurface(char *path, Surface *surface)
{
    if (!print_SaveImage(path, surface))
        print_ShowError();
}

void PRINT_SaveScreenshot(void)
{
    char name[128];
    struct _stat status;
    char message[256];
    int i;

    for (i = 0; i < MAX_SCREENSHOTS; i++) {
        sprintf(name, "ScreenShot%04d.jpg", i);
        if (_stat(PATH_Format("%s/%s", PATH_screenshots, name), &status))
            break;
    }
    if (i < MAX_SCREENSHOTS) {
        sprintf(message, LANGUAGE_GetText("print:SSTEXT"), name);
        if (!print_SaveImage(PATH_Format("%s/%s", PATH_screenshots, name), WINDRAW_GetBackBuffer())) {
            print_ShowError();
            return;
        }
        MSGDLG_Show(LANGUAGE_GetText("print:SSTITLE"), message, MSGDLG_OK);
    }
    else
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"), "Det er ikke plass til flere skjermbilder i mappa.",
            MSGDLG_OK);
}

void PRINT_Print(PrintCallback draw, void *data, int landscape)
{
    PAGESETUPDLG dialog;

    printed = 0;
    DRAW_Suspend();
    memset(&dialog, 0, sizeof(dialog));
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GAME_GetWindow();
    dialog.Flags = PSD_RETURNDEFAULT;
    if (PageSetupDlg(&dialog) && dialog.hDevMode && dialog.hDevNames) {
        DEVNAMES *names = GlobalLock(dialog.hDevNames);
        char *driver = (char *)names + names->wDriverOffset;
        char *device = (char *)names + names->wDeviceOffset;
        char *output = (char *)names + names->wOutputOffset;
        DEVMODE *mode = GlobalLock(dialog.hDevMode);
        HDC context;

        print_LogDevMode(names, mode);
        mode->dmOrientation = landscape ? DMORIENT_LANDSCAPE : DMORIENT_PORTRAIT;
        context = CreateDC(driver, device, output, mode);
        if (context) {
            print_DoPrint(context, draw, data);
            if (!DeleteDC(context))
                DEBUG_Warning("PRINT_Print: DeleteDC failed");
        } else {
            DEBUG_Warning("PRINT_Print: CreateDC(%s,%s,%s) failed", driver, device, output);
        }
        GlobalUnlock(dialog.hDevNames);
        GlobalUnlock(dialog.hDevMode);
    }
    DRAW_Resume();
    if (!printed)
        MSGDLG_Show(LANGUAGE_GetText("interfaceh:WARNING"),
            "Kunne ikke lagre utskriften. Sjekk tilgangen til mappa Prints og at det er plass p\xe5 disken.",
            MSGDLG_OK);
}

static void print_DoPrint(HDC context, PrintCallback draw, void *data)
{
    DOCINFO document;

    document.cbSize = sizeof(document);
    document.lpszDocName = LANGUAGE_GetText("print:DOCUMENT");
    document.lpszOutput = NULL;
    document.lpszDatatype = NULL;
    document.fwType = 0;
    if (StartDoc(context, &document) == SP_ERROR) {
        DEBUG_Warning("DoPrint: StartDoc failed");
        return;
    }
    if (StartPage(context) <= 0) {
        DEBUG_Warning("DoPrint: StartPage failed");
        return;
    }
    draw(context, data);
    if (EndPage(context) <= 0) {
        DEBUG_Warning("DoPrint: EndPage failed");
        return;
    }
    if (EndDoc(context) <= 0)
        DEBUG_Warning("DoPrint: EndDoc failed");
    else
        printed = 1;
}

int PRINT_Divide(int64_t value, int divisor)
{
    return (int)(value / divisor);
}

static void print_LogDevMode(DEVNAMES *names, DEVMODE *mode)
{
    char *driver = (char *)names + names->wDriverOffset;
    char *device = (char *)names + names->wDeviceOffset;
    char *output = (char *)names + names->wOutputOffset;

    DEBUG_Log("Driver: %s", driver);
    DEBUG_Log("Device: %s", device);
    DEBUG_Log("Output: %s", output);
    DEBUG_Log("Device: %s", mode->dmDeviceName);
    DEBUG_Log("Spec Version: %u", mode->dmSpecVersion);
    DEBUG_Log("Driver Version: %u", mode->dmDriverVersion);
    if (mode->dmFields & DM_ORIENTATION)
        DEBUG_Log("Orientation: %s", mode->dmOrientation == DMORIENT_LANDSCAPE ? "landscape" : "portrait");
    if (mode->dmFields & DM_PAPERSIZE)
        DEBUG_Log("Paper Size: %s", print_GetPaperName(mode->dmPaperSize));
    if (mode->dmFields & DM_PAPERLENGTH)
        DEBUG_Log("Paper Length: %d", mode->dmPaperLength);
    if (mode->dmFields & DM_PAPERWIDTH)
        DEBUG_Log("Paper Width: %d", mode->dmPaperWidth);
    if (mode->dmFields & DM_SCALE)
        DEBUG_Log("Scale: %f", mode->dmScale * 0.01);
    if (mode->dmFields & DM_COPIES)
        DEBUG_Log("Copies: %d", mode->dmCopies);
    if (mode->dmFields & DM_DEFAULTSOURCE)
        DEBUG_Log("Source: %s", print_GetSourceName(mode->dmDefaultSource));
    if (mode->dmFields & DM_PRINTQUALITY)
        DEBUG_Log("Quality: %s", print_GetQualityName(mode->dmPrintQuality));
    if (mode->dmFields & DM_COLOR)
        DEBUG_Log("Color: %s", mode->dmColor == DMCOLOR_COLOR ? "yes" : "no");
    if (mode->dmFields & DM_DUPLEX)
        DEBUG_Log("Duplex: %s", print_GetDuplexName(mode->dmDuplex));
    if (mode->dmFields & DM_YRESOLUTION)
        DEBUG_Log("Y Resolution: %d", mode->dmYResolution);
    if (mode->dmFields & DM_TTOPTION)
        DEBUG_Log("TrueType: %s", print_GetTrueTypeName(mode->dmTTOption));
    if (mode->dmFields & DM_COLLATE)
        DEBUG_Log("Collate: %s", mode->dmCollate == DMCOLLATE_TRUE ? "yes" : "no");
}

static char *print_GetPaperName(int paper)
{
    static char text[16];

    switch (paper) {
    case DMPAPER_LETTER:
        return "Letter 8 1/2 x 11 in";
    case DMPAPER_LETTERSMALL:
        return "Letter Small 8 1/2 x 11 in";
    case DMPAPER_TABLOID:
        return "Tabloid 11 x 17 in";
    case DMPAPER_LEDGER:
        return "Ledger 17 x 11 in";
    case DMPAPER_LEGAL:
        return "Legal 8 1/2 x 14 in";
    case DMPAPER_STATEMENT:
        return "Statement 5 1/2 x 8 1/2 in";
    case DMPAPER_EXECUTIVE:
        return "Executive 7 1/4 x 10 1/2 in";
    case DMPAPER_A3:
        return "A3 297 x 420 mm";
    case DMPAPER_A4:
        return "A4 210 x 297 mm";
    case DMPAPER_A4SMALL:
        return "A4 Small 210 x 297 mm";
    case DMPAPER_A5:
        return "A5 148 x 210 mm";
    case DMPAPER_B4:
        return "B4 (JIS) 250 x 354";
    case DMPAPER_B5:
        return "B5 (JIS) 182 x 257 mm";
    case DMPAPER_FOLIO:
        return "Folio 8 1/2 x 13 in";
    case DMPAPER_QUARTO:
        return "Quarto 215 x 275 mm";
    case DMPAPER_10X14:
        return "10x14 in";
    case DMPAPER_11X17:
        return "11x17 in";
    case DMPAPER_NOTE:
        return "Note 8 1/2 x 11 in";
    case DMPAPER_ENV_9:
        return "Envelope #9 3 7/8 x 8 7/8";
    case DMPAPER_ENV_10:
        return "Envelope #10 4 1/8 x 9 1/2";
    case DMPAPER_ENV_11:
        return "Envelope #11 4 1/2 x 10 3/8";
    case DMPAPER_ENV_12:
        return "Envelope #12 4 \xbe x 11";
    case DMPAPER_ENV_14:
        return "Envelope #14 5 x 11 1/2";
    case DMPAPER_CSHEET:
        return "C size sheet";
    case DMPAPER_DSHEET:
        return "D size sheet";
    case DMPAPER_ESHEET:
        return "E size sheet";
    case DMPAPER_ENV_DL:
        return "Envelope DL 110 x 220mm";
    case DMPAPER_ENV_C5:
        return "Envelope C5 162 x 229 mm";
    case DMPAPER_ENV_C3:
        return "Envelope C3  324 x 458 mm";
    case DMPAPER_ENV_C4:
        return "Envelope C4  229 x 324 mm";
    case DMPAPER_ENV_C6:
        return "Envelope C6  114 x 162 mm";
    case DMPAPER_ENV_C65:
        return "Envelope C65 114 x 229 mm";
    case DMPAPER_ENV_B4:
        return "Envelope B4  250 x 353 mm";
    case DMPAPER_ENV_B5:
        return "Envelope B5  176 x 250 mm";
    case DMPAPER_ENV_B6:
        return "Envelope B6  176 x 125 mm";
    case DMPAPER_ENV_ITALY:
        return "Envelope 110 x 230 mm";
    case DMPAPER_ENV_MONARCH:
        return "Envelope Monarch 3.875 x 7.5 in";
    case DMPAPER_ENV_PERSONAL:
        return "6 3/4 Envelope 3 5/8 x 6 1/2 in";
    case DMPAPER_FANFOLD_US:
        return "US Std Fanfold 14 7/8 x 11 in";
    case DMPAPER_FANFOLD_STD_GERMAN:
        return "German Std Fanfold 8 1/2 x 12 in";
    case DMPAPER_FANFOLD_LGL_GERMAN:
        return "German Legal Fanfold 8 1/2 x 13 in";
    }
    sprintf(text, "UNKNOWN (%d)", paper);
    return text;
}

static char *print_GetSourceName(int source)
{
    static char text[16];

    switch (source) {
    case DMBIN_ONLYONE:
        return "onlyone";
    case DMBIN_LOWER:
        return "lower";
    case DMBIN_MIDDLE:
        return "middle";
    case DMBIN_MANUAL:
        return "manual";
    case DMBIN_ENVELOPE:
        return "envelope";
    case DMBIN_ENVMANUAL:
        return "envmanual";
    case DMBIN_AUTO:
        return "auto";
    case DMBIN_TRACTOR:
        return "tractor";
    case DMBIN_SMALLFMT:
        return "smallfmt";
    case DMBIN_LARGEFMT:
        return "largefmt";
    case DMBIN_LARGECAPACITY:
        return "largecapacity";
    case DMBIN_CASSETTE:
        return "cassette";
    case DMBIN_FORMSOURCE:
        return "formsource";
    }
    sprintf(text, "UNKNOWN (%d)", source);
    return text;
}

static char *print_GetQualityName(int quality)
{
    static char text[16];

    switch (quality) {
    case DMRES_DRAFT:
        return "draft";
    case DMRES_LOW:
        return "low";
    case DMRES_MEDIUM:
        return "medium";
    case DMRES_HIGH:
        return "high";
    }
    sprintf(text, "%d DPI", quality);
    return text;
}

static char *print_GetDuplexName(int duplex)
{
    static char text[16];

    switch (duplex) {
    case DMDUP_SIMPLEX:
        return "simplex";
    case DMDUP_VERTICAL:
        return "vertical";
    case DMDUP_HORIZONTAL:
        return "horizontal";
    }
    sprintf(text, "UNKNOWN (%d)", duplex);
    return text;
}

static char *print_GetTrueTypeName(int option)
{
    static char text[16];

    switch (option) {
    case DMTT_BITMAP:
        return "bitmaps";
    case DMTT_DOWNLOAD:
        return "download";
    case DMTT_SUBDEV:
        return "substitute";
    }
    sprintf(text, "UNKNOWN (%d)", option);
    return text;
}
