/* Gauntlet Launcher: Linux and Mac front end, for a desktop and for a Steam Deck. The UI is drawn in software and shown with SDL2,
 * which is opened when the launcher starts (the system's own), as libcurl is for downloads. Redraws only on input, resize, or
 * while something animates. A controller moves the pointer: left stick, A clicks, right stick scrolls, LB and RB change the page. */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <libproc.h>
#include <mach-o/dyld.h>
#endif
#include "app.h"
#include "hdpack.h"
#include "music.h"

#define SDL_LIST(X) \
    X(SDL_Init) X(SDL_Quit) X(SDL_GetError) X(SDL_SetHint) X(SDL_CreateWindow) X(SDL_DestroyWindow) X(SDL_GetWindowSurface) \
    X(SDL_UpdateWindowSurface) X(SDL_UpdateWindowSurfaceRects) X(SDL_SetWindowMinimumSize) X(SDL_SetWindowIcon) X(SDL_GetDisplayUsableBounds) X(SDL_GetNumVideoDisplays) \
    X(SDL_GetWindowFlags) X(SDL_PollEvent) X(SDL_WaitEventTimeout) X(SDL_WaitEvent) X(SDL_PushEvent) X(SDL_CreateRGBSurfaceWithFormatFrom) \
    X(SDL_UpperBlit) X(SDL_FillRect) X(SDL_FreeSurface) X(SDL_MapRGB) X(SDL_CreateColorCursor) X(SDL_SetCursor) X(SDL_GetDefaultCursor) \
    X(SDL_FreeCursor) X(SDL_ShowCursor) X(SDL_ShowSimpleMessageBox) X(SDL_ShowMessageBox) X(SDL_NumJoysticks) X(SDL_IsGameController) \
    X(SDL_GameControllerOpen) X(SDL_GameControllerClose) X(SDL_GameControllerGetAttached) X(SDL_GameControllerGetButton) \
    X(SDL_GameControllerGetAxis) X(SDL_GameControllerGetJoystick) X(SDL_JoystickInstanceID) X(SDL_JoystickGetDeviceInstanceID) \
    X(SDL_InitSubSystem) X(SDL_OpenAudioDevice) X(SDL_CloseAudioDevice) X(SDL_PauseAudioDevice) X(SDL_QueueAudio) X(SDL_GetQueuedAudioSize) \
    X(SDL_GetAudioDeviceStatus) X(SDL_ClearQueuedAudio) X(SDL_StopTextInput) X(SDL_CaptureMouse) X(SDL_GetKeyboardState) X(SDL_GetMouseState) X(SDL_GetKeyFromScancode)
static struct {
#define X(f) __typeof__(&f) f;
    SDL_LIST(X)
#undef X
} S;
static char g_dir[PATHMAX];                                  /* where fonts and program are: the launcher's folder, on a Mac Resources in the app */
static int load_sdl(void) {
#ifdef __APPLE__
    char own[PATHMAX + 64]; snprintf(own, sizeof own, "%s/program/lib/libSDL2-2.0.0.dylib", g_dir); void *l = dlopen(own, RTLD_NOW | RTLD_LOCAL);
#else
    void *l = dlopen("libSDL2-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
#endif
    if (!l) { fprintf(stderr, "SDL2 was not found (package libsdl2-2.0-0, SDL2 or sdl2-compat): %s\n", dlerror()); return 0; }
#define X(f) if (!(S.f = (__typeof__(&f))dlsym(l, #f))) { fprintf(stderr, "SDL2 is too old: no %s\n", #f); return 0; }
    SDL_LIST(X)
#undef X
    return 1;
}

static SDL_Window *g_wnd; static Image g_cv; static float g_scale = 1; static int g_dirty = 1, g_more /* input: a click counts in the frame after, so two are drawn */;

/* ---- files ---- */
int plat_mkdir(const char *p) { return mkdir(p, 0755) == 0 || errno == EEXIST; }
int plat_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }
long long plat_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
void plat_sleep(int ms) { usleep((useconds_t)ms * 1000); }
int plat_list(const char *dir, PlatFile **out) {
    DIR *d = opendir(dir); struct dirent *e; int n = 0, cap = 0; *out = NULL; if (!d) return 0;
    while ((e = readdir(d))) {
        char p[PATHMAX + 300]; struct stat st; if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name); if (stat(p, &st)) continue;
        if (n == cap) { PlatFile *g = realloc(*out, (cap = cap ? cap * 2 : 32) * sizeof *g); if (!g) break; *out = g; }
        PlatFile *f = &(*out)[n++]; snprintf(f->name, sizeof f->name, "%s", e->d_name);
        f->dir = S_ISDIR(st.st_mode); f->size = st.st_size; f->time = st.st_mtime;
    }
    closedir(d); return n;
}
int plat_rename(const char *a, const char *b) { return !plat_exists(b) && rename(a, b) == 0; }
unsigned char *plat_read_file(const char *p, int max, int *n) {
    struct stat st; unsigned char *d = NULL; *n = 0; FILE *f = fopen(p, "rb"); if (!f) return NULL;
    if (!fstat(fileno(f), &st) && S_ISREG(st.st_mode) && st.st_size <= max && (d = malloc((size_t)st.st_size + 1)) && fread(d, 1, (size_t)st.st_size, f) != (size_t)st.st_size) { free(d); d = NULL; }
    fclose(f); if (d) *n = (int)st.st_size; return d;
}
int plat_write_file(const char *p, const void *data, int n, long long t) {
    char tmp[PATHMAX + 8]; int back; snprintf(tmp, sizeof tmp, "%s.tmp", p); FILE *f = fopen(tmp, "wb"); if (!f) return 0;
    int ok = fwrite(data, 1, (size_t)n, f) == (size_t)n && !fflush(f) && !fsync(fileno(f)); ok = fclose(f) == 0 && ok;
    struct timespec ts[2] = { { t, 0 }, { t, 0 } }; if (ok && t) ok = !utimensat(AT_FDCWD, tmp, ts, 0);
    unsigned char *d = ok ? plat_read_file(tmp, n, &back) : NULL; ok = d && back == n && !memcmp(d, data, (size_t)n); free(d);
    if (ok && !rename(tmp, p)) return 1;
    unlink(tmp); return 0;
}
#include "try_posix.h"
#ifdef __APPLE__
int plat_in_use(const char *p) {                             /* a process runs this very file */
    struct stat a, b; static pid_t all[8192]; char x[PROC_PIDPATHINFO_MAXSIZE]; if (stat(p, &a)) return 0;
    int n = proc_listpids(PROC_ALL_PIDS, 0, all, sizeof all) / (int)sizeof all[0];
    for (int i = 0; i < n; i++) if (all[i] > 0 && all[i] != t_pid && proc_pidpath(all[i], x, sizeof x) > 0 && !stat(x, &b) && a.st_ino == b.st_ino && a.st_dev == b.st_dev) return 1;
    return 0;
}
#else
int plat_in_use(const char *p) {                             /* a process runs this very file */
    struct stat a, b; DIR *d; struct dirent *e; int on = 0; if (stat(p, &a) || !(d = opendir("/proc"))) return 0;
    while (!on && (e = readdir(d))) { char x[300]; if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
        if (t_pid && atoi(e->d_name) == t_pid) continue;       /* the bind screen's small window */
        snprintf(x, sizeof x, "/proc/%s/exe", e->d_name); on = !stat(x, &b) && a.st_ino == b.st_ino && a.st_dev == b.st_dev; }
    closedir(d); return on;
}
#endif
void plat_local_time(long long t, int v[6]) {
    time_t s = t ? (time_t)t : time(NULL); struct tm m; localtime_r(&s, &m);
    v[0] = m.tm_year + 1900; v[1] = m.tm_mon + 1; v[2] = m.tm_mday; v[3] = m.tm_hour; v[4] = m.tm_min; v[5] = m.tm_sec;
}
int plat_rmdir(const char *p) { return rmdir(p) == 0; }
long long plat_free_space(const char *p) { struct statvfs s; return statvfs(p, &s) ? -1 : (long long)s.f_bavail * (long long)s.f_frsize; }
static void *t_run(void *fn) { ((void (*)(void))fn)(); return NULL; }
int plat_thread(void (*fn)(void)) { pthread_t t; if (pthread_create(&t, NULL, t_run, (void *)fn)) return 0; pthread_detach(t); return 1; }
void plat_wake(void) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_USEREVENT; if (g_wnd) S.SDL_PushEvent(&e); }

/* ---- other programs ---- */
#ifdef __APPLE__
static int pipe2(int p[2], int f) { (void)f; if (pipe(p)) return -1; fcntl(p[0], F_SETFD, FD_CLOEXEC); fcntl(p[1], F_SETFD, FD_CLOEXEC); return 0; }
#define OPEN_WITH "/usr/bin/open"
#else
#define OPEN_WITH "xdg-open"
#endif
/* starts argv in its own group, on its own; out: gets a pipe with what it prints (it is a child then), else it is let go of.
 * Returns its process id, or 0 with errno when it could not start */
static pid_t start(char *const argv[], const char *cwd, int *out) {
    int bad[2], io[2] = { -1, -1 }, e = 0; pid_t p; if (pipe2(bad, O_CLOEXEC)) return 0;
    if (out && pipe2(io, O_CLOEXEC)) { close(bad[0]); close(bad[1]); return 0; }
    p = fork();
    if (p == 0) {
        setsid(); if (!out && (p = fork()) != 0) _exit(p < 0);
        signal(SIGPIPE, SIG_DFL);
        if (out) { dup2(io[1], 1); dup2(io[1], 2); int z = open("/dev/null", O_RDONLY); if (z >= 0) dup2(z, 0); }
        if (!cwd || !chdir(cwd)) execvp(argv[0], argv);
        e = errno; if (write(bad[1], &e, sizeof e) < 0) {} _exit(127);
    }
    e = p < 0 ? errno : 0; close(bad[1]); if (out) close(io[1]);
    if (p > 0 && read(bad[0], &e, sizeof e) == (ssize_t)sizeof e) { waitpid(p, NULL, 0); p = 0; }
    else if (p > 0 && !out) waitpid(p, NULL, 0);
    close(bad[0]); if (p <= 0) { if (out) close(io[0]); errno = e; return 0; }
    if (out) *out = io[0];
    return p;
}
int plat_run(const char *exe, const char *args, const char *cwd, char *err, int cap) {
    char cmd[PATHMAX]; snprintf(cmd, sizeof cmd, "exec \"$0\" %s", args ? args : "");
    char *av[] = { "sh", "-c", cmd, (char *)exe, NULL };
    if (access(exe, X_OK)) chmod(exe, 0755);                 /* a copy over a USB drive can lose the mark */
    if (access(exe, X_OK) || !start(av, cwd, NULL)) { snprintf(err, (size_t)cap, "Couldn't start %s (%s).", exe, strerror(errno)); return 0; }
    return 1;
}
void plat_open_folder(const char *p) { char *av[] = { OPEN_WITH, (char *)p, NULL }; start(av, NULL, NULL); }

/* one line a program printed; the window stays alive meanwhile. -1: it is not there */
static void present(void);
static int ask(char *const argv[], char *out, int cap) {
    int fd, n = 0, st = 0; pid_t p = start(argv, NULL, &fd); if (!p) return -1;
    fcntl(fd, F_SETFL, O_NONBLOCK); out[0] = 0;
    for (;;) {
        char b[512]; int k = (int)read(fd, b, sizeof b); SDL_Event e;
        if (k > 0) { for (int i = 0; i < k; i++) if (n < cap - 1) out[n++] = b[i]; continue; }
        if (k == 0 || (errno != EAGAIN && errno != EINTR)) break;
        if (g_wnd) { while (S.SDL_PollEvent(&e)) if (e.type == SDL_WINDOWEVENT || e.type == SDL_USEREVENT) g_dirty = 1; if (g_cv.w) present(); }
        plat_sleep(30);
    }
    close(fd); waitpid(p, &st, 0); out[n] = 0;
    char *l = strrchr(out, '\n'); if (l && !l[1]) *l = 0;         /* (messages of the toolkit can come before the answer) */
    l = strrchr(out, '\n'); if (l) memmove(out, l + 1, strlen(l + 1) + 1);
    if (out[0] != '/') out[0] = 0;
    return WIFEXITED(st) && !WEXITSTATUS(st) && out[0];
}
int plat_find_disc(char *out, int cap) {
    char x[PATHMAX + 32]; snprintf(x, sizeof x, "%s/program/gauntlet_dl", g_dir); char *av[] = { x, "-finddisc", NULL }; return ask(av, out, cap) == 1;
}
#ifdef __APPLE__
static int pick(char *out, int cap, const char *title, const char *what, const char *patterns) {       /* the system's own window, asked for in its script language */
    char buf[PATHMAX * 4]; (void)patterns;
    char *av[] = { "/usr/bin/osascript", "-e", "on run a", "-e", "activate", "-e",
        what ? "POSIX path of (choose file with prompt (item 1 of a))" : "POSIX path of (choose folder with prompt (item 1 of a))", "-e", "end run", (char *)title, NULL };
    if (ask(av, buf, sizeof buf) != 1 || (int)strlen(buf) >= cap) return 0;
    snprintf(out, (size_t)cap, "%s", buf); return 1;
}
#else
static int pick(char *out, int cap, const char *title, const char *what, const char *patterns) {       /* what: NULL for a folder */
    char t[PATHMAX], f[600], buf[PATHMAX * 4]; const char *home = getenv("HOME"); int r, kde = getenv("KDE_FULL_SESSION") != NULL; if (!home) home = "/";
    for (int i = 0; i < 2; i++) {
        if (i == !kde) {
            char *av[] = { "kdialog", "--title", (char *)title, what ? "--getopenfilename" : "--getexistingdirectory", (char *)home, NULL, NULL };
            if (what) { int k = snprintf(f, sizeof f, "%.200s (", what); for (const char *q = patterns; *q && k < 580; q++) f[k++] = *q == ';' ? ' ' : *q; f[k++] = ')'; f[k] = 0;
                char *o = strchr(f, '('), *c = strstr(f, " ("); if (o && c && strrchr(f, '(') != o) { char *z = strrchr(f, '('); *c = 0; snprintf(t, sizeof t, "%s %s", f, z); snprintf(f, sizeof f, "%s", t); } av[5] = f; }
            r = ask(av, buf, sizeof buf);
        } else {
            snprintf(t, sizeof t, "--title=%s", title); char *av[] = { "zenity", "--file-selection", t, what ? f : "--directory", NULL };
            if (what) { int k = snprintf(f, sizeof f, "--file-filter=Disc |"); for (const char *q = patterns; *q && k < 580; q++) f[k++] = *q == ';' ? ' ' : *q; f[k] = 0; }
            r = ask(av, buf, sizeof buf);
        }
        if (r >= 0) { if (r) snprintf(out, (size_t)cap, "%s", buf); return r && (int)strlen(buf) < cap; }
    }
    if (what && plat_find_disc(out, cap)) return 1;
    S.SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Gauntlet Launcher", what ?
        "There is no window to choose a file here (kdialog or zenity).\nPut your disc image into Downloads and press Browse again: it is found there."
        : "There is no window to choose a folder here (kdialog or zenity).", g_wnd);
    return 0;
}
#endif
int plat_pick_folder(char *out, int cap, const char *title) { return pick(out, cap, title, NULL, NULL); }
int plat_pick_file(char *out, int cap, const char *title, const char *what, const char *patterns) { return pick(out, cap, title, what, patterns); }

/* ---- captured child process (the setup), stopped as a whole group ---- */
static pid_t p_pid; static int p_fd = -1, p_code, p_alive, p_len; static char p_buf[65536];
int proc_start(const char *cmdline, const char *cwd, char *err, int cap) {
    if (p_alive) { snprintf(err, (size_t)cap, "Another task is still running."); return 0; }
    char *av[] = { "sh", "-c", (char *)cmdline, NULL };
    if (!(p_pid = start(av, cwd, &p_fd))) { snprintf(err, (size_t)cap, "Couldn't start it (%s).", strerror(errno)); return 0; }
    fcntl(p_fd, F_SETFL, O_NONBLOCK); p_alive = 1; p_len = p_code = 0; return 1;
}
static void p_pump(void) {
    while (p_alive) {
        if (p_len == (int)sizeof p_buf) { memmove(p_buf, p_buf + 4096, sizeof p_buf - 4096); p_len -= 4096; }
        int st, n = (int)read(p_fd, p_buf + p_len, sizeof p_buf - (size_t)p_len);
        if (n > 0) { p_len += n; continue; }
        if (n < 0 && (errno == EAGAIN || errno == EINTR)) return;
        close(p_fd); p_fd = -1; p_code = waitpid(p_pid, &st, 0) == p_pid && WIFEXITED(st) ? WEXITSTATUS(st) : 1; p_alive = 0;
    }
}
int proc_running(void) { p_pump(); return p_alive; }
int proc_exit_code(void) { return p_code; }
int proc_read_line(char *out, int cap) {
    p_pump();
    for (int i = 0; i <= p_len; i++) if (i < p_len ? p_buf[i] == '\n' || p_buf[i] == '\r' : !p_alive && p_len > 0) {
        int l = i < cap - 1 ? i : cap - 1, k = i < p_len ? i + 1 : i; memcpy(out, p_buf, (size_t)l); out[l] = 0; memmove(p_buf, p_buf + k, (size_t)(p_len - k)); p_len -= k; return 1; }
    return 0;
}
void proc_kill(void) { if (p_alive) kill(-p_pid, SIGTERM); }

/* ---- downloads, with the system's libcurl ---- */
static atomic_int n_stop; static int (*n_sink)(const void *, int); static void *n_c; static long (*n_info)(void *, int, ...);
static size_t n_write(char *d, size_t a, size_t b, void *u) {
    long code = 0; int n = (int)(a * b); (void)u; n_info(n_c, 0x200002 /* CURLINFO_RESPONSE_CODE */, &code);
    return (code == 200 || code == 206) && n && !n_sink(d, n) ? 0 : (size_t)n;
}
static int n_progress(void *u, long long a, long long b, long long c, long long d) { (void)u; (void)a; (void)b; (void)c; (void)d; return atomic_load(&n_stop); }
void plat_http_cancel(void) { atomic_store(&n_stop, 1); }
int plat_http_get(const char *url, long long from, int *status, int (*sink)(const void *, int)) {
    static void *l; static void *(*init)(void); static int (*set)(void *, int, ...), (*run)(void *); static void (*end)(void *);
    static const char *const names[] = { "libcurl.so.4", "libcurl-gnutls.so.4", "libcurl.so", "/usr/lib/libcurl.4.dylib" }; long code = 0; char range[40]; int ok;
    *status = 0; atomic_store(&n_stop, 0);
    for (int i = 0; !l && i < 4; i++) l = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
    if (!l) return 0;
    init = (void *(*)(void))dlsym(l, "curl_easy_init"); set = (int (*)(void *, int, ...))dlsym(l, "curl_easy_setopt"); run = (int (*)(void *))dlsym(l, "curl_easy_perform");
    end = (void (*)(void *))dlsym(l, "curl_easy_cleanup"); n_info = (long (*)(void *, int, ...))dlsym(l, "curl_easy_getinfo");
    if (!init || !set || !run || !end || !n_info || !(n_c = init())) return 0;
    n_sink = sink;
    set(n_c, 10002 /* URL */, url); set(n_c, 10018 /* USERAGENT */, "GauntletLauncher"); set(n_c, 52 /* FOLLOWLOCATION */, 1L); set(n_c, 68 /* MAXREDIRS */, 10L);
    set(n_c, 181 /* PROTOCOLS */, 2L /* https */); set(n_c, 182 /* REDIR_PROTOCOLS */, 2L); set(n_c, 99 /* NOSIGNAL */, 1L);
    set(n_c, 78 /* CONNECTTIMEOUT */, 15L); set(n_c, 19 /* LOW_SPEED_LIMIT */, 1L); set(n_c, 20 /* LOW_SPEED_TIME */, 30L);
    set(n_c, 20011 /* WRITEFUNCTION */, n_write); set(n_c, 20219 /* XFERINFOFUNCTION */, n_progress); set(n_c, 43 /* NOPROGRESS */, 0L);
    if (from > 0) { snprintf(range, sizeof range, "%lld-", from); set(n_c, 10007 /* RANGE */, range); }
    ok = run(n_c) == 0; n_info(n_c, 0x200002, &code); *status = (int)code; end(n_c); n_c = NULL;
    return ok && (code == 200 || code == 206);
}

/* ---- the music's sound output ---- */
static SDL_AudioDeviceID a_dev; static int a_rate;
int plat_audio_open(int rate) {
    SDL_AudioSpec w; memset(&w, 0, sizeof w); w.freq = rate; w.format = AUDIO_S16LSB; w.channels = 2; w.samples = 1024;
    if (S.SDL_InitSubSystem(SDL_INIT_AUDIO) || !(a_dev = S.SDL_OpenAudioDevice(NULL, 0, &w, NULL, 0))) return 0;
    a_rate = rate; S.SDL_PauseAudioDevice(a_dev, 0); return 1;
}
static int a_wait(int frames) {                              /* until at most this much is queued; 0: the device stands still */
    Uint32 q, was = 0; for (int k = 0; (q = S.SDL_GetQueuedAudioSize(a_dev)) > (Uint32)frames * 4; k++) {
        if (q != was) { was = q; k = 0; }
        if (k == 200 || S.SDL_GetAudioDeviceStatus(a_dev) == SDL_AUDIO_STOPPED) return 0;
        plat_sleep(5); }
    return 1;
}
int plat_audio_write(const short *pcm, int frames) { return a_wait(a_rate / 5) && S.SDL_GetAudioDeviceStatus(a_dev) != SDL_AUDIO_STOPPED && !S.SDL_QueueAudio(a_dev, pcm, (Uint32)frames * 4); }
void plat_audio_close(void) { a_wait(0); S.SDL_ClearQueuedAudio(a_dev); S.SDL_CloseAudioDevice(a_dev); a_dev = 0; }

int plat_monitor_count(void) { int n = S.SDL_GetNumVideoDisplays(); return n > 0 ? n : 1; }

/* ---- controllers: binding a button on the Controls page (as XInput's bits), and the pointer ---- */
#define PADS 8
static struct { SDL_GameController *gc; SDL_JoystickID id; } g_pad[PADS];
static struct { int on, a; unsigned was; float x, y; long long last, used; } g_ptr;      /* on: the pointer is the controller's now */
static void pads_look(void) {
    int n = S.SDL_NumJoysticks();
    for (int k = 0; k < PADS; k++) if (g_pad[k].gc && !S.SDL_GameControllerGetAttached(g_pad[k].gc)) { S.SDL_GameControllerClose(g_pad[k].gc); g_pad[k].gc = NULL; }
    for (int i = 0; i < n; i++) { int k, slot = -1; SDL_JoystickID id = S.SDL_JoystickGetDeviceInstanceID(i); if (!S.SDL_IsGameController(i)) continue;
        for (k = 0; k < PADS; k++) { if (g_pad[k].gc && g_pad[k].id == id) break; if (!g_pad[k].gc && slot < 0) slot = k; }
        if (k == PADS && slot >= 0 && (g_pad[slot].gc = S.SDL_GameControllerOpen(i))) g_pad[slot].id = S.SDL_JoystickInstanceID(S.SDL_GameControllerGetJoystick(g_pad[slot].gc)); }
}
static int axis(int a) { int m = 0; for (int k = 0; k < PADS; k++) if (g_pad[k].gc) { int v = S.SDL_GameControllerGetAxis(g_pad[k].gc, (SDL_GameControllerAxis)a); if (abs(v) > abs(m)) m = v; } return m; }
unsigned plat_pad_buttons(void) {
    static const unsigned mask[15] = { 0x1000, 0x2000, 0x4000, 0x8000, 0x20, 0, 0x10, 0x40, 0x80, 0x100, 0x200, 1, 2, 4, 8 };
    unsigned b = 0;
    for (int k = 0; k < PADS; k++) if (g_pad[k].gc) for (int i = 0; i < 15; i++) if (S.SDL_GameControllerGetButton(g_pad[k].gc, (SDL_GameControllerButton)i)) b |= mask[i];
    return b | (axis(4) > 160 * 128 ? PADB_LT : 0) | (axis(5) > 160 * 128 ? PADB_RT : 0);
}
static float stick(int a) { float v = axis(a) / 32767.f, m = v < 0 ? -v : v; return m < .2f ? 0 : (v < 0 ? -1 : 1) * (m - .2f) * (m - .2f) / .64f; }
static void key_event(int key, int vk) { Event e = { 0 }; e.type = EV_KEY; e.key = key; e.vk = vk; ui_event(&e); if (!ui_quiet(&e)) g_dirty = g_more = 1; }
static int pad_step(void) {                                  /* 1 while a stick is held, so the next look comes soon */
    long long now = plat_now_ms(); float dt = now - g_ptr.last > 50 ? .016f : (now - g_ptr.last) / 1000.f; Event e = { 0 }; int any = 0;
    unsigned b = plat_pad_buttons(), fresh = b & ~g_ptr.was; g_ptr.last = now; g_ptr.was = b;
    float x = stick(0), y = stick(1), w = stick(3);
    if (b || x != 0 || y != 0 || w != 0) g_ptr.used = now;
    if (ui_binding()) return 0;                              /* the Controls page takes the buttons */
    if (x != 0 || y != 0) {
        g_ptr.on = any = 1; g_ptr.x += x * 1500 * dt; g_ptr.y += y * 1500 * dt;
        if (g_ptr.x < 0) g_ptr.x = 0; if (g_ptr.x > LW - 1) g_ptr.x = LW - 1; if (g_ptr.y < 0) g_ptr.y = 0; if (g_ptr.y > LH - 1) g_ptr.y = LH - 1;
        e.type = EV_MOVE; e.x = g_ptr.x; e.y = g_ptr.y; ui_event(&e); g_dirty = g_more = 1; }
    if (w != 0) { any = 1; e.type = EV_WHEEL; e.wheel = -w * 14 * dt; ui_event(&e); g_dirty = g_more = 1; }
    if (fresh & 0x1000 && !g_ptr.a) { g_ptr.on = g_ptr.a = 1; e.type = EV_MOVE; e.x = g_ptr.x; e.y = g_ptr.y; ui_event(&e); e.type = EV_DOWN; e.vk = 1; ui_event(&e); g_dirty = g_more = 1; }
    if (!(b & 0x1000) && g_ptr.a) { g_ptr.a = 0; e.type = EV_UP; e.x = g_ptr.x; e.y = g_ptr.y; ui_event(&e); g_dirty = g_more = 1; }
    if (fresh & (0x100 | 1)) key_event(K_UP, 0);
    if (fresh & (0x200 | 2)) key_event(K_DOWN, 0);
    if (fresh & 4) key_event(K_LEFT, 0);
    if (fresh & 8) key_event(K_RIGHT, 0);
    return any;
}

/* ---- the mouse pointer: Dark Legacy's own gauntlet, as in plat_win32.c (keep the two alike). Before the game is set up its
 * pictures come from the launcher's copy of the program. ---- */
#define PT_CELL 128
static SDL_Cursor *pt_cur; static Image pt_atlas, pt_im; static char pt_from[PATHMAX];
static Image pointer_make(const Image *im, int style, int px) {
    int cell = 24 + style * 10 + (px > 80) * 5 + (style == 3) * 3, ax = cell % 8 * PT_CELL, ay = cell / 8 * PT_CELL; Image o = img_new(px, px); float st = (float)PT_CELL / px;
    for (int y = 0; y < px; y++) for (int x = 0; x < px; x++) {     /* the average of the cell's pixels under this one, by overlap and alpha */
        float s[4] = { 0 }, x0 = x * st, x1 = x0 + st, y0 = y * st, y1 = y0 + st;
        for (int sy = (int)y0; sy < PT_CELL && sy < y1; sy++) for (int sx = (int)x0; sx < PT_CELL && sx < x1; sx++) {
            uint32_t p = im->px[(ay + sy) * im->w + ax + sx];
            float w = ((x1 < sx + 1 ? x1 : sx + 1) - (x0 > sx ? x0 : sx)) * ((y1 < sy + 1 ? y1 : sy + 1) - (y0 > sy ? y0 : sy)) * (p >> 24);
            s[0] += (p >> 16 & 255) * w; s[1] += (p >> 8 & 255) * w; s[2] += (p & 255) * w; s[3] += w; }
        float a = s[3] > 0 ? s[3] : 1;
        o.px[y * px + x] = RGBA((int)(s[0] / a + .5f), (int)(s[1] / a + .5f), (int)(s[2] / a + .5f), (int)(s[3] / (st * st) + .5f)); }
    return o;
}
static SDL_Surface *surface(const Image *im) { return S.SDL_CreateRGBSurfaceWithFormatFrom(im->px, im->w, im->h, 32, im->w * 4, SDL_PIXELFORMAT_ARGB8888); }
static void pointer_update(void) {                                   /* after every drawn frame: another finish, window size or game folder? */
    static int style = -1, size; const char *in = g_games[0].install; char f[PATHMAX + 64];
    int fresh = strcmp(in, pt_from) != 0 || style < 0;
    if (fresh) { snprintf(pt_from, sizeof pt_from, "%s", in); img_free(&pt_atlas); memset(&pt_atlas, 0, sizeof pt_atlas);
        snprintf(f, sizeof f, "%s/prompts.png", in); if (!*in || !plat_exists(f)) snprintf(f, sizeof f, "%s/program/prompts.png", g_dir);
        if (plat_exists(f)) pt_atlas = img_load(f);
        if (pt_atlas.w && (pt_atlas.w != 8 * PT_CELL || pt_atlas.h < 8 * PT_CELL)) { img_free(&pt_atlas); memset(&pt_atlas, 0, sizeof pt_atlas); } }
    snprintf(f, sizeof f, "%s/graphics.ini", in); int s = *in ? ini_geti(f, "Graphics", "Cursor", 0) : 0; if (s < 0 || s > 3) s = 0;
    int px = g_cv.h * 60 / 1080; if (px < 32) px = 32; if (px > PT_CELL) px = PT_CELL;   /* the game's size in a picture this high */
    if (!fresh && s == style && px == size) return;
    style = s; size = px; SDL_Cursor *old = pt_cur; pt_cur = NULL; img_free(&pt_im); memset(&pt_im, 0, sizeof pt_im);
    if (pt_atlas.w) { pt_im = pointer_make(&pt_atlas, s, px); SDL_Surface *f2 = surface(&pt_im); if (f2) { pt_cur = S.SDL_CreateColorCursor(f2, 6 * px / PT_CELL, 6 * px / PT_CELL); S.SDL_FreeSurface(f2); } }
    S.SDL_SetCursor(pt_cur ? pt_cur : S.SDL_GetDefaultCursor()); if (old) S.SDL_FreeCursor(old);
}

/* ---- the window ---- */
static void resize(int w, int h) {
    if (w < 64 || h < 64) return;
    float sx = (float)w / LW, sy = (float)h / LH; g_scale = sx < sy ? sx : sy;
    int cw = (int)(LW * g_scale + .5f), ch = (int)(LH * g_scale + .5f);
    if (cw != g_cv.w || ch != g_cv.h) { img_free(&g_cv); g_cv = img_new(cw, ch); }
    g_dirty = 1;
}
static void present(void) {
    SDL_Surface *s = S.SDL_GetWindowSurface(g_wnd), *c = s && g_cv.w ? surface(&g_cv) : NULL; if (!c) return;
    SDL_Rect r = { (s->w - g_cv.w) / 2, (s->h - g_cv.h) / 2, g_cv.w, g_cv.h };
    S.SDL_FillRect(s, NULL, S.SDL_MapRGB(s->format, 0x14, 0x13, 0x0f)); S.SDL_UpperBlit(c, NULL, s, &r); S.SDL_FreeSurface(c);
    if (g_ptr.on && pt_im.w && (c = surface(&pt_im))) {              /* the controller's pointer is drawn: a system may hide its own */
        SDL_Rect p = { (s->w - g_cv.w) / 2 + (int)(g_ptr.x * g_scale) - 6 * pt_im.w / PT_CELL, (s->h - g_cv.h) / 2 + (int)(g_ptr.y * g_scale) - 6 * pt_im.w / PT_CELL, 0, 0 };
        S.SDL_UpperBlit(c, NULL, s, &p); S.SDL_FreeSurface(c); }
    S.SDL_UpdateWindowSurface(g_wnd);
}
static void present_part(const int part[4]) {
    SDL_Surface *s = S.SDL_GetWindowSurface(g_wnd), *c = s && g_cv.w ? surface(&g_cv) : NULL; if (!c) return;
    SDL_Rect from = { part[0], part[1], part[2], part[3] }, to = { (s->w - g_cv.w) / 2 + part[0], (s->h - g_cv.h) / 2 + part[1], part[2], part[3] };
    S.SDL_UpperBlit(c, &from, s, &to); S.SDL_FreeSurface(c); S.SDL_UpdateWindowSurfaceRects(g_wnd, &to, 1);
}
static void to_logical(int x, int y, Event *e) {
    SDL_Surface *s = S.SDL_GetWindowSurface(g_wnd); float ox = s ? (s->w - g_cv.w) / 2.f : 0, oy = s ? (s->h - g_cv.h) / 2.f : 0;
    e->x = (x - ox) / g_scale; e->y = (y - oy) / g_scale; g_ptr.x = e->x; g_ptr.y = e->y;
}
/* the Windows codes of keys, for the game's controls.ini (the same table as vk_of in port/unix/win_media.c) */
static int vk_of(SDL_Keysym k) {
    static const struct { SDL_Scancode sc; int vk; } fixed[] = {
        { SDL_SCANCODE_RETURN, 13 }, { SDL_SCANCODE_KP_ENTER, 13 }, { SDL_SCANCODE_ESCAPE, 27 }, { SDL_SCANCODE_BACKSPACE, 8 }, { SDL_SCANCODE_TAB, 9 },
        { SDL_SCANCODE_SPACE, 32 }, { SDL_SCANCODE_PAGEUP, 33 }, { SDL_SCANCODE_PAGEDOWN, 34 }, { SDL_SCANCODE_END, 35 }, { SDL_SCANCODE_HOME, 36 },
        { SDL_SCANCODE_LEFT, 37 }, { SDL_SCANCODE_UP, 38 }, { SDL_SCANCODE_RIGHT, 39 }, { SDL_SCANCODE_DOWN, 40 }, { SDL_SCANCODE_INSERT, 45 },
        { SDL_SCANCODE_DELETE, 46 }, { SDL_SCANCODE_LSHIFT, 16 }, { SDL_SCANCODE_RSHIFT, 16 }, { SDL_SCANCODE_LCTRL, 17 }, { SDL_SCANCODE_RCTRL, 17 },
        { SDL_SCANCODE_LALT, 18 }, { SDL_SCANCODE_RALT, 18 }, { SDL_SCANCODE_LGUI, 91 }, { SDL_SCANCODE_RGUI, 92 }, { SDL_SCANCODE_APPLICATION, 93 },
        { SDL_SCANCODE_CAPSLOCK, 20 }, { SDL_SCANCODE_SCROLLLOCK, 145 }, { SDL_SCANCODE_NUMLOCKCLEAR, 144 }, { SDL_SCANCODE_PAUSE, 19 }, { SDL_SCANCODE_PRINTSCREEN, 44 },
        { SDL_SCANCODE_KP_MULTIPLY, 106 }, { SDL_SCANCODE_KP_PLUS, 107 }, { SDL_SCANCODE_KP_MINUS, 109 }, { SDL_SCANCODE_KP_PERIOD, 110 },
        { SDL_SCANCODE_KP_DIVIDE, 111 }, { SDL_SCANCODE_KP_0, 96 }, { SDL_SCANCODE_NONUSBACKSLASH, 226 } };
    static const struct { int sym, vk; } typed[] = { { ';', 186 }, { '=', 187 }, { '+', 187 }, { ',', 188 }, { '-', 189 }, { '.', 190 }, { '/', 191 }, { '`', 192 },
        { '[', 219 }, { '\\', 220 }, { ']', 221 }, { '\'', 222 }, { '#', 222 }, { '<', 226 } };
    for (size_t i = 0; i < sizeof fixed / sizeof fixed[0]; i++) if (fixed[i].sc == k.scancode) return fixed[i].vk;
    if (k.scancode >= SDL_SCANCODE_F1 && k.scancode <= SDL_SCANCODE_F12) return 112 + (k.scancode - SDL_SCANCODE_F1);
    if (k.scancode >= SDL_SCANCODE_KP_1 && k.scancode <= SDL_SCANCODE_KP_9) return 97 + (k.scancode - SDL_SCANCODE_KP_1);
    if (k.sym >= 'a' && k.sym <= 'z') return 'A' + (k.sym - 'a');
    if (k.scancode >= SDL_SCANCODE_1 && k.scancode <= SDL_SCANCODE_9) return '1' + (k.scancode - SDL_SCANCODE_1);
    if (k.scancode == SDL_SCANCODE_0) return '0';
    for (size_t i = 0; i < sizeof typed / sizeof typed[0]; i++) if (typed[i].sym == k.sym) return typed[i].vk;
    if (k.scancode >= SDL_SCANCODE_A && k.scancode <= SDL_SCANCODE_Z) return 'A' + (k.scancode - SDL_SCANCODE_A);
    return 0;
}
int plat_keys(unsigned char down[256]) {
    int n = 0; memset(down, 0, 256);
    if (!g_wnd || !(S.SDL_GetWindowFlags(g_wnd) & SDL_WINDOW_INPUT_FOCUS)) return 0;
    const Uint8 *k = S.SDL_GetKeyboardState(&n);
    for (int i = 0; i < n; i++) if (k[i]) { SDL_Keysym y = { (SDL_Scancode)i, S.SDL_GetKeyFromScancode((SDL_Scancode)i), 0, 0 }; int vk = vk_of(y); if (vk > 0 && vk < 256) down[vk] = 1; }
    Uint32 b = S.SDL_GetMouseState(NULL, NULL); static const int vk[5] = { 1, 4, 2, 5, 6 };
    for (int i = 0; i < 5; i++) if (b & SDL_BUTTON(i + 1)) down[vk[i]] = 1;
    return 1;
}
int plat_handheld(void) { const char *e = getenv("SteamDeck"); return e && e[0] == '1'; }
static int sure(const char *text) {
    SDL_MessageBoxButtonData b[2] = { { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "No" }, { 0, 1, "Yes" } }; int r = 0;
    SDL_MessageBoxData d = { SDL_MESSAGEBOX_WARNING, g_wnd, "Gauntlet Launcher", text, 2, b, NULL }; return !S.SDL_ShowMessageBox(&d, &r) && r == 1;
}
static int may_close(void) {
    if (proc_running() && ui_busy() && !sure("The setup or an update is still running. Stop it and close the launcher?")) return 0;
    return !hd_downloading() || sure("The HD art is still downloading. Close the launcher? The download can go on later.");
}
static int event(const SDL_Event *v) {                       /* 0: close */
    Event e = { 0 };
    switch (v->type) {
    case SDL_QUIT: return !may_close();
    case SDL_USEREVENT: case SDL_CONTROLLERDEVICEADDED: case SDL_CONTROLLERDEVICEREMOVED: if (v->type != SDL_USEREVENT) pads_look(); g_dirty = g_more = 1; break;
    case SDL_WINDOWEVENT: g_dirty = g_more = 1;
        if (v->window.event == SDL_WINDOWEVENT_SIZE_CHANGED) { SDL_Surface *s = S.SDL_GetWindowSurface(g_wnd); if (s) resize(s->w, s->h); }
        if (v->window.event == SDL_WINDOWEVENT_LEAVE && !g_ptr.on) { e.type = EV_MOVE; e.x = e.y = -100; ui_event(&e); }
        break;
    case SDL_MOUSEMOTION: if (!v->motion.xrel && !v->motion.yrel) break;
        g_ptr.on = 0; e.type = EV_MOVE; to_logical(v->motion.x, v->motion.y, &e); ui_event(&e); if (!ui_quiet(&e)) g_dirty = g_more = 1; break;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
        int n = v->button.button, down = v->type == SDL_MOUSEBUTTONDOWN;
        if (n == SDL_BUTTON_LEFT) { S.SDL_CaptureMouse(down ? SDL_TRUE : SDL_FALSE); g_ptr.on = 0; to_logical(v->button.x, v->button.y, &e);
            e.type = EV_MOVE; ui_event(&e); e.type = down ? EV_DOWN : EV_UP; e.vk = down; ui_event(&e); }       /* (a touch comes without a move) */
        else if (down) key_event(0, n == SDL_BUTTON_RIGHT ? 2 : n == SDL_BUTTON_MIDDLE ? 4 : n == SDL_BUTTON_X1 ? 5 : 6);
        g_dirty = g_more = 1; break; }
    case SDL_MOUSEWHEEL: e.type = EV_WHEEL; e.wheel = (float)v->wheel.y * (v->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1); if (e.wheel != 0) ui_event(&e); if (!ui_quiet(&e)) g_dirty = g_more = 1; break;
    case SDL_KEYDOWN: {
        int vk = vk_of(v->key.keysym); if (!vk || (vk == 115 && v->key.keysym.mod & KMOD_ALT)) break;
        if (!ui_binding() && plat_now_ms() - g_ptr.used < 200) break;    /* Steam's desktop layout sends a key with every button of a Deck */
        if (v->key.repeat && vk != 38 && vk != 40) break;
        key_event(vk == 38 ? K_UP : vk == 40 ? K_DOWN : vk == 37 ? K_LEFT : vk == 39 ? K_RIGHT : vk == 13 ? K_ENTER : vk == 27 ? K_ESC : vk == 9 ? K_TAB : 0, vk); break; }
    default: break;
    }
    return 1;
}

int main(void) {
    char data[PATHMAX + 64], ico[PATHMAX + 32];
#ifdef __APPLE__                                              /* the app itself stays as it was signed: everything it writes goes to the user's Library */
    char raw[PATHMAX]; uint32_t rn = sizeof raw; const char *home = getenv("HOME"); if (_NSGetExecutablePath(raw, &rn) || !realpath(raw, g_dir) || !home) return 1;
    *strrchr(g_dir, '/') = 0; char *up = strrchr(g_dir, '/'); if (up && !strcmp(up, "/MacOS")) strcpy(up, "/Resources");
    snprintf(data, sizeof data, "%s/Library/Application Support/Gauntlet Dark Legacy", home); plat_mkdir(data); strcat(data, "/gldata");
#else
    ssize_t n = readlink("/proc/self/exe", g_dir, sizeof g_dir - 1); if (n <= 0) return 1;
    g_dir[n] = 0; *strrchr(g_dir, '/') = 0; snprintf(data, sizeof data, "%s/gldata", g_dir);
#endif
    signal(SIGPIPE, SIG_IGN); if (!load_sdl()) return 1;
    S.SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0"); S.SDL_SetHint("SDL_VIDEO_X11_WMCLASS", "gauntlet-launcher"); S.SDL_SetHint("SDL_VIDEO_WAYLAND_WMCLASS", "gauntlet-launcher");
    S.SDL_SetHint("SDL_GAMECONTROLLER_USE_BUTTON_LABELS", "0");
    if (S.SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL2: %s\n", S.SDL_GetError()); return 1; }
    S.SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    if (!plat_mkdir(data) || access(data, W_OK)) { S.SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Gauntlet Launcher", "The launcher can't write into its own folder. Move it to your home folder.", NULL); return 1; }
    ui_init(g_dir, data); ui_first_page();
    /* start at 1600 x 960 scaled to fit 85% of the screen; Steam's Gaming Mode and small screens get all of it */
    SDL_Rect wa = { 0, 0, 1280, 800 }; S.SDL_GetDisplayUsableBounds(0, &wa); int game_mode = getenv("SteamGamepadUI") || getenv("GAMESCOPE_WAYLAND_DISPLAY");
    float fit = wa.w * .85f / LW, fy = wa.h * .85f / LH; if (fy < fit) fit = fy; if (fit > 1) fit = 1; if (fit < .6f) fit = .6f;
    g_wnd = S.SDL_CreateWindow("Gauntlet Launcher", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, (int)(LW * fit), (int)(LH * fit),
                               SDL_WINDOW_RESIZABLE | (game_mode ? SDL_WINDOW_FULLSCREEN_DESKTOP : wa.h <= 800 ? SDL_WINDOW_MAXIMIZED : 0));
    if (!g_wnd) { fprintf(stderr, "SDL2: %s\n", S.SDL_GetError()); return 1; }
    S.SDL_SetWindowMinimumSize(g_wnd, 960, 600); S.SDL_StopTextInput();
    snprintf(ico, sizeof ico, "%s/fonts/icon.png", g_dir); Image im = img_load(ico); if (im.w) { SDL_Surface *s = surface(&im); if (s) { S.SDL_SetWindowIcon(g_wnd, s); S.SDL_FreeSurface(s); } img_free(&im); }
    { SDL_Surface *s = S.SDL_GetWindowSurface(g_wnd); if (!s) { fprintf(stderr, "SDL2: %s\n", S.SDL_GetError()); return 1; } resize(s->w, s->h); }
    g_ptr.x = LW / 2; g_ptr.y = LH / 2; pads_look();
    for (int on = 1, animating = 1, held; on;) {
        SDL_Event v; while (on && S.SDL_PollEvent(&v)) on = event(&v);
        if (!on || ui_should_quit()) break;
        held = pad_step();
        int part[4], live = animating && !g_dirty && !g_ptr.on && g_cv.w ? ui_live(part) : -1;
        if (live > 0) present_part(part);
        if (live >= 0) { plat_sleep(1); continue; }       /* the small window: each of its pictures as soon as it is there */
        if (g_dirty || animating) {
            g_dirty = g_more; g_more = 0; animating = g_cv.w ? ui_frame(&g_cv, g_scale) : 0; if (g_cv.w) pointer_update();
            S.SDL_ShowCursor(g_ptr.on && pt_im.w ? SDL_DISABLE : SDL_ENABLE); present(); }
        int ms = ui_next_ms(); if (proc_running() && (ms < 0 || ms > 250)) ms = 250;
        if (animating && !g_ptr.on && ui_live(NULL) >= 0) continue;
        if (animating || held) ms = 16;
        else if (g_dirty) ms = 0;                 /* something came up while drawing */
        if (ms < 0) S.SDL_WaitEvent(NULL); else if (!S.SDL_WaitEventTimeout(NULL, ms) && !held) g_dirty = 1;
    }
    plat_try_end(); hd_stop(); proc_kill(); music_quit(); S.SDL_DestroyWindow(g_wnd); S.SDL_Quit(); return 0;
}
