/* The small part of the Win32 API that the upstream PC runtime calls, declared
 * for Android / Linux and implemented in shim.c on POSIX and SDL2.
 * Types have their Windows sizes (LONG and DWORD are 32 bits, WCHAR 16). */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define WINAPI
#define CALLBACK
#define TRUE 1
#define FALSE 0

typedef int BOOL;
typedef uint8_t BYTE;
typedef uint16_t WORD, WCHAR, *LPWORD, *LPWSTR;
typedef const uint16_t *LPCWSTR;
typedef uint32_t DWORD, UINT, COLORREF, *LPDWORD;
typedef int32_t LONG;
typedef uintptr_t ULONG_PTR, WPARAM;
typedef intptr_t LPARAM, LRESULT, LONG_PTR;
typedef char *LPSTR, *HPSTR;
typedef const char *LPCSTR;
typedef void *HANDLE, *HMODULE, *HINSTANCE, *HDC, *HGDIOBJ, *HBRUSH, *HICON, *HCURSOR, *HMENU;
typedef struct ShimWnd *HWND;
typedef struct ShimMmio *HMMIO;
typedef union { struct { DWORD LowPart; LONG HighPart; }; int64_t QuadPart; } LARGE_INTEGER;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define LOWORD(l) ((WORD)((uintptr_t)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((uintptr_t)(l) >> 16) & 0xffff))

typedef struct { LONG x, y; } POINT;
typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME, *LPSYSTEMTIME;
typedef struct {
    LONG Bias; WCHAR StandardName[32]; SYSTEMTIME StandardDate; LONG StandardBias;
    WCHAR DaylightName[32]; SYSTEMTIME DaylightDate; LONG DaylightBias;
} TIME_ZONE_INFORMATION, *LPTIME_ZONE_INFORMATION;
typedef struct {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
    DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
    char cFileName[260], cAlternateFileName[14];
} WIN32_FIND_DATAA;
_Static_assert(sizeof(WIN32_FIND_DATAA) == 320, "copied to guest memory as it is");
_Static_assert(sizeof(TIME_ZONE_INFORMATION) == 172, "written to guest memory as it is");

/* memory, faults, process */
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define PAGE_NOACCESS 1
#define PAGE_READWRITE 4
#define EXCEPTION_ACCESS_VIOLATION 0xc0000005u
#define EXCEPTION_CONTINUE_EXECUTION (-1)
#define EXCEPTION_CONTINUE_SEARCH 0
#define SEM_FAILCRITICALERRORS 1
#define SEM_NOGPFAULTERRORBOX 2
#define SEM_NOOPENFILEERRORBOX 0x8000
typedef struct { DWORD ExceptionCode; ULONG_PTR ExceptionInformation[15]; } EXCEPTION_RECORD;
typedef struct { uint64_t Rip; } CONTEXT;
typedef struct { EXCEPTION_RECORD *ExceptionRecord; CONTEXT *ContextRecord; } EXCEPTION_POINTERS;
typedef LONG (*PVECTORED_EXCEPTION_HANDLER)(EXCEPTION_POINTERS *);
void *VirtualAlloc(void *addr, size_t size, DWORD type, DWORD prot);
void *AddVectoredExceptionHandler(ULONG_PTR first, PVECTORED_EXCEPTION_HANDLER h);
HMODULE GetModuleHandleA(LPCSTR name);
DWORD GetModuleFileNameA(HMODULE m, LPSTR out, DWORD n);
UINT SetErrorMode(UINT mode);
void shim_exit(int code) __attribute__((noreturn));
#define exit shim_exit
DWORD GetLastError(void);
void Sleep(DWORD ms);
DWORD timeGetTime(void);
BOOL QueryPerformanceFrequency(LARGE_INTEGER *v);
BOOL QueryPerformanceCounter(LARGE_INTEGER *v);

/* files; backslash paths are accepted and matched without case */
#define FILE_SHARE_READ 1
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_TYPE_UNKNOWN 0
#define FILE_TYPE_DISK 1
#define FILE_TYPE_CHAR 2
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_INVALID_HANDLE 6
#define ERROR_NO_MORE_FILES 18
#define ERROR_FILE_EXISTS 80
#define INVALID_SET_FILE_POINTER 0xffffffffu
#define DRIVE_NO_ROOT_DIR 1
#define DRIVE_FIXED 3
#define DRIVE_CDROM 5
HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD share, void *sec, DWORD disp, DWORD flags, HANDLE templ);
BOOL ReadFile(HANDLE h, void *buf, DWORD n, DWORD *got, void *ov);
BOOL WriteFile(HANDLE h, const void *buf, DWORD n, DWORD *put, void *ov);
DWORD SetFilePointer(HANDLE h, LONG lo, LONG *hi, DWORD whence);
BOOL CloseHandle(HANDLE h);
HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *fd);
BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *fd);
BOOL FindClose(HANDLE h);
BOOL CreateDirectoryA(LPCSTR path, void *sec);
FILE *shim_fopen(const char *path, const char *mode);
#define fopen shim_fopen

/* strings and time */
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _strdup strdup
int MultiByteToWideChar(UINT cp, DWORD fl, LPCSTR s, int n, LPWSTR out, int cap);
int WideCharToMultiByte(UINT cp, DWORD fl, LPCWSTR s, int n, LPSTR out, int cap, LPCSTR def, BOOL *used);
int LCMapStringA(DWORD lc, DWORD fl, LPCSTR s, int n, LPSTR out, int cap);
int LCMapStringW(DWORD lc, DWORD fl, LPCWSTR s, int n, LPWSTR out, int cap);
int CompareStringA(DWORD lc, DWORD fl, LPCSTR a, int na, LPCSTR b, int nb);
int CompareStringW(DWORD lc, DWORD fl, LPCWSTR a, int na, LPCWSTR b, int nb);
BOOL GetStringTypeA(DWORD lc, DWORD type, LPCSTR s, int n, LPWORD out);
BOOL GetStringTypeW(DWORD type, LPCWSTR s, int n, LPWORD out);
DWORD GetTimeZoneInformation(LPTIME_ZONE_INFORMATION tz);
void GetSystemTime(LPSYSTEMTIME st);
BOOL SystemTimeToFileTime(const SYSTEMTIME *st, FILETIME *ft);
BOOL FileTimeToSystemTime(const FILETIME *ft, SYSTEMTIME *st);
BOOL FileTimeToLocalFileTime(const FILETIME *ft, FILETIME *out);

/* winmm */
#define MMSYSERR_NODRIVER 6
#define MMSYSERR_INVALHANDLE 5
HMMIO mmioOpenA(LPSTR name, void *info, DWORD flags);
UINT mmioClose(HMMIO h, UINT flags);
LONG mmioRead(HMMIO h, HPSTR buf, LONG n);
LONG mmioWrite(HMMIO h, const char *buf, LONG n);
LONG mmioSeek(HMMIO h, LONG off, int whence);

/* registry value types */
#define REG_SZ 1
#define REG_DWORD 4

/* window, messages (one SDL window) */
enum {
    WM_CREATE = 1, WM_DESTROY = 2, WM_SIZE = 5, WM_PAINT = 0xf, WM_CLOSE = 0x10, WM_QUIT = 0x12, WM_ERASEBKGND = 0x14,
    WM_ACTIVATEAPP = 0x1c, WM_SETCURSOR = 0x20, WM_KEYDOWN = 0x100, WM_KEYUP = 0x101, WM_CHAR = 0x102,
    WM_SYSKEYDOWN = 0x104, WM_SYSCHAR = 0x106, WM_COMMAND = 0x111, WM_MOUSEMOVE = 0x200, WM_LBUTTONDOWN = 0x201,
    WM_LBUTTONUP = 0x202, WM_RBUTTONDOWN = 0x204, WM_RBUTTONUP = 0x205, WM_MBUTTONDOWN = 0x207, WM_MBUTTONUP = 0x208,
    WM_ENTERMENULOOP = 0x211, WM_EXITMENULOOP = 0x212
};
#define VK_BACK 8
#define VK_RETURN 13
#define VK_ESCAPE 27
#define HTCLIENT 1
#define PM_REMOVE 1
#define QS_ALLINPUT 0x4ff
#define CS_VREDRAW 1
#define CS_HREDRAW 2
#define WS_OVERLAPPEDWINDOW 0xcf0000
#define CW_USEDEFAULT ((int)0x80000000)
#define GWL_STYLE (-16)
#define SW_SHOWNORMAL 1
#define SWP_NOMOVE 2
#define SWP_NOZORDER 4
#define SPI_GETWORKAREA 48
#define IDC_ARROW ((LPCSTR)32512)
#define MAKEINTRESOURCEA(i) ((LPCSTR)(uintptr_t)(i))
#define MB_ICONERROR 0x10
#define IDOK 1
typedef LRESULT (*WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct {
    UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance;
    HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCSTR lpszMenuName, lpszClassName;
} WNDCLASSA;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
typedef struct { HDC hdc; } PAINTSTRUCT;
WORD RegisterClassA(const WNDCLASSA *wc);
HWND CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, void *param);
BOOL ShowWindow(HWND h, int cmd);
BOOL SetForegroundWindow(HWND h);
BOOL SetWindowPos(HWND h, HWND after, int x, int y, int w, int hh, UINT fl);
LONG GetWindowLongA(HWND h, int i);
BOOL IsIconic(HWND h);
BOOL GetClientRect(HWND h, RECT *r);
BOOL AdjustWindowRect(RECT *r, DWORD style, BOOL menu);
BOOL InvalidateRect(HWND h, const RECT *r, BOOL erase);
BOOL SystemParametersInfoA(UINT act, UINT u, void *p, UINT win);
LRESULT DefWindowProcA(HWND h, UINT m, WPARAM wp, LPARAM lp);
BOOL PeekMessageA(MSG *m, HWND h, UINT lo, UINT hi, UINT remove);
BOOL TranslateMessage(const MSG *m);
LRESULT DispatchMessageA(const MSG *m);
DWORD MsgWaitForMultipleObjects(DWORD n, const HANDLE *h, BOOL all, DWORD ms, DWORD mask);
int MessageBoxA(HWND h, LPCSTR text, LPCSTR title, UINT type);
HICON LoadIconA(HINSTANCE i, LPCSTR n);
HCURSOR LoadCursorA(HINSTANCE i, LPCSTR n);
HCURSOR SetCursor(HCURSOR c);
BOOL GetCursorPos(POINT *p);
BOOL SetCursorPos(int x, int y);
HWND SetCapture(HWND h);
BOOL ReleaseCapture(void);
HMENU GetMenu(HWND h);

/* GDI: only the fallback presenter in window.c, never reached here */
#pragma pack(push, 1)
typedef struct { WORD bfType; DWORD bfSize; WORD r1, r2; DWORD bfOffBits; } BITMAPFILEHEADER;
#pragma pack(pop)
typedef struct {
    DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage;
    LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant;
} BITMAPINFOHEADER;
typedef struct { BYTE rgbBlue, rgbGreen, rgbRed, rgbReserved; } RGBQUAD;
typedef struct { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; } BITMAPINFO;
#define BI_RGB 0
#define DIB_RGB_COLORS 0
#define SRCCOPY 0xcc0020
#define COLORONCOLOR 3
#define BLACK_BRUSH 4
static inline HDC GetDC(HWND h) { (void)h; return NULL; }
static inline int ReleaseDC(HWND h, HDC d) { (void)h; (void)d; return 1; }
static inline HDC BeginPaint(HWND h, PAINTSTRUCT *p) { (void)h; p->hdc = NULL; return NULL; }
static inline BOOL EndPaint(HWND h, const PAINTSTRUCT *p) { (void)h; (void)p; return 1; }
static inline int SetStretchBltMode(HDC d, int m) { (void)d; (void)m; return 0; }
static inline int StretchDIBits(HDC d, int x, int y, int w, int h, int sx, int sy, int sw, int sh, const void *b, const BITMAPINFO *i, UINT u, DWORD r)
{ (void)d; (void)x; (void)y; (void)w; (void)h; (void)sx; (void)sy; (void)sw; (void)sh; (void)b; (void)i; (void)u; (void)r; return 0; }
static inline HGDIOBJ GetStockObject(int i) { (void)i; return NULL; }
static inline int FillRect(HDC d, const RECT *r, HBRUSH b) { (void)d; (void)r; (void)b; return 1; }
