/* Where a frame's time goes. Always counted (a few clock readings a frame), written to gdl.log only when it says something:
 * a line when play has stayed well below the chosen frame rate for a while, and a summary when a level ends. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "host.h"
#include "perf.h"
#include "settings.h"

#define SPAN 2.0          /* seconds one measurement covers */
#define QUIET 10.0        /* at least this long between two lines about slow play */
#define PLAY 0x4010       /* game_mode MG_PLAY */

typedef struct {
    double part[PERF_PARTS], time, worst, gpu;
    unsigned frames, late, gpus;
    unsigned long long draws, batches, corners, programs, textures, particles;
} Sum;

struct PerfCount g_perf;
static int s_part;
static double s_since, s_last, s_said = -QUIET;
static Sum s_now, s_level, s_slowest;
static int s_world = -1, s_lev = -1;
extern int CurWorld, CurLevel, game_mode;
extern int psys_num_rendered;      /* mb_particle.c */
extern int pc_party_count(void);   /* coop.c */

int perf_in(int part) {
    int was = s_part;
    double t = host_seconds();
    s_now.part[was] += t - s_since;
    s_since = t;
    s_part = part;
    return was;
}

void perf_gpu(double seconds) {
    s_now.gpu += seconds;
    s_now.gpus++;
}

static void add(Sum* to, const Sum* s) {
    int i;
    for (i = 0; i < PERF_PARTS; i++) to->part[i] += s->part[i];
    to->time += s->time; to->gpu += s->gpu;
    if (s->worst > to->worst) to->worst = s->worst;
    to->frames += s->frames; to->late += s->late; to->gpus += s->gpus;
    to->draws += s->draws; to->batches += s->batches; to->corners += s->corners;
    to->programs += s->programs; to->textures += s->textures; to->particles += s->particles;
}

static void say(const char* what, const Sum* s) {
    double n = s->frames ? s->frames : 1, ms = 1000 / n;
    host_log("speed: %s: world %d level %d, %d heroes, %.0f fps, longest frame %.0f ms; a frame: game %.1f scene %.1f windows %.1f driver %.1f "
             "show %.1f idle %.1f ms, graphics chip %.1f ms; %.0f pieces in %.0f draws, %.0f corners, %.0f particles; %u new textures, %u new shaders\n",
             what, s_world, s_lev, pc_party_count(), s->time > 0 ? s->frames / s->time : 0, s->worst * 1000, s->part[PERF_GAME] * ms, s->part[PERF_SCENE] * ms,
             s->part[PERF_WINDOWS] * ms, s->part[PERF_GL] * ms, s->part[PERF_SHOW] * ms, s->part[PERF_WAIT] * ms, s->gpus ? s->gpu * 1000 / s->gpus : 0.0,
             s->draws / n, s->batches / n, s->corners / n, s->particles / n, (unsigned)s->textures, (unsigned)s->programs);
}

static void level_done(void) {
    if (s_level.time > 5) {
        say("the whole level", &s_level);
        if (s_slowest.frames) say("its slowest moment", &s_slowest);
    }
    memset(&s_level, 0, sizeof s_level);
    memset(&s_slowest, 0, sizeof s_slowest);
}

void perf_frame(int frame) {
    double now, dt;
    int want = gfx_game_fps();
    perf_in(PERF_GAME);        /* brings the times up to now */
    now = s_since;
    dt = now - s_last;
    s_last = now;
    if (game_mode != PLAY || CurWorld != s_world || CurLevel != s_lev) {
        if (s_world >= 0) level_done();
        s_world = game_mode == PLAY ? CurWorld : -1;
        s_lev = CurLevel;
        memset(&s_now, 0, sizeof s_now);
        memset(&g_perf, 0, sizeof g_perf);
        return;
    }
    s_now.time += dt;
    s_now.frames++;
    if (dt > s_now.worst) s_now.worst = dt;
    if (dt > 0.05) s_now.late++;
    s_now.draws += g_perf.draws; s_now.batches += g_perf.batches; s_now.corners += g_perf.corners;
    s_now.programs += g_perf.programs; s_now.textures += g_perf.textures;
    s_now.particles += psys_num_rendered;
    memset(&g_perf, 0, sizeof g_perf);
    if (s_now.time < SPAN && !(g_host.headless && s_now.frames >= 120)) return;
    if (!s_slowest.frames || s_now.time / s_now.frames > s_slowest.time / s_slowest.frames) s_slowest = s_now;
    add(&s_level, &s_now);
    if (want <= 0 || want > 60) want = 60;
    if ((s_now.frames < 0.8 * want * s_now.time && now - s_said >= QUIET) || g_host.perf) {
        say("slow play", &s_now);
        s_said = now;
    }
    memset(&s_now, 0, sizeof s_now);
}
