/* Recomp online: STUN (RFC 5389) Binding requests, to learn the address and port the internet sees for a UDP socket.
 * Header only. Send stun_request() from the game's own socket to a STUN server (stun.cloudflare.com:3478 is free), and
 * hand every answer that stun_is() recognises to stun_parse(); a game's own packets never start like a STUN answer as long
 * as their bytes 4-7 are not 21 12 A4 42. */
#ifndef RECOMP_STUN_H
#define RECOMP_STUN_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define STUN_SERVER "stun.cloudflare.com"
#define STUN_PORT 3478
static inline void stun_request(uint8_t q[20], const uint8_t id[12])      /* id: 12 random bytes, kept for stun_parse */
{
    static const uint8_t h[8] = { 0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42 }; memcpy(q, h, 8); memcpy(q + 8, id, 12);
}
static inline int stun_is(const uint8_t *b, int n) { return n >= 20 && b[4] == 0x21 && b[5] == 0x12 && b[6] == 0xA4 && b[7] == 0x42; }
/* 1 and out = "a.b.c.d:port" (IPv4) when b is the success answer to our request id */
static inline int stun_parse(const uint8_t *b, int n, const uint8_t id[12], char *out, int cap)
{
    if (!stun_is(b, n) || b[0] != 1 || b[1] != 1 || memcmp(b + 8, id, 12)) return 0;
    int len = b[2] << 8 | b[3], got = 0; if (20 + len > n) return 0;
    for (int k = 20; k + 4 <= 20 + len;) {
        int t = b[k] << 8 | b[k + 1], l = b[k + 2] << 8 | b[k + 3]; if (k + 4 + l > 20 + len) break;
        if ((t == 0x20 || (t == 1 && got < 2)) && l >= 8 && b[k + 5] == 1) {      /* XOR-MAPPED-ADDRESS wins over the old MAPPED-ADDRESS */
            unsigned p = (unsigned)(b[k + 6] << 8 | b[k + 7]); uint32_t ip = (uint32_t)b[k + 8] << 24 | (uint32_t)b[k + 9] << 16 | (uint32_t)b[k + 10] << 8 | b[k + 11];
            if (t == 0x20) { p ^= 0x2112; ip ^= 0x2112A442u; }
            snprintf(out, (size_t)cap, "%u.%u.%u.%u:%u", ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255, p); got = t == 0x20 ? 2 : 1; }
        k += 4 + ((l + 3) & ~3); }
    return got > 0;
}
#endif
