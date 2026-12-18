/* code/mb/pb_error.c: .text 0x800C1174-0x800C151C (5 functions). */
#include "common.h"
#include "code/mb/pb_error.h"
#include "code/fakeps2/fakelib.h"
#include "code/game/rfont.h"
#include "code/mb/pb_frame.h"
#include "code/mb/pb_attribute.h"
#include "code/mb/pb_dma.h"
#include "game/pbwindow.h"

/* Laid out as the PS2 sceGsDispEnv (Xbox ps2.h, 0x28: pmode, smode2, dispfb,
 * display, bgcolor; 8 bytes each), which sceGsSetDefDBuff/sceGsSwapDBuff take.
 * Only the bytes are used (no u64 members): the struct stays 2-aligned. */
typedef struct {
    u8 pmode[8];            /* 0x00 */
    u8 smode2[8];           /* 0x08 */
    u16 dispfb_FBP : 9;     /* 0x10: DISPFB FBP */
    u16 dispfb_b9 : 7;      /*       FBW and PSM's first bit */
    u8 dispfb_rest[6];
    u8 display[8];          /* 0x18 */
    u8 bgcolor_r;           /* 0x20: BGCOLOR R, G, B */
    u8 bgcolor_g;
    u8 bgcolor_b;
    u8 bgcolor_rest[5];
} PbErrorDispEnv;

void fb_all_clear(void);
void bulletproof_printf(const char *str, s32 errorCode);
const char sPbErrorLineTag[] = "PB_ERROR.C:__LINE__";
PbErrorDispEnv dispenv;
s32 LFtest1 = 1;
s32 LFtest2 = 1;
u32 bp_error_rgb = 0xFF;
static inline void DrawChar(u32 *data, s32 off, char c) {
    s32 row;
    s32 col;
    s32 idx;
    s8 *font = &ramfont[(c - '!') * 35];

    for (row = 0; row < 7; row++) {
        for (col = 0; col < 10; col += 2) {
            if (font[0] != 0) {
                idx = off + col + row * 256;
                data[idx] = 0xFFFFFF;
                idx++;
                data[idx] = 0xFFFFFF;
            }
            font++;
        }
    }
}
/* PS2 pb_error.c bulletproof_printf (Xbox PB_ERROR): resets the GS and draws
 * the message on screen; PS2 FatalErrorC/FatalErrorf call it where ml_error.c
 * calls it here. */
void bulletproof_printf(const char *str, s32 errorCode) {
    PbErrorDispEnv *p = &dispenv;
    u8 buf[0x50];
    u32 data[0x802];
    s32 i;
    s32 off;
    s32 j;
    char c;
    s32 y;

    sceGsResetPath();
    sceGsResetGraph(0, 0, 2, 1);
    fb_all_clear();
    sceGsSetDefDBuff(p, 0, pb_screen_width, pb_fb_height / 2, 0, 0);
    p->bgcolor_r = (bp_error_rgb >> 17) & 0x7F;
    p->bgcolor_g = (bp_error_rgb >> 9) & 0x7F;
    p->bgcolor_b = (bp_error_rgb >> 1) & 0x7F;
    p->dispfb_FBP = 0;
    FlushCache(0);
    sceGsSwapDBuff(p);
    sceGsResetPath();
    sceGsSwapDBuff(p);
    fb_all_clear();
    y = 50;
    while (*str != 0) {
        i = 0;
        off = 0;
        for (j = 0; j < 0x800; j++) {
            data[j] = 0;
        }
        while (*str != 0 && i < 21) {
            c = *str;
            if (c >= 'a' && c <= 'z') {
                c -= 0x20;
            }
            if (c == '\\') {
                c = '%';
            }
            if (c == '[') {
                c = '(';
            }
            if (c == ']') {
                c = ')';
            }
            if (c < '!' || c > 'Z') {
                c = '.';
            }
            if (c != ' ') {
                DrawChar(data, off, c);
            }
            i++;
            off += 12;
            str++;
        }
        sceGsSetDefLoadImage(buf, 0, 10, 0, 50, y, 256, 8);
        FlushCache(0);
        sceGsExecLoadImage(buf, data);
        pbGsSyncPath(0, 0, sPbErrorLineTag);
        y += 12;
    }
}

void fb_all_clear(void) {
    u32 zero[0x400];
    u8 buf[0xA4];
    u32 i;

    for (i = 0; i < 0x400; i++) {
        zero[i] = 0;
    }
    FlushCache(0);
    for (i = 0; i < 0x1000; i++) {
        sceGsSetDefLoadImage(buf, i * 16, 4, 0, 0, 0, 0x20, 0x20);
        if (LFtest1 != 0) {
            FlushCache(0);
        }
        sceGsExecLoadImage(buf, zero);
        if (LFtest2 != 0) {
            pbGsSyncPath(0, 0, sPbErrorLineTag);
        }
    }
}

u32 pb_global_error;
/* volatile: pbErrorDie spins until something outside the program (a
 * debugger) sets it; without it the loop reads it once */
volatile s32 pb_error_die_mode;
void pbErrorDie(void) {
    while (pb_error_die_mode == 0) {
    }
    switch (pb_error_die_mode) {
    case 2:
        break;
    case 3:
        sceGsSyncPath(0);
        break;
    case 1:
    default:
        pb_error_die_mode = 0;
        break;
    }
}

#include "common.h"

void pbResetError(void) {
    PBGLOBAL *p = (PBGLOBAL *)pbg;
    if (p->error_p == NULL) {
        p->error_p = (void *)(&pb_global_error);
    }
}

void pbInitError(void) {
    pbg->error_p = &pb_global_error;
}
