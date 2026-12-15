/* game/pb/pb_error.c: 0x800c1174-0x800c151c, merged from 4 single-function units. */
#include "common.h"

/* ===== auto/text_800C1174.c ===== */
typedef struct {
    u8 pad0[0x10];
    u16 unk10_hi : 9;
    u16 unk10_lo : 7;
    u8 pad12[0xE];
    u8 bgcolor_r;
    u8 bgcolor_g;
    u8 bgcolor_b;
    u8 pad23[5];
} PbErrorDBuff;

void sceGsResetPath();
void sceGsResetGraph(s32, s32, s32, s32);
void fb_all_clear(void);
void sceGsSetDefDBuff(void *, s32, s16, s16, s32, s32);
void FlushCache();
void sceGsSwapDBuff(void *);
void sceGsExecLoadImage();
void sceGsSetDefLoadImage(void *, s16, s16, s16, s16, s16, s16, s16);
void pbGsSyncPath();
extern char ramfont[];
const char sPbErrorLineTag[] = "PB_ERROR.C:__LINE__";
PbErrorDBuff pb_error_dbuff;
s32 fb_clear_flush = 1;
s32 fb_clear_sync = 1;
u32 gErrorCode = 0xFF;
extern s32 pb_screen_width;
extern s32 pb_fb_height;
static inline void DrawChar(u32 *data, s32 off, char c) {
    s32 row;
    s32 col;
    s32 idx;
    char *font = &ramfont[(c - '!') * 35];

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
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void pbFatalErrorf(char *str) {
    PbErrorDBuff *p = &pb_error_dbuff;
    u8 buf[0x50];
    u32 data[0x802];
    s32 pad;
    s32 i;
    s32 off;
    s32 j;
    char c;
    s32 y;

    sceGsResetPath();
    sceGsResetGraph(0, 0, 2, 1);
    fb_all_clear();
    sceGsSetDefDBuff(p, 0, pb_screen_width, pb_fb_height / 2, 0, 0);
    p->bgcolor_r = (gErrorCode >> 17) & 0x7F;
    p->bgcolor_g = (gErrorCode >> 9) & 0x7F;
    p->bgcolor_b = (gErrorCode >> 1) & 0x7F;
    p->unk10_hi = 0;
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
#pragma pop

/* ===== auto/text_800C13CC.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void fb_all_clear(void) {
    u32 data[0x400];
    u8 buf[0xA4];
    u32 i;

    for (i = 0; i < 0x400; i++) {
        data[i] = 0;
    }
    FlushCache(0);
    for (i = 0; i < 0x1000; i++) {
        sceGsSetDefLoadImage(buf, i * 16, 4, 0, 0, 0, 0x20, 0x20);
        if (fb_clear_flush != 0) {
            FlushCache(0);
        }
        sceGsExecLoadImage(buf, data);
        if (fb_clear_sync != 0) {
            pbGsSyncPath(0, 0, sPbErrorLineTag);
        }
    }
}
#pragma pop

/* ===== auto/text_800C1498.c ===== */
#pragma push
u32 pb_global_error;
volatile s32 pb_error_die_mode;
void sceGsSyncPath(s32);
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
#pragma pop

/* ===== auto/text_800C14F0.c ===== */
#pragma push
/* Functions from 0x800C14F0 to 0x800C151C, found by decomp-toolkit. */
#include "common.h"

void pbResetError(void) {
    extern void *gWinGlobals;
    void *p = gWinGlobals;
    if (M2C_FIELD(p, u32 **, 0xC) == NULL) {
        M2C_FIELD(p, u32 **, 0xC) = &pb_global_error;
    }
}

void pbInitError(void) {
    extern void *gWinGlobals;
    M2C_FIELD(gWinGlobals, u32 **, 0xC) = &pb_global_error;
}
#pragma pop
