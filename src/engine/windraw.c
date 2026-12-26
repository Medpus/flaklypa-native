#include "engine/windraw.h"

#include "engine/debug.h"
#include "engine/event.h"
#include "engine/language.h"
#include "engine/macros.h"
#include "engine/scene.h"

#define SAFE_RELEASE(object, release) \
    if (object) { \
        release(object); \
        (object) = NULL; \
    }

typedef struct {
    HWND window;
    IDirectDraw2 *directDraw;
    Surface *primary;
    Surface *backBuffer;
    DDSURFACEDESC desc;
    int unused;
    int mode;
    Rect clientRect;
    int memory;
} Screen;

static float zoomScale = 1.0f;
Screen WINDRAW_screen;
static int zoomMode;
static void *zoomTarget;

static int windraw_SetCooperativeLevel(int mode);
static int windraw_SetDisplayMode(int width, int height, int depth, int refreshRate);
static int windraw_CenterWindow(int width, int height);
static void windraw_ReleaseSurfaces(void);
static int windraw_SetModeResources(int width, int height, int mode, int memory);
static int windraw_CreatePrimarySurfaces(int width, int height, int mode, int memory);
static int windraw_CreateSurface(DDSURFACEDESC *desc, Surface **surface);
static int windraw_CreatePrimaryClipper(void);
static int windraw_GetDisplayMode(DDSURFACEDESC *desc);
static void windraw_RestoreDisplayMode(void);
static int windraw_GetDC(Surface *surface, HDC *context);
static int windraw_ReleaseDC(Surface *surface, HDC context);
static int windraw_ZoomAtPoint(void);
static int windraw_ZoomAtAnim(void);
static int windraw_ZoomAtMouse(void);
static int windraw_ZoomAt(int x, int y, float scale);
static int windraw_Zoom(Surface *dest, Rect *destRect, Surface *source, Rect *sourceRect);
static void windraw_LogError(int error);

int WINDRAW_UpdateClientRect(void)
{
    HWND window = WINDRAW_screen.window;
    Rect rect;

    if (!window)
        return DDERR_INVALIDOBJECT;
    GetClientRect(window, (RECT *)&rect);
    ClientToScreen(window, (POINT *)&rect.left);
    ClientToScreen(window, (POINT *)&rect.right);
    WINDRAW_screen.clientRect = rect;
    return DD_OK;
}

int WINDRAW_GetSurfaceDesc(Surface *surface, DDSURFACEDESC *desc)
{
    HRESULT result;

    memset(desc, 0, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    result = IDirectDrawSurface2_GetSurfaceDesc(surface, desc);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("draw_GetSurfaceDesc: IDirectDraw::GetSurfaceDesc failed");
        return 0;
    }
    return 1;
}

void WINDRAW_SetMemory(int memory)
{
    WINDRAW_screen.memory = memory;
}

int WINDRAW_GetMode(void)
{
    return WINDRAW_screen.mode;
}

int WINDRAW_SetMode(int width, int height, int depth, int refreshRate, int mode)
{
    HRESULT result;

    windraw_ReleaseSurfaces();
    if (WINDRAW_screen.mode != mode) {
        result = windraw_SetCooperativeLevel(mode);
        if (result < 0)
            return result;
        WINDRAW_screen.mode = mode;
    }
    switch (mode) {
    case SCREEN_WINDOWED:
        windraw_CenterWindow(width, height);
        WINDRAW_UpdateClientRect();
        break;
    case SCREEN_FULLSCREEN:
        windraw_SetDisplayMode(width, height, depth, refreshRate);
        break;
    }
    result = windraw_SetModeResources(width, height, mode, WINDRAW_screen.memory);
    if (result >= 0)
        WINDRAW_GetSurfaceDesc(WINDRAW_screen.backBuffer, &WINDRAW_screen.desc);
    return result;
}

static int windraw_SetCooperativeLevel(int mode)
{
    HRESULT result;
    DWORD flags = 0;
    IDirectDraw2 *directDraw;

    switch (mode) {
    case SCREEN_WINDOWED:
        flags = DDSCL_NORMAL;
        break;
    case SCREEN_FULLSCREEN:
        flags = DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT;
        break;
    }
    directDraw = WINDRAW_screen.directDraw;
    result = IDirectDraw2_SetCooperativeLevel(directDraw, WINDRAW_screen.window, flags);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_SetCooperativeLevel: IDirectDraw::SetCooperativeLevel failed");
    }
    return result;
}

static int windraw_SetDisplayMode(int width, int height, int depth, int refreshRate)
{
    HRESULT result = IDirectDraw2_SetDisplayMode(WINDRAW_screen.directDraw, width, height, depth, refreshRate, 0);

    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Error(LANGUAGE_GetText("windraw:FAILEDMODE"));
    }
    return result;
}

static int windraw_CenterWindow(int width, int height)
{
    HWND window = WINDRAW_screen.window;
    int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;

    width += GetSystemMetrics(SM_CXSIZEFRAME) * 2 - 2;
    height += GetSystemMetrics(SM_CYSIZEFRAME) * 2 + GetSystemMetrics(SM_CYMENU) - 2;
    return MoveWindow(window, x, y, width, height, TRUE) != 0;
}

static void windraw_ReleaseSurfaces(void)
{
    SAFE_RELEASE(WINDRAW_screen.backBuffer, IDirectDrawSurface2_Release);
    SAFE_RELEASE(WINDRAW_screen.primary, IDirectDrawSurface2_Release);
}

static int windraw_SetModeResources(int width, int height, int mode, int memory)
{
    HRESULT result;

    windraw_ReleaseSurfaces();
    result = windraw_CreatePrimarySurfaces(width, height, mode, memory);
    if (result < 0) {
        DEBUG_Warning("WINDRAW_SetModeResources: windraw_CreatetPrimarySurfaces failed");
        return result;
    }
    if (mode == SCREEN_WINDOWED) {
        result = windraw_CreatePrimaryClipper();
        if (result < 0)
            DEBUG_Warning("WINDRAW_SetModeResources: windraw_CreatePrimaryClipper failed");
    }
    return result;
}

static int windraw_CreatePrimarySurfaces(int width, int height, int mode, int memory)
{
    HRESULT result;
    DDSURFACEDESC desc;
    DDSCAPS caps;

    SAFE_RELEASE(WINDRAW_screen.primary, IDirectDrawSurface2_Release);
    SAFE_RELEASE(WINDRAW_screen.backBuffer, IDirectDrawSurface2_Release);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    if (mode == SCREEN_FULLSCREEN) {
        desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
        desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
        desc.dwBackBufferCount = 1;
        if (memory & MEMORY_SYSTEM)
            desc.ddsCaps.dwCaps |= DDSCAPS_SYSTEMMEMORY;
    }
    result = windraw_CreateSurface(&desc, &WINDRAW_screen.primary);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_SetPrimarySurfaces: Failed to create primary surface");
        return result;
    }
    switch (mode) {
    case SCREEN_WINDOWED:
        desc.dwWidth = width;
        desc.dwHeight = height;
        desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
        desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
        if (memory & MEMORY_SYSTEM)
            desc.ddsCaps.dwCaps |= DDSCAPS_SYSTEMMEMORY;
        result = windraw_CreateSurface(&desc, &WINDRAW_screen.backBuffer);
        break;
    case SCREEN_FULLSCREEN:
        caps.dwCaps = DDSCAPS_BACKBUFFER;
        result = IDirectDrawSurface2_GetAttachedSurface(WINDRAW_screen.primary, &caps, &WINDRAW_screen.backBuffer);
        if (result >= 0)
            IDirectDrawSurface2_AddRef(WINDRAW_screen.backBuffer);
        break;
    }
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_SetPrimarySurfaces: Failed to retrieve backbuffer");
    }
    return result;
}

static int windraw_CreateSurface(DDSURFACEDESC *desc, Surface **surface)
{
    IDirectDrawSurface *created;
    HRESULT result = IDirectDraw2_CreateSurface(WINDRAW_screen.directDraw, desc, &created, NULL);

    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_CreateSurface: IDirectDraw2::CreateSurface failed");
        return result;
    }
    result = IDirectDrawSurface_QueryInterface(created, &IID_IDirectDrawSurface2, (void **)surface);
    if (result < 0) {
        SAFE_RELEASE(created, IDirectDrawSurface_Release);
        windraw_LogError(result);
        DEBUG_Warning("windraw_CreateSurface: IDirectDrawSurface::QueryInterface failed");
        return result;
    }
    SAFE_RELEASE(created, IDirectDrawSurface_Release);
    return result;
}

static int windraw_CreatePrimaryClipper(void)
{
    IDirectDrawClipper *clipper;
    HRESULT result = IDirectDraw2_CreateClipper(WINDRAW_screen.directDraw, 0, &clipper, NULL);

    if (result < 0) {
        DEBUG_Warning("WINDRAW_CreatePrimaryClipper: IDirectDraw::CreateClipper failed");
        return result;
    }
    IDirectDrawClipper_SetHWnd(clipper, 0, WINDRAW_screen.window);
    IDirectDrawSurface2_SetClipper(WINDRAW_screen.primary, clipper);
    SAFE_RELEASE(clipper, IDirectDrawClipper_Release);
    return result;
}

int WINDRAW_Init(void *window)
{
    IDirectDraw *created = NULL;
    HRESULT result;

    memset(&WINDRAW_screen, 0, sizeof(WINDRAW_screen));
    WINDRAW_screen.window = window;
    result = DirectDrawCreate(NULL, &created, NULL);
    if (result < 0) {
        DEBUG_Warning("WINDRAW_Init: DirectDrawCreate failed");
        return result;
    }
    result = IDirectDraw_QueryInterface(created, &IID_IDirectDraw2, (void **)&WINDRAW_screen.directDraw);
    if (result < 0) {
        SAFE_RELEASE(created, IDirectDraw_Release);
        DEBUG_Warning("WINDRAW_Init: IDirectDraw::QueryInterface (IID_IDirectDraw4) failed");
        return result;
    }
    SAFE_RELEASE(created, IDirectDraw_Release);
    windraw_GetDisplayMode(&WINDRAW_screen.desc);
    return result;
}

static int windraw_GetDisplayMode(DDSURFACEDESC *desc)
{
    IDirectDraw2 *directDraw = WINDRAW_screen.directDraw;
    HRESULT result;

    memset(desc, 0, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    result = IDirectDraw2_GetDisplayMode(directDraw, desc);
    if (result < 0)
        DEBUG_Warning("WINDRAW_Init: IDirectDraw::GetDisplayMode failed");
    return result;
}

void WINDRAW_Exit(void)
{
    if (!WINDRAW_screen.directDraw)
        return;
    windraw_ReleaseSurfaces();
    windraw_RestoreDisplayMode();
    SAFE_RELEASE(WINDRAW_screen.directDraw, IDirectDraw2_Release);
}

static void windraw_RestoreDisplayMode(void)
{
    IDirectDraw2_RestoreDisplayMode(WINDRAW_screen.directDraw);
}

Surface *WINDRAW_GetPrimary(void)
{
    return WINDRAW_screen.primary;
}

Surface *WINDRAW_GetBackBuffer(void)
{
    return WINDRAW_screen.backBuffer;
}

int WINDRAW_LockSurface(Surface *surface, DDSURFACEDESC *desc)
{
    HRESULT result;

    memset(desc, 0, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    result = IDirectDrawSurface2_Lock(surface, NULL, desc, DDLOCK_WAIT, NULL);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("WINDRAW_LockSurface: IDirectDraw::Lock failed");
    }
    return result;
}

int WINDRAW_UnlockSurface(Surface *surface)
{
    HRESULT result = IDirectDrawSurface2_Unlock(surface, NULL);

    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("WINDRAW_UnlockSurface: IDirectDraw::Unlock failed");
    }
    return result;
}

int WINDRAW_Flip(void)
{
    HRESULT result = DDERR_GENERIC;

    switch (zoomMode) {
    case ZOOM_MOUSE:
        result = windraw_ZoomAtMouse();
        break;
    case ZOOM_ANIM:
        result = windraw_ZoomAtAnim();
        break;
    case ZOOM_POINT:
        result = windraw_ZoomAtPoint();
        break;
    }
    if (result < 0) {
        Surface *primary = WINDRAW_screen.primary;
        Surface *backBuffer = WINDRAW_screen.backBuffer;
        DDBLTFX effects;

        switch (WINDRAW_screen.mode) {
        case SCREEN_WINDOWED:
            memset(&effects, 0, sizeof(effects));
            effects.dwSize = sizeof(effects);
            result = IDirectDrawSurface2_Blt(primary, (RECT *)&WINDRAW_screen.clientRect, backBuffer, NULL, DDBLT_WAIT,
                &effects);
            break;
        case SCREEN_FULLSCREEN:
            result = IDirectDrawSurface2_Flip(primary, NULL, DDFLIP_WAIT);
            break;
        }
        if (result < 0) {
            windraw_LogError(result);
            DEBUG_Warning("WINDRAW_Flip: IDirectDraw::Flip() failed");
        }
    }
    return result;
}

int WINDRAW_FlipToGDI(void)
{
    HRESULT result;

    if (!WINDRAW_screen.directDraw)
        return DDERR_INVALIDOBJECT;
    result = IDirectDraw2_FlipToGDISurface(WINDRAW_screen.directDraw);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("WINDRAW_FlipToGDI: IDirectDraw::FlipToGDISurface() failed");
    }
    return result;
}

int WINDRAW_CreateSurface(int width, int height, int memory, Surface **surface)
{
    DDSURFACEDESC desc;
    HRESULT result;

    *surface = NULL;
    if (WINDRAW_screen.memory & MEMORY_SYSTEM) {
        if (memory == MEMORY_VIDEO)
            return DDERR_OUTOFVIDEOMEMORY;
        memory = MEMORY_SYSTEM;
    }
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    desc.dwWidth = width;
    desc.dwHeight = height;
    switch (memory) {
    case MEMORY_VIDEO:
        desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY;
        break;
    case MEMORY_SYSTEM:
        desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        break;
    }
    result = windraw_CreateSurface(&desc, surface);
    if (result >= 0)
        return result;
    DEBUG_Warning("WINDRAW_CreateSurface: windraw_CreateSurface failed\n"
                  "Parameters:\nWidth: %3d Height: %3d Flags: %s",
        width, height,
        !memory                       ? "default"
            : memory == MEMORY_SYSTEM ? "system memory"
                                      : "video memory");
    return result;
}

void WINDRAW_DestroySurface(Surface *surface)
{
    SAFE_RELEASE(surface, IDirectDrawSurface2_Release);
}

int WINDRAW_RestoreSurface(Surface *surface)
{
    HRESULT result = IDirectDrawSurface2_Restore(surface);

    if (result < 0)
        windraw_LogError(result);
    return result;
}

int WINDRAW_IsLost(Surface *surface)
{
    return IDirectDrawSurface2_IsLost(surface);
}

int WINDRAW_GetPixel(Surface *surface, int x, int y)
{
    DDSURFACEDESC desc;
    Rect rect;
    DWORD pixel;
    HRESULT result = WINDRAW_LockSurface(surface, &desc);

    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("WINDRAW_GetPixel: IDirectDrawSurface::Lock failed");
        return 0;
    }
    RECT_Make(&rect, 0, 0, desc.dwWidth, desc.dwHeight);
    if (!RECT_Contains(x, y, &rect)) {
        WINDRAW_UnlockSurface(surface);
        return 0;
    }
    pixel =
        *(DWORD *)((BYTE *)desc.lpSurface + y * desc.lPitch + x * (((int)desc.ddpfPixelFormat.dwRGBBitCount + 7) / 8));
    if ((int)desc.ddpfPixelFormat.dwRGBBitCount < 32)
        pixel &= (1 << desc.ddpfPixelFormat.dwRGBBitCount) - 1;
    WINDRAW_UnlockSurface(surface);
    return pixel;
}

int WINDRAW_GetCompatibleColor(Surface *surface, int color)
{
    HDC context;
    COLORREF previous;
    HRESULT result;
    int pixel;

    if (!color)
        return 0;
    result = windraw_GetDC(surface, &context);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("WINDRAW_GetCompatibleColor: windraw_GetDC failed");
        return 0;
    }
    previous = GetPixel(context, 0, 0);
    SetPixel(context, 0, 0, color);
    result = windraw_ReleaseDC(surface, context);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_GetCompatibleColor: windraw_ReleaseDC failed");
        return 0;
    }
    pixel = WINDRAW_GetPixel(surface, 0, 0);
    result = windraw_GetDC(surface, &context);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_GetCompatibleColor: windraw_GetDC failed");
        return 0;
    }
    SetPixel(context, 0, 0, previous);
    result = windraw_ReleaseDC(surface, context);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("draw_ConvertColor: DRAW_ReleaseDC failed");
    }
    return pixel;
}

static int windraw_GetDC(Surface *surface, HDC *context)
{
    HRESULT result = IDirectDrawSurface2_GetDC(surface, context);

    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_GetDC: IDirectDraw::GetDC failed");
    }
    return result;
}

static int windraw_ReleaseDC(Surface *surface, HDC context)
{
    HRESULT result = IDirectDrawSurface2_ReleaseDC(surface, context);

    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_ReleaseDC: IDirectDraw::ReleaseDC failed");
    }
    return result;
}

int WINDRAW_SetColorKey(Surface *surface, int color)
{
    DDCOLORKEY key;
    HRESULT result;

    key.dwColorSpaceLowValue = color;
    key.dwColorSpaceHighValue = color;
    result = IDirectDrawSurface2_SetColorKey(surface, DDCKEY_SRCBLT, &key);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("DRAW_SetColorKey: IDirectDraw::SetColorKey failed");
    }
    return result;
}

int WINDRAW_FillRect(Surface *surface, Rect *rect, int color)
{
    Rect dest;
    DDBLTFX effects;
    HRESULT result;

    if (rect)
        dest = *rect;
    memset(&effects, 0, sizeof(effects));
    effects.dwSize = sizeof(effects);
    effects.dwFillColor = color;
    result = IDirectDrawSurface2_Blt(surface, rect ? (RECT *)&dest : NULL, NULL, NULL, DDBLT_WAIT | DDBLT_COLORFILL,
        &effects);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("WINDRAW_FillRect: IDirectDrawSurface::Blt failed");
    }
    return result;
}

int WINDRAW_ScaleRect(Surface *dest, Rect *destRect, Surface *source, Rect *sourceRect, int flags)
{
    Rect to, from;
    DDBLTFX effects;
    DWORD operation;
    HRESULT result;

    if (destRect)
        to = *destRect;
    if (sourceRect)
        from = *sourceRect;
    operation = DDBLT_WAIT;
    if (flags & BLT_TRANSPARENT)
        operation |= DDBLT_KEYSRC;
    memset(&effects, 0, sizeof(effects));
    effects.dwSize = sizeof(effects);
    result = IDirectDrawSurface2_Blt(dest, destRect ? (RECT *)&to : NULL, source, sourceRect ? (RECT *)&from : NULL,
        operation, &effects);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("WINDRAW_ScaleRect: IDirectDrawSurface::Blt failed\nParameters:\nchromakey= %s",
            flags & BLT_TRANSPARENT ? "True" : "False");
    }
    return result;
}

int WINDRAW_Blt(Surface *dest, int x, int y, Surface *source, Rect *rect, int flags)
{
    Point size;
    Rect whole, destRect;

    if (!rect) {
        DDSURFACEDESC desc;

        WINDRAW_GetSurfaceDesc(source, &desc);
        POINT_Set(&size, desc.dwWidth, desc.dwHeight);
        RECT_Make(&whole, 0, 0, size.x, size.y);
        rect = &whole;
    } else {
        RECT_GetSize(rect, &size.x, &size.y);
    }
    RECT_Make(&destRect, x, y, size.x, size.y);
    return WINDRAW_ScaleRect(dest, &destRect, source, rect, flags);
}

int WINDRAW_GetDC(Surface *surface, HDC *context)
{
    return windraw_GetDC(surface, context);
}

int WINDRAW_ReleaseDC(Surface *surface, HDC context)
{
    return windraw_ReleaseDC(surface, context);
}

void WINDRAW_SetZoom(int mode, float scale, void *target)
{
    zoomMode = mode;
    zoomScale = scale;
    zoomTarget = target;
    if (mode == ZOOM_OFF) {
        int width, height;

        DRAW_GetScreenSize(&width, &height);
        DRAW_Invalidate(0, 0, width, height);
    }
}

static int windraw_ZoomAtPoint(void)
{
    Point *point = zoomTarget;

    if (!point)
        return DDERR_GENERIC;
    return windraw_ZoomAt(point->x, point->y, zoomScale);
}

static int windraw_ZoomAtAnim(void)
{
    Anim *anim = zoomTarget;

    if (!anim)
        return DDERR_GENERIC;
    if (!SCENE_IsAdded(anim))
        return DDERR_GENERIC;
    return windraw_ZoomAt(anim->x + anim->width / 2, anim->y + anim->height / 2, zoomScale);
}

static int windraw_ZoomAtMouse(void)
{
    int x, y;

    EVENT_GetMousePosition(&x, &y);
    return windraw_ZoomAt(x, y, zoomScale);
}

static int windraw_ZoomAt(int x, int y, float scale)
{
    Surface *primary = WINDRAW_screen.primary;
    Surface *backBuffer = WINDRAW_screen.backBuffer;
    int screenWidth, screenHeight, width, height;
    Rect source;

    if (!DRAW_GetScreenSize(&screenWidth, &screenHeight) || !primary || !backBuffer)
        return DDERR_GENERIC;
    width = (int)(screenWidth / MAX(scale, 1.0f));
    height = (int)(screenHeight / MAX(scale, 1.0f));
    x = CLAMP(x, width / 2, screenWidth - width / 2);
    y = CLAMP(y, height / 2, screenHeight - height / 2);
    source.left = x - width / 2;
    source.top = y - height / 2;
    source.right = x + width / 2;
    source.bottom = y + height / 2;
    switch (WINDRAW_GetMode()) {
    case SCREEN_WINDOWED:
        return windraw_Zoom(primary, &WINDRAW_screen.clientRect, backBuffer, &source);
    case SCREEN_FULLSCREEN:
        return windraw_Zoom(primary, NULL, backBuffer, &source);
    }
    return DDERR_GENERIC;
}

static int windraw_Zoom(Surface *dest, Rect *destRect, Surface *source, Rect *sourceRect)
{
    DDBLTFX effects;
    HRESULT result;

    memset(&effects, 0, sizeof(effects));
    effects.dwSize = sizeof(effects);
    result = IDirectDrawSurface2_Blt(dest, (RECT *)destRect, source, (RECT *)sourceRect, DDBLT_WAIT, &effects);
    if (result < 0) {
        windraw_LogError(result);
        DEBUG_Warning("windraw_Zoom: IDirectDraw::Blt() failed");
    }
    return result;
}

static void windraw_LogError(int error)
{
    char *text;

    switch (error) {
    case DDERR_NOTINITIALIZED:
        text =
            "An attempt was made to call an interface method of a DirectDraw object created by CoCreateInstance before the object was initialized";
        break;
    case DDERR_GENERIC:
        text = "There is an undefined error condition";
        break;
    case DDERR_UNSUPPORTED:
        text = "The operation is not supported";
        break;
    case DDERR_OUTOFMEMORY:
        text = "DirectDraw does not have enough memory to perform the operation";
        break;
    case DDERR_ALREADYINITIALIZED:
        text = "The object has already been initialized";
        break;
    case DDERR_INVALIDPARAMS:
        text = "One or more of the parameters passed to the method are incorrect";
        break;
    case DDERR_CANNOTATTACHSURFACE:
        text = "A surface cannot be attached to another requested surface";
        break;
    case DDERR_CANNOTDETACHSURFACE:
        text = "A surface cannot be detached from another requested surface";
        break;
    case DDERR_CURRENTLYNOTAVAIL:
        text = "No support is currently available";
        break;
    case DDERR_EXCEPTION:
        text = "An exception was encountered while performing the requested operation";
        break;
    case DDERR_HEIGHTALIGN:
        text = "The height of the provided rectangle is not a multiple of the required alignment";
        break;
    case DDERR_INCOMPATIBLEPRIMARY:
        text = "The primary surface creation request does not match with the existing primary surface";
        break;
    case DDERR_INVALIDCAPS:
        text = "One or more of the capability bits passed to the callback function are incorrect";
        break;
    case DDERR_INVALIDCLIPLIST:
        text = "DirectDraw does not support the provided clip list";
        break;
    case DDERR_INVALIDMODE:
        text = "DirectDraw does not support the requested mode";
        break;
    case DDERR_INVALIDOBJECT:
        text = "DirectDraw received a pointer that was an invalid DirectDraw object";
        break;
    case DDERR_INVALIDPIXELFORMAT:
        text = "The pixel format was invalid as specified";
        break;
    case DDERR_INVALIDRECT:
        text = "The provided rectangle was invalid";
        break;
    case DDERR_LOCKEDSURFACES:
        text = "One or more surfaces are locked, causing the failure of the requested operation";
        break;
    case DDERR_NO3D:
        text = "No 3-D hardware or emulation is present";
        break;
    case DDERR_NOALPHAHW:
        text = "No alpha acceleration hardware is present or available, causing the failure of the requested operation";
        break;
    case DDERR_NOCLIPLIST:
        text = "No clip list is available";
        break;
    case DDERR_NOCOLORCONVHW:
        text = "The operation cannot be carried out because no color-conversion hardware is present or available";
        break;
    case DDERR_NOCOLORKEY:
        text = "The surface does not currently have a color key";
        break;
    case DDERR_NOCOOPERATIVELEVELSET:
        text = "A create function is called without the IDirectDraw4::SetCooperativeLevel method being called";
        break;
    case DDERR_NOCOLORKEYHW:
        text = "The operation cannot be carried out because there is no hardware support for the destination color key";
        break;
    case DDERR_COLORKEYNOTSET:
        text = "No source color key is specified for this operation";
        break;
    case DDERR_NODIRECTDRAWSUPPORT:
        text = "DirectDraw support is not possible with the current display driver";
        break;
    case DDERR_NOEXCLUSIVEMODE:
        text =
            "The operation requires the application to have exclusive mode, but the application does not have exclusive mode";
        break;
    case DDERR_NOFLIPHW:
        text = "Flipping visible surfaces is not supported";
        break;
    case DDERR_NOGDI:
        text = "No GDI is present";
        break;
    case DDERR_NOMIRRORHW:
        text = "The operation cannot be carried out because no mirroring hardware is present or available";
        break;
    case DDERR_NOOVERLAYHW:
        text = "The operation cannot be carried out because no overlay hardware is present or available";
        break;
    case DDERR_NORASTEROPHW:
        text =
            "The operation cannot be carried out because no appropriate raster operation hardware is present or available";
        break;
    case DDERR_NOROTATIONHW:
        text = "The operation cannot be carried out because no rotation hardware is present or available";
        break;
    case DDERR_NOSTRETCHHW:
        text = "The operation cannot be carried out because there is no hardware support for stretching";
        break;
    case DDERR_NOT4BITCOLOR:
        text =
            "The DirectDrawSurface object is not using a 4-bit color palette and the requested operation requires a 4-bit color palette";
        break;
    case DDERR_NOT4BITCOLORINDEX:
        text =
            "The DirectDrawSurface object is not using a 4-bit color index palette and the requested operation requires a 4-bit color index palette";
        break;
    case DDERR_NOT8BITCOLOR:
        text =
            "The DirectDrawSurface object is not using an 8-bit color palette and the requested operation requires an 8-bit color palette";
        break;
    case DDERR_NOTEXTUREHW:
        text = "The operation cannot be carried out because no texture-mapping hardware is present or available";
        break;
    case DDERR_NOTFOUND:
        text = "The requested item was not found";
        break;
    case DDERR_NOVSYNCHW:
        text =
            "The operation cannot be carried out because there is no hardware support for vertical blank synchronized operations";
        break;
    case DDERR_NOZBUFFERHW:
        text =
            "The operation to create a z-buffer in display memory or to perform a blit using a z-buffer cannot be carried out because there is no hardware support for z-buffers";
        break;
    case DDERR_NOZOVERLAYHW:
        text =
            "The overlay surfaces cannot be z-layered based on the z-order because the hardware does not support z-ordering of overlays";
        break;
    case DDERR_OUTOFCAPS:
        text = "The hardware needed for the requested operation has already been allocated";
        break;
    case DDERR_OUTOFVIDEOMEMORY:
        text = "DirectDraw does not have enough display memory to perform the operation";
        break;
    case DDERR_OVERLAYCANTCLIP:
        text = "The hardware does not support clipped overlays";
        break;
    case DDERR_OVERLAYCOLORKEYONLYONEACTIVE:
        text = "An attempt was made to have more than one color key active on an overlay";
        break;
    case DDERR_PALETTEBUSY:
        text = "Access to this palette is refused because the palette is locked by another thread";
        break;
    case DDERR_SURFACEALREADYATTACHED:
        text = "An attempt was made to attach a surface to another surface to which it is already attached";
        break;
    case DDERR_SURFACEALREADYDEPENDENT:
        text = "An attempt was made to make a surface a dependency of another surface to which it is already dependent";
        break;
    case DDERR_CANTLOCKSURFACE:
        text =
            "Access to this surface is refused because an attempt was made to lock the primary surface without DCI support";
        break;
    case DDERR_CLIPPERISUSINGHWND:
        text =
            "An attempt was made to set a clip list for a DirectDrawClipper object that is already monitoring a window handle";
        break;
    case DDERR_DIRECTDRAWALREADYCREATED:
        text = "A DirectDraw object representing this driver has already been created for this process";
        break;
    case DDERR_HWNDALREADYSET:
        text =
            "The DirectDraw cooperative level window handle has already been set. It cannot be reset while the process has surfaces or palettes created";
        break;
    case DDERR_HWNDSUBCLASSED:
        text =
            "DirectDraw is prevented from restoring state because the DirectDraw cooperative level window handle has been subclassed";
        break;
    case DDERR_INVALIDDIRECTDRAWGUID:
        text =
            "The globally unique identifier(GUID) passed to the DirectDrawCreate function is not a valid DirectDraw driver identifier";
        break;
    case DDERR_NOCLIPPERATTACHED:
        text = "No DirectDrawClipper object is attached to the surface object";
        break;
    case DDERR_NODIRECTDRAWHW:
        text = "Hardware-only DirectDraw object creation is not possible; the driver does not support any hardware";
        break;
    case DDERR_NOEMULATION:
        text = "Software emulation is not available";
        break;
    case DDERR_NOHWND:
        text =
            "Clipper notification requires a window handle, or no window handle has been previously set as the cooperative level window handle";
        break;
    case DDERR_NOPALETTEATTACHED:
        text = "No palette object is attached to this surface";
        break;
    case DDERR_PRIMARYSURFACEALREADYEXISTS:
        text = "This process has already created a primary surface";
        break;
    case DDERR_REGIONTOOSMALL:
        text = "The region passed to the IDirectDrawClipper::GetClipList method is too small";
        break;
    case DDERR_SURFACEBUSY:
        text = "Access to the surface is refused because the surface is locked by another thread";
        break;
    case DDERR_SURFACEISOBSCURED:
        text = "Access to the surface is refused because the surface is obscured";
        break;
    case DDERR_SURFACELOST:
        text =
            "Access to the surface is refused because the surface memory is gone. Call the IDirectDrawSurface4::Restore method on this surface to restore the memory associated with it";
        break;
    case DDERR_SURFACENOTATTACHED:
        text = "The requested surface is not attached";
        break;
    case DDERR_TOOBIGHEIGHT:
        text = "The height requested by DirectDraw is too large";
        break;
    case DDERR_TOOBIGSIZE:
        text =
            "The size requested by DirectDraw is too large. However, the individual height and width are valid sizes";
        break;
    case DDERR_TOOBIGWIDTH:
        text = "The width requested by DirectDraw is too large";
        break;
    case DDERR_UNSUPPORTEDFORMAT:
        text = "The FourCC format requested is not supported by DirectDraw";
        break;
    case DDERR_UNSUPPORTEDMASK:
        text = "The bitmask in the pixel format requested is not supported by DirectDraw";
        break;
    case DDERR_VERTICALBLANKINPROGRESS:
        text = "A vertical blank is in progress";
        break;
    case DDERR_WASSTILLDRAWING:
        text = "The previous blit operation that is transferring information to or from this surface is incomplete";
        break;
    case DDERR_XALIGN:
        text = "The provided rectangle was not horizontally aligned on a required boundary";
        break;
    case DDERR_NOPALETTEHW:
        text = "There is no hardware support for 16- or 256-color palettes";
        break;
    case DDERR_BLTFASTCANTCLIP:
        text =
            "A DirectDrawClipper object is attached to a source surface that has passed into a call to the IDirectDrawSurface2::BltFast method";
        break;
    case DDERR_CANTCREATEDC:
        text =
            "Windows can not create any more device contexts(DCs), or a DC was requested for a palette-indexed surface when the surface had no palette and the display mode was not palette-indexed(in this case DirectDraw cannot select a proper palette into the DC)";
        break;
    case DDERR_CANTDUPLICATE:
        text = "Primary and 3-D surfaces, or surfaces that are implicitly created, cannot be duplicated";
        break;
    case DDERR_DCALREADYCREATED:
        text =
            "A device context(DC) has already been returned for this surface. Only one DC can be retrieved for each surface";
        break;
    case DDERR_EXCLUSIVEMODEALREADYSET:
        text = "An attempt was made to set the cooperative level when it was already set to exclusive";
        break;
    case DDERR_IMPLICITLYCREATED:
        text = "The surface cannot be restored because it is an implicitly created surface";
        break;
    case DDERR_INVALIDPOSITION:
        text = "The position of the overlay on the destination is no longer legal";
        break;
    case DDERR_INVALIDSURFACETYPE:
        text = "The requested operation could not be performed because the surface was of the wrong type";
        break;
    case DDERR_NOBLTHW:
        text = "No blitter hardware is present";
        break;
    case DDERR_NODC:
        text = "No DC has ever been created for this surface";
        break;
    case DDERR_NODDROPSHW:
        text = "No DirectDraw raster operation(ROP) hardware is available";
        break;
    case DDERR_NOMIPMAPHW:
        text =
            "The operation cannot be carried out because no mipmap capable texture mapping hardware is present or available";
        break;
    case DDERR_NOOVERLAYDEST:
        text =
            "The IDirectDrawSurface4::GetOverlayPosition method is called on an overlay that the IDirectDrawSurface4::UpdateOverlay method has not been called on to establish a destination";
        break;
    case DDERR_NOTAOVERLAYSURFACE:
        text = "An overlay component is called for a non-overlay surface";
        break;
    case DDERR_NOTFLIPPABLE:
        text = "An attempt has been made to flip a surface that cannot be flipped";
        break;
    case DDERR_NOTLOCKED:
        text = "An attempt is made to unlock a surface that was not locked";
        break;
    case DDERR_NOTPALETTIZED:
        text = "The surface being used is not a palette-based surface";
        break;
    case DDERR_OVERLAYNOTVISIBLE:
        text = "The IDirectDrawSurface4::GetOverlayPosition method is called on a hidden overlay";
        break;
    case DDERR_UNSUPPORTEDMODE:
        text = "The display is currently in an unsupported mode";
        break;
    case DDERR_WRONGMODE:
        text = "This surface cannot be restored because it was created in a different mode";
        break;
    case DDERR_CANTPAGELOCK:
        text =
            "An attempt to page lock a surface failed. Page lock will not work on a display-memory surface or an emulated primary surface";
        break;
    case DDERR_NOTPAGELOCKED:
        text = "An attempt is made to page unlock a surface with no outstanding page locks";
        break;
    case DDERR_CANTPAGEUNLOCK:
        text =
            "An attempt to page unlock a surface failed. Page unlock will not work on a display-memory surface or an emulated primary surface";
        break;
    default:
        text = "No description exist for event";
        break;
    case DD_OK:
        text = "The request completed successfully";
        break;
    }
    DEBUG_Warning(text);
}
