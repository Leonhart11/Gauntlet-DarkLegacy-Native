/* The game's own memory in the older 64-bit build (build_pc.py --pointers 4). The true 64-bit one needs none of this.
 *
 * The game keeps pointers in 4 bytes (port/ptr32.py), so whatever it can point at must lie below 2 GB: the program itself
 * (its fixed address, build_pc.py), what it allocates, and the stacks of the threads that run its code. Nothing else has to:
 * Windows' and the graphics driver's DLLs and their memory go above, like in any 64-bit program. That leaves them all the room
 * they want, and recorders and overlays (OBS) the free space beside the DLLs which they need to hook in.
 *
 * pc_entry() runs before the C library and takes all free space below 2 GB (reserved, which costs no memory): one part for
 * low_alloc(), some for stacks, and the rest so that nothing else ends up there. A pointer that lost its upper half
 * therefore hits memory nobody may touch and stops the game instead of changing something.
 *
 * low_pointer_lost() is called by the check ptr32.check() builds in wherever a pointer is shortened to 4 bytes. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "host.h"
#include "lowmem.h"

#if !defined(_WIN64) || defined(PC_PTR8)     /* the 32-bit build, and the 64-bit one with 8-byte pointers: nothing to keep low */
void* low_alloc(size_t size) {
    void* p = _aligned_malloc(size ? size : 1, 32);
    if (p) memset(p, 0, size);
    return p;
}
void low_free(void* p) { _aligned_free(p); }
void* low_thread(void* func, void* arg, int suspended) {
    return CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)func, arg, suspended ? CREATE_SUSPENDED : 0, NULL);
}
void low_report(const char* when) {}
void low_tick(void) {}
#else

#define LOW_END 0x80000000ull
#define GRAIN 0x10000ull
#define MB 0x100000ull
#define ARENA_SIZE (256 * MB)
#define STACK_SIZE (1 * MB)
#define STACK_SLOT (2 * MB)
#define STACK_SLOTS 16
#define MAIN_SLOT (32 * MB)

static char* s_arena;                 /* low_alloc's part */
static size_t s_arena_used;           /* committed so far, from the start */
static char* s_slot[STACK_SLOTS];     /* reserved, each given back just before a thread is made */
static char* s_main_slot;
static int s_entry_error;             /* no room was found at the start: low_alloc says so */
static SRWLOCK s_lock = SRWLOCK_INIT, s_thread_lock = SRWLOCK_INIT, s_file_lock = SRWLOCK_INIT;

static char* reserve(size_t size) {   /* the first free place below 2 GB */
    MEMORY_BASIC_INFORMATION m;
    ULONG_PTR a = GRAIN;
    while (a < LOW_END && VirtualQuery((void*)a, &m, sizeof m)) {
        ULONG_PTR from = ((ULONG_PTR)m.BaseAddress + GRAIN - 1) & ~(GRAIN - 1), to = (ULONG_PTR)m.BaseAddress + m.RegionSize;
        if (to > LOW_END) to = LOW_END;
        if (m.State == MEM_FREE && from < to && to - from >= size) {
            char* p = (char*)VirtualAlloc((void*)from, size, MEM_RESERVE, PAGE_READWRITE);
            if (p) return p;
        }
        a = (ULONG_PTR)m.BaseAddress + m.RegionSize;
    }
    return NULL;
}

static void fill(ULONG_PTR a, ULONG_PTR end) {   /* takes what is free there, in pieces of 16 MB (Wine 9 stops at bigger ones) */
    MEMORY_BASIC_INFORMATION m;
    while (a < end && VirtualQuery((void*)a, &m, sizeof m)) {
        ULONG_PTR from = ((ULONG_PTR)m.BaseAddress + GRAIN - 1) & ~(GRAIN - 1), to = (ULONG_PTR)m.BaseAddress + m.RegionSize;
        ULONG_PTR next = to;
        if (to > end) to = end;
        if (m.State == MEM_FREE && to > (from & ~(16 * MB - 1)) + 16 * MB) next = to = (from & ~(16 * MB - 1)) + 16 * MB;
        to &= ~(GRAIN - 1);
        if (m.State == MEM_FREE && from < to) VirtualAlloc((void*)from, to - from, MEM_RESERVE, PAGE_NOACCESS);
        a = next;
    }
}

static HANDLE thread_in(char** slot, size_t slot_size, size_t stack, LPTHREAD_START_ROUTINE func, void* arg) {
    char* p = *slot;
    CONTEXT c;
    HANDLE h;
    *slot = NULL;
    VirtualFree(p, 0, MEM_RELEASE);   /* now the only free place down here, and Windows takes the lowest one */
    h = CreateThread(NULL, stack, func, arg, CREATE_SUSPENDED | STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    fill((ULONG_PTR)p, (ULONG_PTR)p + slot_size);
    if (!h) return NULL;
    c.ContextFlags = CONTEXT_CONTROL;
    if (GetThreadContext(h, &c) && c.Rsp < LOW_END) return h;
    TerminateThread(h, 0);            /* it never ran */
    CloseHandle(h);
    return NULL;
}

void* low_thread(void* func, void* arg, int suspended) {
    HANDLE h = NULL;
    int i;
    AcquireSRWLockExclusive(&s_thread_lock);
    for (i = 0; i < STACK_SLOTS && !h; i++)
        if (s_slot[i]) h = thread_in(&s_slot[i], STACK_SLOT, STACK_SIZE, (LPTHREAD_START_ROUTINE)func, arg);
    ReleaseSRWLockExclusive(&s_thread_lock);
    if (!h) host_fatal("The game found no room in memory for one of its threads.");
    if (!suspended) ResumeThread(h);
    return h;
}

int WinMainCRTStartup(void);
static DWORD WINAPI start_thread(LPVOID unused) { return (DWORD)WinMainCRTStartup(); }

/* the program starts here (build_pc.py) */
int pc_entry(void) {
    int i, here;
    s_arena = reserve(ARENA_SIZE);
    for (i = 0; i < STACK_SLOTS; i++) s_slot[i] = reserve(STACK_SLOT);
    s_main_slot = reserve(MAIN_SLOT);
    s_entry_error = !s_arena || !s_main_slot;
    fill(GRAIN, LOW_END);
    if ((ULONG_PTR)&here >= LOW_END && s_main_slot) {
        /* Windows put the first stack high (it can be told to, for all programs): the game runs on another */
        HANDLE h = thread_in(&s_main_slot, MAIN_SLOT, 8 * MB, start_thread, NULL);
        if (h) {
            DWORD code = 1;
            ResumeThread(h);
            WaitForSingleObject(h, INFINITE);
            GetExitCodeThread(h, &code);
            ExitProcess(code);
        }
    }
    return WinMainCRTStartup();
}

/* ---- the heap: blocks side by side, each with its size in front; the game takes one big one and a few small ---- */
typedef struct Block { size_t size; struct Block* next; int free; int pad; char fill[8]; } Block;   /* 32 bytes, size without it */

static Block* s_first;

void* low_alloc(size_t size) {
    Block *b, *last = NULL;
    char* p = NULL;
    size = (size + 31) & ~(size_t)31;
    if (!size) size = 32;
    AcquireSRWLockExclusive(&s_lock);
    for (b = s_first; b; last = b, b = b->next) {
        while (b->free && b->next && b->next->free) {
            b->size += sizeof *b + b->next->size;
            b->next = b->next->next;
        }
        if (b->free && b->size >= size) break;
    }
    if (!b && s_arena) {                      /* a new one at the end */
        size_t at = last ? (size_t)((char*)(last + 1) + last->size - s_arena) : 0, need = at + sizeof *b + size;
        if (need <= ARENA_SIZE) {
            size_t upto = (need + MB - 1) & ~(MB - 1);
            if (upto <= s_arena_used || VirtualAlloc(s_arena + s_arena_used, upto - s_arena_used, MEM_COMMIT, PAGE_READWRITE)) {
                if (upto > s_arena_used) s_arena_used = upto;
                b = (Block*)(s_arena + at);
                b->size = size;
                b->next = NULL;
                if (last) last->next = b; else s_first = b;
            }
        }
    }
    if (b) {
        if (b->size >= size + 2 * sizeof *b) {    /* the rest stays free */
            Block* r = (Block*)((char*)(b + 1) + size);
            r->size = b->size - size - sizeof *b;
            r->next = b->next;
            r->free = 1;
            b->size = size;
            b->next = r;
        }
        b->free = 0;
        p = (char*)(b + 1);
    }
    ReleaseSRWLockExclusive(&s_lock);
    if (p) memset(p, 0, size);
    return p;
}

void low_free(void* p) {
    if (!p) return;
    AcquireSRWLockExclusive(&s_lock);
    ((Block*)p - 1)->free = 1;
    ReleaseSRWLockExclusive(&s_lock);
}

/* ---- gdl_memory.txt ---- */
static FILE* s_file;

static void file_line(const char* fmt, ...) {
    va_list ap;
    if (!s_file) {
        char path[MAX_PATH + 16];
        host_exe_dir(path, MAX_PATH);
        strcat(path, "gdl_memory.txt");
        if (!(s_file = fopen(path, "w"))) return;
    }
    va_start(ap, fmt);
    vfprintf(s_file, fmt, ap);
    va_end(ap);
    fflush(s_file);
}

static const char* owner(void* base, DWORD type, char* out, int size) {
    char path[MAX_PATH], *name;
    int i;
    if (type == MEM_IMAGE && GetModuleFileNameA((HMODULE)base, path, sizeof path)) {
        name = strrchr(path, '\\');
        snprintf(out, size, "%s", name ? name + 1 : path);
        return out;
    }
    if (base == s_arena) return "the game's heap";
    if (base == s_main_slot) return "kept for a stack";
    for (i = 0; i < STACK_SLOTS; i++)
        if (base == s_slot[i]) return "kept for a stack";
    return type == MEM_IMAGE ? "a program file" : type == MEM_MAPPED ? "mapped" : "private";
}

typedef struct { ULONG_PTR low_free, low_other, reserved, committed, biggest, biggest_at; int blocks; } Sums;

static void survey(Sums* s, int list) {
    MEMORY_BASIC_INFORMATION m;
    ULONG_PTR a = 0, base = 0, size = 0, com = 0, prot = 0;
    DWORD type = 0;
    char name[MAX_PATH];
    memset(s, 0, sizeof *s);
    for (;;) {
        int more = VirtualQuery((void*)a, &m, sizeof m) != 0;
        ULONG_PTR ab = !more || m.State == MEM_FREE ? 0 : (ULONG_PTR)m.AllocationBase;
        if (ab != base && base) {               /* one allocation is complete */
            int ours = base < LOW_END && !com && prot == PAGE_NOACCESS;
            s->reserved += ours ? 0 : size;
            s->committed += com;
            s->blocks++;
            if (base < LOW_END && !ours) s->low_other += size;
            if (!ours && size > s->biggest) { s->biggest = size; s->biggest_at = base; }
            if (list && !ours && (size >= 16 * MB || (base < LOW_END && size >= MB)))
                file_line("  %012llX  %9.1f MB, %7.1f MB in use, protection %03lX  %s\n", (unsigned long long)base, size / 1048576.0,
                          com / 1048576.0, (unsigned long)prot, owner((void*)base, type, name, sizeof name));
        }
        if (ab != base) { base = ab; size = com = 0; prot = m.AllocationProtect; type = m.Type; }
        if (!more) break;
        if (m.State == MEM_FREE) { if (a < LOW_END) s->low_free += m.RegionSize < LOW_END ? m.RegionSize : LOW_END - a; }
        else size += m.RegionSize;
        if (m.State == MEM_COMMIT) com += m.RegionSize;
        a = (ULONG_PTR)m.BaseAddress + m.RegionSize;
    }
}

static void summary(const char* when, int list) {
    Sums s;
    AcquireSRWLockExclusive(&s_file_lock);
    file_line("%8.1f s  %s:\n", host_seconds(), when);
    survey(&s, list);
    file_line("  in all %.0f MB in use, %.0f MB reserved, %d pieces, the biggest %.0f MB at %012llX; the game's heap %.0f MB; below 2 GB %.1f MB"
              " taken, %.1f MB left open\n", s.committed / 1048576.0, s.reserved / 1048576.0, s.blocks, s.biggest / 1048576.0,
              (unsigned long long)s.biggest_at, s_arena_used / 1048576.0, s.low_other / 1048576.0, s.low_free / 1048576.0);
    ReleaseSRWLockExclusive(&s_file_lock);
}

void low_report(const char* when) {
    static int first = 1;
    if (first) {
        int here;
        first = 0;
        file_line("Where the game's memory is. Heap at %p, first stack at %p, malloc at %p, gdi32 at %p, opengl32 at %p, ntdll at %p\n", (void*)s_arena,
                  (void*)&here, (void*)s_file, (void*)GetModuleHandleA("gdi32"), (void*)GetModuleHandleA("opengl32"), (void*)GetModuleHandleA("ntdll"));
        if (s_entry_error) host_fatal("The game found no room below 2 GB in its memory.");
    }
    summary(when, 1);
}

void low_tick(void) {
    static double next = 60;
    double t = host_seconds();
    if (t < next) return;
    next = t + 180;
    summary("playing", 0);
}

/* site: "file: function -> where it goes". stop: the short pointer is kept as a pointer, so it can't go on */
__attribute__((cold, noinline)) void low_pointer_lost(void* p, const char* site, int stop) {
    static const char* seen[200];
    static int n;
    MEMORY_BASIC_INFORMATION m;
    char name[MAX_PATH];
    ULONG_PTR limits[2];
    int i;
    AcquireSRWLockExclusive(&s_file_lock);
    for (i = 0; i < n && seen[i] != site; i++) {}
    if (i == n && n < 200) {
        seen[n++] = site;
        limits[0] = (ULONG_PTR)((NT_TIB*)NtCurrentTeb())->StackLimit;
        limits[1] = (ULONG_PTR)((NT_TIB*)NtCurrentTeb())->StackBase;
        if (!VirtualQuery(p, &m, sizeof m)) memset(&m, 0, sizeof m);
        file_line("%8.1f s  POINTER ABOVE 2 GB: %p, %s (%s), %s, thread %lu\n", host_seconds(), p, site, stop ? "kept as a pointer" : "as a number",
                  (ULONG_PTR)p >= limits[0] && (ULONG_PTR)p < limits[1] ? "on this thread's stack" : !m.State || m.State == MEM_FREE ? "not memory"
                  : owner(m.AllocationBase, m.Type, name, sizeof name), GetCurrentThreadId());
        host_log("pointer above 2 GB: %p, %s\n", p, site);
    }
    ReleaseSRWLockExclusive(&s_file_lock);
    if (stop) host_fatal("The game stopped because a pointer was out of its reach (%s). Please send gdl_memory.txt, beside the game.", site);
}
#endif
