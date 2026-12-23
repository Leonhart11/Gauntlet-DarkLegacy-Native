/* Online play, the game's side (see net_game.h). */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/action.h"
#include "code/game/mathfunc.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/world.h"
#include "code/game/player.h"
#include "code/game/enemy.h"
#include "code/game/combat.h"
#include "code/game/critter.h"
#include "code/game/items.h"
#include "code/game/sfx.h"
#include "code/game/options.h"
#include "code/game/atree.h"
#include "code/game/psfx.h"
#include "code/game/tower.h"
#include "code/game/sounds.h"
#include "code/game/bosscam.h"
#include "code/game/boss.h"
#include "code/game/auxscreen.h"
#include "code/game/recorder.h"
extern s32 item_model2;
#include "code/game/camera.h"
#include "code/game/glue.h"
#include "game/gamemode.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_objects.h"
#include "code/mb/pb_tree.h"
#include "coop.h"
#include "party.h"
#include "net.h"
#include "net_game.h"
#include "online.h"
#include "host.h"
#include "code/game/btext.h"
#include <stdlib.h>
#include <stdarg.h>

void TriggerCameraActivate(u8* wobj, f32* pos, f32* pyr, s32 delay, s32 wait, s32 hold);   /* bosscam.c */
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);

extern s32 pc_mouse_aimed[4];      /* controls.c */
extern f32 pc_mouse_world_yaw[4];

#define NPLAYERS 4
#define PI 3.14159265f
#define FALLEN 0xB
#define DYING_HERO 8
#define HERO_LOST 1.5       /* seconds without a word about a hero: they leave the level here */
#define SNAP_DIST 12.0f     /* a hero or enemy this far from where it should be jumps there */
#define FAR_DIST 50.0f      /* heroes of another PC this far away have enemies of their own */
#define SNAPSHOT_TIME 0.05  /* the host's enemies are sent this often */
#define KILL_TIME 1.5       /* a guest's kill the host does not know of after this long did not happen */
/* a hero's fighting buttons; the item bar and the menus stay with their owner */
#define ACTION_BITS 0x3FEFF

/* ---- messages ---- */
enum { Q_HERO = 1, Q_ENEMIES, Q_CRITTERS, Q_ANIMS, Q_BOSS };
enum {
    K_LEVEL = 1, K_HERO, K_STATS, K_HURT, K_HEAL, K_XP, K_COINS, K_LEFT,
    K_NAME = NET_K_NAME, K_LOBBY = NET_K_LOBBY, K_SAY = NET_K_SAY, K_GAIN,
    K_BOUND,   /* from here on they belong to the level they were sent in */
    K_HIT, K_CHIT, K_SHOT,
    K_LOGGED,  /* ... and from here on somebody who joins later needs them too */
    K_OPEN, K_DOOR, K_GOLD, K_GRAB, K_DAMAGE, K_TRIGGER, K_GONE, K_WAKE, K_NEW, K_BAG, K_THROWN
};
#pragma pack(push, 1)
typedef NetHead Head;
/* from: the level this one is left from, when everybody goes there together (0: come at once); quit: given up from the menu */
typedef struct { Head h; u16 from; u8 quit; s8 quest; s32 wave; u32 seed; u8 party, revive, shared_loot, shared_xp, veteran, multiplayer; NetProgress progress; } MLevel;
typedef struct {
    f32 health;
    s32 exp, gold, keys, potions, level, potion_type[9], npowerups;
    PlayerPowerup powerup[11];
} Stats;
typedef struct { Head h; Stats s; } MStats;
typedef struct { Head h; s16 character, class_id; u8 sumner; u16 shards, runes; Stats s; PlayerSave save; } MHero;
typedef struct { Head h; f32 amount; s32 sound, type; f32 dir[3]; u8 has_dir; } MHurt;
typedef struct { Head h; f32 amount; } MAmount;
typedef struct { Head h; u8 gain; u16 index; } MGain;
typedef struct { Head h; s16 enemy; u8 gen; f32 amount; s32 type; f32 dir[3]; u8 has_dir; } MHit;
typedef struct { Head h; s16 enemy; u8 gen, shot; f32 to[3], from[3]; } MShot;
#define EDGES 4
typedef struct {
    Head h;
    u32 clock;
    u8 state, mouse, nedges;
    s16 action;
    f32 health, power, pos[3], yaw;
    u32 levels, edges[EDGES];
    f32 joyang, joymag, fireang, firemag, camyaw, mouseyaw;
} MMove;
typedef struct { Head h; u32 clock; u8 used[16]; u8 n; } MEnemies;
typedef struct { u8 slot, gen, type, level, state, action, ai, alpha; u16 yaw, health; f32 pos[3]; } EnemyInfo;
typedef struct { Head h; u8 critter, part, gen, audio, has_dir; s16 hitnode; f32 amount; u32 type; f32 dir[3]; } MCHit;
typedef struct { Head h; u32 clock; u8 n; } MCritters;
typedef struct { u8 slot, gen, etype, state; s16 move, yaw; f32 health, pos[3]; } CritterInfo;
#define PARTS 8
#define NODES 16
typedef struct { u8 state; s8 target, grabs; s16 move; f32 health; u8 node[NODES]; } BossPart;   /* node: how broken, 255 all */
typedef struct { Head h; u32 clock; u8 active, dead, quest, nparts; s16 freeze, blind, yaw; f32 fireball, pos[3]; BossPart part[PARTS]; } MBoss;
typedef struct { Head h; u16 n; } MAnims;
typedef struct { u16 index; u8 back; f32 frame; } AnimInfo;
#pragma pack(pop)

/* ---- state ---- */
static int s_was_on;
static u16 s_target, s_loaded;   /* the host's level and the one set up here (0 none) */
static int s_ready;              /* s_loaded is being played */
static s32 s_target_wave = -1;
static int s_announced;          /* host: s_target is where everybody goes next, not begun yet */
static u16 s_from;               /* guest: the level s_target is reached from by its exit */
static int s_quest = -1;         /* the hero who brings the boss weakener to s_target */
static int s_quit;               /* ... given up from the host's menu */
static double s_called_at;       /* ... since when */
static int s_resuming;           /* back in the level s_target after a menu screen: s_log is done again */
static int s_replaying;
static double s_ready_at;        /* this level began here; what happened before is made up for right after it */
static double s_safe_until;
static NetProgress s_progress;   /* what the party has reached, in the host's level */
static int s_members;            /* bits: this PC's heroes who have entered the match's game: from then on they get what it finds */
static double s_save_at;         /* they are written to their files then */
static int s_called_away;
static double s_joined_at;
static u32 s_seed;
static s32 s_party_size;
static int s_applying;           /* doing what another PC said: it is not sent on as our own */
static int s_in_enemies;
static int s_awarding;
static int s_here[NET_PEERS];

typedef struct {
    int known;                   /* the hero's data arrived */
    MHero hero;
    int puppet;                  /* stands in this PC's level */
    MMove m;
    double at;                   /* when m came, 0 never */
    f32 vel[3];
    u8 edges_seen;
    int edges_known;
    /* this PC's own hero */
    u8 nedges;
    u32 edges[EDGES];
    Stats sent;
    double stats_at;
    int greeted;                 /* the others were told that they are here */
    int hero_sent;               /* 0: the others need the whole hero again */
    u32 sent_progress;
    s32 sent_character, sent_class;
} Hero;
static Hero s_h[NPLAYERS];

typedef struct {
    u8 gen, level;               /* host: which enemy in this slot, counted up */
    u8 have, killed_gen;
    int mine;                    /* guest: the generation standing in the slot, -1 none of the host's */
    EnemyInfo i;
    double at, hit_at, killed_at;
    f32 vel[3];
} Slot;
static Slot s_e[ENEMY_SLOTS];
#define CRITTERS 16
typedef struct {
    u8 gen;                      /* host: which critter in this slot, counted up */
    u8 have, seen, mine, killed_gen;
    Critter* c;                  /* guest: the one that stands for it here */
    CritterInfo i;
    double at, hit_at, killed_at;
    f32 vel[3];
} Crit;
static Crit s_c[CRITTERS];
static struct { int have; MBoss m; double at, quest_at, grab_at; f32 vel[3]; } s_boss;   /* a guest: the host's */
static u32 s_crit_clock;
static int s_crit_time_known;
static u32 s_snap_clock;
static double s_snap_at;
static int s_snap_time_known;

static u8 *s_log, *s_pend;       /* {int size; data}... */
/* host: the level a secret level was entered from. It goes on where it was: made anew, and all of s_log done again */
static struct { u8* log; int size, wave; u32 seed; s32 party; u16 made; } s_kept;
static u16 s_kept_made;
static int s_came_back;          /* from a secret level */
static int s_goes_on;            /* s_target is that level */
static u16 s_made;               /* items the host added, counted */
static int s_log_size, s_log_cap, s_pend_size, s_pend_cap;

/* ---- who runs what ---- */
int net_on(void) {
    int st = net_state();
    return st == NET_HOSTING || st == NET_JOINED;
}
int net_guest(void) { return net_state() == NET_JOINED; }
int net_follows(void) { return net_guest() && s_loaded != 0; }
int net_target(void) { return s_target_wave; }
int net_replays(void) { return s_replaying; }
int net_first_slot(void) { return net_guest() ? net_slot() : 0; }

int net_remote(int num) {
    if (num < 0 || num >= NPLAYERS || !net_on()) return 0;
    return net_guest() ? num != net_slot() : net_connected(num) || s_h[num].puppet;
}
int net_slot_free(int num) {
    int st = net_state();
    if (st == NET_JOINING) return 0;
    return !net_remote(num);
}
int net_no_help(void) { return net_on(); }
static int net_local(int num) { return num >= 0 && !net_remote(num); }
/* does this PC decide what hero `num` (or nobody, below 0) does to enemies and items? */
static int decides(int num) { return num < 0 ? !net_guest() : net_local(num); }

static void head(Head* h, int kind, int slot) {
    h->kind = (u8)kind;
    h->slot = (u8)slot;
    h->seq = s_loaded;
}
static void keep(u8** buf, int* size, int* cap, const void* data, int n) {
    if (*size + n + 4 > *cap) {
        *cap = (*size + n + 4) * 2;
        *buf = realloc(*buf, *cap);
    }
    memcpy(*buf + *size, &n, 4);
    memcpy(*buf + *size + 4, data, n);
    *size += n + 4;
}
/* what became of the level: for a guest who joins later, and for this PC when it comes back from a menu screen */
static void log_it(const void* data, int size) {
    const Head* h = (const Head*)data;
    if (h->kind > K_LOGGED && h->seq == s_target && !s_replaying) keep(&s_log, &s_log_size, &s_log_cap, data, size);
}
/* reliable, to everybody else in the game: a guest tells the host, who passes it on */
static void tell(const void* data, int size) {
    log_it(data, size);
    net_send(net_guest() ? 0 : -1, data, size);
}
static void tell_but(int peer, const void* data, int size) {
    int p;
    log_it(data, size);
    for (p = 1; p < NET_PEERS; p++)
        if (p != peer && net_connected(p)) net_send(p, data, size);
}
/* to the PC of hero `num` */
static void tell_owner(int num, const void* data, int size) { net_send(net_guest() ? 0 : num, data, size); }

static f32 wrap(f32 a) {
    while (a > PI) a -= 2.0f * PI;
    while (a <= -PI) a += 2.0f * PI;
    return a;
}
static f32 dist2(const f32* a, const f32* b) {
    f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}
static int in_level(void) {
    return s_ready && game_mode == MG_PLAY && start_of_stage == 0 && end_of_stage == 0 && cam_wait == 0;
}

/* ---- a line or two at the top of any screen: who comes and goes ---- */
#define NOTES 4
static struct { char text[80]; double until; } s_note[NOTES];

static void note(double seconds, const char* fmt, ...) {   /* net_note */
    va_list ap;
    memmove(&s_note[1], &s_note[0], sizeof s_note[0] * (NOTES - 1));
    va_start(ap, fmt);
    vsnprintf(s_note[0].text, sizeof s_note[0].text, fmt, ap);
    va_end(ap);
    s_note[0].until = host_seconds() + seconds;
    host_log("online: note: %s\n", s_note[0].text);
}
void net_note(double seconds, const char* fmt, ...) {
    char text[80];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    note(seconds, "%s", text);
}
/* the Online pages say it themselves */
static int on_pages(void) { return online_from_menu() && game_mode == 0x8009; }

static const char* hero_name(int num) {
    static char name[NPLAYERS][16];
    if (s_h[num].known && s_h[num].hero.save.name[0] > ' ') snprintf(name[num], sizeof name[num], "%.8s", s_h[num].hero.save.name);
    else if (online_name(num)[0]) snprintf(name[num], sizeof name[num], "%s", online_name(num));
    else snprintf(name[num], sizeof name[num], "Player %d", num + 1);
    return name[num];
}

static void draw_line(int row, const char* text) {
    DrawGlowText(0.55f, -256, (start_of_stage != 0 && game_mode == MG_PLAY ? 84 : 16) + 22 * row, (char*)text);   /* clear of the level's name */
}

static void draw_notes(void) {
    static double alone_since;
    double now = host_seconds();
    int i, row = 0, seen = 0;
    if (on_pages()) return;
    if (net_state() == NET_JOINING) draw_line(row++, "Connecting to the host");
    for (i = 0; i < NPLAYERS; i++) seen |= s_h[i].puppet;
    if (!net_guest() || !in_level() || seen) alone_since = now;
    if (now - alone_since > 3.0) draw_line(row++, "Waiting for the host");
    for (i = NOTES - 1; i >= 0; i--)
        if (now < s_note[i].until) draw_line(row++, s_note[i].text);
}

/* ---- heroes ---- */
static void get_stats(const Player* p, Stats* s) {
    int i;
    memset(s, 0, sizeof *s);
    s->health = p->health;
    s->exp = p->exp;
    s->gold = p->gold;
    s->keys = p->keys;
    s->potions = p->numpotions;
    s->level = p->level;
    s->npowerups = p->npowerups;
    for (i = 0; i < 9; i++) s->potion_type[i] = p->potion_type[i];
    memcpy(s->powerup, p->powerup, sizeof s->powerup);
}
static void put_stats(Player* p, const Stats* s) {
    int i;
    p->exp = s->exp;
    p->gold = s->gold;
    p->keys = s->keys;
    p->numpotions = s->potions;
    p->level = s->level;
    p->npowerups = s->npowerups;
    for (i = 0; i < 9; i++) p->potion_type[i] = s->potion_type[i];
    memcpy(p->powerup, s->powerup, sizeof s->powerup);
}

/* ---- what the party has reached: crystals, runes, levels done. It is the host's heroes' and the connected ones' together,
 * so the tower is the same on every PC; nobody's own save gets what they did not earn ---- */
struct NetProgress* net_progress(void) { return net_on() && s_loaded != 0 ? &s_progress : NULL; }

static s16 more(s16 a, s16 b) { return a < 0 || b < 0 ? -1 : a > b ? a : b; }   /* below 0: all, and the gate is open */

static void add_progress(NetProgress* to, const PlayerSave* save, int character, int sumner, u32 shards, u32 runes) {
    const PlayerCharSave* c = &save->stuff[character];
    int i;
    for (i = 0; i < 14; i++) to->waves[i] |= sumner ? 0xFF : save->waves[character][i];
    for (i = 0; i < 9; i++) to->crystals[i] = more(to->crystals[i], sumner ? -1 : c->crystals[i]);
    for (i = 0; i < 3; i++) to->garg_items[i] = more(to->garg_items[i], sumner ? -1 : c->garg_items[i]);
    to->shards |= sumner ? 0x7FE : c->shards | shards;
    to->runes |= sumner ? 0x1FFF : c->runes | runes;
    to->legend_items |= c->legend_items;
    for (i = 0; i < 16; i++) to->veterans |= save->atts[i].exp > 0;
}

static int is_sumner(const Player* p) { return p->hidden_code == player_sumner_desc && player_sumner_desc != NULL; }

static void collect_progress(void) {
    NetProgress n;
    int i;
    if (g_coop_test_far) {   /* headless test: a hero who is far along */
        Player* p = &players[net_first_slot()];
        PlayerCharSave* c = &p->save.stuff[p->character];
        for (i = 0; i < 14; i++) p->save.waves[p->character][i] = 0x1F;
        for (i = 0; i < 9; i++) c->crystals[i] = -1;
        c->garg_items[0] = -1;
        c->shards |= 6;
        c->runes |= 5;
        p->save_backup = p->save;
        p->exp = p->save.atts[p->character].exp = 5000;
    }
    memset(&n, 0, sizeof n);
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        if (net_local(i) && (active_players & (1 << i)) && p->state != 0) {
            const PlayerCharSave* c = &p->save_backup.stuff[p->character];
            add_progress(&n, &p->save, p->character, is_sumner(p), p->shards, p->runes);
            n.shards_seen |= is_sumner(p) ? 0x7FE : c->shards;
            n.runes_seen |= is_sumner(p) ? 0x1FFF : c->runes;
        } else if (!net_local(i) && net_connected(i) && s_h[i].known) {
            const MHero* h = &s_h[i].hero;
            const PlayerCharSave* c = &h->save.stuff[h->character];
            add_progress(&n, &h->save, h->character, h->sumner, h->shards, h->runes);
            n.shards_seen |= h->sumner ? 0x7FE : c->shards;
            n.runes_seen |= h->sumner ? 0x1FFF : c->runes;
        }
    }
    s_progress = n;
}

static u32 progress_sum(const Player* p) {
    const PlayerCharSave* c = &p->save.stuff[p->character];
    u32 sum = c->shards | p->shards;
    int i;
    sum = sum * 31 + (c->runes | p->runes);
    sum = sum * 31 + c->legend_items;
    for (i = 0; i < 14; i++) sum = sum * 31 + p->save.waves[p->character][i];
    for (i = 0; i < 9; i++) sum = sum * 31 + (u16)c->crystals[i];
    for (i = 0; i < 3; i++) sum = sum * 31 + (u16)c->garg_items[i];
    return sum;
}

void pc_hero_gains(s32 pidx, s32 kind, s32 idx);   /* tower.c */
void pc_autosave(s32 pidx);                        /* player.c */

static void test_own(const char* when);
static void gain(int kind, int index) {
    int i;
    switch (kind) {
    case NET_GAIN_CRYSTAL:
        if (index < 0 || index >= 9) return;
        if (s_progress.crystals[index] >= 0 && s_progress.crystals[index] < MAX_CRYSTALS[index]) s_progress.crystals[index]++;
        break;
    case NET_GAIN_GARG:
        if (index < 0 || index >= 3) return;
        if (s_progress.garg_items[index] >= 0 && s_progress.garg_items[index] < max_garg_items[index]) s_progress.garg_items[index]++;
        break;
    case NET_GAIN_RUNE: s_progress.runes |= 1 << index; break;
    case NET_GAIN_SHARD: s_progress.shards |= 1 << index; break;
    case NET_GAIN_LEGEND: s_progress.legend_items |= 1 << index; break;
    case NET_GAIN_WAVE:
        if (index >> 8 >= 14) return;
        s_progress.waves[index >> 8] |= 1 << (index & 0xFF);
        break;
    default: return;
    }
    for (i = 0; i < NPLAYERS; i++)
        if (net_local(i) && (s_members & (1 << i))) pc_hero_gains(i, kind, index);
    if (s_members && s_save_at == 0.0) s_save_at = host_seconds() + 2.0;
    test_own("after a find");
    host_log("online: found together: kind %d, %X%s\n", kind, index, s_members ? "" : " (not here yet: not ours)");
}

static void tell_gain(int kind, int index) {
    MGain m;
    head(&m.h, K_GAIN, 0);
    m.gain = (u8)kind;
    m.index = (u16)index;
    tell(&m, sizeof m);
}

int net_gain(int kind, int index) {
    static int last_kind, last_index, last_frame;
    if (net_progress() == NULL) return 0;
    if (s_applying) return 1;
    if (kind != NET_GAIN_CRYSTAL && kind != NET_GAIN_GARG) {   /* called for each hero in turn */
        if (kind == last_kind && index == last_index && host_frame_number() == last_frame) return 1;
        last_kind = kind;
        last_index = index;
        last_frame = host_frame_number();
    }
    gain(kind, index);
    tell_gain(kind, index);
    return 1;
}

int net_was_called_away(void) { return s_called_away; }

/* the heroes of this PC into their save files, wherever they are; last: they leave the game now */
static void test_own(const char* when) {
    int i, k;
    if (!g_host.headless) return;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        const PlayerCharSave* c = &p->save.stuff[p->character];
        u32 w = 0;
        if (!net_local(i) || !(active_players & (1 << i)) || p->state == 0) continue;
        for (k = 0; k < 14; k++) w = w * 31 + p->save.waves[p->character][k];
        host_log("online test: own hero %d %s: crystals %d %d %d %d garg %d runes %X shards %X legend %X level1 %X waves sum %X exp %d gold %d\n", i + 1, when,
                 c->crystals[0], c->crystals[1], c->crystals[2], c->crystals[3], c->garg_items[0], c->runes, c->shards, c->legend_items,
                 p->save.waves[p->character][1], w, (int)p->exp, (int)p->gold);
    }
}

static void save_heroes(int last) {
    int i;
    s_save_at = 0.0;
    if (game_mode == MG_PLAYER_SELECT) return;
    for (i = 0; i < NPLAYERS; i++) {
        Player* p = &players[i];
        if (!(s_members & (1 << i)) || !(active_players & (1 << i)) || p->state == 0 || p->state == 2 || p->state == 3 || is_sumner(p)) continue;
        if (p->state == FALLEN || p->state == DYING_HERO || p->health <= 0.0f) {
            if (!last) continue;   /* they come back in the tower, and are saved there */
            PlayerRestoreState(i);
        }
        pc_autosave(i);
    }
    test_own("saved");
}

void net_wave_finished(int world, int level) {
    int i;
    if (net_progress() == NULL) return;
    gain(NET_GAIN_WAVE, world << 8 | level);
    if (!net_guest()) tell_gain(NET_GAIN_WAVE, world << 8 | level);
    for (i = 0; i < NPLAYERS; i++)
        if (s_h[i].known && s_h[i].m.h.seq == s_loaded) s_h[i].hero.save.waves[s_h[i].hero.character][world] |= 1 << level;
}

static void send_hero(int num) {
    static MHero m;
    Player* p = &players[num];
    memset(&m, 0, sizeof m);
    head(&m.h, K_HERO, num);
    m.character = (s16)p->character;
    m.class_id = (s16)p->class_id;
    m.sumner = is_sumner(p);
    m.shards = p->shards;
    m.runes = p->runes;
    get_stats(p, &m.s);
    m.save = p->save;
    m.save.stuff[p->character].gold = p->gold;
    m.save.stuff[p->character].keys = p->keys;
    m.save.stuff[p->character].potions = p->numpotions;
    m.save.atts[p->character].exp = p->exp;
    m.save.atts[p->character].health = p->health;
    tell(&m, sizeof m);
    if (!(s_members & (1 << num))) test_own("enters");
    s_h[num].hero_sent = 1;
    s_members |= 1 << num;
    s_h[num].sent_character = p->character;
    s_h[num].sent_progress = progress_sum(p);
    s_h[num].sent_class = p->class_id;
}

void controls_net_slot(int num, int on);   /* controls.c */

static void puppet_remove(int num, const char* why) {
    if (!s_h[num].puppet) return;
    host_log("online: hero %d leaves the level here (%s)\n", num + 1, why);
    if (BossCritInst != NULL && BossCritInst->hdr != NULL) {
        Critter* c;
        for (c = BossCritInst; c != NULL; c = c->child)
            if (c->grabpidx == num) {
                PlayerUnsetGrabbed(&players[num]);
                c->grabpidx = -1;
            }
    }
    players[num].keys = 0;   /* they stay with their owner */
    if (players[num].state != 0) inactivate_player(num);
    controls_net_slot(num, 0);
    players[num].state = 0;
    s_h[num].puppet = 0;
}

static void place(Player* p, const f32* pos, f32 yaw) {
    f32 m[16];
    p->pos[0] = pos[0];
    p->pos[1] = pos[1];
    p->pos[2] = pos[2];
    p->angles[1] = yaw;
    p->move_yaw = yaw;
    CreateYPRMatrix(m, p->angles);
    CopyMat3(m, p->mat);
    p->floor_base = pos[1];
    UpdatePlayerWorldMat(p, 1);
}

static void puppet_add(int num) {
    Hero* h = &s_h[num];
    Player* p = &players[num];
    int again = p->state == FALLEN;
    if (!again) {
        clear_player(num, 1);
        controls_net_slot(num, 1);
    }
    p->index = num;
    if (num == s_quest && BossType >= 0 && QuestItemState >= 1 && QuestItemState <= 3) p->quest_state = 1;
    p->save = h->hero.save;
    p->hidden_code = NULL;
    p->character = h->hero.character;
    LoadPlyrData(num, p->character, 0);
    player_get_from_save(p, h->hero.character);
    p->class_id = h->hero.class_id;
    put_stats(p, &h->hero.s);
    p->motion_state = 0;
    p->health = h->m.health > 1.0f ? h->m.health : 1.0f;
    h->puppet = 1;
    activate_player(num);
    p->exit_dest = game_wave;
    put_stats(p, &h->hero.s);
    p->health = h->m.health > 1.0f ? h->m.health : 1.0f;
    place(p, h->m.pos, h->m.yaw);
    setup_player_display(num);
    h->edges_known = 0;
    host_log("online: hero %d (%d, level %d) joins the level here at %.1f %.1f %.1f\n", num + 1, (int)p->character, (int)p->level,
             p->pos[0], p->pos[1], p->pos[2]);
}

static void puppets_frame(void) {
    double now = host_seconds();
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &s_h[i];
        Player* p = &players[i];
        int fresh = net_remote(i) && h->at > 0 && now - h->at < HERO_LOST && h->m.h.seq == s_loaded;
        if (h->puppet && !fresh && !end_of_stage) {
            puppet_remove(i, !net_on() || (!net_guest() && !net_connected(i)) ? "gone" : "not here");
            continue;
        }
        if (!fresh || !in_level()) continue;
        if ((!h->puppet || p->state == FALLEN) && h->known && (h->m.state == 1 || h->m.state == 4) &&
            MBBackgroundLoading() == 0) {
            puppet_add(i);
        } else if (h->puppet && h->m.state == DYING_HERO && (p->state == 1 || p->state == 4)) {
            p->state = DYING_HERO;
            p->just_killed = 4;
            p->health = 0.0f;
        } else if (h->puppet && h->m.state == FALLEN && (p->state == 1 || p->state == 4)) {
            p->health = 0.0f;
            kill_player(i);
        } else if (h->puppet && p->state == 1) {
            p->health = h->m.health;
            p->power_target = h->m.power;
        }
    }
}

/* this PC's heroes, every frame */
static void send_moves(void) {
    double now = host_seconds();
    int i, k;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &s_h[i];
        Player* p = &players[i];
        PLAYERCONTROL* c = &PlayerControl[i];
        MMove m;
        Stats s;
        const f32* cam;
        u32 e;
        if (!net_local(i) || !(active_players & (1 << i)) || p->state == 0 || p->state == 2 || p->state == 3) continue;
        if (!s_ready || game_mode != MG_PLAY || start_of_stage != 0) continue;
        if (!h->hero_sent || h->sent_character != p->character || h->sent_class != p->class_id) send_hero(i);
        get_stats(p, &s);
        if (now - h->stats_at > 0.5) {
            f32 health = h->sent.health;
            if (h->sent_progress != progress_sum(p)) send_hero(i);
            h->sent.health = s.health;   /* the moves carry it */
            if (memcmp(&h->sent, &s, sizeof s)) {
                MStats ms;
                head(&ms.h, K_STATS, i);
                ms.s = s;
                tell(&ms, sizeof ms);
                h->sent = s;
                h->stats_at = now;
            } else {
                h->sent.health = health;
            }
        }
        e = (u32)c->edges & ACTION_BITS & ~0xFFu;
        if (e) {
            for (k = EDGES - 1; k > 0; k--) h->edges[k] = h->edges[k - 1];
            h->edges[0] = e;
            h->nedges++;
        }
        memset(&m, 0, sizeof m);
        head(&m.h, Q_HERO, i);
        m.clock = (u32)(now * 1000.0);
        m.state = (u8)p->state;
        m.action = (s16)p->action;
        m.health = p->health;
        m.power = p->power_target;
        m.pos[0] = p->pos[0];
        m.pos[1] = p->pos[1];
        m.pos[2] = p->pos[2];
        m.yaw = p->move_yaw;
        m.levels = (u32)c->levels & ACTION_BITS;
        m.nedges = h->nedges;
        memcpy(m.edges, h->edges, sizeof m.edges);
        m.joyang = c->joyang;
        m.joymag = c->joymag;
        m.fireang = c->fireang;
        m.firemag = c->firemag;
        cam = party_camera(i, MboxWinPtr->worldcammat.mat);
        m.camyaw = atan2(cam[8], cam[10]) + PI;
        m.mouse = (u8)pc_mouse_aimed[i];
        m.mouseyaw = pc_mouse_world_yaw[i];
        net_send_quick(net_guest() ? 0 : -1, &m, sizeof m);
    }
}

static void got_move(const MMove* m) {
    Hero* h = &s_h[m->h.slot];
    f32 dt;
    int k, jump;
    if (!net_remote(m->h.slot)) return;
    if (h->at > 0 && h->m.h.seq == m->h.seq && (s32)(m->clock - h->m.clock) <= 0 && host_seconds() - h->at < 1.0) return;
    dt = (m->clock - h->m.clock) * 0.001f;
    jump = h->at <= 0 || h->m.h.seq != m->h.seq || dt <= 0.0f || dt > 0.5f || dist2(m->pos, h->m.pos) > SNAP_DIST * SNAP_DIST;
    for (k = 0; k < 3; k++) {
        f32 v = jump ? 0.0f : (m->pos[k] - h->m.pos[k]) / dt;
        h->vel[k] = jump ? 0.0f : h->vel[k] + 0.4f * (v - h->vel[k]);
    }
    if (m->joymag < 0.1f && h->m.joymag < 0.1f) h->vel[0] = h->vel[1] = h->vel[2] = 0.0f;
    h->m = *m;
    h->at = host_seconds();
}

/* what the other PCs' heroes press, as their owners said */
static void puppet_controls(void) {
    int i, k;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &s_h[i];
        PLAYERCONTROL* c = &PlayerControl[i];
        u32 e = 0;
        if (!h->puppet) continue;
        k = (u8)(h->m.nedges - h->edges_seen);
        if (!h->edges_known) k = 0;
        h->edges_known = 1;
        h->edges_seen = h->m.nedges;
        for (k = k > EDGES ? EDGES : k; k > 0; k--) e |= h->m.edges[k - 1];
        c->inactive = 0;
        c->levels = (s32)h->m.levels;
        c->edges = c->repedges = (s32)e;
        c->special = 0;
        c->joyang = h->m.joyang;
        c->joymag = h->m.joymag;
        c->fireang = h->m.fireang;
        c->firemag = h->m.firemag;
        pc_mouse_aimed[i] = h->m.mouse;
        pc_mouse_world_yaw[i] = h->m.mouseyaw;
    }
}

int net_puppet_camera(int num, float* yaw) {
    if (!net_remote(num) || !s_h[num].puppet) return 0;
    *yaw = s_h[num].m.camyaw;
    return 1;
}

int net_puppet_move(int num, const float* pos, float* dpos) {
    const Hero* h = &s_h[num];
    f32 age, k, to[3], d;
    int i;
    if (!net_remote(num) || !h->puppet) return 0;
    age = (f32)(host_seconds() - h->at);
    age = age > 0.2f ? 0.2f : age;
    for (i = 0; i < 3; i++) to[i] = h->m.pos[i] + h->vel[i] * age;
    d = dist2(to, pos);
    k = d > SNAP_DIST * SNAP_DIST ? 1.0f : 1.0f - __builtin_expf(-15.0f * SPF);
    for (i = 0; i < 3; i++) dpos[i] = (to[i] - pos[i]) * k;
    return 1;
}

int net_puppet_yaw(int num, float* yaw) {
    if (!net_remote(num) || !s_h[num].puppet) return 0;
    *yaw = wrap(*yaw + wrap(s_h[num].m.yaw - *yaw) * (1.0f - __builtin_expf(-20.0f * SPF)));
    return 1;
}

int net_puppet_action(int num, int now, int* next) {
    const Hero* h = &s_h[num];
    if (!net_remote(num) || !h->puppet || players[num].state == DYING_HERO || h->m.state == DYING_HERO) return 0;
    if (BossType >= 0 && players[num].quest_state >= 2) return 0;   /* the boss weakener is used here too */
    *next = h->m.action;
    return *next != now;
}

void net_puppet_grabs(struct Player* p) {
    if (net_remote(p->index)) p->speech_req = NULL;
}

/* ---- levels ---- */
static void level_message(MLevel* m) {
    memset(m, 0, sizeof *m);
    head(&m->h, K_LEVEL, 0);
    m->h.seq = s_target;
    m->progress = s_progress;
    m->wave = s_target_wave;
    m->quest = (s8)s_quest;
    m->seed = s_seed;
    m->party = (u8)s_party_size;
    m->revive = (u8)g_coop.revive;
    m->shared_loot = (u8)g_coop.shared_loot;
    m->shared_xp = (u8)g_coop.shared_xp;
    m->veteran = (u8)g_coop.veteran;
    m->multiplayer = (u8)g_coop.multiplayer;
}

static void forget_enemies(void) {
    int i;
    for (i = 0; i < ENEMY_SLOTS; i++) {
        memset(&s_e[i], 0, sizeof s_e[i]);
        s_e[i].mine = -1;
    }
    s_snap_time_known = 0;
    memset(s_c, 0, sizeof s_c);
    memset(&s_boss, 0, sizeof s_boss);
    s_crit_time_known = 0;
}

void net_level_over(void) {
    int i;
    if (!s_was_on) return;
    s_ready = 0;
    for (i = 0; i < NPLAYERS; i++) puppet_remove(i, "level over");
}

#define SECRET(wave) ((wave) >> 8 == 12)
static void new_target(s32 wave) {
    int i, at, k;
    if (SECRET(wave) && !SECRET(s_target_wave) && s_target != 0 && recorded_wave == s_target_wave) {
        free(s_kept.log);
        s_kept.log = malloc(s_log_size + 1);
        memcpy(s_kept.log, s_log != NULL ? s_log : (u8*)"", s_log_size);
        s_kept.size = s_log_size;
        s_kept.wave = s_target_wave;
        s_kept.seed = s_seed;
        s_kept.party = s_party_size;
        s_kept.made = s_made;
    }
    s_goes_on = SECRET(s_target_wave) && s_kept.log != NULL && wave == s_kept.wave;
    s_target = s_target == 0xFFFF ? 1 : s_target + 1;
    s_target_wave = wave;
    s_seed = (u32)(host_seconds() * 1000.0) & 0x7FFF;
    s_party_size = 0;
    s_quest = -1;
    for (i = NPLAYERS - 1; i >= 0; i--) {
        const Player* p = &players[i];
        const MHero* h = &s_h[i].hero;
        u32 has = net_local(i) ? ((active_players & (1 << i)) && p->state != 0 ? p->save.stuff[p->character].legend_items : 0)
                : net_connected(i) && s_h[i].known ? h->save.stuff[h->character].legend_items : 0;
        if (has & (1 << (wave >> 8 & 15))) s_quest = i;
    }
    for (i = 0; i < NPLAYERS; i++)
        s_party_size += net_connected(i) || (net_local(i) && (active_players & (1 << i)));
    s_log_size = 0;
    s_pend_size = 0;
    if (s_goes_on) {
        s_seed = s_kept.seed;
        s_kept_made = s_kept.made;
        s_party_size = s_kept.party;
        for (at = 0; at < s_kept.size; at += 4 + k) {
            Head* h = (Head*)(s_kept.log + at + 4);
            memcpy(&k, s_kept.log + at, 4);
            h->seq = s_target;
            keep(&s_log, &s_log_size, &s_log_cap, h, k);
        }
    }
    if (!SECRET(wave)) {
        free(s_kept.log);
        s_kept.log = NULL;
    }
}

/* the level everybody plays next, and what has happened in it; peer -1: to all */
static void tell_target(int peer, const MLevel* m) {
    int at, k;
    net_send(peer, m, sizeof *m);
    for (at = 0; at < s_log_size; at += 4 + k) {
        memcpy(&k, s_log + at, 4);
        net_send(peer, s_log + at + 4, k);
    }
}

/* host: the level is over, the others end it too and come along to `wave` */
static void announce(s32 wave, int quit) {
    MLevel m;
    if (!net_on() || net_guest() || s_loaded == 0 || s_announced) return;
    new_target(wave);
    s_announced = 1;
    collect_progress();
    level_message(&m);
    m.from = s_loaded;
    m.quit = (u8)quit;
    tell_target(-1, &m);
    host_log("online: everybody goes to level %03X, number %d%s\n", (int)wave, s_target, quit ? " (level given up)" : "");
}

/* the way gamemain.c goes on after the exit to `dest` */
void net_leaving(int dest) {
    s32 wave = TowerWave;
    if (!net_on() || net_guest() || s_announced) return;
    if (game_wave == TowerWave || (skip_wave != 0 && skip_wave != 12)) wave = dest;
    else if (BossType == E_GARM || BossType == E_SKORNE2) wave = TowerWave;
    else if (CurWorld == 12 || ((CurWorld == 5 || CurWorld == 6) && CurLevel == 0)) wave = game_wave + 1;
    announce(wave, 0);
}
void net_quit_level(void) { announce(TowerWave, 1); }
void net_level_ends(void) { announce(TowerWave, 0); }   /* nobody is left standing: no exit was taken */

int net_guest_wave(int wave) {   /* gamemain.c next_world: a guest goes where the host is by now */
    return net_guest() && s_target != 0 ? s_target_wave : wave;
}

/* a screen of its own (hero select, the shop) opens from the tower's menu: the level stays the same for the others */
void net_menu_screen(void) {
    if (!s_was_on) return;
    host_log("online: this PC leaves the tower for a menu\n");
    net_level_over();
}

void net_level_begin(void) {
    int i;
    s_called_away = 0;
    if (!net_on()) return;
    net_level_over();
    forget_enemies();
    s_resuming = s_target != 0 && s_loaded == s_target && !s_announced && game_wave == s_target_wave;
    if (s_resuming) {
        host_log("online: back in level %03X, number %d\n", (int)game_wave, s_target);
    } else if (net_guest()) {
        s_loaded = s_target != 0 && game_wave == s_target_wave ? s_target : 0;
        s_from = 0;
        s_called_at = 0.0;
        host_log("online: level %03X %s\n", (int)game_wave, s_loaded ? "as the host's" : "on our own");
    } else {
        MLevel m;
        int fresh = !s_announced || s_target_wave != game_wave;
        if (fresh) new_target(game_wave);
        s_announced = 0;
        s_loaded = s_target;
        collect_progress();
        level_message(&m);
        if (fresh) tell_target(-1, &m);
        else net_send(-1, &m, sizeof m);
        if (s_goes_on) {
            host_log("online: the level goes on, %d bytes of it\n", s_log_size);
            s_resuming = 1;
            s_came_back = 1;
            s_made = s_kept_made;
        }
        s_goes_on = 0;
        host_log("online: level %03X, number %d, %d heroes\n", (int)game_wave, s_target, (int)s_party_size);
    }
    for (i = 0; i < NPLAYERS; i++) s_h[i].hero_sent = 0;
}

void net_level_ready(void) {
    if (net_on()) s_ready = !net_guest() || s_loaded != 0;
    s_ready_at = host_seconds();
    s_safe_until = s_target != 0 && s_came_back ? s_ready_at + 4.0 : 0.0;   /* old explosions are not to hurt */
    s_came_back = 0;
    if (g_host.headless && s_ready)
        host_log("online test: progress: waves %02X %02X %02X %02X crystals %d %d %d %d %d %d %d %d garg %d %d %d shards %X/%X runes %X/%X legend %X veterans %d new %d\n",
                 s_progress.waves[1], s_progress.waves[2], s_progress.waves[7], s_progress.waves[8], s_progress.crystals[0],
                 s_progress.crystals[1], s_progress.crystals[2], s_progress.crystals[3], s_progress.crystals[4], s_progress.crystals[5],
                 s_progress.crystals[6], s_progress.crystals[7], s_progress.garg_items[0], s_progress.garg_items[1],
                 s_progress.garg_items[2], s_progress.shards, s_progress.shards_seen, s_progress.runes, s_progress.runes_seen,
                 s_progress.legend_items, s_progress.veterans, (int)TowerNewPlayer);
}

unsigned net_item_seed(unsigned seed) { return net_on() && (!net_guest() || s_loaded) ? s_seed : seed; }
int net_party(int count) { return net_on() && (!net_guest() || s_loaded) && s_party_size > count ? s_party_size : count; }
int net_next_level(int wave) {
    if (g_coop_test_tour && s_loaded >= 2 && skip_wave == 0) return 0;   /* the test does not leave the level */
    if (!net_guest() || s_loaded == 0 || skip_wave != 0) return wave;
    return s_loaded != s_target && s_from == s_loaded ? s_target_wave : 0;
}

/* ---- cameras and what is awake around the other PCs' heroes ---- */
static int own_heroes(void) {
    int i, n = 0;
    for (i = 0; i < NPLAYERS; i++) n += net_local(i) && (players[i].state == 1 || players[i].state == 4);
    return n;
}
int net_camera_skips(int num) { return net_remote(num) && own_heroes() > 0; }

static int stands(int i) { return net_remote(i) && s_h[i].puppet && (players[i].state == 1 || players[i].state == 4); }

int net_near(const float* pos, float radius) {
    int i;
    f32 reach = radius + FAR_DIST;
    if (!net_on() || net_guest()) return 0;
    for (i = 0; i < NPLAYERS; i++)
        if (stands(i) && dist2(pos, players[i].pos) < reach * reach) return 1;
    return 0;
}
const float* net_focus(const float* pos, const float* focus) {
    int i;
    if (!net_on() || net_guest()) return focus;
    for (i = 0; i < NPLAYERS; i++)
        if (stands(i) && dist2(pos, players[i].col_pos) < dist2(pos, focus)) focus = players[i].col_pos;
    return focus;
}
int net_enemy_parts(void) {
    int i, j, n = 0;
    if (!net_on()) return 0;
    for (i = 0; i < NPLAYERS; i++) {
        int alone = stands(i);
        for (j = 0; j < NPLAYERS && alone; j++)
            if (j != i && (j < i || net_local(j)) && (players[j].state == 1 || players[j].state == 4) &&
                dist2(players[i].pos, players[j].pos) < FAR_DIST * FAR_DIST)
                alone = 0;
        n += alone;
    }
    return n;
}

/* ---- damage ---- */
void net_enemies_run(int on) { s_in_enemies = on; }

int net_damage_player(int num, float amount, int sound, int type, const float* dir) {
    MHurt m;
    if (net_on() && host_seconds() < s_safe_until) return 0;
    if (!net_on() || s_applying) return -2;
    if (net_local(num)) return net_guest() && s_in_enemies ? 0 : -2;
    if (net_guest() || !s_in_enemies || players[num].state != 1) return 0;
    memset(&m, 0, sizeof m);
    head(&m.h, K_HURT, num);
    m.amount = amount;
    m.sound = sound;
    m.type = type;
    if (dir != NULL) {
        memcpy(m.dir, dir, 12);
        m.has_dir = 1;
    }
    tell_owner(num, &m, sizeof m);
    return 0;
}

int net_damage_enemy(struct Enemy* e, float amount, int num, int type, float* pos, float* dir, int effects) {
    int slot = e - enemies;
    MHit m;
    if (!net_on() || s_applying) return -2;
    if (!decides(num)) return e->state == 1 || e->state == 7 ? 0 : -1;
    if (!net_guest()) return -2;
    if (s_e[slot].mine < 0) return -1;
    memset(&m, 0, sizeof m);
    head(&m.h, K_HIT, num);
    m.enemy = (s16)slot;
    m.gen = (u8)s_e[slot].mine;
    m.amount = amount;
    m.type = type;
    if (dir != NULL) {
        memcpy(m.dir, dir, 12);
        m.has_dir = 1;
    }
    tell(&m, sizeof m);
    s_e[slot].hit_at = host_seconds();
    return -2;
}

void net_awards(int on) { s_awarding = on; }
int net_give_xp(int num, float xp) {
    MAmount m;
    if (!net_remote(num)) return 0;
    if (s_awarding) {
        head(&m.h, K_XP, num);
        m.amount = xp;
        tell_owner(num, &m, sizeof m);
    }
    return 1;
}

void net_heal(int from, int num, float amount) {
    MAmount m;
    if (!decides(from) || !net_remote(num) || s_applying) return;
    head(&m.h, K_HEAL, num);
    m.amount = amount;
    tell_owner(num, &m, sizeof m);
}

int net_give_gold(int num, int gold) {
    MAmount m;
    if (!net_remote(num)) return 0;
    head(&m.h, K_COINS, num);
    m.amount = (f32)gold;
    tell_owner(num, &m, sizeof m);
    return 1;
}

/* ---- enemies ---- */
void net_enemy_made(int slot, int level) {
    if (net_on() && !net_guest()) {
        s_e[slot].gen++;
        s_e[slot].level = (u8)level;
    }
}

void net_enemy_shot(struct Enemy* e, int shot, const float* to, const float* from) {
    MShot m;
    if (!net_on() || net_guest() || !s_ready) return;
    head(&m.h, K_SHOT, 0);
    m.enemy = (s16)(e - enemies);
    m.gen = s_e[m.enemy].gen;
    m.shot = (u8)shot;
    memcpy(m.to, to, 12);
    memcpy(m.from, from, 12);
    tell(&m, sizeof m);
}

static void send_enemies(void) {
    static double next;
    double now = host_seconds();
    u8 buf[NET_MAX_QUICK];
    MEnemies* m = (MEnemies*)buf;
    EnemyInfo* out = (EnemyInfo*)(m + 1);
    int i, n = 0, max = (int)((sizeof buf - sizeof *m) / sizeof *out);
    if (!in_level() || now < next) return;
    next = now + SNAPSHOT_TIME;
    memset(m, 0, sizeof *m);
    head(&m->h, Q_ENEMIES, 0);
    m->clock = (u32)(now * 1000.0);
    for (i = 0; i < ENEMY_SLOTS; i++)
        if (enemies[i].state != 0 && enemies[i].state != 6 && enemies[i].type != BossType) m->used[i >> 3] |= 1 << (i & 7);
    for (i = 0; i < ENEMY_SLOTS; i++) {
        const Enemy* e = &enemies[i];
        if (!(m->used[i >> 3] & (1 << (i & 7)))) continue;
        if (n == max) {
            m->n = (u8)n;
            net_send_quick(-1, buf, sizeof *m + n * sizeof *out);
            n = 0;
        }
        out[n].slot = (u8)i;
        out[n].gen = s_e[i].gen;
        out[n].type = (u8)e->type;
        out[n].level = s_e[i].level;
        out[n].state = (u8)e->state;
        out[n].action = (u8)e->action;
        out[n].ai = (u8)e->algorithm;
        out[n].alpha = (u8)(e->objgrp.node != NULL ? MBTreeGetAlpha(e->objgrp.node) : 0);
        out[n].yaw = (u16)(s32)(wrap(e->pyr[1]) * (32767.0f / PI));
        out[n].health = (u16)(e->health < 0.0f ? 0.0f : e->health > 6500.0f ? 65000.0f : e->health * 10.0f);
        memcpy(out[n].pos, e->objgrp.worldmat[3], 12);
        n++;
    }
    m->n = (u8)n;
    net_send_quick(-1, buf, sizeof *m + n * sizeof *out);
}

static void got_enemies(const MEnemies* m, int size) {
    const EnemyInfo* in = (const EnemyInfo*)(m + 1);
    double now = host_seconds();
    int i, k;
    if (m->h.seq != s_loaded || !s_ready || size < (int)(sizeof *m + m->n * sizeof *in)) return;
    if (s_snap_time_known && (s32)(m->clock - s_snap_clock) < 0) return;   /* late: a newer one is here */
    s_snap_clock = m->clock;
    s_snap_time_known = 1;
    s_snap_at = now;
    for (i = 0; i < ENEMY_SLOTS; i++)
        if (!(m->used[i >> 3] & (1 << (i & 7)))) s_e[i].have = 0;
    for (i = 0; i < m->n; i++) {
        Slot* s;
        f32 dt;
        if (in[i].slot >= ENEMY_SLOTS) continue;
        s = &s_e[in[i].slot];
        dt = (f32)(now - s->at);
        for (k = 0; k < 3; k++) {
            f32 v = s->have && s->i.gen == in[i].gen && dt > 0.02f && dt < 0.5f ? (in[i].pos[k] - s->i.pos[k]) / dt : 0.0f;
            s->vel[k] = v > 40.0f || v < -40.0f ? 0.0f : v;
        }
        s->i = in[i];
        s->have = 1;
        s->at = now;
    }
}

/* a guest's enemy, instead of its own thinking. 0: go on as usual (it is dying, or nothing is there) */
int net_mirror_enemy(int slot) {
    Slot* s = &s_e[slot];
    Enemy* e = &enemies[slot];
    f32 k, age, to[3], m[16];
    double now = host_seconds();
    int i;
    if (!net_guest() || s_loaded == 0) return 0;
    if (e->state == 8) {   /* falling here; it falls to the end */
        if (s->mine >= 0) {
            s->killed_gen = (u8)s->mine;
            s->killed_at = now;
            s->mine = -1;
        }
        return 0;
    }
    if (e->state != 0 && (!s->have || s->mine != s->i.gen)) {   /* the host has no such enemy (any more) */
        kill_enemy(slot);
        s->mine = -1;
        return 1;
    }
    if (!s->have) return 1;
    if (e->state == 0) {
        if (s->mine >= 0) {   /* it went without falling, by a hit of ours */
            s->killed_gen = (u8)s->mine;
            s->killed_at = now;
            s->mine = -1;
        }
        if (s->i.state == 8 || (s->killed_at > 0 && s->killed_gen == s->i.gen && now - s->killed_at < KILL_TIME)) return 1;
        if (s->i.type >= 34 || enemy_model[s->i.type] < 0) return 1;
        s_applying++;
        init_enemy(slot, s->i.pos, s->i.type, s->i.level, s->i.ai);
        s_applying--;
        if (e->objgrp.node == NULL) {
            e->state = 0;
            return 1;
        }
        s->mine = s->i.gen;
        s->killed_at = 0;
        e->pyr[1] = (s16)s->i.yaw * (PI / 32767.0f);
        add_target(&e->objgrp.worldmat[0][0]);
    }
    if (s->i.state == 8) {   /* it fell on the host's PC */
        s_applying++;
        damage_enemy(e, 99999.0f, -1, 0, NULL, NULL, 1);
        s_applying--;
        return 0;
    }
    if (now - s->hit_at > 0.2 + net_ping(0) * 0.001) e->health = s->i.health * 0.1f;
    if (e->state != s->i.state && (s->i.state == 1 || s->i.state == 7)) e->state = s->i.state;
    GetObjWorldMat(&e->objgrp, e->coll_offset, e->attn_offset);
    age = (f32)(now - s->at);
    age = age > 0.1f ? 0.1f : age;
    for (i = 0; i < 3; i++) to[i] = s->i.pos[i] + s->vel[i] * age;
    k = dist2(to, e->objgrp.worldmat[3]) > SNAP_DIST * SNAP_DIST ? 1.0f : 1.0f - __builtin_expf(-12.0f * SPF);
    for (i = 0; i < 3; i++) e->objgrp.worldmat[3][i] += k * (to[i] - e->objgrp.worldmat[3][i]);
    e->floory = e->objgrp.worldmat[3][1];
    e->pyr[1] = wrap(e->pyr[1] + k * wrap((s16)s->i.yaw * (PI / 32767.0f) - e->pyr[1]));
    CreateYPRMatrix(m, e->pyr);
    CopyMat3(m, &e->objgrp.worldmat[0][0]);
    if (e->atree.root != 0) {
        e->daction = s->i.action;
        e->action = DoEnemyAction(e);
        e->anim_done = e->action == e->daction ? -1 : 0;
    }
    e->attack_flag = 0;
    e->attack_index = -1;
    e->damage = 0.0f;
    e->damagetype = 0;
    e->damagedir[0] = e->damagedir[1] = e->damagedir[2] = 0.0f;
    if (e->type == 24) MBTreeSetAlpha(e->objgrp.node, s->i.alpha, 1);
    ProcessSkinFX(&e->skinfx, e->objgrp.node, 0);
    UpdateObjWorldMat(&e->objgrp);
    if (e->shadow != NULL) {
        e->shadow->mat[3][0] = e->objgrp.worldmat[3][0];
        e->shadow->mat[3][1] = e->objgrp.worldmat[3][1];
        e->shadow->mat[3][2] = e->objgrp.worldmat[3][2];
        MBTreeClearFlags(e->shadow, 2, 0);
    }
    return 1;
}

/* ---- golems, gargoyles and generals (critter.c), and the level's moving parts ----
 * Bosses go their own way, below. */
#define BOSS 255                 /* MCHit.critter */
static int s_hitting;            /* a guest's hit on the boss is being shown */
static int part_index(const Critter* c) {
    int n = 0;
    const Critter* p = c;
    if (p->parent == NULL) return 0;
    for (p = p->parent; p != NULL && p != c; p = p->child) n++;
    return n;
}
static int critter_counts(const Critter* c) {
    return c->hdr != NULL && c->parent == NULL && c->hdr->desc->etype != 4;
}

void net_critter_made(struct Critter* c) {
    if (net_on() && !net_guest()) s_c[c - CritterInsts].gen++;
}

static Crit* mirrored(const Critter* c) {   /* a guest's critter that is the host's */
    int i;
    if (!net_follows()) return NULL;
    while (c->parent != NULL) c = c->parent;
    for (i = 0; i < CRITTERS; i++)
        if (s_c[i].c == c) return &s_c[i];
    return NULL;
}

int net_damage_critter(struct Critter* c, float amount, int num, unsigned type, float* pos, float* dir, int audio) {
    MCHit m;
    Crit* s = NULL;
    int boss = c->hdr != NULL && c->hdr->desc->etype == 4;
    if (!net_on() || s_applying || s_hitting || c->hdr == NULL) return -2;
    if (!decides(num)) return c->state >= 2 ? 0 : -1;
    if (!net_guest()) return -2;
    if (boss ? !s_boss.have : (s = mirrored(c)) == NULL) return -1;
    memset(&m, 0, sizeof m);
    head(&m.h, K_CHIT, num);
    m.part = (u8)part_index(c);
    m.critter = boss ? BOSS : (u8)(s - s_c);
    m.gen = boss ? 0 : s->mine;
    m.hitnode = c->hitnodeidx;
    m.amount = amount;
    m.type = type;
    m.audio = (u8)audio;
    if (dir != NULL) {
        memcpy(m.dir, dir, 12);
        m.has_dir = 1;
    }
    tell(&m, sizeof m);
    if (boss) {   /* all of the hit shows here, but its health is the host's */
        f32 health[PARTS];
        Critter* p;
        int i, result;
        for (p = BossCritInst, i = 0; p != NULL && i < PARTS; p = p->child, i++) {
            health[i] = p->health;
            p->health = p->health + 1000000.0f;
        }
        s_hitting = 1;
        result = CritterDamage(c, amount, num, type, pos, dir, audio);
        s_hitting = 0;
        for (p = BossCritInst, i = 0; p != NULL && i < PARTS; p = p->child, i++) p->health = health[i];
        return result;
    }
    s->hit_at = host_seconds();
    return -2;
}

static void hit_critter(const MCHit* m) {
    Critter* c = m->critter == BOSS ? BossCritInst : &CritterInsts[m->critter];
    f32 dir[3];
    s16 node;
    int i;
    if (c == NULL || c->hdr == NULL) return;
    if (m->critter == BOSS)
        for (i = 0; i < m->part && c != NULL; i++) c = c->child;
    else if (!critter_counts(c) || s_c[m->critter].gen != m->gen) return;
    if (c == NULL || c->hdr == NULL) return;
    node = c->hitnodeidx;
    memcpy(dir, m->dir, 12);
    c->hitnodeidx = m->hitnode < c->hdr->ncolnodes ? m->hitnode : -1;
    CritterDamage(c, m->amount, m->h.slot, m->type, NULL, m->has_dir ? dir : NULL, m->audio);
    c->hitnodeidx = node;
}

static void send_critters(void) {
    static double next;
    double now = host_seconds();
    u8 buf[NET_MAX_QUICK];
    MCritters* m = (MCritters*)buf;
    CritterInfo* out = (CritterInfo*)(m + 1);
    int i, n = 0;
    if (!in_level() || now < next) return;
    next = now + SNAPSHOT_TIME;
    head(&m->h, Q_CRITTERS, 0);
    m->clock = (u32)(now * 1000.0);
    for (i = 0; i < CRITTERS; i++) {
        const Critter* c = &CritterInsts[i];
        if (!critter_counts(c)) continue;
        out[n].slot = (u8)i;
        out[n].gen = s_c[i].gen;
        out[n].etype = (u8)c->hdr->desc->etype;
        out[n].state = (u8)c->state;
        out[n].move = c->move;
        out[n].yaw = (s16)(wrap(c->curyaw) * (32767.0f / PI));
        out[n].health = c->health;
        memcpy(out[n].pos, c->worldpos, 12);
        n++;
    }
    m->n = (u8)n;
    net_send_quick(-1, buf, sizeof *m + n * sizeof *out);
}

static void got_critters(const MCritters* m, int size) {
    const CritterInfo* in = (const CritterInfo*)(m + 1);
    double now = host_seconds();
    int i, k;
    if (m->h.seq != s_loaded || !s_ready || size < (int)(sizeof *m + m->n * sizeof *in)) return;
    if (s_crit_time_known && (s32)(m->clock - s_crit_clock) < 0) return;
    s_crit_clock = m->clock;
    s_crit_time_known = 1;
    for (i = 0; i < CRITTERS; i++) s_c[i].seen = 0;
    for (i = 0; i < m->n; i++) {
        Crit* s;
        f32 dt;
        if (in[i].slot >= CRITTERS) continue;
        s = &s_c[in[i].slot];
        dt = (f32)(now - s->at);
        for (k = 0; k < 3; k++) {
            f32 v = s->have && s->i.gen == in[i].gen && dt > 0.02f && dt < 0.5f ? (in[i].pos[k] - s->i.pos[k]) / dt : 0.0f;
            s->vel[k] = v > 40.0f || v < -40.0f ? 0.0f : v;
        }
        s->i = in[i];
        s->have = s->seen = 1;
        s->at = now;
    }
    for (i = 0; i < CRITTERS; i++) s_c[i].have = s_c[i].seen;
}

/* a guest: the host's critters come and go here too (before they are processed) */
void net_critters_frame(void) {
    double now = host_seconds();
    int i;
    if (!net_follows() || !s_ready) return;
    for (i = 0; i < CRITTERS; i++) {
        Crit* s = &s_c[i];
        Critter* c = s->c;
        if (c != NULL && c->hdr == NULL) {   /* it fell here to the end */
            s->killed_gen = s->mine;
            s->killed_at = now;
            c = s->c = NULL;
        }
        if (c != NULL && c->state != 1 && (!s->have || s->i.gen != s->mine)) {
            CritterDelInst(c);
            c = s->c = NULL;
        }
        if (c == NULL && s->have && s->i.state != 1 &&
            !(s->killed_at > 0 && s->killed_gen == s->i.gen && now - s->killed_at < KILL_TIME)) {
            f32 mat[4][4], pyr[3] = {0.0f, 0.0f, 0.0f};
            if (s->i.etype >= 9 || CritterETypes[s->i.etype][0] == NULL) continue;
            CopyMat4(unitmat, &mat[0][0]);
            pyr[1] = s->i.yaw * (PI / 32767.0f);
            CreateYPRMatrix(&mat[0][0], pyr);
            mat[0][3] = mat[1][3] = mat[2][3] = 0.0f;
            mat[3][3] = 1.0f;
            memcpy(mat[3], s->i.pos, 12);
            c = CritterNewInst(s->i.etype, 0, mat);
            if (c == NULL) continue;
            c->waypoint = NULL;
            s->c = c;
            s->mine = s->i.gen;
            s->killed_at = 0;
        }
    }
}

/* the move the host's critter is doing. 0: go on as usual (it is falling, or this PC runs it) */
int net_critter_move(struct Critter* c, int* move) {
    Crit* s = mirrored(c);
    if (s == NULL || c->state == 1) return 0;
    if (s->i.state == 1) {   /* it fell on the host's PC */
        s_applying++;
        c->health = 0.0f;
        CritterDamage(c, 99999.0f, -1, 0x01000000, NULL, NULL, 0);
        s_applying--;
        return 0;
    }
    if (host_seconds() - s->hit_at > 0.2 + net_ping(0) * 0.001) c->health = s->i.health;
    if (c->state < s->i.state && s->i.state <= 3) c->state = s->i.state;
    c->dmgtaken = 0.0f;
    c->kbvel[0] = c->kbvel[1] = c->kbvel[2] = 0.0f;
    if (s->i.move < 0 || s->i.move >= c->hdr->nmoves) return 0;
    *move = s->i.move;
    return 1;
}

/* ... and where it stands */
void net_critter_place(struct Critter* c) {
    Crit* s = mirrored(c);
    f32 k, age, to[3];
    int i;
    if (s == NULL || c->state == 1) return;
    age = (f32)(host_seconds() - s->at);
    age = age > 0.1f ? 0.1f : age;
    for (i = 0; i < 3; i++) to[i] = s->i.pos[i] + s->vel[i] * age;
    k = dist2(to, c->worldpos) > SNAP_DIST * SNAP_DIST ? 1.0f : 1.0f - __builtin_expf(-12.0f * SPF);
    for (i = 0; i < 3; i++) c->worldpos[i] += k * (to[i] - c->worldpos[i]);
    c->curyaw = wrap(c->curyaw + k * wrap(s->i.yaw * (PI / 32767.0f) - c->curyaw));
    CopyMat3(unitmat, &c->mtx[0][0]);
    YawMat3(c->mtx[0], c->curyaw);
}

/* ---- bosses ----
 * The level brings its boss on every PC. A guest's does the moves of the host's, aims at the same hero and stands where it
 * stands; its health, its broken parts, its fall and what it throws are the host's to say. */
void pc_critter_kill(Critter* c);                       /* critter.c */
void pc_critter_node(Critter* c, s32 idx, f32 part);
void pc_item_thrown(struct item* item, f32* vel);       /* boss.c */

static Critter* boss(void) { return BossCritInst != NULL && BossCritInst->hdr != NULL && BossCritInst->hdr->desc->etype == 4 ? BossCritInst : NULL; }

static void send_boss(void) {
    static double next;
    double now = host_seconds();
    const Critter* c = boss();
    MBoss m;
    int i;
    if (BossType < 0 || !in_level() || now < next) return;
    next = now + SNAPSHOT_TIME;
    memset(&m, 0, sizeof m);
    head(&m.h, Q_BOSS, 0);
    m.clock = (u32)(now * 1000.0);
    m.active = BossActive != 0;
    m.dead = c == NULL;
    m.quest = (u8)QuestItemState;
    if (c != NULL) {
        m.freeze = c->freezetime;
        m.blind = c->blindtime;
        m.fireball = c->maxfballtime;
        m.yaw = (s16)(wrap(c->curyaw) * (32767.0f / PI));
        memcpy(m.pos, c->worldpos, 12);
        for (; c != NULL && m.nparts < PARTS; c = c->child) {
            BossPart* p = &m.part[m.nparts++];
            p->state = (u8)c->state;
            p->target = (s8)c->tgtpidx;
            p->grabs = (s8)c->grabpidx;
            p->move = c->move;
            p->health = c->health;
            for (i = 0; i < NODES && i < c->hdr->ncolnodes; i++) {
                const CritterHitNode* n = &c->colnodes[i];
                f32 part = n->maxdamage > 0.0f ? n->damage / n->maxdamage : 0.0f;
                p->node[i] = part >= 1.0f ? 255 : part <= 0.0f ? 0 : (u8)(part * 254.0f);
            }
        }
    }
    net_send_quick(-1, &m, sizeof m - (PARTS - m.nparts) * sizeof m.part[0]);
}

static void got_boss(const void* data, int size) {
    MBoss m;
    double now = host_seconds();
    f32 dt;
    int k;
    if (size < (int)(sizeof m - sizeof m.part)) return;
    memset(&m, 0, sizeof m);
    memcpy(&m, data, size < (int)sizeof m ? size : (int)sizeof m);
    if (m.h.seq != s_loaded || !s_ready || m.nparts > PARTS || size < (int)(sizeof m - (PARTS - m.nparts) * sizeof m.part[0])) return;
    if (s_boss.have && (s32)(m.clock - s_boss.m.clock) <= 0) return;
    dt = (f32)(now - s_boss.at);
    for (k = 0; k < 3; k++) {
        f32 v = s_boss.have && dt > 0.02f && dt < 0.5f ? (m.pos[k] - s_boss.m.pos[k]) / dt : 0.0f;
        s_boss.vel[k] = v > 40.0f || v < -40.0f ? 0.0f : v;
    }
    if (!s_boss.have || m.quest != s_boss.m.quest) s_boss.quest_at = now;
    if (m.nparts > 0 && (!s_boss.have || m.part[0].grabs != s_boss.m.part[0].grabs)) s_boss.grab_at = now;
    s_boss.m = m;
    s_boss.have = 1;
    s_boss.at = now;
}

int net_boss_follows(void) { return BossType >= 0 && net_follows(); }
int net_boss_awake(void) { return s_boss.have && !s_boss.m.dead && s_boss.m.part[0].state == 3; }
int net_boss_grabs(const struct Critter* c) {
    int i = part_index(c), num = i < s_boss.m.nparts ? s_boss.m.part[i].grabs : -1;
    return s_boss.have && num >= 0 && num < NPLAYERS && players[num].state == 1 && players[num].node != NULL ? num : -1;
}
int net_quest_hero(void) { return s_quest; }

/* the boss weakener: every PC plays it by itself; a guest who is behind catches up */
static void follow_quest(Critter* c) {
    int q = s_boss.m.quest, i;
    if (q > 6 || q <= QuestItemState || host_seconds() - s_boss.quest_at < (QuestItemState == 5 ? 2.0 : 0.5)) return;
    host_log("online: boss weakener %d, the host's is at %d\n", (int)QuestItemState, q);
    if (q <= 3) {
        QuestItemState = QuestItemState < 2 ? 2 : 3;
        QuestItemTimer = 0.0f;
        return;
    }
    for (i = 0; i < NPLAYERS; i++)
        if (players[i].quest_state != 0 && QuestItemState < 2) players[i].quest_state = 0;   /* used before this PC came */
    if (q == 6) {
        c->maxfballtime = 0.0f;
        if (QuestWeaponSfx >= 0) QuestWeaponSfx = DeleteEffect(QuestWeaponSfx, 1);
        QuestItemState = 6;
    } else {
        QuestItemState = 4;
    }
}

int net_boss_moves(struct Critter* c) {
    const MBoss* m = &s_boss.m;
    Critter* p;
    int i, k;
    if (!net_boss_follows() || !s_boss.have || c->state == 1) return 0;
    if (m->dead || m->part[0].state == 1) {
        host_log("online: the boss fell on the host's PC\n");
        pc_critter_kill(c);
        return 0;
    }
    follow_quest(c);
    if (m->active && !BossActive) BossActivate(c, 0);
    if (m->freeze - c->freezetime > 60 || c->freezetime - m->freeze > 60) c->freezetime = m->freeze;
    if (c->freezetime > 0 && c->freezetex < 0) c->freezetex = MBOX_FindTexture_Sub("SEETHROUGH", 0, item_model2, item_model2, 1);   /* the weakener has not hit here yet */
    if (m->blind - c->blindtime > 60 || c->blindtime - m->blind > 60) c->blindtime = m->blind;
    if (QuestItemState >= 5) c->maxfballtime = m->fireball;
    for (p = c, i = 0; p != NULL; p = p->child, i++) {
        const BossPart* b = &m->part[i];
        if (i >= m->nparts) {
            p->dmove = -1;
            continue;
        }
        p->pattern = p->patidx = p->dpattern = -1;
        p->dmgtaken = 0.0f;
        p->health = b->health;
        p->dtgtpidx = b->target >= 0 && b->target < NPLAYERS && players[b->target].state == 1 ? b->target : -1;
        if (p->state != 1 && b->state == 1) pc_critter_kill(p);
        for (k = 0; k < NODES && k < p->hdr->ncolnodes; k++)
            if (b->node[k] != 0) pc_critter_node(p, k, b->node[k] == 255 ? 1.0f : b->node[k] / 255.0f);
        p->dmove = b->move < p->hdr->nmoves ? b->move : -1;
        if (p->grabpidx >= 0 && b->grabs < 0 && host_seconds() - s_boss.grab_at > 1.0) {   /* it let go there, and here it will not */
            PlayerUnsetGrabbed(&players[p->grabpidx]);
            p->grabpidx = -1;
        }
    }
    if (c->dmove < 0) c->dmove = c->move < 0 ? 0 : c->move;
    return 1;
}

void net_boss_place(struct Critter* c) {
    f32 k, age, to[3];
    int i;
    if (!net_boss_follows() || !s_boss.have || s_boss.m.dead || c->state == 1) return;
    age = (f32)(host_seconds() - s_boss.at);
    age = age > 0.1f ? 0.1f : age;
    for (i = 0; i < 3; i++) to[i] = s_boss.m.pos[i] + s_boss.vel[i] * age;
    k = dist2(to, c->worldpos) > SNAP_DIST * SNAP_DIST ? 1.0f : 1.0f - __builtin_expf(-12.0f * SPF);
    for (i = 0; i < 3; i++) c->worldpos[i] += k * (to[i] - c->worldpos[i]);
    c->curyaw = wrap(c->curyaw + k * wrap(s_boss.m.yaw * (PI / 32767.0f) - c->curyaw));
    CopyMat3(unitmat, &c->mtx[0][0]);
    YawMat3(c->mtx[0], c->curyaw);
}

/* lifts and gates that move all the time keep the host's step */
#define TURNING 0x300
static void send_anims(void) {
    static double next;
    u8 buf[NET_MAX_QUICK];
    MAnims* m = (MAnims*)buf;
    AnimInfo* out = (AnimInfo*)(m + 1);
    int i, n = 0, max = (int)((sizeof buf - sizeof *m) / sizeof *out);
    if (!in_level() || host_seconds() < next) return;
    next = host_seconds() + 1.0;
    head(&m->h, Q_ANIMS, 0);
    for (i = 0; i < WorldInfo.nworldanims && n < max; i++) {
        const struct worldanim* w = &WorldInfo.worldanims[i];
        if (w->seqinfo == NULL || !(w->state & TURNING) || !(w->state & 1)) continue;
        out[n].index = (u16)i;
        out[n].back = (w->state & 2) != 0;
        out[n].frame = w->frame;
        n++;
    }
    m->n = (u16)n;
    if (n > 0) net_send_quick(-1, buf, sizeof *m + n * sizeof *out);
}

static void got_anims(const MAnims* m, int size) {
    const AnimInfo* in = (const AnimInfo*)(m + 1);
    f32 late = net_ping(0) * 0.0005f * 30.0f;   /* half the way there and back, in animation frames */
    int i;
    if (m->h.seq != s_loaded || !s_ready || size < (int)(sizeof *m + m->n * sizeof *in)) return;
    for (i = 0; i < m->n; i++) {
        struct worldanim* w;
        f32 f, d;
        if (in[i].index >= WorldInfo.nworldanims) continue;
        w = &WorldInfo.worldanims[in[i].index];
        if (!(w->state & TURNING) || !(w->state & 1)) continue;
        f = in[i].frame + (in[i].back ? -late : late);
        if (f < 0.0f || f > w->nframes - 1) continue;   /* it turns round about now */
        d = f - w->frame;
        if (((w->state & 2) != 0) == in[i].back && d < 1.5f && d > -1.5f) continue;
        w->frame = f;
        w->state = (s16)((w->state & ~2) | (in[i].back ? 2 : 0));
    }
}

/* ---- items ----
 * The items the level starts with have the same place in Items on every PC. What comes later is known by a number of
 * its own: what was in chest N by CHILD + N, what the host added by MADE + a count. */
#define ITEMS 4096
#define CHILD 0x4000
#define MADE 0x8000
#define NO_ID 0xFFFF
static u16 s_item[ITEMS];        /* 0: from the start of the level */
static int s_first_made;         /* Items from here on came later */
static s16 s_fresh[32];          /* the host's new items, told to the others once they are in place */
static int s_nfresh;
static int s_chest_index = -1;

#pragma pack(push, 1)
typedef struct { Head h; u16 id; s16 index, value; f32 amount; s32 type; f32 pos[3]; } MItem;   /* what the kind needs */
typedef struct { Head h; u16 id; f32 vel[3]; } MThrown;
typedef struct { Head h; u16 id; s16 info; s16 active, nograb; s8 minoff, opener; s32 value, properties; f32 duration, mat[16]; } MNew;
typedef struct { Head h; u16 id; s8 daction, state; u8 flag, camera; } MTrigger;
#pragma pack(pop)

void net_items_loaded(void) {
    memset(s_item, 0, sizeof s_item);
    if (!s_resuming) s_made = 0;
    s_nfresh = 0;
    s_first_made = NumItems;
}
void net_item_slot(int index) {
    if (index >= 0 && index < ITEMS) s_item[index] = NO_ID;
}
void net_chest_child(struct item* chest, struct item* child) {
    int c = chest - Items, i = child - Items;
    if (i < ITEMS && c < ITEMS) s_item[i] = s_item[c] == 0 ? CHILD + c : NO_ID;
}
static u16 item_id(const struct item* item) {
    int i = item - Items;
    return i < 0 || i >= ITEMS ? NO_ID : s_item[i] != 0 ? s_item[i] : (u16)i;
}
static struct item* find_item(u16 id) {
    int i;
    if (id == NO_ID) return NULL;
    if (id < CHILD) return id < NumItems && s_item[id] == 0 && Items[id].active != -1 ? &Items[id] : NULL;
    for (i = 0; i < NumItems && i < ITEMS; i++)
        if (s_item[i] == id && Items[i].active != -1) return &Items[i];
    return NULL;
}

/* the host's items that nobody else knows yet */
static void tell_fresh(void) {
    int i;
    for (i = 0; i < s_nfresh; i++) {
        struct item* item = &Items[s_fresh[i]];
        MNew m;
        if (item->active == -1) continue;
        head(&m.h, K_NEW, 0);
        m.id = item_id(item);
        m.info = (s16)(item->info - WorldInfo.iteminfo);
        m.active = item->active;
        m.minoff = item->minoff;
        m.opener = item->opener;
        m.nograb = item->info->type == 1 ? item->data.powerup.nograb : 0;
        m.value = item->info->type == 1 ? item->data.powerup.value : 0;
        m.properties = item->info->type == 1 ? item->data.powerup.properties : 0;
        m.duration = item->info->type == 1 ? item->data.powerup.duration : 0.0f;
        memcpy(m.mat, item->objgrp.worldmat, sizeof m.mat);
        tell(&m, sizeof m);
    }
    s_nfresh = 0;
}
void net_item_made(struct item* item) {
    int i = item - Items;
    if (!net_on() || net_guest() || !s_ready || i >= ITEMS || s_nfresh >= 32) return;
    s_item[i] = MADE + s_made++ % 0x7F00;
    s_fresh[s_nfresh++] = (s16)i;
}

static void item_message(MItem* m, int kind, int num, const struct item* item) {
    if (!net_guest()) tell_fresh();
    memset(m, 0, sizeof *m);
    head(&m->h, kind, num < 0 ? 0 : num);
    m->id = item_id(item);
}
static int telling(void) { return net_on() && s_ready && !s_applying; }

int net_chest_index(int index) { return s_chest_index >= 0 ? s_chest_index : index; }

void net_chest_opened(struct item* chest, int num) {
    MItem m;
    if (!telling()) return;
    item_message(&m, K_OPEN, num, chest);
    m.index = chest->data.container.index;
    tell(&m, sizeof m);
}
void net_door_opened(struct item* door, int num) {
    MItem m;
    if (!telling()) return;
    item_message(&m, K_DOOR, num, door);
    tell(&m, sizeof m);
}
void net_gold_taken(struct item* chest, int num) {
    MItem m;
    if (!telling()) return;
    item_message(&m, K_GOLD, num, chest);
    tell(&m, sizeof m);
}
void net_grabbed(struct item* item, int num, int before) {
    MItem m;
    int gone;
    if (!telling() || net_remote(num) || item->info->type != 1) return;
    gone = (item->active & 0x100) != 0;
    if (!gone && item->data.powerup.value == before) return;
    item_message(&m, K_GRAB, num, item);
    m.index = (s16)gone;
    m.type = item->data.powerup.value;
    tell(&m, sizeof m);
}
int net_damage_item(struct item* item, float amount, unsigned type, int num, float* result) {
    MItem m;
    if (!net_on() || s_applying || (net_guest() && s_loaded == 0)) return 0;
    if (!decides(num)) {
        *result = item->armor == -1 ? -1.0f : item->health > 0 ? (f32)item->health : 1.0f;
        return 1;
    }
    item_message(&m, K_DAMAGE, num, item);
    m.value = (s16)(num < 0 ? -1 : num);
    m.amount = amount;
    m.type = (s32)type;
    s_applying++;
    *result = DamageItem(item, amount, type, num);
    s_applying--;
    m.index = item->info->type == 2 ? item->data.container.index : -1;
    if (s_ready) tell(&m, sizeof m);
    return 1;
}
void net_item_woke(struct item* item) {
    MItem m;
    if (net_guest() || !telling()) return;
    item_message(&m, K_WAKE, 0, item);
    tell(&m, sizeof m);
}
void net_item_gone(struct item* item) {
    MItem m;
    if (net_guest() || !telling()) return;
    item_message(&m, K_GONE, 0, item);
    tell(&m, sizeof m);
}
void net_item_bag(struct item* item, const float* pos) {
    MItem m;
    if (!net_on() || net_guest() || !s_ready || item == NULL) return;
    item_message(&m, K_BAG, 0, item);
    memcpy(m.pos, pos, 12);
    tell(&m, sizeof m);
}
void net_item_thrown(struct item* item, const float* vel) {
    MThrown m;
    if (!net_on() || net_guest() || !s_ready || item == NULL) return;
    tell_fresh();
    head(&m.h, K_THROWN, 0);
    m.id = item_id(item);
    memcpy(m.vel, vel, 12);
    tell(&m, sizeof m);
}
void net_trigger(struct item* item, int daction, int state, int flags, int camera) {
    struct worldobj* t = item->data.trigger.target;
    MTrigger m;
    if (net_guest() || !telling()) return;
    if (item->daction == daction && !camera && (t == NULL || (t->triggerstate == state && t->flags == flags))) return;
    head(&m.h, K_TRIGGER, 0);
    m.id = item_id(item);
    m.daction = item->daction;
    m.state = t != NULL ? t->triggerstate : 0;
    m.flag = t != NULL && (t->flags & 0x04000000) != 0;
    m.camera = (u8)camera;
    tell(&m, sizeof m);
}

void pc_secret_coin(void);         /* items.c */
void net_coin_found(void) {
    if (net_on() && s_save_at == 0.0) s_save_at = host_seconds() + 2.0;
}

static void expire(struct item* item, int time) {
    item->activetime = (s16)time;
    item->active |= 0x100;
}

/* takes the host's word on the level: a guest, or the host doing its own again */
static int follows(void) { return net_guest() || s_replaying; }

static void apply_item(const Head* h, int size) {
    const MItem* m = (const MItem*)h;
    struct item* item;
    int num = h->slot, i;
    if (h->kind == K_NEW) {
        const MNew* n = (const MNew*)h;
        f32 mat[16];
        if (!follows() || size < (int)sizeof *n || n->info < 0 || find_item(n->id) != NULL) return;
        memcpy(mat, n->mat, sizeof mat);
        item = AddItemSub(&WorldInfo.iteminfo[n->info], mat);
        i = item - Items;
        if (i < ITEMS) s_item[i] = n->id;
        item->active = n->active & ~0x4000;
        item->minoff = n->minoff;
        item->opener = n->opener;
        if (item->info->type == 1) {
            item->data.powerup.value = n->value;
            item->data.powerup.nograb = n->nograb;
            item->data.powerup.duration = n->duration;
            item->data.powerup.properties = n->properties;
        }
        if (item->minoff == 0) MBTreeClearFlags(item->objgrp.node, 2, 0);
        else MBTreeSetFlags(item->objgrp.node, 2, 0);
        return;
    }
    if (h->kind == K_THROWN) {
        const MThrown* t = (const MThrown*)h;
        f32 vel[3];
        if (!follows() || size < (int)sizeof *t || (item = find_item(t->id)) == NULL) return;
        memcpy(vel, t->vel, 12);
        pc_item_thrown(item, vel);
        return;
    }
    if (h->kind == K_TRIGGER) {
        const MTrigger* t = (const MTrigger*)h;
        struct worldobj* w;
        if (!follows() || size < (int)sizeof *t || (item = find_item(t->id)) == NULL || item->info->type != 5) return;
        item->daction = t->daction;
        w = item->data.trigger.target;
        if (w != NULL) {
            w->triggerstate = t->state;
            if (t->flag) w->flags |= 0x04000000;
            else w->flags &= ~0x04000000;
        }
        if (t->camera) {
            if (item->data.trigger.flags & 0x1000) ShakeCamera(0, 0, 0xB4, 0x64, 0.1f);
            if (t->camera == 2 && item->data.trigger.camid >= 0) {
                TRANSMITTER* p = &Transmitters[item->data.trigger.camid];
                TriggerCameraActivate((u8*)w, p->pos, p->pyr, p->delay, 30, 0);
            }
        }
        return;
    }
    if (size < (int)sizeof *m || (item = find_item(m->id)) == NULL) return;
    switch (h->kind) {
    case K_OPEN:
        if (item->info->type != 2 || item->action != 0 || (item->active & 1)) break;
        AudioOpenChest(item->objgrp.coll_pos);
        item->active |= 1;
        item->opener = (s8)num;
        item->data.container.index = m->index;
        if (m->index >= 0) {
            s32 opener = num;
            OpenChest(item, &opener);
        }
        break;
    case K_DOOR:
        if (item->info->type != 7 || (item->active & 1)) break;
        item->active |= 1;
        AudioDoor(item->objgrp.coll_pos, item->info->info.subtype);
        break;
    case K_GOLD:
        if (item->info->type == 2) expire(item, 8);
        break;
    case K_GRAB: {
        int kind = item->info->info.subtype;
        if (item->info->type != 1) break;
        item->data.powerup.value = m->type;
        if (!m->index) break;
        if (kind == 1 && !s_replaying) pc_secret_coin();
        if (kind == 10) {   /* what it gives came with K_GAIN */
            if (!s_replaying) RuneDispTimer = 300;
            RuneItem = 0;
        }
        for (i = 0; i < NPLAYERS; i++)
            if (players[i].speech_req == (s32*)item) players[i].speech_req = NULL;
        expire(item, 8);
        if (item->data.powerup.container != NULL) {
            if (item->objgrp.node != NULL && item->objgrp.node->parent != ItemRootNode) {
                MBNodeSetParent(item->objgrp.node, ItemRootNode);
                UpdateObjWorldMat(&item->objgrp);
            }
            expire(item->data.powerup.container, 8);
        }
        break;
    }
    case K_DAMAGE:
        if (item->info->type == 2 && m->index >= 0 && !(item->active & 1)) s_chest_index = m->index;
        DamageItem(item, m->amount, (u32)m->type, m->value);
        s_chest_index = -1;
        break;
    case K_WAKE:
        if (!follows()) break;
        item->active |= 1;
        item->daction = 1;
        break;
    case K_GONE:
        if (follows()) DeleteItem(item, 0);
        break;
    case K_BAG: {
        f32 pos[3];
        if (!follows()) break;
        memcpy(pos, m->pos, 12);
        if (host_seconds() - s_ready_at < 3.0) {   /* it lies there long since */
            item->minoff = 0;
            MBTreeClearFlags(item->objgrp.node, 2, 0);
            memcpy(item->objgrp.worldmat[3], pos, 12);
            PlaceItem(item);
            break;
        }
        item->minoff = 10;
        StartBagFX(pos, item, 0.0f);
        break;
    }
    }
}

/* ---- messages come in ---- */
static void apply_level_event(int peer, const Head* h, int size) {
    int num = h->slot;
    s_applying++;
    switch (h->kind) {
    case K_HIT: {
        const MHit* m = (const MHit*)h;
        Enemy* e = &enemies[m->enemy];
        f32 dir[3];
        if (net_guest() || size < (int)sizeof *m || num != peer || m->enemy < 0 || m->enemy >= ENEMY_SLOTS) break;
        if (e->state == 0 || e->state == 8 || s_e[m->enemy].gen != m->gen) break;
        memcpy(dir, m->dir, 12);
        damage_enemy(e, m->amount, num, m->type, NULL, m->has_dir ? dir : NULL, 1);
        break;
    }
    case K_CHIT: {
        const MCHit* m = (const MCHit*)h;
        if (!net_guest() && size >= (int)sizeof *m && num == peer && (m->critter < CRITTERS || m->critter == BOSS)) hit_critter(m);
        break;
    }
    case K_SHOT: {
        const MShot* m = (const MShot*)h;
        if (!net_guest() || size < (int)sizeof *m || m->enemy < 0 || m->enemy >= ENEMY_SLOTS) break;
        if (enemies[m->enemy].state == 1 && s_e[m->enemy].mine == m->gen) {
            f32 to[3], from[3];
            memcpy(to, m->to, 12);
            memcpy(from, m->from, 12);
            EnemyStartMissile(&enemies[m->enemy], to, from, m->shot);
        }
        break;
    }
    default:
        if (h->kind < K_LOGGED) break;
        apply_item(h, size);
        if (s_replaying) break;
        if (net_guest()) log_it(h, size);
        else tell_but(peer, h, size);   /* a guest's hero did it: the others and the log */
        break;
    }
    s_applying--;
}

static void got_message(int peer, const u8* data, int size) {
    const Head* h = (const Head*)data;
    int num = h->slot;
    if (size < (int)sizeof *h || num >= NPLAYERS) return;
    if (h->kind > K_BOUND) {
        if (h->seq != s_target && (h->seq != s_loaded || !s_ready || game_mode != MG_PLAY)) return;
        if (!s_ready || s_loaded != h->seq || game_mode != MG_PLAY || s_resuming) {
            keep(&s_pend, &s_pend_size, &s_pend_cap, data, size);
            return;
        }
        apply_level_event(peer, h, size);
        return;
    }
    switch (h->kind) {
    case K_LEVEL: {
        const MLevel* m = (const MLevel*)data;
        if (!net_guest() || size < (int)sizeof *m) break;
        if (h->seq == s_target) break;   /* it was announced */
        s_target = h->seq;
        s_target_wave = m->wave;
        s_from = m->from;
        s_quit = m->quit;
        s_quest = m->quest;
        s_called_at = host_seconds();
        s_progress = m->progress;
        s_log_size = 0;
        s_seed = m->seed;
        s_party_size = m->party;
        g_coop.revive = m->revive;
        g_coop.shared_loot = m->shared_loot;
        g_coop.shared_xp = m->shared_xp;
        g_coop.veteran = m->veteran;
        g_coop.multiplayer = m->multiplayer > 2 ? 0 : m->multiplayer;
        s_pend_size = 0;
        host_log("online: the host is in level %03X, number %d, multiplayer mode %d\n", (int)m->wave, s_target, g_coop.multiplayer);
        break;
    }
    case K_HERO:
        if (size < (int)sizeof(MHero) || !net_remote(num) || (!net_guest() && num != peer)) break;
        s_h[num].hero = *(const MHero*)data;
        s_h[num].known = 1;
        if (!s_h[num].greeted) {
            s_h[num].greeted = 1;
            if (net_guest() && num == 0) note(6.0, "You are in the game of %s", hero_name(num));
            else if (net_guest() && host_seconds() - s_joined_at < 3.0) note(6.0, "%s is here too", hero_name(num));
            else note(6.0, "%s joined the game", hero_name(num));
        }
        if (!net_guest()) tell_but(peer, data, size);
        if (s_h[num].puppet && players[num].character != s_h[num].hero.character) puppet_remove(num, "another hero");
        break;
    case K_GAIN: {
        const MGain* m = (const MGain*)data;
        if (size < (int)sizeof *m || (m->gain != NET_GAIN_WAVE && m->gain > NET_GAIN_LEGEND) || (m->gain != NET_GAIN_WAVE && m->index > 15)) break;
        gain(m->gain, m->index);
        if (!net_guest()) tell_but(peer, data, size);
        break;
    }
    case K_NAME:
    case K_LOBBY:
    case K_SAY:
        online_message(peer, data, size);
        break;
    case K_LEFT:
        if (!net_guest() || num == net_slot()) break;
        note(6.0, "%s left the game", hero_name(num));
        puppet_remove(num, "gone");
        memset(&s_h[num], 0, sizeof s_h[num]);
        break;
    case K_STATS:
        if (size < (int)sizeof(MStats) || !net_remote(num) || (!net_guest() && num != peer)) break;
        s_h[num].hero.s = ((const MStats*)data)->s;
        if (!net_guest()) tell_but(peer, data, size);
        if (s_h[num].puppet) {
            if (players[num].state != 1 && players[num].state != 4) break;   /* the keys of a fallen hero drop here */
            put_stats(&players[num], &s_h[num].hero.s);
            WritePlayerInfo(num);
        }
        break;
    case K_HURT: {
        const MHurt* m = (const MHurt*)data;
        f32 dir[3];
        if (size < (int)sizeof *m || !net_local(num) || !in_level()) break;
        memcpy(dir, m->dir, 12);
        s_applying++;
        damage_player(num, m->amount, m->sound, m->type, m->has_dir ? dir : NULL);
        s_applying--;
        break;
    }
    case K_HEAL:
    case K_XP:
    case K_COINS:
        if (size < (int)sizeof(MAmount)) break;
        if (net_remote(num)) {   /* from one guest to another */
            if (!net_guest()) net_send(num, data, size);
            break;
        }
        if (!in_level() || players[num].state != 1) break;
        if (h->kind == K_XP) coop_net_xp(num, ((const MAmount*)data)->amount);
        else if (h->kind == K_COINS) coop_net_gold(num, (int)((const MAmount*)data)->amount);
        else heal_player(&players[num], ((const MAmount*)data)->amount);
        break;
    }
}

static void receive(void) {
    static u8 buf[NET_MAX_MESSAGE];
    int peer, size, n = 0;
    while ((size = net_receive_quick(&peer, buf, sizeof buf)) > 0) {
        const Head* h = (const Head*)buf;
        if (size < (int)sizeof *h || h->slot >= NPLAYERS) continue;
        if (h->kind == Q_HERO && size >= (int)sizeof(MMove) && (net_guest() || h->slot == peer)) {
            got_move((const MMove*)buf);
            if (!net_guest()) {
                int p;
                for (p = 1; p < NET_PEERS; p++)
                    if (p != peer && net_connected(p)) net_send_quick(p, buf, size);
            }
        } else if (net_guest() && h->kind == Q_ENEMIES && size >= (int)sizeof(MEnemies)) {
            got_enemies((const MEnemies*)buf, size);
        } else if (net_guest() && h->kind == Q_CRITTERS && size >= (int)sizeof(MCritters)) {
            got_critters((const MCritters*)buf, size);
        } else if (net_guest() && h->kind == Q_ANIMS && size >= (int)sizeof(MAnims)) {
            got_anims((const MAnims*)buf, size);
        } else if (net_guest() && h->kind == Q_BOSS) {
            got_boss(buf, size);
        }
    }
    if (s_resuming && s_ready && game_mode == MG_PLAY) {
        int at, k;
        s_resuming = 0;
        s_replaying = 1;
        for (at = 0; at < s_log_size; at += 4 + k) {
            memcpy(&k, s_log + at, 4);
            apply_level_event(0, (const Head*)(s_log + at + 4), k);
        }
        s_replaying = 0;
    }
    if (s_ready && s_pend_size > 0 && game_mode == MG_PLAY && s_loaded == s_target) {
        int at = 0, end = s_pend_size;
        u8* pend = s_pend;
        s_pend = NULL;
        s_pend_size = s_pend_cap = 0;
        while (at < end) {
            int k;
            memcpy(&k, pend + at, 4);
            apply_level_event(net_guest() ? 0 : ((const Head*)(pend + at + 4))->slot, (const Head*)(pend + at + 4), k);
            at += 4 + k;
        }
        free(pend);
    }
    while (n++ < 2000) {
        peer = -1;
        size = net_peek(&peer, buf, sizeof buf);
        if (size <= 0) break;
        net_take(peer);
        got_message(peer, buf, size);
    }
}

/* ---- the frame ---- */
void net_start(void) {
    if (g_host.netsim[0]) {
        int a = 0, b = 0, c = 0;
        sscanf(g_host.netsim, "%d,%d,%d", &a, &b, &c);
        net_simulate(a, b, c);
    }
    if (g_host.headless) net_this_pc_only();
    forget_enemies();
    if (g_host.net_host) net_host(g_host.net_host);
    else if (g_host.net_join[0] && !g_coop_test_join) net_join(g_host.net_join);
}

/* somebody joined: the level and all that happened in it, and the heroes */
static void welcome(int peer) {
    MLevel m;
    int i;
    host_log("online: player %d is connected\n", peer + 1);
    if (s_target != 0) {
        level_message(&m);
        tell_target(peer, &m);
    }
    for (i = 0; i < NPLAYERS; i++) {
        if (net_local(i)) s_h[i].hero_sent = 0;
        else if (i != peer && s_h[i].known && net_connected(i)) net_send(peer, &s_h[i].hero, sizeof(MHero));
    }
}

static void test_tour(void);
static void test_exit(void);
static void test_boss(void);
extern f32 BossActivateTime;   /* critter.c */
static void test_secret(void);
void net_input(void) {
    static int last_state;
    int st, i;
    online_tick();
    if (g_host.headless && g_coop_test_join && host_frame_number() == g_coop_test_join) net_join(g_host.net_join);
    st = net_state();
    if (st != last_state) {
        host_log("online: %s%s\n", st == NET_HOSTING ? "hosting" : st == NET_JOINING ? "joining" : st == NET_JOINED ? "joined" :
                 st == NET_LOST ? "lost: " : "off", st == NET_LOST ? net_problem() : "");
        if (st == NET_JOINED) s_joined_at = host_seconds();
        if (on_pages()) ;
        else if (st == NET_HOSTING) note(8.0, "Friends can join you now");
        else if (st == NET_JOINED) note(6.0, "Connected to the host");
        else if (st == NET_LOST) note(10.0, "%s", net_problem());
        last_state = st;
    }
    if (!net_on()) {
        if (s_was_on) {   /* the level goes on here alone */
            for (i = 0; i < NPLAYERS; i++) puppet_remove(i, "connection lost");
            save_heroes(0);
            s_members = 0;
            coop_settings_load();
            s_loaded = s_target = s_from = 0;
            s_announced = s_resuming = 0;
            s_log_size = s_pend_size = 0;
            s_ready = 0;
            memset(s_h, 0, sizeof s_h);
            s_was_on = 0;
        }
        return;
    }
    s_was_on = 1;
    if (!net_guest()) {
        for (i = 1; i < NET_PEERS; i++) {
            int here = net_connected(i);
            if (here != s_here[i]) {
                s_here[i] = here;
                if (here) {
                    memset(&s_h[i], 0, sizeof s_h[i]);
                    welcome(i);
                    online_peer(i, 1);
                } else {
                    Head gone;
                    host_log("online: player %d is gone\n", i + 1);
                    note(6.0, "%s left the game", hero_name(i));
                    online_peer(i, 0);
                    head(&gone, K_LEFT, i);
                    tell(&gone, sizeof gone);
                    puppet_remove(i, "gone");
                    s_h[i].known = 0;
                    s_h[i].at = 0;
                }
            }
            if (!here) net_reserve(i, i >= online_max() || (active_players & (1 << i)) != 0);
        }
    }
    if (optmenu_active != 0) {   /* the game goes on behind a menu: this PC's heroes stand still */
        for (i = 0; i < NPLAYERS; i++) {
            PLAYERCONTROL* c = &PlayerControl[i];
            if (net_local(i)) {
                c->levels = c->edges = c->repedges = c->special = 0;
                c->joymag = c->firemag = 0.0f;
            }
        }
    }
    receive();
    puppet_controls();
    if (g_host.headless) {
        test_tour();
        test_boss();
        test_secret();
        test_exit();
    }
}

void net_play_frame(void) {
    if (!net_on()) return;
    if (net_guest() && s_target != 0 && s_loaded != s_target && skip_wave == 0 && start_of_stage == 0 && end_of_stage == 0 &&
        cam_wait == 0 && s_from == s_loaded && s_loaded != 0 && host_seconds() - s_called_at < 4.0 &&
        !SECRET(s_target_wave) && !SECRET(game_wave)) {
        if (s_quit && !quit_level) {
            host_log("online: the host gave the level up\n");
            quit_level = 1;
        }
    } else if (net_guest() && s_target != 0 && s_loaded != s_target && skip_wave == 0 && quit_level == 0 && start_of_stage == 0 &&
               end_of_stage == 0 && cam_wait == 0) {
        host_log("online: following the host to level %03X\n", (int)s_target_wave);
        if (SECRET(s_target_wave) && !SECRET(game_wave)) {   /* as the host does: this level goes on afterwards */
            int me = net_first_slot();
            skip_wave = (s_target_wave & 0xFF) + 3;
            SaveStage(-1, me, players[me].pos, s_target_wave & 0xFF);
        } else if (SECRET(game_wave) && recorded_wave >= 0 && recorded_wave == s_target_wave) {
            skip_wave = 13;
            s_came_back = 1;
        } else {
            skip_wave = 0x10000 + s_target_wave;
            recorded_wave = -1;
        }
        s_called_away = 1;
    }
    puppets_frame();
    if (s_save_at != 0.0 && host_seconds() > s_save_at && in_level()) save_heroes(0);
}

static void test_log(void) {
    static double next;
    int i, n = 0, dying = 0;
    f32 health = 0.0f;
    if (!g_host.headless || host_seconds() < next) return;
    next = host_seconds() + 1.0;
    for (i = 0; i < ENEMY_SLOTS; i++) {
        n += enemies[i].state != 0;
        dying += enemies[i].state == 8;
        if (enemies[i].state != 0) health += enemies[i].health;
    }
    host_log("online test: clock %u frame %d wave %03X level %d/%d enemies %d (%d falling) health %.0f ping %d items %d\n",
             (unsigned)(GetTickCount() / 1000 % 1000), host_frame_number(), (int)game_wave, s_loaded, s_target, n, dying, health,
             net_ping(net_guest() ? 0 : 1), (int)NumItems);
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        if (p->state != 0)
            host_log("online test:   hero %d%s state %d action %d health %.0f exp %d gold %d keys %d at %.1f %.1f %.1f yaw %.2f\n", i + 1,
                     net_remote(i) ? " (theirs)" : "", (int)p->state, (int)p->action, p->health, (int)p->exp, (int)p->gold, (int)p->keys,
                     p->pos[0], p->pos[1], p->pos[2], p->move_yaw);
    }
    for (i = n = 0; i < ENEMY_SLOTS && n < 3; i++)
        if (enemies[i].state != 0) {
            n++;
            host_log("online test:   enemy %d type %d state %d action %d health %.0f at %.1f %.1f %.1f\n", i, (int)enemies[i].type,
                     (int)enemies[i].state, (int)enemies[i].action, enemies[i].health, enemies[i].objgrp.worldmat[3][0],
                     enemies[i].objgrp.worldmat[3][1], enemies[i].objgrp.worldmat[3][2]);
        }
    for (i = 0; i < CRITTERS; i++) {
        const Critter* c = &CritterInsts[i];
        if (critter_counts(c))
            host_log("online test:   critter %d kind %d state %d move %d health %.0f at %.1f %.1f %.1f\n", i, (int)c->hdr->desc->etype,
                     (int)c->state, (int)c->move, c->health, c->worldpos[0], c->worldpos[1], c->worldpos[2]);
    }
}

/* headless test, -coop "TestTour=1": each hero calls at every other item of the level, hitting all the time, for a minute
 * or two; then both PCs write down what became of each item, to be compared */
static int toured(int i, int me) {
    int t = Items[i].info != NULL ? Items[i].info->type : 0;
    return i % 2 == me && Items[i].active != -1 && (t == 1 || t == 2 || t == 4 || t == 5 || t == 7 || t == 10);
}

/* headless test, -coop "TestExit=300": that many frames into each level the hero stands in an exit (from the tower the one
 * to TestWave) until the level is over */
static void test_exit(void) {
    static int frames, level;
    int i, me = net_first_slot();
    Player* p = &players[me];
    if (!g_coop_test_exit || !in_level()) return;
    if (level != s_loaded) {
        level = s_loaded;
        frames = 0;
    }
    if (++frames < g_coop_test_exit || p->state != 1) return;
    for (i = 0; i < NumItems; i++)
        if (Items[i].info != NULL && Items[i].active != -1 && Items[i].info->type == 9 && Items[i].info->info.subtype != 0x32 &&
            (game_wave != TowerWave || Items[i].data.exit.wave == g_coop_test_wave))
            break;
    if (i == NumItems) {
        if (frames % 100 == 0) host_log("online test: no exit here\n");
        return;
    }
    if (frames % 100 == 0 || frames == g_coop_test_exit) {
        f32 pos[3];
        memcpy(pos, Items[i].objgrp.worldmat[3], 12);
        host_log("online test: hero %d to the exit at %.1f %.1f %.1f (state %d)\n", me + 1, pos[0], pos[1], pos[2], (int)p->state);
        place(p, pos, PI);
    }
}

/* headless test, -coop "TestBoss=100": see coop.h */
static void test_boss(void) {
    static int frames, level;
    static double said;
    int me = net_first_slot(), i;
    Player* p = &players[me];
    Critter* c = boss();
    char line[400];
    int n;
    if (g_coop_test_weak && in_level() && game_wave == TowerWave)
        p->save.stuff[p->character].legend_items |= 1 << (g_coop_test_wave >> 8 & 15);
    if (!g_coop_test_boss || BossType < 0 || !in_level()) return;
    if (level != s_loaded) {
        level = s_loaded;
        frames = 0;
        host_log("online test: boss level %03X, boss %d, weakener with hero %d\n", (int)game_wave, (int)BossType, s_quest + 1);
    }
    frames++;
    if (host_seconds() - said > 1.0) {
        said = host_seconds();
        n = snprintf(line, sizeof line, "boss: active %d dying %d dead %d quest %d (hero %d) thrown %d wizard %d", (int)BossActive, (int)BossIsDying,
                     (int)BossIsDead, (int)QuestItemState, players[0].quest_state * 10 + players[1].quest_state, (int)NumSpewItems, (int)GoodWizard);
        if (c != NULL) n += snprintf(line + n, sizeof line - n, " freeze %d blind %d ball %.1f at %.1f %.1f %.1f yaw %.2f", c->freezetime, c->blindtime,
                                     c->maxfballtime, c->worldpos[0], c->worldpos[1], c->worldpos[2], c->curyaw);
        for (; c != NULL && n < (int)sizeof line - 60; c = c->child)
            n += snprintf(line + n, sizeof line - n, " | s%d m%d t%d g%d h%.0f f%.0f", (int)c->state, c->move, c->tgtpidx, c->grabpidx, c->health, c->atree.animinfo.frame);
        host_log("online test: %s\n", line);
    }
    c = boss();
    if (c == NULL || p->state != 1) return;
    if (frames == g_coop_test_boss && !BossActive) {
        f32 pos[3];
        for (i = 0; i < 3; i++) pos[i] = p->pos[i] + (i == 1 ? 0.0f : 0.5f * (c->worldpos[i] - p->pos[i]));
        place(p, pos, 0.0f);
    }
    if (frames == 120 && !net_guest() && !BossActive) {
        host_log("online test: the boss is woken\n");
        c->hdr->activedist = 0.0f;
        BossActivateTime = Time;
    }
    if (frames > g_coop_test_boss && frames % 15 == 0 && c->state == 3) {
        Critter* k = c;
        for (i = frames / 15 % (c->nkids + 1); i > 0 && k->child != NULL; i--) k = k->child;
        if (k->state < 2) k = c;
        k->hitnodeidx = k->hdr->ncolnodes > 0 && frames % 2 == 0 ? (s16)(frames / 60 % k->hdr->ncolnodes) : -1;
        i = CritterDamage(k, c->hdr->health * level_data->ene_health * 0.02f, me, 0, NULL, NULL, 0);
        k->hitnodeidx = -1;
        if (i > 0) host_log("online test: hero %d brought the boss or a part of it down\n", me + 1);
    }
}

/* headless test, -coop "TestSecret=600": that many frames into its first level the host takes the way to a secret level */
static void tour_items(void);
static void test_secret(void) {
    static int frames, level, was, sent;
    int i, me = net_first_slot();
    if (!g_coop_test_secret || !in_level()) return;
    if (level != s_loaded) {
        was = SECRET(s_target_wave) ? 1 : was == 1 ? 2 : 0;   /* 2: back again */
        level = s_loaded;
        frames = 0;
    }
    frames++;
    if (SECRET(game_wave) && frames == 1) MaxLevelCoins = 40;
    if (SECRET(game_wave) && frames % 30 == 0)
        host_log("online test: secret level %03X: coins %d %d of %d, time %.1f, classes %X\n", (int)game_wave, (int)players[0].got_count,
                 (int)players[1].got_count, (int)MaxLevelCoins, WaveTimer, (int)players[me].save.class_unlock);
    if ((was == 2 && frames == 30) || (was == 0 && frames == g_coop_test_secret - 1)) {
        host_log("online test: %s the secret level, hero at %.1f %.1f %.1f\n", was ? "after" : "before", players[me].pos[0], players[me].pos[1], players[me].pos[2]);
        tour_items();
    }
    if (net_guest() || sent || was || game_wave == TowerWave || frames != g_coop_test_secret) return;
    sent = 1;
    for (i = 0; i < NumItems; i++)
        if (Items[i].info != NULL && Items[i].active != -1 && Items[i].info->type == 9 && Items[i].info->info.subtype == 0x32) break;
    host_log("online test: %s\n", i < NumItems ? "into the secret exit" : "no secret exit here: gone as by one");
    if (i < NumItems) {
        Items[i].data.exit.onexit |= 1 << me;
    } else {
        skip_wave = 3;
        SaveStage(-1, me, players[me].pos, 0);
    }
}

static void test_tour(void) {
    static int at = -1, frames, sum_level;
    static double done, said;
    int me = net_first_slot(), i;
    Player* p = &players[me];
    if (!g_coop_test_tour || !s_ready || (s_loaded < 2 && g_coop_test_tour != 3) || game_mode != MG_PLAY || start_of_stage || end_of_stage || skip_wave != 0 || cam_wait) return;
    if (sum_level != s_loaded) {
        int n[14] = {0}, kinds[64] = {0};
        sum_level = s_loaded;
        for (i = 0; i < NumItems; i++)
            if (Items[i].info != NULL && Items[i].active != -1) {
                n[Items[i].info->type < 14 ? Items[i].info->type : 0]++;
                if (Items[i].info->type == 4 && (unsigned)Items[i].data.enemy.etype < 64) kinds[Items[i].data.enemy.etype]++;
            }
        host_log("online tour: powerups %d chests %d generators %d enemies %d (golems %d gargoyles %d generals %d) triggers %d doors %d obstacles %d\n",
                 n[1], n[2], n[3], n[4], kinds[0x1D], kinds[0x20], kinds[0x21], n[5], n[7], n[10]);
        at = -1;
        done = 0.0;
        frames = 0;
    }
    if (p->state == 4) p->state = 1;
    if (p->state != 1 || (!players[1 - me].state && g_coop_test_tour == 1)) return;   /* 2: without waiting for the other */
    if (done == 0.0 && g_coop_test_tour == 3) done = host_seconds();                /* 3: only write down */
    if (done == 0.0) {
        PLAYERCONTROL* c = &PlayerControl[me];
        if (frames == 0) {
            do at++;
            while (at < NumItems && !toured(at, me));
            if (at >= NumItems) {
                done = host_seconds();
                host_log("online tour: over at frame %d\n", host_frame_number());
                return;
            }
            p->keys = 9;
        }
        if (Items[at].active != -1) {
            f32 pos[3];
            f32 away = 3.0f - 0.4f * frames;
            memcpy(pos, Items[at].objgrp.worldmat[3], 12);
            pos[2] += away > 0.0f ? away : 0.0f;
            place(p, pos, PI);
        }
        if (frames % 10 < 5) c->levels |= 0x200;
        if (frames % 10 == 0) c->edges |= 0x200;
        frames = (frames + 1) % (Items[at].info->type == 2 || Items[at].info->type == 10 ? 18 : 10);
        return;
    }
    if (host_seconds() - done > 5.0 && host_seconds() - said > 10.0) {
        said = host_seconds();
        tour_items();
    }
}

static void tour_items(void) {
    char line[101];
    int i, n = 0;
    {
        for (i = 0; i < NumItems && i < s_first_made; i++) {
            const struct item* it = &Items[i];
            char k = '.';
            if (it->info != NULL && it->active != -1) {
                k = "?pcgetxdfhormn"[it->info->type < 14 ? it->info->type : 0];
                if (it->active & 1) k -= 32;
                if (it->info->type == 5 && it->data.trigger.target != NULL) k = (char)('0' + (it->data.trigger.target->triggerstate & 7));
            }
            line[n++] = k;
            if (n == 100 || i + 1 == NumItems || i + 1 == s_first_made) {
                line[n] = 0;
                host_log("online tour: items to %4d %s\n", i, line);
                n = 0;
            }
        }
    }
}

void net_quit_game(void) {
    int i;
    if (net_on()) save_heroes(1);
    s_members = 0;
    if (net_guest()) net_stop();
    for (i = 1; i < NET_PEERS && net_on(); i++)
        if (net_connected(i)) net_kick(i);
    online_end();
}

static const char* const s_places[14] = {"", "Castle", "Mountain", "Desert", "Forest", "Temple", "Underworld", "Town",
                                         "Battlefield", "Ice", "Dream", "Sky", "Secret", "Tower"};
int net_place(char* out, int size) {
    int w = game_wave >> 8;
    if (game_mode == MG_PLAYER_SELECT || (s_target == 0 && game_mode != 0x8009)) snprintf(out, size, "Choosing");
    else if (s_target == 0 || game_mode == 0x8009) snprintf(out, size, "Lobby");
    else snprintf(out, size, "%s", w > 0 && w < 14 ? s_places[w] : "Playing");
    return s_target != 0;
}

void net_draw_select(const int* xpos) {
    int i;
    if (!net_on()) return;
    for (i = 0; i < NPLAYERS; i++) {
        int x = -(xpos[i] + 64);
        if (!net_remote(i) && !(net_guest() && i != net_slot())) continue;
        if (!online_here(i)) continue;
        DrawGlowText(0.6f, x, 0x90, (char*)hero_name(i));
        DrawGlowText(0.45f, x, 0xA8, s_h[i].at > 0 && host_seconds() - s_h[i].at < HERO_LOST ? "is playing" : i == 0 ? "is the host" : "is choosing");
    }
}

void net_frame_end(void) {
    draw_notes();
    if (!net_on()) return;
    test_log();
    send_moves();
    if (!net_guest()) {
        if (s_ready) tell_fresh();
        send_enemies();
        send_critters();
        send_anims();
        send_boss();
    }
}
