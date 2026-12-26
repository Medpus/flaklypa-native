#pragma once

#include <stdint.h>

#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define INFINITE 0xffffffff
#define ERROR_SUCCESS 0
#define ERROR_ALREADY_EXISTS 183
#define STILL_ACTIVE 259

#undef WINAPI
#define CALLBACK
#define WINAPI
#define VOID void

#define LOWORD(value) ((WORD)((uintptr_t)(value) & 0xffff))
#define HIWORD(value) ((WORD)(((uintptr_t)(value) >> 16) & 0xffff))
#define MAKELONG(low, high) ((LONG)(((WORD)(low)) | ((DWORD)((WORD)(high))) << 16))
#define RGB(red, green, blue) ((COLORREF)((BYTE)(red) | ((WORD)((BYTE)(green)) << 8) | ((DWORD)(BYTE)(blue) << 16)))
#define GetRValue(color) ((BYTE)(color))
#define GetGValue(color) ((BYTE)((color) >> 8))
#define GetBValue(color) ((BYTE)((color) >> 16))
#define MAKEINTRESOURCE(number) ((LPSTR)(uintptr_t)(WORD)(number))

typedef int BOOL;
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef uint32_t UINT;
typedef uint32_t ULONG;
typedef int32_t LONG;
typedef int32_t HRESULT;
typedef uint16_t ATOM;
typedef uint32_t COLORREF;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
typedef uint32_t MMRESULT;
typedef BYTE *LPBYTE;
typedef DWORD *LPDWORD;
typedef void *LPVOID;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef void *HANDLE;
typedef void *HGDIOBJ;
typedef struct HINSTANCE__ *HINSTANCE;
typedef void *HGLOBAL;
typedef struct PLATFORM_Window *HWND;
typedef struct PLATFORM_Context *HDC;
typedef struct PLATFORM_Bitmap *HBITMAP;
typedef struct PLATFORM_Font *HFONT;
typedef struct PLATFORM_Brush *HBRUSH;
typedef struct PLATFORM_Pen *HPEN;
typedef struct PLATFORM_Cursor *HCURSOR;
typedef struct PLATFORM_Icon *HICON;
typedef struct PLATFORM_Key *HKEY;
typedef struct PLATFORM_Mutex *CRITICAL_SECTION;

typedef struct {
    LONG x;
    LONG y;
} POINT;

typedef struct {
    LONG cx;
    LONG cy;
} SIZE;

typedef struct {
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
} RECT;

typedef struct tagMSG {
    HWND hwnd;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    DWORD time;
    POINT pt;
} MSG;

typedef LRESULT (*WNDPROC)(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

typedef struct {
    UINT cbSize;
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCSTR lpszMenuName;
    LPCSTR lpszClassName;
    HICON hIconSm;
} WNDCLASSEX;

#define WM_DESTROY 0x0002
#define WM_MOVE 0x0003
#define WM_SIZE 0x0005
#define WM_ACTIVATE 0x0006
#define WM_CLOSE 0x0010
#define WM_QUIT 0x0012
#define WM_ACTIVATEAPP 0x001c
#define WM_SETCURSOR 0x0020
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_CHAR 0x0102
#define WM_SYSKEYDOWN 0x0104
#define WM_SYSCOMMAND 0x0112
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define WM_LBUTTONDBLCLK 0x0203
#define WM_RBUTTONDOWN 0x0204
#define WM_RBUTTONUP 0x0205
#define WM_RBUTTONDBLCLK 0x0206
#define WM_CAPTURECHANGED 0x0215
#define PM_NOREMOVE 0
#define PM_REMOVE 1
#define SC_SCREENSAVE 0xf140
#define SC_MONITORPOWER 0xf170
#define CS_VREDRAW 1
#define CS_HREDRAW 2
#define CS_DBLCLKS 8
#define WS_POPUP 0x80000000
#define WS_CAPTION 0x00c00000
#define WS_SYSMENU 0x00080000
#define WS_MINIMIZEBOX 0x00020000
#define WS_EX_TOPMOST 0x00000008
#define CW_USEDEFAULT ((int)0x80000000)
#define MK_LBUTTON 1
#define WA_INACTIVE 0
#define WA_ACTIVE 1
#define TIMERR_NOCANDO 97
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SM_CYCAPTION 4
#define SM_CXFIXEDFRAME 7
#define SM_CYFIXEDFRAME 8
#define SM_CYMENU 15
#define SM_CXSIZEFRAME 32
#define SM_CYSIZEFRAME 33

#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0d
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_ESCAPE 0x1b
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_INSERT 0x2d
#define VK_DELETE 0x2e
#define VK_NUMPAD0 0x60
#define VK_MULTIPLY 0x6a
#define VK_ADD 0x6b
#define VK_SUBTRACT 0x6d
#define VK_DECIMAL 0x6e
#define VK_DIVIDE 0x6f
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F3 0x72
#define VK_F4 0x73
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F10 0x79
#define VK_F11 0x7a
#define VK_F12 0x7b
#define VK_F24 0x87

#define IDC_ARROW ((LPCSTR)32512)
#define MB_OK 0
#define MB_OKCANCEL 1
#define MB_ICONHAND 0x10
#define MB_ICONQUESTION 0x20
#define MB_ICONEXCLAMATION 0x30
#define MB_ICONASTERISK 0x40
#define IDOK 1
#define IDCANCEL 2

#define ClientToScreen PLATFORM_ClientToScreen
#define CreateMutex PLATFORM_CreateMutex
#define CreateWindowEx PLATFORM_CreateWindowEx
#define DefWindowProc PLATFORM_DefWindowProc
#define DispatchMessage PLATFORM_DispatchMessage
#define GetAsyncKeyState PLATFORM_GetAsyncKeyState
#define GetClientRect PLATFORM_GetClientRect
#define GetLastError PLATFORM_GetLastError
#define GetMessage PLATFORM_GetMessage
#define GetSystemMetrics PLATFORM_GetSystemMetrics
#define LoadCursor PLATFORM_LoadCursor
#define LoadIcon PLATFORM_LoadIcon
#define MessageBeep PLATFORM_MessageBeep
#define MessageBox PLATFORM_MessageBox
#define MoveWindow PLATFORM_MoveWindow
#define OutputDebugString PLATFORM_OutputDebugString
#define PeekMessage PLATFORM_PeekMessage
#define PostMessage PLATFORM_PostMessage
#define PostQuitMessage PLATFORM_PostQuitMessage
#define RegisterClassEx PLATFORM_RegisterClassEx
#define ReleaseMutex PLATFORM_ReleaseMutex
#define SetCursor PLATFORM_SetCursor
#define SetWindowText PLATFORM_SetWindowText
#define ShowCursor PLATFORM_ShowCursor
#define ShowWindow PLATFORM_ShowWindow
#define TranslateMessage PLATFORM_TranslateMessage
#define WaitMessage PLATFORM_WaitMessage
#define WinMain PLATFORM_WinMain

BOOL ClientToScreen(HWND window, POINT *point);
HANDLE CreateMutex(void *security, BOOL owned, LPCSTR name);
HWND CreateWindowEx(DWORD extendedStyle, LPCSTR className, LPCSTR title, DWORD style, int x, int y, int width,
    int height, HWND parent, HANDLE menu, HINSTANCE instance, void *param);
LRESULT DefWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
LRESULT DispatchMessage(const MSG *message);
short GetAsyncKeyState(int key);
BOOL GetClientRect(HWND window, RECT *rect);
DWORD GetLastError(void);
BOOL GetMessage(MSG *message, HWND window, UINT first, UINT last);
int GetSystemMetrics(int index);
HCURSOR LoadCursor(HINSTANCE instance, LPCSTR name);
HICON LoadIcon(HINSTANCE instance, LPCSTR name);
BOOL MessageBeep(UINT type);
int MessageBox(HWND window, LPCSTR text, LPCSTR caption, UINT type);
BOOL MoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint);
void OutputDebugString(LPCSTR text);
BOOL PeekMessage(MSG *message, HWND window, UINT first, UINT last, UINT flags);
BOOL PostMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
void PostQuitMessage(int code);
ATOM RegisterClassEx(const WNDCLASSEX *windowClass);
BOOL ReleaseMutex(HANDLE mutex);
HCURSOR SetCursor(HCURSOR cursor);
BOOL SetWindowText(HWND window, LPCSTR text);
int ShowCursor(BOOL show);
BOOL ShowWindow(HWND window, int command);
BOOL TranslateMessage(const MSG *message);
BOOL WaitMessage(void);
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int showCommand);

#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
#define QS_ALLINPUT 0x00ff

typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID param);

#define CloseHandle PLATFORM_CloseHandle
#define CreateThread PLATFORM_CreateThread
#define DeleteCriticalSection PLATFORM_DeleteCriticalSection
#define EnterCriticalSection PLATFORM_EnterCriticalSection
#define GetExitCodeThread PLATFORM_GetExitCodeThread
#define InitializeCriticalSection PLATFORM_InitializeCriticalSection
#define LeaveCriticalSection PLATFORM_LeaveCriticalSection
#define MsgWaitForMultipleObjects PLATFORM_MsgWaitForMultipleObjects
#define Sleep PLATFORM_Sleep
#define TerminateThread PLATFORM_TerminateThread
#define timeBeginPeriod PLATFORM_timeBeginPeriod
#define timeEndPeriod PLATFORM_timeEndPeriod
#define timeGetTime PLATFORM_timeGetTime

BOOL CloseHandle(HANDLE handle);
HANDLE CreateThread(void *security, DWORD stackSize, LPTHREAD_START_ROUTINE start, LPVOID param, DWORD flags,
    DWORD *threadId);
void DeleteCriticalSection(CRITICAL_SECTION *section);
void EnterCriticalSection(CRITICAL_SECTION *section);
BOOL GetExitCodeThread(HANDLE thread, DWORD *code);
void InitializeCriticalSection(CRITICAL_SECTION *section);
void LeaveCriticalSection(CRITICAL_SECTION *section);
DWORD MsgWaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL waitAll, DWORD timeout, DWORD wakeMask);
void Sleep(DWORD milliseconds);
BOOL TerminateThread(HANDLE thread, DWORD code);
MMRESULT timeBeginPeriod(UINT period);
MMRESULT timeEndPeriod(UINT period);
DWORD timeGetTime(void);

#define HKEY_CURRENT_USER ((HKEY)(uintptr_t)0x80000001)
#define HKEY_LOCAL_MACHINE ((HKEY)(uintptr_t)0x80000002)
#define KEY_QUERY_VALUE 1
#define KEY_SET_VALUE 2
#define KEY_READ 0x20019
#define KEY_WRITE 0x20006
#define KEY_ALL_ACCESS 0xf003f
#define REG_SZ 1
#define REG_DWORD 4
#define REG_OPTION_NON_VOLATILE 0
#define REG_OPTION_VOLATILE 1

#define RegCloseKey PLATFORM_RegCloseKey
#define RegCreateKeyEx PLATFORM_RegCreateKeyEx
#define RegDeleteKey PLATFORM_RegDeleteKey
#define RegOpenKeyEx PLATFORM_RegOpenKeyEx
#define RegQueryValueEx PLATFORM_RegQueryValueEx
#define RegSetValueEx PLATFORM_RegSetValueEx

LONG RegCloseKey(HKEY key);
LONG RegCreateKeyEx(HKEY key, LPCSTR name, DWORD reserved, LPSTR className, DWORD options, DWORD access, void *security,
    HKEY *result, DWORD *disposition);
LONG RegDeleteKey(HKEY key, LPCSTR name);
LONG RegOpenKeyEx(HKEY key, LPCSTR name, DWORD options, DWORD access, HKEY *result);
LONG RegQueryValueEx(HKEY key, LPCSTR name, DWORD *reserved, DWORD *type, BYTE *data, DWORD *size);
LONG RegSetValueEx(HKEY key, LPCSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size);

#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define GENERIC_READ 0x80000000
#define OPEN_EXISTING 3
#define DRIVE_CDROM 5
#define SEM_FAILCRITICALERRORS 1
#define SEM_NOOPENFILEERRORBOX 0x8000

typedef struct {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

typedef struct {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    char cFileName[MAX_PATH];
    char cAlternateFileName[14];
} WIN32_FIND_DATA;

#define CreateFile PLATFORM_CreateFile
#define FindClose PLATFORM_FindClose
#define FindFirstFile PLATFORM_FindFirstFile
#define FindNextFile PLATFORM_FindNextFile
#define GetDriveType PLATFORM_GetDriveType
#define GetLogicalDrives PLATFORM_GetLogicalDrives
#define GetVolumeInformation PLATFORM_GetVolumeInformation
#define SetErrorMode PLATFORM_SetErrorMode

HANDLE CreateFile(LPCSTR name, DWORD access, DWORD share, void *security, DWORD disposition, DWORD flags,
    HANDLE template);
BOOL FindClose(HANDLE find);
HANDLE FindFirstFile(LPCSTR pattern, WIN32_FIND_DATA *data);
BOOL FindNextFile(HANDLE find, WIN32_FIND_DATA *data);
UINT GetDriveType(LPCSTR root);
DWORD GetLogicalDrives(void);
BOOL GetVolumeInformation(LPCSTR root, LPSTR name, DWORD nameSize, DWORD *serial, DWORD *maxLength, DWORD *flags,
    LPSTR fileSystem, DWORD fileSystemSize);
UINT SetErrorMode(UINT mode);

#define SRCCOPY 0x00cc0020
#define TRANSPARENT 1
#define OPAQUE 2
#define BLACKONWHITE 1
#define WHITEONBLACK 2
#define COLORONCOLOR 3
#define HALFTONE 4
#define WHITE_BRUSH 0
#define BLACK_BRUSH 4
#define NULL_BRUSH 5
#define WHITE_PEN 6
#define BLACK_PEN 7
#define NULL_PEN 8
#define BI_RGB 0
#define BI_RLE8 1
#define BI_BITFIELDS 3
#define DIB_RGB_COLORS 0
#define GM_COMPATIBLE 1
#define GM_ADVANCED 2
#define MWT_IDENTITY 1
#define MWT_LEFTMULTIPLY 2
#define MWT_RIGHTMULTIPLY 3
#define MM_TEXT 1
#define MM_ISOTROPIC 7
#define MM_ANISOTROPIC 8
#define HORZSIZE 4
#define VERTSIZE 6
#define HORZRES 8
#define VERTRES 10
#define LOGPIXELSX 88
#define LOGPIXELSY 90
#define PHYSICALWIDTH 110
#define PHYSICALHEIGHT 111
#define PHYSICALOFFSETX 112
#define PHYSICALOFFSETY 113
#define FW_DONTCARE 0
#define FW_NORMAL 400
#define FW_BOLD 700
#define ANSI_CHARSET 0
#define DEFAULT_CHARSET 1
#define OUT_DEFAULT_PRECIS 0
#define OUT_TT_PRECIS 4
#define CLIP_DEFAULT_PRECIS 0
#define CLIP_LH_ANGLES 0x10
#define DEFAULT_QUALITY 0
#define ANTIALIASED_QUALITY 4
#define DEFAULT_PITCH 0
#define FF_DONTCARE 0
#define LF_FACESIZE 32
#define RASTER_FONTTYPE 1
#define DEVICE_FONTTYPE 2
#define TRUETYPE_FONTTYPE 4
#define SPI_GETFONTSMOOTHING 0x4a
#define SPI_SETFONTSMOOTHING 0x4b

typedef struct {
    LONG lfHeight;
    LONG lfWidth;
    LONG lfEscapement;
    LONG lfOrientation;
    LONG lfWeight;
    BYTE lfItalic;
    BYTE lfUnderline;
    BYTE lfStrikeOut;
    BYTE lfCharSet;
    BYTE lfOutPrecision;
    BYTE lfClipPrecision;
    BYTE lfQuality;
    BYTE lfPitchAndFamily;
    char lfFaceName[LF_FACESIZE];
} LOGFONT;

typedef struct {
    LONG tmHeight;
    LONG tmAscent;
    LONG tmDescent;
    LONG tmInternalLeading;
    LONG tmExternalLeading;
    LONG tmAveCharWidth;
    LONG tmMaxCharWidth;
    LONG tmWeight;
    LONG tmOverhang;
    LONG tmDigitizedAspectX;
    LONG tmDigitizedAspectY;
    BYTE tmFirstChar;
    BYTE tmLastChar;
    BYTE tmDefaultChar;
    BYTE tmBreakChar;
    BYTE tmItalic;
    BYTE tmUnderlined;
    BYTE tmStruckOut;
    BYTE tmPitchAndFamily;
    BYTE tmCharSet;
} TEXTMETRIC;

typedef struct {
    float eM11;
    float eM12;
    float eM21;
    float eM22;
    float eDx;
    float eDy;
} XFORM;

typedef struct {
    LONG bmType;
    LONG bmWidth;
    LONG bmHeight;
    LONG bmWidthBytes;
    WORD bmPlanes;
    WORD bmBitsPixel;
    LPVOID bmBits;
} BITMAP;

typedef struct {
    BYTE rgbBlue;
    BYTE rgbGreen;
    BYTE rgbRed;
    BYTE rgbReserved;
} RGBQUAD;

typedef struct {
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER;

typedef struct {
    BITMAPINFOHEADER bmiHeader;
    RGBQUAD bmiColors[1];
} BITMAPINFO;

#pragma pack(push, 2)
typedef struct {
    WORD bfType;
    DWORD bfSize;
    WORD bfReserved1;
    WORD bfReserved2;
    DWORD bfOffBits;
} BITMAPFILEHEADER;
#pragma pack(pop)

typedef int (*FONTENUMPROC)(const LOGFONT *font, const TEXTMETRIC *metric, DWORD type, LPARAM param);

#define BitBlt PLATFORM_BitBlt
#define CreateCompatibleDC PLATFORM_CreateCompatibleDC
#define CreateDIBSection PLATFORM_CreateDIBSection
#define CreateFontIndirect PLATFORM_CreateFontIndirect
#define CreateSolidBrush PLATFORM_CreateSolidBrush
#define DPtoLP PLATFORM_DPtoLP
#define DeleteDC PLATFORM_DeleteDC
#define DeleteObject PLATFORM_DeleteObject
#define Ellipse PLATFORM_Ellipse
#define EnumFontFamilies PLATFORM_EnumFontFamilies
#define GetDeviceCaps PLATFORM_GetDeviceCaps
#define GetObject PLATFORM_GetObject
#define GetPixel PLATFORM_GetPixel
#define GetStockObject PLATFORM_GetStockObject
#define GetTextExtentPoint32 PLATFORM_GetTextExtentPoint32
#define ModifyWorldTransform PLATFORM_ModifyWorldTransform
#define Polygon PLATFORM_Polygon
#define Rectangle PLATFORM_Rectangle
#define RestoreDC PLATFORM_RestoreDC
#define SaveDC PLATFORM_SaveDC
#define SelectObject PLATFORM_SelectObject
#define SetBkMode PLATFORM_SetBkMode
#define SetDIBits PLATFORM_SetDIBits
#define SetGraphicsMode PLATFORM_SetGraphicsMode
#define SetMapMode PLATFORM_SetMapMode
#define SetPixel PLATFORM_SetPixel
#define SetStretchBltMode PLATFORM_SetStretchBltMode
#define SetTextColor PLATFORM_SetTextColor
#define SetViewportExtEx PLATFORM_SetViewportExtEx
#define SetViewportOrgEx PLATFORM_SetViewportOrgEx
#define SetWindowExtEx PLATFORM_SetWindowExtEx
#define SetWindowOrgEx PLATFORM_SetWindowOrgEx
#define StretchBlt PLATFORM_StretchBlt
#define SystemParametersInfo PLATFORM_SystemParametersInfo
#define TextOut PLATFORM_TextOut

BOOL BitBlt(HDC dest, int x, int y, int width, int height, HDC source, int sourceX, int sourceY, DWORD operation);
HDC CreateCompatibleDC(HDC context);
HBITMAP CreateDIBSection(HDC context, const BITMAPINFO *info, UINT usage, void **bits, HANDLE section, DWORD offset);
HFONT CreateFontIndirect(const LOGFONT *font);
HBRUSH CreateSolidBrush(COLORREF color);
BOOL DPtoLP(HDC context, POINT *points, int count);
BOOL DeleteDC(HDC context);
BOOL DeleteObject(HGDIOBJ object);
BOOL Ellipse(HDC context, int left, int top, int right, int bottom);
int EnumFontFamilies(HDC context, LPCSTR family, FONTENUMPROC callback, LPARAM param);
int GetDeviceCaps(HDC context, int index);
int GetObject(HGDIOBJ object, int size, void *buffer);
COLORREF GetPixel(HDC context, int x, int y);
HGDIOBJ GetStockObject(int index);
BOOL GetTextExtentPoint32(HDC context, LPCSTR text, int length, SIZE *size);
BOOL ModifyWorldTransform(HDC context, const XFORM *transform, DWORD mode);
BOOL Polygon(HDC context, const POINT *points, int count);
BOOL Rectangle(HDC context, int left, int top, int right, int bottom);
BOOL RestoreDC(HDC context, int state);
int SaveDC(HDC context);
HGDIOBJ SelectObject(HDC context, HGDIOBJ object);
int SetBkMode(HDC context, int mode);
int SetDIBits(HDC context, HBITMAP bitmap, UINT start, UINT lines, const void *bits, const BITMAPINFO *info,
    UINT usage);
int SetGraphicsMode(HDC context, int mode);
int SetMapMode(HDC context, int mode);
COLORREF SetPixel(HDC context, int x, int y, COLORREF color);
int SetStretchBltMode(HDC context, int mode);
COLORREF SetTextColor(HDC context, COLORREF color);
BOOL SetViewportExtEx(HDC context, int width, int height, SIZE *previous);
BOOL SetViewportOrgEx(HDC context, int x, int y, POINT *previous);
BOOL SetWindowExtEx(HDC context, int width, int height, SIZE *previous);
BOOL SetWindowOrgEx(HDC context, int x, int y, POINT *previous);
BOOL StretchBlt(HDC dest, int x, int y, int width, int height, HDC source, int sourceX, int sourceY, int sourceWidth,
    int sourceHeight, DWORD operation);
BOOL SystemParametersInfo(UINT action, UINT param, void *data, UINT flags);
BOOL TextOut(HDC context, int x, int y, LPCSTR text, int length);

#define JOYERR_NOERROR 0
#define JOYSTICKID1 0
#define JOY_BUTTON1 1
#define JOY_BUTTON2 2
#define JOY_BUTTON3 4
#define JOY_BUTTON4 8

typedef struct {
    UINT wXpos;
    UINT wYpos;
    UINT wZpos;
    UINT wButtons;
} JOYINFO;

#define joyGetNumDevs PLATFORM_joyGetNumDevs
#define joyGetPos PLATFORM_joyGetPos
#define joySetThreshold PLATFORM_joySetThreshold

UINT joyGetNumDevs(void);
MMRESULT joyGetPos(UINT joystick, JOYINFO *info);
MMRESULT joySetThreshold(UINT joystick, UINT threshold);

#define PSD_RETURNDEFAULT 0x00000400
#define SP_ERROR (-1)
#define CCHDEVICENAME 32
#define DM_ORIENTATION 0x00000001
#define DM_PAPERSIZE 0x00000002
#define DM_PAPERLENGTH 0x00000004
#define DM_PAPERWIDTH 0x00000008
#define DM_SCALE 0x00000010
#define DM_COPIES 0x00000100
#define DM_DEFAULTSOURCE 0x00000200
#define DM_PRINTQUALITY 0x00000400
#define DM_COLOR 0x00000800
#define DM_DUPLEX 0x00001000
#define DM_YRESOLUTION 0x00002000
#define DM_TTOPTION 0x00004000
#define DM_COLLATE 0x00008000
#define DMORIENT_PORTRAIT 1
#define DMORIENT_LANDSCAPE 2
#define DMPAPER_LETTER 1
#define DMPAPER_LETTERSMALL 2
#define DMPAPER_TABLOID 3
#define DMPAPER_LEDGER 4
#define DMPAPER_LEGAL 5
#define DMPAPER_STATEMENT 6
#define DMPAPER_EXECUTIVE 7
#define DMPAPER_A3 8
#define DMPAPER_A4 9
#define DMPAPER_A4SMALL 10
#define DMPAPER_A5 11
#define DMPAPER_B4 12
#define DMPAPER_B5 13
#define DMPAPER_FOLIO 14
#define DMPAPER_QUARTO 15
#define DMPAPER_10X14 16
#define DMPAPER_11X17 17
#define DMPAPER_NOTE 18
#define DMPAPER_ENV_9 19
#define DMPAPER_ENV_10 20
#define DMPAPER_ENV_11 21
#define DMPAPER_ENV_12 22
#define DMPAPER_ENV_14 23
#define DMPAPER_CSHEET 24
#define DMPAPER_DSHEET 25
#define DMPAPER_ESHEET 26
#define DMPAPER_ENV_DL 27
#define DMPAPER_ENV_C5 28
#define DMPAPER_ENV_C3 29
#define DMPAPER_ENV_C4 30
#define DMPAPER_ENV_C6 31
#define DMPAPER_ENV_C65 32
#define DMPAPER_ENV_B4 33
#define DMPAPER_ENV_B5 34
#define DMPAPER_ENV_B6 35
#define DMPAPER_ENV_ITALY 36
#define DMPAPER_ENV_MONARCH 37
#define DMPAPER_ENV_PERSONAL 38
#define DMPAPER_FANFOLD_US 39
#define DMPAPER_FANFOLD_STD_GERMAN 40
#define DMPAPER_FANFOLD_LGL_GERMAN 41
#define DMBIN_ONLYONE 1
#define DMBIN_LOWER 2
#define DMBIN_MIDDLE 3
#define DMBIN_MANUAL 4
#define DMBIN_ENVELOPE 5
#define DMBIN_ENVMANUAL 6
#define DMBIN_AUTO 7
#define DMBIN_TRACTOR 8
#define DMBIN_SMALLFMT 9
#define DMBIN_LARGEFMT 10
#define DMBIN_LARGECAPACITY 11
#define DMBIN_CASSETTE 14
#define DMBIN_FORMSOURCE 15
#define DMRES_DRAFT (-1)
#define DMRES_LOW (-2)
#define DMRES_MEDIUM (-3)
#define DMRES_HIGH (-4)
#define DMCOLOR_COLOR 2
#define DMDUP_SIMPLEX 1
#define DMDUP_VERTICAL 2
#define DMDUP_HORIZONTAL 3
#define DMTT_BITMAP 1
#define DMTT_DOWNLOAD 2
#define DMTT_SUBDEV 3
#define DMCOLLATE_TRUE 1

typedef struct {
    DWORD lStructSize;
    HWND hwndOwner;
    HGLOBAL hDevMode;
    HGLOBAL hDevNames;
    DWORD Flags;
    POINT ptPaperSize;
    RECT rtMinMargin;
    RECT rtMargin;
    HINSTANCE hInstance;
    LPARAM lCustData;
    void *lpfnPageSetupHook;
    void *lpfnPagePaintHook;
    LPCSTR lpPageSetupTemplateName;
    HGLOBAL hPageSetupTemplate;
} PAGESETUPDLG;

typedef struct {
    WORD wDriverOffset;
    WORD wDeviceOffset;
    WORD wOutputOffset;
    WORD wDefault;
} DEVNAMES;

typedef struct {
    BYTE dmDeviceName[CCHDEVICENAME];
    WORD dmSpecVersion;
    WORD dmDriverVersion;
    WORD dmSize;
    WORD dmDriverExtra;
    DWORD dmFields;
    short dmOrientation;
    short dmPaperSize;
    short dmPaperLength;
    short dmPaperWidth;
    short dmScale;
    short dmCopies;
    short dmDefaultSource;
    short dmPrintQuality;
    short dmColor;
    short dmDuplex;
    short dmYResolution;
    short dmTTOption;
    short dmCollate;
} DEVMODE;

typedef struct {
    int cbSize;
    LPCSTR lpszDocName;
    LPCSTR lpszOutput;
    LPCSTR lpszDatatype;
    DWORD fwType;
} DOCINFO;

#define CreateDC PLATFORM_CreateDC
#define EndDoc PLATFORM_EndDoc
#define EndPage PLATFORM_EndPage
#define GlobalLock PLATFORM_GlobalLock
#define GlobalUnlock PLATFORM_GlobalUnlock
#define PageSetupDlg PLATFORM_PageSetupDlg
#define StartDoc PLATFORM_StartDoc
#define StartPage PLATFORM_StartPage

HDC CreateDC(LPCSTR driver, LPCSTR device, LPCSTR output, const DEVMODE *mode);
int EndDoc(HDC context);
int EndPage(HDC context);
LPVOID GlobalLock(HGLOBAL memory);
BOOL GlobalUnlock(HGLOBAL memory);
BOOL PageSetupDlg(PAGESETUPDLG *dialog);
int StartDoc(HDC context, const DOCINFO *document);
int StartPage(HDC context);
