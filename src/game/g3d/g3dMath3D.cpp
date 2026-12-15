/* game/g3d/g3dMath3D.cpp: 0x800ADE30-0x800AEA54. From sabishii-bit's Gauntlet decomp (game/g3d/g3dMath3D.cpp), names mapped to this project's symbols. */
/* g3dMath3D.cpp -- Midway's 3D math classes (vec2/vec3/vec4, mat22..mat44,
 * quat, Math3D). Names and class layout from the Xbox build's g3dMath3D.obj
 * (183 symbols); the GCN port delegates to dolphin PSMTX/PSVEC where it can.
 * CHUNK 1: the vec/mat44 operator cluster 0x800AE67C-0x800AEA54.
 */

#include "types.h"

extern "C" {

/* dolphin/mtx.h subset (no header in this repo) */

typedef struct Vec {
    f32 x, y, z;
} Vec, *VecPtr;

typedef f32 Mtx[3][4];
typedef f32 (*MtxPtr)[4];
typedef f32 Mtx44[4][4];
typedef f32 (*Mtx44Ptr)[4];

void PSMTXIdentity(Mtx m);
void PSMTXCopy(Mtx src, Mtx dst);
void PSMTXConcat(Mtx a, Mtx b, Mtx ab);
void PSMTXTranspose(Mtx src, Mtx xPose);
void PSMTXMultVec(Mtx m, Vec* src, Vec* dst);
void C_MTXOrtho(Mtx44 m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f);
void PSVECNormalize(Vec* src, Vec* unit);
void PSVECCrossProduct(Vec* a, Vec* b, Vec* axb);

void* memset(void* dst, int c, unsigned long n);
void* memcpy(void* dst, const void* src, unsigned long n);
/* mathfunc.c (PS2 sceSamp0 port) -- the mat44/camera code builds on it */
void sceSamp0MulMatrix(float* m, float* m1, float* m2);
void sceSamp0ApplyMatrix(float* v0, float* m, float* v1);
void sceSamp0TransposeMatrix(float* m0, float* m1);
void sceSamp0CopyMatrix(float* m0, float* m1);
void sceSamp0Normalize(float* v0, float* v1);
void sceSamp0OuterProduct(float* v0, float* v1, float* v2);
}

/* This project keeps this unit's functions under their fn_ names (C callers use them), so they are
   defined with C linkage; the members forward to them (same code, this in r3). */
class vec3; class vec4; class mat44;
extern "C" {
void __as__4vec3FRC4vec3(vec3* self, const vec3& o);
void __as__4vec4FRC4vec4(vec4* self, const vec4& o);
void __as__5mat44FRC5mat44(mat44* self, const mat44& o);
void identity__5mat44Fv(mat44* self);
f32 DotProduct__8Math3D_BFR4vec3R4vec3(vec3& a, vec3& b);
}

class vec3 {
  public:
    f32 x, y, z;
    vec3() {}
    vec3(f32 ax, f32 ay, f32 az) : x(ax), y(ay), z(az) {}
    void operator=(const vec3& o) { __as__4vec3FRC4vec3(this, o); }
};

class vec4 {
  public:
    f32 x, y, z, w;
    vec4() {}
    void operator=(const vec4& o) { __as__4vec4FRC4vec4(this, o); }
};

class mat44 {
  public:
    f32 m[4][4];
    mat44() {}
    void operator=(const mat44& o) { __as__5mat44FRC5mat44(this, o); }
    void identity() { identity__5mat44Fv(this); }
};

class Math3D_B {
  public:
    static f32 DotProduct(vec3& a, vec3& b) { return DotProduct__8Math3D_BFR4vec3R4vec3(a, b); }
};

extern "C" {

/* The GCN port rewrites the Xbox by-value operators as void dst-first
   helpers; callers routinely pass the same object as dst and src (the
   serialized per-component codegen follows from that aliasing).
   These names are invented -- no 3-arg forms exist in the Xbox PDB. */
void vec4Normalize__FR4vec4R4vec4(vec4& d, vec4& v);
void vec4Cross__FR4vec4R4vec4R4vec4(vec4& d, vec4& a, vec4& b);
void vec3Div__FR4vec3R4vec3f(vec3& d, vec3& v, f32 s);
void vec4Div__FR4vec4R4vec4f(vec4& d, vec4& v, f32 s);
void vec3Mul__FR4vec3R4vec3R4vec3(vec3& d, vec3& a, vec3& b);
void vec4Mul__FR4vec4R4vec4R4vec4(vec4& d, vec4& a, vec4& b);
void vec4Sub__FR4vec4R4vec4R4vec4(vec4& d, vec4& a, vec4& b);
void vec4Add__FR4vec4R4vec4R4vec4(vec4& d, vec4& a, vec4& b);
void vec3Scale__FR4vec3R4vec3f(vec3& d, vec3& v, f32 s);
void vec4Scale__FR4vec4R4vec4f(vec4& d, vec4& v, f32 s);
void vec4FTOI__FPlR4vec4(long* d, vec4& v);


/* ================= chunk 2: 0x800ADE30-0x800AE67C ================= */

f32 vec3LengthSquared__FR4vec3(vec3& v);
void vec4Apply__FR4vec4R4vec4R5mat44(vec4& d, vec4& v, mat44& m);
void vec4ApplyTrans__FR4vec4R4vec4R5mat44(vec4& d, vec4& v, mat44& m);
void vec4ApplyTransBody__FR4vec4R5mat44R4vec3(vec4& d, mat44& m, vec3& v);

/* 0x800ADE30 */
f32 vec3LengthSquared__FR4vec3(vec3& v)
{
    return Math3D_B::DotProduct(v, v);
}

/* 0x800ADE54 */
void vec4Apply__FR4vec4R4vec4R5mat44(vec4& d, vec4& v, mat44& m)
{
    sceSamp0ApplyMatrix((f32*) &d, (f32*) &m, (f32*) &v);
}

/* 0x800ADE80 */
void vec4ApplyTrans__FR4vec4R4vec4R5mat44(vec4& d, vec4& v, mat44& m)
{
    vec4ApplyTransBody__FR4vec4R5mat44R4vec3(d, m, *(vec3*) &v);
}

/* 0x800ADEAC */
long mathStub0__Fv(void)
{
    return 0;
}

/* 0x800ADEB4 */
void mathStub1__Fv(void)
{
}

/* 0x800ADEB8 */
void mathStub1b__Fv(void)
{
}

/* 0x800ADEBC */
long mathStub2__Fv(void)
{
    return 0;
}

/* 0x800ADEC4 */
long mathStub3__Fv(void)
{
    return 0;
}

/* Dead at link (mwld strips unreferenced statics) but present at compile
   time: orders the TU's .sdata2 literal pool the way the original's
   stripped functions did (1.0, 0.0, -1.0 before InvBasis introduces eps). */
static void poolOrder(vec4& v)
{
    v.x = 1.0f;
    v.y = 0.0f;
    v.z = -1.0f;
}

/* 0x800ADECC */
void vec3Clamp__FR4vec4R4vec4ff(vec4& d, vec4& v, f32 lo, f32 hi)
{
    memcpy(&d, &v, 0x10);
    if (d.x < lo) {
        d.x = lo;
    }
    if (d.y < lo) {
        d.y = lo;
    }
    if (d.z < lo) {
        d.z = lo;
    }
    if (d.x > hi) {
        d.x = hi;
    }
    if (d.y > hi) {
        d.y = hi;
    }
    if (d.z > hi) {
        d.z = hi;
    }
}

/* 0x800ADF74 */
void mat44SetRows__FR5mat44R4vec4R4vec4R4vec4R4vec4(mat44& m, vec4& r0, vec4& r1, vec4& r2, vec4& r3)
{
    memcpy(m.m[0], &r0, 0x10);
    memcpy(m.m[1], &r1, 0x10);
    memcpy(m.m[2], &r2, 0x10);
    memcpy(m.m[3], &r3, 0x10);
}

/* In-place transpose guts: static + defined-before so -inline auto folds it
   into mat44InvBasis; the inlinee's own i/j locals restore the target's
   IV-first web coloring (register-web coloring laws). */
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
void mat44InvBasis__FR5mat44R4vec4R4vec4R4vec4(mat44& d, vec4& r0, vec4& r1, vec4& r2)
{
    vec4 t;
    mat44 w;
    u8 pad[8]; /* unused, matches original frame */
    f32 neg = -1.0f;

    t.x = r0.x * neg;
    t.y = r0.y * neg;
    t.z = r0.z * neg;
    t.w = r0.w * neg;
    if (t.x * t.x + t.y * t.y + t.z * t.z >= 0.00000000000001f) {
        PSVECNormalize((Vec*) &t, (Vec*) w.m[0]);
    } else {
        w.m[0][2] = 0.0f;
        w.m[0][1] = 0.0f;
        w.m[0][0] = 0.0f;
    }
    w.m[0][3] = t.w;

    t.x = r1.x * neg;
    t.y = r1.y * neg;
    t.z = r1.z * neg;
    t.w = r1.w * neg;
    if (t.x * t.x + t.y * t.y + t.z * t.z >= 0.00000000000001f) {
        PSVECNormalize((Vec*) &t, (Vec*) w.m[1]);
    } else {
        w.m[1][2] = 0.0f;
        w.m[1][1] = 0.0f;
        w.m[1][0] = 0.0f;
    }
    w.m[1][3] = t.w;

    t.x = r2.x * neg;
    t.y = r2.y * neg;
    t.z = r2.z * neg;
    t.w = r2.w * neg;
    if (t.x * t.x + t.y * t.y + t.z * t.z >= 0.00000000000001f) {
        PSVECNormalize((Vec*) &t, (Vec*) w.m[2]);
    } else {
        w.m[2][2] = 0.0f;
        w.m[2][1] = 0.0f;
        w.m[2][0] = 0.0f;
    }
    w.m[2][3] = t.w;

    w.m[3][2] = 0.0f;
    w.m[3][1] = 0.0f;
    w.m[3][0] = 0.0f;
    w.m[3][3] = 1.0f;

    /* Transpose through the inlined static helper: open-coding this loop
       colors i LAST (r11) and shifts the four address webs down; the
       inlinee's own i/j webs give the target's IV-first coloring (r7..r11 =
       i,baseB,destB,baseA,destA). Register-web coloring laws, 2026-07-27. */
    transposeGuts(d, w);
}

/* 0x800AE244 */
void mat44LookAt__FR5mat44R4vec4R4vec4R4vec4(mat44& m, vec4& p, vec4& zd, vec4& yd)
{
    mat44 w;
    u8 pad0[0x40]; /* unused, matches original frame */
    vec4 vc;
    mat44 t;
    u8 pad1[0x20]; /* unused, matches original frame */
    f32 sum;

    memset(&w, 0, 0x40);
    w.m[3][3] = 1.0f;
    w.m[2][2] = 1.0f;
    w.m[1][1] = 1.0f;
    w.m[0][0] = 1.0f;
    sceSamp0OuterProduct((f32*) &vc, (f32*) &yd, (f32*) &zd);
    sceSamp0Normalize(w.m[0], (f32*) &vc);
    sceSamp0Normalize(w.m[2], (f32*) &zd);
    sceSamp0OuterProduct(w.m[1], w.m[2], w.m[0]);
    PSMTXCopy((MtxPtr) &w, (MtxPtr) &w);
    memcpy(w.m[3], w.m[3], 0x10);
    w.m[3][0] += p.x;
    w.m[3][1] += p.y;
    w.m[3][2] += p.z;
    w.m[3][3] += p.w;
    sceSamp0CopyMatrix((f32*) &t, (f32*) &w);
    sceSamp0TransposeMatrix((f32*) &m, (f32*) &w);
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
void mat44InvRigid__FR5mat44R5mat44(mat44& d, mat44& s)
{
    mat44 t;
    u8 pad[0xA0]; /* unused, matches original frame */
    f32 sum;

    sceSamp0CopyMatrix((f32*) &t, (f32*) &s);
    sceSamp0TransposeMatrix((f32*) &d, (f32*) &s);
    sum = t.m[3][0] * t.m[0][0] + t.m[3][1] * t.m[0][1] + t.m[3][2] * t.m[0][2];
    d.m[3][0] = -sum;
    sum = t.m[3][0] * t.m[1][0] + t.m[3][1] * t.m[1][1] + t.m[3][2] * t.m[1][2];
    d.m[3][1] = -sum;
    sum = t.m[3][0] * t.m[2][0] + t.m[3][1] * t.m[2][1] + t.m[3][2] * t.m[2][2];
    d.m[3][2] = -sum;
    d.m[2][3] = 0.0f;
    d.m[1][3] = 0.0f;
    d.m[0][3] = 0.0f;
    d.m[3][3] = 1.0f;
}

/* 0x800AE4C4: d = a x b via a transposed temp of b */
void mat44Mult__FR5mat44R5mat44R5mat44(mat44& d, mat44& a, mat44& b)
{
    mat44 t;
    mat44 pad0; /* unused, matches original frame */
    mat44 pad1;
    mat44 pad2;
    int i, j;

    PSMTXCopy((MtxPtr) &b, (MtxPtr) &t);
    memcpy(t.m[3], b.m[3], 0x10);
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            d.m[i][j] = a.m[0][j] * t.m[i][0] + a.m[1][j] * t.m[i][1] + a.m[2][j] * t.m[i][2] +
                        a.m[3][j] * t.m[i][3];
        }
    }
}

/* 0x800AE580 */
void vec4ApplyTransBody__FR4vec4R5mat44R4vec3(vec4& d, mat44& m, vec3& v)
{
    u8 pad0[8]; /* unused, matches original frame */
    vec3 t;
    u8 pad1[0x50]; /* unused, matches original frame */

    memcpy(&t, &v, 0xC);
    d.x = m.m[0][0] * t.x + m.m[1][0] * t.y + m.m[2][0] * t.z + m.m[3][0];
    d.y = m.m[0][1] * t.x + m.m[1][1] * t.y + m.m[2][1] * t.z + m.m[3][1];
    d.z = m.m[0][2] * t.x + m.m[1][2] * t.y + m.m[2][2] * t.z + m.m[3][2];
    d.w = m.m[0][3] * t.x + m.m[1][3] * t.y + m.m[2][3] * t.z + m.m[3][3];
}

/* 0x800AE67C */
void __as__5mat44FRC5mat44(mat44* self, const mat44& o)
{
    PSMTXCopy((MtxPtr) &o, (MtxPtr) self);
    memcpy(self->m[3], o.m[3], 0x10);
}

/* 0x800AE6C4 */
void identity__5mat44Fv(mat44* self)
{
    memset(self, 0, 0x40);
    self->m[0][0] = self->m[1][1] = self->m[2][2] = self->m[3][3] = 1.0f;
}

/* 0x800AE70C */
void vec4Normalize__FR4vec4R4vec4(vec4& d, vec4& v)
{
    u8 pad[8]; /* unused, matches original frame */

    if (v.x * v.x + v.y * v.y + v.z * v.z >= 0.00000000000001f) {
        PSVECNormalize((Vec*) &v, (Vec*) &d);
    } else {
        d.x = d.y = d.z = 0.0f;
    }
    d.w = v.w;
}

/* 0x800AE790 */
void vec4Cross__FR4vec4R4vec4R4vec4(vec4& d, vec4& a, vec4& b)
{
    vec4 pad; /* unused, matches original frame */

    PSVECCrossProduct((Vec*) &a, (Vec*) &b, (Vec*) &d);
    d.w = 0.0f; /* target pools lbl_80348A44 (0.0f), not 1.0f */
}

/* 0x800AE7D0 */
f32 DotProduct__8Math3D_BFR4vec3R4vec3(vec3& a, vec3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

/* 0x800AE7F8 */
void vec3Div__FR4vec3R4vec3f(vec3& d, vec3& v, f32 s)
{
    d.x = v.x / s;
    d.y = v.y / s;
    d.z = v.z / s;
}

/* 0x800AE820 */
void vec4Div__FR4vec4R4vec4f(vec4& d, vec4& v, f32 s)
{
    d.x = v.x / s;
    d.y = v.y / s;
    d.z = v.z / s;
    d.w = v.w / s;
}

/* 0x800AE854 */
void vec3Mul__FR4vec3R4vec3R4vec3(vec3& d, vec3& a, vec3& b)
{
    d.x = a.x * b.x;
    d.y = a.y * b.y;
    d.z = a.z * b.z;
}

/* 0x800AE888 */
void vec4Mul__FR4vec4R4vec4R4vec4(vec4& d, vec4& a, vec4& b)
{
    d.x = a.x * b.x;
    d.y = a.y * b.y;
    d.z = a.z * b.z;
    d.w = a.w * b.w;
}

/* 0x800AE8CC */
void vec4Sub__FR4vec4R4vec4R4vec4(vec4& d, vec4& a, vec4& b)
{
    d.x = a.x - b.x;
    d.y = a.y - b.y;
    d.z = a.z - b.z;
    d.w = a.w - b.w;
}

/* 0x800AE910 */
void vec4Add__FR4vec4R4vec4R4vec4(vec4& d, vec4& a, vec4& b)
{
    d.x = a.x + b.x;
    d.y = a.y + b.y;
    d.z = a.z + b.z;
    d.w = a.w + b.w;
}

/* 0x800AE954 */
void vec3Scale__FR4vec3R4vec3f(vec3& d, vec3& v, f32 s)
{
    d.x = v.x * s;
    d.y = v.y * s;
    d.z = v.z * s;
}

/* 0x800AE97C */
void vec4Scale__FR4vec4R4vec4f(vec4& d, vec4& v, f32 s)
{
    d.x = v.x * s;
    d.y = v.y * s;
    d.z = v.z * s;
    d.w = v.w * s;
}

/* 0x800AE9B0 (invented name; float->int vec4 convert, dst-first) */
void vec4FTOI__FPlR4vec4(long* d, vec4& v)
{
    d[0] = (long) v.x;
    d[1] = (long) v.y;
    d[2] = (long) v.z;
    d[3] = (long) v.w;
}

/* 0x800AEA0C */
void __as__4vec3FRC4vec3(vec3* self, const vec3& o)
{
    memcpy(self, &o, 0xC);
}

/* 0x800AEA30 */
void __as__4vec4FRC4vec4(vec4* self, const vec4& o)
{
    memcpy(self, &o, 0x10);
}

} /* extern "C" */
