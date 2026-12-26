/* The game's side of the launcher's "Try the controls" (tryout.h). */
#include <windows.h>
#include <string.h>
#include "types.h"
#include "code/game/clock.h"
#include "code/game/gamemain.h"
#include "code/game/player.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_main.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_particle.h"
#include "code/mb/mb_window.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/pb_utils.h"
#include "dolphin/pad.h"
#include "game/gamemode.h"
#include "game/mbobject.h"
#include "gfx.h"
#include "heroview.h"
#include "items_pc.h"
#include "tryout.h"
#include "host.h"

extern s32 game_mode;
s32 pc_dir_newest(s32* cls, s32* level, s32* color);   /* memcard.c */
int pc_pad_cursor_aim(void);                           /* pad.c */

static TryShare* s;

void tryout_open(const char* name) {
    HANDLE h = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
    s = h ? (TryShare*)MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof *s) : NULL;
    if (!s || s->magic != TRYOUT_MAGIC || s->size != sizeof *s) ExitProcess(3);   /* not a launcher of this version */
    g_host.headless = g_host.pace = g_host.nomovies = 1;
    g_host.res_w = TRY_W;
    g_host.res_h = TRY_H;
    g_view_w = TRY_W * 2;   /* made smaller, so its edges are smooth */
    g_view_h = TRY_H * 2;
    strcpy(g_host.gfx, "Widescreen=1,RenderScale=100,MSAA=0,ShowFPS=0,UIScale=100");
}
int pc_tryout(void) { return s != NULL; }
int pc_tryout_loading(void) { return s && !s->state; }
int tryout_fps(int setting) { return setting <= 0 || setting > 120 ? 120 : setting < 60 ? 60 : setting; }
int tryout_active(void) { return s && s->active; }
int tryout_key(int vk) { return s && s->active && vk > 0 && vk < 256 && s->key[vk]; }
int tryout_reload(void) {
    static int last;
    if (!s || s->reload == last) return 0;
    last = s->reload;
    return 1;
}
int tryout_wheel(void) {
    static int last;
    int now = s ? s->wheel : 0, n = now - last;
    last = now;
    return n;
}
int tryout_mouse(float* x, float* y) {
    static int last;
    int now = s->mouse_moves, moved = now != last;
    last = now;
    *x = s->mouse_x;
    *y = s->mouse_y;
    return moved;
}
void tryout_pad(unsigned buttons) { s->pad = buttons; }
void tryout_error(const char* text) {
    strncpy(s->error, text, sizeof s->error - 1);
}

void tryout_picture(const unsigned* bottom_up) {
    unsigned* to = s->px[(s->shown + 1) % TRY_BUFFERS];
    int x, y;
    for (y = 0; y < TRY_H; y++, to += TRY_W) {
        const unsigned* from = bottom_up + (TRY_H - 1 - y) * TRY_W;
        for (x = 0; x < TRY_W; x++) to[x] = from[x] | 0xFF000000u;
    }
    __sync_synchronize();   /* the picture is there before its number */
    s->shown++;
}

/* the game's whole run for this: no title, no level, only the hero of heroview.c. Main comes here once everything is loaded */
void pc_tryout_run(void) {
    static const char* const colors[] = {"yellow", "blue", "red", "green", "teal", "purple", "orange", "white"};
    Player* p = &players[0];
    s32 cls, level, color;
    int first = 0;
    if (!s) return;
    game_mode = MA_TITLESCREEN;
    if (!pc_dir_newest(&cls, &level, &color)) {
        unsigned pick = GetTickCount();
        cls = pick / 7 % 8;
        color = pick / 3 % 4;
        level = 1;
    } else {
        first = 1;
    }
    if (color < 0 || color >= NUM_COLORS) color = 0;
    p->character = cls;
    p->char_type = cls % 8;
    p->class_id = color;
    p->level = level < 1 ? 1 : level > 99 ? 99 : level;
    host_log("tryout: %s hero, class %d, level %d, %s\n", first ? "the last" : "any", (int)cls, (int)p->level, colors[color & 7]);
    AllocMBMem();
    MBInitPsys();   /* the particles; the game does it with its first level */
    MBWindowZoom(1.0471976f);
    for (;;) {
        PADStatus pads[8];
        HeroInput in = {0, 0, 0, 0, 0}, keys;
        float x, y, hx, hy;
        static int last;
        static float mx = 0.5f, my = 0.5f;
        static int aims;
        pbPulseTime();
        ClockOncePerFrame();
        PADRead(pads);
        if (tryout_mouse(&x, &y)) mx = x, my = y, aims = 1;
        if (s->active) {
            static int pad;
            bind_view_read(0, -1, 1, pc_items_try_keep(0), &in);
            if (in.held || in.move_x || in.move_y || in.aim_x || in.aim_y) aims = 0, pad = 1;
            keys.held = 0;
            keys.move_x = keys.move_y = keys.aim_x = keys.aim_y = 0;
            bind_view_read(0, -1, 0, 0, &keys);
            if (keys.held || keys.move_x || keys.move_y) pad = 0;
            in.held |= keys.held;
            if (keys.move_x || keys.move_y) in.move_x = keys.move_x, in.move_y = keys.move_y;
            last = pad;
            if (aims && pc_pad_cursor_aim() && (in.held & (HERO_ATTACK | HERO_HEAVY))) {   /* toward the pointer, as in the game */
                hero_view_where(&hx, &hy);
                x = (mx - hx) * 16 / 9;
                y = (hy - my) * 2;   /* the floor is seen from above, but low */
                if (x * x + y * y > 0.0004f) {
                    float k = 1 / __builtin_sqrtf(x * x + y * y);
                    in.aim_x = x * k;
                    in.aim_y = y * k;
                }
            }
        }
        pc_items_try(0, last, &in.held);
        hero_view_frame(0, &in);
        if (hero_view_picture()) {   /* the whole picture is the hero's, with the items over it */
            int half = (int)(256 * gfx_wide_factor()) + 1;
            MBBlit* b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), 256 - half, 0, 2 * half, 384);
            b->prompt_player = ICON_BASE + ICON_HERO;
            pc_items_try_draw(256 + half - 12, 12, 1.35f);
        }
        MBCameraUpdate(zerovector, (f32*)unitmat);
        MBEndFrame();
        if (hero_view_picture() && !s->state) {
            s->state = 1;
            host_log("tryout: the hero can be played, %.1f s\n", host_seconds());
        }
    }
}
