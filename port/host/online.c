/* Online play before the game (see online.h). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "coop.h"
#include "game_version.h"       /* made by build_pc.py from port/version.txt */
#include "chat.h"
#include "lobby.h"
#include "net.h"
#include "upnp.h"
#include "net_game.h"
#include "online.h"

#undef sprintf

#define BUILD "gdl-" ONLINE_VERSION            /* only equal builds see each other: change it with net.c's MAGIC */
/* The lobby is one small free server for everybody, so the game asks it for little. A host keeps one quiet connection open
 * (lobby_live_*), over which it hears of a joiner at once; only without that does it send beats. */
#define BEAT_OPEN 8.0            /* the host hears of a joiner with the next beat, and opens its router then */
#define BEAT_FULL 20.0
#define PING_TIME 5.0            /* the pings on the screen change this often; the wire measures all the time */
#define LIST_TIME 10.0           /* the list on the screen; less often when somebody leaves it open (list_wait) */
#define MATCHES 50

OnlineSettings g_online;

static int s_menu;               /* this session came from the Online menu */
static int s_started = 1;        /* the host's game runs (without the menu: always) */
static int s_open = 1;
static int s_max = ONLINE_PLAYERS;
static char s_match[28], s_code[8];
static char s_name[ONLINE_PLAYERS][16];
static int s_friends;      /* bits, as the host said: online_beside */
static int s_here;               /* bits: whose PC is in the match (a guest: as the host says) */
static int s_ping[ONLINE_PLAYERS];
static int s_peer_ping[ONLINE_PLAYERS];     /* the host: each PC's ping as the menus show it */
static double s_peer_ping_at;
static int s_told;               /* guest: the host's K_LOBBY has come */
static int s_named;              /* guest: our name went out */
static int s_mute;              /* bits: players this PC hears no words from */
static int s_ready;             /* bits: ready in the waiting room (a guest: as the host says, but for itself) */
static struct { double at, left; } s_talk[ONLINE_PLAYERS];   /* how many lines this player may still send now */
static double s_party_at;
static int s_party_due;

static int s_phase;              /* ON_FINDING and ON_FAILED; the others follow from net_state */
static char s_problem[100];
static int s_want_password;
static char s_target[64];        /* the code or address being joined */

static int s_quick;              /* Quick Join waits for the list */
static char s_quick_code[3][8];  /* ... then tries these in turn */
static int s_quick_n;

static int s_count_join;         /* this join goes over the internet: count_join() when it is known how it went */

static LobbyReq* s_find;
static int s_find_wait;          /* the public address is being looked up first */

enum { REG_OFF, REG_WAIT, REG_SENT, REG_ON, REG_FAIL };
static int s_reg;
static LobbyReq* s_reg_req;
static double s_reg_at;
static char s_reg_id[16], s_reg_token[40], s_reg_code[8], s_reg_problem[100], s_reg_info[28];
static int s_reg_said;           /* players and open, as the lobby last heard */
static double s_reg_wait;        /* the lobby is in trouble: seconds until the next try, longer each time */
static double s_reg_again;       /* REG_FAIL: when to try again, 0 never */
static LobbyLive* s_live;
static int s_live_open;
static double s_live_at, s_live_wait;   /* when to try the next connection, and how long to wait after that */

static LobbyReq* s_list_req;
static OnlineMatch s_list[MATCHES];
static int s_list_n, s_list_state;
static double s_list_at, s_list_wait, s_list_since;
static char s_list_problem[100];

#pragma pack(push, 1)
typedef struct { NetHead h; char name[16]; } MName;
typedef struct { NetHead h; char text[CHAT_TEXT]; } MSay;
typedef struct { NetHead h; unsigned char on; } MReady;
typedef struct {
    NetHead h;
    unsigned char started, max, here, rules;
    char match[28], code[8], name[ONLINE_PLAYERS][16];
    unsigned short ping[ONLINE_PLAYERS];
    unsigned char friends;     /* which of them play beside somebody else */
    unsigned char ready;
} MLobby;
#pragma pack(pop)

/* ---- online.ini ---- */
static void ini_path(char* out, int size) {
    host_exe_dir(out, size);
    strncat(out, "online.ini", size - strlen(out) - 1);
}

void online_settings_load(void) {
    char path[MAX_PATH];
    ini_path(path, sizeof path);
    GetPrivateProfileStringA("Online", "Name", "Player", g_online.player, sizeof g_online.player, path);
    GetPrivateProfileStringA("Online", "Match", "Gauntlet Party", g_online.match, sizeof g_online.match, path);
    GetPrivateProfileStringA("Online", "Address", "", g_online.address, sizeof g_online.address, path);
    g_online.max = GetPrivateProfileIntA("Online", "MaxPlayers", ONLINE_PLAYERS, path)   /* ("Players", from when four was the most, no longer counts) */;
    if (g_online.max < 2 || g_online.max > ONLINE_PLAYERS) g_online.max = ONLINE_PLAYERS;
    g_online.listed = GetPrivateProfileIntA("Online", "Listed", 1, path) != 0;
    g_online.open_port = GetPrivateProfileIntA("Online", "OpenPort", 1, path) != 0;
}

void online_settings_save(void) {
    char path[MAX_PATH], v[8];
    if (g_host.headless) return;   /* tests never change the player's file */
    ini_path(path, sizeof path);
    WritePrivateProfileStringA("Online", "Name", g_online.player, path);
    WritePrivateProfileStringA("Online", "Match", g_online.match, path);
    WritePrivateProfileStringA("Online", "Address", g_online.address, path);
    snprintf(v, sizeof v, "%d", g_online.max);
    WritePrivateProfileStringA("Online", "MaxPlayers", v, path);
    WritePrivateProfileStringA("Online", "Listed", g_online.listed ? "1" : "0", path);
    WritePrivateProfileStringA(NULL, NULL, NULL, path);
}

const char* online_lobby_url(void) {
    static char url[200];
    char path[MAX_PATH];
    if (g_host.headless) return "none";   /* a test run never shows up in the real list */
    ini_path(path, sizeof path);
    GetPrivateProfileStringA("Online", "LobbyUrl", "", url, sizeof url, path);
    return url;
}

/* ---- talking to the lobby ---- */
static void add_number(char* body, int size, const char* key, int value) {
    char v[16];
    snprintf(v, sizeof v, "%d", value);
    lobby_enc(body, size, key, v);
}

/* about this many seconds, a little different on every PC, so that many games never ask in step */
static double about(double seconds) {
    static unsigned x;
    if (x == 0) x = GetTickCount() * 2654435761u ^ GetCurrentProcessId() << 12 | 1;
    x = x * 1664525u + 1013904223u;
    return seconds * (0.8 + 0.4 * (x >> 8) / 16777216.0);
}

/* the lobby itself is in trouble (gone, too busy, over its day's limit), which is worth another try later */
static int lobby_down(LobbyReq* r) {
    char e[8];
    int st = lobby_status(r);
    return st == 0 || st >= 500 || (st == 429 && !lobby_get(lobby_text(r), "error", e, sizeof e));
}

/* its own sentence, or ours; without the full stop, as the game's font draws it large */
static void lobby_problem(LobbyReq* r, char* out, int size) {
    int n;
    if (lobby_down(r)) snprintf(out, size, lobby_status(r) ? "The match list is too busy right now" : "The match list could not be reached");
    else if (!lobby_get(lobby_text(r), "error", out, size)) snprintf(out, size, "The match list gave an unexpected answer");
    n = (int)strlen(out);
    if (n > 0 && out[n - 1] == '.') out[n - 1] = 0;
}

/* this PC as the lobby should give it to others; a test run stays on this PC */
static const char* own_address(void) {
    static char a[24];
    if (!g_host.headless) return net_public();
    snprintf(a, sizeof a, "127.0.0.1:%d", net_port());
    return a;
}

/* the host's: a port that the router opened is what others should call. Behind a second router (some providers have one) it
 * would not be the address the internet sees, and then it is no use */
static const char* host_address(void) {
    static char a[24];
    const char* seen = own_address();
    size_t n = strcspn(seen, ":");
    if (upnp_address(a, sizeof a) && (n == 0 || (!strncmp(a, seen, n) && a[n] == ':'))) return a;
    return seen;
}

extern int active_players;   /* controls.c: bits, with the friends beside the host */
static int players_here(void) {
    int i, n = 0;
    for (i = 0; i < ONLINE_PLAYERS; i++) n += online_here(i) != 0;
    return n;
}

static int own_rules(void) {
    return (g_coop.revive ? ON_RULE_REVIVE : 0) | (g_coop.shared_loot ? ON_RULE_LOOT : 0) | (g_coop.shared_xp ? ON_RULE_XP : 0) |
           (g_coop.veteran ? ON_RULE_VETERAN : 0) | (g_coop.hero_collision ? 0 : ON_RULE_PASS) | (g_coop.multiplayer == 1 ? ON_RULE_STUN : g_coop.multiplayer == 2 ? ON_RULE_HURT : 0);
}

static void match_info(char* out, int size) {
    char place[24];
    int playing = net_place(place, sizeof place);
    int r = own_rules();
    snprintf(out, size, "%c%s%s%s%s%s%s%s %s", playing || s_started ? 'G' : 'W', g_online.password[0] ? "P" : "", r & ON_RULE_REVIVE ? "R" : "",
             r & ON_RULE_LOOT ? "L" : "", r & ON_RULE_XP ? "X" : "", r & ON_RULE_VETERAN ? "V" : "", r & ON_RULE_PASS ? "C" : "",
             r & ON_RULE_STUN ? "S" : r & ON_RULE_HURT ? "H" : "", place);
}

/* for a player who wanted to join through it: there is another way. About 50 letters fit on the page */
static void join_problem(LobbyReq* r, char* out, int size) {
    char* p;
    lobby_problem(r, out, size);
    if (lobby_down(r)) snprintf(out, size, lobby_status(r) ? "Match list too busy. You can join by address" : "Match list offline. You can join by address");
    else if (strlen(out) > 50 && (p = strstr(out, ". ")) != NULL) *p = 0;   /* its first sentence says enough */
}

static void hear_of_joiner(const char* address) {
    host_log("online: a player is on the way\n");
    net_punch(address);
}

/* the live connection; 1: it is open, so no beats are needed */
static int live_tick(double now) {
    char line[64], path[100] = "/v1/live?";
    if (s_live == NULL) {
        if (now < s_live_at) return 0;
        lobby_enc(path, sizeof path, "id", s_reg_id);
        lobby_enc(path, sizeof path, "token", s_reg_token);
        s_live = lobby_live_open(path);
        s_live_open = 0;
        if (s_live == NULL) s_live_at = now + 1e9;   /* not on this Windows */
        return 0;
    }
    while (lobby_live_read(s_live, line, sizeof line)) {
        if (!strncmp(line, "join=", 5)) hear_of_joiner(line + 5);
        else if (!strcmp(line, "gone=1")) s_reg = REG_WAIT;
    }
    switch (lobby_live_state(s_live)) {
    case LOBBY_LIVE_OPEN:
        if (!s_live_open) {
            host_log("online: live connection to the match list\n");
            s_live_open = 1;
            s_live_wait = 0;
            s_reg_info[0] = 0;   /* say how things are now */
            s_reg_at = 0;
        }
        return 1;
    case LOBBY_LIVE_ENDED:
        if (s_live_open) host_log("online: the live connection to the match list ended\n");
        lobby_live_close(s_live);
        s_live = NULL;
        s_live_wait = s_live_wait == 0 ? 10 : s_live_wait < 150 ? s_live_wait * 2 : 300;
        s_live_at = now + about(s_live_wait);
    }
    return 0;
}

static void register_tick(void) {
    char body[700] = "", info[28];
    double now = host_seconds();
    switch (s_reg) {
    case REG_WAIT:
        lobby_live_close(s_live);
        s_live = NULL;
        if (net_finding_public() || upnp_looking()) break;
        lobby_enc(body, sizeof body, "build", BUILD);
        lobby_enc(body, sizeof body, "ver", ONLINE_VERSION);
        lobby_enc(body, sizeof body, "name", s_match);
        add_number(body, sizeof body, "players", players_here());
        add_number(body, sizeof body, "max", s_max);
        add_number(body, sizeof body, "lport", net_port());
        add_number(body, sizeof body, "listed", g_online.listed);
        match_info(info, sizeof info);
        lobby_enc(body, sizeof body, "info", info);
        strcpy(s_reg_info, info);
        if (host_address()[0]) lobby_enc(body, sizeof body, "addr", host_address());
        if (net_home_address()[0]) lobby_enc(body, sizeof body, "lan", net_home_address());
        s_reg_req = lobby_send("POST", "/v1/host", body);
        s_reg = REG_SENT;
        if (s_reg_req == NULL) {
            s_reg = REG_FAIL;
            s_reg_again = 0;
            strcpy(s_reg_problem, "No match list is set");
        }
        break;
    case REG_SENT: {
        const char* t;
        if (!lobby_check(s_reg_req)) break;
        t = lobby_text(s_reg_req);
        if (lobby_status(s_reg_req) == 200 && lobby_get(t, "id", s_reg_id, sizeof s_reg_id) &&
            lobby_get(t, "token", s_reg_token, sizeof s_reg_token) && lobby_get(t, "code", s_reg_code, sizeof s_reg_code)) {
            s_reg = REG_ON;
            s_reg_at = s_open ? now : 0;   /* the lobby takes a new match for open: a closed room says so at once */
            s_reg_said = -1;
            s_reg_wait = 0;
            s_reg_problem[0] = 0;
            s_party_due = 1;
            {
                char live[4];
                s_live_wait = 0;
                s_live_at = lobby_get(t, "live", live, sizeof live) ? now : now + 1e9;   /* an older lobby has none */
            }
            host_log("online: in the match list with code %s\n", g_host.headless ? s_reg_code : "(not logged)");
        } else {
            s_reg = REG_FAIL;
            lobby_problem(s_reg_req, s_reg_problem, sizeof s_reg_problem);
            s_reg_wait = s_reg_wait == 0 ? 30 : s_reg_wait < 150 ? s_reg_wait * 2 : 300;
            s_reg_again = lobby_down(s_reg_req) ? now + about(s_reg_wait) : 0;
            host_log("online: not in the match list: %s\n", s_reg_problem);
        }
        lobby_drop(s_reg_req);
        s_reg_req = NULL;
        break;
    }
    case REG_FAIL:
        if (s_reg_again != 0 && now > s_reg_again) s_reg = REG_WAIT;
        break;
    case REG_ON: {
        int open = s_open && players_here() < s_max, said = players_here() * 2 + open, live;
        if (s_reg_req != NULL) {
            char a[32];
            const char* p;
            if (!lobby_check(s_reg_req)) break;
            for (p = lobby_text(s_reg_req); (p = lobby_next(p, "join", a, sizeof a)) != NULL;) hear_of_joiner(a);
            if (lobby_status(s_reg_req) == 404) s_reg = REG_WAIT;   /* it forgot us: we were cut off for a minute */
            s_reg_wait = !lobby_down(s_reg_req) ? 0 : s_reg_wait == 0 ? 20 : s_reg_wait < 150 ? s_reg_wait * 2 : 300;
            if (s_reg_wait > 0) s_reg_at = now + about(s_reg_wait) - BEAT_OPEN;
            lobby_drop(s_reg_req);
            s_reg_req = NULL;
            break;
        }
        live = live_tick(now);
        if (s_reg != REG_ON) break;
        match_info(info, sizeof info);
        if (strcmp(info, s_reg_info) == 0 && said == s_reg_said) {
            if (live || now - s_reg_at < (open ? BEAT_OPEN : BEAT_FULL)) break;
        } else if (now - s_reg_at < 5.0) {
            break;
        }
        strcpy(s_reg_info, info);
        s_reg_said = said;
        if (!live) {
            lobby_enc(body, sizeof body, "id", s_reg_id);
            lobby_enc(body, sizeof body, "token", s_reg_token);
        }
        add_number(body, sizeof body, "players", players_here());
        add_number(body, sizeof body, "open", open);
        lobby_enc(body, sizeof body, "info", info);
        if (live) lobby_live_send(s_live, body);
        else s_reg_req = lobby_send("POST", "/v1/beat", body);
        s_reg_at = now;
        break;
    }
    }
}

static LobbyReq* unregister(void) {
    char body[160] = "";
    LobbyReq* r = NULL;
    if (s_reg == REG_ON) {
        lobby_enc(body, sizeof body, "id", s_reg_id);
        lobby_enc(body, sizeof body, "token", s_reg_token);
        r = lobby_send("POST", "/v1/close", body);
    }
    lobby_drop(s_reg_req);
    s_reg_req = NULL;
    lobby_live_close(s_live);
    s_live = NULL;
    s_reg_wait = 0;
    s_reg = REG_OFF;
    s_reg_code[0] = s_reg_problem[0] = 0;
    return r;
}

/* ---- the list ---- */
static void list_ask(void) {
    double open;
    if (s_list_req != NULL) return;
    s_list_at = host_seconds();
    open = s_list_at - s_list_since;
    s_list_wait = about(open < 60 ? LIST_TIME : open < 180 ? 2 * LIST_TIME : 4 * LIST_TIME);
    s_list_req = lobby_send("GET", "/v1/list?more=1&build=" BUILD, NULL);
    if (s_list_req == NULL) {
        s_list_state = 2;
        s_list_n = 0;
        strcpy(s_list_problem, "No match list is set");
    } else if (s_list_state == 2) {
        s_list_state = 0;
    }
}

void online_list_fetch(void) {
    s_list_since = host_seconds();
    if (s_list_state == 1 && s_list_since - s_list_at < 1.0) s_list_wait = about(LIST_TIME);   /* Refresh pressed again and again: this one is new enough */
    else list_ask();
}

static void read_list(const char* text) {
    char line[160];
    s_list_n = 0;
    while (s_list_n < MATCHES && (text = lobby_next(text, "m", line, sizeof line)) != NULL) {
        OnlineMatch* m = &s_list[s_list_n];
        char *f[9], *p = line, *place;
        int k = 0;
        f[k++] = p;
        for (; *p != 0 && k < 9; p++)
            if (*p == '\t') {
                *p = 0;
                f[k++] = p + 1;
            }
        if (k < 6) continue;   /* code, players, max, age, name, info; a newer lobby also ping, version, our build */
        memset(m, 0, sizeof *m);
        snprintf(m->code, sizeof m->code, "%s", f[0]);
        m->players = atoi(f[1]);
        m->max = atoi(f[2]);
        snprintf(m->name, sizeof m->name, "%s", f[4]);
        place = strchr(f[5], ' ');
        if (place != NULL) *place++ = 0;
        m->playing = strchr(f[5], 'G') != NULL;
        m->locked = strchr(f[5], 'P') != NULL;
        m->rules = (strchr(f[5], 'R') ? ON_RULE_REVIVE : 0) | (strchr(f[5], 'L') ? ON_RULE_LOOT : 0) | (strchr(f[5], 'X') ? ON_RULE_XP : 0) |
                   (strchr(f[5], 'V') ? ON_RULE_VETERAN : 0) | (strchr(f[5], 'C') ? ON_RULE_PASS : 0) | (strchr(f[5], 'S') ? ON_RULE_STUN : 0) | (strchr(f[5], 'H') ? ON_RULE_HURT : 0);
        m->ping = k > 6 ? atoi(f[6]) : 0;
        snprintf(m->version, sizeof m->version, "%s", k > 7 ? f[7] : ONLINE_VERSION);
        m->same = k > 8 ? atoi(f[8]) : 1;
        snprintf(m->place, sizeof m->place, "%s", place != NULL ? place : "");
        s_list_n++;
    }
}

int online_list_state(void) {
    if (s_list_req != NULL && lobby_check(s_list_req)) {
        if (lobby_status(s_list_req) == 200) {
            read_list(lobby_text(s_list_req));
            s_list_state = 1;
        } else {
            join_problem(s_list_req, s_list_problem, sizeof s_list_problem);
            s_list_n = 0;
            s_list_state = 2;
        }
        host_log("online: match list: %s, %d matches\n", s_list_state == 1 ? "ok" : s_list_problem, s_list_n);
        lobby_drop(s_list_req);
        s_list_req = NULL;
    } else if (s_list_req == NULL && s_list_state != 2 && host_seconds() - s_list_at > s_list_wait) {
        list_ask();
    }
    return s_list_state;
}
const char* online_list_problem(void) { return s_list_problem; }
int online_list_count(void) { return s_list_n; }
const OnlineMatch* online_list(int index) { return &s_list[index]; }

/* ---- a match ---- */
static void forget(void) {
    memset(s_name, 0, sizeof s_name);
    memset(s_ping, 0, sizeof s_ping);
    memset(s_peer_ping, 0, sizeof s_peer_ping);
    s_here = s_told = s_named = s_mute = s_ready = 0;
    memset(s_talk, 0, sizeof s_talk);
    s_match[0] = s_code[0] = 0;
    s_open = 1;
    s_max = ONLINE_PLAYERS;
    s_phase = ON_OFF;
    s_want_password = 0;
}

static void failed(const char* why, int password) {
    snprintf(s_problem, sizeof s_problem, "%s", why);
    s_want_password = password;
    s_phase = ON_FAILED;
    host_log("online: %s\n", s_problem);
}

int online_host(int wait) {
    int i;
    online_leave();
    chat_clear();
    net_password(g_online.password);
    for (i = 0; i < 4 && net_state() != NET_HOSTING; i++) net_host(NET_PORT + i);   /* another copy may use the first */
    s_menu = 1;
    if (net_state() != NET_HOSTING) {
        failed(net_problem(), 0);
        net_stop();
        return 0;
    }
    s_started = !wait;
    s_max = g_online.max;
    snprintf(s_match, sizeof s_match, "%s", g_online.match);
    snprintf(s_name[0], sizeof s_name[0], "%s", g_online.player);
    s_here = 1;
    s_reg = REG_WAIT;
    net_find_public();
    if (g_online.open_port && !g_host.headless) upnp_open(net_port(), net_home_address());
    host_log("online: hosting \"%s\" on port %d, up to %d players, %s%s\n", s_match, net_port(), s_max,
             wait ? "waiting in the lobby" : "starting right away", g_online.password[0] ? ", with a password" : "");
    return 1;
}

void online_start(void) {
    if (net_state() != NET_HOSTING || s_started) return;
    s_started = 1;
    s_ready = 0;
    s_party_due = 1;
    host_log("online: the host starts the game\n");
}

/* "K7Q-X2M": six letters and digits */
static int is_code(const char* s, char* out) {
    int n = 0;
    for (; *s != 0; s++) {
        char c = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
        if (c == '-' || c == ' ') continue;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) || n >= 6) return 0;
        out[n++] = c;
    }
    out[n] = 0;
    return n == 6;
}

void online_join(const char* code_or_address, const char* password) {
    char code[8], target[64], pass[24];
    snprintf(target, sizeof target, "%s", code_or_address);
    snprintf(pass, sizeof pass, "%s", password != NULL ? password : "");
    online_leave();
    chat_clear();
    snprintf(s_target, sizeof s_target, "%s", target);
    net_password(pass);
    s_menu = 1;
    s_started = 0;
    if (!is_code(s_target, code)) {
        if (!net_join(s_target)) {
            failed(net_problem(), 0);
            net_stop();
        }
        return;
    }
    if (!net_open()) {
        failed(net_problem(), 0);
        return;
    }
    net_find_public();
    s_find_wait = 1;
    s_phase = ON_FINDING;
}

static int s_was_quick;
void online_retry(const char* password) {
    if (s_was_quick) online_quick();
    else online_join(s_target, password);
}

/* ---- Quick Join: the nearest match with room, no password and our version; when it is gone or can't be reached, the next ---- */
void online_quick(void) {
    online_leave();
    s_menu = 1;
    s_quick = s_was_quick = 1;
    s_phase = ON_FINDING;
    s_list_state = 0;
    online_list_fetch();
}

static int quick_worth(const OnlineMatch* m) {   /* more is better */
    return 1000 - (m->ping > 0 ? m->ping : 100) + 15 * m->players;
}

static void quick_next(void) {
    char left[2][8];
    int n = s_quick_n - 1;
    memcpy(left, s_quick_code[1], sizeof left);
    online_join(s_quick_code[0], "");
    memcpy(s_quick_code, left, sizeof left);
    s_quick_n = n;
    s_was_quick = 1;
}

static void quick_tick(void) {
    int i, k, used[MATCHES] = {0}, best;
    if (online_list_state() == 0) return;
    s_quick = 0;
    s_quick_n = 0;
    if (s_list_state == 2) {
        failed(s_list_problem, 0);
        return;
    }
    for (k = 0; k < 3; k++) {
        for (best = -1, i = 0; i < s_list_n; i++) {
            const OnlineMatch* m = &s_list[i];
            if (used[i] || m->locked || !m->same || m->players >= m->max) continue;
            if (best < 0 || quick_worth(m) > quick_worth(&s_list[best])) best = i;
        }
        if (best < 0) break;
        used[best] = 1;
        strcpy(s_quick_code[s_quick_n++], s_list[best].code);
    }
    if (s_quick_n == 0) failed("No open match right now. Host one!", 0);
    else quick_next();
}

/* ---- how many joins connect: the lobby adds one to today's "worked" or "failed" for this version. Nothing else is sent:
 * no code, name or address. Only what a relay could change is counted: a refusal by the host (password, full, version) or a
 * join given up is neither, and a host on the same home network says nothing about the way through the internet ---- */
static int same_home(const char* host, const char* own) {
    unsigned a = 0, b = 0;
    size_t n = strcspn(own, ":");
    if (n > 0 && !strncmp(host, own, n) && host[n] == ':') return 1;   /* the same public address */
    sscanf(host, "%u.%u", &a, &b);
    return a == 10 || a == 127 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) || (a == 169 && b == 254);
}

static void count_join(int worked) {
    static struct { char target[64]; int worked; } told[8];   /* trying the same match again and again is one join */
    static int next;
    char body[64] = "";
    int i;
    s_count_join = 0;
    for (i = 0; i < 8; i++) {
        if (!strcmp(told[i].target, s_target) && told[i].worked == worked) return;
    }
    strcpy(told[next].target, s_target);
    told[next].worked = worked;
    next = (next + 1) % 8;
    lobby_enc(body, sizeof body, "ver", GAME_VERSION);
    lobby_enc(body, sizeof body, "ok", worked ? "1" : "0");
    lobby_drop(lobby_send("POST", "/v1/joined", body));   /* the answer does not matter */
    host_log("online: counted a join that %s\n", worked ? "worked" : "failed");
}

static void find_tick(void) {
    char body[200] = "", a[40], code[8];
    if (s_find_wait) {
        if (net_finding_public()) return;
        s_find_wait = 0;
        is_code(s_target, code);
        lobby_enc(body, sizeof body, "code", code);
        lobby_enc(body, sizeof body, "build", BUILD);
        if (own_address()[0]) lobby_enc(body, sizeof body, "addr", own_address());
        if (net_home_address()[0]) lobby_enc(body, sizeof body, "lan", net_home_address());   /* a host in the same home opens its firewall for it */
        s_find = lobby_send("POST", "/v1/join", body);
        if (s_find == NULL) {
            net_stop();
            failed("No match list is set", 0);
        }
        return;
    }
    if (!lobby_check(s_find)) return;
    if (lobby_status(s_find) == 200 && lobby_get(lobby_text(s_find), "addr", a, sizeof a)) {
        char wan[40] = "";
        s_phase = ON_OFF;
        if (!net_join(a)) {
            failed(net_problem(), 0);
            net_stop();
        } else {   /* (test copies all run on one PC, and only ever talk to a test lobby) */
            int home = lobby_get(lobby_text(s_find), "wan", wan, sizeof wan);   /* the host seems to be in our home: `a` is its address there */
            if (home) net_join_also(wan);
            s_count_join = g_host.headless || (!home && !same_home(a, own_address()));
        }
    } else {
        char why[100];
        join_problem(s_find, why, sizeof why);
        net_stop();
        failed(why, 0);
    }
    lobby_drop(s_find);
    s_find = NULL;
}

void online_leave(void) {
    lobby_drop(s_find);
    s_find = NULL;
    s_find_wait = 0;
    s_quick = s_quick_n = s_was_quick = 0;
    s_count_join = 0;
    lobby_drop(unregister());
    if (net_state() != NET_OFF || s_menu) net_stop();
    upnp_close(0);
    forget();
    s_menu = 0;
    s_started = 1;
}

void online_end(void) {
    if (s_menu) online_leave();
}

void online_exit(void) {
    LobbyReq* r = unregister();
    int i;
    net_stop();
    upnp_close(1500);
    for (i = 0; i < 40 && r != NULL && !lobby_check(r); i++) Sleep(25);
}

int online_phase(void) {
    if (s_phase != ON_OFF) return s_phase;
    switch (net_state()) {
    case NET_HOSTING: return s_started ? ON_PLAYING : ON_LOBBY;
    case NET_JOINING: return ON_CONNECTING;
    case NET_JOINED: return !s_told ? ON_CONNECTING : s_started ? ON_PLAYING : ON_LOBBY;
    }
    return ON_OFF;
}
const char* online_problem(void) { return s_problem; }
int online_needs_password(void) { return s_phase == ON_FAILED && s_want_password; }
int online_from_menu(void) { return s_menu; }
const char* online_match_name(void) { return s_match[0] ? s_match : "Online"; }
int online_max(void) { return s_max; }
int online_open(void) { return s_open; }
void online_set_open(int open) {
    s_open = open;
    net_close_door(!open);
    /* the host is looking at it, so the match list hears of it now, also when we were waiting to try again */
    s_reg_wait = s_reg_at = s_live_wait = 0;
    if (s_live == NULL && s_live_at < host_seconds() + 1e6) s_live_at = 0;
    if (s_reg == REG_FAIL && open) s_reg = REG_WAIT;
    host_log("online: the room is %s\n", open ? "open" : "closed to new players");
}
void online_new_password(void) {
    if (net_state() == NET_HOSTING) net_password(g_online.password);
}
int online_muted(int slot) { return s_mute >> slot & 1; }
void online_mute(int slot, int on) { s_mute = on ? s_mute | 1 << slot : s_mute & ~(1 << slot); }

void online_copy_code(void) {
    HGLOBAL g;
    if (g_host.headless || !online_code()[0] || !OpenClipboard(NULL)) return;
    EmptyClipboard();
    g = GlobalAlloc(GMEM_MOVEABLE, 16);
    if (g != NULL) {
        strcpy(GlobalLock(g), online_code());
        GlobalUnlock(g);
        if (SetClipboardData(CF_TEXT, g) == NULL) GlobalFree(g);
    }
    CloseClipboard();
}

int online_paste(char* out, int size) {
    HANDLE g;
    const char* t;
    out[0] = 0;
    if (g_host.headless || !OpenClipboard(NULL)) return 0;
    g = GetClipboardData(CF_TEXT);
    t = g != NULL ? GlobalLock(g) : NULL;
    if (t != NULL) {
        snprintf(out, size, "%s", t);
        GlobalUnlock(g);
    }
    CloseClipboard();
    return out[0] != 0;
}

const char* online_code(void) {
    static char out[12];
    const char* c = net_guest() ? s_code : s_reg == REG_ON ? s_reg_code : "";
    out[0] = 0;
    if (strlen(c) == 6) snprintf(out, sizeof out, "%.3s-%.3s", c, c + 3);
    return out;
}
const char* online_code_problem(void) { return s_reg != REG_ON ? s_reg_problem : ""; }
int online_here(int slot) {
    if (net_guest() || !net_on()) return s_here >> slot & 1;
    return slot == 0 || net_owner(slot) != 0 || (active_players >> slot & 1);   /* (the last: beside the host) */
}
/* a friend on somebody's PC, without a PC of their own */
int online_beside(int slot) {
    if (net_guest() || !net_on()) return s_friends >> slot & 1;
    return slot != 0 && online_here(slot) && (net_owner(slot) == 0 || net_extra_seat(slot));
}
const char* online_name(int slot) { return slot >= 0 && slot < ONLINE_PLAYERS ? s_name[slot] : ""; }
static int peer_ping(int peer) { return peer >= 0 && peer < ONLINE_PLAYERS ? s_peer_ping[peer] : 0; }
int online_ping(int slot) { return net_guest() ? s_ping[slot] : peer_ping(net_owner(slot)); }

/* a new number for everybody every few seconds; somebody who just came gets their first one at once */
static void ping_tick(double now) {
    int i, due = now - s_peer_ping_at >= PING_TIME;
    if (due) s_peer_ping_at = now;
    for (i = 1; i < ONLINE_PLAYERS; i++)
        if (due || s_peer_ping[i] == 0) s_peer_ping[i] = net_connected(i) ? net_ping(i) : 0;
}

/* ---- the players tell each other who they are ---- */
static void send_party(void) {
    MLobby m;
    int i;
    memset(&m, 0, sizeof m);
    m.h.kind = NET_K_LOBBY;
    m.started = (unsigned char)s_started;
    m.max = (unsigned char)s_max;
    m.rules = (unsigned char)own_rules();
    m.ready = (unsigned char)s_ready;
    memcpy(m.match, s_match, sizeof m.match);
    memcpy(m.code, s_reg == REG_ON ? s_reg_code : "\0\0\0\0\0\0\0", sizeof m.code);
    for (i = 0; i < ONLINE_PLAYERS; i++) {
        if (online_here(i)) m.here |= 1 << i;
        if (online_beside(i)) m.friends |= 1 << i;
        memcpy(m.name[i], s_name[i], sizeof m.name[i]);
        m.ping[i] = (unsigned short)peer_ping(net_owner(i));
    }
    net_send(-1, &m, sizeof m);
}

/* what another PC sent is shown on this one: plain letters only, and an end */
static void take_text(char* to, const char* from, int size) {
    int i;
    for (i = 0; i < size - 1 && from[i] != 0; i++) to[i] = from[i] >= 32 && from[i] < 127 ? from[i] : ' ';
    to[i] = 0;
}

/* nobody floods the others: `most` lines at once, then one more every `each` seconds */
static int may_talk(int slot, double most, double each) {
    double now = host_seconds();
    if (s_talk[slot].at == 0) s_talk[slot].left = most;
    else s_talk[slot].left += (now - s_talk[slot].at) / each;
    s_talk[slot].at = now;
    if (s_talk[slot].left > most) s_talk[slot].left = most;
    if (s_talk[slot].left < 1) return 0;
    s_talk[slot].left -= 1;
    return 1;
}

/* somebody's line, for the chat */
static void heard(int slot, const char* text, int own) {
    char t[CHAT_TEXT], who[16];
    take_text(t, text, sizeof t);
    if (t[0] == 0 || (!own && (online_muted(slot) || online_muted(net_owner(slot))))) return;   /* a friend beside a muted player is muted too */
    if (s_name[slot][0]) snprintf(who, sizeof who, "%s", s_name[slot]);
    else snprintf(who, sizeof who, "Player %d", slot + 1);
    chat_add(slot, who, t, own);
}

int online_say(int slot, const char* text) {
    MSay m;
    int me = net_guest() ? net_slot() : 0;
    if (!net_on() || me < 0 || text[0] == 0) return 0;
    /* the keyboard may be a friend's beside this PC's first player */
    if (slot < 0 || slot >= ONLINE_PLAYERS || net_remote(slot) || net_owner(slot) != me || !online_here(slot)) slot = me;
    if (!may_talk(me, 5, 1.0)) return 0;
    memset(&m, 0, sizeof m);
    m.h.kind = NET_K_SAY;
    m.h.slot = (unsigned char)slot;
    snprintf(m.text, sizeof m.text, "%s", text);
    net_send(net_guest() ? 0 : -1, &m, sizeof m);
    heard(slot, m.text, 1);
    return 1;
}

int online_ready(int slot) { return s_ready >> slot & 1; }
void online_set_ready(int on) {
    MReady m;
    int me = net_slot();
    if (!net_guest() || me <= 0) return;
    s_ready = on ? s_ready | 1 << me : s_ready & ~(1 << me);
    memset(&m, 0, sizeof m);
    m.h.kind = NET_K_READY;
    m.h.slot = (unsigned char)me;
    m.on = on != 0;
    net_send(0, &m, sizeof m);
}

void online_message(int peer, const void* data, int size) {
    const NetHead* h = (const NetHead*)data;
    int i;
    if (h->kind == NET_K_NAME && size >= (int)sizeof(MName) && !net_guest() && peer > 0 && peer < ONLINE_PLAYERS) {
        int first = s_name[peer][0] == 0;
        take_text(s_name[peer], ((const MName*)data)->name, sizeof s_name[peer]);
        if (s_name[peer][0] == 0) snprintf(s_name[peer], sizeof s_name[peer], "Player %d", peer + 1);
        if (first) net_note(6.0, s_started ? "%s connected and is choosing a hero" : "%s is in the lobby", s_name[peer]);
        s_party_due = 1;
    } else if (h->kind == NET_K_LOBBY && size >= (int)sizeof(MLobby) && net_guest()) {
        const MLobby* m = (const MLobby*)data;
        for (i = 1; i < ONLINE_PLAYERS; i++)   /* somebody new, before their hero is known */
            if (s_told && i != net_slot() && net_owner(i) != net_slot() && s_name[i][0] == 0 && m->name[i][0] != 0) {
                char who[16];
                take_text(who, m->name[i], sizeof who);
                net_note(6.0, m->started ? "%s connected and is choosing a hero" : "%s is in the lobby", who);
            }
        g_coop.revive = (m->rules & ON_RULE_REVIVE) != 0;   /* the host's rules, also when they change them */
        g_coop.shared_loot = (m->rules & ON_RULE_LOOT) != 0;
        g_coop.shared_xp = (m->rules & ON_RULE_XP) != 0;
        g_coop.veteran = (m->rules & ON_RULE_VETERAN) != 0;
        g_coop.hero_collision = (m->rules & ON_RULE_PASS) == 0;
        g_coop.multiplayer = m->rules & ON_RULE_HURT ? 2 : m->rules & ON_RULE_STUN ? 1 : 0;
        s_told = 1;
        s_started = m->started;
        s_max = m->max;
        s_here = m->here;
        s_friends = m->friends;
        s_ready = (m->ready & ~(1 << net_slot())) | (m->started ? 0 : s_ready & 1 << net_slot());   /* our own is on its way there */
        take_text(s_match, m->match, sizeof s_match);
        take_text(s_code, m->code, sizeof s_code);
        for (i = 0; i < ONLINE_PLAYERS; i++) {
            take_text(s_name[i], m->name[i], sizeof s_name[i]);
            s_ping[i] = m->ping[i];
        }
    } else if (h->kind == NET_K_SAY && size >= (int)sizeof(MSay)) {
        int from = net_guest() || (h->slot > 0 && h->slot < ONLINE_PLAYERS && net_owner(h->slot) == peer) ? h->slot : peer;
        if (from < 0 || from >= ONLINE_PLAYERS || (net_guest() && net_owner(from) == net_slot())) return;
        if (!net_guest()) {
            MSay m = *(const MSay*)data;
            if (!may_talk(peer, 40, 0.5)) return;   /* (many come together after a level has loaded) */
            m.h.slot = (unsigned char)from;
            for (i = 1; i < ONLINE_PLAYERS; i++)
                if (i != peer && net_connected(i)) net_send(i, &m, sizeof m);
        }
        heard(from, ((const MSay*)data)->text, 0);
    } else if (h->kind == NET_K_READY && size >= (int)sizeof(MReady) && !net_guest() && peer > 0 && peer < ONLINE_PLAYERS) {
        if (s_started) return;
        s_ready = ((const MReady*)data)->on ? s_ready | 1 << peer : s_ready & ~(1 << peer);
        host_log("online: player %d is %s\n", peer + 1, online_ready(peer) ? "ready" : "not ready");
        s_party_due = 1;
    }
}

void online_friend(int slot, int peer) {
    int i, n = 2;
    for (i = 1; i < slot; i++) n += online_beside(i) && net_owner(i) == peer;
    snprintf(s_name[slot], sizeof s_name[slot], "%.12s %d", s_name[peer][0] ? s_name[peer] : "Player", n);
    s_party_due = 1;
}

void online_peer(int peer, int here) {
    if (peer >= 0 && peer < ONLINE_PLAYERS) s_peer_ping[peer] = 0;
    if (!here) {
        s_name[peer][0] = 0;
        s_mute &= ~(1 << peer);
        s_ready &= ~(1 << peer);
        memset(&s_talk[peer], 0, sizeof s_talk[peer]);
    }
    s_party_due = 1;
}

void online_tick(void) {
    double now = host_seconds();
    int st = net_state();
    if (g_host.headless && g_coop_test_door && host_frame_number() == g_coop_test_door) online_set_open(0);
    if (g_host.headless && g_coop_test_open && host_frame_number() == g_coop_test_open) online_set_open(1);
    if (net_on() && !net_guest()) {   /* friends beside the host come and go */
        static int last;
        int i, now_here = active_players & ~1;
        for (i = 1; i < ONLINE_PLAYERS; i++) {
            if (net_owner(i) != 0) now_here &= ~(1 << i);
            else if ((now_here & ~last) >> i & 1) online_friend(i, 0);
            else if ((last & ~now_here) >> i & 1) s_name[i][0] = 0;
        }
        if (now_here != last) s_party_due = 1;
        last = now_here;
    }
    if (s_phase == ON_FINDING) {
        if (s_quick) quick_tick();
        else find_tick();
        st = net_state();
    }
    if (s_phase == ON_FAILED && s_quick_n > 0) {
        quick_next();
        st = net_state();
    }
    if (s_count_join && st == NET_JOINED) count_join(1);
    else if (s_count_join && st == NET_LOST) {
        if (net_no_answer()) count_join(0);
        s_count_join = 0;
    }
    if (st == NET_LOST && s_menu && s_phase == ON_OFF) {
        int password = net_needs_password();
        failed(net_problem(), password);
        lobby_drop(unregister());
        s_here = 0;
    }
    if (st == NET_HOSTING) {
        if (s_name[0][0] == 0) snprintf(s_name[0], sizeof s_name[0], "%s", g_online.player);
        register_tick();
        ping_tick(now);
        if (s_party_due || now - s_party_at > 2.0) {
            s_party_due = 0;
            s_party_at = now;
            send_party();
        }
    } else if (st == NET_JOINED && !s_named) {
        MName m;
        memset(&m, 0, sizeof m);
        m.h.kind = NET_K_NAME;
        m.h.slot = (unsigned char)net_slot();
        snprintf(m.name, sizeof m.name, "%s", g_online.player);
        net_send(0, &m, sizeof m);
        s_named = 1;
    } else if (st == NET_OFF || st == NET_JOINING) {
        s_named = 0;
    }
}
