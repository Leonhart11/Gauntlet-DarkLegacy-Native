/* Online play, the wire: UDP between a host and up to seven guests. Nothing here knows the game (net_game.c does).
 * A small thread sends, resends and confirms, so a long load on the game's side never drops the connection. */
#ifndef PORT_NET_H
#define PORT_NET_H
#ifdef __cplusplus
extern "C" {
#endif

#define NET_PORT 26777          /* used when no port is given */
#define NET_MAX_MESSAGE 16384   /* a reliable message; an unreliable one must fit a packet, NET_MAX_QUICK */
#define NET_MAX_QUICK 1150
#define NET_PEERS 8             /* peers are hero slots: 0 the host, 1-7 the guests */

enum { NET_OFF, NET_HOSTING, NET_JOINING, NET_JOINED, NET_LOST };

int net_host(int port);                   /* 1: listening */
int net_join(const char* address);        /* "name or IP[:port]"; 1: trying (net_state tells when it is in) */
void net_join_also(const char* address);  /* right after net_join: "a.b.c.d:port", tried in turn with the first */
void net_stop(void);
void net_this_pc_only(void);              /* tests: nothing outside this PC is listened to, so the firewall does not ask */
void net_simulate(int loss_percent, int delay_ms, int jitter_ms);   /* tests: a bad line, on everything sent */

int net_state(void);
int net_slot(void);                       /* this PC's slot: 0 for the host, the guest's once joined, else -1 */
int net_connected(int peer);
int net_ping(int peer);                   /* milliseconds there and back */
const char* net_problem(void);            /* why it was lost or refused */
void net_reserve(int slot, int taken);    /* host: a hero slot used on this PC is not given to a guest */
void net_kick(int peer);                  /* the match is over for them */
void net_remove(int peer);                /* ... and they can't come back this session */
void net_password(const char* password);  /* before net_host or net_join; NULL or "": none. Capitals and small letters are the same */
int net_needs_password(void);             /* the join was refused for want of the right password */
int net_no_answer(void);                  /* the join failed because nothing came back from the host */
void net_close_door(int closed);          /* host: nobody new comes in */
void net_alive(void);                     /* every frame: the wire falls silent when the game hangs for 30 s, so nobody waits for it */
void net_crashed(void);                   /* from the crash handler: the others hear at once that this game is over */

/* meeting through the lobby (online.c) */
int net_open(void);                       /* a socket for net_join, ahead of time, so that its public address can be told to the host */
void net_find_public(void);               /* asks a STUN server; the host's router door is kept open this way too */
int net_finding_public(void);
const char* net_public(void);             /* "a.b.c.d:port", "" when not known */
const char* net_home_address(void);       /* the same inside the home network */
int net_port(void);
void net_punch(const char* address);      /* host: opens our router, or this PC's firewall, for this joiner */

/* peer -1: everyone connected. Reliable messages arrive once and in order; quick ones may be lost or late */
void net_send(int peer, const void* data, int size);
void net_send_quick(int peer, const void* data, int size);
/* the next message for the game, 0 when there is none; quick ones come out before reliable ones */
int net_receive_quick(int* peer, void* data, int cap);
int net_peek(int* peer, void* data, int cap);      /* a reliable message stays until net_take */
void net_take(int peer);
int net_waiting(int peer);                /* reliable bytes not confirmed yet */

#ifdef __cplusplus
}
#endif
#endif
