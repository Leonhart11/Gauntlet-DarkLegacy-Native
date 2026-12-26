#define _GNU_SOURCE
/* Gauntlet Launcher: Linux/headless test front end. Renders the pages to PNG files (no window).
 * usage: hl_test <root with fonts/> <data dir> <out dir> [game install folder] */
#include "app.h"
#include "trywin.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

int plat_mkdir(const char *p) { return mkdir(p, 0755) == 0; }
int plat_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }
int plat_run(const char *exe, const char *args, const char *cwd, char *err, int cap) { snprintf(err, cap, "(test) would run %s %s in %s", exe, args, cwd); fprintf(stderr, "%s\n", err); return 1; }
int plat_pick_folder(char *out, int cap, const char *title) { (void)out; (void)cap; (void)title; return 0; }
int plat_pick_file(char *out, int cap, const char *title, const char *what, const char *patterns) { (void)out; (void)cap; (void)title; (void)what; (void)patterns; return 0; }
void plat_open_folder(const char *p) { fprintf(stderr, "(test) open %s\n", p); }
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
int plat_list(const char *dir, PlatFile **out) {
    DIR *d = opendir(dir); struct dirent *e; int n = 0; *out = NULL; if (!d) return 0;
    while ((e = readdir(d))) { char p[2048]; struct stat st; if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name); if (stat(p, &st)) continue;
        *out = realloc(*out, (n + 1) * sizeof **out); snprintf((*out)[n].name, sizeof (*out)[n].name, "%s", e->d_name);
        (*out)[n].dir = S_ISDIR(st.st_mode); (*out)[n].size = st.st_size; (*out)[n++].time = st.st_mtime; }
    closedir(d); return n;
}
int plat_rename(const char *a, const char *b) { return !plat_exists(b) && rename(a, b) == 0; }
unsigned char *plat_read_file(const char *p, int max, int *n) {
    *n = 0; FILE *f = fopen(p, "rb"); if (!f) return NULL;
    unsigned char *d = malloc(max + 1); int k = d ? (int)fread(d, 1, max + 1, f) : 0; fclose(f);
    if (k > max) { free(d); return NULL; }
    *n = k; return d;
}
int plat_write_file(const char *p, const void *data, int n, long long t) {
    char tmp[2048]; snprintf(tmp, sizeof tmp, "%s.tmp", p); FILE *f = fopen(tmp, "wb"); if (!f) return 0;
    int ok = fwrite(data, 1, n, f) == (size_t)n; ok = fclose(f) == 0 && ok;
    struct timespec ts[2] = { { t, 0 }, { t, 0 } }; if (ok && t) utimensat(AT_FDCWD, tmp, ts, 0);
    return ok && rename(tmp, p) == 0;
}
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include "try_posix.h"
static unsigned char t_keys[256]; static int t_focus; static unsigned t_pad;    /* what a test holds down */
int plat_keys(unsigned char down[256]) { memcpy(down, t_keys, 256); return t_focus; }
int plat_handheld(void) { return 0; }
int plat_in_use(const char *p) { (void)p; return getenv("HL_RUNNING") != NULL; }
void plat_local_time(long long t, int v[6]) {
    time_t s = t ? (time_t)t : time(NULL); struct tm *m = localtime(&s);
    v[0] = m->tm_year + 1900; v[1] = m->tm_mon + 1; v[2] = m->tm_mday; v[3] = m->tm_hour; v[4] = m->tm_min; v[5] = m->tm_sec;
}
int plat_rmdir(const char *p) { return rmdir(p) == 0; }
long long plat_free_space(const char *p) { (void)p; return -1; }
static void *t_run(void *fn) { ((void (*)(void))fn)(); return NULL; }
int plat_thread(void (*fn)(void)) { pthread_t t; if (pthread_create(&t, NULL, t_run, (void *)fn)) return 0; pthread_detach(t); return 1; }
void plat_wake(void) {}
int plat_http_get(const char *url, long long from, int *status, int (*sink)(const void *, int)) { (void)url; (void)from; (void)sink; *status = 0; return 0; }
void plat_http_cancel(void) {}
int plat_audio_open(int rate) { (void)rate; return 0; }
int plat_audio_write(const short *pcm, int frames) { (void)pcm; (void)frames; return 0; }
void plat_audio_close(void) {}
#include <fcntl.h>
#include <sys/wait.h>
static FILE *p_f; static int p_code, p_alive; static char p_buf[65536]; static int p_len;
int proc_start(const char *cmdline, const char *cwd, char *err, int cap) {
    char c[4096]; snprintf(c, sizeof c, "cd '%s' && %s 2>&1", cwd, cmdline);
    p_f = popen(c, "r"); if (!p_f) { snprintf(err, cap, "popen failed"); return 0; }
    fcntl(fileno(p_f), F_SETFL, O_NONBLOCK); p_alive = 1; p_len = 0; return 1;
}
static void p_pump(void) {
    if (!p_alive) return;
    int n = (int)read(fileno(p_f), p_buf + p_len, sizeof p_buf - p_len - 1);
    if (n > 0) p_len += n;
    else if (n == 0) { int st = pclose(p_f); p_code = WIFEXITED(st) ? WEXITSTATUS(st) : 1; p_alive = 0; }
}
int proc_running(void) { p_pump(); return p_alive; }
int proc_exit_code(void) { return p_code; }
int proc_read_line(char *out, int cap) {
    p_pump();
    for (int i = 0; i < p_len; i++) if (p_buf[i] == '\n') { int L = i < cap - 1 ? i : cap - 1; memcpy(out, p_buf, L); out[L] = 0; memmove(p_buf, p_buf + i + 1, p_len - i - 1); p_len -= i + 1; return 1; }
    if (!p_alive && p_len) { int L = p_len < cap - 1 ? p_len : cap - 1; memcpy(out, p_buf, L); out[L] = 0; p_len = 0; return 1; }
    return 0;
}
void proc_kill(void) {}
unsigned plat_pad_buttons(void) { return t_pad; }
int plat_monitor_count(void) { return 2; }
static long long fake_ms = 100000;
long long plat_now_ms(void) { return fake_ms; }
void plat_sleep(int ms) { usleep(ms * 1000); }

static long long real_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000LL + t.tv_nsec / 1000000; }
static void click(Image *cv, float scale, float x, float y) {
    Event e = { EV_MOVE, x, y }; ui_event(&e); ui_frame(cv, scale); e.type = EV_DOWN; ui_event(&e); ui_frame(cv, scale); e.type = EV_UP; ui_event(&e); ui_frame(cv, scale);
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: hl_test root data out [install]\n"); return 1; }
    if (argc > 4) { char cfg[1200]; snprintf(cfg, sizeof cfg, "%s/gauntlet.ini", argv[2]); mkdir(argv[2], 0755); ini_set(cfg, "darklegacy", "Install", argv[4]); }
    float scale = getenv("HL_SCALE") ? atof(getenv("HL_SCALE")) : 1;
    ui_init(argv[1], argv[2]);
    Image cv = img_new((int)(LW * scale), (int)(LH * scale));
    const char *names[] = { "play", "controls", "audio", "graphics", "rules", "options", "extras", "setup", "saves", "log", "launcher" };
    for (int p = 0; p < 11; p++) {
        ui_set_page(p);
        Event mv = { EV_MOVE, -10, -10 }; ui_event(&mv);
        fake_ms += 7000; ui_frame(&cv, scale); fake_ms += 700; ui_frame(&cv, scale);
        char o[1200]; snprintf(o, sizeof o, "%s/%s.png", argv[3], names[p]); img_save_png(&cv, o);
    }
    /* the bind screen: open it, set a key that another action has, the controllers' pages, the two layouts, Try It Out */
    { char o[1200];
#define SHOT(n) (snprintf(o, sizeof o, "%s/%s.png", argv[3], n), img_save_png(&cv, o))
      ui_set_page(1); ui_frame(&cv, scale); click(&cv, scale, 1200, 370); click(&cv, scale, 600, 370); SHOT("controls_pad");
      click(&cv, scale, 350, 298); ui_frame(&cv, scale); SHOT("bind_keys");
      click(&cv, scale, 785, 384); ui_frame(&cv, scale); SHOT("bind_wait");       /* Attack, the first box */
      Event k = { EV_KEY }; k.vk = 'Q'; ui_event(&k); ui_frame(&cv, scale); SHOT("bind_swap");
      static const char *const n[4] = { "bind_deck", "bind_xbox", "bind_ps", "bind_switch" };
      for (int i = 0; i < 4; i++) { click(&cv, scale, 330 + i * 172, 170); ui_event(&(Event){ EV_MOVE, 500, 600 + i * 54 }); ui_frame(&cv, scale); ui_frame(&cv, scale); SHOT(n[i]); }
      click(&cv, scale, 1450, 618); ui_frame(&cv, scale); SHOT("bind_thumbs"); click(&cv, scale, 1260, 618);
      click(&cv, scale, 860, 228); ui_frame(&cv, scale); SHOT("bind_padwait"); ui_event(&(Event){ EV_KEY, 0, 0, K_ESC, 0, 27 }); ui_frame(&cv, scale);
      if (getenv("HL_TRY")) {                                /* the game itself, with real time */
          long long t0, base = fake_ms; int last = -1, live = 0, part[4], new = 0, pages = 0, seen = 0; double spent = 0; t_focus = 1; click(&cv, scale, 1030, 170); click(&cv, scale, 1350, 490); t0 = real_ms();
          while (real_ms() - t0 < atoi(getenv("HL_TRY")) * 1000) {
              int t = (int)(real_ms() - t0) / 1000; fake_ms = base + real_ms() - t0; clock_t c = clock(); Event m = { EV_MOVE, 850 + t * 10, 330 }; ui_event(&m);
              if (!ui_quiet(&m) || ui_live(part) < 0) { ui_frame(&cv, scale); pages++; } spent += (clock() - c) * 1000. / CLOCKS_PER_SEC; plat_sleep(1); if (try_shown() != seen) { seen = try_shown(); new++; }
              if (try_state() == TRY_LIVE && !live) { live = t + 1; fprintf(stderr, "try it out: live after %d s\n", t); }
              if (t != last) { last = t; int n = live ? t - live + 1 : -1; memset(t_keys, 0, 256); t_pad = 0;   /* seconds since it can be played */
                  if (n >= 0) { fprintf(stderr, "try it out: second %d, %s, %d new pictures, the whole page drawn %d times, %.0f ms spent\n", n, try_held() ? "held" : "let go", new, pages, spent); if (n < 9) { snprintf(o, sizeof o, "%s/try_%02d.png", argv[3], n); img_save_png(&cv, o); } }
                  new = pages = 0; spent = 0;
                  if (n == 1 || n == 6 || n == 8) t_keys['W'] = 1;
                  if (n == 2 || n == 6) t_keys['J'] = 1;
                  if (n == 3) t_keys[1] = 1;
                  if (n == 4) t_pad = 0x1000;
                  if (n == 5) { Event d = { EV_DOWN, 900, 330 }; ui_event(&d); fprintf(stderr, "try it out: a click in the window: %s\n", ui_quiet(&d) && try_held() ? "the game's" : "NOT THE GAME'S"); d.type = EV_UP; ui_event(&d); }
                  if (n == 7) { click(&cv, scale, 300, 900); fprintf(stderr, "try it out: %s after a click outside\n", try_held() ? "STILL HELD" : "let go"); SHOT("try_letgo"); click(&cv, scale, 900, 330); }
                  if (n == 9) { ui_event(&(Event){ EV_KEY, 0, 0, K_ESC, 0, 27 }); fprintf(stderr, "try it out: %s after Esc\n", try_state() == TRY_OFF ? "closed" : "STILL OPEN"); break; } }
              if (try_state() == TRY_FAILED) { fprintf(stderr, "try it out: %s\n", try_error()); ui_frame(&cv, scale); SHOT("try_failed"); break; } }
          ui_frame(&cv, scale); SHOT("try_end"); click(&cv, scale, 1350, 490); ui_set_page(0); ui_frame(&cv, scale); fprintf(stderr, "try it out: %s after leaving the page\n", try_state() == TRY_OFF ? "closed" : "STILL OPEN"); }
    }
    /* the game's settings: drag the music bar, click a few rows; the ini files then hold the results */
    { static const struct { int page; float x0, y0, x1; const char *shot; } c[] = {
          { 2, 1200, 190, 1350, NULL }, { 2, 1200, 256, 900, "audio_drag" }, { 4, 1500, 322, 1500, NULL }, { 4, 1480, 652, 1480, "rules_after" },
          { 5, 1480, 190, 1480, NULL }, { 5, 1480, 322, 1480, NULL }, { 5, 1360, 390, 1360, NULL }, { 5, 1505, 432, 1505, "options_after" },
          { 3, 874, 347, 874, NULL }, { 3, 855, 413, 855, NULL }, { 3, 1400, 545, 1450, "graphics_after" } };
      for (int i = 0; i < (int)(sizeof c / sizeof c[0]); i++) {
          ui_set_page(c[i].page); Event e = { EV_MOVE, c[i].x0, c[i].y0 }; ui_event(&e); ui_frame(&cv, scale);
          e.type = EV_DOWN; ui_event(&e); ui_frame(&cv, scale); e.type = EV_MOVE; e.x = c[i].x1; ui_event(&e); ui_frame(&cv, scale);
          e.type = EV_UP; ui_event(&e); ui_frame(&cv, scale); ui_frame(&cv, scale);
          if (c[i].shot) { char o[1200]; snprintf(o, sizeof o, "%s/%s.png", argv[3], c[i].shot); img_save_png(&cv, o); } } }
    /* the hero portraits changing over */
    ui_set_page(0); fake_ms += 5100; ui_frame(&cv, scale); fake_ms += 300; ui_frame(&cv, scale);
    { char o[1200]; snprintf(o, sizeof o, "%s/play_fade.png", argv[3]); img_save_png(&cv, o); }
    /* the planned-game look */
    ui_set_page(0); ui_select_game(1); ui_frame(&cv, scale);
    char o[1200]; snprintf(o, sizeof o, "%s/play_planned.png", argv[3]); img_save_png(&cv, o);
    /* timing */
    ui_select_game(0); clock_t t = clock(); for (int i = 0; i < 10; i++) ui_frame(&cv, scale);
    fprintf(stderr, "frame: %.1f ms\n", (clock() - t) * 1000.0 / CLOCKS_PER_SEC / 10);
    return 0;
}
