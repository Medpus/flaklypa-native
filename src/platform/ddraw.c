#include "platform/ddraw.h"

#include <stdlib.h>
#include <string.h>

#include "platform/gdi.h"
#include "platform/window.h"

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 600
#define DEPTH 16
#define RED_MASK 0xf800
#define GREEN_MASK 0x07e0
#define BLUE_MASK 0x001f
#define PITCH_ALIGNMENT 8
#define FRACTION_BITS 16
#define MAX_SIZE 0x7fff

/* The game reads four bytes to get one pixel, even the last. */
#define SPARE_BYTES 4

struct IDirectDraw2 {
    int references;
};

struct IDirectDrawClipper {
    int references;
};

struct IDirectDrawSurface2 {
    int references;
    int width;
    int height;
    int pitch;
    uint8_t *pixels;
    DWORD caps;
    DWORD colorKey;
    int isLocked;
    HDC context;
    IDirectDrawSurface2 *backBuffer;
};

const GUID IID_IDirectDraw2 = {1};
const GUID IID_IDirectDrawSurface2 = {2};

static int screenWidth = SCREEN_WIDTH;
static int screenHeight = SCREEN_HEIGHT;

HRESULT DirectDrawCreate(const GUID *driver, IDirectDraw **device, void *outer)
{
    *device = calloc(1, sizeof(**device));
    if (!*device)
        return DDERR_OUTOFMEMORY;
    (*device)->references = 1;
    return DD_OK;
}

HRESULT IDirectDraw_QueryInterface(IDirectDraw *device, const GUID *id, void **object)
{
    device->references++;
    *object = device;
    return DD_OK;
}

ULONG IDirectDraw2_Release(IDirectDraw2 *device)
{
    int references = --device->references;

    if (!references)
        free(device);
    return references;
}

ULONG IDirectDraw_Release(IDirectDraw *device)
{
    return IDirectDraw2_Release(device);
}

HRESULT IDirectDraw2_CreateClipper(IDirectDraw2 *device, DWORD flags, IDirectDrawClipper **clipper, void *outer)
{
    *clipper = calloc(1, sizeof(**clipper));
    if (!*clipper)
        return DDERR_OUTOFMEMORY;
    (*clipper)->references = 1;
    return DD_OK;
}

ULONG IDirectDrawClipper_Release(IDirectDrawClipper *clipper)
{
    int references = --clipper->references;

    if (!references)
        free(clipper);
    return references;
}

HRESULT IDirectDrawClipper_SetHWnd(IDirectDrawClipper *clipper, DWORD flags, HWND window)
{
    return DD_OK;
}

HRESULT IDirectDraw2_FlipToGDISurface(IDirectDraw2 *device)
{
    return DD_OK;
}

HRESULT IDirectDraw2_RestoreDisplayMode(IDirectDraw2 *device)
{
    return DD_OK;
}

/* Windows activates a window that takes over the screen, even before it is shown. */
HRESULT IDirectDraw2_SetCooperativeLevel(IDirectDraw2 *device, HWND window, DWORD flags)
{
    if (flags & DDSCL_EXCLUSIVE)
        WINDOW_Activate();
    return DD_OK;
}

HRESULT IDirectDraw2_SetDisplayMode(IDirectDraw2 *device, DWORD width, DWORD height, DWORD depth, DWORD refreshRate,
    DWORD flags)
{
    screenWidth = width;
    screenHeight = height;
    return WINDOW_SetPictureSize(width, height) ? DD_OK : DDERR_INVALIDMODE;
}

static void ddraw_Describe(DDSURFACEDESC *desc, int width, int height, int pitch)
{
    desc->dwWidth = width;
    desc->dwHeight = height;
    desc->lPitch = pitch;
    desc->ddpfPixelFormat.dwRGBBitCount = DEPTH;
    desc->ddpfPixelFormat.dwRBitMask = RED_MASK;
    desc->ddpfPixelFormat.dwGBitMask = GREEN_MASK;
    desc->ddpfPixelFormat.dwBBitMask = BLUE_MASK;
}

static int ddraw_GetPitch(int width)
{
    return (width * (int)sizeof(uint16_t) + PITCH_ALIGNMENT - 1) / PITCH_ALIGNMENT * PITCH_ALIGNMENT;
}

HRESULT IDirectDraw2_GetDisplayMode(IDirectDraw2 *device, DDSURFACEDESC *desc)
{
    ddraw_Describe(desc, screenWidth, screenHeight, ddraw_GetPitch(screenWidth));
    return DD_OK;
}

static IDirectDrawSurface2 *ddraw_CreateSurface(int width, int height, DWORD caps)
{
    IDirectDrawSurface2 *surface = calloc(1, sizeof(*surface));

    if (!surface)
        return NULL;
    surface->references = 1;
    surface->width = width;
    surface->height = height;
    surface->pitch = ddraw_GetPitch(width);
    surface->caps = caps;
    surface->pixels = calloc(1, (size_t)surface->pitch * height + SPARE_BYTES);
    if (!surface->pixels) {
        free(surface);
        return NULL;
    }
    return surface;
}

HRESULT IDirectDraw2_CreateSurface(IDirectDraw2 *device, const DDSURFACEDESC *desc, IDirectDrawSurface **surface,
    void *outer)
{
    int width = desc->dwFlags & DDSD_WIDTH ? (int)desc->dwWidth : screenWidth;
    int height = desc->dwFlags & DDSD_HEIGHT ? (int)desc->dwHeight : screenHeight;

    if (width <= 0 || height <= 0 || width > MAX_SIZE || height > MAX_SIZE)
        return DDERR_INVALIDPARAMS;
    *surface = ddraw_CreateSurface(width, height, desc->ddsCaps.dwCaps);
    if (!*surface)
        return DDERR_OUTOFMEMORY;
    if (desc->dwFlags & DDSD_BACKBUFFERCOUNT) {
        (*surface)->backBuffer = ddraw_CreateSurface(width, height, DDSCAPS_BACKBUFFER);
        if (!(*surface)->backBuffer) {
            IDirectDrawSurface2_Release(*surface);
            return DDERR_OUTOFMEMORY;
        }
    }
    return DD_OK;
}

HRESULT IDirectDrawSurface_QueryInterface(IDirectDrawSurface *surface, const GUID *id, void **object)
{
    IDirectDrawSurface2_AddRef(surface);
    *object = surface;
    return DD_OK;
}

ULONG IDirectDrawSurface2_AddRef(IDirectDrawSurface2 *surface)
{
    return ++surface->references;
}

ULONG IDirectDrawSurface2_Release(IDirectDrawSurface2 *surface)
{
    int references = --surface->references;

    if (!references) {
        if (surface->backBuffer)
            IDirectDrawSurface2_Release(surface->backBuffer);
        free(surface->pixels);
        free(surface);
    }
    return references;
}

ULONG IDirectDrawSurface_Release(IDirectDrawSurface *surface)
{
    return IDirectDrawSurface2_Release(surface);
}

static int ddraw_IsBusy(const IDirectDrawSurface2 *surface)
{
    return surface->isLocked || surface->context;
}

static void ddraw_Present(const IDirectDrawSurface2 *surface)
{
    if (surface->caps & DDSCAPS_PRIMARYSURFACE)
        WINDOW_Present(surface->pixels, surface->pitch);
}

static int ddraw_FindRect(const IDirectDrawSurface2 *surface, const RECT *rect, RECT *result)
{
    if (rect) {
        *result = *rect;
    } else {
        result->left = 0;
        result->top = 0;
        result->right = surface->width;
        result->bottom = surface->height;
    }
    return result->left >= 0 && result->top >= 0 && result->left < result->right && result->top < result->bottom
        && result->right <= surface->width && result->bottom <= surface->height;
}

static uint16_t *ddraw_GetRow(const IDirectDrawSurface2 *surface, int x, int y)
{
    return (uint16_t *)(surface->pixels + (size_t)y * surface->pitch) + x;
}

static void ddraw_Fill(IDirectDrawSurface2 *surface, const RECT *rect, uint16_t color)
{
    int x, y;

    for (y = rect->top; y < rect->bottom; y++) {
        uint16_t *row = ddraw_GetRow(surface, 0, y);

        for (x = rect->left; x < rect->right; x++)
            row[x] = color;
    }
}

static void ddraw_Copy(IDirectDrawSurface2 *dest, const RECT *to, const IDirectDrawSurface2 *source, const RECT *from)
{
    int width = to->right - to->left;
    int height = to->bottom - to->top;
    int isUpwards = dest == source && to->top > from->top;
    int i;

    for (i = 0; i < height; i++) {
        int row = isUpwards ? height - 1 - i : i;

        memmove(ddraw_GetRow(dest, to->left, to->top + row), ddraw_GetRow(source, from->left, from->top + row),
            width * sizeof(uint16_t));
    }
}

static void ddraw_Stretch(IDirectDrawSurface2 *dest, const RECT *to, const IDirectDrawSurface2 *source,
    const RECT *from, int isTransparent)
{
    int width = to->right - to->left;
    int height = to->bottom - to->top;
    int stepX = ((from->right - from->left) << FRACTION_BITS) / width;
    int stepY = ((from->bottom - from->top) << FRACTION_BITS) / height;
    int x, y;

    for (y = 0; y < height; y++) {
        const uint16_t *input = ddraw_GetRow(source, from->left, from->top + (y * stepY >> FRACTION_BITS));
        uint16_t *output = ddraw_GetRow(dest, to->left, to->top + y);

        for (x = 0; x < width; x++) {
            uint16_t color = input[x * stepX >> FRACTION_BITS];

            if (!isTransparent || color != source->colorKey)
                output[x] = color;
        }
    }
}

HRESULT IDirectDrawSurface2_Blt(IDirectDrawSurface2 *dest, const RECT *destRect, IDirectDrawSurface2 *source,
    const RECT *sourceRect, DWORD flags, const DDBLTFX *effects)
{
    RECT to, from;

    if (!ddraw_FindRect(dest, destRect, &to))
        return DDERR_INVALIDRECT;
    if (ddraw_IsBusy(dest))
        return DDERR_SURFACEBUSY;
    if (flags & DDBLT_COLORFILL) {
        ddraw_Fill(dest, &to, (uint16_t)effects->dwFillColor);
    } else {
        if (!source)
            return DDERR_INVALIDPARAMS;
        if (!ddraw_FindRect(source, sourceRect, &from))
            return DDERR_INVALIDRECT;
        if (ddraw_IsBusy(source))
            return DDERR_SURFACEBUSY;
        if (flags & DDBLT_KEYSRC || to.right - to.left != from.right - from.left
            || to.bottom - to.top != from.bottom - from.top)
            ddraw_Stretch(dest, &to, source, &from, flags & DDBLT_KEYSRC);
        else
            ddraw_Copy(dest, &to, source, &from);
    }
    ddraw_Present(dest);
    return DD_OK;
}

HRESULT IDirectDrawSurface2_Flip(IDirectDrawSurface2 *surface, IDirectDrawSurface2 *target, DWORD flags)
{
    uint8_t *shown = surface->pixels;

    if (!surface->backBuffer)
        return DDERR_NOTFLIPPABLE;
    surface->pixels = surface->backBuffer->pixels;
    surface->backBuffer->pixels = shown;
    ddraw_Present(surface);
    return DD_OK;
}

HRESULT IDirectDrawSurface2_GetAttachedSurface(IDirectDrawSurface2 *surface, const DDSCAPS *caps,
    IDirectDrawSurface2 **attached)
{
    if (!surface->backBuffer)
        return DDERR_NOTFOUND;
    *attached = surface->backBuffer;
    IDirectDrawSurface2_AddRef(*attached);
    return DD_OK;
}

HRESULT IDirectDrawSurface2_GetDC(IDirectDrawSurface2 *surface, HDC *context)
{
    Raster raster;

    if (surface->context)
        return DDERR_DCALREADYCREATED;
    if (surface->isLocked)
        return DDERR_SURFACEBUSY;
    raster.pixels = surface->pixels;
    raster.pitch = surface->pitch;
    raster.width = surface->width;
    raster.height = surface->height;
    raster.depth = DEPTH;
    surface->context = GDI_CreateContext(&raster);
    *context = surface->context;
    return surface->context ? DD_OK : DDERR_OUTOFMEMORY;
}

HRESULT IDirectDrawSurface2_ReleaseDC(IDirectDrawSurface2 *surface, HDC context)
{
    if (!context || context != surface->context)
        return DDERR_NODC;
    DeleteDC(context);
    surface->context = NULL;
    ddraw_Present(surface);
    return DD_OK;
}

HRESULT IDirectDrawSurface2_GetSurfaceDesc(IDirectDrawSurface2 *surface, DDSURFACEDESC *desc)
{
    ddraw_Describe(desc, surface->width, surface->height, surface->pitch);
    desc->dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    desc->ddsCaps.dwCaps = surface->caps;
    return DD_OK;
}

HRESULT IDirectDrawSurface2_Lock(IDirectDrawSurface2 *surface, const RECT *rect, DDSURFACEDESC *desc, DWORD flags,
    HANDLE event)
{
    if (ddraw_IsBusy(surface))
        return DDERR_SURFACEBUSY;
    surface->isLocked = 1;
    IDirectDrawSurface2_GetSurfaceDesc(surface, desc);
    desc->lpSurface = surface->pixels;
    return DD_OK;
}

HRESULT IDirectDrawSurface2_Unlock(IDirectDrawSurface2 *surface, void *pixels)
{
    if (!surface->isLocked)
        return DDERR_NOTLOCKED;
    surface->isLocked = 0;
    ddraw_Present(surface);
    return DD_OK;
}

HRESULT IDirectDrawSurface2_IsLost(IDirectDrawSurface2 *surface)
{
    return DD_OK;
}

HRESULT IDirectDrawSurface2_Restore(IDirectDrawSurface2 *surface)
{
    return DD_OK;
}

HRESULT IDirectDrawSurface2_SetClipper(IDirectDrawSurface2 *surface, IDirectDrawClipper *clipper)
{
    return DD_OK;
}

HRESULT IDirectDrawSurface2_SetColorKey(IDirectDrawSurface2 *surface, DWORD flags, const DDCOLORKEY *key)
{
    surface->colorKey = key->dwColorSpaceLowValue;
    return DD_OK;
}
