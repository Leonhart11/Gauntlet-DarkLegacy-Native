/* MSL/s_copysign.c: 0x800E9F60-0x800E9F8C. From sabishii-bit's Gauntlet decomp (MSL/s_copysign.c), names mapped to this project's symbols. */
#include <types.h>


#define __HI(x) (((s32*) &(x))[0])
#define __LO(x) (((u32*) &(x))[1])

double copysign(double x, double y)
{
    __HI(x) = (__HI(x) & 0x7fffffff) | (__HI(y) & 0x80000000);
    return x;
}
