/* Linux and Mac: the program itself, time, threads and locks, crash reports, files and settings files behind the Windows
 * names in include/windows.h. */
#include <windows.h>
#include <shellapi.h>
#undef fopen
#undef freopen
#include <ctype.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include "unix_port.h"

/* CodeWarrior's names for infinity and not-a-number (mb_main.cpp) */
const float __float_huge = __builtin_inff();
const float __float_nan = __builtin_nanf("");

/* ---- the program ---- */
static int s_argc;
static char** s_argv;
static char s_exe[MAX_PATH];
static int s_main_kept;

const char* unix_exe_dir(void) {       /* with '/' at the end */
    static char dir[MAX_PATH];
    if (!dir[0]) {
        char* p;
        snprintf(dir, sizeof dir, "%s", s_exe);
        p = strrchr(dir, '/');
        if (p) p[1] = 0;
    }
    return dir;
}

int unix_has_arg(const char* name) {
    int i;
    for (i = 1; i < s_argc; i++) if (!strcmp(s_argv[i], name)) return 1;
    return 0;
}

const char* unix_arg_value(const char* name) {
    int i;
    for (i = 1; i + 1 < s_argc; i++) if (!strcmp(s_argv[i], name)) return s_argv[i + 1];
    return NULL;
}

/* before host.c's own constructor, which reads the command line and looks for the game's files */
__attribute__((constructor(101))) static void unix_start(int argc, char** argv) {
    s_argc = argc;
    s_argv = argv;
#ifdef __APPLE__
    {
        char raw[MAX_PATH];
        uint32_t n = sizeof raw;
        if (_NSGetExecutablePath(raw, &n) || !realpath(raw, s_exe)) snprintf(s_exe, sizeof s_exe, "%s", argv[0]);
    }
#else
    {
        ssize_t n = readlink("/proc/self/exe", s_exe, sizeof s_exe - 1);
        if (n > 0) s_exe[n] = 0;
        else snprintf(s_exe, sizeof s_exe, "%s", argv[0]);
    }
#endif
    /* Steam's own libraries are for games; the system's curl, which lobby.c starts, must not get them */
    unsetenv("LD_PRELOAD");
    unsetenv("LD_LIBRARY_PATH");
    signal(SIGPIPE, SIG_IGN);
    s_main_kept = 1;
    unix_setup();
}

HANDLE GetCurrentProcess(void) { return (HANDLE)(intptr_t)-1; }
DWORD GetCurrentProcessId(void) { return (DWORD)getpid(); }

static char* image_base(void) {
    static char* base;
    Dl_info d;
    if (!base && dladdr((void*)image_base, &d)) base = (char*)d.dli_fbase;
    return base;
}
HMODULE GetModuleHandleA(LPCSTR name) { return image_base(); }
LONG_PTR unix_header_offset(void) {
    static IMAGE_NT_HEADERS h;
#ifdef __linux__
    extern char etext[];
    h.OptionalHeader.SizeOfCode = (DWORD)(etext - image_base() - 0x1000);
#endif
    return (char*)&h - image_base();
}

/* memory shared with the launcher (port/host/tryout.h): here the name is the path of a file */
#ifdef __APPLE__
static DWORD WINAPI parent_watch(LPVOID unused) {      /* the launcher's small window ends with the launcher; Linux does that by itself */
    while (getppid() != 1) usleep(300000);
    _exit(0);
}
#endif
HANDLE OpenFileMappingA(DWORD access, BOOL inherit, LPCSTR name) {
    int fd = open(name, O_RDWR);
#ifdef __APPLE__
    HANDLE t = CreateThread(NULL, 0, parent_watch, NULL, 0, NULL);
    if (t) CloseHandle(t);
#endif
    return fd < 0 ? NULL : (HANDLE)(intptr_t)(fd + 1);
}
LPVOID MapViewOfFile(HANDLE h, DWORD access, DWORD high, DWORD low, SIZE_T bytes) {
    int fd = (int)(intptr_t)h - 1;
    void* p = lseek(fd, 0, SEEK_END) < (off_t)bytes ? MAP_FAILED : mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    return p == MAP_FAILED ? NULL : p;
}

static void to_backslash(char* p) { for (; *p; p++) if (*p == '/') *p = '\\'; }
DWORD GetModuleFileNameA(HMODULE m, LPSTR out, DWORD size) {
    snprintf(out, size, "%s", s_exe);
    to_backslash(out);
    return (DWORD)strlen(out);
}
DWORD GetModuleFileNameW(HMODULE m, LPWSTR out, DWORD size) {
    char s[MAX_PATH];
    GetModuleFileNameA(m, s, sizeof s);
    return MultiByteToWideChar(CP_UTF8, 0, s, -1, out, (int)size) ? (DWORD)wcslen(out) : 0;
}
LPSTR GetCommandLineA(void) {
    static char line[8192];
    int i;
    if (!line[0])
        for (i = 0; i < s_argc; i++)
            snprintf(line + strlen(line), sizeof line - strlen(line), "%s%s", i ? " " : "", s_argv[i]);
    return line;
}
LPWSTR GetCommandLineW(void) { return (LPWSTR)L""; }
LPWSTR* CommandLineToArgvW(LPCWSTR line, int* argc) {
    LPWSTR* v = (LPWSTR*)calloc((size_t)s_argc + 1, sizeof *v);
    int i;
    for (i = 0; i < s_argc; i++) {
        size_t n = strlen(s_argv[i]) + 1;
        v[i] = (LPWSTR)calloc(n, sizeof(wchar_t));
        MultiByteToWideChar(CP_UTF8, 0, s_argv[i], -1, v[i], (int)n);
    }
    *argc = s_argc;
    return v;
}
/* the same end as on Windows: no destructors while other threads still use what they would take down */
void ExitProcess(UINT code) {
    fflush(NULL);
    _exit((int)code);
}
DWORD GetLastError(void) { return (DWORD)errno; }
UINT SetErrorMode(UINT mode) { return 0; }

/* the only library asked for by name that exists here is SDL2 (gamepad.c); it is part of the program already */
HMODULE LoadLibraryA(LPCSTR name) { return !strcmp(name, "SDL2.dll") ? (HMODULE)unix_sdl_symbol : NULL; }
FARPROC GetProcAddress(HMODULE m, LPCSTR name) { return m == (HMODULE)unix_sdl_symbol ? (FARPROC)unix_sdl_symbol(name) : NULL; }

/* ---- time ---- */
static unsigned long long now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long long)t.tv_sec * 1000000000ull + (unsigned long long)t.tv_nsec;
}
BOOL QueryPerformanceFrequency(LARGE_INTEGER* t) { t->QuadPart = 1000000000; return TRUE; }
BOOL QueryPerformanceCounter(LARGE_INTEGER* t) { t->QuadPart = (LONGLONG)now_ns(); return TRUE; }
DWORD GetTickCount(void) { return (DWORD)(now_ns() / 1000000); }
DWORD timeGetTime(void) { return GetTickCount(); }
void Sleep(DWORD ms) {
    struct timespec t = {ms / 1000, (long)(ms % 1000) * 1000000};
    if (!ms) { sched_yield(); return; }
    while (nanosleep(&t, &t) && errno == EINTR) {}
}
int GetTimeFormatA(DWORD locale, DWORD flags, const void* time_, LPCSTR format, LPSTR out, int size) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    return (int)strftime(out, (size_t)size, "%H:%M", &tm);
}

/* ---- text ---- */
int wsprintfA(LPSTR out, LPCSTR fmt, ...) {
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(out, 1024, fmt, ap);
    va_end(ap);
    return n;
}
int _wtoi(const wchar_t* s) { return (int)wcstol(s, NULL, 10); }

int WideCharToMultiByte(UINT cp, DWORD flags, LPCWSTR in, int n, LPSTR out, int size, LPCSTR def, BOOL* used) {
    int k = 0;
    for (; n < 0 || n-- > 0; in++) {
        unsigned c = (unsigned)*in;
        char b[4];
        int m = 0;
        if (c < 0x80) b[m++] = (char)c;
        else if (c < 0x800) { b[m++] = (char)(0xC0 | c >> 6); b[m++] = (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { b[m++] = (char)(0xE0 | c >> 12); b[m++] = (char)(0x80 | (c >> 6 & 63)); b[m++] = (char)(0x80 | (c & 63)); }
        else { b[m++] = (char)(0xF0 | c >> 18); b[m++] = (char)(0x80 | (c >> 12 & 63)); b[m++] = (char)(0x80 | (c >> 6 & 63)); b[m++] = (char)(0x80 | (c & 63)); }
        if (size) {
            if (k + m > size) return 0;
            memcpy(out + k, b, (size_t)m);
        }
        k += m;
        if (n < 0 && !c) break;
    }
    return k;
}
int MultiByteToWideChar(UINT cp, DWORD flags, LPCSTR in, int n, LPWSTR out, int size) {
    const unsigned char *p = (const unsigned char*)in, *end = n < 0 ? p + strlen(in) + 1 : p + n;
    int k = 0;
    while (p < end) {
        unsigned c = *p++, more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        int bad = c >= 0x80 && (c < 0xC2 || c > 0xF4);
        if (more) c &= 0x3F >> more;
        for (; more && !bad; more--) {
            if (p >= end || (*p & 0xC0) != 0x80) { bad = 1; break; }
            c = c << 6 | (*p++ & 63);
        }
        if (bad) {
            if (flags & MB_ERR_INVALID_CHARS) return 0;
            c = '?';
        }
        if (size) {
            if (k >= size) return 0;
            out[k] = (wchar_t)c;
        }
        k++;
    }
    return k;
}

void* _aligned_malloc(size_t size, size_t align) {
    void* p = NULL;
    return posix_memalign(&p, align < sizeof(void*) ? sizeof(void*) : align, size) ? NULL : p;
}
void _aligned_free(void* p) { free(p); }

/* ---- locks ---- */
void InitializeCriticalSection(CRITICAL_SECTION* c) {
    pthread_mutexattr_t a;
    _Static_assert(sizeof c->room >= sizeof(pthread_mutex_t), "room for a mutex");
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init((pthread_mutex_t*)c->room, &a);
    pthread_mutexattr_destroy(&a);
}
void DeleteCriticalSection(CRITICAL_SECTION* c) { pthread_mutex_destroy((pthread_mutex_t*)c->room); }
void EnterCriticalSection(CRITICAL_SECTION* c) { pthread_mutex_lock((pthread_mutex_t*)c->room); }
void LeaveCriticalSection(CRITICAL_SECTION* c) { pthread_mutex_unlock((pthread_mutex_t*)c->room); }

static void cond_init(pthread_cond_t* c) {
#ifdef __APPLE__
    pthread_cond_init(c, NULL);
#else
    pthread_condattr_t a;
    pthread_condattr_init(&a);
    pthread_condattr_setclock(&a, CLOCK_MONOTONIC);
    pthread_cond_init(c, &a);
    pthread_condattr_destroy(&a);
#endif
}
static int cond_wait(pthread_cond_t* c, pthread_mutex_t* m, DWORD ms) {     /* 0, or ETIMEDOUT */
    struct timespec t;
    if (ms == INFINITE) return pthread_cond_wait(c, m);
#ifdef __APPLE__
    t.tv_sec = ms / 1000;
    t.tv_nsec = (long)(ms % 1000) * 1000000;
    return pthread_cond_timedwait_relative_np(c, m, &t);
#else
    clock_gettime(CLOCK_MONOTONIC, &t);
    t.tv_sec += ms / 1000;
    t.tv_nsec += (long)(ms % 1000) * 1000000;
    if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; }
    return pthread_cond_timedwait(c, m, &t);
#endif
}
void InitializeConditionVariable(CONDITION_VARIABLE* c) {
    _Static_assert(sizeof c->room >= sizeof(pthread_cond_t), "room for a condition");
    cond_init((pthread_cond_t*)c->room);
}
BOOL SleepConditionVariableCS(CONDITION_VARIABLE* c, CRITICAL_SECTION* s, DWORD ms) {
    return cond_wait((pthread_cond_t*)c->room, (pthread_mutex_t*)s->room, ms) == 0;
}
void WakeAllConditionVariable(CONDITION_VARIABLE* c) { pthread_cond_broadcast((pthread_cond_t*)c->room); }

/* ---- handles: threads, events and folder listings ---- */
enum { H_THREAD = 0x54485244, H_EVENT, H_FIND };
typedef struct Handle {
    int kind, refs;                 /* a thread holds its own handle until it ends */
    pthread_mutex_t lock;
    pthread_cond_t cond;
    int set, manual;                /* an event that was set; a thread that has ended */
    pthread_t thread;
    int started;
    LPTHREAD_START_ROUTINE func;
    void* arg;
    CONTEXT where;                  /* SuspendThread */
    volatile int where_known;
    DIR* dir;                       /* FindFirstFile */
    char folder[MAX_PATH], pattern[256];
} Handle;
static Handle s_main = {H_THREAD, 1000000, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER};
static __thread Handle* s_self;

static Handle* handle_new(int kind) {
    Handle* h = (Handle*)calloc(1, sizeof *h);
    h->kind = kind;
    h->refs = 1;
    pthread_mutex_init(&h->lock, NULL);
    cond_init(&h->cond);
    return h;
}
static void handle_drop(Handle* h) {
    if (__atomic_sub_fetch(&h->refs, 1, __ATOMIC_ACQ_REL)) return;
    if (h->dir) closedir(h->dir);
    pthread_mutex_destroy(&h->lock);
    pthread_cond_destroy(&h->cond);
    free(h);
}
static void handle_set(Handle* h) {
    pthread_mutex_lock(&h->lock);
    h->set = 1;
    pthread_cond_broadcast(&h->cond);
    pthread_mutex_unlock(&h->lock);
}
static void* thread_run(void* p) {
    Handle* h = (Handle*)p;
    s_self = h;
    h->func(h->arg);
    handle_set(h);
    handle_drop(h);
    return NULL;
}
static int thread_start(Handle* h, size_t stack) {
    pthread_attr_t a;
    int bad;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&a, stack > (4 << 20) ? stack : 4 << 20);
    h->started = 1;
    h->refs++;
    bad = pthread_create(&h->thread, &a, thread_run, h);
    pthread_attr_destroy(&a);
    if (bad) { h->refs--; h->started = 0; }
    return !bad;
}
HANDLE CreateThread(void* attr, SIZE_T stack, LPTHREAD_START_ROUTINE f, LPVOID arg, DWORD flags, LPDWORD id) {
    Handle* h = handle_new(H_THREAD);
    h->manual = 1;
    h->func = f;
    h->arg = arg;
    if (!(flags & CREATE_SUSPENDED) && !thread_start(h, stack)) { handle_drop(h); return NULL; }
    return h;
}
DWORD ResumeThread(HANDLE t) {
    Handle* h = (Handle*)t;
    if (h->started) return 0;
    return thread_start(h, 0) ? 1 : (DWORD)-1;
}
BOOL SetThreadPriority(HANDLE t, int p) { return TRUE; }    /* needs special rights here; the sound queue is long enough without */
HANDLE GetCurrentThread(void) { return s_self ? s_self : &s_main; }
BOOL DuplicateHandle(HANDLE from, HANDLE h, HANDLE to, HANDLE* out, DWORD access, BOOL inherit, DWORD options) {
    if (h == &s_main) { s_main.thread = pthread_self(); s_main.started = 1; }
    __atomic_add_fetch(&((Handle*)h)->refs, 1, __ATOMIC_ACQ_REL);
    *out = h;
    return TRUE;
}
HANDLE CreateEventA(void* attr, BOOL manual, BOOL set, LPCSTR name) {
    Handle* h = handle_new(H_EVENT);
    h->manual = manual;
    h->set = set;
    return h;
}
BOOL SetEvent(HANDLE e) { handle_set((Handle*)e); return TRUE; }
DWORD WaitForSingleObject(HANDLE p, DWORD ms) {
    Handle* h = (Handle*)p;
    unsigned long long end = now_ns() + ms * 1000000ull;
    DWORD r = WAIT_OBJECT_0;
    pthread_mutex_lock(&h->lock);
    while (!h->set) {
        unsigned long long t = now_ns();
        if (ms != INFINITE && t >= end) { r = WAIT_TIMEOUT; break; }
        cond_wait(&h->cond, &h->lock, ms == INFINITE ? INFINITE : (DWORD)((end - t + 999999) / 1000000));
    }
    if (r == WAIT_OBJECT_0 && !h->manual) h->set = 0;
    pthread_mutex_unlock(&h->lock);
    return r;
}
BOOL CloseHandle(HANDLE h) { if (h) handle_drop((Handle*)h); return TRUE; }

/* ---- crashes and hangs ---- */
#ifdef __APPLE__
#include <sys/ucontext.h>
#endif
static void context_of(void* uc, CONTEXT* c) {
    ucontext_t* u = (ucontext_t*)uc;
#if defined(__APPLE__) && defined(__aarch64__)
    c->Rip = u->uc_mcontext->__ss.__pc; c->Rbp = u->uc_mcontext->__ss.__fp; c->Rsp = u->uc_mcontext->__ss.__sp;
#elif defined(__APPLE__)
    c->Rip = u->uc_mcontext->__ss.__rip; c->Rbp = u->uc_mcontext->__ss.__rbp; c->Rsp = u->uc_mcontext->__ss.__rsp;
#elif defined(__aarch64__)
    c->Rip = u->uc_mcontext.pc; c->Rbp = u->uc_mcontext.regs[29]; c->Rsp = u->uc_mcontext.sp;
#else
    c->Rip = (DWORD64)u->uc_mcontext.gregs[REG_RIP]; c->Rbp = (DWORD64)u->uc_mcontext.gregs[REG_RBP]; c->Rsp = (DWORD64)u->uc_mcontext.gregs[REG_RSP];
#endif
}
static LPTOP_LEVEL_EXCEPTION_FILTER s_filter;
static void on_signal(int sig, siginfo_t* si, void* uc) {
    static volatile int again;
    CONTEXT c;
    EXCEPTION_RECORD r;
    EXCEPTION_POINTERS e;
    memset(&c, 0, sizeof c);
    memset(&r, 0, sizeof r);
    if (__sync_lock_test_and_set(&again, 1)) _exit(3);      /* the report itself failed */
    context_of(uc, &c);
    r.ExceptionCode = sig == SIGSEGV || sig == SIGBUS ? EXCEPTION_ACCESS_VIOLATION : sig == SIGFPE ? 0xC0000094u : sig == SIGILL ? 0xC000001Du : 0x80000003u;
    r.ExceptionInformation[1] = (ULONG_PTR)si->si_addr;
#if defined(__linux__) && defined(__x86_64__)
    r.ExceptionInformation[0] = (((ucontext_t*)uc)->uc_mcontext.gregs[REG_ERR] & 2) != 0;
#endif
    e.ExceptionRecord = &r;
    e.ContextRecord = &c;
    if (s_filter) s_filter(&e);
    _exit(3);
}
LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) {
    static const int sigs[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};
    static char stack[256 << 10];       /* a crash can be a full stack */
    stack_t ss;
    struct sigaction a;
    int i;
    memset(&ss, 0, sizeof ss);
    ss.ss_sp = stack;
    ss.ss_size = sizeof stack;
    sigaltstack(&ss, NULL);
    memset(&a, 0, sizeof a);
    a.sa_sigaction = on_signal;
    a.sa_flags = SA_SIGINFO | SA_ONSTACK;
    for (i = 0; i < 5; i++) sigaction(sigs[i], &a, NULL);
    s_filter = f;
    return NULL;
}
static Handle* s_asked;
static void on_where(int sig, siginfo_t* si, void* uc) {
    context_of(uc, &s_asked->where);
    s_asked->where_known = 1;
    for (;;) pause();                   /* only asked by the watchdog, which ends the program */
}
DWORD SuspendThread(HANDLE t) {
    struct sigaction a;
    memset(&a, 0, sizeof a);
    a.sa_sigaction = on_where;
    a.sa_flags = SA_SIGINFO;
    sigaction(SIGUSR2, &a, NULL);
    s_asked = (Handle*)t;
    s_asked->where_known = 0;
    return pthread_kill(s_asked->thread, SIGUSR2) ? (DWORD)-1 : 0;
}
BOOL GetThreadContext(HANDLE t, CONTEXT* c) {
    int i;
    for (i = 0; i < 1000 && !((Handle*)t)->where_known; i++) Sleep(1);
    *c = ((Handle*)t)->where;
    return ((Handle*)t)->where_known;
}
BOOL IsBadReadPtr(const void* p, UINT_PTR size) {   /* a pipe refuses to copy from an address that isn't there */
    int fd[2], bad;
    if (pipe(fd)) return TRUE;
    bad = write(fd[1], p, size) != (ssize_t)size;
    close(fd[0]);
    close(fd[1]);
    return bad;
}
PRUNTIME_FUNCTION RtlLookupFunctionEntry(DWORD64 pc, DWORD64* image, void* table) { return image_base(); }
/* one step out, by the frame pointers (-fno-omit-frame-pointer) */
void* RtlVirtualUnwind(DWORD kind, DWORD64 image, DWORD64 pc, PRUNTIME_FUNCTION f, CONTEXT* c, PVOID* data, DWORD64* frame, void* more) {
    DWORD64* fp = (DWORD64*)(uintptr_t)c->Rbp;
    if (!fp || (c->Rbp & 7) || IsBadReadPtr(fp, 16)) { c->Rip = 0; return NULL; }
    c->Rip = fp[1];
    c->Rsp = c->Rbp + 16;
    c->Rbp = fp[0] > c->Rbp ? fp[0] : 0;
    if ((char*)(uintptr_t)c->Rip < image_base()) c->Rip = 0;
    return NULL;
}
__attribute__((noinline)) WORD RtlCaptureStackBackTrace(DWORD skip, DWORD count, PVOID* out, DWORD* hash) {
    DWORD64* fp = (DWORD64*)__builtin_frame_address(0);
    DWORD n = 0;
    int left = (int)skip;
    while (fp && !((uintptr_t)fp & 7) && n < count && !IsBadReadPtr(fp, 16)) {
        DWORD64* next = (DWORD64*)(uintptr_t)fp[0];
        if (left-- <= 0) out[n++] = (PVOID)(uintptr_t)fp[1];
        if (next <= fp) break;
        fp = next;
    }
    return (WORD)n;
}

/* ---- files ---- */
/* path with '/' into out; when that isn't there, each part is looked for in its folder without regard to case */
static void real_path(const char* path, char* out, size_t size) {
    struct stat st;
    char *p, *from;
    snprintf(out, size, "%s", path);
    for (p = out; *p; p++) if (*p == '\\') *p = '/';
    if (stat(out, &st) == 0) return;
    for (from = out + (*out == '/'); *from; from = p) {
        char* end = strchr(from, '/');
        char keep = end ? '/' : 0;
        if (end) *end = 0;
        p = from + strlen(from) + (keep != 0);
        if (stat(out, &st) != 0) {
            DIR* d;
            struct dirent* e;
            char dir[MAX_PATH];
            int found = 0;
            snprintf(dir, sizeof dir, "%.*s", (int)(from - out), out);
            d = opendir(dir[0] ? dir : ".");
            while (d && !found && (e = readdir(d)) != NULL)
                if (!strcasecmp(e->d_name, from)) { memcpy(from, e->d_name, strlen(from)); found = 1; }
            if (d) closedir(d);
            if (!found) { if (end) *end = keep; return; }
        }
        if (end) *end = keep;
    }
}
FILE* pc_unix_fopen(const char* path, const char* mode) {
    char real[MAX_PATH];
    char m[8];
    real_path(path, real, sizeof real);
    snprintf(m, sizeof m, "%se", mode);     /* not for curl, which lobby.c starts */
    return fopen(real, m);
}
FILE* pc_unix_freopen(const char* path, const char* mode, FILE* f) {
    char real[MAX_PATH];
    real_path(path, real, sizeof real);
    return freopen(real, mode, f);
}
FILE* _wfopen(const wchar_t* path, const wchar_t* mode) {
    char p[MAX_PATH * 4], m[8];
    WideCharToMultiByte(CP_UTF8, 0, path, -1, p, sizeof p, NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, mode, -1, m, sizeof m, NULL, NULL);
    return pc_unix_fopen(p, m);
}
DWORD GetFileAttributesA(LPCSTR path) {
    char real[MAX_PATH];
    struct stat st;
    real_path(path, real, sizeof real);
    if (stat(real, &st)) return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
BOOL CreateDirectoryA(LPCSTR path, void* attr) {
    char real[MAX_PATH];
    real_path(path, real, sizeof real);
    return mkdir(real, 0755) == 0;
}
BOOL DeleteFileA(LPCSTR path) {
    char real[MAX_PATH];
    real_path(path, real, sizeof real);
    return unlink(real) == 0;
}
static void sync_file(const char* path) {
    FILE* f = fopen(path, "rb");
    if (f) { fsync(fileno(f)); fclose(f); }
}
BOOL MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags) {
    char a[MAX_PATH], b[MAX_PATH];
    struct stat st;
    real_path(from, a, sizeof a);
    real_path(to, b, sizeof b);
    if (!(flags & MOVEFILE_REPLACE_EXISTING) && stat(b, &st) == 0) { errno = EEXIST; return FALSE; }
    if (flags & MOVEFILE_WRITE_THROUGH) sync_file(a);
    return rename(a, b) == 0;
}

static int matches(const char* pat, const char* s) {        /* * and ?, any case */
    for (; *pat; pat++, s++) {
        if (*pat == '*') {
            for (;; s++) {
                if (matches(pat + 1, s)) return 1;
                if (!*s) return 0;
            }
        }
        if (!*s || (*pat != '?' && tolower((unsigned char)*pat) != tolower((unsigned char)*s))) return 0;
    }
    return !*s;
}
BOOL FindNextFileA(HANDLE p, WIN32_FIND_DATAA* d) {
    Handle* h = (Handle*)p;
    struct dirent* e;
    while ((e = readdir(h->dir)) != NULL) {
        char path[MAX_PATH + 300];
        struct stat st;
        if (!matches(h->pattern, e->d_name)) continue;
        snprintf(path, sizeof path, "%s/%s", h->folder, e->d_name);
        if (stat(path, &st)) continue;
        memset(d, 0, sizeof *d);
        d->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
        d->nFileSizeLow = (DWORD)st.st_size;
        d->nFileSizeHigh = (DWORD)((unsigned long long)st.st_size >> 32);
        {   /* since 1601, in tenths of a microsecond */
            unsigned long long t = ((unsigned long long)st.st_mtime + 11644473600ull) * 10000000ull;
#ifdef __linux__
            t += (unsigned long long)st.st_mtim.tv_nsec / 100;
#endif
            d->ftLastWriteTime.dwLowDateTime = (DWORD)t;
            d->ftLastWriteTime.dwHighDateTime = (DWORD)(t >> 32);
        }
        snprintf(d->cFileName, sizeof d->cFileName, "%s", e->d_name);
        return TRUE;
    }
    return FALSE;
}
HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA* d) {
    char all[MAX_PATH], *slash;
    Handle* h = handle_new(H_FIND);
    snprintf(all, sizeof all, "%s", pattern);
    for (slash = all; *slash; slash++) if (*slash == '\\') *slash = '/';
    slash = strrchr(all, '/');
    snprintf(h->pattern, sizeof h->pattern, "%s", slash ? slash + 1 : all);
    if (!strcmp(h->pattern, "*.*")) strcpy(h->pattern, "*");
    if (slash) *slash = 0;
    real_path(slash ? all : ".", h->folder, sizeof h->folder);
    h->dir = opendir(h->folder);
    if (!h->dir || !FindNextFileA(h, d)) { handle_drop(h); return INVALID_HANDLE_VALUE; }
    return h;
}
static void find_wide(const WIN32_FIND_DATAA* a, WIN32_FIND_DATAW* w) {
    memset(w, 0, sizeof *w);
    w->dwFileAttributes = a->dwFileAttributes;
    w->nFileSizeLow = a->nFileSizeLow;
    w->nFileSizeHigh = a->nFileSizeHigh;
    MultiByteToWideChar(CP_UTF8, 0, a->cFileName, -1, w->cFileName, MAX_PATH);
}
HANDLE FindFirstFileW(LPCWSTR pattern, WIN32_FIND_DATAW* d) {
    char p[MAX_PATH * 4];
    WIN32_FIND_DATAA a;
    HANDLE h;
    WideCharToMultiByte(CP_UTF8, 0, pattern, -1, p, sizeof p, NULL, NULL);
    h = FindFirstFileA(p, &a);
    if (h != INVALID_HANDLE_VALUE) find_wide(&a, d);
    return h;
}
BOOL FindNextFileW(HANDLE h, WIN32_FIND_DATAW* d) {
    WIN32_FIND_DATAA a;
    if (!FindNextFileA(h, &a)) return FALSE;
    find_wide(&a, d);
    return TRUE;
}
BOOL FindClose(HANDLE h) { handle_drop((Handle*)h); return TRUE; }

/* ---- settings files (.ini) ---- */
static char* ini_read(const char* path) {       /* the whole file, or an empty text */
    FILE* f = pc_unix_fopen(path, "rb");
    char* t;
    long n = 0;
    if (f) { fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); }
    if (n < 0) n = 0;
    t = (char*)calloc(1, (size_t)n + 1);
    if (f) { n = (long)fread(t, 1, (size_t)n, f); t[n] = 0; fclose(f); }
    return t;
}
static char* line_end(char* p) { p += strcspn(p, "\n"); return *p ? p + 1 : p; }
/* the line of key in [sect] ([*from, *to) with its line end) and its value; 0 when it isn't there, and then *from is where
 * a new line belongs, or NULL when the section is missing too */
static int ini_find(char* t, const char* sect, const char* key, char** from, char** to, char** value) {
    char *p, *next, *last = NULL;
    int in = 0;
    size_t nk = strlen(key), ns = strlen(sect);
    for (p = t; *p; p = next) {
        char* q = p + strspn(p, " \t\xEF\xBB\xBF");
        next = line_end(p);
        if (*q == '[') {
            if (in) break;
            q += 1 + strspn(q + 1, " \t");
            in = !strncasecmp(q, sect, ns) && q[ns + strspn(q + ns, " \t")] == ']';
            if (in) last = next;
            continue;
        }
        if (!in) continue;
        if (*q != '\r' && *q != '\n' && *q) last = next;
        if (!strncasecmp(q, key, nk) && q[nk + strspn(q + nk, " \t")] == '=') {
            *from = p;
            *to = next;
            q += nk + strspn(q + nk, " \t") + 1;
            *value = q + strspn(q, " \t");
            return 1;
        }
    }
    *from = *to = last;
    return 0;
}
DWORD GetPrivateProfileStringA(LPCSTR sect, LPCSTR key, LPCSTR def, LPSTR out, DWORD size, LPCSTR path) {
    char *t = ini_read(path), *a, *b, *v;
    if (ini_find(t, sect, key, &a, &b, &v)) {
        size_t n = strcspn(v, "\r\n");
        while (n && (v[n - 1] == ' ' || v[n - 1] == '\t')) n--;
        if (n > 1 && (v[0] == '"' || v[0] == '\'') && v[n - 1] == v[0]) { v++; n -= 2; }
        snprintf(out, size, "%.*s", (int)n, v);
    } else {
        snprintf(out, size, "%s", def ? def : "");
    }
    free(t);
    return (DWORD)strlen(out);
}
UINT GetPrivateProfileIntA(LPCSTR sect, LPCSTR key, INT def, LPCSTR path) {
    char v[64];
    GetPrivateProfileStringA(sect, key, "", v, sizeof v, path);
    if (!v[0]) return (UINT)def;
    return (UINT)(!strncasecmp(v, "0x", 2) ? strtoul(v, NULL, 16) : strtoul(v, NULL, 10));
}
BOOL WritePrivateProfileStringA(LPCSTR sect, LPCSTR key, LPCSTR value, LPCSTR path) {
    char *t, *a, *b, *v, real[MAX_PATH], tmp[MAX_PATH + 8];
    FILE* f;
    int had, ok;
    if (!sect || !key) return TRUE;         /* asks Windows to write its copy out; there is none here */
    t = ini_read(path);
    had = ini_find(t, sect, key, &a, &b, &v);
    if (!had && !value) { free(t); return TRUE; }
    real_path(path, real, sizeof real);
    snprintf(tmp, sizeof tmp, "%s.tmp", real);
    f = fopen(tmp, "wb");
    if (!f) { free(t); return FALSE; }
    if (!a) a = b = t + strlen(t);
    fwrite(t, 1, (size_t)(a - t), f);
    if (value) {
        if (a > t && a[-1] != '\n') fputs("\r\n", f);
        if (!had && a == t + strlen(t) && !ini_find(t, sect, key, &v, &v, &v) && !v) fprintf(f, "[%s]\r\n", sect);
        fprintf(f, "%s=%s\r\n", key, value);
    }
    fputs(b, f);
    ok = !ferror(f);
    ok = fclose(f) == 0 && ok;
    if (ok) ok = rename(tmp, real) == 0;
    if (!ok) unlink(tmp);
    free(t);
    return ok;
}
