/* Opens the host's port in the home router (see upnp.h). Three steps: a question to the whole home network finds the router
 * (SSDP), its description names the service that opens ports, and that service gets the orders (SOAP over HTTP).
 * What the router answers is only searched for a few words, and only the PC that answered is talked to. */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "upnp.h"

#undef sprintf

void host_log(const char* fmt, ...);

#define FIND_MS 2000             /* the router has this long to answer the first question */
#define LOOK_MS 5000             /* the match list waits no longer than this for all of it */
#define TALK_MS 3000             /* one question over HTTP */
#define LEASE 3600               /* seconds; the router closes the port by itself after that, should the game crash */
#define ANSWER 65536
#define PORTS 8                  /* another PC in this home may host too: then the next port is taken */

enum { NONE, LOOKING, OPEN };

typedef struct Router {
    struct sockaddr_in at;
    char path[256];              /* of the service's orders */
    char service[96];
} Router;

static CRITICAL_SECTION s_turn;  /* one thread at a time: a new match waits until the old port is closed */
static int s_turn_made;
static HANDLE s_thread;
static volatile LONG s_wanted;   /* counts up with each open and close: a thread with an older number ends */
static volatile int s_state;
static DWORD s_since;
static int s_port;
static char s_home[24], s_address[24];

static int still(LONG me) {
    return s_wanted == me;
}

/* ---- HTTP ---- */
static int wait_for(SOCKET s, int writing, DWORD start) {
    int left = TALK_MS - (int)(GetTickCount() - start);
    fd_set set, bad;
    struct timeval t;
    if (left <= 0) {
        return 0;
    }
    FD_ZERO(&set);
    FD_SET(s, &set);
    bad = set;
    t.tv_sec = left / 1000;
    t.tv_usec = left % 1000 * 1000;
    return select((int)s + 1, writing ? NULL : &set, writing ? &set : NULL, &bad, &t) > 0 && FD_ISSET(s, &set);
}

/* where `word` is in text, capitals or not, before `end` (NULL: the text's end) */
static char* find(char* text, const char* word, const char* end) {
    size_t n = strlen(word), i;
    for (; *text != 0 && (end == NULL || text + n <= end); text++) {
        for (i = 0; i < n && (text[i] | 32) == (word[i] | 32); i++) {
        }
        if (i == n) {
            return text;
        }
    }
    return NULL;
}

/* some routers send their answer in pieces, each after its length */
static void join_pieces(char* body) {
    char *from = body, *to = body, *end = body + strlen(body);
    for (;;) {
        char* line = strstr(from, "\r\n");
        unsigned long n = strtoul(from, NULL, 16);
        if (line == NULL || n == 0 || n > (unsigned long)(end - line - 2)) {
            break;
        }
        memmove(to, line + 2, n);
        to += n;
        from = line + 2 + n;
        if (from + 2 > end) {
            break;
        }
        from += 2;
    }
    *to = 0;
}

/* sends a question; the HTTP status, 0 when nothing came. `out` (ANSWER bytes) gets the answer without its head */
static int ask(const struct sockaddr_in* to, const char* question, char* out) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    DWORD start = GetTickCount();
    u_long one = 1;
    int n = (int)strlen(question), sent = 0, got = 0, status = 0;
    char* body = NULL;
    out[0] = 0;
    if (s == INVALID_SOCKET) {
        return 0;
    }
    ioctlsocket(s, FIONBIO, &one);
    connect(s, (const struct sockaddr*)to, sizeof(*to));
    while (sent < n && wait_for(s, 1, start)) {
        int k = send(s, question + sent, n - sent, 0);
        if (k <= 0) {
            break;
        }
        sent += k;
    }
    while (sent == n && got < ANSWER - 1 && wait_for(s, 0, start)) {
        int k = recv(s, out + got, ANSWER - 1 - got, 0);
        char* length;
        if (k <= 0) {
            break;
        }
        got += k;
        out[got] = 0;
        body = strstr(out, "\r\n\r\n");
        if (body == NULL) {
            continue;
        }
        body += 4;
        length = find(out, "\r\ncontent-length:", body);
        if (length != NULL && out + got - body >= atoi(length + 17)) {
            break;               /* it is all here; not every router hangs up */
        }
        if (find(out, "\r\ntransfer-encoding: chunked", body) != NULL && strstr(body, "\r\n0\r\n\r\n") != NULL) {
            break;
        }
    }
    closesocket(s);
    if (body == NULL || sscanf(out, "HTTP/%*d.%*d %d", &status) != 1) {
        out[0] = 0;
        return 0;
    }
    if (find(out, "\r\ntransfer-encoding: chunked", body) != NULL) {
        join_pieces(body);
    }
    memmove(out, body, strlen(body) + 1);
    return status;
}

/* what stands between <name> and the next <; `end` as in find */
static int element(char* text, const char* name, const char* end, char* out, int size) {
    char tag[48], *p;
    int n = 0;
    snprintf(tag, sizeof(tag), "<%s>", name);
    p = find(text, tag, end);
    out[0] = 0;
    if (p == NULL) {
        return 0;
    }
    for (p += strlen(tag); *p == ' ' || *p == '\r' || *p == '\n' || *p == '\t'; p++) {
    }
    while (*p > ' ' && *p != '<' && *p != '"' && n < size - 1) {
        out[n++] = *p++;
    }
    out[n] = 0;
    return n > 0;
}

/* ---- the router's orders ---- */
/* 200, or the router's own error number (718: somebody else has the port, 725: it wants no time limit), 0: no answer */
static int order(const Router* r, const char* what, const char* with, char* out) {
    char body[1200], question[2000], code[16];
    int status;
    snprintf(body, sizeof(body), "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
             "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>\r\n",
             what, r->service, with, what);
    snprintf(question, sizeof(question), "POST %s HTTP/1.1\r\nHost: %s:%d\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nContent-Length: %d\r\n"
             "SOAPAction: \"%s#%s\"\r\nConnection: close\r\n\r\n%s",
             r->path, inet_ntoa(r->at.sin_addr), ntohs(r->at.sin_port), (int)strlen(body), r->service, what, body);
    status = ask(&r->at, question, out);
    if (status != 200 && element(out, "errorCode", NULL, code, sizeof(code))) {
        return atoi(code);
    }
    return status;
}

static int add(const Router* r, int outside, int port, const char* home, int lease, char* out) {
    char with[600];
    snprintf(with, sizeof(with), "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>"
             "<NewInternalPort>%d</NewInternalPort><NewInternalClient>%s</NewInternalClient><NewEnabled>1</NewEnabled>"
             "<NewPortMappingDescription>Gauntlet Dark Legacy</NewPortMappingDescription><NewLeaseDuration>%d</NewLeaseDuration>",
             outside, port, home, lease);
    return order(r, "AddPortMapping", with, out);
}

static void which(int outside, char* with, int size) {
    snprintf(with, size, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>", outside);
}

/* opens a port on the outside; which one, 0: the router refuses. Some routers let one PC take another's port away, so the
 * router is asked first whose it is */
static int open_port(const Router* r, int port, const char* home, int* lease, char* out) {
    char with[200], who[32];
    int i, said = 0;
    for (i = 0; i < PORTS; i++) {
        which(port + i, with, sizeof(with));
        if (order(r, "GetSpecificPortMappingEntry", with, out) == 200 && element(out, "NewInternalClient", NULL, who, sizeof(who)) && strcmp(who, home) != 0) {
            continue;
        }
        said = add(r, port + i, port, home, *lease, out);
        if (said == 725) {
            *lease = 0;
            said = add(r, port + i, port, home, 0, out);
        }
        if (said == 200) {
            return port + i;
        }
        if (said != 718) {
            break;
        }
    }
    host_log("online: the router did not open a port (%d)\n", said);
    return 0;
}

/* the router's description: every service that may open ports, until one does */
static int try_router(Router* r, const char* page, int port, const char* home, int* lease, char* ip, int ip_size) {
    char* text = (char*)malloc(ANSWER);
    char* out = (char*)malloc(ANSWER);
    char question[400], *p, *end;
    int outside = 0;
    if (text == NULL || out == NULL) {
        free(text);
        free(out);
        return 0;
    }
    snprintf(question, sizeof(question), "GET %s HTTP/1.1\r\nHost: %s:%d\r\nConnection: close\r\n\r\n", page, inet_ntoa(r->at.sin_addr), ntohs(r->at.sin_port));
    if (ask(&r->at, question, text) == 200) {
        for (p = text; outside == 0 && (p = find(p, "<service>", NULL)) != NULL; p = end) {
            char url[256];
            const char* path = url;
            end = find(p, "</service>", NULL);
            if (end == NULL) {
                break;
            }
            if (!element(p, "serviceType", end, r->service, sizeof(r->service)) || !element(p, "controlURL", end, url, sizeof(url)) ||
                (strstr(r->service, ":WANIPConnection:") == NULL && strstr(r->service, ":WANPPPConnection:") == NULL)) {
                continue;
            }
            if (!strncmp(url, "http://", 7)) {      /* only its path: the PC that answered stays the one we talk to */
                path = strchr(url + 7, '/');
                path = path != NULL ? path : "/";
            }
            snprintf(r->path, sizeof(r->path), "%s%s", path[0] == '/' ? "" : "/", path);
            outside = open_port(r, port, home, lease, out);
            if (outside != 0 && (order(r, "GetExternalIPAddress", "", out) != 200 || !element(out, "NewExternalIPAddress", NULL, ip, ip_size))) {
                ip[0] = 0;
            }
        }
    }
    free(text);
    free(out);
    return outside;
}

/* ---- finding it ---- */
static int look(LONG me, Router* r, int port, const char* home, int* lease, char* ip, int ip_size) {
    static const char* const kind[2] = {"1", "2"};
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in a;
    DWORD start = GetTickCount();
    unsigned long tried[4];
    int i, asked = 0, ntried = 0, outside = 0;
    if (s == INVALID_SOCKET) {
        return 0;
    }
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = inet_addr(home);      /* the network that leads to the internet, not a virtual one */
    bind(s, (struct sockaddr*)&a, sizeof(a));
    setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (const char*)&a.sin_addr, sizeof(a.sin_addr));
    a.sin_addr.s_addr = inet_addr("239.255.255.250");
    a.sin_port = htons(1900);
    while (outside == 0 && ntried < 4 && still(me) && GetTickCount() - start < FIND_MS) {
        char b[1500], *p, page[256];
        struct sockaddr_in from;
        socklen_t len = sizeof(from);
        struct timeval t = {0, 100000};
        fd_set set;
        int n, web = 0;
        if (asked < 2 && GetTickCount() - start >= (DWORD)asked * 600) {
            for (i = 0; i < 2; i++) {
                snprintf(b, sizeof(b), "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\n"
                         "ST: urn:schemas-upnp-org:device:InternetGatewayDevice:%s\r\n\r\n", kind[i]);
                sendto(s, b, (int)strlen(b), 0, (struct sockaddr*)&a, sizeof(a));
            }
            asked++;
        }
        FD_ZERO(&set);
        FD_SET(s, &set);
        if (select((int)s + 1, &set, NULL, NULL, &t) <= 0) {
            continue;
        }
        n = recvfrom(s, b, sizeof(b) - 1, 0, (struct sockaddr*)&from, &len);
        if (n <= 0) {
            continue;
        }
        b[n] = 0;
        for (i = 0; i < ntried && tried[i] != from.sin_addr.s_addr; i++) {
        }
        p = find(b, "\nlocation:", NULL);
        if (i < ntried || p == NULL || find(b, "InternetGatewayDevice", NULL) == NULL) {
            continue;
        }
        for (p += 10; *p == ' '; p++) {
        }
        if (sscanf(p, "http://%*[0-9.]:%d%255[^ \r\n]", &web, page) != 2) {
            web = 80;
            if (sscanf(p, "http://%*[0-9.]%255[^ \r\n]", page) != 1) {
                continue;
            }
        }
        if (web < 1 || web > 65535 || page[0] != '/') {
            continue;
        }
        tried[ntried++] = from.sin_addr.s_addr;
        r->at = from;
        r->at.sin_port = htons((u_short)web);
        outside = try_router(r, page, port, home, lease, ip, ip_size);
    }
    closesocket(s);
    if (outside == 0 && still(me)) {
        host_log("online: %s\n", ntried == 0 ? "no router here opens ports by itself" : "the port could not be opened in the router");
    }
    return outside;
}

static DWORD WINAPI worker(LPVOID arg) {
    LONG me = (LONG)(intptr_t)arg;
    Router r;
    char home[24], ip[24] = "", with[200];
    int port, outside = 0, lease = LEASE;
    EnterCriticalSection(&s_turn);
    memset(&r, 0, sizeof(r));
    strcpy(home, s_home);
    port = s_port;
    if (still(me)) {
        outside = look(me, &r, port, home, &lease, ip, sizeof(ip));
    }
    if (still(me)) {
        if (outside != 0 && ip[0] != 0) {
            snprintf(s_address, sizeof(s_address), "%.15s:%d", ip, outside);
        }
        s_state = outside != 0 ? OPEN : NONE;
    }
    if (outside != 0) {
        char* out = (char*)malloc(ANSWER);
        DWORD at = GetTickCount();
        host_log("online: the router opened port %d\n", outside);
        while (still(me)) {
            Sleep(100);
            if (lease != 0 && out != NULL && GetTickCount() - at > lease * 500u) {      /* half its time is over */
                at = GetTickCount();
                add(&r, outside, port, home, lease, out);
            }
        }
        if (out != NULL) {
            which(outside, with, sizeof(with));
            host_log("online: the router closed port %d (%d)\n", outside, order(&r, "DeletePortMapping", with, out));
        }
        free(out);
    }
    LeaveCriticalSection(&s_turn);
    return 0;
}

void upnp_open(int port, const char* home) {
    upnp_close(0);
    if (home[0] == 0) {
        return;
    }
    if (!s_turn_made) {
        InitializeCriticalSection(&s_turn);
        s_turn_made = 1;
    }
    snprintf(s_home, sizeof(s_home), "%.*s", (int)strcspn(home, ":"), home);
    s_port = port;
    s_address[0] = 0;
    s_since = GetTickCount();
    s_state = LOOKING;
    if (s_thread != NULL) {
        CloseHandle(s_thread);
    }
    s_thread = CreateThread(NULL, 0, worker, (LPVOID)(intptr_t)InterlockedIncrement(&s_wanted), 0, NULL);
    if (s_thread == NULL) {
        s_state = NONE;
    }
}

void upnp_close(int wait_ms) {
    InterlockedIncrement(&s_wanted);
    s_state = NONE;
    if (s_thread != NULL && wait_ms > 0) {
        WaitForSingleObject(s_thread, wait_ms);
    }
}

int upnp_looking(void) {
    return s_state == LOOKING && GetTickCount() - s_since < LOOK_MS;
}

int upnp_address(char* out, int size) {
    if (s_state != OPEN || s_address[0] == 0) {
        return 0;
    }
    snprintf(out, size, "%s", s_address);
    return 1;
}
