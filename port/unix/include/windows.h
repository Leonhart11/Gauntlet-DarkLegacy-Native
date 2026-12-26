/* The Windows functions the PC port uses, for Linux and Mac: just those, on top of SDL2 and the C library (win_*.c in
 * port/unix). The game's code and port/host, port/sdk are the same files on every system. Types keep their Windows sizes
 * (LONG and DWORD have 32 bits) except wchar_t, which is this system's own. */
#ifndef UNIX_WINDOWS_H
#define UNIX_WINDOWS_H
#include "unix_prelude.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <wchar.h>
#ifdef __cplusplus
extern "C" {
#endif
#ifndef _WIN64
#define _WIN64 1            /* pointers of 8 bytes: what the port's own files ask it for */
#endif
#define WINAPI
#define CALLBACK
#define APIENTRY
#define TRUE 1
#define FALSE 0
#define MAX_PATH 1024       /* long enough for a Linux home folder; not a promise of the system */
#define INFINITE 0xFFFFFFFFu
#define far
#define near

typedef int BOOL, INT, LONG, HRESULT;
typedef unsigned int UINT, DWORD, ULONG, COLORREF;
typedef unsigned char BYTE;
typedef unsigned short WORD, ATOM;
typedef short SHORT;
typedef char CHAR;
typedef wchar_t WCHAR;
typedef long long LONGLONG;
typedef unsigned long long DWORD64, ULONGLONG;
typedef intptr_t LONG_PTR, LPARAM, LRESULT, INT_PTR;
typedef uintptr_t ULONG_PTR, DWORD_PTR, WPARAM, UINT_PTR;
typedef size_t SIZE_T;
typedef void *HANDLE, *HMODULE, *HINSTANCE, *HGDIOBJ, *HMENU, *HGLOBAL, *PVOID, *LPVOID, *HGLRC, *HICON, *HBRUSH;
typedef struct UnixWindow* HWND;
typedef struct UnixDC* HDC;
typedef struct UnixBitmap* HBITMAP;
typedef struct UnixFont* HFONT;
typedef struct UnixCursor* HCURSOR;
typedef struct UnixMonitor* HMONITOR;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef wchar_t* LPWSTR;
typedef const wchar_t* LPCWSTR;
typedef DWORD* LPDWORD;
typedef void* (*FARPROC)(void);
typedef struct { DWORD Data1; WORD Data2, Data3; BYTE Data4[8]; } GUID;
typedef union { struct { DWORD LowPart; LONG HighPart; } u; LONGLONG QuadPart; } LARGE_INTEGER;
typedef struct { LONG left, top, right, bottom; } RECT, *LPRECT;
typedef struct { LONG x, y; } POINT, *LPPOINT;
typedef struct { LONG cx, cy; } SIZE;

#define LOWORD(x) ((WORD)((uintptr_t)(x) & 0xFFFF))
#define HIWORD(x) ((WORD)(((uintptr_t)(x) >> 16) & 0xFFFF))
#define MAKELPARAM(l, h) ((LPARAM)(DWORD)((WORD)(l) | (DWORD)(WORD)(h) << 16))
#define RGB(r, g, b) ((COLORREF)((r) | (g) << 8 | (b) << 16))
#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define FAILED(hr) ((HRESULT)(hr) < 0)
#define S_OK 0
#define E_FAIL ((HRESULT)0x80004005)
#define NO_ERROR 0

/* ---- the program, time, errors ---- */
HANDLE GetCurrentProcess(void);
DWORD GetCurrentProcessId(void);
HANDLE GetCurrentThread(void);
HMODULE GetModuleHandleA(LPCSTR name);
DWORD GetModuleFileNameA(HMODULE m, LPSTR out, DWORD size);     /* with '\\' between folders, as the callers expect */
DWORD GetModuleFileNameW(HMODULE m, LPWSTR out, DWORD size);
HMODULE LoadLibraryA(LPCSTR name);
FARPROC GetProcAddress(HMODULE m, LPCSTR name);
LPSTR GetCommandLineA(void);
LPWSTR GetCommandLineW(void);
void ExitProcess(UINT code) __attribute__((noreturn));
void Sleep(DWORD ms);
DWORD GetTickCount(void);
BOOL QueryPerformanceCounter(LARGE_INTEGER* t);
BOOL QueryPerformanceFrequency(LARGE_INTEGER* t);
DWORD GetLastError(void);
#define SEM_FAILCRITICALERRORS 1
UINT SetErrorMode(UINT mode);
#define MB_OK 0
#define MB_ICONERROR 0x10
#define MB_SETFOREGROUND 0x10000
#define MB_TOPMOST 0x40000
int MessageBoxA(HWND w, LPCSTR text, LPCSTR title, UINT type);
int GetTimeFormatA(DWORD locale, DWORD flags, const void* time, LPCSTR format, LPSTR out, int size);
int wsprintfA(LPSTR out, LPCSTR fmt, ...);
int _wtoi(const wchar_t* s);

/* ---- threads and locks ---- */
typedef struct { void* made; long long room[11]; } CRITICAL_SECTION;
typedef struct { void* made; long long room[8]; } CONDITION_VARIABLE;
typedef struct { void* made; } SRWLOCK;
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);
#define CREATE_SUSPENDED 4
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define DUPLICATE_SAME_ACCESS 2
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
void InitializeCriticalSection(CRITICAL_SECTION* c);
void DeleteCriticalSection(CRITICAL_SECTION* c);
void EnterCriticalSection(CRITICAL_SECTION* c);
void LeaveCriticalSection(CRITICAL_SECTION* c);
void InitializeConditionVariable(CONDITION_VARIABLE* c);
BOOL SleepConditionVariableCS(CONDITION_VARIABLE* c, CRITICAL_SECTION* s, DWORD ms);
void WakeAllConditionVariable(CONDITION_VARIABLE* c);
#define FILE_MAP_ALL_ACCESS 0xF001F
HANDLE OpenFileMappingA(DWORD access, BOOL inherit, LPCSTR name);
LPVOID MapViewOfFile(HANDLE h, DWORD access, DWORD high, DWORD low, SIZE_T bytes);
HANDLE CreateThread(void* attr, SIZE_T stack, LPTHREAD_START_ROUTINE f, LPVOID arg, DWORD flags, LPDWORD id);
DWORD ResumeThread(HANDLE t);
DWORD SuspendThread(HANDLE t);          /* only takes down where the thread is, for GetThreadContext */
BOOL SetThreadPriority(HANDLE t, int p);
HANDLE CreateEventA(void* attr, BOOL manual, BOOL set, LPCSTR name);
BOOL SetEvent(HANDLE e);
DWORD WaitForSingleObject(HANDLE h, DWORD ms);
BOOL CloseHandle(HANDLE h);
BOOL DuplicateHandle(HANDLE from, HANDLE h, HANDLE to, HANDLE* out, DWORD access, BOOL inherit, DWORD options);
#define InterlockedIncrement(p) __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST)
#define InterlockedDecrement(p) __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST)
#define InterlockedExchange(p, v) __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST)
#define InterlockedCompareExchange(p, v, old) __sync_val_compare_and_swap(p, old, v)
#define InterlockedCompareExchangePointer(p, v, old) __sync_val_compare_and_swap(p, (PVOID)(old), (PVOID)(v))

/* ---- where a crash or a hang happened: the callers are followed through the frame pointers ---- */
typedef struct { DWORD ContextFlags; DWORD64 Rip, Rbp, Rsp; } CONTEXT;
typedef struct { DWORD ExceptionCode; ULONG_PTR ExceptionInformation[2]; } EXCEPTION_RECORD;
typedef struct { EXCEPTION_RECORD* ExceptionRecord; CONTEXT* ContextRecord; } EXCEPTION_POINTERS;
typedef LONG (*LPTOP_LEVEL_EXCEPTION_FILTER)(EXCEPTION_POINTERS*);
typedef void* PRUNTIME_FUNCTION;
#define CONTEXT_FULL 0
#define UNW_FLAG_NHANDLER 0
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005u
#define EXCEPTION_EXECUTE_HANDLER 1
LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f);
BOOL GetThreadContext(HANDLE t, CONTEXT* c);
WORD RtlCaptureStackBackTrace(DWORD skip, DWORD count, PVOID* out, DWORD* hash);
PRUNTIME_FUNCTION RtlLookupFunctionEntry(DWORD64 pc, DWORD64* image, void* table);
void* RtlVirtualUnwind(DWORD kind, DWORD64 image, DWORD64 pc, PRUNTIME_FUNCTION f, CONTEXT* c, PVOID* data, DWORD64* frame, void* more);
BOOL IsBadReadPtr(const void* p, UINT_PTR size);
/* host.c asks the program's own header how long its code is. An ELF or Mach-O file has no such header: "zero" is a byte that is
 * always 0 in the file's first 16, so e_lfanew leads to a small stand-in (win_core.c) */
typedef struct { char id[12], zero; } IMAGE_DOS_HEADER;
typedef struct { struct { DWORD SizeOfCode; } OptionalHeader; } IMAGE_NT_HEADERS;
LONG_PTR unix_header_offset(void);
#define e_lfanew zero + unix_header_offset()

/* ---- files, settings files, text ---- */
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL 0x80
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_WRITE_THROUGH 8
typedef struct { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct { DWORD dwFileAttributes; DWORD nFileSizeHigh, nFileSizeLow; FILETIME ftLastWriteTime; char cFileName[MAX_PATH]; } WIN32_FIND_DATAA;
typedef struct { DWORD dwFileAttributes; DWORD nFileSizeHigh, nFileSizeLow; FILETIME ftLastWriteTime; wchar_t cFileName[MAX_PATH]; } WIN32_FIND_DATAW;
DWORD GetFileAttributesA(LPCSTR path);
BOOL CreateDirectoryA(LPCSTR path, void* attr);
BOOL DeleteFileA(LPCSTR path);
BOOL MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags);
HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA* d);
BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA* d);
HANDLE FindFirstFileW(LPCWSTR pattern, WIN32_FIND_DATAW* d);
BOOL FindNextFileW(HANDLE h, WIN32_FIND_DATAW* d);
BOOL FindClose(HANDLE h);
FILE* _wfopen(const wchar_t* path, const wchar_t* mode);
UINT GetPrivateProfileIntA(LPCSTR sect, LPCSTR key, INT def, LPCSTR path);
DWORD GetPrivateProfileStringA(LPCSTR sect, LPCSTR key, LPCSTR def, LPSTR out, DWORD size, LPCSTR path);
BOOL WritePrivateProfileStringA(LPCSTR sect, LPCSTR key, LPCSTR value, LPCSTR path);
#define CP_ACP 0
#define CP_UTF8 65001
#define MB_ERR_INVALID_CHARS 8
int WideCharToMultiByte(UINT cp, DWORD flags, LPCWSTR in, int n, LPSTR out, int size, LPCSTR def, BOOL* used);
int MultiByteToWideChar(UINT cp, DWORD flags, LPCSTR in, int n, LPWSTR out, int size);

/* ---- the clipboard ---- */
#define GMEM_MOVEABLE 2
#define CF_TEXT 1
HGLOBAL GlobalAlloc(UINT flags, SIZE_T size);
LPVOID GlobalLock(HGLOBAL g);
BOOL GlobalUnlock(HGLOBAL g);
HGLOBAL GlobalFree(HGLOBAL g);
BOOL OpenClipboard(HWND w);
BOOL CloseClipboard(void);
BOOL EmptyClipboard(void);
HANDLE SetClipboardData(UINT format, HANDLE h);
HANDLE GetClipboardData(UINT format);

/* ---- keys and mouse buttons ---- */
enum {
    VK_LBUTTON = 1, VK_RBUTTON, VK_CANCEL, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2, VK_BACK = 8, VK_TAB, VK_CLEAR = 0x0C, VK_RETURN,
    VK_SHIFT = 0x10, VK_CONTROL, VK_MENU, VK_PAUSE, VK_CAPITAL, VK_ESCAPE = 0x1B, VK_SPACE = 0x20, VK_PRIOR, VK_NEXT, VK_END,
    VK_HOME, VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN, VK_SNAPSHOT = 0x2C, VK_INSERT, VK_DELETE, VK_LWIN = 0x5B, VK_RWIN, VK_APPS,
    VK_NUMPAD0 = 0x60, VK_NUMPAD9 = 0x69, VK_MULTIPLY, VK_ADD, VK_SEPARATOR, VK_SUBTRACT, VK_DECIMAL, VK_DIVIDE, VK_F1 = 0x70,
    VK_F11 = 0x7A, VK_F12 = 0x7B, VK_F24 = 0x87, VK_NUMLOCK = 0x90, VK_SCROLL, VK_LSHIFT = 0xA0, VK_RSHIFT, VK_LCONTROL, VK_RCONTROL,
    VK_LMENU, VK_RMENU, VK_OEM_1 = 0xBA, VK_OEM_PLUS, VK_OEM_COMMA, VK_OEM_MINUS, VK_OEM_PERIOD, VK_OEM_2, VK_OEM_3,
    VK_OEM_4 = 0xDB, VK_OEM_5, VK_OEM_6, VK_OEM_7, VK_OEM_8, VK_OEM_102 = 0xE2
};
#define MAPVK_VK_TO_VSC 0
SHORT GetAsyncKeyState(int vk);
UINT MapVirtualKeyA(UINT code, UINT kind);      /* a key's "scan code" here is its VK number: GetKeyNameTextA takes it back */
int GetKeyNameTextA(LONG lp, LPSTR out, int size);

/* ---- the window ---- */
typedef LRESULT (*WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct { UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor;
                 HBRUSH hbrBackground; LPCSTR lpszMenuName, lpszClassName; } WNDCLASSA;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
typedef struct { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; } MONITORINFO;
typedef struct { UINT length, flags, showCmd; POINT ptMinPosition, ptMaxPosition; RECT rcNormalPosition; } WINDOWPLACEMENT;
typedef struct { WORD nSize, nVersion; DWORD dwFlags; BYTE iPixelType, cColorBits; } PIXELFORMATDESCRIPTOR;
typedef BOOL (*MONITORENUMPROC)(HMONITOR, HDC, LPRECT, LPARAM);
#define CS_OWNDC 0x20
#define CW_USEDEFAULT ((int)0x80000000)
#define WS_OVERLAPPEDWINDOW 0x00CF0000
#define GWL_STYLE (-16)
#define HWND_TOP ((HWND)0)
#define SWP_NOSIZE 1
#define SWP_NOMOVE 2
#define SWP_NOZORDER 4
#define SWP_FRAMECHANGED 0x20
#define SWP_NOOWNERZORDER 0x200
#define SW_SHOWNORMAL 1
#define PM_REMOVE 1
#define HTCLIENT 1
#define WHEEL_DELTA 120
#define SC_KEYMENU 0xF100
#define MONITOR_DEFAULTTOPRIMARY 1
#define SM_CMONITORS 80
#define SM_SWAPBUTTON 23
#define PFD_DRAW_TO_WINDOW 4
#define PFD_SUPPORT_OPENGL 0x20
#define PFD_DOUBLEBUFFER 1
#define PFD_TYPE_RGBA 0
#define GET_WHEEL_DELTA_WPARAM(wp) ((short)HIWORD(wp))
enum { WM_SIZE = 5, WM_SETFOCUS = 7, WM_KILLFOCUS, WM_CLOSE = 0x10, WM_SETCURSOR = 0x20, WM_KEYDOWN = 0x100, WM_KEYUP, WM_CHAR,
       WM_SYSKEYDOWN = 0x104, WM_SYSCOMMAND = 0x112, WM_MOUSEMOVE = 0x200, WM_MOUSEWHEEL = 0x20A };
#define MAKEINTRESOURCEA(n) ((LPSTR)(uintptr_t)(n))
#define IDC_ARROW ((LPCSTR)1)
#define IDC_SIZEALL ((LPCSTR)2)
#define IDC_SIZENWSE ((LPCSTR)3)
ATOM RegisterClassA(const WNDCLASSA* c);
HWND CreateWindowA(LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID arg);
BOOL ShowWindow(HWND w, int how);
BOOL SetForegroundWindow(HWND w);
HWND GetForegroundWindow(void);
BOOL SetWindowTextA(HWND w, LPCSTR text);
LONG GetWindowLongA(HWND w, int which);
LONG SetWindowLongA(HWND w, int which, LONG v);
BOOL GetWindowPlacement(HWND w, WINDOWPLACEMENT* p);
BOOL SetWindowPlacement(HWND w, const WINDOWPLACEMENT* p);
BOOL SetWindowPos(HWND w, HWND after, int x, int y, int cx, int cy, UINT flags);
BOOL AdjustWindowRect(LPRECT r, DWORD style, BOOL menu);        /* sizes here are always the inside of the window */
BOOL GetClientRect(HWND w, LPRECT r);
BOOL ScreenToClient(HWND w, LPPOINT p);
BOOL GetCursorPos(LPPOINT p);
BOOL PtInRect(const RECT* r, POINT p);
BOOL EnumDisplayMonitors(HDC dc, const RECT* r, MONITORENUMPROC f, LPARAM arg);
HMONITOR MonitorFromWindow(HWND w, DWORD flags);
BOOL GetMonitorInfoA(HMONITOR m, MONITORINFO* mi);
int GetSystemMetrics(int which);
BOOL PeekMessageA(MSG* m, HWND w, UINT lo, UINT hi, UINT remove);
BOOL TranslateMessage(const MSG* m);
LRESULT DispatchMessageA(const MSG* m);
LRESULT DefWindowProcA(HWND w, UINT m, WPARAM wp, LPARAM lp);
HICON LoadIconA(HINSTANCE inst, LPCSTR name);

/* ---- OpenGL ---- */
HDC GetDC(HWND w);
int ReleaseDC(HWND w, HDC dc);
int ChoosePixelFormat(HDC dc, const PIXELFORMATDESCRIPTOR* p);
BOOL SetPixelFormat(HDC dc, int format, const PIXELFORMATDESCRIPTOR* p);
HGLRC wglCreateContext(HDC dc);
BOOL wglMakeCurrent(HDC dc, HGLRC c);
BOOL wglDeleteContext(HGLRC c);
FARPROC wglGetProcAddress(LPCSTR name);
BOOL SwapBuffers(HDC dc);

/* ---- pictures in memory, letters on them, the mouse pointer ---- */
typedef struct { DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage; } BITMAPINFOHEADER;
typedef struct { BITMAPINFOHEADER bmiHeader; } BITMAPINFO;
typedef struct { DWORD bV5Size; LONG bV5Width, bV5Height; WORD bV5Planes, bV5BitCount; DWORD bV5Compression, bV5SizeImage;
                 DWORD bV5RedMask, bV5GreenMask, bV5BlueMask, bV5AlphaMask; } BITMAPV5HEADER;
typedef struct { LONG bmType, bmWidth, bmHeight, bmWidthBytes; } BITMAP;
typedef struct { BOOL fIcon; DWORD xHotspot, yHotspot; HBITMAP hbmMask, hbmColor; } ICONINFO;
typedef struct { LONG tmHeight, tmAveCharWidth; } TEXTMETRICA;
#define DIB_RGB_COLORS 0
#define BI_BITFIELDS 3
#define FW_BOLD 700
#define DEFAULT_CHARSET 1
#define OUT_TT_PRECIS 4
#define CLIP_DEFAULT_PRECIS 0
#define ANTIALIASED_QUALITY 4
#define VARIABLE_PITCH 2
#define TRANSPARENT 1
#define DT_CENTER 1
#define DT_VCENTER 4
#define DT_SINGLELINE 0x20
#define DT_NOPREFIX 0x800
HDC CreateCompatibleDC(HDC dc);
BOOL DeleteDC(HDC dc);
HBITMAP CreateDIBSection(HDC dc, const BITMAPINFO* bi, UINT use, void** bits, HANDLE section, DWORD off);
HBITMAP CreateBitmap(int w, int h, UINT planes, UINT bits, const void* data);
HGDIOBJ SelectObject(HDC dc, HGDIOBJ o);
BOOL DeleteObject(HGDIOBJ o);
int GetObjectA(HGDIOBJ o, int size, void* out);
#define GetObject GetObjectA
HFONT CreateFontA(int h, int w, int esc, int orient, int weight, DWORD italic, DWORD under, DWORD strike, DWORD charset, DWORD prec,
                  DWORD clip, DWORD quality, DWORD pitch, LPCSTR face);
BOOL GetTextExtentPoint32A(HDC dc, LPCSTR s, int n, SIZE* out);
BOOL GetTextMetricsA(HDC dc, TEXTMETRICA* tm);
int SetBkMode(HDC dc, int mode);
COLORREF SetTextColor(HDC dc, COLORREF c);
int DrawTextA(HDC dc, LPCSTR s, int n, LPRECT r, UINT flags);
BOOL GdiFlush(void);
HCURSOR CreateIconIndirect(ICONINFO* ii);
BOOL GetIconInfo(HCURSOR c, ICONINFO* ii);
BOOL DestroyCursor(HCURSOR c);
HCURSOR LoadCursorA(HINSTANCE inst, LPCSTR name);
#define LoadCursor LoadCursorA
HCURSOR SetCursor(HCURSOR c);
HCURSOR GetCursor(void);

/* ---- COM, only for the picture decoder (wincodec.h) ---- */
#define COINIT_MULTITHREADED 0
#define CLSCTX_INPROC_SERVER 1
#define GENERIC_READ 0x80000000u
HRESULT CoInitializeEx(void* p, DWORD how);
HRESULT CoCreateInstance(const GUID* cls, void* outer, DWORD ctx, const GUID* iid, void** out);
#ifdef __cplusplus
}
#endif
#endif
