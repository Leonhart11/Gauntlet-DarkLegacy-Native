#include "types.h"
#include "game/pb/pbutils.h"
#include "game/sys/ml_mem.h"

/* pb utilities, .text 0x800C8044..0x800C8294 (Xbox PB_UTILS.OBJ: rand, srand,
 * pbRand, pbGetTime, pbSetTime, pbGetCPUTime, pbPulseTime; Xbox PB_UTILS.OBJ
 * has no stricmp). */

typedef s64 OSTime;
OSTime OSGetTime(void);
long time(long* t);


/* Xbox PB_UTILS.OBJ names: FirstTime (u8, initialised; seeds on first use),
 * sStartTime (pbSetTime stores sCPUTime - Time in it; Xbox pbSetTime is
 * 0xF bytes, the same load/sub/store), StartTime (pbPulseTime's static,
 * latched on the first measured frame), sCPUTime. */
static u8 FirstTime = 1;

u8 pbMeasureLoad = 0;
static long sStartTime;
static long sTime;
static long sCPUTime;
static u32 StartTime;
static u32 sSeed;
/* The PBGLOBAL_UTILS block PBGLOBAL.utils_p (+0x44) points to (pb_window.c);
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

u32 pbGetTime(void)
{
    return sTime;
}

void pbSetTime(long Time)
{
    sStartTime = sCPUTime - Time;
}

u32 pbGetCPUTime(void)
{
    return sCPUTime - sStartTime;
}

u32 pbPulseTime(void)
{
    sSeconds = OSGetTime() / (s64) (*(u32*) 0x800000F8 / 4 / 1000);
    sTime = sSeconds * 300000;
    sCPUTime = ((u64) (u32) sSeconds * 15720 + 500) / 1000;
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
