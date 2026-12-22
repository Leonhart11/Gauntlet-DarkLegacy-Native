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
#endif
