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
#include "code/game/audio.h"
extern u16 AudioSFX(s32 idx, f32* pos, s32 svol, s32 pri);
#include "code/game/bosscam.h"
#include "code/game/boss.h"
#include "code/game/auxscreen.h"
#include "code/game/recorder.h"
#include "code/game/shop.h"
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
#include "lava.h"
#include "spectate.h"
#include "online.h"
#include "chat.h"
#include "host.h"
#include "code/game/btext.h"
#include <stdlib.h>
#include <stdarg.h>

void pc_scroll_draw(int playing, int covered);   /* message.c */
void TriggerCameraActivate(u8* wobj, f32* pos, f32* pyr, s32 delay, s32 wait, s32 hold);   /* bosscam.c */
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);

extern s32 pc_mouse_aimed[MAX_PLAYERS];      /* controls.c */
extern f32 pc_mouse_world_yaw[MAX_PLAYERS];
int controls_pad_hero(int pad);

#define NPLAYERS 8
#define PI 3.14159265f
#define FALLEN 0xB
#define DYING_HERO 8
#define WATCHING 0x20       /* MMove.state of a player who spectates; its seq is 0, no level, so that versions before beta7 see a hero who is not here */
#define HERO_LOST 1.5       /* seconds without a word about a hero: they leave the level here */
#define SNAP_DIST 12.0f     /* a hero or enemy this far from where it should be jumps there */
#define START_DIST 20.0f    /* as a level starts, the camera shows the others this close too */
#define FAR_DIST 50.0f      /* heroes of another PC this far away have enemies of their own */
#define SNAPSHOT_TIME 0.05  /* the host's enemies are sent this often */
#define KILL_TIME 1.5       /* a guest's kill the host does not know of after this long did not happen */
#define GONE_TIME 0.25      /* a guest's enemy that the host has no more waits this long for word of how it went */
#define GONE_NEAR 40.0f     /* without any, one this close to a hero here fell: the host only takes away what nobody is near */
/* a hero's fighting buttons; the item bar (sent as it looks, MMoveBar) and the menus stay with their owner */
#define ACTION_BITS 0x3FEFF

/* ---- messages ---- */
enum { Q_HERO = 1, Q_ENEMIES, Q_CRITTERS, Q_ANIMS, Q_BOSS, Q_PAGE };
enum {
    K_LEVEL = 1, K_HERO, K_STATS, K_HURT, K_HEAL, K_XP, K_COINS, K_LEFT,
    K_NAME = NET_K_NAME, K_LOBBY = NET_K_LOBBY, K_SAY = NET_K_SAY, K_READY = NET_K_READY, K_GAIN, K_SEAT, K_MOVIE, K_LOAD, K_SOUND,
    K_BOUND,   /* from here on they belong to the level they were sent in */
    K_HIT, K_CHIT, K_SHOT,
    K_LOGGED,  /* ... and from here on somebody who joins later needs them too */
    K_OPEN, K_DOOR, K_GOLD, K_GRAB, K_DAMAGE, K_TRIGGER, K_GONE, K_WAKE, K_NEW, K_BAG, K_THROWN,
    K_LAVA,    /* not kept for somebody who joins later: it lands before they are there. New kinds go last, the numbers stay */
    K_FELL     /* likewise; since beta7, an older version takes no notice */
};
#pragma pack(push, 1)
typedef NetHead Head;
/* from: the level this one is left from, when everybody goes there together (0: come at once); quit: 1 given up from the menu, 2 everybody fell */
typedef struct { Head h; u16 from; u8 quit; s8 quest; s32 wave; u32 seed; u8 party, revive, shared_loot, shared_xp, veteran, hero_collision, multiplayer; NetProgress progress;
    s32 back_wave; u8 back_hero; f32 back[3]; } MLevel;   /* a secret level: where it was entered from; and on the way back */
typedef struct {
    f32 health;
    s32 exp, gold, keys, potions, level, potion_type[9], npowerups;
    PlayerPowerup powerup[11];
    u8 powerup_state[11];        /* 2: switched on, so the others see and feel it */
} Stats;
typedef struct { Head h; Stats s; } MStats;
typedef struct { Head h; s16 character, class_id; u8 sumner; u16 shards, runes; Stats s; PlayerSave save; } MHero;
typedef struct { Head h; f32 amount; s32 sound, type; f32 dir[3]; u8 has_dir; } MHurt;
typedef struct { Head h; f32 amount; } MAmount;
typedef struct { Head h; s32 sound; u8 vol, pri; } MSound;
typedef struct { Head h; u8 gain; u16 index; } MGain;
typedef struct { Head h; f32 from[3], to[3], flight; } MLava;
/* a guest: how many slots it needs for friends beside it, and which it gives back (bits); the host: who has which slot */
typedef struct { Head h; u8 want, back, owner[8]; } MSeat;
/* a guest says what it shows (a: its heroes, b: those who want to skip; bits); the host how it goes (a of b want to skip) */
enum { MOVIE_SHOWN = 1, MOVIE_GOES, MOVIE_OVER };
typedef struct { Head h; u32 id; u8 what, a, b, done; } MMovie;
/* a guest: it loads level `target`, or has; the host: whose heroes (bits) are not there yet, or everybody is: go */
enum { LOAD_ON = 1, LOAD_DONE, LOAD_WAIT, LOAD_GO };
typedef struct { Head h; u16 target; u8 what, slots; } MLoad;
typedef struct { Head h; s16 enemy; u8 gen; f32 amount; s32 type; f32 dir[3]; u8 has_dir; } MHit;
typedef struct { Head h; s16 enemy; u8 gen, shot; f32 to[3], from[3]; } MShot;
typedef struct { Head h; s16 enemy; u8 gen, how, ai; s32 type; } MFell;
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
typedef struct { MMove m; u8 bar, combo; } MMoveBar;   /* combo: combo_word */
typedef struct { Head h; u32 clock; u8 used[16]; u8 n; } MEnemies;
typedef struct { u8 slot, gen, type, level, state, action, ai, alpha; u16 yaw, health; f32 pos[3]; } EnemyInfo;
typedef struct { Head h; u8 critter, part, gen, audio, has_dir; s16 hitnode; f32 amount; u32 type; f32 dir[3]; } MCHit;
typedef struct { Head h; u32 clock; u8 n; } MCritters;
typedef struct { u8 slot, gen, etype, state; s16 move, yaw; f32 health, pos[3]; } CritterInfo;
#define PARTS 8
#define NODES 16
typedef struct { u8 state; s8 target, grabs; s16 move; f32 health; u8 node[NODES]; } BossPart;   /* node: how broken, 255 all */
typedef struct { Head h; u32 clock; u8 active, dead, quest, nparts; s16 freeze, blind, yaw; f32 fireball, pos[3]; BossPart part[PARTS]; } MBoss;
/* a hero on the results screen, in the shop or on the hero screen; `before`: as the level began */
typedef struct {
    Head h;
    u8 place;
    s16 page, character, class_id;
    s32 level, exp, gold, keys, potions, gold_before;
    f32 health, shown[4];
    PlayerSaveAttributes atts, atts_before;
    PlayerCharStats stats, stats_before;
} MPage;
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
static int s_quit;               /* ... 1 given up from the host's menu, 2 everybody fell */
static double s_called_at;       /* ... since when */
static int s_resuming;           /* back in the level s_target after a menu screen: s_log is done again */
static int s_replaying;
static double s_ready_at;        /* this level began here; what happened before is made up for right after it */
static double s_safe_until;
static NetProgress s_progress;   /* what the party has reached, in the host's level */
static int s_members;            /* bits: this PC's heroes who have entered the match's game: from then on they get what it finds */
static double s_save_at;         /* they are written to their files then */
static int s_called_away;
static struct { s32 wave; int hero; f32 pos[3]; } s_back = {-1};   /* guest: MLevel's back */
static double s_joined_at;
static int s_together;           /* bits: the heroes who were in the last level here as it was left: they come along */
static u16 s_started;            /* the level everybody loaded together (net_all_loaded) */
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
    u8 bar;                      /* what stands in their item bar (player.c pc_item_bar); 0 from an older version */
    u8 combo;                    /* whom they take, or are taken by (combo_word) */
    double at;                   /* when m came, 0 never */
    MPage page;
    double page_at;              /* when page came, 0 never */
    f32 vel[3];
    u8 edges_seen;
    int edges_known;
    /* this PC's own hero */
    u8 nedges;
    u32 edges[EDGES];
    Stats sent;
    double stats_at;
    int stats_new;               /* what they carry came while they could not take it (at the exit, falling) */
    int greeted;                 /* the others were told that they are here */
    int hero_sent;               /* 0: the others need the whole hero again */
    u32 sent_progress;
    s32 sent_character, sent_class;
    double awaited;              /* they start the level with us: they stand here until then, though no word of them has come */
    s32 told_exp, told_character; /* the level Sumner knows of (tower.c), kept while they are away */
} Hero;
static Hero s_h[NPLAYERS];

typedef struct {
    u8 gen, level;               /* host: which enemy in this slot, counted up */
    u8 have, killed_gen;
    int mine;                    /* guest: the generation standing in the slot, -1 none of the host's */
    EnemyInfo i;
    double at, hit_at, killed_at, gone_at;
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

int pc_pad_port_used(int port);   /* pad.c: a device plays here */
static u8 s_seat[NPLAYERS];          /* the PC whose friend has this slot, 0 nobody's; the host says so */
static double s_seat_idle[NPLAYERS]; /* a guest: since when nobody plays in this seat of ours */
static double s_seat_asked;

int net_owner(int num) {
    if (num <= 0 || num >= NPLAYERS || !net_on()) return 0;
    if (s_seat[num] != 0) return net_guest() || net_connected(s_seat[num]) ? s_seat[num] : 0;
    return net_guest() || net_connected(num) ? num : 0;
}
int net_extra_seat(int num) { return num > 0 && num < NPLAYERS && net_on() && s_seat[num] != 0; }

int net_remote(int num) {
    if (num < 0 || num >= NPLAYERS || !net_on()) return 0;
    return net_guest() ? net_owner(num) != net_slot() : net_owner(num) != 0 || s_h[num].puppet;
}
/* host: another PC takes part with this hero */
static int others(int num) { return net_guest() ? net_connected(num) : net_owner(num) != 0; }

int net_seat(int friend_number) {
    int i, n = 0;
    MSeat m;
    if (!net_guest()) return -1;
    for (i = 1; i < NPLAYERS; i++)
        if (s_seat[i] == net_slot() && ++n == friend_number) return i;
    if (host_seconds() - s_seat_asked > 0.5) {
        s_seat_asked = host_seconds();
        memset(&m, 0, sizeof m);
        m.h.kind = K_SEAT;
        m.h.slot = (u8)net_slot();
        m.want = (u8)friend_number;
        net_send(0, &m, sizeof m);
    }
    return -1;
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
static void tell_owner(int num, const void* data, int size) { net_send(net_owner(num), data, size); }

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

/* another PC's hero may step in: while a level is played, and as it starts, so that everybody appears at once */
static int may_appear(void) {
    return s_ready && game_mode == MG_PLAY && end_of_stage == 0 && (start_of_stage != 0 || cam_wait == 0);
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
    else if (online_name(num)[0] && _stricmp(online_name(num), "Player")) snprintf(name[num], sizeof name[num], "%s", online_name(num));
    else snprintf(name[num], sizeof name[num], "Player %d", num + 1);
    return name[num];
}

int net_hero_colour(int num) { return num >= 0 && num < NPLAYERS && s_h[num].known ? s_h[num].hero.class_id & 7 : -1; }

static int draw_line(int row, const char* text) {   /* returns the rows it takes: a long one breaks in two in a 4:3 picture */
    return pc_draw_prompt(0.55f, (start_of_stage != 0 && game_mode == MG_PLAY ? 84 : 16) + 22 * row, 20, 1, text);   /* clear of the level's name */
}

static const char* load_text(void);
static void draw_notes(void) {
    static double alone_since, before;
    double now = host_seconds(), gone = now - before;
    int i, row = 0, seen = 0;
    before = now;
    if (pc_cutscene()) {   /* they wait, and keep the time they have left */
        for (i = 0; i < NOTES; i++)
            if (now - gone < s_note[i].until) s_note[i].until += gone;
        alone_since = now;
        return;
    }
    if (on_pages()) return;
    if (net_state() == NET_JOINING) row += draw_line(row, "Connecting to the host");
    for (i = 0; i < NPLAYERS; i++) seen |= s_h[i].puppet;
    if (!net_guest() || !in_level() || seen) alone_since = now;
    if (now - alone_since > 3.0) row += draw_line(row, "Waiting for the host");
    if (load_text() != NULL) row += draw_line(row, load_text());
    for (i = NOTES - 1; i >= 0; i--)
        if (now < s_note[i].until) row += draw_line(row, s_note[i].text);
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
    memcpy(s->powerup_state, p->powerup_state, sizeof s->powerup_state);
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
    memcpy(p->powerup_state, s->powerup_state, sizeof s->powerup_state);
    for (i = 0; i < 11; i++)   /* the hourglass at the edge of the screen runs from here */
        if ((p->powerup[i].specialflags & 8) && p->powerup_state[i] == 2 && p->powerup[i].timeleft > MaxStopTime) MaxStopTime = p->powerup[i].timeleft;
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
        } else if (!net_local(i) && others(i) && s_h[i].known) {
            const MHero* h = &s_h[i].hero;
            const PlayerCharSave* c = &h->save.stuff[h->character];
            add_progress(&n, &h->save, h->character, h->sumner, h->shards, h->runes);
            n.shards_seen |= h->sumner ? 0x7FE : c->shards;
            n.runes_seen |= h->sumner ? 0x1FFF : c->runes;
        }
    }
    s_progress = n;
}

static void add_party(NetProgress* to, const NetProgress* n) {
    int i;
    for (i = 0; i < 14; i++) to->waves[i] |= n->waves[i];
    for (i = 0; i < 9; i++) to->crystals[i] = more(to->crystals[i], n->crystals[i]);
    for (i = 0; i < 3; i++) to->garg_items[i] = more(to->garg_items[i], n->garg_items[i]);
    to->shards |= n->shards;
    to->shards_seen |= n->shards_seen;
    to->runes |= n->runes;
    to->runes_seen |= n->runes_seen;
    to->legend_items |= n->legend_items;
    to->veterans |= n->veterans;
}

/* a guest who came into the tower before the host stands in it alone. It is the same tower: once the host is in it too it
 * becomes the party's where it is, without loading it again. (Only a party with experience beside new heroes: theirs starts
 * with other things in it, and is loaded.) */
static u16 s_took;               /* the level it was done in */
static NetProgress s_took_own;   /* with what this PC's heroes had: the host may not have counted it yet */
void pc_tower_shows(const NetProgress* own);   /* tower.c */
static int take_tower(void) {
    int i;
    if (s_target_wave != TowerWave || game_wave != TowerWave || CurWorld != 13 || s_loaded != 0 || game_mode != MG_PLAY || end_of_stage != 0 ||
        skip_wave != 0 || quit_level != 0 || (TowerNewPlayer != 0 && s_progress.veterans)) return 0;
    memset(&s_took_own, 0, sizeof s_took_own);
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        const PlayerCharSave* c = &p->save_backup.stuff[p->character];
        if (!net_local(i) || !(active_players & (1 << i)) || p->state == 0) continue;
        add_progress(&s_took_own, &p->save, p->character, is_sumner(p), p->shards, p->runes);
        s_took_own.shards_seen |= is_sumner(p) ? 0x7FE : c->shards;
        s_took_own.runes_seen |= is_sumner(p) ? 0x1FFF : c->runes;
    }
    pc_tower_shows(&s_took_own);
    add_party(&s_progress, &s_took_own);
    if (s_progress.crystals[1] < 0 || s_progress.crystals[1] >= MAX_CRYSTALS[1])   /* the party has them: none lie about (items.c NewItem) */
        for (i = 0; i < NumItems; i++)
            if (Items[i].active != -1 && Items[i].info != NULL && Items[i].info->type == 1 && Items[i].info->info.subtype == 15) DeleteItem(&Items[i], 0);
    s_took = s_loaded = s_target;
    s_from = 0;
    s_called_at = 0.0;
    s_resuming = 0;
    s_ready = 1;
    s_ready_at = host_seconds();
    for (i = 0; i < NPLAYERS; i++) s_h[i].hero_sent = 0;
    host_log("online: the tower here is the host's now\n");
    return 1;
}

static void level_message(MLevel* m);
void pc_tower_follow(void);   /* tower.c */
/* host, twice a second in the tower: a hero who came in while everybody is here counts from now on, not from the next visit.
 * Only ever more: whoever leaves takes nothing away until the tower is entered again */
static void grow_progress(void) {
    static double next;
    NetProgress was = s_progress;
    MLevel m;
    int i;
    if (net_guest() || !s_ready || s_loaded != s_target || game_wave != TowerWave || s_target_wave != TowerWave || game_mode != MG_PLAY ||
        host_seconds() < next) return;
    next = host_seconds() + 0.5;
    for (i = 0; i < NPLAYERS; i++)
        if (net_local(i) && (active_players & (1 << i)) && players[i].state == 2) return;   /* still choosing a hero */
    collect_progress();
    for (i = 0; i < 14; i++) s_progress.waves[i] |= was.waves[i];
    for (i = 0; i < 9; i++) s_progress.crystals[i] = more(s_progress.crystals[i], was.crystals[i]);
    for (i = 0; i < 3; i++) s_progress.garg_items[i] = more(s_progress.garg_items[i], was.garg_items[i]);
    s_progress.shards |= was.shards;
    s_progress.shards_seen |= was.shards_seen;
    s_progress.runes |= was.runes;
    s_progress.runes_seen |= was.runes_seen;
    s_progress.legend_items |= was.legend_items;
    s_progress.veterans |= was.veterans;
    if (memcmp(&was, &s_progress, sizeof was) == 0) return;
    level_message(&m);   /* the level they are in already: only its progress is taken over */
    net_send(-1, &m, sizeof m);
    host_log("online: a hero brings progress: crystals %d %d %d %d garg %d shards %X runes %X\n", s_progress.crystals[1], s_progress.crystals[2],
             s_progress.crystals[3], s_progress.crystals[4], s_progress.garg_items[0], s_progress.shards, s_progress.runes);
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
s32 pc_in_level(void);
s32 pc_level_was_failed(void);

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
        if ((net_local(i) && (s_members & (1 << i)) && s_loaded != 0 && !pc_level_was_failed()) ||   /* whoever gave the level up gets nothing more of it */
             (s_h[i].puppet && !s_h[i].hero.sumner)) pc_hero_gains(i, kind, index);   /* the others' heroes for the pop-up; their own PC keeps the count */
    if (s_members && s_save_at == 0.0) s_save_at = host_seconds() + 2.0;
    test_own("after a find");
    host_log("online: found together: kind %d, %X%s\n", kind, index, s_members ? "" : " (not here yet: not ours)");
}

/* ---- a level that is not completed leaves the party what it had before it (player.c does this PC's own heroes) ---- */
static NetProgress s_began;
void net_level_began(void) { s_began = s_progress; }
static s16 less(s16 a, s16 b) { return a < 0 ? b : b < 0 ? a : a < b ? a : b; }
void net_level_failed(void) {
    int i, k;
    if (!net_on() || net_guest()) return;
    for (i = 0; i < NPLAYERS; i++) {   /* what is known here of the others, until they say it themselves in the tower */
        MHero* h = &s_h[i].hero;
        PlayerCharSave* c = &h->save.stuff[h->character];
        if (net_local(i) || !s_h[i].known) continue;
        for (k = 0; k < 14; k++) h->save.waves[h->character][k] &= s_began.waves[k];
        for (k = 0; k < 9; k++) c->crystals[k] = less(c->crystals[k], s_began.crystals[k]);
        for (k = 0; k < 3; k++) c->garg_items[k] = less(c->garg_items[k], s_began.garg_items[k]);
        c->shards &= s_began.shards;
        c->runes &= s_began.runes;
        c->legend_items &= s_began.legend_items;
        h->shards &= s_began.shards;
        h->runes &= s_began.runes;
    }
}
/* this PC's heroes all fell or were still on their way, and the others took the exit */
int net_level_won(void) {
    if (!net_guest()) return net_on() && s_announced && !s_quit;
    return s_loaded != 0 && s_target != s_loaded && s_from == s_loaded && !s_quit;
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

static void save_heroes(void) {
    int i;
    s_save_at = 0.0;
    if (game_mode == MG_PLAYER_SELECT || pc_in_level()) return;   /* a level is saved once it is completed */
    for (i = 0; i < NPLAYERS; i++) {
        Player* p = &players[i];
        if (!(s_members & (1 << i)) || !(active_players & (1 << i)) || p->state == 0 || p->state == 2 || p->state == 3 || is_sumner(p)) continue;
        if (p->state == FALLEN || p->state == DYING_HERO || p->health <= 0.0f) {
            continue;   /* what they keep is in their file already (pc_autosave_level) */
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

static int loads_too(int num);

/* ---- team combos ----
 * The hero who starts one is `p`, the one they take is p->grab_partner, with hud_flags 0x10 (carried) or 0x40 (thrown, or
 * ridden by a dwarf). Every PC plays it by itself: the starter's owner says in each move who is taken (combo_word), and the
 * others do the same with the heroes they show. What it hits counts on the PC of the hero who hits, as ever. The taken
 * hero's PC may have to refuse (they fall, are gone): then its word stays out, and the others let go after COMBO_WAIT. */
#define COMBO_HELD 0x50
#define COMBO_WAIT 1.0
#define COMBO_STARTS(action) ((action) == 88 || (action) == 89)
static u8 combo_word(const Player* p) {   /* 0; the partner's slot + 1; 0x80 and the starter's slot + 1 for the one who is taken */
    const Player* q = p->grab_partner;
    if (q == NULL) return 0;
    if (p->hud_flags & COMBO_HELD) return (u8)(0x80 | (q->index + 1));
    return q->hud_flags & COMBO_HELD ? (u8)(q->index + 1) : 0;
}

/* both go on by themselves; also when one of them is about to be taken out of the level: the other may hang on their hand */
void net_combo_break(int num) {
    Player* pair[2];
    int i, back;
    for (i = 0; i < NPLAYERS; i++)
        if (players[i].grab_pending == &players[num]) players[i].grab_pending = NULL;
    pair[0] = &players[num];
    pair[1] = pair[0]->grab_partner;
    pair[0]->grab_pending = NULL;
    if (pair[1] == NULL) return;
    i = pair[pair[0]->hud_flags & COMBO_HELD ? 1 : 0]->char_type;
    back = i != 0 && i != 4;   /* as pmotion.c lets go: a warrior's and a dwarf's partner has moved on since */
    for (i = 0; i < 2; i++) {
        Player* p = pair[i];
        if ((p->hud_flags & 0x20) && !(p->damagetype & 0x4000) && p->node != NULL) PlayerUnsetParent(p, back);
        p->hud_flags &= ~0xD0;
        p->grab_partner = NULL;
        p->grab_pending = NULL;
    }
    host_log("online: the team combo of heroes %d and %d is broken off\n", pair[0]->index + 1, pair[1]->index + 1);
}

static int can_be_taken(const Player* p, const Player* q) {
    if (q->state != 1 || q->node == NULL || q->grab_partner != NULL || (q->hud_flags & (COMBO_HELD | 0x20)) ||
        dist2(p->pos, q->pos) > SNAP_DIST * SNAP_DIST) return 0;
    if (net_remote(q->index)) return 1;   /* their own PC decides */
    return q->health > 0.0f && !(q->flags & 0x400) && q->floor_wobj != NULL && q->trans_count <= 0 && q->action < 0x6B &&
           !(q->action >= 0x54 && q->action < 0x5B);
}

/* pmotion.c, before a hero's combo goes on: another PC's hero takes whom their owner said */
void net_combo_partner(struct Player* p) {
    int num = p->index;
    if (!net_remote(num)) {   /* two who asked each other in the same moment: the first one's counts */
        const Player* q = p->grab_pending;
        if (q != NULL && (p->grab_partner != NULL || (p->hud_flags & COMBO_HELD) || q->grab_partner != NULL || (q->hud_flags & COMBO_HELD)))
            p->grab_pending = NULL;
        return;
    }
    p->grab_pending = NULL;
    if (s_h[num].puppet && COMBO_STARTS(p->action) && p->grab_node != NULL && p->grab_partner == NULL && !(p->hud_flags & (COMBO_HELD | 0x20))) {
        int k = s_h[num].combo;
        if (k == 0 || k > NPLAYERS || k == num + 1 || !can_be_taken(p, &players[k - 1])) return;
        p->grab_pending = &players[k - 1];
        p->powsub = 0.0f;   /* their power is told with their moves */
        host_log("online: hero %d starts a team combo with hero %d\n", num + 1, k);
    }
}

/* points a hero of this PC earns for their partner too: 1 when these went to the partner's own PC */
int net_combo_xp(int from, int num, int xp) {
    MAmount m;
    if (!net_on()) return 0;
    if (net_remote(from)) return 1;
    if (!net_remote(num)) return 0;
    head(&m.h, K_XP, num);
    m.amount = (f32)xp;
    if (xp > 0) tell_owner(num, &m, sizeof m);
    return 1;
}

static void combos_frame(void) {   /* a combo goes on only while the PCs of both heroes say so */
    static double agreed[NPLAYERS];
    double now = host_seconds();
    int i, k;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* q = players[i].grab_partner;
        if (q == NULL || !(q->hud_flags & COMBO_HELD) || (players[i].hud_flags & COMBO_HELD)) {
            agreed[i] = now;
            continue;
        }
        k = q->index;
        if ((!net_remote(i) || s_h[i].combo == k + 1) && (!net_remote(k) || s_h[k].combo == (0x80 | (i + 1)))) agreed[i] = now;
        else if (now - agreed[i] > COMBO_WAIT) net_combo_break(i);
    }
}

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
    net_combo_break(num);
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

static void puppet_add(int num, int with_us) {   /* with_us: at the start of the level, where the game puts them */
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
    p->save.atts[h->hero.character].exp = h->hero.s.exp;
    p->save_backup = p->save;
    if (h->told_character == h->hero.character + 1) p->save_backup.atts[h->hero.character].exp = h->told_exp;   /* a new level since: told once */
    p->hidden_code = NULL;
    p->character = h->hero.character;
    LoadPlyrData(num, p->character, 0);
    player_get_from_save(p, h->hero.character);
    p->class_id = h->hero.class_id & (NUM_COLORS - 1);
    put_stats(p, &h->hero.s);
    p->motion_state = 0;
    p->health = h->m.health > 1.0f ? h->m.health : 1.0f;
    h->puppet = 1;
    activate_player(num);
    if (game_mode != MG_PLAY) {   /* the level is being set up: gamemain.c loads its heroes the same way */
        load_player_geo(num);
        add_target(p->mat);
        p->prev_state = 0;
    }
    p->exit_dest = game_wave;
    put_stats(p, &h->hero.s);
    p->health = h->m.health > 1.0f ? h->m.health : 1.0f;
    if (with_us) {
        memset(&h->m, 0, sizeof h->m);
        h->bar = 0;
        h->m.state = 1;
        h->m.health = p->health;
        memcpy(h->m.pos, p->pos, 12);
        h->m.yaw = h->m.camyaw = p->move_yaw;
        memset(h->vel, 0, sizeof h->vel);
        h->at = 0.0;
        UpdatePlayerWorldMat(p, 1);
    } else {
        place(p, h->m.pos, h->m.yaw);
    }
    setup_player_display(num);
    h->edges_known = 0;
    host_log("online: hero %d (%d, level %d) joins the level here at %.1f %.1f %.1f\n", num + 1, (int)p->character, (int)p->level,
             p->pos[0], p->pos[1], p->pos[2]);
}

/* the level is set up, its first picture not drawn yet: whoever starts it together with this PC stands here from the first
 * moment, and so does whoever is in it already */
static void puppets_start(void) {
    double now = host_seconds();
    int i, along = s_started == s_loaded && !s_resuming && !s_came_back ? s_together : 0;
    s_together = 0;
    s_started = 0;
    if (!s_ready || start_of_stage == 0) return;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &s_h[i];
        if (!net_remote(i) || !online_here(i) || !h->known || h->puppet || players[i].state != 0) continue;
        if (h->at > 0 && now - h->at < HERO_LOST && h->m.h.seq == s_loaded) {
            if (h->m.state == 1 || h->m.state == 4) puppet_add(i, 0);
        } else if ((along >> i & 1) && loads_too(i)) {
            puppet_add(i, 1);
            h->awaited = now + 6.0;
        }
    }
}

static void puppets_frame(void) {
    double now = host_seconds();
    int i;
    combos_frame();
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &s_h[i];
        Player* p = &players[i];
        int fresh = net_remote(i) && h->at > 0 && now - h->at < HERO_LOST && h->m.h.seq == s_loaded;
        if (h->awaited != 0.0) {
            if (h->puppet && !fresh && net_remote(i) && online_here(i) && now < h->awaited) continue;
            h->awaited = 0.0;
        }
        if (h->puppet && !fresh && !end_of_stage) {
            puppet_remove(i, !net_on() || (!net_guest() && !net_owner(i)) ? "gone" : "not here");
            continue;
        }
        if (!fresh || !may_appear()) continue;
        if ((!h->puppet || p->state == FALLEN) && h->known && (h->m.state == 1 || h->m.state == 4) &&
            MBBackgroundLoading() == 0) {
            puppet_add(i, 0);
        } else if (h->puppet && h->m.state == DYING_HERO && (p->state == 1 || p->state == 4)) {
            net_combo_break(i);
            p->state = DYING_HERO;
            p->just_killed = 4;
            p->health = 0.0f;
        } else if (h->puppet && h->m.state == FALLEN && (p->state == 1 || p->state == 4)) {
            net_combo_break(i);
            p->health = 0.0f;
            kill_player(i);
        } else if (h->puppet && p->state == 1) {
            p->health = h->m.health;
            p->power_target = h->m.power;
            if (p->node != NULL && (p->node->flags & 2) && p->prev_state == 1) {
                host_log("online: hero %d was hidden here\n", i + 1);
                p->prev_state = 0;   /* do_players shows them */
            }
        }
        if (start_of_stage != 0 && h->puppet && p->state == 1 && dist2(p->pos, h->m.pos) > 0.01f)
            place(p, h->m.pos, h->m.yaw);   /* nobody walks yet: where their own PC has put them */
        if (h->puppet && h->stats_new && (p->state == 1 || p->state == 4)) {
            put_stats(p, &h->hero.s);
            h->stats_new = 0;
        }
        if (h->puppet && p->state == 1) {
            h->told_character = p->character + 1;
            h->told_exp = p->save_backup.atts[p->character].exp;
        }
    }
}

int pc_item_bar(int num);   /* player.c */
/* this PC's heroes, every frame */
static void send_moves(void) {
    double now = host_seconds();
    int i, k;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &s_h[i];
        Player* p = &players[i];
        PLAYERCONTROL* c = &PlayerControl[i];
        MMove m;
        MMoveBar mb;
        Stats s;
        const f32* cam;
        u32 e;
        if (!net_local(i) || !(active_players & (1 << i)) || p->state == 0 || p->state == 2 || p->state == 3) continue;
        if (!s_ready || game_mode != MG_PLAY || start_of_stage == 1) continue;   /* 1: not even here is the hero seen yet */
        if (pc_spectating(i)) {
            static double said[NPLAYERS];
            h->hero_sent = 0;   /* the whole hero again when they are back */
            if (now - said[i] < 0.2) continue;
            said[i] = now;
            memset(&mb, 0, sizeof mb);
            head(&mb.m.h, Q_HERO, i);
            mb.m.h.seq = 0;
            mb.m.clock = (u32)(now * 1000.0);
            mb.m.state = WATCHING;
            mb.m.health = p->health;
            net_send_quick(net_guest() ? 0 : -1, &mb, sizeof mb);
            continue;
        }
        if (!h->hero_sent || h->sent_character != p->character || h->sent_class != p->class_id) send_hero(i);
        get_stats(p, &s);
        if (now - h->stats_at > 0.5) {   /* at once when it changed, and again every 3 s: one that was missed puts itself right */
            f32 health = h->sent.health;
            if (h->sent_progress != progress_sum(p)) send_hero(i);
            h->sent.health = s.health;   /* the moves carry it */
            if (memcmp(&h->sent, &s, sizeof s) || now - h->stats_at > 3.0) {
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
        mb.m = m;
        mb.bar = (u8)pc_item_bar(i);
        mb.combo = combo_word(p);
        net_send_quick(net_guest() ? 0 : -1, &mb, sizeof mb);
    }
}

/* another PC's player watched a moment ago: their hero is still in the match, and goes along to the next level */
static int watches(int num, double within) {
    return net_remote(num) && s_h[num].at > 0 && s_h[num].m.state == WATCHING && host_seconds() - s_h[num].at < within;
}
int net_watchers(void) {
    int i;
    if (!net_on()) return 0;
    for (i = 0; i < NPLAYERS; i++)
        if (watches(i, HERO_LOST)) return 1;
    return 0;
}

int net_item_bar(int num) { return net_remote(num) && s_h[num].puppet ? s_h[num].bar : 0; }

static void got_move(const MMove* m, int bar, int combo) {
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
    h->bar = (u8)bar;
    h->combo = (u8)combo;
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

/* ---- sounds ----
 * Steps, blows and shots come with a hero's movements, which are done here as well. A cry, a meal or a pickup is known to the
 * hero's own PC only, which tells the others. */
float net_listen_distance(const float* pos) {
    f32 best = 1e12f, d;
    int i, any = 0;
    if (!net_on()) return DistanceToClosestPlayer((f32*)pos);
    for (i = 0; i < NPLAYERS; i++) {
        if (!net_local(i) || players[i].state != 1) continue;
        d = dist2(players[i].pos, pos);
        if (d < best) best = d;
        any = 1;
    }
    if (!any) best = dist2(Cam[0].attn, pos);   /* they fell: what the camera looks at */
    return sqrtf(best);
}

void net_hero_sound(int num, int sound, int vol, int pri) {
    MSound m;
    if (!net_on() || !net_local(num) || sound < 0 || !s_ready || !in_level()) return;
    memset(&m, 0, sizeof m);
    head(&m.h, K_SOUND, num);
    m.sound = sound;
    m.vol = (u8)vol;
    m.pri = (u8)pri;
    tell(&m, sizeof m);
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
    if (players[num].hud_flags & COMBO_HELD) return 0;   /* taken in a team combo: at once, before their own PC has heard of it */
    if (BossType >= 0 && players[num].quest_state >= 2) return 0;   /* the boss weakener is used here too */
    *next = h->m.action;
    return *next != now;
}

void net_puppet_grabs(struct Player* p) {
    if (net_remote(p->index)) p->speech_req = NULL;
}

/* ---- levels ---- */
#define SECRET(wave) ((wave) >> 8 == 12)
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
    m->hero_collision = (u8)g_coop.hero_collision;
    m->multiplayer = (u8)g_coop.multiplayer;
    m->back_wave = -1;
    if (recorded_wave >= 0 && (SECRET(s_target_wave) || (s_goes_on && recorded_wave == s_target_wave))) {
        m->back_wave = recorded_wave;
        m->back_hero = (u8)secret_leader[0];
        memcpy(m->back, pc_stage_pos(), 12);
    }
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
    if (s_ready)
        for (s_together = i = 0; i < NPLAYERS; i++)   /* (the host may have gone ahead, some seconds ago) */
            if (s_h[i].at > 0 && (s_h[i].m.h.seq == s_loaded || watches(i, 12.0)) && s_h[i].at > s_h[i].page_at && host_seconds() - s_h[i].at < 12.0) s_together |= 1 << i;
    s_ready = 0;
    for (i = 0; i < NPLAYERS; i++) puppet_remove(i, "level over");
}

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
                : others(i) && s_h[i].known ? h->save.stuff[h->character].legend_items : 0;
        if (has & (1 << (wave >> 8 & 15))) s_quest = i;
    }
    for (i = 0; i < NPLAYERS; i++)
        s_party_size += others(i) || (net_local(i) && (active_players & (1 << i)));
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

/* ---- loading: everybody who comes along to a level starts it together. A PC shows the loading picture until the host
 * knows that all have loaded; whoever is slow, silent or gone holds nobody up for ever, and comes in later ---- */
#define LOAD_SILENT 15.0     /* seconds the host waits for a PC that has not said a word about the level */
#define LOAD_SLOW 60.0       /* ... and for one that is still loading; counted from when the host has loaded it */
static struct { u16 target; int began, done, gone; double at, sent, said; u8 slots; } s_load;
static struct { u16 target; u8 along, done; } s_loads[NET_PEERS];   /* host: the other PCs */

static void send_load(int peer, int what, u16 target, int slots) {
    MLoad m;
    head(&m.h, K_LOAD, net_guest() ? net_slot() : 0);
    m.target = target;
    m.what = (u8)what;
    m.slots = (u8)slots;
    net_send(peer, &m, sizeof m);
}
/* host, as a level is left: the PCs whose heroes are in it come along */
static void load_expect(void) {
    int p, i;
    for (p = 1; p < NET_PEERS; p++) {
        s_loads[p].along = 0;
        for (i = 1; i < NPLAYERS && net_connected(p); i++)
            if (net_owner(i) == p && s_h[i].at > 0 && host_seconds() - s_h[i].at < HERO_LOST && (s_h[i].m.h.seq == s_loaded || watches(i, HERO_LOST))) s_loads[p].along = 1;
    }
}
static void got_load(int peer, const MLoad* m) {
    if (net_guest()) {
        if (m->target != s_target) return;
        if (m->what == LOAD_GO) s_load.gone = m->target;
        s_load.slots = m->slots;
        return;
    }
    if (peer <= 0 || peer >= NET_PEERS || (m->what != LOAD_ON && m->what != LOAD_DONE)) return;
    s_loads[peer].target = m->target;
    s_loads[peer].done = m->what == LOAD_DONE;
    if (m->what == LOAD_DONE && m->target == s_target && (s_load.gone == s_target || (!s_announced && s_loaded == s_target)))
        send_load(peer, LOAD_GO, m->target, 0);   /* the others are in it already */
}

int net_all_loaded(int done) {
    static int slow;
    double now = host_seconds();
    int i, p, slots = 0;
    slow = done ? slow + 1 : 0;   /* headless test */
    if (slow <= g_coop_test_slow) done = 0;
    if (!net_on() || s_target == 0 || game_wave != s_target_wave || (!net_guest() && !s_announced)) {
        s_load.began = 0;
        return done;
    }
    if (!s_load.began || s_load.target != s_target) {
        int gone = s_load.gone;
        memset(&s_load, 0, sizeof s_load);
        s_load.gone = gone;
        s_load.began = 1;
        s_load.target = s_target;
        if (net_guest()) send_load(0, LOAD_ON, s_target, 0);
    }
    if (done && !s_load.done) {
        s_load.done = 1;
        s_load.at = now;
        host_log("online: level %03X is loaded here\n", (int)game_wave);
        if (net_guest()) send_load(0, LOAD_DONE, s_target, 0);
    }
    if (net_guest()) {
        if (!done) return 0;
        if (s_load.gone != s_target && !(s_h[0].at > 0 && s_h[0].m.h.seq == s_target) && now - s_load.at < LOAD_SLOW + 5.0) return 0;
    } else {
        for (p = 1; p < NET_PEERS; p++) {
            int said = s_loads[p].target == s_target;
            if (!net_connected(p) || (said ? s_loads[p].done : !s_loads[p].along)) continue;
            if (done && now - s_load.at > (said ? LOAD_SLOW : LOAD_SILENT)) continue;
            for (i = 1; i < NPLAYERS; i++)
                if (net_owner(i) == p) slots |= 1 << i;
        }
        s_load.slots = (u8)(slots | (done ? 0 : 1));
        if (!done || slots) {
            if (now - s_load.sent > 0.5) {
                s_load.sent = now;
                send_load(-1, LOAD_WAIT, s_target, s_load.slots);
            }
            return 0;
        }
        s_load.gone = s_target;
        send_load(-1, LOAD_GO, s_target, 0);
    }
    host_log("online: level %03X starts for everybody, %.1f s after it was loaded here\n", (int)game_wave, now - s_load.at);
    s_load.began = 0;
    s_started = s_target;
    return 1;
}
/* host: this hero's PC has loaded the level too; a guest only knows that the host waited */
static int loads_too(int num) {
    int p = net_owner(num);
    return net_guest() || (p > 0 && s_loads[p].done && s_loads[p].target == s_loaded);
}

static const char* load_text(void) {
    static char text[80];
    int i, n = 0, len;
    if (!s_load.began || !s_load.done || !net_on() || host_seconds() - s_load.at < 0.7) return NULL;
    len = snprintf(text, sizeof text, "Waiting for ");
    for (i = 0; i < NPLAYERS; i++)
        if ((s_load.slots & (1 << i)) && net_remote(i)) {
            if (n++ == 3) {
                snprintf(text + len, sizeof text - len, " and others");
                break;
            }
            len += snprintf(text + len, sizeof text - len, "%s%s", n > 1 ? ", " : "", hero_name(i));
        }
    if (n == 0) snprintf(text + len, sizeof text - len, "the others");
    return text;
}

/* host: the level is over, the others end it too and come along to `wave` */
static void announce(s32 wave, int quit) {
    MLevel m;
    if (!net_on() || net_guest() || s_loaded == 0 || s_announced) return;
    load_expect();
    new_target(wave);
    s_announced = 1;
    s_quit = quit;
    collect_progress();
    if (quit && game_wave != TowerWave) s_progress = s_began;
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
void net_level_ends(void) { announce(TowerWave, game_wave != TowerWave ? 2 : 0); }   /* nobody is left standing: no exit was taken */

int net_guest_wave(int wave) {   /* gamemain.c next_world: a guest goes where the host is by now */
    return net_guest() && s_target != 0 ? s_target_wave : wave;
}

/* a screen of its own (hero select, the shop) opens from the tower's menu: the level stays the same for the others */
void net_menu_screen(void) {
    if (!s_was_on) return;
    host_log("online: this PC leaves the tower for a menu\n");
    net_level_over();
}

/* ---- between the levels: every PC has its own results screen and shop. The heroes who were in the level with this PC's
 * have a column there too, which follows what their owner's shows ---- */
#define PAGE_TIME 0.25
#define PAGE_LOST 3.0        /* seconds without a word: they are past it */
enum { PLACE_SHOP = 1, PLACE_SELECT };

const char* net_hero_name(int num) { return hero_name(num); }

static void send_pages(void) {
    static double next;
    double now = host_seconds();
    int i;
    if ((game_mode != MG_SHOP && game_mode != MG_PLAYER_SELECT) || now < next) return;
    next = now + PAGE_TIME;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        MPage m;
        if (!net_local(i) || !(active_players & (1 << i))) continue;
        memset(&m, 0, sizeof m);
        head(&m.h, Q_PAGE, i);
        m.place = game_mode == MG_SHOP ? PLACE_SHOP : PLACE_SELECT;
        if (game_mode == MG_SHOP) {
            const PlayerSave *s = &p->save, *b = &p->save_backup;
            int c = p->character;
            if (p->state != 1 && p->state != 5) continue;
            m.page = shop_did_setup ? (s16)p->shop_x : 0;
            m.character = (s16)c;
            m.class_id = (s16)p->class_id;
            m.level = p->level;
            m.exp = p->exp;
            m.gold = p->gold;
            m.keys = p->keys;
            m.potions = p->numpotions;
            m.health = p->health;
            m.gold_before = b->stuff[c].gold;
            m.atts = s->atts[c];
            m.atts_before = b->atts[c];
            m.stats = s->stats[c];
            m.stats_before = b->stats[c];
            m.shown[0] = p->shop_dfight;
            m.shown[1] = p->shop_darmor;
            m.shown[2] = p->shop_dmagic;
            m.shown[3] = p->shop_dspeed;
        }
        net_send_quick(net_guest() ? 0 : -1, &m, sizeof m);
    }
}

static void got_page(const MPage* m) {
    Hero* h = &s_h[m->h.slot];
    if (!net_remote(m->h.slot)) return;
    h->page = *m;
    h->page_at = host_seconds();
}

void net_shop_open(void) {
    int i;
    if (!net_on() || s_loaded == 0) return;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &s_h[i];
        Player* p = &players[i];
        h->page_at = 0.0;
        if (!net_remote(i) || !online_here(i) || !h->known || h->puppet || h->at <= 0 || h->m.h.seq != s_loaded) continue;
        clear_player(i, 1);
        controls_net_slot(i, 1);
        p->index = i;
        p->save = h->hero.save;
        p->hidden_code = NULL;
        p->character = h->hero.character;
        LoadPlyrData(i, p->character, 0);
        player_get_from_save(p, h->hero.character);
        p->class_id = h->hero.class_id;
        h->puppet = 1;
        activate_player(i);
        put_stats(p, &h->hero.s);
        p->health = h->m.health > 1.0f ? h->m.health : 1.0f;
        p->save_backup = p->save;
        h->edges_known = 0;
        host_log("online: hero %d is on the results screen here\n", i + 1);
    }
}

int net_shop_page(int num) {
    Hero* h = &s_h[num];
    const MPage* m = &h->page;
    Player* p = &players[num];
    int c = p->character;
    if (h->page_at <= 0.0) return 0;
    if (m->place != PLACE_SHOP || host_seconds() - h->page_at > PAGE_LOST) return 0x64;
    if (m->character != c) return p->shop_x;
    p->level = m->level;
    p->exp = m->exp;
    p->gold = m->gold;
    p->keys = m->keys;
    p->numpotions = m->potions;
    p->health = m->health;
    p->save.atts[c] = m->atts;
    p->save.stats[c] = m->stats;
    p->save_backup.atts[c] = m->atts_before;
    p->save_backup.stats[c] = m->stats_before;
    p->save_backup.stuff[c].gold = m->gold_before;
    p->shop_dfight = m->shown[0];
    p->shop_darmor = m->shown[1];
    p->shop_dmagic = m->shown[2];
    p->shop_dspeed = m->shown[3];
    return m->page;
}

static const char* whereabouts(int num) {
    const Hero* h = &s_h[num];
    double now = host_seconds();
    if (watches(num, HERO_LOST)) return "is watching";
    if (h->at > 0 && now - h->at < HERO_LOST) return "is playing";
    if (h->page_at > 0 && now - h->page_at < PAGE_LOST && h->page.place == PLACE_SHOP)
        return h->page.page >= 5 && h->page.page < 9 ? "is shopping" : "is at the results";
    return num == 0 ? "is the host" : "is choosing";
}

/* ---- movies: everybody who was in the level sees them together. The host starts them, counts the heroes who want to skip
 * and ends them for all; whoever is late, silent or gone holds nobody up ---- */
#define MOVIE_WAIT 10.0        /* the host starts without whoever has not come by then */
#define MOVIE_WAIT_HOST 15.0   /* a guest who hears nothing from the host by then goes on alone */
#define MOVIE_LAST 2.0         /* after the last picture: for the others to get there too */
#define MOVIE_ANY 0xFFFF       /* over: whichever movie leads to this level */
static struct {
    u32 id;                    /* the one shown here: the level it leads to and its name; 0 none, or not shared */
    int started, alone;        /* alone: a guest without the host */
    u8 heroes, votes;          /* this PC's */
    int sent_heroes, sent_votes, sent_done;
    int total, wishes;         /* everybody's */
    double since, done;
} s_movie;
static struct { u32 id; u8 heroes, votes, done; } s_watch[NET_PEERS];   /* host: what the other PCs show */
static u32 s_movie_over;       /* the last movie that is over for everybody */

static int bits(int m) {
    int n = 0;
    for (; m != 0; m &= m - 1) n++;
    return n;
}
static int movie_was_over(u32 id) {
    return s_movie_over == id || s_movie_over == (id | MOVIE_ANY);
}
static void send_movie(int peer, u32 id, int what, int a, int b, int done) {
    MMovie m;
    head(&m.h, K_MOVIE, net_guest() ? net_slot() : 0);
    m.id = id;
    m.what = (u8)what;
    m.a = (u8)a;
    m.b = (u8)b;
    m.done = (u8)done;
    net_send(peer, &m, sizeof m);
}
static void movie_over(u32 id) {   /* host */
    s_movie_over = id;
    send_movie(-1, id, MOVIE_OVER, 0, 0, 0);
}

static void got_movie(int peer, const MMovie* m) {
    if (net_guest()) {
        if (m->what == MOVIE_OVER) s_movie_over = m->id;
        else if (m->id == s_movie.id && m->what == MOVIE_GOES) {
            if (!s_movie.started) host_log("online: the movie starts for everybody\n");
            s_movie.started = 1;
            s_movie.alone = 0;
            s_movie.wishes = m->a;
            s_movie.total = m->b;
        }
        return;
    }
    if (m->what != MOVIE_SHOWN || peer <= 0 || peer >= NET_PEERS) return;
    s_watch[peer].id = m->id;
    s_watch[peer].heroes = m->a;
    s_watch[peer].votes = m->b & m->a;
    s_watch[peer].done = m->done;
    if (m->id != 0 && movie_was_over(m->id)) send_movie(peer, m->id, MOVIE_OVER, 0, 0, 0);
    else if (m->id != 0 && m->id == s_movie.id && s_movie.started) send_movie(peer, m->id, MOVIE_GOES, s_movie.wishes, s_movie.total, 0);
}

/* auxscreen.c: a guest who was pulled along to the next level by the host sees the movie before it too, while it lasts */
int net_movie_called(void) {
    return net_guest() && s_called_away && s_target != 0 && game_wave == s_target_wave && !SECRET(game_wave) &&
           !movie_was_over((u32)s_target << 16 | MOVIE_ANY) && !(s_h[0].at > 0 && s_h[0].m.h.seq == s_target);
}

int net_movie_begin(const char* name) {
    u32 id = 0;
    int i;
    s_movie.id = 0;
    if (!net_on() || game_mode != MG_GAMEMOVIE || s_target == 0) return 1;
    while (*name) id = id * 31 + (u8)*name++;
    id = (u32)s_target << 16 | (id % 0xFFFE + 1);
    if (net_guest() && movie_was_over(id)) {
        host_log("online: movie %08X is over already\n", id);
        return 0;
    }
    memset(&s_movie, 0, sizeof s_movie);
    s_movie.id = id;
    s_movie.since = host_seconds();
    s_movie.sent_heroes = -1;
    for (i = 0; i < NPLAYERS; i++)
        if (net_local(i) && (active_players & (1 << i))) s_movie.heroes |= 1 << i;
    if (s_movie.heroes == 0) s_movie.heroes = (u8)(1 << net_first_slot());
    host_log("online: movie %08X, heroes %02X\n", id, s_movie.heroes);
    return 1;
}

/* host: a PC whose hero was in the level this one just left, and has not said anything about the movie yet */
static int movie_expected(int peer) {
    const Hero* h = &s_h[peer];
    return s_watch[peer].id != s_movie.id && h->known && h->at > 0 && (h->m.h.seq == s_loaded || watches(peer, 20.0)) && h->page_at < h->at &&
           host_seconds() - h->at < 20.0;
}

int net_movie_frame(void) {
    double now = host_seconds();
    int i, total, wishes;
    if (s_movie.id == 0) return NET_MOVIE_GOES;
    net_input();   /* the connection, and who comes and goes: the game's own loop stands still meanwhile */
    if (!net_on()) {
        s_movie.id = 0;
        return NET_MOVIE_GOES;
    }
    if (net_guest()) {
        int done = s_movie.done != 0.0;
        if (s_movie.sent_heroes != s_movie.heroes || s_movie.sent_votes != s_movie.votes || s_movie.sent_done != done) {
            s_movie.sent_heroes = s_movie.heroes;
            s_movie.sent_votes = s_movie.votes;
            s_movie.sent_done = done;
            send_movie(0, s_movie.id, MOVIE_SHOWN, s_movie.heroes, s_movie.votes, done);
        }
        if (movie_was_over(s_movie.id) || s_target != s_movie.id >> 16) return NET_MOVIE_OVER;
        if (!s_movie.started && now - s_movie.since > MOVIE_WAIT_HOST) {
            host_log("online: the movie goes on without the host\n");
            s_movie.started = s_movie.alone = 1;
        }
        if (s_movie.alone) {
            s_movie.wishes = bits(s_movie.votes);
            s_movie.total = bits(s_movie.heroes);
            if (s_movie.wishes * 2 > s_movie.total || done) return NET_MOVIE_OVER;
        }
        if (done && now - s_movie.done > MOVIE_LAST + 1.0) return NET_MOVIE_OVER;
        return s_movie.started ? NET_MOVIE_GOES : NET_MOVIE_WAITS;
    }
    if (movie_was_over(s_movie.id)) return NET_MOVIE_OVER;
    if (!s_movie.started) {
        int missing = 0;
        for (i = 1; i < NET_PEERS; i++) missing |= net_connected(i) && movie_expected(i);
        if (missing && now - s_movie.since < MOVIE_WAIT) return NET_MOVIE_WAITS;
        host_log("online: the movie starts for everybody%s, after %.1f s\n", missing ? " but one" : "", now - s_movie.since);
        s_movie.started = 1;
        s_movie.total = -1;
    }
    total = bits(s_movie.heroes);
    wishes = bits(s_movie.votes);
    for (i = 1; i < NET_PEERS; i++)
        if (net_connected(i) && s_watch[i].id == s_movie.id) {
            total += bits(s_watch[i].heroes);
            wishes += bits(s_watch[i].votes);
        }
    if (total != s_movie.total || wishes != s_movie.wishes) {
        s_movie.total = total;
        s_movie.wishes = wishes;
        host_log("online: movie: %d of %d want to skip\n", wishes, total);
        send_movie(-1, s_movie.id, MOVIE_GOES, wishes, total, 0);
    }
    if (wishes * 2 <= total) {
        int behind = 0;
        if (s_movie.done == 0.0) return NET_MOVIE_GOES;
        for (i = 1; i < NET_PEERS; i++) behind |= net_connected(i) && s_watch[i].id == s_movie.id && !s_watch[i].done;
        if (behind && now - s_movie.done < MOVIE_LAST) return NET_MOVIE_GOES;
    }
    host_log("online: the movie is over for everybody (%s)\n", wishes * 2 > total ? "skipped" : "seen");
    movie_over(s_movie.id);
    return NET_MOVIE_OVER;
}

int net_movie_press(int pad) {
    int num = controls_pad_hero(pad);
    if (s_movie.id == 0) return 0;
    if (num < 0 || !(s_movie.heroes & (1 << num))) return 1;
    if (!(s_movie.votes & (1 << num))) host_log("online: hero %d wants to skip the movie\n", num + 1);
    s_movie.votes |= 1 << num;
    return 1;
}

const char* net_movie_text(void) {
    static char text[60];
    if (s_movie.id == 0) return NULL;
    if (!s_movie.started) return host_seconds() - s_movie.since > 0.7 ? "Waiting for the others" : NULL;
    if (s_movie.wishes <= 0) return NULL;
    snprintf(text, sizeof text, s_movie.votes == s_movie.heroes ? "Skip %d/%d" : "Press a button to skip %d/%d", s_movie.wishes, s_movie.total / 2 + 1);
    return text;
}

int net_movie_seen(void) {   /* the last picture was shown; 1: it stays until net_movie_frame says it is over */
    if (s_movie.id == 0) return 0;
    if (s_movie.done == 0.0) s_movie.done = host_seconds();
    return 1;
}

void net_movie_end(void) {
    if (s_movie.id != 0 && net_guest()) send_movie(0, 0, MOVIE_SHOWN, 0, 0, 0);
    if (s_movie.id != 0) host_log("online: movie %08X ends here after %.1f s\n", s_movie.id, host_seconds() - s_movie.since);
    s_movie.id = 0;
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
        movie_over((u32)s_target << 16 | MOVIE_ANY);   /* the host is past it */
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
    puppets_start();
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
/* the camera is this PC's heroes'; only as a level starts, and until one of them walks, does it show whoever starts beside them */
int net_camera_skips(int num) {
    static double until;
    int i;
    if (!net_remote(num)) return 0;
    if (own_heroes() == 0) {
        i = pc_spectate_focus();
        return i >= 0 && i != num;
    }
    if (start_of_stage != 0) until = host_seconds() + 4.0;
    else if (until != 0.0)
        for (i = 0; i < NPLAYERS; i++)
            if (host_seconds() > until || (net_local(i) && players[i].state == 1 && PlayerControl[i].joymag > 0.1f)) until = 0.0;
    if (until != 0.0 && s_h[num].puppet)
        for (i = 0; i < NPLAYERS; i++)
            if (net_local(i) && players[i].state == 1 && dist2(players[i].pos, players[num].pos) < START_DIST * START_DIST) return 0;
    return 1;
}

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

/* a guest sees another PC's hero hit something: the hit counts elsewhere (the host shows it when it hears of it), but its
 * sparks are shown here too */
int net_shows_hit(int num) { return net_guest() && num >= 0 && net_remote(num); }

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

void net_enemy_fell(struct Enemy* e, int how, int damage_type) {
    MFell m;
    if (!net_on() || net_guest() || !s_ready) return;
    head(&m.h, K_FELL, 0);
    m.enemy = (s16)(e - enemies);
    m.gen = s_e[m.enemy].gen;
    m.how = (u8)how;
    m.ai = (u8)e->algorithm;
    m.type = damage_type;
    net_send(-1, &m, sizeof m);
}

/* a guest's enemy falls because the host's did */
static void falls(int slot, int how, int ai, int type) {
    if (g_host.headless) host_log("online test: enemy %d type %d falls, how %d ai %d damage %X\n", slot, (int)enemies[slot].type, how, ai, type);
    s_applying++;
    pc_enemy_falls(&enemies[slot], how, ai, type);
    s_applying--;
}

static void got_fell(const MFell* m) {
    Slot* s;
    Enemy* e;
    if (m->enemy < 0 || m->enemy >= ENEMY_SLOTS) return;
    s = &s_e[m->enemy];
    e = &enemies[m->enemy];
    if (s->mine == m->gen) {
        if (e->state == 1 || e->state == 7) falls(m->enemy, m->how, m->ai, m->type);   /* else it fell here before, by a hit of ours */
    } else if (s->mine < 0 && e->state == 0) {   /* it had no time to appear here */
        s->killed_gen = m->gen;
        s->killed_at = host_seconds();
    }
}

/* nobody said how this one went (a lost message, or a host before beta7): did it fall? */
static int fell_unseen(const Enemy* e) {
    int i;
    if (e->type == E_IT || e->algorithm == 11) return 0;   /* 11: it was part of what bred it */
    if (e->type == E_DEATH) return 1;
    for (i = 0; i < NPLAYERS; i++)
        if (net_local(i) && players[i].state == 1 && dist2(players[i].pos, e->objgrp.worldmat[3]) < GONE_NEAR * GONE_NEAR) return 1;
    return 0;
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
        s->gone_at = 0;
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
        if (!s->have && s->mine >= 0) {
            if (s->gone_at == 0) s->gone_at = now;
            if (now - s->gone_at < GONE_TIME) return 1;
        }
        s->gone_at = 0;
        if (s->mine >= 0 && fell_unseen(e)) {
            falls(slot, NET_FELL_SHOWN | NET_FELL_HEARD, e->algorithm, 0);
            return 0;
        }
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
        falls(slot, NET_FELL_SHOWN | NET_FELL_HEARD, e->algorithm, 0);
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
    if (e->type == E_DEATH) pc_death_drains(e, s->i.action == E_ATTACK);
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
void net_lava(const float* from, const float* to, float flight) {
    MLava m;
    if (!net_on() || net_guest() || !s_ready) return;
    head(&m.h, K_LAVA, 0);
    memcpy(m.from, from, 12);
    memcpy(m.to, to, 12);
    m.flight = flight;
    net_send(-1, &m, sizeof m);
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
    if (camera == 2 && item->data.trigger.camid >= 0) host_log("online: the camera shows what switch %d does\n", item->data.trigger.id);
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

/* what another PC's hero took, above that hero's panel; gold that is shared above everybody's who got a part */
static void show_find(int num, int kind, int value) {
    int i;
    for (i = 0; i < NPLAYERS; i++)
        if (s_h[i].puppet && players[i].state == 1 && (i == num || (kind == 1 && coop_shares_loot()))) add_got_it(i, kind, value);
}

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
                host_log("online: the camera shows what switch %d does\n", item->data.trigger.id);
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
        if (item->info->type != 2) break;
        if (!s_replaying) show_find(num, 1, item->data.powerup.value);
        expire(item, 8);
        break;
    case K_GRAB: {
        int kind = item->info->info.subtype;
        if (item->info->type != 1) break;
        if (!s_replaying && kind != 10 && kind != 13 && kind != 15 && kind != 16)   /* those came with K_GAIN */
            show_find(num, kind, item->data.powerup.value);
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
            pc_place_dropped(item);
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
        if (net_guest() || size < (int)sizeof *m || net_owner(num) != peer || m->enemy < 0 || m->enemy >= ENEMY_SLOTS) break;
        if (e->state == 0 || e->state == 8 || s_e[m->enemy].gen != m->gen) break;
        memcpy(dir, m->dir, 12);
        damage_enemy(e, m->amount, num, m->type, NULL, m->has_dir ? dir : NULL, 1);
        break;
    }
    case K_CHIT: {
        const MCHit* m = (const MCHit*)h;
        if (!net_guest() && size >= (int)sizeof *m && net_owner(num) == peer && (m->critter < CRITTERS || m->critter == BOSS)) hit_critter(m);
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
    case K_FELL:
        if (net_guest() && size >= (int)sizeof(MFell)) got_fell((const MFell*)h);
        break;
    case K_LAVA: {
        const MLava* m = (const MLava*)h;
        if (net_guest() && size >= (int)sizeof *m) {
            f32 from[3], to[3];
            memcpy(from, m->from, 12);
            memcpy(to, m->to, 12);
            lava_throw(from, to, m->flight);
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

/* ---- friends beside a guest ---- */
static void tell_seats(void) {
    MSeat m;
    int i;
    memset(&m, 0, sizeof m);
    m.h.kind = K_SEAT;
    for (i = 0; i < NPLAYERS; i++) m.owner[i] = s_seat[i];
    net_send(-1, &m, sizeof m);
}

/* host: whoever had this slot is gone from everybody's level */
static void hero_gone(int i) {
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

static void got_seats(int peer, const MSeat* m) {
    int i, n = 0;
    if (net_guest()) {
        for (i = 1; i < NPLAYERS; i++) {
            int owner = m->owner[i] < NPLAYERS ? m->owner[i] : 0;
            if (owner == s_seat[i]) continue;
            if (owner == net_slot()) {
                puppet_remove(i, "a friend here takes the place");
                memset(&s_h[i], 0, sizeof s_h[i]);
                s_seat_idle[i] = 0;
                host_log("online: player %d is a friend beside this one\n", i + 1);
            }
            s_seat[i] = (u8)owner;
        }
        return;
    }
    if (!net_connected(peer) || peer == 0) return;
    for (i = 1; i < NPLAYERS; i++) {
        if (s_seat[i] != peer) continue;
        if (m->back >> i & 1) {
            hero_gone(i);
            s_seat[i] = 0;
        } else n++;
    }
    for (i = 1; i < NPLAYERS && i < online_max() && n < m->want && online_open(); i++) {
        if (s_seat[i] != 0 || net_connected(i) || s_h[i].puppet || (active_players & (1 << i)) || pc_pad_port_used(i)) continue;
        net_reserve(i, 1);
        if (net_connected(i)) continue;   /* a PC came in this very moment */
        memset(&s_h[i], 0, sizeof s_h[i]);
        s_seat[i] = (u8)peer;
        online_friend(i, peer);
        n++;
        host_log("online: player %d is a friend beside player %d\n", i + 1, peer + 1);
    }
    tell_seats();
}


/* a guest: a seat nobody plays in goes back to the host */
static void seats_frame(void) {
    double now = host_seconds();
    int i;
    for (i = 1; i < NPLAYERS; i++) {
        if (s_seat[i] != net_slot()) continue;
        if ((active_players & (1 << i)) || pc_pad_port_used(i)) s_seat_idle[i] = 0;
        else if (s_seat_idle[i] == 0) s_seat_idle[i] = now;
        else if (now - s_seat_idle[i] > 5.0) {
            MSeat m;
            memset(&m, 0, sizeof m);
            m.h.kind = K_SEAT;
            m.h.slot = (u8)net_slot();
            m.back = (u8)(1 << i);
            net_send(0, &m, sizeof m);
            s_seat_idle[i] = now;
            s_members &= ~(1 << i);
            host_log("online: player %d's place is given back\n", i + 1);
        }
    }
}

static void got_message(int peer, const u8* data, int size) {
    const Head* h = (const Head*)data;
    int num = h->slot;
    if (size < (int)sizeof *h || num >= NPLAYERS) return;
    if (h->kind > K_BOUND) {
        if (h->seq != s_target && (h->seq != s_loaded || !s_ready || game_mode != MG_PLAY)) return;
        if (!s_ready || s_loaded != h->seq || game_mode != MG_PLAY || s_resuming) {
            if (h->kind == K_LAVA || h->kind == K_FELL) return;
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
        if (h->seq == s_target) {   /* it was announced; what the party has may have grown since */
            s_progress = m->progress;
            if (s_took == s_target) add_party(&s_progress, &s_took_own);
            break;
        }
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
        s_back.wave = m->back_wave;
        s_back.hero = m->back_hero & (NPLAYERS - 1);
        memcpy(s_back.pos, m->back, 12);
        g_coop.revive = m->revive;
        g_coop.shared_loot = m->shared_loot;
        g_coop.shared_xp = m->shared_xp;
        g_coop.veteran = m->veteran;
        g_coop.hero_collision = m->hero_collision;
        g_coop.multiplayer = m->multiplayer > 2 ? 0 : m->multiplayer;
        s_pend_size = 0;
        host_log("online: the host is in level %03X, number %d, hero collision %d, multiplayer mode %d\n", (int)m->wave, s_target, g_coop.hero_collision, g_coop.multiplayer);
        break;
    }
    case K_HERO:
        if (size < (int)sizeof(MHero) || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) break;
        s_h[num].hero = *(const MHero*)data;
        s_h[num].known = 1;
        if (s_h[num].puppet && players[num].character == s_h[num].hero.character) {   /* its counts, for the pop-ups */
            const PlayerCharSave* c = &s_h[num].hero.save.stuff[players[num].character];
            PlayerCharSave* to = &players[num].save.stuff[players[num].character];
            memcpy(to->crystals, c->crystals, sizeof to->crystals);
            memcpy(to->garg_items, c->garg_items, sizeof to->garg_items);
            to->runes = c->runes;
            to->shards = c->shards;
            to->legend_items = c->legend_items;
            players[num].runes = s_h[num].hero.runes;
            players[num].shards = s_h[num].hero.shards;
            s_h[num].stats_new = 1;   /* puppets_frame */
        }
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
    case K_READY:
        online_message(peer, data, size);
        break;
    case K_LEFT:
        if (!net_guest() || !net_remote(num)) break;
        note(6.0, "%s left the game", hero_name(num));
        puppet_remove(num, "gone");
        memset(&s_h[num], 0, sizeof s_h[num]);
        break;
    case K_SEAT:
        if (size >= (int)sizeof(MSeat)) got_seats(peer, (const MSeat*)data);
        break;
    case K_MOVIE:
        if (size >= (int)sizeof(MMovie)) got_movie(peer, (const MMovie*)data);
        break;
    case K_LOAD:
        if (size >= (int)sizeof(MLoad)) got_load(peer, (const MLoad*)data);
        break;
    case K_SOUND: {
        const MSound* m = (const MSound*)data;
        if (size < (int)sizeof *m || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) break;
        if (!net_guest()) tell_but(peer, data, size);
        if (s_h[num].puppet && in_level() && h->seq == s_loaded && m->sound >= 0 && (m->sound >> 16) < (s32)AudioData->numEntries)
            AudioSFX(m->sound, players[num].pos, m->vol, m->pri);
        break;
    }
    case K_STATS:
        if (size < (int)sizeof(MStats) || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) break;
        s_h[num].hero.s = ((const MStats*)data)->s;
        if (!net_guest()) tell_but(peer, data, size);
        if (s_h[num].puppet) {
            s_h[num].stats_new = 1;
            if (players[num].state != 1 && players[num].state != 4) break;   /* the keys of a fallen hero drop here */
            put_stats(&players[num], &s_h[num].hero.s);
            s_h[num].stats_new = 0;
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
            if (!net_guest()) net_send(net_owner(num), data, size);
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
        if (h->kind == Q_HERO && size >= (int)sizeof(MMoveBar) && (net_guest() || net_owner(h->slot) == peer)) {
            got_move((const MMove*)buf, ((const MMoveBar*)buf)->bar, ((const MMoveBar*)buf)->combo);
            if (!net_guest()) {
                int p;
                for (p = 1; p < NET_PEERS; p++)
                    if (p != peer && net_connected(p)) net_send_quick(p, buf, size);
            }
        } else if (h->kind == Q_PAGE && size >= (int)sizeof(MPage) && (net_guest() || net_owner(h->slot) == peer)) {
            got_page((const MPage*)buf);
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
            apply_level_event(net_guest() ? 0 : net_owner(((const Head*)(pend + at + 4))->slot), (const Head*)(pend + at + 4), k);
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
        if (!s_announced) send_movie(peer, (u32)s_target << 16 | MOVIE_ANY, MOVIE_OVER, 0, 0, 0);
    }
    for (i = 0; i < NPLAYERS; i++) {
        if (net_local(i)) s_h[i].hero_sent = 0;
        else if (net_owner(i) != peer && s_h[i].known && net_owner(i)) net_send(peer, &s_h[i].hero, sizeof(MHero));
    }
    if (net_guest()) return;
    tell_seats();
}

static void test_tour(void);
static void test_exit(void);
static void test_boss(void);
extern f32 BossActivateTime;   /* critter.c */
static void test_secret(void);
static void test_item(void);
static void test_combo(void);
static void test_fall(void);
void net_input(void) {
    static int last_state;
    int st, i;
    online_tick();
    chat_tick();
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
            save_heroes();
            s_members = 0;
            coop_settings_load();
            s_loaded = s_target = s_from = 0;
            s_announced = s_resuming = 0;
            s_log_size = s_pend_size = 0;
            s_ready = 0;
            memset(s_h, 0, sizeof s_h);
            memset(s_seat, 0, sizeof s_seat);
            memset(s_watch, 0, sizeof s_watch);
            s_movie_over = 0;
            s_was_on = 0;
        }
        if (g_host.headless) {
            test_combo();
            test_exit();
        }
        return;
    }
    s_was_on = 1;
    if (!net_guest()) {
        for (i = 1; i < NET_PEERS; i++) {
            int here = net_connected(i);
            if (here != s_here[i]) {
                s_here[i] = here;
                memset(&s_watch[i], 0, sizeof s_watch[i]);
                if (here) {
                    memset(&s_h[i], 0, sizeof s_h[i]);
                    welcome(i);
                    online_peer(i, 1);
                } else {
                    int k;
                    hero_gone(i);
                    for (k = 1; k < NPLAYERS; k++)
                        if (s_seat[k] == i) {
                            hero_gone(k);
                            s_seat[k] = 0;
                        }
                    tell_seats();
                }
            }
            if (!here) net_reserve(i, i >= online_max() || s_seat[i] != 0 || (active_players & (1 << i)) != 0 || pc_pad_port_used(i));
        }
    } else {
        seats_frame();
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
        test_item();
        test_combo();
        test_fall();
        test_exit();
    }
}

void net_play_frame(void) {
    if (!net_on()) return;
    if (s_ready && s_loaded != 0 && game_wave == TowerWave) {
        grow_progress();
        pc_tower_follow();
    }
    if (net_guest() && s_target != 0 && s_loaded == 0) take_tower();
    if (net_guest() && s_target != 0 && s_loaded != s_target && skip_wave == 0 && start_of_stage == 0 && end_of_stage == 0 &&
        cam_wait == 0 && s_from == s_loaded && s_loaded != 0 && ((s_quit && game_wave != TowerWave) || (host_seconds() - s_called_at < 4.0 &&
        !SECRET(s_target_wave) && !SECRET(game_wave)))) {
        if (!quit_level && game_wave != TowerWave && (s_quit == 1 || (s_quit && host_seconds() - s_called_at >= 4.0))) {   /* 2: this PC sees it too by then */
            host_log("online: the level is given up\n");
            quit_level = 1;
        }
    } else if (net_guest() && s_target != 0 && s_loaded != s_target && skip_wave == 0 && quit_level == 0 && start_of_stage == 0 &&
               end_of_stage == 0 && cam_wait == 0) {
        host_log("online: following the host to level %03X\n", (int)s_target_wave);
        if (SECRET(s_target_wave) && !SECRET(game_wave)) {   /* as the host does: this level goes on afterwards */
            int me = net_first_slot();
            skip_wave = (s_target_wave & 0xFF) + 3;
            SaveStage(-1, me, players[me].pos, s_target_wave & 0xFF);
        } else if (!SECRET(s_target_wave) && s_back.wave == s_target_wave) {   /* back to the secret level's entrance, wherever
                                                                                  this PC's hero was when it was left */
            pc_stage_place(s_back.wave, s_back.hero, s_back.pos);
            skip_wave = 13;
            s_came_back = 1;
        } else {
            skip_wave = 0x10000 + s_target_wave;
            recorded_wave = -1;
        }
        s_called_away = 1;
    }
    puppets_frame();
    if (s_save_at != 0.0 && host_seconds() > s_save_at && in_level()) save_heroes();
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
/* 0: nothing heard, 1: of another level, 2: of this one, 3: with their hero */
#define H(i) (!(s_h[i].at > 0 && host_seconds() - s_h[i].at < HERO_LOST) ? 0 : s_h[i].m.h.seq != s_loaded ? 1 : s_h[i].known ? 3 : 2)
    host_log("online test: clock %u frame %d wave %03X level %d/%d enemies %d (%d falling) health %.0f ping %d items %d stage %d ready %d mode %X loading %d fresh %d%d%d%d%d%d%d%d\n",
             (unsigned)(GetTickCount() / 1000 % 1000), host_frame_number(), (int)game_wave, s_loaded, s_target, n, dying, health,
             net_ping(net_guest() ? 0 : 1), (int)NumItems, (int)start_of_stage, s_ready, (int)game_mode, (int)MBBackgroundLoading(),
             H(0), H(1), H(2), H(3), H(4), H(5), H(6), H(7));
#undef H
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
    int here = net_on() ? s_loaded : game_wave;   /* it works alone too */
    if (!g_coop_test_exit || game_mode != MG_PLAY || start_of_stage != 0 || end_of_stage != 0 || (net_on() && !in_level())) return;
    if (level != here) {
        level = here;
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
        for (i = 0; i < NPLAYERS; i++)
            if (net_local(i) && players[i].state == 1 && (i == me || !(g_coop_test_exit & 1))) place(&players[i], pos, PI);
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
        i = CritterDamage(k, c->hdr->health * level_data->ene_health * (NumActivePlayers > 4 ? 1.5f : NumActivePlayers > 2 ? 0.4f : 0.02f), me, 0, NULL, NULL, 0);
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
    if (SECRET(game_wave) && frames == 1) {
        MaxLevelCoins = 40;
        if (WaveTimer > 12.0f) WaveTimer = 12.0f;
    }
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

int pc_items_open(int num);   /* player.c */
const char* pc_items_label(int num);
/* headless test, -coop "TestFall=90": the host lets enemies fall by its hero, and each PC writes down those it sees fall */
static void test_fall(void) {
    static int frames, count, slot = -1, seen[ENEMY_SLOTS];
    static const struct { int type, ai, num, damage; } ways[5] = {{E_DEATH, 3, -1, 0x200}, {E_GRUNT, 18, -2, 1}, {E_GRUNT, 7, -2, 0}, {E_GRUNT, 7, -1, 1}, {E_GRUNT, 18, -1, 2}};
    const Player* p = &players[net_first_slot()];
    int i;
    if (!g_coop_test_fall || !in_level()) return;
    for (i = 0; i < ENEMY_SLOTS; i++) {
        if (enemies[i].state == 8 && !seen[i]) host_log("online test: enemy %d type %d is seen falling, ai %d\n", i, (int)enemies[i].type, (int)enemies[i].algorithm);
        seen[i] = enemies[i].state == 8;
    }
    if (net_guest() || p->state != 1) return;
    frames++;
    if (frames % g_coop_test_fall == g_coop_test_fall / 3) {
        f32 pos[3];
        for (slot = 0; slot < ENEMY_SLOTS && enemies[slot].state != 0; slot++) ;
        if (slot == ENEMY_SLOTS) { slot = -1; return; }
        memcpy(pos, p->pos, 12);
        pos[0] += 12.0f;
        init_enemy(slot, pos, ways[count % 5].type, 1, ways[count % 5].ai);
        host_log("online test: enemy %d type %d made (%d)\n", slot, (int)enemies[slot].type, (int)enemies[slot].state);
    }
    if (frames % g_coop_test_fall == 0 && slot >= 0) {
        host_log("online test: enemy %d type %d state %d struck, way %d\n", slot, (int)enemies[slot].type, (int)enemies[slot].state, count % 5);
        damage_enemy(&enemies[slot], 9999.0f, ways[count % 5].num, ways[count % 5].damage, NULL, NULL, ways[count % 5].num == -1);
        count++;
        slot = -1;
    }
}

/* headless test: see coop.h */
static void test_combo(void) {
    static int frames, press;
    static s32 was[NPLAYERS];
    int me = net_first_slot(), i, to = -1, every = g_coop_test_combo;
    Player* p = &players[me];
    if (!every || game_mode != MG_PLAY || game_wave == TowerWave || start_of_stage != 0 || end_of_stage != 0 || (net_on() && !in_level())) return;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* q = &players[i];
        s32 now = q->state != 1 ? -1 : (q->grab_partner != NULL ? q->grab_partner->index + 1 : 0) | (q->hud_flags & 0xF0) << 4 | (q->grab_partner || was[i] > 0 ? q->action << 16 : 0);
        if (now != was[i] || (q->grab_partner != NULL && frames % 20 == 0))
            host_log("combo test: hero %d state %d type %d action %d partner %d flags %02X at %.1f %.1f %.1f power %.0f exp %d\n", i + 1, (int)q->state, (int)q->char_type,
                     (int)q->action, q->grab_partner != NULL ? (int)q->grab_partner->index + 1 : 0, q->hud_flags & 0xF0, q->pos[0], q->pos[1], q->pos[2], q->power_target, (int)q->exp);
        was[i] = now;
        if (i != me && q->state == 1 && (to < 0 || dist2(p->pos, q->pos) < dist2(p->pos, players[to].pos))) to = i;
    }
    for (i = 0; i < NPLAYERS; i++)   /* made-up models have no such node */
        if (players[i].state == 1 && players[i].grab_node == NULL && players[i].atree.root != NULL) players[i].grab_node = (struct mbnode*)players[i].atree.root->node;
    frames++;
    if (p->state == 4 && skip_wave == 0) {   /* the made-up level puts them beside an exit */
        static const f32 away[3] = {60.0f, 0.0f, 100.0f};
        p->state = 1;
        place(p, away, 0.0f);
    }
    if (every < 0 || p->state != 1 || to < 0) return;
    if (p->grab_partner != NULL) press = 0;
    if (frames % every == 0 && press == 0 && p->grab_partner == NULL) press = 200;   /* held until they can */
    if (press > 0 && press % 25 == 0) {
        f32 pos[3];
        memcpy(pos, players[to].pos, 12);
        pos[2] -= 3.0f;
        place(p, pos, 0.0f);
        p->power_target = 100.0f;
        host_log("combo test: hero %d asks hero %d (doing %d)\n", me + 1, to + 1, (int)players[to].action);
    }
    if (press > 0) {
        press--;
        PlayerControl[me].levels |= 0x20000;
    }
}

static void test_item(void) {
    static int frames;
    Player* p = &players[net_first_slot()];
    int i;
    if (!g_coop_test_item || !in_level() || p->state != 1) return;
    if (++frames % 60 == 0) {   /* what everybody has, as seen here */
        int k;
        char line[256];
        for (k = 0; k < NPLAYERS; k++) {
            int n = snprintf(line, sizeof line, "online test: hero %d has", k + 1);
            if (players[k].state != 1) continue;
            for (i = 0; i < 11; i++)
                if (players[k].powerup[i].type != 0) n += snprintf(line + n, sizeof line - n, " %d:%X state %d", (int)players[k].powerup[i].type, (int)players[k].powerup[i].specialflags, (int)players[k].powerup_state[i]);
            host_log("%s, shield flags %X, level %d, potions %d, keys %d, item bar %d \"%s\"\n", line, (int)players[k].shield_flags, (int)players[k].level,
                     (int)players[k].numpotions, (int)players[k].keys, pc_items_open(k), pc_items_label(k));
        }
    }
    if (frames != g_coop_test_item) return;
    for (i = 0; i < NPLAYERS; i++)   /* the friends on this PC: two items for their item bars */
        if (i != net_first_slot() && net_local(i) && players[i].state == 1) {
            PlayerAddPowerup(&players[i], 5, 0x20000000, 0.0f, 100.0f);
            PlayerAddPowerup(&players[i], 9, 1, 0.0f, 60.0f);
        }
    PlayerAddPowerup(p, 6, 0x20000, 0.0f, 300.0f);
    PlayerAddPowerup(p, 9, 0x80, 0.0f, 200.0f);
    PlayerAddPowerup(p, 5, 0x20000000, 0.0f, 100.0f);
    PlayerAddPowerup(p, 9, 1, 0.0f, 60.0f);
    if (g_coop_test_item % 10 == 7) {   /* as many as fit */
        static const u32 more[7][2] = {{5, 1}, {5, 0x10000000}, {6, 0x80000}, {9, 0x200000}, {9, 2}, {9, 0x10}, {9, 0x100}};
        for (i = 0; i < 7; i++) PlayerAddPowerup(p, more[i][0], more[i][1], 0.0f, 45.0f + 30 * i);
    }
    p->numpotions = 5;
    p->keys = 4;
    if (g_coop_test_level) coop_net_xp(net_first_slot(), 30000.0f);
    for (i = 0; i < 11; i++)
        if (p->powerup[i].type == 6 && g_coop_test_item % 2 == 0) p->powerup_state[i] = 2;
    host_log("online test: a shield for hero %d\n", net_first_slot() + 1);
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

extern s32 pc_quit_desktop;   /* options.c */
void net_quit_game(void) {
    int i;
    if (net_on()) save_heroes();
    if (pc_quit_desktop) host_quit();   /* says goodbye to the others and takes the match off the list (online_exit) */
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
        if (!net_remote(i)) continue;
        if (!online_here(i)) continue;
        DrawGlowText(0.6f, x, 0x90, (char*)hero_name(i));
        DrawGlowText(0.45f, x, 0xA8, (char*)whereabouts(i));
    }
}

/* what a player does whose hero is not in this PC's level */
static const char* away_text(int num) {
    const Hero* h = &s_h[num];
    double now = host_seconds();
    if (h->at > 0 && now - h->at < HERO_LOST && !(h->page_at > h->at)) {
        if (h->m.state == WATCHING) return "Watching";
        if (h->m.state == FALLEN || h->m.state == DYING_HERO) return "Fallen";
        return h->m.h.seq == s_loaded ? "Joining" : "On the Way";
    }
    if (h->page_at > 0 && now - h->page_at < HERO_LOST) {
        int page = h->page.page;
        if (h->page.place == PLACE_SELECT) return "Choosing a Hero";
        if ((page >= 1 && page < 5) || page == 0x14 || page == 0x15) return "Results";
        if (page >= 5 && page < 9) return "In the Shop";
        if (page >= 9 && page < 13) return "Inventory";
    }
    return h->known || h->page_at > 0 ? "Loading" : "Choosing a Hero";
}

void pc_away_panel(int num, int color, const char* name, const char* what);   /* player.c */
extern s32 full_screen_inventory_up;   /* message.c */
void net_draw_away(void) {
    static const char* said[NPLAYERS];
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        const char* what = NULL;
        char big[16];
        int k;
        if (net_on() && net_remote(i) && online_here(i) && !s_h[i].puppet && players[i].state == 0) what = away_text(i);
        if (what != said[i]) {
            said[i] = what;
            host_log("online: panel %d: %s\n", i + 1, what != NULL ? what : "-");
        }
        if (what == NULL || full_screen_inventory_up) continue;
        snprintf(big, sizeof big, "%s", hero_name(i));
        for (k = 0; big[k]; k++) big[k] = (char)toupper((unsigned char)big[k]);   /* the panels' font has no small letters */
        pc_away_panel(i, net_hero_colour(i), big, what);
    }
}

void net_frame_end(void) {
    draw_notes();
    pc_scroll_draw(net_on() && in_level(), pc_cutscene() || optmenu_active != 0);
    chat_draw();
    if (!net_on()) return;
    test_log();
    send_moves();
    send_pages();
    if (!net_guest()) {
        if (s_ready) tell_fresh();
        send_enemies();
        send_critters();
        send_anims();
        send_boss();
    }
}
