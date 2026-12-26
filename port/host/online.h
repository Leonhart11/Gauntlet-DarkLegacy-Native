/* Online play, what comes before the game: hosting a match, the list of matches, joining one by its code or address, and
 * the lobby where players wait for the host. options.c draws the pages, net_game.c runs the game itself. The list and the
 * codes come from the shared lobby (lobby.c); the match goes straight between the players' PCs (net.c). */
#ifndef PORT_ONLINE_H
#define PORT_ONLINE_H
#ifdef __cplusplus
extern "C" {
#endif

#define ONLINE_PLAYERS 8

typedef struct OnlineSettings {      /* online.ini, [Online] */
    char player[13];                 /* Name: what the others see until this player's hero has joined */
    char match[25];                  /* Match */
    char password[13];               /* not kept */
    char address[41];                /* Address: the last code or address typed */
    int max;                         /* Players: 2-8 */
    int listed;                      /* Listed: 0: only players with the code find it */
    int open_port;                   /* OpenPort: 0: the router is not asked to open the port while hosting */
} OnlineSettings;
extern OnlineSettings g_online;
void online_settings_load(void);
void online_settings_save(void);

typedef struct OnlineMatch {
    char code[8], name[28], place[28];
    int players, max;
    int locked, playing;
    int ping;                        /* a guess from the distance; 0 not known */
    int same;                        /* it runs our version of the game: we can join */
    char version[12];
    unsigned char rules;             /* ON_RULE_ bits */
} OnlineMatch;

enum { ON_RULE_REVIVE = 1, ON_RULE_LOOT = 2, ON_RULE_XP = 4, ON_RULE_VETERAN = 8, ON_RULE_STUN = 16, ON_RULE_HURT = 32,
       ON_RULE_PASS = 64 /* no hero collision */ };
#define ONLINE_VERSION "9"

enum { ON_OFF, ON_FINDING, ON_CONNECTING, ON_LOBBY, ON_PLAYING, ON_FAILED };

int online_phase(void);
const char* online_problem(void);            /* ON_FAILED: why */
int online_needs_password(void);             /* ... and the right password would help */

int online_host(int wait);                   /* 1: friends wait in a lobby until online_start; 0: they come right into the game */
void online_start(void);
void online_join(const char* code_or_address, const char* password);
void online_quick(void);                     /* the best open match in the list; ON_FAILED when there is none */
void online_retry(const char* password);     /* the same match again */
void online_leave(void);                     /* out of the match; the host ends it for everybody */

void online_list_fetch(void);                /* asks for the list; it refreshes itself while online_list_state is called */
int online_list_state(void);                 /* 0 asking, 1 have it, 2 failed (online_list_problem) */
const char* online_list_problem(void);
int online_list_count(void);
const OnlineMatch* online_list(int index);

const char* online_match_name(void);
const char* online_code(void);               /* "ABC-DEF", "" when the lobby has none */
const char* online_code_problem(void);       /* host: why there is no code, "" while it is on its way */
int online_here(int slot);                   /* a player's PC is in this match */
int online_beside(int slot);                 /* ... as a friend beside the player whose PC it is */
void online_friend(int slot, int peer);       /* net_game.c, host: a friend beside this guest has the slot */
const char* online_name(int slot);           /* "" when not known */
int online_ping(int slot);
int online_max(void);
int online_open(void);                       /* host: new players may come in */
void online_set_open(int open);
void online_new_password(void);              /* host: g_online.password counts from now on; who is in stays in */
int online_muted(int slot);
void online_mute(int slot, int on);          /* on this PC only */
int online_say(int slot, const char* text);  /* a line to everybody in the match, from this hero of this PC; 0: too many at once */
int online_ready(int slot);                  /* in the waiting room: this player said they are ready */
void online_set_ready(int on);               /* a guest: this PC's player is, or not any more */
void online_copy_code(void);                 /* to the clipboard */
int online_paste(char* out, int size);       /* from it */
int online_from_menu(void);                  /* this session was started in the Online menu */

/* net_game.c */
void online_tick(void);                      /* every frame */
void online_message(int peer, const void* data, int size);
void online_peer(int peer, int here);        /* host: somebody connected or left */
void online_end(void);                       /* the game was quit */
void online_exit(void);                      /* the program ends */
void net_note(double seconds, const char* fmt, ...);
int net_place(char* out, int size);          /* where the host's party is, for the list; 1: a game is running */

#ifdef __cplusplus
}
#endif
#endif
