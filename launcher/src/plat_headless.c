/* Gauntlet Launcher: Linux/headless test front end. Renders the pages to PNG files (no window).
 * usage: hl_test <root with fonts/> <data dir> <out dir> [game install folder] */
#include "app.h"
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
unsigned plat_pad_buttons(void) { return 0; }
int plat_monitor_count(void) { return 2; }
static long long fake_ms = 100000;
long long plat_now_ms(void) { return fake_ms; }
void plat_sleep(int ms) { usleep(ms * 1000); }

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
    /* rebinding: click the first keyboard box, render while it waits, then press Q */
    { ui_set_page(1); ui_frame(&cv, scale);
      Event e = { EV_MOVE, 600, 262 }; ui_event(&e); ui_frame(&cv, scale);
      e.type = EV_DOWN; ui_event(&e); e.type = EV_UP; ui_event(&e); ui_frame(&cv, scale); ui_frame(&cv, scale);
      char o[1200]; snprintf(o, sizeof o, "%s/controls_wait.png", argv[3]); img_save_png(&cv, o);
      Event k = { EV_KEY }; k.vk = 'Q'; ui_event(&k); ui_frame(&cv, scale);
      e.type = EV_MOVE; e.x += 114; ui_event(&e); e.type = EV_DOWN; ui_event(&e); e.type = EV_UP; ui_event(&e); ui_frame(&cv, scale);
      k.vk = 5; ui_event(&k); ui_frame(&cv, scale);                    /* a mouse side button */
      snprintf(o, sizeof o, "%s/controls_after.png", argv[3]); img_save_png(&cv, o);
      ui_event(&(Event){ EV_WHEEL, 600, 600, 0, -20 }); ui_frame(&cv, scale); ui_frame(&cv, scale);
      snprintf(o, sizeof o, "%s/controls_bottom.png", argv[3]); img_save_png(&cv, o);
      ui_event(&(Event){ EV_WHEEL, 600, 600, 0, 20 }); ui_frame(&cv, scale);
      e.type = EV_MOVE; e.x = 606; e.y = 175; ui_event(&e); e.type = EV_DOWN; ui_event(&e); e.type = EV_UP; ui_event(&e); ui_frame(&cv, scale); ui_frame(&cv, scale);   /* the Controller half */
      snprintf(o, sizeof o, "%s/controls_pad.png", argv[3]); img_save_png(&cv, o);
      e.type = EV_MOVE; e.x = 650; e.y = 262; ui_event(&e); ui_frame(&cv, scale);   /* its first box */
      e.type = EV_DOWN; ui_event(&e); e.type = EV_UP; ui_event(&e); ui_frame(&cv, scale);
      snprintf(o, sizeof o, "%s/controls_padwait.png", argv[3]); img_save_png(&cv, o); }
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
