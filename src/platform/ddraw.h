#pragma once

#include "platform/windows.h"

#define DDSD_CAPS 0x00000001
#define DDSD_HEIGHT 0x00000002
#define DDSD_WIDTH 0x00000004
#define DDSD_BACKBUFFERCOUNT 0x00000020

#define DDSCAPS_BACKBUFFER 0x00000004
#define DDSCAPS_COMPLEX 0x00000008
#define DDSCAPS_FLIP 0x00000010
#define DDSCAPS_OFFSCREENPLAIN 0x00000040
#define DDSCAPS_PRIMARYSURFACE 0x00000200
#define DDSCAPS_SYSTEMMEMORY 0x00000800
#define DDSCAPS_VIDEOMEMORY 0x00004000

#define DDSCL_FULLSCREEN 0x00000001
#define DDSCL_ALLOWREBOOT 0x00000002
#define DDSCL_NORMAL 0x00000008
#define DDSCL_EXCLUSIVE 0x00000010

#define DDBLT_COLORFILL 0x00000400
#define DDBLT_KEYSRC 0x00008000
#define DDBLT_WAIT 0x01000000
#define DDCKEY_SRCBLT 0x00000008
#define DDFLIP_WAIT 0x00000001
#define DDLOCK_WAIT 0x00000001

#define DDERR(code) ((HRESULT)(0x88760000 + (code)))
#define DD_OK 0
#define DDERR_ALREADYINITIALIZED DDERR(5)
#define DDERR_BLTFASTCANTCLIP DDERR(574)
#define DDERR_CANNOTATTACHSURFACE DDERR(10)
#define DDERR_CANNOTDETACHSURFACE DDERR(20)
#define DDERR_CANTCREATEDC DDERR(585)
#define DDERR_CANTDUPLICATE DDERR(583)
#define DDERR_CANTLOCKSURFACE DDERR(435)
#define DDERR_CANTPAGELOCK DDERR(640)
#define DDERR_CANTPAGEUNLOCK DDERR(660)
#define DDERR_CLIPPERISUSINGHWND DDERR(567)
#define DDERR_COLORKEYNOTSET DDERR(400)
#define DDERR_CURRENTLYNOTAVAIL DDERR(40)
#define DDERR_DCALREADYCREATED DDERR(620)
#define DDERR_DIRECTDRAWALREADYCREATED DDERR(562)
#define DDERR_EXCEPTION DDERR(55)
#define DDERR_EXCLUSIVEMODEALREADYSET DDERR(581)
#define DDERR_GENERIC ((HRESULT)0x80004005)
#define DDERR_HEIGHTALIGN DDERR(90)
#define DDERR_HWNDALREADYSET DDERR(571)
#define DDERR_HWNDSUBCLASSED DDERR(570)
#define DDERR_IMPLICITLYCREATED DDERR(588)
#define DDERR_INCOMPATIBLEPRIMARY DDERR(95)
#define DDERR_INVALIDCAPS DDERR(100)
#define DDERR_INVALIDCLIPLIST DDERR(110)
#define DDERR_INVALIDDIRECTDRAWGUID DDERR(561)
#define DDERR_INVALIDMODE DDERR(120)
#define DDERR_INVALIDOBJECT DDERR(130)
#define DDERR_INVALIDPARAMS ((HRESULT)0x80070057)
#define DDERR_INVALIDPIXELFORMAT DDERR(145)
#define DDERR_INVALIDPOSITION DDERR(579)
#define DDERR_INVALIDRECT DDERR(150)
#define DDERR_INVALIDSURFACETYPE DDERR(592)
#define DDERR_LOCKEDSURFACES DDERR(160)
#define DDERR_NO3D DDERR(170)
#define DDERR_NOALPHAHW DDERR(180)
#define DDERR_NOBLTHW DDERR(575)
#define DDERR_NOCLIPLIST DDERR(205)
#define DDERR_NOCLIPPERATTACHED DDERR(568)
#define DDERR_NOCOLORCONVHW DDERR(210)
#define DDERR_NOCOLORKEY DDERR(215)
#define DDERR_NOCOLORKEYHW DDERR(220)
#define DDERR_NOCOOPERATIVELEVELSET DDERR(212)
#define DDERR_NODC DDERR(586)
#define DDERR_NODDROPSHW DDERR(576)
#define DDERR_NODIRECTDRAWHW DDERR(563)
#define DDERR_NODIRECTDRAWSUPPORT DDERR(222)
#define DDERR_NOEMULATION DDERR(565)
#define DDERR_NOEXCLUSIVEMODE DDERR(225)
#define DDERR_NOFLIPHW DDERR(230)
#define DDERR_NOGDI DDERR(240)
#define DDERR_NOHWND DDERR(569)
#define DDERR_NOMIPMAPHW DDERR(591)
#define DDERR_NOMIRRORHW DDERR(250)
#define DDERR_NOOVERLAYDEST DDERR(578)
#define DDERR_NOOVERLAYHW DDERR(260)
#define DDERR_NOPALETTEATTACHED DDERR(572)
#define DDERR_NOPALETTEHW DDERR(573)
#define DDERR_NORASTEROPHW DDERR(280)
#define DDERR_NOROTATIONHW DDERR(290)
#define DDERR_NOSTRETCHHW DDERR(310)
#define DDERR_NOT4BITCOLOR DDERR(316)
#define DDERR_NOT4BITCOLORINDEX DDERR(317)
#define DDERR_NOT8BITCOLOR DDERR(320)
#define DDERR_NOTAOVERLAYSURFACE DDERR(580)
#define DDERR_NOTEXTUREHW DDERR(330)
#define DDERR_NOTFLIPPABLE DDERR(582)
#define DDERR_NOTFOUND DDERR(255)
#define DDERR_NOTINITIALIZED ((HRESULT)0x800401f0)
#define DDERR_NOTLOCKED DDERR(584)
#define DDERR_NOTPAGELOCKED DDERR(680)
#define DDERR_NOTPALETTIZED DDERR(589)
#define DDERR_NOVSYNCHW DDERR(335)
#define DDERR_NOZBUFFERHW DDERR(340)
#define DDERR_NOZOVERLAYHW DDERR(350)
#define DDERR_OUTOFCAPS DDERR(360)
#define DDERR_OUTOFMEMORY ((HRESULT)0x8007000e)
#define DDERR_OUTOFVIDEOMEMORY DDERR(380)
#define DDERR_OVERLAYCANTCLIP DDERR(382)
#define DDERR_OVERLAYCOLORKEYONLYONEACTIVE DDERR(384)
#define DDERR_OVERLAYNOTVISIBLE DDERR(577)
#define DDERR_PALETTEBUSY DDERR(387)
#define DDERR_PRIMARYSURFACEALREADYEXISTS DDERR(564)
#define DDERR_REGIONTOOSMALL DDERR(566)
#define DDERR_SURFACEALREADYATTACHED DDERR(410)
#define DDERR_SURFACEALREADYDEPENDENT DDERR(420)
#define DDERR_SURFACEBUSY DDERR(430)
#define DDERR_SURFACEISOBSCURED DDERR(440)
#define DDERR_SURFACELOST DDERR(450)
#define DDERR_SURFACENOTATTACHED DDERR(460)
#define DDERR_TOOBIGHEIGHT DDERR(470)
#define DDERR_TOOBIGSIZE DDERR(480)
#define DDERR_TOOBIGWIDTH DDERR(490)
#define DDERR_UNSUPPORTED ((HRESULT)0x80004001)
#define DDERR_UNSUPPORTEDFORMAT DDERR(510)
#define DDERR_UNSUPPORTEDMASK DDERR(520)
#define DDERR_UNSUPPORTEDMODE DDERR(590)
#define DDERR_VERTICALBLANKINPROGRESS DDERR(537)
#define DDERR_WASSTILLDRAWING DDERR(540)
#define DDERR_WRONGMODE DDERR(587)
#define DDERR_XALIGN DDERR(560)

typedef struct IDirectDraw2 IDirectDraw;
typedef struct IDirectDraw2 IDirectDraw2;
typedef struct IDirectDrawSurface2 IDirectDrawSurface;
typedef struct IDirectDrawSurface2 IDirectDrawSurface2;
typedef struct IDirectDrawClipper IDirectDrawClipper;

typedef struct {
    DWORD value;
} GUID;

#define IID_IDirectDraw2 PLATFORM_IID_IDirectDraw2
#define IID_IDirectDrawSurface2 PLATFORM_IID_IDirectDrawSurface2

extern const GUID IID_IDirectDraw2;
extern const GUID IID_IDirectDrawSurface2;

typedef struct {
    DWORD dwCaps;
} DDSCAPS;

typedef struct {
    DWORD dwColorSpaceLowValue;
    DWORD dwColorSpaceHighValue;
} DDCOLORKEY;

typedef struct {
    DWORD dwRGBBitCount;
    DWORD dwRBitMask;
    DWORD dwGBitMask;
    DWORD dwBBitMask;
} DDPIXELFORMAT;

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwHeight;
    DWORD dwWidth;
    LONG lPitch;
    DWORD dwBackBufferCount;
    void *lpSurface;
    DDPIXELFORMAT ddpfPixelFormat;
    DDSCAPS ddsCaps;
} DDSURFACEDESC;

typedef struct {
    DWORD dwSize;
    DWORD dwFillColor;
} DDBLTFX;

#define DirectDrawCreate PLATFORM_DirectDrawCreate

HRESULT DirectDrawCreate(const GUID *driver, IDirectDraw **device, void *outer);
HRESULT IDirectDraw_QueryInterface(IDirectDraw *device, const GUID *id, void **object);
ULONG IDirectDraw_Release(IDirectDraw *device);
ULONG IDirectDraw2_Release(IDirectDraw2 *device);
HRESULT IDirectDraw2_CreateClipper(IDirectDraw2 *device, DWORD flags, IDirectDrawClipper **clipper, void *outer);
HRESULT IDirectDraw2_CreateSurface(IDirectDraw2 *device, const DDSURFACEDESC *desc, IDirectDrawSurface **surface,
    void *outer);
HRESULT IDirectDraw2_FlipToGDISurface(IDirectDraw2 *device);
HRESULT IDirectDraw2_GetDisplayMode(IDirectDraw2 *device, DDSURFACEDESC *desc);
HRESULT IDirectDraw2_RestoreDisplayMode(IDirectDraw2 *device);
HRESULT IDirectDraw2_SetCooperativeLevel(IDirectDraw2 *device, HWND window, DWORD flags);
HRESULT IDirectDraw2_SetDisplayMode(IDirectDraw2 *device, DWORD width, DWORD height, DWORD depth, DWORD refreshRate,
    DWORD flags);

ULONG IDirectDrawClipper_Release(IDirectDrawClipper *clipper);
HRESULT IDirectDrawClipper_SetHWnd(IDirectDrawClipper *clipper, DWORD flags, HWND window);

HRESULT IDirectDrawSurface_QueryInterface(IDirectDrawSurface *surface, const GUID *id, void **object);
ULONG IDirectDrawSurface_Release(IDirectDrawSurface *surface);
ULONG IDirectDrawSurface2_AddRef(IDirectDrawSurface2 *surface);
ULONG IDirectDrawSurface2_Release(IDirectDrawSurface2 *surface);
HRESULT IDirectDrawSurface2_Blt(IDirectDrawSurface2 *dest, const RECT *destRect, IDirectDrawSurface2 *source,
    const RECT *sourceRect, DWORD flags, const DDBLTFX *effects);
HRESULT IDirectDrawSurface2_Flip(IDirectDrawSurface2 *surface, IDirectDrawSurface2 *target, DWORD flags);
HRESULT IDirectDrawSurface2_GetAttachedSurface(IDirectDrawSurface2 *surface, const DDSCAPS *caps,
    IDirectDrawSurface2 **attached);
HRESULT IDirectDrawSurface2_GetDC(IDirectDrawSurface2 *surface, HDC *context);
HRESULT IDirectDrawSurface2_GetSurfaceDesc(IDirectDrawSurface2 *surface, DDSURFACEDESC *desc);
HRESULT IDirectDrawSurface2_IsLost(IDirectDrawSurface2 *surface);
HRESULT IDirectDrawSurface2_Lock(IDirectDrawSurface2 *surface, const RECT *rect, DDSURFACEDESC *desc, DWORD flags,
    HANDLE event);
HRESULT IDirectDrawSurface2_ReleaseDC(IDirectDrawSurface2 *surface, HDC context);
HRESULT IDirectDrawSurface2_Restore(IDirectDrawSurface2 *surface);
HRESULT IDirectDrawSurface2_SetClipper(IDirectDrawSurface2 *surface, IDirectDrawClipper *clipper);
HRESULT IDirectDrawSurface2_SetColorKey(IDirectDrawSurface2 *surface, DWORD flags, const DDCOLORKEY *key);
HRESULT IDirectDrawSurface2_Unlock(IDirectDrawSurface2 *surface, void *pixels);
