#include "types.h"
#include "code/mb/pb_utils.h"
#include "code/mb/ml_mem.h"
#include "game/pbwindow.h"
#include "dolphin/os.h"

/* pb utilities, .text 0x800C8044..0x800C8294 (Xbox PB_UTILS.OBJ: rand, srand,
 * pbRand, pbGetCPUTime, pbSetTime, pbGetTime, pbPulseTime; Xbox PB_UTILS.OBJ
 * has no stricmp).
 * pbGetCPUTime/pbGetTime (and sCPUTime/sTime): pbGetCPUTime returns the
 * ~300 MHz count (sSeconds is milliseconds; PS2 pbGetCPUTime reads the COP0
 * cycle counter), pbGetTime the ~15.7 kHz count (PS2 pbGetTime reads timer 0,
 * counting hblanks) less the base pbSetTime sets. Xbox sizes agree (pbGetCPUTime
 * 6 bytes, a load; pbGetTime 0xC, load and subtract), and so do the PS2
 * callers: MBEndFrame and MBOX_BGLoadModel* call pbGetTime, ClockOncePerFrame
 * and pbDebugObjSStep pbGetCPUTime. */

/* C library call game/libc.h lacks */
long time(long* t);
#ifdef PLATFORM_PC
u32 host_seed(void); /* -seed N: a test run that can be repeated exactly; 0: the clock */
/* not into t: on Linux time() writes 8 bytes and a long here has 4 */
#define time(t) (host_seed() != 0 ? (long) host_seed() : time(NULL))
#endif


/* Xbox PB_UTILS.OBJ names: FirstTime (u8, initialised; seeds on first use),
 * sStartTime (pbSetTime stores sTime - Time in it; Xbox pbSetTime is
 * 0xF bytes, the same load/sub/store), StartTime (pbPulseTime's static,
 * latched on the first measured frame), sTime. */
static u8 FirstTime = 1;

u8 pbMeasureLoad = 0;
static long sStartTime;
static long sCPUTime;
static long sTime;
static u32 StartTime;
static u32 sSeed;
/* The PBGLOBAL_UTILS block PBGLOBAL.utils_p (+0x44) points to (pbResetUtils, pbInitUtils);
 * the last word of this unit's .sbss, right before pb_window's. */
u32 pb_global_utils;
u32 sSeconds;

int rand(void)
{
    long t;

    if (FirstTime) {
        sSeed = time(&t);
        FirstTime = 0;
    }
    sSeed = sSeed * 0x343FD + 0x269EC3;
    return sSeed & 0x7fff;
}

void srand(u32 seed)
{
    long t;

    if (FirstTime) {
        time(&t);
        FirstTime = 0;
    }
    sSeed = seed;
}

int stricmp(const char* a, const char* b)
{
    int ca;
    int cb;

    do {
        ca = (u8) *a;
        a++;
        if (ca >= 'A' && ca <= 'Z') {
            ca += 0x20;
        }
        cb = (u8) *b;
        b++;
        if (cb >= 'A' && cb <= 'Z') {
            cb += 0x20;
        }
    } while (ca != 0 && ca == cb);
    return ca - cb;
}

u32 pbRand(void)
{
    u8 unused1[4];
    long t;
    u8 unused2[4];

    if (FirstTime) {
        sSeed = time(&t);
        FirstTime = 0;
    }
    sSeed = sSeed * 0x343FD + 0x269EC3;
    return sSeed & 0x7fff;
}

u32 pbGetCPUTime(void)
{
    return sCPUTime;
}

void pbSetTime(long Time)
{
    sStartTime = sTime - Time;
}

u32 pbGetTime(void)
{
    return sTime - sStartTime;
}

u32 pbPulseTime(void)
{
#ifdef PLATFORM_PC /* the bus clock word at 0x800000F8 is the variable __OSBusClock on the PC */
    sSeconds = OSGetTime() / (s64) (__OSBusClock / 4 / 1000);
#else
    sSeconds = OSGetTime() / (s64) (*(u32*) 0x800000F8 / 4 / 1000);
#endif
    sCPUTime = sSeconds * 300000;
    sTime = ((u64) (u32) sSeconds * 15720 + 500) / 1000;
    if (pbMeasureLoad) {
        u32 load;
        if (StartTime == 0) {
            StartTime = sSeconds;
        }
        load = (sSeconds - StartTime) * 3;
        pbLoad = load / 0x32;
        return load;
    }
    /* Non-measure path falls off the end: hands back whatever residue is in
     * r3 (matches retail's uninitialized return). */
}

/* 0x800C8294 */
void pbResetUtils(void)
{
    PBGLOBAL* g = pbg;

    if (g->utils_p != 0) {
        return;
    }
    g->utils_p = &pb_global_utils;
}

/* 0x800C82B0 */
void pbInitUtils(void)
{
    pbg->utils_p = &pb_global_utils;
}
