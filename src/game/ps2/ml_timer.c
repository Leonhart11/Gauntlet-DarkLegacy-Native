/* ML_TIMER: profiling samples and debug graphs, separate from ML_TEXT.
 * GC text 0x800C031C..0x800C0ADC; timer data and Xbox module contributions
 * corroborate both ends. Remaining reconstruction debt is confined here,
 * not in the eight natively exact formatted-text functions in ml_text.c.
 * Timer data ownership and the renderer residual remain open. Registration
 * matches natively using the recovered, twice-used init_timersFYB helper.
 */
#include "types.h"
#include "game/ml_text.h"
#include "game/timing.h"

/* ------------------------------------------------------------------ */
/* module state (.sdata / .sbss)                                       */
/* ------------------------------------------------------------------ */
extern s32 dbgTextFlagA;    /* OR 0x40000 into the drawn glyph flags     */

/* ------------------------------------------------------------------ */
/* externs (other TUs)                                                 */
/* ------------------------------------------------------------------ */
void* MBNewTempQuad(void);                           /* mb_blit.c */
void mbBlitCalcWidth(void*, s32 x, s32 y, f32 depth); /* mb_blit.c */
void mbBlitProject(void*, s32 a, s32 c);             /* mb_blit.c */
void MBBlitSetColor(void*, u32 bright);              /* mb_blit.c */
s32 timer_print(s32 line);

/* Unrecovered 12-byte ML_TIMER .bss object placed before TimersFYB. The
 * two reset routines below address TimersFYB through this pooled .bss base;
 * nothing else names it. */
static u32 timer_graph_head[3];

/* TimersFYB: 24 platform profiling samples (TIMERFYB). */
TimerSample TimersFYB[24];

/* TimersFYB seen from timer_graph_head (4 bytes before a TIMERFYB boundary): cell k holds
 * TimersFYB[k-1].count/current/last_frame and TimersFYB[k].frame. */
typedef struct TimerSampleView {
    u32 count;      /* TimersFYB[k-1].count */
    u32 current;    /* TimersFYB[k-1].current */
    u32 last_frame; /* TimersFYB[k-1].last_frame */
    u32 next_frame; /* TimersFYB[k].frame */
} TimerSampleView;
/* .sbss is laid out in reverse definition order. */
s32 timers_enabled;
TimerSample* extern_timers;
TimerDesc* extern_timerdescs;
u32 extern_num;
struct MBBlit** extern_timerblits;

/* ML_TIMER's real local helper, called twice by TimersAddList on PS2 and
 * recorded with the same pointer/count API in Xbox's PDB. Both calls are
 * inlined in GC; writing the loops directly loses the native zero-value
 * register allocation. No target-specific instruction or compiler flag. */
static inline void init_timersFYB(TimerSample* tmrs, s32 num)
{
    s32 i;
    for (i = 0; i < num; i++) {
        tmrs[i].frame = 0;
        tmrs[i].count = 0;
        tmrs[i].current = 0;
        tmrs[i].last_frame = 0;
    }
}

/* TimersAddList: register samples, descriptions and display handles; clear
 * the samples and the separate fixed platform-timer array. */
void TimersAddList(TimerSample* base, TimerDesc* arg1, struct MBBlit** arg2, s32 count)
{
    extern_timers = base;
    extern_timerdescs = arg1;
    extern_timerblits = arg2;
    extern_num = count;
    init_timersFYB(base, count);
    init_timersFYB(TimersFYB, 24);
}

void TimerPrint(void)
{
    u32* b = timer_graph_head;
    if (timers_enabled != 0) {
        b[98] = b[95];
        b[95] = 0;
        b[96] = 0;
    }
    timer_print(4);
}

extern s32 doprint;        /* debug page/mode selector               */
/* TimerColor (Xbox ML_TIMER const data). */
static const u32 TimerColor[8] = {
    0x00FF0000, 0x00FF00FF, 0x0000FF00, 0x00FF00FF,
    0x0000FF00, 0x00FF00FF, 0x0000FF00, 0x00FF00FF,
};
/* timerFYB_descs: the real 24-entry ML_TIMER table. GC owns the complete
 * 0x80127DE8..0x80128088 range; the old symbol at 0x80128017 bisected the
 * final precision byte of entry 19. Keep the significant label spacing.
 * Xbox's local table and the GC 28-byte accesses corroborate this layout. */
// lint-allow-next-line FM007: Retail descriptor colors are packed RGB values passed to text/blit color APIs, not offsets or hidden enum objects.
static TimerDesc timerFYB_descs[24] = {
    { "TEMP1          ", 1, 0xFF00FF, 0 },
    { "TEMP2          ", 1, 0xFF00FF, 0 },
    { "TEMP3          ", 1, 0xFF00FF, 0 },
    { "FPS VSYNC      ", 0, 0xFFFFFF, 0 },
    { "FPS            ", 0, 0xFFFFFF, 0 },
    { "MATH BOX       ", 1, 0x00FF00, 0 },
    { "TRAVERSE TREE  ", 2, 0x00FFFF, 0 },
    { "DMA SEND       ", 3, 0xFFFF00, 0 },
    { "TEXTURE LOAD   ", 3, 0xFFFF00, 0 },
    { "RENDER TEXT    ", 3, 0xFFFF00, 0 },
    { "ALPHA TREE NODE", 3, 0xFFFF00, 0 },
    { "SORT OBJ NODE  ", 3, 0xFFFF00, 0 },
    { "DIST OBJ NODE  ", 3, 0xFFFF00, 0 },
    { "OBJECT NODE    ", 3, 0xFFFF00, 0 },
    { "PSYS NODE      ", 3, 0xFFFF00, 0 },
    { "POLY NODE      ", 3, 0xFFFF00, 0 },
    { "BLIT NODE      ", 3, 0xFFFF00, 0 },
    { "DRAW BLITS     ", 3, 0xFF2040, 0 },
    { "SEND BLITS     ", 4, 0xFF6000, 0 },
    { "WAIT FOR VU    ", 2, 0x00FFFF, 0 },
    { "DMA SCHEDULE   ", 2, 0x00FFFF, 0 },
    { "DMA INTR       ", 1, 0xFF00FF, 0 },
    { "GAME LOGIC     ", 1, 0x00FF00, 0 },
    { "PROFILER       ", 1, 0x00FF00, 0 },
};

static inline void QD(s32 x, s32 y, s32 w, s32 h, u32 c)
{
    void* q = MBNewTempQuad();
    mbBlitCalcWidth(q, x, y, 1.0f);
    mbBlitProject(q, w, h);
    MBBlitSetColor(q, c);
}

inline int inline_fz(u32 arg0)
{
    return arg0 == 0;
}

inline int inline_fnz(u32 arg0)
{
    return arg0 != 0;
}

inline int inline_fn(s32 arg0, int arg1)
{
    return arg0 < arg1;
}

/* Large debug-quad / graph renderer: per-mode text rows + bar quads.
 * Dispatch is on global doprint. The incoming line parameter is
 * overwritten with 20 in the retail code; return its advanced value. */
s32 timer_print(s32 line)
{
    void* quad;
    TimerSample* tblA = TimersFYB;
    s32 k;
    s32 qline;
    s32 id;
    s32 i;
    u32 pct;
    TimerDesc* tblB = timerFYB_descs;
    u32* colorp;
    u32 shift = 10;
    u32 scale;
    u32 dv;
    u8 unused[96];
    u32 div;
    TimerDesc* row = tblB;
    s32 j = 0;
    s16 textX;
    s32 color = 0;

    div = tblA[4].last_frame >> 10;
    if (div == 0) {
        div = 1000000;
    }
    line = 20;
    dbgTextFlagA = 1;
    qline = 20;

    if (doprint == 3) {
        dbgTextPrintfPx(0xFFFFFF, 240, 12, "   60          30          20 ");
        for (i = 0; (i < 74); i++) {
            s32 id;
            s32 w;
            if (extern_timerdescs[i].level < 0) {
                goto next3;
            }
            id = extern_timerdescs[i].level;
            dv = extern_timers[i].last_frame;
            scale = 4882;
            pct = dv >> 10;
            if (dv != 0 && pct == 0) {
                pct = 1;
            }
            k = 0;
            dbgTextPrintfPx(extern_timerdescs[i].color, k * 8, line, "(%03d)%d",
                            pct * 100 / div, pct);
            dbgTextPrintfPx(extern_timerdescs[i].color, (id + 11) * 8, line,
                            extern_timerdescs[i].name);
            w = pct * 96;
            j = (s32)(w / scale);
            if ((0 < j)) {
                s16 x;
                x = 30;
                QD(x * 8 + 1, qline + 1, w / scale, 4, 0x10101);
            }
            color = extern_timerdescs[i].color;
            if (0 < j) {
                s16 x;
                x = 30;
                QD(x * 8, qline + 2, w / scale, 4, color);
            }
            line += 8;
            qline += 8;
        next3:
            ;
        }
        j = qline - 20;
        for (k = 0; k < 3; k++) {
            QD((k * 12 + 30) * 8, 20, 2, j, 0xFFFFFF);
        }
    }

    if (doprint == 2) {
        dbgTextPrintfPx(0xFFFFFF, 240, line - 8, "   60    30    20    15    12 ");
        for (i = 0; i < 24; i++) {
            s32 w;
            id = tblB[i].level;
            if (inline_fn(id, 0)) {
                goto next2;
            }
            textX = 0;
            dv = tblA[i].last_frame;
            pct = dv >> 10;
            scale = 4882;
            dbgTextPrintfPx(tblB[i].color, textX * 8, line, "(%03d)%d",
                            pct * 100 / div, pct);
            dbgTextPrintfPx(tblB[i].color, (id + 11) * 8, line,
                            tblB[i].name);
            w = pct * 48;
            j = (s32)(w / scale);
            if (j > 0) {
                s16 x;
                x = 30;
                QD(x * 8 + 1, qline + 1, w / scale, 4, 0x10101);
            }
            color = tblB[i].color;
            if ((0 < j)) {
                s16 x;
                x = 30;
                QD(x * 8, qline + 2, w / scale, 4, color);
            }
            line += 8;
            qline += 8;
        next2:
            ;
        }
        j = qline - 20;
        {
            s32 tk;
            for (tk = 0; tk < 6; tk++) {
                QD((tk * 6 + 30) * 8, 20, 2, j, 0xFFFFFF);
            }
        }
    }

    if (doprint == 5) {
        for (i = 0; i < 24; i++) {
            row = &tblB[i];
            dv = tblA[i].last_frame;
            textX = 0;
            dbgTextPrintfPx(row->color, textX * 8, line, "%d",
                            dv >> shift);
            line += 8;
            qline += 8;
        }
    }

    if (doprint == 1) {
        i = 0;
        k = 4;
        id = tblB[k].level;
        dv = tblA[k].last_frame;
        pct = dv >> 10;
        dbgTextPrintfPx(0xFFFFFF, i * 8, line, "(%03d)%d",
                        pct * 100 / div, pct);
        j = (id + 9) * 8;
        dbgTextPrintfPx(0xFFFFFF, j, line, tblB[k].name);
        k = 5;
        dv = tblA[k].last_frame;
        pct = dv >> 10;
        dbgTextPrintfPx(0xFFFFFF, i * 8, line + 8, "(%03d)%d",
                        pct * 100 / div, pct);
        dbgTextPrintfPx(0xFFFFFF, j, line + 8, tblB[k].name);
        k = 8;
        dv = tblA[k].last_frame;
        pct = dv >> 10;
        dbgTextPrintfPx(0xFFFFFF, i * 8, line + 16, "(%03d)%d",
                        pct * 100 / div, pct);
        dbgTextPrintfPx(0xFFFFFF, j, line + 16, tblB[k].name);
        k = 0;
        dv = tblA[k].last_frame;
        pct = dv >> 10;
        dbgTextPrintfPx(0xFFFFFF, i * 8, line + 24, "(%03d)%d",
                        pct * 100 / div, pct);
        dbgTextPrintfPx(0xFFFFFF, j, line + 24, tblB[k].name);
        line += 32;
        qline += 32;
    }

    if (doprint == 4) {
        for (i = 0; i < 2; i++) {
            j = 30;
            row = &tblB[i];
            dv = tblA[i].last_frame;
            pct = dv >> 10;
            scale = 4882;
            if ((s32)(pct * 48 / scale) > 0) {
                QD(j * 8 + 1, qline + 1, pct * 48 / scale, 4, 0x10101);
            }
            color = row->color;
            pct = pct * 48;
            if ((s32)(pct / 4882) > 0) {
                QD(j * 8, qline + 2, pct / scale, 4, color);
            }
            line += 8;
            qline += 8;
        }
        j = qline - 20;
        {
            s32 tk;
            for (tk = 0; tk < 6; tk++) {
                QD((tk * 6 + 30) * 8, 20, 2, j, 0xFFFFFF);
            }
        }
    }

    for (i = 74; 0 < i; i--) {
    }
    dbgTextFlagA = 0;
    return line;
}

/* TimersFYB[idx].last_frame = frame, then clear frame and count. */
void reset_timer_funcFYB(s32 idx)
{
    TimerSampleView* p = (TimerSampleView*)timer_graph_head;

    if (timers_enabled == 0) {
        return;
    }
    p[idx + 1].last_frame = p[idx].next_frame;
    p[idx].next_frame = 0;
    p[idx + 1].count = 0;
}
