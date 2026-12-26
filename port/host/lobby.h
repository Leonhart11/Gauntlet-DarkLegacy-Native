/* Recomp online lobby client (lobby.c): the list of open matches on the internet, kept by the recomp-online lobby service.
 * Requests run on their own thread, so the menu never waits for the network. Answers are "key=value" lines; the game's id
 * (lobby_game.h) goes with every request by itself. */
#ifndef RECOMP_LOBBY_H
#define RECOMP_LOBBY_H
typedef struct LobbyReq LobbyReq;
const char *lobby_url(void);                                /* "" when no lobby is set (RECOMP_LOBBY, the game's own setting, else LOBBY_DEFAULT) */
LobbyReq *lobby_send(const char *method, const char *path, const char *body);   /* NULL: no lobby */
int lobby_check(LobbyReq *r);                               /* 0 still waiting; 1 done */
int lobby_status(LobbyReq *r);                              /* the HTTP status; 0 when the lobby could not be reached */
const char *lobby_text(LobbyReq *r);                        /* the answer */
void lobby_drop(LobbyReq *r);                               /* done with it (a request still running finishes by itself) */
int lobby_get(const char *text, const char *key, char *out, int cap);          /* the first "key=" line's value; 0: none */
const char *lobby_next(const char *text, const char *key, char *out, int cap); /* the "key=" lines in turn: lobby_next(t, k, ...) then lobby_next(<what it returned>, ...); NULL at the end */
void lobby_enc(char *o, int cap, const char *key, const char *val);            /* appends "&key=val", url-encoded */
/* a host's live connection (a WebSocket): the lobby tells of a joiner at once, and the host only speaks when something
 * changed, so a waiting match costs the lobby almost nothing. path as for lobby_send. NULL: not possible here (no lobby, or
 * not Windows): use heartbeats. It pings by itself; after LOBBY_LIVE_ENDED use heartbeats and try again later. */
typedef struct LobbyLive LobbyLive;
enum { LOBBY_LIVE_OPENING, LOBBY_LIVE_OPEN, LOBBY_LIVE_ENDED };
LobbyLive *lobby_live_open(const char *path);
int lobby_live_state(LobbyLive *l);
void lobby_live_send(LobbyLive *l, const char *body);       /* the newest replaces one that has not gone out yet */
int lobby_live_read(LobbyLive *l, char *out, int cap);      /* the next line the lobby sent ("key=value"); 0: none */
void lobby_live_close(LobbyLive *l);                        /* done with it; never waits */
/* the pings come from a thread of their own, so without these two a game that hangs, or stands at its error message, would
 * stay in the list. They only set a value: safe anywhere, also in a crash handler. Heartbeats need neither. */
void lobby_alive(void);                                     /* call it every frame; once called, 30 s without it end the live connection */
void lobby_crashed(void);                                   /* the game is over: ends the live connection within a second */
#endif
