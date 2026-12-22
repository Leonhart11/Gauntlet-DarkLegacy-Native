/* Recomp online lobby client (recomp-online/client; copy it into a game unchanged): HTTP(S) requests to the lobby, each on
 * its own thread (see lobby.h). Windows: WinHTTP, which comes with Windows (link -lwinhttp). Elsewhere: the curl program.
 * The lobby only ever gets what the game sends: its game id, match name, players, a short info text, build, edition and
 * the public address the players connect to.
 * Each game supplies lobby_game.h beside this file:
 *   #define LOBBY_GAME "mohf"                  the game's id in the lobby's games.js
 *   #define LOBBY_DEFAULT "https://..."         the lobby players use ("" = none)
 *   #define LOBBY_AGENT "MOHF-Native"           (optional) the User-Agent
 *   #define LOBBY_URL_GAME() my_lobby_url()      (optional) the game's own setting, e.g. from its ini; NULL or "" = none
 * RECOMP_LOBBY in the environment overrides both (tests). */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif
#else
#include <pthread.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lobby.h"
#include "lobby_game.h"

#ifndef LOBBY_GAME
#error "lobby_game.h must define LOBBY_GAME"
#endif
#ifndef LOBBY_DEFAULT
#define LOBBY_DEFAULT ""
#endif
#ifndef LOBBY_AGENT
#define LOBBY_AGENT "Recomp"
#endif
#define CAP 16384                                   /* the longest answer read */

struct LobbyReq { volatile int done, refs; int status; char method[8], url[400]; char *body; char text[CAP]; };

const char *lobby_url(void)
{
    static char u[300]; static int got;
    if (got) return u;
    got = 1; const char *e = getenv("RECOMP_LOBBY"), *g = NULL;
#ifdef LOBBY_URL_GAME
    g = LOBBY_URL_GAME();
#endif
    snprintf(u, sizeof u, "%s", e && e[0] ? e : g && g[0] ? g : LOBBY_DEFAULT);
    size_t n = strlen(u); while (n && (u[n - 1] == '/' || u[n - 1] == ' ')) u[--n] = 0;
    if (strncmp(u, "https://", 8) && strncmp(u, "http://", 7)) u[0] = 0;
    return u;
}
static void release(LobbyReq *r) { if (__atomic_sub_fetch(&r->refs, 1, __ATOMIC_ACQ_REL) == 0) { free(r->body); free(r); } }

#ifdef _WIN32
static void run(LobbyReq *r)
{
    wchar_t wurl[400], host[256], path[400]; MultiByteToWideChar(CP_UTF8, 0, r->url, -1, wurl, 400);
    URL_COMPONENTS c; memset(&c, 0, sizeof c); c.dwStructSize = sizeof c;
    c.lpszHostName = host; c.dwHostNameLength = 256; c.lpszUrlPath = path; c.dwUrlPathLength = 400;
    if (!WinHttpCrackUrl(wurl, 0, 0, &c)) return;
    wchar_t ua[64]; MultiByteToWideChar(CP_UTF8, 0, LOBBY_AGENT, -1, ua, 64);
    HINTERNET s = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) s = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);   /* (before Windows 8.1) */
    if (!s) return;
    WinHttpSetTimeouts(s, 5000, 5000, 5000, 6000);
    HINTERNET k = WinHttpConnect(s, host, c.nPort, 0), q = NULL;
    wchar_t m[8]; MultiByteToWideChar(CP_UTF8, 0, r->method, -1, m, 8);
    if (k) q = WinHttpOpenRequest(k, m, path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    DWORD bl = r->body ? (DWORD)strlen(r->body) : 0;
    const wchar_t *hd = L"Content-Type: application/x-www-form-urlencoded\r\n";
    if (q && WinHttpSendRequest(q, bl ? hd : WINHTTP_NO_ADDITIONAL_HEADERS, bl ? (DWORD)-1L : 0, bl ? r->body : WINHTTP_NO_REQUEST_DATA, bl, bl, 0) && WinHttpReceiveResponse(q, NULL)) {
        DWORD st = 0, sl = sizeof st, got, n = 0;
        WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &sl, WINHTTP_NO_HEADER_INDEX);
        while (n < CAP - 1 && WinHttpReadData(q, r->text + n, CAP - 1 - n, &got) && got) n += got;
        r->text[n] = 0; r->status = (int)st;
    }
    if (q) WinHttpCloseHandle(q); if (k) WinHttpCloseHandle(k); WinHttpCloseHandle(s);
}
static DWORD WINAPI thread(LPVOID p) { LobbyReq *r = p; run(r); __atomic_store_n(&r->done, 1, __ATOMIC_RELEASE); release(r); return 0; }
static int spawn(LobbyReq *r) { HANDLE h = CreateThread(NULL, 0, thread, r, 0, NULL); if (!h) return 0; CloseHandle(h); return 1; }
#else
static void run(LobbyReq *r)                        /* curl -s -m 6 -w '\n%{http_code}' [-X POST --data-binary body] url */
{
    int fd[2]; if (pipe(fd)) return;
    char *av[16]; int n = 0; av[n++] = "curl"; av[n++] = "-s"; av[n++] = "-m"; av[n++] = "6"; av[n++] = "-w"; av[n++] = "\n%{http_code}";
    if (r->body) { av[n++] = "--data-binary"; av[n++] = r->body; }
    av[n++] = r->url; av[n] = NULL;
    posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, fd[1], 1); posix_spawn_file_actions_addclose(&fa, fd[0]);
    pid_t pid; int ok = posix_spawnp(&pid, "curl", &fa, NULL, av, environ) == 0; posix_spawn_file_actions_destroy(&fa); close(fd[1]);
    size_t k = 0; ssize_t g; while (ok && k < CAP - 1 && (g = read(fd[0], r->text + k, CAP - 1 - k)) > 0) k += (size_t)g;
    close(fd[0]); r->text[k] = 0; if (ok) waitpid(pid, NULL, 0);
    char *nl = strrchr(r->text, '\n'); if (nl) { r->status = atoi(nl + 1); nl[1] = 0; if (r->status == 0) r->text[0] = 0; }
}
static void *thread(void *p) { LobbyReq *r = p; run(r); __atomic_store_n(&r->done, 1, __ATOMIC_RELEASE); release(r); return NULL; }
static int spawn(LobbyReq *r) { pthread_t t; if (pthread_create(&t, NULL, thread, r)) return 0; pthread_detach(t); return 1; }
#endif

LobbyReq *lobby_send(const char *method, const char *path, const char *body)
{
    const char *u = lobby_url(); if (!u[0]) return NULL;
    LobbyReq *r = calloc(1, sizeof *r); if (!r) return NULL;
    snprintf(r->method, sizeof r->method, "%s", method);
    int post = !strcmp(method, "POST");                /* the game's id: in the body of a POST, else in the query */
    snprintf(r->url, sizeof r->url, "%s%s%s", u, path, post ? "" : strchr(path, '?') ? "&game=" LOBBY_GAME : "?game=" LOBBY_GAME);
    if (post) { size_t n = (body ? strlen(body) : 0) + 64; r->body = malloc(n); if (r->body) snprintf(r->body, n, "game=%s%s%s", LOBBY_GAME, body && body[0] && body[0] != '&' ? "&" : "", body ? body : ""); }
    r->refs = 2;
    if (!spawn(r)) { r->done = 1; r->refs = 1; }
    return r;
}
int lobby_check(LobbyReq *r) { return !r || __atomic_load_n(&r->done, __ATOMIC_ACQUIRE); }
int lobby_status(LobbyReq *r) { return r && lobby_check(r) ? r->status : 0; }
const char *lobby_text(LobbyReq *r) { return r && lobby_check(r) ? r->text : ""; }
void lobby_drop(LobbyReq *r) { if (r) release(r); }

static const char *line_of(const char *t, const char *key)
{
    size_t k = strlen(key);
    for (const char *p = t; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL)
        if (!strncmp(p, key, k) && p[k] == '=') return p;
    return NULL;
}
static void copy_val(const char *p, size_t k, char *out, int cap)
{
    p += k + 1; int n = 0;
    while (*p && *p != '\n' && *p != '\r' && n < cap - 1) { unsigned char c = (unsigned char)*p++; out[n++] = (char)(c == '\t' || (c >= 32 && c < 127) ? c : '?'); }
    out[n] = 0;
}
int lobby_get(const char *t, const char *key, char *out, int cap)
{
    const char *p = line_of(t, key); if (!p) { if (cap) out[0] = 0; return 0; }
    copy_val(p, strlen(key), out, cap); return 1;
}
const char *lobby_next(const char *t, const char *key, char *out, int cap)
{
    const char *p = line_of(t, key); if (!p) return NULL;
    copy_val(p, strlen(key), out, cap); const char *e = strchr(p, '\n'); return e ? e + 1 : p + strlen(p);
}
void lobby_enc(char *o, int cap, const char *key, const char *v)
{
    size_t n = strlen(o); static const char hx[] = "0123456789ABCDEF";
    n += (size_t)snprintf(o + n, n < (size_t)cap ? (size_t)cap - n : 0, "&%s=", key);
    for (; *v && n + 4 < (size_t)cap; v++) {
        unsigned char c = (unsigned char)*v;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') o[n++] = (char)c;
        else { o[n++] = '%'; o[n++] = hx[c >> 4]; o[n++] = hx[c & 15]; }
    }
    if (n < (size_t)cap) o[n] = 0;
}
