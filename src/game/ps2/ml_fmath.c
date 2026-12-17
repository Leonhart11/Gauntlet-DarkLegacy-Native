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
#include "game/g3d/g3dMath3D.h"

/* .sbss (emitted in reverse definition order) */
f32 sint;
f32 cost;
u32 latest_seed;
extern f64 sqrt(f64 x);
extern f64 __fabs(f64 x);
extern f64 __frsqrte(f64 x);
extern f32 sin(f32 x);
extern f32 cos(f32 x);
extern f32 atan2(f32 y, f32 x);
/* .data: shared unit vectors and basis matrices; PS2/Xbox ML_FMATH names (values
 * read from the PS2 ELF; dvector, rvector, hugevector and lrmat are not on GC) */
f32 zerovector[4] = {0.0f, 0.0f, 0.0f, 0.0f};
f32 unitvector[4] = {1.0f, 1.0f, 1.0f, 0.0f};
f32 uvector[4] = {0.0f, 1.0f, 0.0f, 0.0f};
f32 lvector[4] = {-1.0f, 0.0f, 0.0f, 0.0f};
f32 fvector[4] = {0.0f, 0.0f, 1.0f, 0.0f};
f32 bvector[4] = {0.0f, 0.0f, -1.0f, 0.0f};
f32 unitmat[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f,
};
f32 downmat[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, -1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, -1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f,
};


/* 0x800BCAAC - piecewise square-root approximation */
f32 smallsqrt(f32 x)
{
    if (x <= 0.0001)
        return 0.0f;
    if (x <= 0.5) {
        if (x <= 0.25) {
            if (x <= 0.125)
                return (f32)(2.8284 * x);
            return (f32)(1.1716 * x + 0.2071);
        }
        return (f32)(0.8284 * x + 0.2929);
    }
    return (f32)(0.5858 * (x - 0.5) + 0.7071);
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
u32 RandInt(u32 max) {
    latest_seed = pbRand();
    return latest_seed % max;
}

/* 0x800BCCE8 */
f32 Random(f32 max) {
    latest_seed = pbRand();
    return (latest_seed & 0x7FFF) * max / 32767.0;
}

/* 0x800BCD48 */
void Randomize(u32 seed) {
    srand(seed);
}

/* 0x800BCD68 - extract yaw/pitch/roll angles from a 4x4 matrix. */
void ExtractYPR(const f32* mat, f32* pyr)
{
    f32 absValue = mat[9];
    u8 unused[48];
    f32 R;
    f32 P;
    f32 Y;
    f32 magnitude;
    f32 r;
    f32 y;
    f32 x;

    *(u32*)&absValue &= 0x7FFFFFFF;
    if (__fabs(1.0 - absValue) < 0.0001) {
        f64 lockedAngle;
        Y = atan2(-mat[2], mat[0]);
        if (mat[9] > 0.0f) {
            lockedAngle = 1.570796327;
        } else {
            lockedAngle = -1.570796327;
        }
        P = lockedAngle;
        R = 0.0f;
    } else {
        R = atan2(-mat[1], mat[5]);
        magnitude = cos(R);
        if (0.0 == magnitude) {
            if (R > 0.0) {
                f32 a = -mat[1];
                r = atan2(mat[9], a);
                x = -mat[4];
                y = mat[6];
                P = r;
                Y = atan2(y, x);
            } else {
                f32 rr;
                f32 yy;
                x = mat[1];
                rr = atan2(mat[9], x);
                yy = mat[6];
                yy = -yy;
                x = mat[4];
                P = rr;
                Y = atan2(yy, x);
            }
        } else {
            f32 yy;
            f32 rr;
            magnitude = mat[5] / magnitude;
            y = mat[9];
            rr = atan2(y, magnitude);
            yy = mat[8];
            x = mat[10];
            yy = yy / magnitude;
            x = x / magnitude;
            P = rr;
            Y = atan2(yy, x);
        }
    }
    pyr[0] = P;
    pyr[1] = Y;
    pyr[2] = R;
}

/* 0x800BCED8 - extract pitch/yaw/roll angles from a 4x4 matrix. */
void ExtractPYR(const f32* mat, f32* pyr)
{
    f32 absValue = mat[2];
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
        f32 s = mat[5];
        angle0 = atan2(mat[9], s);
        if (mat[2] > 0.0f) {
            lockedAngle = -1.570796327;
        } else {
            lockedAngle = 1.570796327;
        }
        angle1 = lockedAngle;
        angle2 = 0.0f;
    } else {
        angle0 = atan2(-mat[6], mat[10]);
        magnitude = cos(angle0);
        if (0.0 == magnitude) {
            if (angle0 > 0.0) {
                f32 a = -mat[6];
                angle1 = atan2(-mat[2], a);
                y = mat[8];
                x = mat[9];
                y = -y;
                x = -x;
                angle2 = atan2(y, x);
            } else {
                r = atan2(-mat[2], mat[6]);
                x = mat[9];
                y = mat[8];
                angle1 = r;
                angle2 = atan2(y, x);
            }
        } else {
            magnitude = mat[10] / magnitude;
            y = -mat[2];
            r = atan2(y, magnitude);
            y = mat[1];
            x = mat[0];
            y = -y;
            x = x / magnitude;
            y = y / magnitude;
            angle1 = r;
            angle2 = atan2(y, x);
        }
    }
    pyr[0] = angle0;
    pyr[1] = angle1;
    pyr[2] = angle2;
}

/* 0x800BD050 */
void CreateYPRMatrix(f32* mat, const f32* pyr)
{
    f32 cosP, sinP, cosY, sinY, cosR, sinR;
    f32 a, b;

    cosP = ffcos(pyr[0]);
    sinP = -ffsin(pyr[0]);
    cosY = ffcos(pyr[1]);
    sinY = -ffsin(pyr[1]);
    cosR = ffcos(pyr[2]);
    sinR = -ffsin(pyr[2]);
    a = sinY * sinP;
    b = cosY * sinP;

    mat[0] = cosY * cosR - a * sinR;
    mat[4] = -cosY * sinR - a * cosR;
    mat[8] = -sinY * cosP;
    mat[1] = cosP * sinR;
    mat[5] = cosP * cosR;
    mat[9] = -sinP;
    mat[2] = sinY * cosR + b * sinR;
    mat[6] = -sinY * sinR + b * cosR;
    mat[10] = cosY * cosP;
    mat[3] = 0.0f;
    mat[7] = 0.0f;
    mat[11] = 0.0f;
    mat[15] = 1.0f;
}

/* 0x800BD154 */
void CreateRYPMatrix(f32* mat, const f32* pyr)
{
    u8 unused[8];
    f32 cosP = ffcos(pyr[0]);
    f32 sinP = -ffsin(pyr[0]);
    f32 cosY = ffcos(pyr[1]);
    f32 sinY = -ffsin(pyr[1]);
    f32 cosR = ffcos(pyr[2]);
    f32 b;
    f32 sinR = -ffsin(pyr[2]);
    f32 a = -cosR * sinY;
    b = -sinR * sinY;

    mat[0] = cosR * cosY;
    mat[4] = -sinR * cosP + a * sinP;
    mat[8] = sinR * sinP + a * cosP;
    mat[1] = sinR * cosY;
    mat[5] = cosR * cosP + b * sinP;
    mat[9] = -cosR * sinP + b * cosP;
    mat[2] = sinY;
    mat[6] = cosY * sinP;
    mat[10] = cosY * cosP;
    mat[3] = 0.0f;
    mat[7] = 0.0f;
    mat[11] = 0.0f;
    mat[15] = 1.0f;
}

/* 0x800BD254 */
void CreatePYRMatrix(f32* mat, const f32* pyr)
{
    f32 b, cosP, sinP, cosY, sinY, cosR, sinR;

    cosP = ffcos(pyr[0]);
    sinP = -ffsin(pyr[0]);
    cosY = ffcos(pyr[1]);
    sinY = -ffsin(pyr[1]);
    cosR = ffcos(pyr[2]);
    sinR = -ffsin(pyr[2]);
    mat[0] = cosY * cosR;
    mat[4] = -cosY * sinR;
    mat[8] = -sinY;
    {
        f32 a = sinP * sinY;

        mat[1] = -a * cosR + cosP * sinR;
        mat[5] = a * sinR + cosP * cosR;
    }
    mat[9] = -sinP * cosY;
    b = cosP * sinY;
    mat[2] = b * cosR + sinP * sinR;
    mat[6] = b * -sinR + sinP * cosR;
    mat[10] = cosP * cosY;
    mat[3] = 0.0f;
    mat[7] = 0.0f;
    mat[11] = 0.0f;
    mat[15] = 1.0f;
}

/* 0x800BD360 */
f32 AddAngle(f32 a, f32 b)
{
    f64 twoPi;

    a += b;
    twoPi = 6.283185308;
    while (a > 3.141592654) {
        a -= twoPi;
    }
    twoPi = 6.283185308;
    while (a <= -3.141592654) {
        a += twoPi;
    }
    return a;
}

/* 0x800BD3A4 */
f32 SubAngle(f32 a, f32 b)
{
    f64 twoPi;

    a -= b;
    twoPi = 6.283185308;
    while (a > 3.141592654) {
        a -= twoPi;
    }
    twoPi = 6.283185308;
    while (a <= -3.141592654) {
        a += twoPi;
    }
    return a;
}

/* 0x800BD3E8 */
f32 FixAngle(f32 a)
{
    f64 twoPi;

    twoPi = 6.283185308;
    while (a > 3.141592654) {
        a -= twoPi;
    }
    twoPi = 6.283185308;
    while (a <= -3.141592654) {
        a += twoPi;
    }
    return a;
}

/* 0x800BD428 */
void GetYawPitch(const f32* dvec, f32* yawp, f32* pitp)
{
    f32 xz[2];
    f32 distance;

    xz[1] = dvec[2];
    xz[0] = dvec[0];
    *yawp = atan2(xz[0], xz[1]);
    distance = fqdist(dvec[0], dvec[2]);
    *pitp = atan2(dvec[1], distance);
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
void CreateDirMatrix(f32* mat, f32* dir, f32* camz)
{
    f32 pyr[3];
    f32 distance;
    u8 unused[8];
    f32 length2;
    volatile f32 directionRoot;
    volatile f32 upRoot;
    u8 rootPad[8];

    length2 = dir[0] * dir[0] +
              dir[1] * dir[1] +
              dir[2] * dir[2];
    if ((f64)length2 < 0.001) {
        sceSamp0CopyMatrix34((f32 (*)[4]) mat, (f32 (*)[4]) unitmat);
        mat[15] = 1.0f;
        return;
    }
    if (camz == 0) {
        distance = fqdist(dir[0], dir[2]);
        pyr[0] = (f32)(0.5 * atan2(dir[1], distance));
        distance = dir[2];
        pyr[1] = atan2(dir[0], distance);
        pyr[2] = 0.0f;
        CreateYPRMatrix(mat, pyr);
        return;
    }

    mat[8] = dir[0];
    mat[9] = dir[1];
    mat[10] = dir[2];
    createDirNormalize(&mat[8], &directionRoot);

    mat[4] = mat[9] * camz[2] - mat[10] * camz[1];
    mat[5] = mat[10] * camz[0] - mat[8] * camz[2];
    mat[6] = mat[8] * camz[1] - mat[9] * camz[0];
    createDirNormalize(&mat[4], &upRoot);

    mat[0] = mat[5] * mat[10] - mat[6] * mat[9];
    mat[1] = mat[6] * mat[8] - mat[4] * mat[10];
    mat[2] = mat[4] * mat[9] - mat[5] * mat[8];
    mat[3] = 0.0f;
    mat[7] = 0.0f;
    mat[11] = 0.0f;
    mat[15] = 1.0f;
}
#pragma opt_propagation reset

/* 0x800BD7C4 */
void ReflectVector2D(const f32* v1, const f32* norm, f32* v2)
{
    f32 scale = (f32)(2.0 * -(v1[0] * norm[0] +
                              v1[2] * norm[2]));
    v2[0] = v1[0] + norm[0] * scale;
    v2[2] = v1[2] + norm[2] * scale;
}

/* 0x800BD804 */
void ReflectVector(const f32* v1, const f32* norm, f32* v2)
{
    f32 scale =
        (f32)(2.0 * -(v1[0] * norm[0] + v1[1] * norm[1] +
                      v1[2] * norm[2]));
    v2[0] = v1[0] + norm[0] * scale;
    v2[1] = v1[1] + norm[1] * scale;
    v2[2] = v1[2] + norm[2] * scale;
}

/* Xbox ML_FMATH sqrtfyb (0xD bytes, next to sinfyb/cosfyb; no GC symbol: inlined in
 * SlowNormalVector*). Newton-refined sqrt, the MSL sqrtf idiom. */
static inline f32 sqrtfyb(f32 val)
{
    volatile f32 y;

    if (val > 0.0f) {
        f64 guess = __frsqrte(val);
        guess = 0.5 * guess * (3.0 - val * (guess * guess));
        guess = 0.5 * guess * (3.0 - val * (guess * guess));
        guess = 0.5 * guess * (3.0 - val * (guess * guess));
        y = (f32)(val * (0.5 * guess * (3.0 - val * (guess * guess))));
        return y;
    }
    return val;
}

/* 0x800BD860 */
f64 SlowNormalVector2D(f32* v)
{
    f32 magnitude = v[0] * v[0] + v[2] * v[2];
    f32 length;
    f32 scale;

    length = sqrtfyb(magnitude);
    if (length <= 0.0)
        scale = 1.0f;
    else
        scale = (f32)(1.0 / length);
    v[0] *= scale;
    v[1] = 0.0f;
    v[2] *= scale;
    return length;
}

/* 0x800BD938 */
f32 NormalVector2D(f32* v)
{
    f32 length = fqdist(v[0], v[2]);
    f32 scale = 1.0f;

    if ((f64)length <= 0.0)
        scale = 1.0f;
    else
        scale = (f32)(1.0 / length);
    v[0] *= scale;
    v[1] = 0.0f;
    v[2] *= scale;
    return length;
}

/* 0x800BD9B0 */
f64 SlowNormalVector(f32* v)
{
    f32 magnitude = v[0] * v[0] + v[1] * v[1] +
                    v[2] * v[2];
    f32 length;
    f32 scale;

    length = sqrtfyb(magnitude);
    if (length <= 0.0)
        scale = 1.0f;
    else
        scale = (f32)(1.0 / length);
    v[0] *= scale;
    v[1] *= scale;
    v[2] *= scale;
    return length;
}

/* 0x800BDA98 */
f32 NormalVector(f32* v)
{
    f32 length = fqdist(fqdist(v[0], v[2]), v[1]);
    f32 scale = 1.0f;

    if ((f64)length <= 0.0)
        scale = 1.0f;
    else
        scale = (f32)(1.0 / length);
    v[0] *= scale;
    v[1] *= scale;
    v[2] *= scale;
    return length;
}

/* 0x800BDB1C */
void MulBodyVecMat4(const f32* vin, f32* vout, const f32* M)
{
    f32 x = vin[0] - M[12];
    f32 y = vin[1] - M[13];
    f32 z = vin[2] - M[14];

    vout[0] = x * M[0] + y * M[1] + z * M[2];
    vout[1] = x * M[4] + y * M[5] + z * M[6];
    vout[2] = x * M[8] + y * M[9] + z * M[10];
}

/* 0x800BDB98 */
void MulVec4Mat3(const f32* vin, f32* vout, const f32* M)
{
    f32 x = vin[0];
    f32 y = vin[1];
    f32 z = vin[2];

    vout[0] = x * M[0] + y * M[4] + z * M[8];
    vout[1] = x * M[1] + y * M[5] + z * M[9];
    vout[2] = x * M[2] + y * M[6] + z * M[10];
}

/* 0x800BDBFC */
void MulVecMat3(const f32* vin, f32* vout, const f32* M)
{
    f32 x = vin[0];
    f32 y = vin[1];
    f32 z = vin[2];

    vout[0] = x * M[0] + y * M[4] + z * M[8];
    vout[1] = x * M[1] + y * M[5] + z * M[9];
    vout[2] = x * M[2] + y * M[6] + z * M[10];
}

/* 0x800BDC60 */
void MulVec4Mat4(const f32* vin, f32* vout, const f32* M)
{
    f32 x = vin[0];
    f32 y = vin[1];
    f32 z = vin[2];

    vout[0] = x * M[0] + y * M[4] + z * M[8] + M[12];
    vout[1] = x * M[1] + y * M[5] + z * M[9] + M[13];
    vout[2] = x * M[2] + y * M[6] + z * M[10] + M[14];
    vout[3] = x * M[3] + y * M[7] + z * M[11] + M[15];
}

/* 0x800BDD00 */
void MulVecMat4(const f32* vin, f32* vout, const f32* M)
{
    f32 x = vin[0];
    f32 y = vin[1];
    f32 z = vin[2];

    vout[0] = x * M[0] + y * M[4] + z * M[8] + M[12];
    vout[1] = x * M[1] + y * M[5] + z * M[9] + M[13];
    vout[2] = x * M[2] + y * M[6] + z * M[10] + M[14];
}

/* Xbox ML_FMATH sinfyb/cosfyb (0xD bytes each, no GC symbol: inlined). */
static inline f32 sinfyb(f32 angle)
{
    return sin(angle);
}

static inline f32 cosfyb(f32 angle)
{
    return cos(angle);
}

/* Pitch a unit direction vector by angle, keeping its x:z direction. */
void PitchVec3(const f32* src, f32* dst, f32 pitch)
{
    f32 x = src[0];
    f32 y = src[1];
    f32 z = src[2];
    f32 c = cosfyb(pitch);
    f32 s = sinfyb(pitch);

    dst[0] = s * (x * y) + x * c;
    dst[1] = y * c + s * (-(x * x + z * z));
    dst[2] = s * (y * z) + z * c;
}

/* Rotate a vector around the world Y axis. */
void YawVec3(const f32* src, f32* dst, f32 yaw)
{
    f32 x = src[0];
    f32 z = src[2];
    f32 c = cosfyb(yaw);
    f32 s = sinfyb(yaw);

    dst[0] = x * c - z * s;
    dst[1] = src[1];
    dst[2] = z * c + x * s;
}

/* 0x800BDE80 */
void WorldVector(const f32* bodvec, f32* uvec, const f32* uvs)
{
    f32 x = bodvec[0];
    f32 y = bodvec[1];
    f32 z = bodvec[2];

    uvec[0] = x * uvs[0] + y * uvs[4] + z * uvs[8];
    uvec[1] = x * uvs[1] + y * uvs[5] + z * uvs[9];
    uvec[2] = x * uvs[2] + y * uvs[6] + z * uvs[10];
}

/* 0x800BDEE4 */
void BodyVector(const f32* uvec, f32* bodvec, const f32* uvs)
{
    f32 x = uvec[0];
    f32 y = uvec[1];
    f32 z = uvec[2];

    bodvec[0] = x * uvs[0] + y * uvs[1] + z * uvs[2];
    bodvec[1] = x * uvs[4] + y * uvs[5] + z * uvs[6];
    bodvec[2] = x * uvs[8] + y * uvs[9] + z * uvs[10];
}

/* out = lhs * rhs over the upper-left 3x3 (element r*4+c); sets lhs[15] and
 * rhs[15] to 1. */
void MulMat3(f32* b, f32* a, f32* c)
{
    f32 b0, b1, b2, b4, b5, b6, b8, b9, b10;
    f32 t2, t1, t0, u;
    f32 a0, a2, c0, c2, d0, d2;
    f32 a1;

    b[15] = a[15] = 1.0f;
    b4 = a[4];
    a1 = b[1];
    b5 = a[5];
    b0 = a[0];
    a0 = b[0];
    b6 = a[6];
    b1 = a[1];
    b2 = a[2];
    b8 = a[8];
    a2 = b[2];
    b9 = a[9];
    b10 = a[10];
    u = a1 * b4;
    t1 = a1 * b5;
    t0 = u + a0 * b0;
    t2 = a1 * b6;
    t1 += a0 * b1;
    t0 += a2 * b8;
    t2 += a0 * b2;
    t1 += a2 * b9;
    c[0] = t0;
    t2 += a2 * b10;
    c[1] = t1;
    c[2] = t2;
    a1 = b[5];
    c0 = b[4];
    c2 = b[6];
    t0 = a1 * b4;
    t1 = a1 * b5;
    t2 = a1 * b6;
    t0 += c0 * b0;
    t1 += c0 * b1;
    t2 += c0 * b2;
    t0 += c2 * b8;
    t1 += c2 * b9;
    t2 += c2 * b10;
    c[4] = t0;
    c[5] = t1;
    c[6] = t2;
    a1 = b[9];
    d0 = b[8];
    d2 = b[10];
    t0 = a1 * b4;
    t1 = a1 * b5;
    t2 = a1 * b6;
    t0 += d0 * b0;
    t1 += d0 * b1;
    t2 += d0 * b2;
    t0 += d2 * b8;
    t1 += d2 * b9;
    t2 += d2 * b10;
    c[8] = t0;
    c[9] = t1;
    c[10] = t2;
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
void ExtractScaleMat4(const f32* m, f32* s)
{
    s[0] = mlSqrtAccurate(m[0] * m[0] + m[4] * m[4] +
                            m[8] * m[8]);
    s[1] = mlSqrtAccurate(m[1] * m[1] + m[5] * m[5] +
                            m[9] * m[9]);
    s[2] = mlSqrtAccurate(m[2] * m[2] + m[6] * m[6] +
                            m[10] * m[10]);
}

/* out = rhs * lhs with rhs rows 0..2 first scaled by scale[0..2]; the
 * translation row is rhs's times lhs plus lhs's. Sets lhs[15], rhs[15] and
 * scale[3] to 1. */
void MulMat4Scale(f32* a, f32* b, f32* c, f32* sc)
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

    a[15] = 1.0f;
    b[15] = 1.0f;
    sc[3] = 1.0f;

    s = sc[0];
    b1 = b[0] * s;
    b0 = b[1] * s;
    a4 = a[4];
    a5 = a[5];
    b2 = b[2] * s;
    a0 = a[0];
    a6 = a[6];
    a1 = a[1];
    a8 = a[8];
    a2 = a[2];
    a9 = a[9];
    a10 = a[10];
    c[0] = b1 * a0 + b0 * a4 + b2 * a8;
    c[1] = b1 * a1 + b0 * a5 + b2 * a9;
    c[2] = b1 * a2 + b0 * a6 + b2 * a10;

    s = sc[1];
    b1 = b[4] * s;
    b0 = b[5] * s;
    b2 = b[6] * s;
    c[4] = b1 * a0 + b0 * a4 + b2 * a8;
    c[5] = b1 * a1 + b0 * a5 + b2 * a9;
    c[6] = b1 * a2 + b0 * a6 + b2 * a10;

    s = sc[2];
    b1 = b[8] * s;
    b0 = b[9] * s;
    b2 = b[10] * s;
    c[8] = b1 * a0 + b0 * a4 + b2 * a8;
    c[9] = b1 * a1 + b0 * a5 + b2 * a9;
    c[10] = b1 * a2 + b0 * a6 + b2 * a10;

    b1 = b[12];
    b0 = b[13];
    b2 = b[14];
    c[12] = b1 * a0 + b0 * a4 + b2 * a8 + a[12];
    c[13] = b1 * a1 + b0 * a5 + b2 * a9 + a[13];
    c[14] = b1 * a2 + b0 * a6 + b2 * a10 + a[14];
}

/* 0x800BE360 */
void MulMat4(f32* a, f32* b, f32* c)
{
    a[15] = 1.0f;
    b[15] = 1.0f;
    mat44Mult__FR5mat44R5mat44R5mat44(c, a, b);
}

/* fabsf as a bit mask through memory; inlined in the six *Mat3 rotations. */
static inline f32 fabsfInline(f32 x)
{
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}

/* Rotate rows 0 and 1 (x and y axes) by angle: roll about the matrix's own z
 * axis. |angle| < 0.0001 leaves it unchanged; the same holds for the five
 * functions below. */
void RollMat3(f32* uv, f32 angle)
{
    s32 i;
    f32 sint;
    f32 c;
    f32 t;

    if (fabsfInline(angle) < 0.0001)
        return;
    sint = sinfyb(angle);
    c = cosfyb(angle);
    for (i = 0; i < 3; i++) {
        t = c * uv[i] - (uv + 4)[i] * sint;
        (uv + 4)[i] = (uv + 4)[i] * c + sint * uv[i];
        uv[i] = t;
    }
}

/* Rotate rows 1 and 2 (y and z axes): pitch about the matrix's own x axis. */
void PitchMat3(f32* uv, f32 angle)
{
    s32 i;
    f32 sint;
    f32 c;
    f32 t;

    if (fabsfInline(angle) < 0.0001)
        return;
    sint = sinfyb(angle);
    c = cosfyb(angle);
    for (i = 0; i < 3; i++) {
        t = (uv + 4)[i] * c - (uv + 8)[i] * sint;
        (uv + 8)[i] = (uv + 8)[i] * c + (uv + 4)[i] * sint;
        (uv + 4)[i] = t;
    }
}

/* Rotate rows 0 and 2 (x and z axes): yaw about the matrix's own y axis; leaves
 * sin and cos in sint and cost. */
void YawMat3(f32* uv, f32 angle)
{
    s32 i;
    f32 t;

    if (fabsfInline(angle) < 0.0001)
        return;
    sint = sinfyb(angle);
    cost = cosfyb(angle);
    for (i = 0; i < 3; i++) {
        t = cost * uv[i] - (uv + 8)[i] * sint;
        (uv + 8)[i] = (uv + 8)[i] * cost + sint * uv[i];
        uv[i] = t;
    }
}

/* Rotate columns 0 and 1 of each row: roll about the world z axis. */
void WRollMat3(f32* uv, f32 angle)
{
    s32 row;
    f32 sint;
    f32 c;
    f32 t;

    if (fabsfInline(angle) < 0.0001)
        return;
    sint = sinfyb(angle);
    c = cosfyb(angle);
    for (row = 0; row < 3; row++) {
        t = c * uv[row * 4 + 0] - sint * uv[row * 4 + 1];
        uv[row * 4 + 1] = c * uv[row * 4 + 1] + sint * uv[row * 4 + 0];
        uv[row * 4 + 0] = t;
    }
}

/* Rotate columns 1 and 2 of each row: pitch about the world x axis. */
void WPitchMat3(f32* uv, f32 angle)
{
    s32 row;
    f32 sint;
    f32 c;
    f32 t;

    if (fabsfInline(angle) < 0.0001)
        return;
    sint = sinfyb(angle);
    c = cosfyb(angle);
    for (row = 0; row < 3; row++) {
        t = c * uv[row * 4 + 1] - sint * uv[row * 4 + 2];
        uv[row * 4 + 2] = c * uv[row * 4 + 2] + sint * uv[row * 4 + 1];
        uv[row * 4 + 1] = t;
    }
}

/* Rotate columns 0 and 2 of each row: yaw about the world y axis. */
void WYawMat3(f32* uv, f32 angle)
{
    s32 row;
    f32 sint;
    f32 c;
    f32 t;

    if (fabsfInline(angle) < 0.0001)
        return;
    sint = sinfyb(angle);
    c = cosfyb(angle);
    for (row = 0; row < 3; row++) {
        t = c * uv[row * 4 + 0] - sint * uv[row * 4 + 2];
        uv[row * 4 + 2] = c * uv[row * 4 + 2] + sint * uv[row * 4 + 0];
        uv[row * 4 + 0] = t;
    }
}

/* 0x800BE79C */
void ScaleMat3Vec3(const f32* a, f32* b, const f32* s)
{
    const f32 (*src)[4] = (const f32 (*)[4])a;
    f32 (*dst)[4] = (f32 (*)[4])b;
    s32 row;
    s32 column;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++)
            dst[row][column] = src[row][column] * s[column];
    }
}

/* Invert an orthonormal affine transform. */
void InvertMat4(const f32* mat, f32* mat2)
{
    f32 dot;

    sceSamp0TransposeMatrix((f32 (*)[4]) mat2, (f32 (*)[4]) mat);
    mat2[3] = 0.0f;
    mat2[7] = 0.0f;
    mat2[11] = 0.0f;
    dot = mat[12] * mat[0] + mat[13] * mat[1] +
          mat[14] * mat[2];
    mat2[12] = (f32)(-1.0 * dot);
    dot = mat[12] * mat[4] + mat[13] * mat[5] +
          mat[14] * mat[6];
    mat2[13] = (f32)(-1.0 * dot);
    dot = mat[12] * mat[8] + mat[13] * mat[9] +
          mat[14] * mat[10];
    mat2[14] = (f32)(-1.0 * dot);
    mat2[15] = 1.0f;
}

/* 0x800BE8C8 */
void CopyMat3(const f32* a, f32* b)
{
    sceSamp0CopyMatrix34((f32 (*)[4]) b, (f32 (*)[4]) a);
}

/* 0x800BE8F4 */
void CopyMat4(const f32* a, f32* b)
{
    __as__5mat44FRC5mat44(b, a);
}

/* 0x800BE920 */
s32 Round(f32 x)
{
    if (x >= 0.0)
        x += 0.5;
    else
        x += -0.5;
    return (s32)x;
}
