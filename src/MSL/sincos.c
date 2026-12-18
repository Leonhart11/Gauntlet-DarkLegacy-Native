/* MSL/sincos.c: 0x800EAAC4-0x800EAE2C. From sabishii-bit's Gauntlet decomp (MSL/sincos.c), names mapped to this project's symbols. */
/*
 * sincos.c - MSL float sin/cos (quadrant-table algorithm), named sin/cos
 * in this SDK vintage. Reference: melee MSL trigf.c.
 */
#include <types.h>

#define __HI(x) (((s32*) &(x))[0])
#define M_PI 3.141592653589793

f32 fabsf(f32 x);

static const f32 tmp_float[] = { 0.25f, 0.0232393741608f, 1.70555722434e-7f,
                                 1.86736494323e-11f };
f32 __four_over_pi_m1[] = { 0.0f, 0.0f, 0.0f, 0.0f };

/* Defined at the end of this file: defining them before cos/sin changes base-address hoisting */
extern f32 __sincos_on_quadrant[];
extern f32 __sincos_poly[];

f32 cos(f32 x)
{
    int n;
    f32 y;
    f32 ysq;
    f32 z;

    z = (2.0f / (f32) M_PI) * x;
    n = (__HI(x) & 0x80000000) ? (int) (z - 0.5f) : (int) (z + 0.5f);

    y = x - n * 2 + __four_over_pi_m1[0] * x + __four_over_pi_m1[1] * x +
        __four_over_pi_m1[2] * x + __four_over_pi_m1[3] * x;
    n &= 3;
    if (fabsf(y) < 3.45266983e-4f) {
        n <<= 1;
        return __sincos_on_quadrant[n + 1] - y * __sincos_on_quadrant[n];
    }

    ysq = y * y;
    if (n & 1) {
        n <<= 1;
        z = -((((__sincos_poly[1] * ysq + __sincos_poly[3]) * ysq +
                __sincos_poly[5]) *
                   ysq +
               __sincos_poly[7]) *
                  ysq +
              __sincos_poly[9]) *
            y;
        return z * __sincos_on_quadrant[n];
    } else {
        n <<= 1;
        z = (((__sincos_poly[0] * ysq + __sincos_poly[2]) * ysq +
              __sincos_poly[4]) *
                 ysq +
             __sincos_poly[6]) *
                ysq +
            __sincos_poly[8];
        return z * __sincos_on_quadrant[n + 1];
    }
}

f32 sin(f32 x)
{
    int n;
    f32 y;
    f32 ysq;
    f32 z;

    z = (2.0f / (f32) M_PI) * x;
    n = (__HI(x) & 0x80000000) ? (int) (z - 0.5f) : (int) (z + 0.5f);

    y = x - n * 2 + __four_over_pi_m1[0] * x + __four_over_pi_m1[1] * x +
        __four_over_pi_m1[2] * x + __four_over_pi_m1[3] * x;
    n &= 3;

    if (fabsf(y) < 3.45266983e-4f) {
        n <<= 1;
        return __sincos_on_quadrant[n] +
               (__sincos_on_quadrant[n + 1] * y * __sincos_poly[9]);
    }

    ysq = y * y;
    if (n & 1) {
        n <<= 1;
        z = (((__sincos_poly[0] * ysq + __sincos_poly[2]) * ysq +
              __sincos_poly[4]) *
                 ysq +
             __sincos_poly[6]) *
                ysq +
            __sincos_poly[8];

        return z * __sincos_on_quadrant[n];
    } else {
        n <<= 1;
        z = ((((__sincos_poly[1] * ysq + __sincos_poly[3]) * ysq +
               __sincos_poly[5]) *
                  ysq +
              __sincos_poly[7]) *
                 ysq +
             __sincos_poly[9]) *
            y;
        return z * __sincos_on_quadrant[n + 1];
    }
}

void __sinit_trigf_c(void)
{
    __four_over_pi_m1[0] = tmp_float[0];
    __four_over_pi_m1[1] = tmp_float[1];
    __four_over_pi_m1[2] = tmp_float[2];
    __four_over_pi_m1[3] = tmp_float[3];
}

__declspec(section ".ctors") void* const __sinit_trigf_c_reference = (void*) __sinit_trigf_c;

f32 __sincos_on_quadrant[] = { 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, -1.0f, -1.0f, 0.0f };
f32 __sincos_poly[] = {
    3.52876168108196e-06f,   3.0897470537638583e-07f, -0.0003259365039411932f,
    -3.65723499271553e-05f,  0.015854323282837868f,   0.002490393118932843f,
    -0.3084251284599304f,    -0.08074551075696945f,   1.0f,
    0.7853981852531433f,
};
