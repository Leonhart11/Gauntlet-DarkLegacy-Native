/* Midway float math: Xbox ML_FMATH.OBJ. .text 0x800BCAAC..0x800BE964, 45
 * functions in roughly the reverse of the Xbox object's order: matrix
 * build/copy/multiply/invert, yaw/pitch/roll rotations, body/world vector
 * transforms, PYR/YPR/RYP Euler conversions, angle helpers and the RNG
 * (RandInt/Random over pbRand, Randomize = srand). MulMat4 and CopyMat4 call
 * the mat44 C++ functions in g3d/g3dMath3D.cpp. */
#include "types.h"
#include "game/ps2/ml_fmath.h"
#include "game/ps2/ml_ffsincos.h"
#include "game/ps2/mathfunc.h"
#include "game/pb/pbutils.h"

/* .sbss (emitted in reverse definition order) */
f32 sYawSin;
f32 sYawCos;
u32 sRandom;
extern f64 sqrt(f64 x);
extern f64 __fabs(f64 x);
extern f64 __frsqrte(f64 x);
extern f32 sin(f32 x);
extern f32 cos(f32 x);
extern f32 atan2(f32 y, f32 x);
/* g3d/g3dMath3D.cpp, by mangled C++ name; that unit has no header. */
extern void mat44Mult__FR5mat44R5mat44R5mat44(f32* dst, f32* lhs, f32* rhs);
extern void __as__5mat44FRC5mat44(f32* dst, const f32* src);
/* .data: shared unit vectors and basis matrices */
f32 gZeroVector[4] = {0.0f, 0.0f, 0.0f, 0.0f};
f32 gOneVector[4] = {1.0f, 1.0f, 1.0f, 0.0f};
f32 gYAxis[4] = {0.0f, 1.0f, 0.0f, 0.0f};
f32 gNegXAxis[4] = {-1.0f, 0.0f, 0.0f, 0.0f};
f32 gZAxis[4] = {0.0f, 0.0f, 1.0f, 0.0f};
f32 gNegZAxis[4] = {0.0f, 0.0f, -1.0f, 0.0f};
f32 gIdentityMatrix[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f,
};
f32 gFlipYZMatrix[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, -1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, -1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f,
};


/* 0x800BCAAC - piecewise square-root approximation */
f32 smallsqrt(f32 value)
{
    if (value <= 0.0001)
        return 0.0f;
    if (value <= 0.5) {
        if (value <= 0.25) {
            if (value <= 0.125)
                return (f32)(2.8284 * value);
            return (f32)(1.1716 * value + 0.2071);
        }
        return (f32)(0.8284 * value + 0.2929);
    }
    return (f32)(0.5858 * (value - 0.5) + 0.7071);
}

/* 0x800BCB44 - fast two-dimensional distance approximation */
f32 fqdist(f32 x, f32 y)
{
    f32 hi;

    if (x < 0.0)
        x = -x;
    if (y < 0.0)
        y = -y;
    if (x < 0.0001)
        return y;
    if (y < 0.0001)
        return x;

    if (x >= y) {
        hi = x;
    } else {
        hi = y;
        y = x;
    }

    if (y <= 0.5 * hi) {
        if (y <= 0.25 * hi) {
            if (y <= 0.125 * hi)
                return (f32)(0.064 * y + hi);
            return (f32)(0.124 * y + hi);
        }
        if (y <= 0.375 * hi)
            return (f32)(0.181 * y + hi);
        return (f32)(0.236 * y + hi);
    }
    if (y <= 0.75 * hi) {
        if (y <= 0.625 * hi)
            return (f32)(0.287 * y + hi);
        return (f32)(0.333 * y + hi);
    }
    if (y <= 0.875 * hi)
        return (f32)(0.376 * y + hi);
    return (f32)(0.414 * y + hi);
}

/* 0x800BCCA8 */
u32 RandInt(u32 n) {
    sRandom = pbRand();
    return sRandom % n;
}

/* 0x800BCCE8 */
f32 Random(f32 scale) {
    sRandom = pbRand();
    return (sRandom & 0x7FFF) * scale / 32767.0;
}

/* 0x800BCD48 */
void Randomize(u32 seed) {
    srand(seed);
}

/* 0x800BCD68 - extract yaw/pitch/roll angles from a 4x4 matrix. */
void ExtractYPR(const f32* matrix, f32* angles)
{
    f32 absValue = matrix[9];
    u8 unused[48];
    f32 angle2;
    f32 angle0;
    f32 angle1;
    f32 magnitude;
    f32 r;
    f32 y;
    f32 x;

    *(u32*)&absValue &= 0x7FFFFFFF;
    if (__fabs(1.0 - absValue) < 0.0001) {
        f64 lockedAngle;
        angle1 = atan2(-matrix[2], matrix[0]);
        if (matrix[9] > 0.0f) {
            lockedAngle = 1.570796327;
        } else {
            lockedAngle = -1.570796327;
        }
        angle0 = lockedAngle;
        angle2 = 0.0f;
    } else {
        angle2 = atan2(-matrix[1], matrix[5]);
        magnitude = cos(angle2);
        if (0.0 == magnitude) {
            if (angle2 > 0.0) {
                f32 a = -matrix[1];
                r = atan2(matrix[9], a);
                x = -matrix[4];
                y = matrix[6];
                angle0 = r;
                angle1 = atan2(y, x);
            } else {
                f32 rr;
                f32 yy;
                x = matrix[1];
                rr = atan2(matrix[9], x);
                yy = matrix[6];
                yy = -yy;
                x = matrix[4];
                angle0 = rr;
                angle1 = atan2(yy, x);
            }
        } else {
            f32 yy;
            f32 rr;
            magnitude = matrix[5] / magnitude;
            y = matrix[9];
            rr = atan2(y, magnitude);
            yy = matrix[8];
            x = matrix[10];
            yy = yy / magnitude;
            x = x / magnitude;
            angle0 = rr;
            angle1 = atan2(yy, x);
        }
    }
    angles[0] = angle0;
    angles[1] = angle1;
    angles[2] = angle2;
}

/* 0x800BCED8 - extract pitch/yaw/roll angles from a 4x4 matrix. */
void ExtractPYR(const f32* matrix, f32* angles)
{
    f32 absValue = matrix[2];
    u8 unused[48];
    f32 angle0;
    f32 angle1;
    f32 angle2;
    f32 magnitude;
    f32 y;
    f32 x;
    f32 r;

    *(u32*)&absValue &= 0x7FFFFFFF;
    if (__fabs(1.0 - absValue) < 0.0001) {
        f64 lockedAngle;
        f32 s = matrix[5];
        angle0 = atan2(matrix[9], s);
        if (matrix[2] > 0.0f) {
            lockedAngle = -1.570796327;
        } else {
            lockedAngle = 1.570796327;
        }
        angle1 = lockedAngle;
        angle2 = 0.0f;
    } else {
        angle0 = atan2(-matrix[6], matrix[10]);
        magnitude = cos(angle0);
        if (0.0 == magnitude) {
            if (angle0 > 0.0) {
                f32 a = -matrix[6];
                angle1 = atan2(-matrix[2], a);
                y = matrix[8];
                x = matrix[9];
                y = -y;
                x = -x;
                angle2 = atan2(y, x);
            } else {
                r = atan2(-matrix[2], matrix[6]);
                x = matrix[9];
                y = matrix[8];
                angle1 = r;
                angle2 = atan2(y, x);
            }
        } else {
            magnitude = matrix[10] / magnitude;
            y = -matrix[2];
            r = atan2(y, magnitude);
            y = matrix[1];
            x = matrix[0];
            y = -y;
            x = x / magnitude;
            y = y / magnitude;
            angle1 = r;
            angle2 = atan2(y, x);
        }
    }
    angles[0] = angle0;
    angles[1] = angle1;
    angles[2] = angle2;
}

/* 0x800BD050 */
void CreateYPRMatrix(f32* matrix, const f32* angles)
{
    f32 c0, s0, c1, s1, c2, s2;
    f32 a, b;

    c0 = ffcos(angles[0]);
    s0 = -ffsin(angles[0]);
    c1 = ffcos(angles[1]);
    s1 = -ffsin(angles[1]);
    c2 = ffcos(angles[2]);
    s2 = -ffsin(angles[2]);
    a = s1 * s0;
    b = c1 * s0;

    matrix[0] = c1 * c2 - a * s2;
    matrix[4] = -c1 * s2 - a * c2;
    matrix[8] = -s1 * c0;
    matrix[1] = c0 * s2;
    matrix[5] = c0 * c2;
    matrix[9] = -s0;
    matrix[2] = s1 * c2 + b * s2;
    matrix[6] = -s1 * s2 + b * c2;
    matrix[10] = c1 * c0;
    matrix[3] = 0.0f;
    matrix[7] = 0.0f;
    matrix[11] = 0.0f;
    matrix[15] = 1.0f;
}

/* 0x800BD154 */
void CreateRYPMatrix(f32* matrix, const f32* angles)
{
    u8 unused[8];
    f32 c0 = ffcos(angles[0]);
    f32 s0 = -ffsin(angles[0]);
    f32 c1 = ffcos(angles[1]);
    f32 s1 = -ffsin(angles[1]);
    f32 c2 = ffcos(angles[2]);
    f32 b;
    f32 s2 = -ffsin(angles[2]);
    f32 a = -c2 * s1;
    b = -s2 * s1;

    matrix[0] = c2 * c1;
    matrix[4] = -s2 * c0 + a * s0;
    matrix[8] = s2 * s0 + a * c0;
    matrix[1] = s2 * c1;
    matrix[5] = c2 * c0 + b * s0;
    matrix[9] = -c2 * s0 + b * c0;
    matrix[2] = s1;
    matrix[6] = c1 * s0;
    matrix[10] = c1 * c0;
    matrix[3] = 0.0f;
    matrix[7] = 0.0f;
    matrix[11] = 0.0f;
    matrix[15] = 1.0f;
}

/* 0x800BD254 */
void CreatePYRMatrix(f32* matrix, const f32* angles)
{
    f32 b, c0, s0, c1, s1, c2, s2;

    c0 = ffcos(angles[0]);
    s0 = -ffsin(angles[0]);
    c1 = ffcos(angles[1]);
    s1 = -ffsin(angles[1]);
    c2 = ffcos(angles[2]);
    s2 = -ffsin(angles[2]);
    matrix[0] = c1 * c2;
    matrix[4] = -c1 * s2;
    matrix[8] = -s1;
    {
        f32 a = s0 * s1;

        matrix[1] = -a * c2 + c0 * s2;
        matrix[5] = a * s2 + c0 * c2;
    }
    matrix[9] = -s0 * c1;
    b = c0 * s1;
    matrix[2] = b * c2 + s0 * s2;
    matrix[6] = b * -s2 + s0 * c2;
    matrix[10] = c0 * c1;
    matrix[3] = 0.0f;
    matrix[7] = 0.0f;
    matrix[11] = 0.0f;
    matrix[15] = 1.0f;
}

/* 0x800BD360 */
f32 AddAngle(f32 angle, f32 amount)
{
    f64 twoPi;

    angle += amount;
    twoPi = 6.283185308;
    while (angle > 3.141592654) {
        angle -= twoPi;
    }
    twoPi = 6.283185308;
    while (angle <= -3.141592654) {
        angle += twoPi;
    }
    return angle;
}

/* 0x800BD3A4 */
f32 SubAngle(f32 angle, f32 amount)
{
    f64 twoPi;

    angle -= amount;
    twoPi = 6.283185308;
    while (angle > 3.141592654) {
        angle -= twoPi;
    }
    twoPi = 6.283185308;
    while (angle <= -3.141592654) {
        angle += twoPi;
    }
    return angle;
}

/* 0x800BD3E8 */
f32 FixAngle(f32 angle)
{
    f64 twoPi;

    twoPi = 6.283185308;
    while (angle > 3.141592654) {
        angle -= twoPi;
    }
    twoPi = 6.283185308;
    while (angle <= -3.141592654) {
        angle += twoPi;
    }
    return angle;
}

/* 0x800BD428 */
void GetYawPitch(const f32* vector, f32* yaw, f32* pitch)
{
    u8 unused[8];
    f32 z = vector[2];
    f32 x = vector[0];
    f32 distance;

    *yaw = atan2(x, z);
    distance = fqdist(vector[0], vector[2]);
    *pitch = atan2(vector[1], distance);
}

static inline void createDirNormalize(f32* vector, volatile f32* root)
{
    f32 length = vector[0] * vector[0] + vector[1] * vector[1] +
                 vector[2] * vector[2];
    f32 scale;

    if (length > 0.0f) {
        f64 half = 0.5;
        f64 three = 3.0;
        f64 guess = __frsqrte(length);
        guess = half * guess * (three - guess * guess * length);
        guess = half * guess * (three - guess * guess * length);
        guess = half * guess * (three - guess * guess * length);
        *root = (f32)(length *
                      (half * guess * (three - guess * guess * length)));
        length = *root;
    }
    if ((f64)length <= 0.0) {
        scale = 1.0f;
    } else {
        scale = (f32)(1.0 / length);
    }
    vector[0] *= scale;
    vector[1] *= scale;
    vector[2] *= scale;
}

/* 0x800BD488 */
/* needs opt_propagation off: without it CreateDirMatrix's stack frame grows from 64 to 104 bytes (all spill slots move) ; no pragma-free source found */
#pragma opt_propagation off
void CreateDirMatrix(f32* matrix, f32* direction, f32* up)
{
    f32 angles[3];
    f32 distance;
    u8 unused[8];
    f32 length2;
    volatile f32 directionRoot;
    volatile f32 upRoot;
    u8 rootPad[8];

    length2 = direction[0] * direction[0] +
              direction[1] * direction[1] +
              direction[2] * direction[2];
    if ((f64)length2 < 0.001) {
        sceSamp0CopyMatrix34((f32 (*)[4]) matrix, (f32 (*)[4]) gIdentityMatrix);
        matrix[15] = 1.0f;
        return;
    }
    if (up == 0) {
        distance = fqdist(direction[0], direction[2]);
        angles[0] = (f32)(0.5 * atan2(direction[1], distance));
        distance = direction[2];
        angles[1] = atan2(direction[0], distance);
        angles[2] = 0.0f;
        CreateYPRMatrix(matrix, angles);
        return;
    }

    matrix[8] = direction[0];
    matrix[9] = direction[1];
    matrix[10] = direction[2];
    createDirNormalize(&matrix[8], &directionRoot);

    matrix[4] = matrix[9] * up[2] - matrix[10] * up[1];
    matrix[5] = matrix[10] * up[0] - matrix[8] * up[2];
    matrix[6] = matrix[8] * up[1] - matrix[9] * up[0];
    createDirNormalize(&matrix[4], &upRoot);

    matrix[0] = matrix[5] * matrix[10] - matrix[6] * matrix[9];
    matrix[1] = matrix[6] * matrix[8] - matrix[4] * matrix[10];
    matrix[2] = matrix[4] * matrix[9] - matrix[5] * matrix[8];
    matrix[3] = 0.0f;
    matrix[7] = 0.0f;
    matrix[11] = 0.0f;
    matrix[15] = 1.0f;
}
#pragma opt_propagation reset

/* 0x800BD7C4 */
void ReflectVector2D(const f32* vector, const f32* normal, f32* out)
{
    f32 scale = (f32)(2.0 * -(vector[0] * normal[0] +
                              vector[2] * normal[2]));
    out[0] = vector[0] + normal[0] * scale;
    out[2] = vector[2] + normal[2] * scale;
}

/* 0x800BD804 */
void ReflectVector(const f32* vector, const f32* normal, f32* out)
{
    f32 scale =
        (f32)(2.0 * -(vector[0] * normal[0] + vector[1] * normal[1] +
                      vector[2] * normal[2]));
    out[0] = vector[0] + normal[0] * scale;
    out[1] = vector[1] + normal[1] * scale;
    out[2] = vector[2] + normal[2] * scale;
}

/* 0x800BD860 */
f64 SlowNormalVector2D(f32* vector)
{
    f32 magnitude = vector[0] * vector[0] + vector[2] * vector[2];
    f64 original = magnitude;
    f64 length;
    f32 scale;
    u8 unused[8];
    volatile f32 root;

    if (magnitude > 0.0f) {
        f64 guess = __frsqrte(original);
        guess = 0.5 * guess * (3.0 - original * (guess * guess));
        guess = 0.5 * guess * (3.0 - original * (guess * guess));
        guess = 0.5 * guess * (3.0 - original * (guess * guess));
        root = (f32)(original *
                     (0.5 * guess * (3.0 - original * (guess * guess))));
        length = root;
    } else {
        length = original;
    }
    if (length <= 0.0)
        scale = 1.0f;
    else
        scale = (f32)(1.0 / length);
    vector[0] *= scale;
    vector[1] = 0.0f;
    vector[2] *= scale;
    return length;
}

/* 0x800BD938 */
f32 NormalVector2D(f32* vector)
{
    f32 length = fqdist(vector[0], vector[2]);
    f32 scale = 1.0f;

    if ((f64)length <= 0.0)
        scale = 1.0f;
    else
        scale = (f32)(1.0 / length);
    vector[0] *= scale;
    vector[1] = 0.0f;
    vector[2] *= scale;
    return length;
}

/* 0x800BD9B0 */
f64 SlowNormalVector(f32* vector)
{
    f32 magnitude = vector[0] * vector[0] + vector[1] * vector[1] +
                    vector[2] * vector[2];
    f64 original = magnitude;
    f64 length;
    f32 scale;
    u8 unused[8];
    volatile f32 root;

    if (magnitude > 0.0f) {
        f64 guess = __frsqrte(original);
        guess = 0.5 * guess * (3.0 - original * (guess * guess));
        guess = 0.5 * guess * (3.0 - original * (guess * guess));
        guess = 0.5 * guess * (3.0 - original * (guess * guess));
        root = (f32)(original *
                     (0.5 * guess * (3.0 - original * (guess * guess))));
        length = root;
    } else {
        length = original;
    }
    if (length <= 0.0)
        scale = 1.0f;
    else
        scale = (f32)(1.0 / length);
    vector[0] *= scale;
    vector[1] *= scale;
    vector[2] *= scale;
    return length;
}

/* 0x800BDA98 */
f32 NormalVector(f32* vector)
{
    f32 length = fqdist(fqdist(vector[0], vector[2]), vector[1]);
    f32 scale = 1.0f;

    if ((f64)length <= 0.0)
        scale = 1.0f;
    else
        scale = (f32)(1.0 / length);
    vector[0] *= scale;
    vector[1] *= scale;
    vector[2] *= scale;
    return length;
}

/* 0x800BDB1C */
void MulBodyVecMat4(const f32* vector, f32* out, const f32* matrix)
{
    f32 x = vector[0] - matrix[12];
    f32 y = vector[1] - matrix[13];
    f32 z = vector[2] - matrix[14];

    out[0] = x * matrix[0] + y * matrix[1] + z * matrix[2];
    out[1] = x * matrix[4] + y * matrix[5] + z * matrix[6];
    out[2] = x * matrix[8] + y * matrix[9] + z * matrix[10];
}

/* 0x800BDB98 */
void MulVec4Mat3(const f32* vector, f32* out, const f32* matrix)
{
    f32 x = vector[0];
    f32 y = vector[1];
    f32 z = vector[2];

    out[0] = x * matrix[0] + y * matrix[4] + z * matrix[8];
    out[1] = x * matrix[1] + y * matrix[5] + z * matrix[9];
    out[2] = x * matrix[2] + y * matrix[6] + z * matrix[10];
}

/* 0x800BDBFC */
void MulVecMat3(const f32* vector, f32* out, const f32* matrix)
{
    f32 x = vector[0];
    f32 y = vector[1];
    f32 z = vector[2];

    out[0] = x * matrix[0] + y * matrix[4] + z * matrix[8];
    out[1] = x * matrix[1] + y * matrix[5] + z * matrix[9];
    out[2] = x * matrix[2] + y * matrix[6] + z * matrix[10];
}

/* 0x800BDC60 */
void MulVec4Mat4(const f32* vector, f32* out, const f32* matrix)
{
    f32 x = vector[0];
    f32 y = vector[1];
    f32 z = vector[2];

    out[0] = x * matrix[0] + y * matrix[4] + z * matrix[8] + matrix[12];
    out[1] = x * matrix[1] + y * matrix[5] + z * matrix[9] + matrix[13];
    out[2] = x * matrix[2] + y * matrix[6] + z * matrix[10] + matrix[14];
    out[3] = x * matrix[3] + y * matrix[7] + z * matrix[11] + matrix[15];
}

/* 0x800BDD00 */
void MulVecMat4(const f32* vector, f32* out, const f32* matrix)
{
    f32 x = vector[0];
    f32 y = vector[1];
    f32 z = vector[2];

    out[0] = x * matrix[0] + y * matrix[4] + z * matrix[8] + matrix[12];
    out[1] = x * matrix[1] + y * matrix[5] + z * matrix[9] + matrix[13];
    out[2] = x * matrix[2] + y * matrix[6] + z * matrix[10] + matrix[14];
}

/* Xbox ML_FMATH sinfyb/cosfyb (0xD bytes each, no GC symbol: inlined). */
static inline f32 sinfyb(f32 x)
{
    return sin(x);
}

static inline f32 cosfyb(f32 x)
{
    return cos(x);
}

/* Pitch a unit direction vector by angle, keeping its x:z direction. */
void PitchVec3(const f32* vector, f32* out, f32 angle)
{
    f32 x = vector[0];
    f32 y = vector[1];
    f32 z = vector[2];
    f32 c = cosfyb(angle);
    f32 s = sinfyb(angle);

    out[0] = s * (x * y) + x * c;
    out[1] = y * c + s * (-(x * x + z * z));
    out[2] = s * (y * z) + z * c;
}

/* Rotate a vector around the world Y axis. */
void YawVec3(const f32* vector, f32* out, f32 angle)
{
    f32 x = vector[0];
    f32 z = vector[2];
    f32 c = cosfyb(angle);
    f32 s = sinfyb(angle);

    out[0] = x * c - z * s;
    out[1] = vector[1];
    out[2] = z * c + x * s;
}

/* 0x800BDE80 */
void WorldVector(const f32* vector, f32* out, const f32* matrix)
{
    f32 x = vector[0];
    f32 y = vector[1];
    f32 z = vector[2];

    out[0] = x * matrix[0] + y * matrix[4] + z * matrix[8];
    out[1] = x * matrix[1] + y * matrix[5] + z * matrix[9];
    out[2] = x * matrix[2] + y * matrix[6] + z * matrix[10];
}

/* 0x800BDEE4 */
void BodyVector(const f32* vector, f32* out, const f32* matrix)
{
    f32 x = vector[0];
    f32 y = vector[1];
    f32 z = vector[2];

    out[0] = x * matrix[0] + y * matrix[1] + z * matrix[2];
    out[1] = x * matrix[4] + y * matrix[5] + z * matrix[6];
    out[2] = x * matrix[8] + y * matrix[9] + z * matrix[10];
}

/* out = lhs * rhs over the upper-left 3x3 (element r*4+c); sets lhs[15] and
 * rhs[15] to 1. */
void MulMat3(f32* lhs, f32* rhs, f32* out)
{
    f32 b0, b1, b2, b4, b5, b6, b8, b9, b10;
    f32 t2, t1, t0, u;
    f32 a0, a2, c0, c2, d0, d2;
    f32 a1;

    lhs[15] = rhs[15] = 1.0f;
    b4 = rhs[4];
    a1 = lhs[1];
    b5 = rhs[5];
    b0 = rhs[0];
    a0 = lhs[0];
    b6 = rhs[6];
    b1 = rhs[1];
    b2 = rhs[2];
    b8 = rhs[8];
    a2 = lhs[2];
    b9 = rhs[9];
    b10 = rhs[10];
    u = a1 * b4;
    t1 = a1 * b5;
    t0 = u + a0 * b0;
    t2 = a1 * b6;
    t1 += a0 * b1;
    t0 += a2 * b8;
    t2 += a0 * b2;
    t1 += a2 * b9;
    out[0] = t0;
    t2 += a2 * b10;
    out[1] = t1;
    out[2] = t2;
    a1 = lhs[5];
    c0 = lhs[4];
    c2 = lhs[6];
    t0 = a1 * b4;
    t1 = a1 * b5;
    t2 = a1 * b6;
    t0 += c0 * b0;
    t1 += c0 * b1;
    t2 += c0 * b2;
    t0 += c2 * b8;
    t1 += c2 * b9;
    t2 += c2 * b10;
    out[4] = t0;
    out[5] = t1;
    out[6] = t2;
    a1 = lhs[9];
    d0 = lhs[8];
    d2 = lhs[10];
    t0 = a1 * b4;
    t1 = a1 * b5;
    t2 = a1 * b6;
    t0 += d0 * b0;
    t1 += d0 * b1;
    t2 += d0 * b2;
    t0 += d2 * b8;
    t1 += d2 * b9;
    t2 += d2 * b10;
    out[8] = t0;
    out[9] = t1;
    out[10] = t2;
}

static inline f32 mlSqrtAccurate(f32 value)
{
    volatile f32 result;

    if (value > 0.0f) {
        f64 guess = __frsqrte((f64)value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        result = (f32)(value * guess);
        return result;
    }
    return value;
}

/* out[i] = length of column i of the upper-left 3x3: m[i], m[4+i], m[8+i]. */
void ExtractScaleMat4(const f32* matrix, f32* out)
{
    out[0] = mlSqrtAccurate(matrix[0] * matrix[0] + matrix[4] * matrix[4] +
                            matrix[8] * matrix[8]);
    out[1] = mlSqrtAccurate(matrix[1] * matrix[1] + matrix[5] * matrix[5] +
                            matrix[9] * matrix[9]);
    out[2] = mlSqrtAccurate(matrix[2] * matrix[2] + matrix[6] * matrix[6] +
                            matrix[10] * matrix[10]);
}

/* out = rhs * lhs with rhs rows 0..2 first scaled by scale[0..2]; the
 * translation row is rhs's times lhs plus lhs's. Sets lhs[15], rhs[15] and
 * scale[3] to 1. */
void MulMat4Scale(f32* lhs, f32* rhs, f32* out, f32* scale)
{
    f32 a0;
    f32 a1;
    f32 a2;
    f32 a4;
    f32 a5;
    f32 a6;
    f32 a8;
    f32 a9;
    f32 a10;
    f32 b0;
    f32 b1;
    f32 b2;
    f32 s;

    lhs[15] = 1.0f;
    rhs[15] = 1.0f;
    scale[3] = 1.0f;

    s = scale[0];
    b1 = rhs[0] * s;
    b0 = rhs[1] * s;
    a4 = lhs[4];
    a5 = lhs[5];
    b2 = rhs[2] * s;
    a0 = lhs[0];
    a6 = lhs[6];
    a1 = lhs[1];
    a8 = lhs[8];
    a2 = lhs[2];
    a9 = lhs[9];
    a10 = lhs[10];
    out[0] = b1 * a0 + b0 * a4 + b2 * a8;
    out[1] = b1 * a1 + b0 * a5 + b2 * a9;
    out[2] = b1 * a2 + b0 * a6 + b2 * a10;

    s = scale[1];
    b1 = rhs[4] * s;
    b0 = rhs[5] * s;
    b2 = rhs[6] * s;
    out[4] = b1 * a0 + b0 * a4 + b2 * a8;
    out[5] = b1 * a1 + b0 * a5 + b2 * a9;
    out[6] = b1 * a2 + b0 * a6 + b2 * a10;

    s = scale[2];
    b1 = rhs[8] * s;
    b0 = rhs[9] * s;
    b2 = rhs[10] * s;
    out[8] = b1 * a0 + b0 * a4 + b2 * a8;
    out[9] = b1 * a1 + b0 * a5 + b2 * a9;
    out[10] = b1 * a2 + b0 * a6 + b2 * a10;

    b1 = rhs[12];
    b0 = rhs[13];
    b2 = rhs[14];
    out[12] = b1 * a0 + b0 * a4 + b2 * a8 + lhs[12];
    out[13] = b1 * a1 + b0 * a5 + b2 * a9 + lhs[13];
    out[14] = b1 * a2 + b0 * a6 + b2 * a10 + lhs[14];
}

/* 0x800BE360 */
void MulMat4(f32* lhs, f32* rhs, f32* out)
{
    lhs[15] = 1.0f;
    rhs[15] = 1.0f;
    mat44Mult__FR5mat44R5mat44R5mat44(out, lhs, rhs);
}

/* Rotate rows 0 and 1 (x and y axes) by angle: roll about the matrix's own z
 * axis. |angle| < 0.0001 leaves it unchanged; the same holds for the five
 * functions below. */
/* needs opt_propagation off: without it RollMat3's stack frame grows from 64 to 72 bytes (magnitude slot 24 -> 32) ; no pragma-free source found */
#pragma opt_propagation off
void RollMat3(f32* matrix, f32 angle)
{
    u8 unused0[8];
    f32 magnitude = angle;
    u8 unused1[8];
    s32 i;

    *(u32*)&magnitude &= 0x7FFFFFFF;
    if ((f64)magnitude < 0.0001)
        return;
    {
        f32 s = sin(angle);
        f32 c = cos(angle);
        for (i = 0; i < 3; i++) {
            f32 a = matrix[i];
            f32 b = matrix[4 + i];
            f32 newB;
            f32 newA;
            newA = c * a - b * s;
            newB = b * c + s * a;
            matrix[4 + i] = newB;
            matrix[i] = newA;
        }
    }
}
#pragma opt_propagation reset

/* Rotate rows 1 and 2 (y and z axes): pitch about the matrix's own x axis. */
/* needs opt_propagation off: without it PitchMat3's stack frame grows from 64 to 72 bytes (magnitude slot 24 -> 32) ; no pragma-free source found */
#pragma opt_propagation off
void PitchMat3(f32* matrix, f32 angle)
{
    u8 unused0[8];
    f32 magnitude = angle;
    u8 unused1[8];
    s32 i;

    *(u32*)&magnitude &= 0x7FFFFFFF;
    if ((f64)magnitude < 0.0001)
        return;
    {
        f32 s = sin(angle);
        f32 c = cos(angle);
        for (i = 0; i < 3; i++) {
            f32 a = matrix[4 + i];
            f32 b = matrix[8 + i];
            f32 newB;
            f32 newA;
            newA = a * c - b * s;
            newB = b * c + a * s;
            matrix[8 + i] = newB;
            matrix[4 + i] = newA;
        }
    }
}
#pragma opt_propagation reset

/* Rotate rows 0 and 2 (x and z axes): yaw about the matrix's own y axis; leaves
 * sin and cos in sYawSin and sYawCos. */
/* needs opt_propagation off: without it YawMat3's stack frame grows from 48 to 56 bytes (magnitude slot 24 -> 36) ; no pragma-free source found */
#pragma opt_propagation off
void YawMat3(f32* matrix, f32 angle)
{
    f32 magnitude = angle;
    u8 unused1[8];
    s32 i;

    *(u32*)&magnitude &= 0x7FFFFFFF;
    if ((f64)magnitude < 0.0001)
        return;
    sYawSin = sin(angle);
    sYawCos = cos(angle);
    for (i = 0; i < 3; i++) {
        f32 s;
        f32 a;
        f32 c;
        f32 b;
        f32 newB;
        f32 newA;

        s = sYawSin;
        c = sYawCos;
        a = matrix[i];
        b = matrix[8 + i];
        newA = c * a - b * s;
        newB = b * c + s * a;

        matrix[8 + i] = newB;
        matrix[i] = newA;
    }
}
#pragma opt_propagation reset

/* Rotate columns 0 and 1 of each row: roll about the world z axis. */
/* needs opt_propagation off: without it WRollMat3's stack frame grows from 64 to 72 bytes (magnitude slot 24 -> 32) ; no pragma-free source found */
#pragma opt_propagation off
void WRollMat3(f32* matrix, f32 angle)
{
    u8 unused0[8];
    f32 magnitude;
    u8 unused1[8];
    s32 row;

    magnitude = angle;
    *(u32*)&magnitude &= 0x7FFFFFFF;
    if ((f64)magnitude < 0.0001)
        return;
    {
        f32 s = sin(angle);
        f32 c = cos(angle);
        for (row = 0; row < 3; row++) {
            f32* v = matrix + row * 4;
            f32 a = v[0];
            f32 b = v[1];
            f32 newB;
            f32 newA;
            newA = c * a - s * b;
            newB = c * b + s * a;
            v[1] = newB;
            v[0] = newA;
        }
    }
}
#pragma opt_propagation reset

/* Rotate columns 1 and 2 of each row: pitch about the world x axis. */
/* needs opt_propagation off: without it WPitchMat3's stack frame grows from 64 to 72 bytes (magnitude slot 24 -> 32) ; no pragma-free source found */
#pragma opt_propagation off
void WPitchMat3(f32* matrix, f32 angle)
{
    u8 unused0[8];
    f32 magnitude = angle;
    u8 unused1[8];
    s32 row;

    *(u32*)&magnitude &= 0x7FFFFFFF;
    if ((f64)magnitude < 0.0001)
        return;
    {
        f32 s = sin(angle);
        f32 c = cos(angle);
        for (row = 0; row < 3; row++) {
            f32 a = matrix[row * 4 + 1];
            f32 b = matrix[row * 4 + 2];
            f32 newB;
            f32 newA;
            newA = c * a - s * b;
            newB = c * b + s * a;
            matrix[row * 4 + 2] = newB;
            matrix[row * 4 + 1] = newA;
        }
    }
}
#pragma opt_propagation reset

/* Rotate columns 0 and 2 of each row: yaw about the world y axis. */
/* needs opt_propagation off: without it WYawMat3's stack frame grows from 64 to 72 bytes (magnitude slot 24 -> 32) ; no pragma-free source found */
#pragma opt_propagation off
void WYawMat3(f32* matrix, f32 angle)
{
    u8 unused0[8];
    f32 magnitude = angle;
    u8 unused1[8];
    s32 row;

    *(u32*)&magnitude &= 0x7FFFFFFF;
    if ((f64)magnitude < 0.0001)
        return;
    {
        f32 s = sin(angle);
        f32 c = cos(angle);
        for (row = 0; row < 3; row++) {
            f32* v = matrix + row * 4;
            f32 a = v[0];
            f32 b = v[2];
            f32 newB;
            f32 newA;
            newA = c * a - s * b;
            newB = c * b + s * a;
            v[2] = newB;
            v[0] = newA;
        }
    }
}
#pragma opt_propagation reset

/* 0x800BE79C */
void ScaleMat3Vec3(const f32* matrix, f32* out, const f32* scale)
{
    const f32 (*src)[4] = (const f32 (*)[4])matrix;
    f32 (*dst)[4] = (f32 (*)[4])out;
    s32 row;
    s32 column;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++)
            dst[row][column] = src[row][column] * scale[column];
    }
}

/* Invert an orthonormal affine transform. */
void InvertMat4(const f32* matrix, f32* out)
{
    f32 dot;

    sceSamp0TransposeMatrix((f32 (*)[4]) out, (f32 (*)[4]) matrix);
    out[3] = 0.0f;
    out[7] = 0.0f;
    out[11] = 0.0f;
    dot = matrix[12] * matrix[0] + matrix[13] * matrix[1] +
          matrix[14] * matrix[2];
    out[12] = (f32)(-1.0 * dot);
    dot = matrix[12] * matrix[4] + matrix[13] * matrix[5] +
          matrix[14] * matrix[6];
    out[13] = (f32)(-1.0 * dot);
    dot = matrix[12] * matrix[8] + matrix[13] * matrix[9] +
          matrix[14] * matrix[10];
    out[14] = (f32)(-1.0 * dot);
    out[15] = 1.0f;
}

/* 0x800BE8C8 */
void CopyMat3(const f32* src, f32* dst)
{
    sceSamp0CopyMatrix34((f32 (*)[4]) dst, (f32 (*)[4]) src);
}

/* 0x800BE8F4 */
void CopyMat4(const f32* src, f32* dst)
{
    __as__5mat44FRC5mat44(dst, src);
}

/* 0x800BE920 */
s32 Round(f32 value)
{
    if (value >= 0.0)
        value += 0.5;
    else
        value += -0.5;
    return (s32)value;
}
