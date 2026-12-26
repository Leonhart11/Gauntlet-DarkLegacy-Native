/* Online play, the wire (see net.h). Every packet carries what has arrived so far, so any packet confirms. */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "net.h"
#include "stun.h"

static int s_local_only;

#undef rand      /* pc_prelude.h: the game has its own */
#undef sprintf

void host_log(const char* fmt, ...);

#define MAGIC 0x394C4447u        /* "GDL9": change it when the messages change, so different versions refuse each other */
#define PACKET 1280
#define CHUNK 1000               /* reliable messages travel in pieces of this size */
#define WINDOW 64                /* pieces under way */
#define TIMEOUT_MS 15000
#define STALL_MS 30000           /* no frame for this long: the game hangs */
#define KEEPALIVE_MS 100
#define HELLO_MS 400
#define TURN_MS 3000             /* a host with two addresses: each is tried this long, in turn */
#define JOIN_MS 20000            /* long enough for a host behind a router to hear of us from the lobby and open up */
#define STUN_MS 20000            /* asked again this often: it also keeps the router's door open */
#define PUNCHES 8
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

enum { P_HELLO = 1, P_WELCOME, P_REFUSE, P_DATA, P_BYE, P_PUNCH };
enum { WHY_FULL = 1, WHY_VERSION, WHY_PASSWORD, WHY_KICKED, WHY_CLOSED, WHY_CRASHED };   /* a refusal's or goodbye's slot */
enum { R_QUICK = 1, R_PIECE };

#pragma pack(push, 1)
typedef struct Header {
    unsigned int magic, token;
    unsigned char type, slot;
    unsigned short next;         /* the reliable piece expected next */
    unsigned short sent, echo;   /* clocks for the ping */
    unsigned short held;         /* how long the echoed clock was kept */
} Header;
typedef struct Record {
    unsigned char kind, last;    /* last: the message ends with this piece */
    unsigned short seq, size;
} Record;
#pragma pack(pop)

typedef struct Piece {
    struct Piece* next;
    unsigned short seq, size;
    unsigned char last;
    DWORD sent;                  /* 0: not yet */
    unsigned char data[CHUNK];
} Piece;

typedef struct Message {
    struct Message* next;
    int size;
    unsigned char* data;
} Message;

typedef struct Peer {
    int on;
    struct sockaddr_in addr;
    unsigned int token;
    unsigned int pc;             /* 0: a version that does not say */
    DWORD heard, spoke;
    unsigned short their_clock;
    DWORD their_clock_at;
    int ping;
    int ack_due;
    Piece *out, **out_end;       /* waiting or not confirmed */
    int out_bytes;
    unsigned short out_seq, in_seq;
    Piece* early[WINDOW];        /* pieces that came before one that is missing */
    unsigned char* build;
    int build_size;
    Message *in, **in_end;
} Peer;

typedef struct Quick {
    int peer, size;
    unsigned char data[NET_MAX_QUICK];
} Quick;

typedef struct Late {            /* the simulated bad line */
    struct Late* next;
    DWORD due;
    struct sockaddr_in to;
    int size;
    unsigned char data[PACKET];
} Late;

static CRITICAL_SECTION s_lock;
static int s_lock_made;
static SOCKET s_sock = INVALID_SOCKET;
static HANDLE s_thread;
static volatile int s_running;
static volatile int s_state = NET_OFF;
static int s_slot = -1;
static char s_problem[96];
static Peer s_peer[NET_PEERS];
static int s_reserved[NET_PEERS];
#define QUICK_RING 256
static Quick s_quick[QUICK_RING];
static int s_quick_r, s_quick_w;
static int s_loss, s_delay, s_jitter;
static Late* s_late;
static unsigned int s_token;
static DWORD s_join_start, s_hello_at;
static struct sockaddr_in s_join_to[2];      /* the host's addresses: in our home, and on the internet */
static int s_join_n;
static unsigned int s_pc;        /* tells this PC from the others in the same home, who share a public address */
static char s_password[24];
static int s_need_password;      /* the refusal was about the password */
static int s_no_answer;          /* nothing came back from the host */
static int s_closed;             /* host: nobody new comes in */
static struct { unsigned long ip; unsigned int pc; } s_banned[16];   /* host: removed players, for this session */
static int s_nbanned;
static struct { struct sockaddr_in to; DWORD until, at; } s_punch[PUNCHES];   /* host: joiners whose packets our router may still drop */
static int s_punch_next;
static struct sockaddr_in s_stun;    /* the server that tells our public address */
static volatile int s_stun_on;       /* 0 off, 1 its name is being looked up, 2 asking, 3 answered */
static unsigned char s_stun_id[12];
static DWORD s_stun_at, s_stun_start;
static char s_public[24];
static int s_port;

static void kick(int peer, int why);

/* The wire has its own thread, which would go on answering for a game that hangs or stands at its error message, and the
 * others would wait for it forever. A game that hangs falls silent instead (they notice after TIMEOUT_MS), and one that
 * crashed says goodbye. Both only set a value: net_crashed is called from the crash handler. */
static volatile DWORD s_frame_at;
static volatile int s_crashed;

void net_alive(void) {
    DWORD t = timeGetTime();
    s_frame_at = t != 0 ? t : 1;
}

void net_crashed(void) {
    s_crashed = 1;
}

static int stalled(void) {
    DWORD a = s_frame_at;
    return a != 0 && (int)(timeGetTime() - a) > STALL_MS;
}

static DWORD now_ms(void) {
    DWORD t = timeGetTime();
    return t != 0 ? t : 1;
}

static void raw_send(const struct sockaddr_in* to, const void* data, int size) {
    if (s_loss > 0 || s_delay > 0) {
        Late* l;
        if (rand() % 100 < s_loss || (l = (Late*)malloc(sizeof(Late))) == NULL) {
            return;
        }
        l->due = now_ms() + s_delay + (s_jitter > 0 ? rand() % s_jitter : 0);
        l->to = *to;
        l->size = size;
        memcpy(l->data, data, size);
        l->next = s_late;
        s_late = l;
        return;
    }
    sendto(s_sock, (const char*)data, size, 0, (const struct sockaddr*)to, sizeof(*to));
}

static void send_late(DWORD t) {
    Late** p = &s_late;
    while (*p != NULL) {
        Late* l = *p;
        if ((int)(t - l->due) >= 0) {
            sendto(s_sock, (const char*)l->data, l->size, 0, (const struct sockaddr*)&l->to, sizeof(l->to));
            *p = l->next;
            free(l);
        } else {
            p = &l->next;
        }
    }
}

static void put_header(Header* h, int type, const Peer* p, unsigned int token) {
    DWORD t = now_ms();
    memset(h, 0, sizeof(*h));
    h->magic = MAGIC;
    h->token = token;
    h->type = (unsigned char)type;
    if (p != NULL) {
        h->slot = (unsigned char)(p - s_peer);
        h->next = p->in_seq;
        h->echo = p->their_clock;
        h->held = (unsigned short)(t - p->their_clock_at);
    }
    h->sent = (unsigned short)t;
}

static void peer_clear(Peer* p) {
    int i;
    while (p->out != NULL) {
        Piece* n = p->out->next;
        free(p->out);
        p->out = n;
    }
    while (p->in != NULL) {
        Message* n = p->in->next;
        free(p->in->data);
        free(p->in);
        p->in = n;
    }
    for (i = 0; i < WINDOW; i++) {
        free(p->early[i]);
    }
    free(p->build);
    memset(p, 0, sizeof(*p));
    p->out_end = &p->out;
    p->in_end = &p->in;
}

/* sends one packet: `quick` (may be NULL), then the reliable pieces that are new or overdue */
static int send_packet(Peer* p, const void* quick, int size) {
    unsigned char buf[PACKET];
    DWORD t = now_ms();
    DWORD again = (DWORD)(p->ping > 0 ? p->ping + p->ping / 2 + 30 : 200);
    int at = sizeof(Header), n = 0, more = 0;
    Piece* q;
    put_header((Header*)buf, P_DATA, p, p->token);
    if (quick != NULL) {
        Record r = {R_QUICK, 1, 0, (unsigned short)size};
        memcpy(buf + at, &r, sizeof(r));
        memcpy(buf + at + sizeof(r), quick, size);
        at += (int)sizeof(r) + size;
    }
    for (q = p->out; q != NULL && n < WINDOW; q = q->next, n++) {
        Record r = {R_PIECE, q->last, q->seq, q->size};
        if (q->sent != 0 && t - q->sent < again) {
            continue;
        }
        if (at + (int)sizeof(r) + q->size > PACKET) {
            more = 1;
            break;
        }
        memcpy(buf + at, &r, sizeof(r));
        memcpy(buf + at + sizeof(r), q->data, q->size);
        at += (int)sizeof(r) + q->size;
        q->sent = t;
    }
    raw_send(&p->addr, buf, at);
    p->spoke = t;
    p->ack_due = 0;
    return more;
}

static int piece_due(const Peer* p, DWORD t) {
    DWORD again = (DWORD)(p->ping > 0 ? p->ping + p->ping / 2 + 30 : 200);
    const Piece* q;
    int n = 0;
    for (q = p->out; q != NULL && n < WINDOW; q = q->next, n++) {
        if (q->sent == 0 || t - q->sent >= again) {
            return 1;
        }
    }
    return 0;
}

static void take_piece(Peer* p, Piece* piece) {
    p->in_seq++;
    p->build = (unsigned char*)realloc(p->build, p->build_size + piece->size + 1);
    memcpy(p->build + p->build_size, piece->data, piece->size);
    p->build_size += piece->size;
    if (piece->last || p->build_size > NET_MAX_MESSAGE) {
        Message* m = (Message*)calloc(1, sizeof(Message));
        m->data = p->build;
        m->size = p->build_size;
        *p->in_end = m;
        p->in_end = &m->next;
        p->build = NULL;
        p->build_size = 0;
    }
    free(piece);
}

static void read_records(Peer* p, const unsigned char* d, int size) {
    while (size >= (int)sizeof(Record)) {
        Record r;
        memcpy(&r, d, sizeof(r));
        d += sizeof(r);
        size -= sizeof(r);
        if (r.size > size) {
            return;
        }
        if (r.kind == R_QUICK && r.size <= NET_MAX_QUICK) {
            Quick* q = &s_quick[s_quick_w % QUICK_RING];
            q->peer = (int)(p - s_peer);
            q->size = r.size;
            memcpy(q->data, d, r.size);
            s_quick_w++;
            if (s_quick_w - s_quick_r > QUICK_RING) {
                s_quick_r = s_quick_w - QUICK_RING;   /* the game is loading: only the newest matter */
            }
        } else if (r.kind == R_PIECE && r.size <= CHUNK) {
            unsigned short ahead = (unsigned short)(r.seq - p->in_seq);
            p->ack_due = 1;
            if (ahead < WINDOW && p->early[r.seq % WINDOW] == NULL) {
                Piece* piece = (Piece*)calloc(1, sizeof(Piece));
                piece->seq = r.seq;
                piece->size = r.size;
                piece->last = r.last;
                memcpy(piece->data, d, r.size);
                p->early[r.seq % WINDOW] = piece;
                while ((piece = p->early[p->in_seq % WINDOW]) != NULL) {
                    p->early[p->in_seq % WINDOW] = NULL;
                    take_piece(p, piece);
                }
            }
        }
        d += r.size;
        size -= r.size;
    }
}

static void read_header(Peer* p, const Header* h) {
    DWORD t = now_ms();
    p->heard = t;
    p->their_clock = h->sent;
    p->their_clock_at = t;
    if (h->echo != 0) {
        int ping = (unsigned short)((unsigned short)t - h->echo - h->held);
        if (ping < 5000) {
            ping = ping < 1 ? 1 : ping;
            p->ping = p->ping == 0 ? ping : (p->ping * 7 + ping) / 8;
            p->ping = p->ping < 1 ? 1 : p->ping;
        }
    }
    while (p->out != NULL && (short)(h->next - p->out->seq) > 0) {
        Piece* q = p->out;
        p->out = q->next;
        p->out_bytes -= q->size;
        if (p->out == NULL) {
            p->out_end = &p->out;
        }
        free(q);
    }
}

static void simple_packet(int type, const struct sockaddr_in* to, unsigned int token, int slot) {
    Header h;
    put_header(&h, type, NULL, token);
    h.slot = (unsigned char)slot;
    raw_send(to, &h, sizeof(h));
}

/* what the joining PC shows instead of the password; the token makes it another one each time */
static unsigned long long password_proof(const char* password, unsigned int token) {
    unsigned long long h = 14695981039346656037ull ^ token;
    int i, round;
    for (round = 0; round < 2000; round++) {
        for (i = 0; password[i] != 0; i++) {
            h = (h ^ (unsigned char)password[i]) * 1099511628211ull;
        }
        h = (h ^ (h >> 29) ^ token) * 1099511628211ull;
    }
    return h;
}

static void send_hello(void) {
    unsigned char buf[sizeof(Header) + 12];
    unsigned long long proof = password_proof(s_password, s_token);
    put_header((Header*)buf, P_HELLO, NULL, s_token);
    memcpy(buf + sizeof(Header), &proof, 8);
    memcpy(buf + sizeof(Header) + 8, &s_pc, 4);      /* older hosts don't read it */
    raw_send(&s_peer[0].addr, buf, sizeof(buf));
}

static int same_address(const struct sockaddr_in* a, const struct sockaddr_in* b) {
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

static void on_packet(const unsigned char* buf, int size, const struct sockaddr_in* from) {
    Header h;
    Peer* p = NULL;
    int i;
    if (size < (int)sizeof(h)) {
        return;
    }
    if (stun_is(buf, size)) {
        if (s_stun_on >= 2 && from->sin_addr.s_addr == s_stun.sin_addr.s_addr && stun_parse(buf, size, s_stun_id, s_public, sizeof(s_public))) {
            s_stun_on = 3;
        }
        return;
    }
    memcpy(&h, buf, sizeof(h));
    if (h.magic != MAGIC) {   /* another version of the game: it only listens to its own kind, so it is told in that */
        if ((h.magic & 0xFFFFFF) != (MAGIC & 0xFFFFFF)) {
            return;
        }
        if (s_state == NET_HOSTING && h.type == P_HELLO) {
            Header no;
            put_header(&no, P_REFUSE, NULL, h.token);
            no.magic = h.magic;
            no.slot = WHY_VERSION;
            raw_send(from, &no, sizeof(no));
        }
        if (s_state != NET_JOINING || h.type != P_REFUSE || h.slot != WHY_VERSION) {   /* ... and an older host answers in its own */
            return;
        }
    }
    for (i = 0; i < NET_PEERS; i++) {
        if (s_peer[i].on && s_peer[i].token == h.token && same_address(&s_peer[i].addr, from)) {
            p = &s_peer[i];
        }
    }
    if (s_state == NET_HOSTING && h.type == P_HELLO) {
        int why = 0;
        unsigned int pc = 0;
        if (stalled()) {
            return;
        }
        if (size >= (int)sizeof(h) + 12) {
            memcpy(&pc, buf + sizeof(h) + 8, 4);
        }
        if (p == NULL) {
            unsigned long long proof = 0;
            if (size >= (int)sizeof(h) + 8) {
                memcpy(&proof, buf + sizeof(h), 8);
            }
            for (i = 0; i < s_nbanned; i++) {
                if (s_banned[i].ip == from->sin_addr.s_addr && s_banned[i].pc == pc) {   /* not the others in their home */
                    why = WHY_KICKED;
                }
            }
            if (why == 0 && s_closed) {
                why = WHY_CLOSED;
            }
            if (why == 0 && s_password[0] != 0 && proof != password_proof(s_password, h.token)) {
                why = WHY_PASSWORD;
            }
        }
        for (i = 1; p == NULL && why == 0 && i < NET_PEERS; i++) {
            if (!s_peer[i].on && !s_reserved[i] && s_peer[i].in == NULL) {
                p = &s_peer[i];
                peer_clear(p);
                p->on = 1;
                p->addr = *from;
                p->token = h.token;
                p->pc = pc;
                p->heard = now_ms();
            }
        }
        simple_packet(p != NULL ? P_WELCOME : P_REFUSE, from, h.token, p != NULL ? (int)(p - s_peer) : why != 0 ? why : WHY_FULL);
        return;
    }
    if (s_state == NET_JOINING && h.token == s_token) {
        if (h.type == P_WELCOME) {
            s_slot = h.slot & (NET_PEERS - 1);
            s_peer[0].addr = *from;      /* the one of its addresses that works */
            s_peer[0].heard = now_ms();
            s_state = NET_JOINED;
        } else if (h.type == P_REFUSE) {
            strcpy(s_problem, h.slot == WHY_VERSION ? "The host has a different version of the game" :
                              h.slot == WHY_PASSWORD ? (s_password[0] != 0 ? "That is not the password" : "This match has a password") :
                              h.slot == WHY_KICKED ? "The host removed you from this match" :
                              h.slot == WHY_CLOSED ? "The host lets nobody new in" : "The match is full");
            s_need_password = h.slot == WHY_PASSWORD;
            s_state = NET_LOST;
            s_peer[0].on = 0;
        }
        return;
    }
    if (p == NULL) {
        return;
    }
    if (h.type == P_BYE) {
        p->on = 0;
        if (s_state == NET_JOINED) {
            strcpy(s_problem, h.slot == WHY_KICKED ? "The host removed you from this match" :
                              h.slot == WHY_CRASHED ? "The host's game stopped working" : "The host ended the match");
            s_state = NET_LOST;
        }
    } else if (h.type == P_DATA) {
        read_header(p, &h);
        read_records(p, buf + sizeof(h), size - (int)sizeof(h));
    }
}

static void pump(DWORD t) {
    int i;
    send_late(t);
    if (s_stun_on >= 2 && (s_stun_at == 0 || t - s_stun_at > (DWORD)(s_stun_on == 2 ? 500 : STUN_MS))) {
        unsigned char q[20];
        s_stun_at = t;
        stun_request(q, s_stun_id);
        sendto(s_sock, (const char*)q, sizeof(q), 0, (const struct sockaddr*)&s_stun, sizeof(s_stun));
    }
    for (i = 0; s_state == NET_HOSTING && i < PUNCHES; i++) {
        if (s_punch[i].until != 0 && (int)(s_punch[i].until - t) < 0) {
            s_punch[i].until = 0;
        } else if (s_punch[i].until != 0 && t - s_punch[i].at > 250) {
            s_punch[i].at = t;
            simple_packet(P_PUNCH, &s_punch[i].to, 0, 0);
        }
    }
    if (s_state == NET_JOINING) {
        if (t - s_join_start > JOIN_MS) {
            strcpy(s_problem, "No answer from the host");
            s_no_answer = 1;
            s_state = NET_LOST;
            s_peer[0].on = 0;
        } else if (t - s_hello_at > HELLO_MS) {
            s_hello_at = t;
            s_peer[0].addr = s_join_to[(t - s_join_start) / TURN_MS % s_join_n];
            send_hello();
        }
        return;
    }
    for (i = 0; i < NET_PEERS; i++) {
        Peer* p = &s_peer[i];
        if (!p->on) {
            continue;
        }
        if (t - p->heard > TIMEOUT_MS && (int)(t - p->heard) > 0) {
            p->on = 0;
            if (s_state == NET_JOINED) {
                strcpy(s_problem, "The connection to the host was lost");
                s_state = NET_LOST;
            }
            continue;
        }
        if (p->ack_due || t - p->spoke > KEEPALIVE_MS || piece_due(p, t)) {
            int n = 0;
            while (send_packet(p, NULL, 0) && ++n < 8) {
            }
        }
    }
}

static void say_goodbye(int why) {
    int i, k;
    for (i = 0; i < NET_PEERS; i++) {
        for (k = 0; s_peer[i].on && k < 3; k++) {
            Header h;
            put_header(&h, P_BYE, &s_peer[i], s_peer[i].token);
            h.slot = (unsigned char)why;
            sendto(s_sock, (const char*)&h, sizeof(h), 0, (struct sockaddr*)&s_peer[i].addr, sizeof(s_peer[i].addr));
        }
    }
}

static DWORD WINAPI net_thread(LPVOID arg) {
    (void)arg;
    while (s_running) {
        fd_set set;
        struct timeval wait = {0, 2000};
        FD_ZERO(&set);
        FD_SET(s_sock, &set);
        select((int)s_sock + 1, &set, NULL, NULL, &wait);
        EnterCriticalSection(&s_lock);
        if (s_crashed) {
            say_goodbye(WHY_CRASHED);
            LeaveCriticalSection(&s_lock);
            return 0;
        }
        for (;;) {
            unsigned char buf[2048];
            struct sockaddr_in from;
            int len = sizeof(from);
            int n = recvfrom(s_sock, (char*)buf, sizeof(buf), 0, (struct sockaddr*)&from, &len);
            if (n < 0) {
                break;
            }
            on_packet(buf, n, &from);
        }
        if (!stalled()) {
            pump(now_ms());
        }
        LeaveCriticalSection(&s_lock);
    }
    return 0;
}

static int start(int port) {
    WSADATA wsa;
    struct sockaddr_in a;
    u_long one = 1;
    BOOL off = FALSE;
    DWORD got = 0;
    int i, big = 1 << 20;
    net_stop();
    if (!s_lock_made) {
        InitializeCriticalSection(&s_lock);
        s_lock_made = 1;
    }
    WSAStartup(MAKEWORD(2, 2), &wsa);
    for (i = 0; i < NET_PEERS; i++) {
        peer_clear(&s_peer[i]);
        s_reserved[i] = 0;
    }
    s_quick_r = s_quick_w = 0;
    s_problem[0] = 0;
    s_need_password = s_closed = s_nbanned = 0;
    memset(s_punch, 0, sizeof(s_punch));
    s_stun_on = 0;
    s_public[0] = 0;
    s_port = port;
    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((u_short)port);
    a.sin_addr.s_addr = htonl(s_local_only ? INADDR_LOOPBACK : INADDR_ANY);
    if (s_sock == INVALID_SOCKET || bind(s_sock, (struct sockaddr*)&a, sizeof(a)) != 0) {
        if (s_sock != INVALID_SOCKET) {
            closesocket(s_sock);
            s_sock = INVALID_SOCKET;
        }
        sprintf(s_problem, "Port %d is in use", port);
        s_state = NET_LOST;
        return 0;
    }
    if (port == 0) {             /* the system chose one */
        int len = sizeof(a);
        if (getsockname(s_sock, (struct sockaddr*)&a, &len) == 0) {
            s_port = ntohs(a.sin_port);
        }
    }
    ioctlsocket(s_sock, FIONBIO, &one);
    WSAIoctl(s_sock, SIO_UDP_CONNRESET, &off, sizeof(off), NULL, 0, &got, NULL, NULL);   /* a guest that left */
    setsockopt(s_sock, SOL_SOCKET, SO_RCVBUF, (const char*)&big, sizeof(big));
    return 1;
}

static void start_thread(void) {
    s_running = 1;
    s_thread = CreateThread(NULL, 0, net_thread, NULL, 0, NULL);
    SetThreadPriority(s_thread, THREAD_PRIORITY_ABOVE_NORMAL);
}

int net_host(int port) {
    if (!start(port > 0 ? port : NET_PORT)) {
        return 0;
    }
    s_slot = 0;
    s_state = NET_HOSTING;
    start_thread();
    return 1;
}

int net_open(void) {
    if (!start(0)) {
        return 0;
    }
    s_state = NET_OFF;
    start_thread();
    return 1;
}

static unsigned int this_pc(void) {
    const char* a = net_home_address();
    unsigned int h = 2166136261u;
    for (; *a != 0 && *a != ':'; a++) {
        h = (h ^ (unsigned char)*a) * 16777619u;
    }
    return h;
}

int net_join(const char* address) {
    char name[128], *colon;
    int port = NET_PORT;
    struct addrinfo hint, *found = NULL;
    strncpy(name, address, sizeof(name) - 1);
    name[sizeof(name) - 1] = 0;
    colon = strrchr(name, ':');
    if (colon != NULL) {
        *colon = 0;
        port = atoi(colon + 1);
    }
    if ((!s_running || s_state != NET_OFF) && !start(0)) {
        return 0;
    }
    memset(&hint, 0, sizeof(hint));
    hint.ai_family = AF_INET;
    hint.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(name, NULL, &hint, &found) != 0 || found == NULL) {
        if (s_running) {
            net_stop();
        } else {
            closesocket(s_sock);
            s_sock = INVALID_SOCKET;
        }
        strcpy(s_problem, "That address was not found");      /* it is logged: without the address */
        s_state = NET_LOST;
        return 0;
    }
    if (s_running) {
        EnterCriticalSection(&s_lock);
    }
    s_pc = this_pc();
    s_token = (GetTickCount() * 2654435761u) ^ (GetCurrentProcessId() << 8) ^ 0x5A17u;
    memcpy(&s_peer[0].addr, found->ai_addr, sizeof(struct sockaddr_in));
    s_peer[0].addr.sin_port = htons((u_short)port);
    freeaddrinfo(found);
    s_join_to[0] = s_peer[0].addr;
    s_join_n = 1;
    s_peer[0].token = s_token;
    s_peer[0].on = 1;
    s_slot = -1;
    s_no_answer = 0;
    s_join_start = now_ms();
    s_hello_at = s_join_start - HELLO_MS - 1;
    s_state = NET_JOINING;
    if (s_running) {
        LeaveCriticalSection(&s_lock);
    } else {
        start_thread();
    }
    return 1;
}

static int read_address(const char* address, struct sockaddr_in* out) {
    unsigned a, b, c, d, port;
    if (sscanf(address, "%u.%u.%u.%u:%u", &a, &b, &c, &d, &port) != 5) {
        return 0;
    }
    memset(out, 0, sizeof(*out));
    out->sin_family = AF_INET;
    out->sin_port = htons((u_short)port);
    out->sin_addr.s_addr = htonl(a << 24 | b << 16 | c << 8 | d);
    return 1;
}

void net_join_also(const char* address) {
    struct sockaddr_in a;
    if (!s_running || !read_address(address, &a)) {
        return;
    }
    EnterCriticalSection(&s_lock);
    if (s_state == NET_JOINING && !same_address(&a, &s_join_to[0])) {
        s_join_to[1] = a;
        s_join_n = 2;
    }
    LeaveCriticalSection(&s_lock);
}

void net_stop(void) {
    int i;
    if (s_running) {
        EnterCriticalSection(&s_lock);
        say_goodbye(0);
        LeaveCriticalSection(&s_lock);
        s_running = 0;
        WaitForSingleObject(s_thread, 1000);
        CloseHandle(s_thread);
    }
    if (s_sock != INVALID_SOCKET) {
        closesocket(s_sock);
        s_sock = INVALID_SOCKET;
    }
    for (i = 0; i < NET_PEERS; i++) {
        s_peer[i].on = 0;
    }
    s_slot = -1;
    s_state = NET_OFF;
}

void net_this_pc_only(void) { s_local_only = 1; }

void net_simulate(int loss_percent, int delay_ms, int jitter_ms) {
    s_loss = loss_percent;
    s_delay = delay_ms;
    s_jitter = jitter_ms;
}

int net_state(void) {
    return s_state;
}

int net_slot(void) {
    return s_slot;
}

int net_connected(int peer) {
    return peer >= 0 && peer < NET_PEERS && s_peer[peer].on && s_state != NET_JOINING;
}

int net_ping(int peer) {
    return peer >= 0 && peer < NET_PEERS ? s_peer[peer].ping : 0;
}

const char* net_problem(void) {
    return s_problem;
}

void net_reserve(int slot, int taken) {
    if (slot >= 0 && slot < NET_PEERS) {
        s_reserved[slot] = taken;
    }
}

void net_password(const char* password) {
    int i;
    memset(s_password, 0, sizeof(s_password));
    for (i = 0; password != NULL && password[i] != 0 && i < (int)sizeof(s_password) - 1; i++) {
        s_password[i] = password[i] >= 'a' && password[i] <= 'z' ? password[i] - 32 : password[i];
    }
}

int net_needs_password(void) { return s_state == NET_LOST && s_need_password; }
int net_no_answer(void) { return s_state == NET_LOST && s_no_answer; }

void net_close_door(int closed) { s_closed = closed; }

void net_remove(int peer) {
    if (peer >= 1 && peer < NET_PEERS && s_peer[peer].on) {
        if (s_nbanned < 16) {
            s_banned[s_nbanned].ip = s_peer[peer].addr.sin_addr.s_addr;
            s_banned[s_nbanned++].pc = s_peer[peer].pc;
        }
        kick(peer, WHY_KICKED);
    }
}

/* ---- meeting through the lobby: this PC's address as the internet sees it, and opening the router for a joiner ---- */
static DWORD WINAPI stun_lookup(LPVOID arg) {
    struct addrinfo hint, *found = NULL;
    struct sockaddr_in a;
    (void)arg;
    memset(&hint, 0, sizeof(hint));
    hint.ai_family = AF_INET;
    hint.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(STUN_SERVER, NULL, &hint, &found) == 0 && found != NULL) {
        memcpy(&a, found->ai_addr, sizeof(a));
        a.sin_port = htons(STUN_PORT);
        freeaddrinfo(found);
        EnterCriticalSection(&s_lock);
        if (s_stun_on == 1) {
            s_stun = a;
            s_stun_at = 0;
            s_stun_on = 2;
        }
        LeaveCriticalSection(&s_lock);
    }
    return 0;
}

void net_find_public(void) {
    HANDLE h;
    int i;
    if (s_local_only || !s_running || s_stun_on != 0) {
        return;
    }
    for (i = 0; i < 12; i++) {
        s_stun_id[i] = (unsigned char)(rand() ^ (GetTickCount() >> (i % 4) * 3));
    }
    s_stun_start = now_ms();
    s_stun_on = 1;
    h = CreateThread(NULL, 0, stun_lookup, NULL, 0, NULL);
    if (h != NULL) {
        CloseHandle(h);
    }
}

int net_finding_public(void) { return (s_stun_on == 1 || s_stun_on == 2) && now_ms() - s_stun_start < 3000; }

const char* net_public(void) { return s_public; }

int net_port(void) { return s_port; }

/* this PC's address in its own network: the one Windows would use to reach the internet (nothing is sent) */
const char* net_home_address(void) {
    static char out[24];
    struct sockaddr_in a;
    int len = sizeof(a);
    SOCKET s;
    out[0] = 0;
    if (s_local_only) {
        return out;
    }
    s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(53);
    a.sin_addr.s_addr = htonl(0x01010101);
    if (s != INVALID_SOCKET && connect(s, (struct sockaddr*)&a, sizeof(a)) == 0 && getsockname(s, (struct sockaddr*)&a, &len) == 0) {
        const unsigned char* b = (const unsigned char*)&a.sin_addr.s_addr;
        sprintf(out, "%d.%d.%d.%d:%d", b[0], b[1], b[2], b[3], s_port);
    }
    if (s != INVALID_SOCKET) {
        closesocket(s);
    }
    return out;
}

void net_punch(const char* address) {
    struct sockaddr_in to;
    if (!s_running || s_state != NET_HOSTING || !read_address(address, &to)) {
        return;
    }
    EnterCriticalSection(&s_lock);
    memset(&s_punch[s_punch_next], 0, sizeof(s_punch[0]));
    s_punch[s_punch_next].to = to;
    s_punch[s_punch_next].until = now_ms() + 15000;
    s_punch_next = (s_punch_next + 1) % PUNCHES;
    LeaveCriticalSection(&s_lock);
}

void net_kick(int peer) { kick(peer, 0); }

static void kick(int peer, int why) {
    int k;
    if (!s_running || peer < 1 || peer >= NET_PEERS) {
        return;
    }
    EnterCriticalSection(&s_lock);
    for (k = 0; s_peer[peer].on && k < 3; k++) {
        simple_packet(P_BYE, &s_peer[peer].addr, s_peer[peer].token, why);
    }
    s_peer[peer].on = 0;
    LeaveCriticalSection(&s_lock);
}

void net_send(int peer, const void* data, int size) {
    int i;
    if (!s_running || size <= 0 || size > NET_MAX_MESSAGE) {
        return;
    }
    EnterCriticalSection(&s_lock);
    for (i = 0; i < NET_PEERS; i++) {
        Peer* p = &s_peer[i];
        int at = 0;
        if (!p->on || (peer >= 0 && peer != i)) {
            continue;
        }
        while (at < size) {
            Piece* q = (Piece*)calloc(1, sizeof(Piece));
            q->size = (unsigned short)(size - at > CHUNK ? CHUNK : size - at);
            memcpy(q->data, (const char*)data + at, q->size);
            at += q->size;
            q->last = at == size;
            q->seq = p->out_seq++;
            *p->out_end = q;
            p->out_end = &q->next;
            p->out_bytes += q->size;
        }
    }
    LeaveCriticalSection(&s_lock);
}

void net_send_quick(int peer, const void* data, int size) {
    int i;
    if (!s_running || size <= 0 || size > NET_MAX_QUICK) {
        return;
    }
    EnterCriticalSection(&s_lock);
    for (i = 0; i < NET_PEERS; i++) {
        if (s_peer[i].on && (peer < 0 || peer == i)) {
            send_packet(&s_peer[i], data, size);
        }
    }
    LeaveCriticalSection(&s_lock);
}

int net_receive_quick(int* peer, void* data, int cap) {
    int size = 0;
    if (!s_running) {
        return 0;
    }
    EnterCriticalSection(&s_lock);
    if (s_quick_r != s_quick_w) {
        Quick* q = &s_quick[s_quick_r++ % QUICK_RING];
        size = q->size < cap ? q->size : cap;
        *peer = q->peer;
        memcpy(data, q->data, size);
    }
    LeaveCriticalSection(&s_lock);
    return size;
}

int net_peek(int* peer, void* data, int cap) {
    int i, size = 0;
    if (!s_lock_made) {
        return 0;
    }
    EnterCriticalSection(&s_lock);
    for (i = 0; i < NET_PEERS; i++) {
        if (s_peer[i].in != NULL && (*peer < 0 || *peer == i)) {
            size = s_peer[i].in->size < cap ? s_peer[i].in->size : cap;
            memcpy(data, s_peer[i].in->data, size);
            *peer = i;
            break;
        }
    }
    LeaveCriticalSection(&s_lock);
    return size;
}

void net_take(int peer) {
    Message* m;
    EnterCriticalSection(&s_lock);
    m = s_peer[peer].in;
    if (m != NULL) {
        s_peer[peer].in = m->next;
        if (m->next == NULL) {
            s_peer[peer].in_end = &s_peer[peer].in;
        }
        free(m->data);
        free(m);
    }
    LeaveCriticalSection(&s_lock);
}

int net_waiting(int peer) {
    return peer >= 0 && peer < NET_PEERS ? s_peer[peer].out_bytes : 0;
}
