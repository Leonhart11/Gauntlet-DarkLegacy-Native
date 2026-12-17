/* ML_TIMER (Xbox ML_TIMER.OBJ): profiling samples and the debug timer graphs.
 * GC .text 0x800C031C..0x800C0ADC. */
#include "types.h"
#include "game/ps2/ml_text.h"
#include "game/ps2/ml_timer.h"
#include "game/mb/mb_blit.h"
#include "game/game/gamedefs.h"

/* Xbox PDB global TimerHashBlits (struct blitinst *[3], 12 bytes), which the
 * Xbox .bss also places just before TimersFYB with ML_TIMER's data. No GC code
 * reads it; the functions use its address as the pooled base for TimersFYB,
 * which MWCC does only for a static (a global definition fails main.dol). */
static struct MBBlit* TimerHashBlits[3];

/* TimersFYB: 24 platform profiling samples (TIMERFYB). */
TimerSample TimersFYB[24];

/* .sbss is laid out in reverse definition order. */
s32 timers_enabled;
TimerSample* extern_timers;
TimerDesc* extern_timerdescs;
u32 extern_num;
struct MBBlit** extern_timerblits;

/* Xbox ML_TIMER.OBJ local init_timersFYB (0x22 bytes); inlined twice in
 * TimersAddList here. Writing the two loops out instead holds the zero in r7
 * rather than r0 and changes TimersAddList. */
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
void TimersAddList(TimerSample* timers, TimerDesc* descriptors, struct MBBlit** blits, s32 count)
{
    extern_timers = timers;
    extern_timerdescs = descriptors;
    extern_timerblits = blits;
    extern_num = count;
    init_timersFYB(timers, count);
    init_timersFYB(TimersFYB, 24);
}

void TimerPrint(void)
{
    if (timers_enabled != 0) {
        TimersFYB[23].last_frame = TimersFYB[23].frame;
        TimersFYB[23].frame = 0;
        TimersFYB[23].count = 0;
    }
    timer_print(4);
}

/* TimerColor (Xbox ML_TIMER const data). */
static const u32 TimerColor[8] = {
    0x00FF0000, 0x00FF00FF, 0x0000FF00, 0x00FF00FF,
    0x0000FF00, 0x00FF00FF, 0x0000FF00, 0x00FF00FF,
};
/* timerFYB_descs (Xbox ML_TIMER.OBJ data): one TIMERDESCFYB per Xbox enum
 * timersFYB entry, .data 0x80127DE8..0x80128088. color is a packed RGB
 * value passed to dbgTextPrintfPx and MBBlitSetColor. */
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
    MBBlitSetPos(q, x, y, 1.0f);
    MBBlitSetSize(q, w, h);
    MBBlitSetColor(q, c);
}

inline int lessThan(s32 a, int b)
{
    return a < b;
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
            if (lessThan(id, 0)) {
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
    if (timers_enabled == 0) {
        return;
    }
    TimersFYB[idx].last_frame = TimersFYB[idx].frame;
    TimersFYB[idx].frame = 0;
    TimersFYB[idx].count = 0;
}
