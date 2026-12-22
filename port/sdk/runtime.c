/* PC version of the CodeWarrior runtime and the few SDK globals the game names directly. */
#include "types.h"
#include <dolphin/os.h>
#include <dolphin/demo.h>
#include <math.h>

/* low-memory clock word (0x800000F8 on the GameCube): the bus clock, 162 MHz */
u32 __OSBusClock = 162000000;
volatile OSHeapHandle __OSCurrHeap = -1;
OSHeapHandle DemoHeap;

/* MSL's internal maths entry points, which the game calls by these names */
f64 __sin(f64 x) { return sin(x); }
f64 __cos(f64 x) { return cos(x); }
double __atan(double x) { return atan(x); }

/* CodeWarrior's conversion helpers, called by name in psfx.c, mb_poly.c and mb_blit.c */
long long __cvt_dbl_usll(double x) { return (long long)(unsigned long long)x; }
f32 __cvt_sll_flt(long long x) { return (f32)x; }
u32 __cvt_fp2unsigned(f64 x) { return x <= 0.0 ? 0 : x >= 4294967295.0 ? 0xFFFFFFFFu : (u32)x; }

/* float maths the game declares itself (see port/include/pc_prelude.h); controls.c defines sqrtf */
f32 sinf(f32 x) { return (f32)sin(x); }
f32 cosf(f32 x) { return (f32)cos(x); }
f32 atan2f(f32 y, f32 x) { return (f32)atan2(y, x); }
