/* Gauntlet Launcher: Windows front end. A plain Win32 window; the UI is drawn in software and shown with StretchDIBits.
 * Redraws only on input, resize, or while something animates. */
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "hdpack.h"

static HWND g_wnd; static Image g_cv; static float g_scale = 1; static int g_dirty = 1;

static void u8_to_w(const char *s, wchar_t *w, int cap) { MultiByteToWideChar(CP_UTF8, 0, s, -1, w, cap); }
static void w_to_u8(const wchar_t *w, char *s, int cap) { WideCharToMultiByte(CP_UTF8, 0, w, -1, s, cap, NULL, NULL); }

int plat_mkdir(const char *p) { wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); return CreateDirectoryW(w, NULL) || GetLastError() == ERROR_ALREADY_EXISTS; }
int plat_exists(const char *p) { wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); return GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES; }
long long plat_now_ms(void) { return (long long)GetTickCount64(); }
void plat_sleep(int ms) { Sleep(ms); }
void plat_open_folder(const char *p) { wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); ShellExecuteW(NULL, L"open", w, NULL, NULL, SW_SHOWNORMAL); }

int plat_run(const char *exe, const char *args, const char *cwd, char *err, int cap) {
    wchar_t we[PATHMAX], wd[PATHMAX], cmd[PATHMAX * 3]; char c8[PATHMAX * 3];
    snprintf(c8, sizeof c8, "\"%s\" %s", exe, args ? args : "");
    u8_to_w(exe, we, PATHMAX); u8_to_w(cwd, wd, PATHMAX); u8_to_w(c8, cmd, PATHMAX * 3);
    for (wchar_t *q = cmd; *q; q++) if (*q == L'/') *q = L'\\';
    for (wchar_t *q = wd; *q; q++) if (*q == L'/') *q = L'\\';
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, wd, &si, &pi)) { snprintf(err, cap, "Couldn't start %s (error %lu).", exe, GetLastError()); return 0; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 1;
}

int plat_pick_folder(char *out, int cap, const char *title) {
    wchar_t wt[256]; u8_to_w(title, wt, 256);
    IFileOpenDialog *d; int ok = 0;                          /* the File Explorer window, for folders */
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d))) return 0;
    FILEOPENDIALOGOPTIONS o = 0; d->lpVtbl->GetOptions(d, &o); d->lpVtbl->SetOptions(d, o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
    d->lpVtbl->SetTitle(d, wt); d->lpVtbl->SetOkButtonLabel(d, L"Choose this folder");
    IShellItem *it; PWSTR w;
    if (SUCCEEDED(d->lpVtbl->Show(d, g_wnd)) && SUCCEEDED(d->lpVtbl->GetResult(d, &it))) {
        if (SUCCEEDED(it->lpVtbl->GetDisplayName(it, SIGDN_FILESYSPATH, &w))) { w_to_u8(w, out, cap); CoTaskMemFree(w); ok = 1; }
        it->lpVtbl->Release(it); }
    d->lpVtbl->Release(d);
    return ok; }

int plat_pick_file(char *out, int cap, const char *title, const char *what, const char *patterns) {
    wchar_t wt[256], f[512], path[PATHMAX] = L""; u8_to_w(title, wt, 256);
    int n = MultiByteToWideChar(CP_UTF8, 0, what, -1, f, 200); n += MultiByteToWideChar(CP_UTF8, 0, patterns, -1, f + n, 300); f[n] = 0;
    OPENFILENAMEW o = { sizeof o }; o.hwndOwner = g_wnd; o.lpstrFilter = f; o.lpstrFile = path; o.nMaxFile = PATHMAX; o.lpstrTitle = wt;
    o.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetOpenFileNameW(&o)) return 0;
    w_to_u8(path, out, cap); return 1;
}

/* ---- files, a thread and a download, for the HD art ---- */
int plat_list(const char *dir, PlatFile **out) {
    wchar_t w[PATHMAX + 4]; u8_to_w(dir, w, PATHMAX); wcscat(w, L"\\*"); *out = NULL;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(w, &fd); int n = 0, cap = 0; if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (n == cap) { PlatFile *g = realloc(*out, (cap = cap ? cap * 2 : 32) * sizeof *g); if (!g) break; *out = g; }
        PlatFile *e = &(*out)[n]; w_to_u8(fd.cFileName, e->name, sizeof e->name); if (!strcmp(e->name, ".") || !strcmp(e->name, "..")) continue;
        e->dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0; e->size = (long long)fd.nFileSizeHigh << 32 | fd.nFileSizeLow;
        e->time = (long long)fd.ftLastWriteTime.dwHighDateTime << 32 | fd.ftLastWriteTime.dwLowDateTime; n++;
    } while (FindNextFileW(h, &fd));
    FindClose(h); return n;
}
int plat_rename(const char *a, const char *b) { wchar_t wa[PATHMAX], wb[PATHMAX]; u8_to_w(a, wa, PATHMAX); u8_to_w(b, wb, PATHMAX); return MoveFileExW(wa, wb, 0) != 0; }
unsigned char *plat_read_file(const char *p, int max, int *n) {
    wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); LARGE_INTEGER z; DWORD got = 0; unsigned char *d = NULL; *n = 0;
    HANDLE h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return NULL;
    if (GetFileSizeEx(h, &z) && z.QuadPart <= max && (d = malloc((size_t)z.QuadPart + 1)) && (!ReadFile(h, d, (DWORD)z.QuadPart, &got, NULL) || got != (DWORD)z.QuadPart)) { free(d); d = NULL; }
    CloseHandle(h); if (d) *n = (int)got; return d;
}
int plat_write_file(const char *p, const void *data, int n, long long time) {
    char t8[PATHMAX + 8]; wchar_t w[PATHMAX], t[PATHMAX]; DWORD put = 0; int back; snprintf(t8, sizeof t8, "%s.tmp", p); u8_to_w(p, w, PATHMAX); u8_to_w(t8, t, PATHMAX);
    HANDLE h = CreateFileW(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    FILETIME ft = { (DWORD)time, (DWORD)(time >> 32) };
    int ok = WriteFile(h, data, (DWORD)n, &put, NULL) && put == (DWORD)n && (!time || SetFileTime(h, NULL, NULL, &ft)) && FlushFileBuffers(h); CloseHandle(h);
    unsigned char *d = ok ? plat_read_file(t8, n, &back) : NULL; ok = d && back == n && !memcmp(d, data, n); free(d);
    if (ok && MoveFileExW(t, w, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
    DeleteFileW(t); return 0;
}
int plat_in_use(const char *p) {                             /* Windows lets nobody write to a program that is running */
    wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); HANDLE h = CreateFileW(w, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_SHARING_VIOLATION;
    CloseHandle(h); return 0;
}
void plat_local_time(long long time, int v[6]) {
    FILETIME f = { (DWORD)time, (DWORD)(time >> 32) }; SYSTEMTIME u, s; if (!time) GetSystemTimeAsFileTime(&f);
    if (!FileTimeToSystemTime(&f, &u) || !SystemTimeToTzSpecificLocalTime(NULL, &u, &s)) memset(&s, 0, sizeof s);
    v[0] = s.wYear; v[1] = s.wMonth; v[2] = s.wDay; v[3] = s.wHour; v[4] = s.wMinute; v[5] = s.wSecond;
}
int plat_rmdir(const char *p) { wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); return RemoveDirectoryW(w) != 0; }
long long plat_free_space(const char *p) { wchar_t w[PATHMAX]; ULARGE_INTEGER n; u8_to_w(p, w, PATHMAX); return GetDiskFreeSpaceExW(w, &n, NULL, NULL) ? (long long)n.QuadPart : -1; }
static DWORD WINAPI t_run(LPVOID fn) { ((void (*)(void))fn)(); return 0; }
int plat_thread(void (*fn)(void)) { HANDLE t = CreateThread(NULL, 0, t_run, (LPVOID)fn, 0, NULL); if (!t) return 0; CloseHandle(t); return 1; }
void plat_wake(void) { if (g_wnd) PostMessageW(g_wnd, WM_NULL, 0, 0); }

static SRWLOCK n_lock = SRWLOCK_INIT; static HINTERNET n_req;   /* the request being read; closing it ends a waiting read */
static void n_close(HINTERNET r) { AcquireSRWLockExclusive(&n_lock); if (n_req && (!r || n_req == r)) { WinHttpCloseHandle(n_req); n_req = NULL; } ReleaseSRWLockExclusive(&n_lock); }
void plat_http_cancel(void) { n_close(NULL); }
int plat_http_get(const char *url, long long from, int *status, int (*sink)(const void *, int)) {
    wchar_t w[PATHMAX], host[256], range[64]; URL_COMPONENTS u = { sizeof u }; int ok = 0; static char b[65536]; DWORD n, code = 0, len = sizeof code;
    u8_to_w(url, w, PATHMAX); u.lpszHostName = host; u.dwHostNameLength = 256; u.dwUrlPathLength = (DWORD)-1; *status = 0;
    if (!WinHttpCrackUrl(w, 0, 0, &u)) return 0;
    HINTERNET s = WinHttpOpen(L"GauntletLauncher", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0), c = NULL, r = NULL;
    if (s) { WinHttpSetTimeouts(s, 10000, 15000, 15000, 30000); c = WinHttpConnect(s, host, u.nPort, 0); }
    if (c) r = WinHttpOpenRequest(c, L"GET", u.lpszUrlPath, NULL, NULL, NULL, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (r) {
        AcquireSRWLockExclusive(&n_lock); n_req = r; ReleaseSRWLockExclusive(&n_lock);
        if (from > 0) { swprintf(range, 64, L"Range: bytes=%lld-", from); WinHttpAddRequestHeaders(r, range, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD); }
        if (WinHttpSendRequest(r, NULL, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL) &&
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &code, &len, NULL)) {
            *status = (int)code;
            if (code == 200 || code == 206) for (;;) {
                if (!WinHttpReadData(r, b, sizeof b, &n)) break;
                if (!n) { ok = 1; break; }
                if (!sink(b, (int)n)) break; }
        }
        n_close(r);
    }
    if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    return ok;
}

/* ---- captured child process (the setup) ----
 * In a job, so stopping it (or closing the launcher) also ends what it started: PowerShell, Python, the compilers. */
static HANDLE p_proc, p_read, p_thread, p_job; static CRITICAL_SECTION p_cs; static int p_cs_init;
static char p_buf[65536]; static int p_len; static volatile LONG p_alive; static DWORD p_code;
static DWORD WINAPI p_reader(LPVOID u) {
    (void)u; char b[4096]; DWORD n;
    while (ReadFile(p_read, b, sizeof b, &n, NULL) && n) {
        EnterCriticalSection(&p_cs);
        if (p_len + (int)n > (int)sizeof p_buf) { int drop = p_len + n - sizeof p_buf; memmove(p_buf, p_buf + drop, p_len - drop); p_len -= drop; }
        memcpy(p_buf + p_len, b, n); p_len += n;
        LeaveCriticalSection(&p_cs);
        if (g_wnd) PostMessageW(g_wnd, WM_NULL, 0, 0);
    }
    WaitForSingleObject(p_proc, INFINITE); GetExitCodeProcess(p_proc, &p_code);
    InterlockedExchange(&p_alive, 0); if (g_wnd) PostMessageW(g_wnd, WM_NULL, 0, 0);
    return 0;
}
int proc_start(const char *cmdline, const char *cwd, char *err, int cap) {
    if (p_alive) { snprintf(err, cap, "Another task is still running."); return 0; }
    if (!p_cs_init) { InitializeCriticalSection(&p_cs); p_cs_init = 1; }
    if (p_proc) { CloseHandle(p_proc); p_proc = NULL; } if (p_read) { CloseHandle(p_read); p_read = NULL; } if (p_thread) { CloseHandle(p_thread); p_thread = NULL; }
    if (p_job) CloseHandle(p_job);
    p_job = CreateJobObjectW(NULL, NULL);
    if (p_job) { JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = { 0 }; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(p_job, JobObjectExtendedLimitInformation, &li, sizeof li); }
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE }; HANDLE wr;
    if (!CreatePipe(&p_read, &wr, &sa, 0)) { snprintf(err, cap, "Couldn't create a pipe."); return 0; }
    SetHandleInformation(p_read, HANDLE_FLAG_INHERIT, 0);
    static wchar_t cmd[PATHMAX * 4]; wchar_t wd[PATHMAX]; char c8[PATHMAX * 4];
    snprintf(c8, sizeof c8, "cmd.exe /d /s /c \"%s\"", cmdline);
    u8_to_w(c8, cmd, PATHMAX * 4); u8_to_w(cwd, wd, PATHMAX); for (wchar_t *q = wd; *q; q++) if (*q == L'/') *q = L'\\';
    STARTUPINFOW si = { sizeof si }; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = wr; si.hStdError = wr; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, wd, &si, &pi)) { snprintf(err, cap, "Couldn't start it (error %lu).", GetLastError()); CloseHandle(wr); return 0; }
    if (p_job) AssignProcessToJobObject(p_job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(wr); CloseHandle(pi.hThread); p_proc = pi.hProcess; p_len = 0; p_code = 0; p_alive = 1;
    p_thread = CreateThread(NULL, 0, p_reader, NULL, 0, NULL);
    return 1;
}
int proc_running(void) { return p_alive != 0; }
int proc_exit_code(void) { return (int)p_code; }
int proc_read_line(char *out, int cap) {
    if (!p_cs_init) return 0;
    EnterCriticalSection(&p_cs); int got = 0;
    for (int i = 0; i < p_len; i++) if (p_buf[i] == '\n' || p_buf[i] == '\r') {
        int L = i < cap - 1 ? i : cap - 1; memcpy(out, p_buf, L); out[L] = 0;
        memmove(p_buf, p_buf + i + 1, p_len - i - 1); p_len -= i + 1; got = 1; break; }
    if (!got && !p_alive && p_len) { int L = p_len < cap - 1 ? p_len : cap - 1; memcpy(out, p_buf, L); out[L] = 0; p_len = 0; got = 1; }
    LeaveCriticalSection(&p_cs); return got;
}
void proc_kill(void) { if (p_alive && p_job) TerminateJobObject(p_job, 1); else if (p_alive && p_proc) TerminateProcess(p_proc, 1); }

static void resize(int w, int h) {
    if (w < 64 || h < 64) return;
    float sx = (float)w / LW, sy = (float)h / LH; g_scale = sx < sy ? sx : sy;
    int cw = (int)(LW * g_scale + .5f), ch = (int)(LH * g_scale + .5f);
    if (cw != g_cv.w || ch != g_cv.h) { img_free(&g_cv); g_cv = img_new(cw, ch); }
    g_dirty = 1;
}

/* ---- controllers (XInput), for binding a button on the Controls page ---- */
typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } XState;
unsigned plat_pad_buttons(void) {
    static DWORD (WINAPI *get)(DWORD, XState *); static int tried;
    if (!tried) { HMODULE m = LoadLibraryA("xinput1_4.dll"); if (!m) m = LoadLibraryA("xinput9_1_0.dll");
        get = m ? (DWORD (WINAPI *)(DWORD, XState *))GetProcAddress(m, "XInputGetState") : NULL; tried = 1; }
    unsigned b = 0; XState x;
    for (DWORD i = 0; get && i < 4; i++) if (get(i, &x) == 0) b |= x.buttons | (x.lt > 160 ? PADB_LT : 0) | (x.rt > 160 ? PADB_RT : 0);
    return b;
}

int plat_monitor_count(void) { int n = GetSystemMetrics(SM_CMONITORS); return n > 0 ? n : 1; }

static void to_logical(LPARAM lp, Event *e) {
    RECT r; GetClientRect(g_wnd, &r);
    float ox = (r.right - g_cv.w) / 2.f, oy = (r.bottom - g_cv.h) / 2.f;
    e->x = (GET_X_LPARAM(lp) - ox) / g_scale; e->y = (GET_Y_LPARAM(lp) - oy) / g_scale;
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    Event e = { 0 };
    switch (m) {
    case WM_SIZE: resize(LOWORD(lp), HIWORD(lp)); InvalidateRect(w, NULL, FALSE); return 0;
    case WM_GETMINMAXINFO: { MINMAXINFO *mi = (MINMAXINFO *)lp; mi->ptMinTrackSize.x = 960; mi->ptMinTrackSize.y = 600; return 0; }
    case WM_MOUSEMOVE: e.type = EV_MOVE; to_logical(lp, &e); ui_event(&e); g_dirty = 1; {
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, w, 0 }; TrackMouseEvent(&t); } return 0;
    case WM_MOUSELEAVE: e.type = EV_MOVE; e.x = e.y = -100; ui_event(&e); g_dirty = 1; return 0;
    case WM_LBUTTONDOWN: SetCapture(w); e.type = EV_DOWN; e.vk = GetSystemMetrics(SM_SWAPBUTTON) ? 2 : 1; to_logical(lp, &e); ui_event(&e); g_dirty = 1; return 0;
    /* the other mouse buttons only bind (Controls page), as the key codes of the physical buttons: 1 left, 2 right, 4 middle, 5/6 side */
    case WM_RBUTTONDOWN: e.type = EV_KEY; e.vk = GetSystemMetrics(SM_SWAPBUTTON) ? 1 : 2; ui_event(&e); g_dirty = 1; return 0;
    case WM_MBUTTONDOWN: e.type = EV_KEY; e.vk = 4; ui_event(&e); g_dirty = 1; return 0;
    case WM_XBUTTONDOWN: e.type = EV_KEY; e.vk = GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? 5 : 6; ui_event(&e); g_dirty = 1; return TRUE;
    case WM_LBUTTONUP: ReleaseCapture(); e.type = EV_UP; to_logical(lp, &e); ui_event(&e); g_dirty = 1; return 0;
    case WM_MOUSEWHEEL: e.type = EV_WHEEL; e.wheel = GET_WHEEL_DELTA_WPARAM(wp) / 120.f; ui_event(&e); g_dirty = 1; return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        if (m == WM_SYSKEYDOWN && wp == VK_F4) break;                  /* Alt+F4 still closes */
        e.type = EV_KEY; e.vk = (int)wp;
        e.key = wp == VK_UP ? K_UP : wp == VK_DOWN ? K_DOWN : wp == VK_LEFT ? K_LEFT : wp == VK_RIGHT ? K_RIGHT : wp == VK_RETURN ? K_ENTER : wp == VK_ESCAPE ? K_ESC : wp == VK_TAB ? K_TAB : 0;
        ui_event(&e); g_dirty = 1; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps);
        RECT r; GetClientRect(w, &r);
        if (g_cv.w) {
            int ox = (r.right - g_cv.w) / 2, oy = (r.bottom - g_cv.h) / 2;
            BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), g_cv.w, -g_cv.h, 1, 32, BI_RGB } };
            SetDIBitsToDevice(dc, ox, oy, g_cv.w, g_cv.h, 0, 0, 0, g_cv.h, g_cv.px, &bi, DIB_RGB_COLORS);
            HBRUSH b = CreateSolidBrush(RGB(0x14, 0x13, 0x0f));   /* letterbox */
            RECT a = { 0, 0, r.right, oy }, bb = { 0, oy + g_cv.h, r.right, r.bottom }, c = { 0, oy, ox, oy + g_cv.h }, d = { ox + g_cv.w, oy, r.right, oy + g_cv.h };
            FillRect(dc, &a, b); FillRect(dc, &bb, b); FillRect(dc, &c, b); FillRect(dc, &d, b); DeleteObject(b);
        }
        EndPaint(w, &ps); return 0; }
    case WM_CLOSE:
        if (proc_running() && ui_busy() && MessageBoxW(w, L"The setup or an update is still running. Stop it and close the launcher?", L"Gauntlet Launcher", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return 0;
        if (hd_downloading() && MessageBoxW(w, L"The HD art is still downloading. Stop it and close the launcher?", L"Gauntlet Launcher", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return 0;
        hd_stop(); proc_kill(); DestroyWindow(w); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmdline, int show) {
    (void)prev; (void)cmdline;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    SetErrorMode(SEM_FAILCRITICALERRORS);                              /* no "insert a disk" window for a folder on a drive that is gone */
    wchar_t wexe[MAX_PATH]; GetModuleFileNameW(NULL, wexe, MAX_PATH); wchar_t *sl = wcsrchr(wexe, L'\\'); if (sl) *sl = 0;
    char root[PATHMAX], data[PATHMAX + 16]; w_to_u8(wexe, root, PATHMAX); snprintf(data, sizeof data, "%s\\gldata", root);
    ui_init(root, data); ui_first_page();

    WNDCLASSW wc = { 0 }; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); wc.lpszClassName = L"GauntletLauncher";
    RegisterClassW(&wc);
    /* start at 1600 x 960 scaled to fit 85% of the screen */
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    float fit = (wa.right - wa.left) * .85f / LW, fy = (wa.bottom - wa.top) * .85f / LH; if (fy < fit) fit = fy;
    UINT dpi = GetDpiForSystem(); float want = dpi / 96.f; if (want > fit) want = fit; if (want < .6f) want = .6f;
    RECT r = { 0, 0, (int)(LW * want), (int)(LH * want) }; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    g_wnd = CreateWindowW(L"GauntletLauncher", L"Gauntlet Launcher", WS_OVERLAPPEDWINDOW, wa.left + ((wa.right - wa.left) - ww) / 2, wa.top + ((wa.bottom - wa.top) - wh) / 2, ww, wh, NULL, NULL, inst, NULL);
    ShowWindow(g_wnd, show);
    /* dark title bar where supported (DWMWA_USE_IMMERSIVE_DARK_MODE = 20) */
    { HMODULE dwm = LoadLibraryW(L"dwmapi.dll"); if (dwm) { typedef HRESULT (WINAPI *F)(HWND, DWORD, LPCVOID, DWORD); F f = (F)GetProcAddress(dwm, "DwmSetWindowAttribute"); BOOL on = TRUE; if (f) f(g_wnd, 20, &on, sizeof on); } }

    MSG msg; int animating = 1;
    for (;;) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { if (msg.message == WM_QUIT) return 0; TranslateMessage(&msg); DispatchMessageW(&msg); }
        if (ui_should_quit()) { DestroyWindow(g_wnd); continue; }
        if (g_dirty || animating) {
            g_dirty = 0;
            animating = g_cv.w ? ui_frame(&g_cv, g_scale) : 0;
            InvalidateRect(g_wnd, NULL, FALSE); UpdateWindow(g_wnd);
            if (animating) { MsgWaitForMultipleObjects(0, NULL, FALSE, 16, QS_ALLINPUT); continue; }
        }
        if (proc_running()) g_dirty = 1;
        int ms = ui_next_ms(); if (proc_running() && (ms < 0 || ms > 250)) ms = 250;
        if (ms < 0 && !proc_running()) WaitMessage();
        else if (MsgWaitForMultipleObjects(0, NULL, FALSE, (DWORD)ms, QS_ALLINPUT) == WAIT_TIMEOUT) g_dirty = 1;
    }
}
