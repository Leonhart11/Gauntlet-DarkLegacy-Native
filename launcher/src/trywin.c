/* Gauntlet Launcher: the launcher's side of "Try the controls" (trywin.h). */
#include "trywin.h"
#include "../../port/host/tryout.h"
#include <stdio.h>
#include <string.h>

static TryShare *s; static int state, held; static long long since; static char error[256]; static float turned;

void try_start(Game *g) {
    char exe[PATHMAX + 64]; try_stop(); error[0] = 0; since = plat_now_ms(); turned = 0;
    snprintf(exe, sizeof exe, "%s/%s", g->install, g->exe_rel); state = TRY_FAILED;
    if (!(s = plat_try_memory(sizeof *s))) { snprintf(error, sizeof error, "There is no memory left for the small window."); return; }
    s->magic = TRYOUT_MAGIC; s->size = sizeof *s;
    if (!plat_try_run(exe, g->install, error, sizeof error)) { plat_try_end(); s = NULL; return; }
    state = TRY_LOADING; held = 1;
}
void try_stop(void) { if (s) plat_try_end(); s = NULL; state = TRY_OFF; held = 0; }
int try_state(void) {
    if (!s) return state;
    int code = 0;
    if (!plat_try_alive(&code)) {
        if (s->error[0]) snprintf(error, sizeof error, "The game says: %.200s", s->error);
        else snprintf(error, sizeof error, "%s", code == 3 ? "This game is older than the launcher. Set it up again first." : "The game closed before it could be tried.");
        plat_try_end(); s = NULL; held = 0; return state = TRY_FAILED; }
    if (state == TRY_LOADING && s->state == 1 && s->shown) state = TRY_LIVE;
    if (state == TRY_LOADING && plat_now_ms() - since > 120000) { snprintf(error, sizeof error, "The game took too long to load."); plat_try_end(); s = NULL; held = 0; state = TRY_FAILED; }
    return state;
}
const char *try_error(void) { return error; }
const Image *try_picture(void) {
    static Image im; if (!s || !s->shown) return NULL;
    im.w = TRY_W; im.h = TRY_H; im.px = s->px[s->shown % TRY_BUFFERS]; return &im;
}
int try_shown(void) { return s ? s->shown : 0; }
void try_hold(int on) { held = on && s; }
int try_held(void) { return s && held; }
void try_reload(void) { if (s) s->reload++; }
void try_wheel(float n) {                                 /* smooth wheels send parts of a notch */
    if (!s) return; if (turned * n < 0) turned = 0;
    turned += n; while (turned >= 1) { s->wheel++; turned--; } while (turned <= -1) { s->wheel--; turned++; }
}
unsigned try_pad(void) { return s ? s->pad : 0; }
void try_input(const unsigned char keys[256], float x, float y, int in) {
    if (!s) return;
    int live = held && state == TRY_LIVE;
    for (int i = 1; i < 256; i++) s->key[i] = live && keys[i] && (i > 6 || i == 3 || in);   /* a click elsewhere is the launcher's */
    if (live && in && (x != s->mouse_x || y != s->mouse_y)) { s->mouse_x = x; s->mouse_y = y; s->mouse_moves++; }
    s->active = live;
}
