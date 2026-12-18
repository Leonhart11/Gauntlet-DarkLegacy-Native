/* MSL/s_ldexp.c: 0x800E842C-0x800E844C. From sabishii-bit's Gauntlet decomp (MSL/s_ldexp.c), names mapped to this project's symbols. */
#include <types.h>


#define __HI(x) (((s32*) &(x))[0])
#define __LO(x) (((u32*) &(x))[1])

double scalbn(double x, int n);

double ldexp(double x, int n)
{
    return scalbn(x, n);
}
