/* .text 0x800ADE30-0x800AEA54 (named bigape/g3dMath3D.cpp in this project):
 * the GC versions of Xbox code\fakeps2 functions, see bigape/g3dMath3D.h.
 * In GC address order, the reverse of the Xbox source order: three from
 * vucode.obj (pbVec3LenSq, pbApplySRMatrix, pbApplyMatrix), then fakelib.obj's
 * empty libsd/libcdvd/thread stubs and its libvu0 functions (DelayThread ..
 * sceVu0CopyVector). The bodies use dolphin PSMTX/PSVEC and mathfunc's sceSamp0*.
 */

#include "types.h"
#include "code/game/mathfunc.h"
#include "bigape/g3dMath3D.h"
#include "game/libc.h"
#include "dolphin/mtx.h"

/* Typed views of the f32[3], f32[4] and f32[4][4] arguments (the Xbox
   prototypes take float * and float (*)[4]). */

class vec3 {
  public:
    f32 x, y, z;
    vec3() {}
    vec3(f32 ax, f32 ay, f32 az) : x(ax), y(ay), z(az) {}
};

class vec4 {
  public:
    f32 x, y, z, w;
    vec4() {}
};

class mat44 {
  public:
    f32 m[4][4];
    mat44() {}
};

extern "C" {

/* 0x800ADE30 */
f32 pbVec3LenSq(vec3& vec)
{
    return sceVu0InnerProduct(vec, vec);
}

/* 0x800ADE54 */
void pbApplySRMatrix(vec4& dst, vec4& v, mat44& m)
{
    sceSamp0ApplyMatrix((f32*) &dst, (f32 (*)[4]) &m, (f32*) &v);
}

/* 0x800ADE80 */
void pbApplyMatrix(vec4& dst, vec4& v, mat44& m)
{
    sceVu0ApplyMatrix(dst, m, *(vec3*) &v);
}

/* 0x800ADEAC */
s32 DelayThread(s32 usec)
{
    return 0;
}

/* 0x800ADEB4 */
void sceSdSetSwitch(s32 entry, u32 value)
{
}

/* 0x800ADEB8 */
void sceSdSetParam(s32 entry, s32 value)
{
}

/* 0x800ADEBC */
s32 sceCdMmode(s32 media)
{
    return 0;
}

/* 0x800ADEC4 */
s32 sceCdInit(s32 init_mode)
{
    return 0;
}

/* Unreferenced, so the linker strips it, but it is compiled first and puts
   1.0, 0.0, -1.0 at the start of .sdata2, before sceVu0NormalLightMatrix's epsilon;
   without it main.dol changes. */
static void poolOrder(vec4& v)
{
    v.x = 1.0f;
    v.y = 0.0f;
    v.z = -1.0f;
}

/* 0x800ADECC */
void sceVu0ClampVector(vec4& vOut, vec4& vIn, f32 min, f32 max)
{
    memcpy(&vOut, &vIn, 0x10);
    if (vOut.x < min) {
        vOut.x = min;
    }
    if (vOut.y < min) {
        vOut.y = min;
    }
    if (vOut.z < min) {
        vOut.z = min;
    }
    if (vOut.x > max) {
        vOut.x = max;
    }
    if (vOut.y > max) {
        vOut.y = max;
    }
    if (vOut.z > max) {
        vOut.z = max;
    }
}

/* 0x800ADF74 */
void sceVu0LightColorMatrix(mat44& m, vec4& c0, vec4& c1, vec4& c2, vec4& a)
{
    memcpy(m.m[0], &c0, 0x10);
    memcpy(m.m[1], &c1, 0x10);
    memcpy(m.m[2], &c2, 0x10);
    memcpy(m.m[3], &a, 0x10);
}

/* In-place transpose: static and defined before sceVu0NormalLightMatrix, so -inline
   auto inlines it there (see the call). */
static void transposeGuts(mat44& d, mat44& w)
{
    int i, j;

    for (i = 0; i < 4; i++) {
        d.m[i][i] = w.m[i][i];
        for (j = i + 1; j < 4; j++) {
            f32 a = w.m[i][j];
            d.m[i][j] = w.m[j][i];
            d.m[j][i] = a;
        }
    }
}

/* 0x800ADFE0: negate the three basis rows, normalize each (guarded),
   assemble with 0,0,0,1 bottom row, then transpose in place. */
void sceVu0NormalLightMatrix(mat44& m, vec4& l0, vec4& l1, vec4& l2)
{
    vec4 t;
    mat44 mt;
    u8 pad[8]; /* unused, matches original frame */
    f32 neg = -1.0f;

    t.x = l0.x * neg;
    t.y = l0.y * neg;
    t.z = l0.z * neg;
    t.w = l0.w * neg;
    if (t.x * t.x + t.y * t.y + t.z * t.z >= 0.00000000000001f) {
        PSVECNormalize((Vec*) &t, (Vec*) mt.m[0]);
    } else {
        mt.m[0][2] = 0.0f;
        mt.m[0][1] = 0.0f;
        mt.m[0][0] = 0.0f;
    }
    mt.m[0][3] = t.w;

    t.x = l1.x * neg;
    t.y = l1.y * neg;
    t.z = l1.z * neg;
    t.w = l1.w * neg;
    if (t.x * t.x + t.y * t.y + t.z * t.z >= 0.00000000000001f) {
        PSVECNormalize((Vec*) &t, (Vec*) mt.m[1]);
    } else {
        mt.m[1][2] = 0.0f;
        mt.m[1][1] = 0.0f;
        mt.m[1][0] = 0.0f;
    }
    mt.m[1][3] = t.w;

    t.x = l2.x * neg;
    t.y = l2.y * neg;
    t.z = l2.z * neg;
    t.w = l2.w * neg;
    if (t.x * t.x + t.y * t.y + t.z * t.z >= 0.00000000000001f) {
        PSVECNormalize((Vec*) &t, (Vec*) mt.m[2]);
    } else {
        mt.m[2][2] = 0.0f;
        mt.m[2][1] = 0.0f;
        mt.m[2][0] = 0.0f;
    }
    mt.m[2][3] = t.w;

    mt.m[3][2] = 0.0f;
    mt.m[3][1] = 0.0f;
    mt.m[3][0] = 0.0f;
    mt.m[3][3] = 1.0f;

    /* Through the inlined helper: open-coding the same loop here puts i in
       r11 instead of r7 and shifts the address registers; main.dol changes. */
    transposeGuts(m, mt);
}

/* 0x800AE244: x axis yd x zd, z axis zd, y axis z x x, translated by p, then
   inverted. Written out here: the unit matrix, the copy of m0 onto itself plus
   the row-3 add (what libvu0's sceVu0TransMatrix(m0, m0, p) does) and the
   rigid inverse into m (the code of sceVu0InversMatrix below). */
void sceVu0CameraMatrix(mat44& m, vec4& p, vec4& zd, vec4& yd)
{
    mat44 m0;
    u8 pad0[0x40]; /* unused, matches original frame */
    vec4 xd;
    mat44 t;
    u8 pad1[0x20]; /* unused, matches original frame */
    f32 sum;

    memset(&m0, 0, 0x40);
    m0.m[3][3] = 1.0f;
    m0.m[2][2] = 1.0f;
    m0.m[1][1] = 1.0f;
    m0.m[0][0] = 1.0f;
    sceSamp0OuterProduct((f32*) &xd, (f32*) &yd, (f32*) &zd);
    sceSamp0Normalize(m0.m[0], (f32*) &xd);
    sceSamp0Normalize(m0.m[2], (f32*) &zd);
    sceSamp0OuterProduct(m0.m[1], m0.m[2], m0.m[0]);
    PSMTXCopy((MtxPtr) &m0, (MtxPtr) &m0);
    memcpy(m0.m[3], m0.m[3], 0x10);
    m0.m[3][0] += p.x;
    m0.m[3][1] += p.y;
    m0.m[3][2] += p.z;
    m0.m[3][3] += p.w;
    sceSamp0CopyMatrix((f32 (*)[4]) &t, (f32 (*)[4]) &m0);
    sceSamp0TransposeMatrix((f32 (*)[4]) &m, (f32 (*)[4]) &m0);
    sum = t.m[3][0] * t.m[0][0] + t.m[3][1] * t.m[0][1] + t.m[3][2] * t.m[0][2];
    m.m[3][0] = -sum;
    sum = t.m[3][0] * t.m[1][0] + t.m[3][1] * t.m[1][1] + t.m[3][2] * t.m[1][2];
    m.m[3][1] = -sum;
    sum = t.m[3][0] * t.m[2][0] + t.m[3][1] * t.m[2][1] + t.m[3][2] * t.m[2][2];
    m.m[3][2] = -sum;
    m.m[2][3] = 0.0f;
    m.m[1][3] = 0.0f;
    m.m[0][3] = 0.0f;
    m.m[3][3] = 1.0f;
}

/* 0x800AE3E8: rigid-body inverse (transpose rotation, negated translation) */
void sceVu0InversMatrix(mat44& mOut, mat44& mIn)
{
    mat44 m;
    u8 pad[0xA0]; /* unused, matches original frame */
    f32 sum;

    sceSamp0CopyMatrix((f32 (*)[4]) &m, (f32 (*)[4]) &mIn);
    sceSamp0TransposeMatrix((f32 (*)[4]) &mOut, (f32 (*)[4]) &mIn);
    sum = m.m[3][0] * m.m[0][0] + m.m[3][1] * m.m[0][1] + m.m[3][2] * m.m[0][2];
    mOut.m[3][0] = -sum;
    sum = m.m[3][0] * m.m[1][0] + m.m[3][1] * m.m[1][1] + m.m[3][2] * m.m[1][2];
    mOut.m[3][1] = -sum;
    sum = m.m[3][0] * m.m[2][0] + m.m[3][1] * m.m[2][1] + m.m[3][2] * m.m[2][2];
    mOut.m[3][2] = -sum;
    mOut.m[2][3] = 0.0f;
    mOut.m[1][3] = 0.0f;
    mOut.m[0][3] = 0.0f;
    mOut.m[3][3] = 1.0f;
}

/* 0x800AE4C4: mOut[i][j] = sum over k of mIn[i][k] * mTransf[k][j], through a copy of mIn */
void sceVu0MulMatrix(mat44& mOut, mat44& mTransf, mat44& mIn)
{
    mat44 m;
    mat44 pad0; /* unused, matches original frame */
    mat44 pad1;
    mat44 pad2;
    int i, j;

    PSMTXCopy((MtxPtr) &mIn, (MtxPtr) &m);
    memcpy(m.m[3], mIn.m[3], 0x10);
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            mOut.m[i][j] = mTransf.m[0][j] * m.m[i][0] + mTransf.m[1][j] * m.m[i][1] + mTransf.m[2][j] * m.m[i][2] +
                        mTransf.m[3][j] * m.m[i][3];
        }
    }
}

/* 0x800AE580 */
void sceVu0ApplyMatrix(vec4& vOut, mat44& m, vec3& vIn)
{
    u8 pad0[8]; /* unused, matches original frame */
    vec3 v;
    u8 pad1[0x50]; /* unused, matches original frame */

    memcpy(&v, &vIn, 0xC);
    vOut.x = m.m[0][0] * v.x + m.m[1][0] * v.y + m.m[2][0] * v.z + m.m[3][0];
    vOut.y = m.m[0][1] * v.x + m.m[1][1] * v.y + m.m[2][1] * v.z + m.m[3][1];
    vOut.z = m.m[0][2] * v.x + m.m[1][2] * v.y + m.m[2][2] * v.z + m.m[3][2];
    vOut.w = m.m[0][3] * v.x + m.m[1][3] * v.y + m.m[2][3] * v.z + m.m[3][3];
}

/* 0x800AE67C */
void sceVu0CopyMatrix(mat44* mOut, const mat44& mIn)
{
    PSMTXCopy((MtxPtr) &mIn, (MtxPtr) mOut);
    memcpy(mOut->m[3], mIn.m[3], 0x10);
}

/* 0x800AE6C4 */
void sceVu0UnitMatrix(mat44* m)
{
    memset(m, 0, 0x40);
    m->m[0][0] = m->m[1][1] = m->m[2][2] = m->m[3][3] = 1.0f;
}

/* x*x + y*y + z*z; inlined, its result takes a frame slot */
static inline f32 lengthSquared3(vec4& v)
{
    return v.x * v.x + v.y * v.y + v.z * v.z;
}

/* 0x800AE70C */
void sceVu0Normalize(vec4& vOut, vec4& vIn)
{
    if (lengthSquared3(vIn) >= 0.00000000000001f) {
        PSVECNormalize((Vec*) &vIn, (Vec*) &vOut);
    } else {
        vOut.x = vOut.y = vOut.z = 0.0f;
    }
    vOut.w = vIn.w;
}

/* 0x800AE790 */
void sceVu0OuterProduct(vec4& vOut, vec4& vIn1, vec4& vIn2)
{
    vec4 pad; /* unused, matches original frame */

    PSVECCrossProduct((Vec*) &vIn1, (Vec*) &vIn2, (Vec*) &vOut);
    vOut.w = 0.0f; /* 0.0f, .sdata2 0x80348A44 */
}

/* 0x800AE7D0 */
f32 sceVu0InnerProduct(vec3& vIn1, vec3& vIn2)
{
    return vIn1.x * vIn2.x + vIn1.y * vIn2.y + vIn1.z * vIn2.z;
}

/* 0x800AE7F8 */
void sceVu0DivVectorXYZ(vec3& vOut, vec3& vIn, f32 q)
{
    vOut.x = vIn.x / q;
    vOut.y = vIn.y / q;
    vOut.z = vIn.z / q;
}

/* 0x800AE820 */
void sceVu0DivVector(vec4& vOut, vec4& vIn, f32 q)
{
    vOut.x = vIn.x / q;
    vOut.y = vIn.y / q;
    vOut.z = vIn.z / q;
    vOut.w = vIn.w / q;
}

/* 0x800AE854 */
void sceVu0MulVectorXYZ(vec3& vOut, vec3& vIn1, vec3& vIn2)
{
    vOut.x = vIn1.x * vIn2.x;
    vOut.y = vIn1.y * vIn2.y;
    vOut.z = vIn1.z * vIn2.z;
}

/* 0x800AE888 */
void sceVu0MulVector(vec4& vOut, vec4& vIn1, vec4& vIn2)
{
    vOut.x = vIn1.x * vIn2.x;
    vOut.y = vIn1.y * vIn2.y;
    vOut.z = vIn1.z * vIn2.z;
    vOut.w = vIn1.w * vIn2.w;
}

/* 0x800AE8CC */
void sceVu0SubVector(vec4& vOut, vec4& vIn1, vec4& vIn2)
{
    vOut.x = vIn1.x - vIn2.x;
    vOut.y = vIn1.y - vIn2.y;
    vOut.z = vIn1.z - vIn2.z;
    vOut.w = vIn1.w - vIn2.w;
}

/* 0x800AE910 */
void sceVu0AddVector(vec4& vOut, vec4& vIn1, vec4& vIn2)
{
    vOut.x = vIn1.x + vIn2.x;
    vOut.y = vIn1.y + vIn2.y;
    vOut.z = vIn1.z + vIn2.z;
    vOut.w = vIn1.w + vIn2.w;
}

/* 0x800AE954 */
void sceVu0ScaleVectorXYZ(vec3& vOut, vec3& vIn, f32 s)
{
    vOut.x = vIn.x * s;
    vOut.y = vIn.y * s;
    vOut.z = vIn.z * s;
}

/* 0x800AE97C */
void sceVu0ScaleVector(vec4& vOut, vec4& vIn, f32 s)
{
    vOut.x = vIn.x * s;
    vOut.y = vIn.y * s;
    vOut.z = vIn.z * s;
    vOut.w = vIn.w * s;
}

/* 0x800AE9B0 (descriptive name, like the other dst-first helpers; float->int vec4 convert) */
void sceVu0FTOI0Vector(long* vOut, vec4& vIn)
{
    vOut[0] = (long) vIn.x;
    vOut[1] = (long) vIn.y;
    vOut[2] = (long) vIn.z;
    vOut[3] = (long) vIn.w;
}

/* 0x800AEA0C */
void sceVu0CopyVectorXYZ(vec3* vOut, const vec3& vIn)
{
    memcpy(vOut, &vIn, 0xC);
}

/* 0x800AEA30 */
void sceVu0CopyVector(vec4* vOut, const vec4& vIn)
{
    memcpy(vOut, &vIn, 0x10);
}

} /* extern "C" */
