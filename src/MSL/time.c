/* MSL/time.c: 0x800E81A8-0x800E81E0. From sabishii-bit's Gauntlet decomp (MSL/time.c), names mapped to this project's symbols. */
#include <types.h>

typedef unsigned long time_t;

time_t __get_time(void);

time_t time(time_t* timer)
{
    time_t t = __get_time();

    if (timer != 0) {
        *timer = t;
    }
    return t;
}
