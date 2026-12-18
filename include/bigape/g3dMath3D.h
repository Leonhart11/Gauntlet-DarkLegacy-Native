#ifndef BIGAPE_G3DMATH3D_H
#define BIGAPE_G3DMATH3D_H

/* PS2 library stand-ins at .text 0x800ADE30..0x800AEA54 (the unit this
 * project calls bigape/g3dMath3D.cpp). They are not Midway's bigape math
 * classes: every function is an Xbox code\fakeps2 function, matched by body,
 * signature and order (GC emits them in reverse Xbox source order):
 * - pbVec3LenSq, pbApplySRMatrix, pbApplyMatrix: Xbox vucode.obj
 *   (code\fakeps2\vucode.c; PS2 pb_vumath.S); PS2 MBWorldToScreen calls
 *   pbApplyMatrix where GC calls it.
 * - DelayThread, sceSdSetSwitch, sceSdSetParam, sceCdMmode, sceCdInit and the
 *   sceVu0* functions: Xbox fakelib.obj (code\fakeps2\fakelib.c), the PS2
 *   libvu0/libcdvd/libsd calls the PS2 callers make at the same places.
 * All have C linkage (Xbox publics _sceVu0CopyVector, _pbApplyMatrix, ...;
 * C units call them). Parameter names are the Xbox PDB's.
 *
 * Two views of the same functions:
 * - C++ (g3dMath3D.cpp, pb_tree.cpp): reference parameters to this unit's
 *   vec3 (f32[3]), vec4 (f32[4]) and mat44 (f32[4][4]) classes.
 * - C, or C++ with G3DMATH3D_C_VIEW defined (pb_objregs.cpp): untyped
 *   pointers, because the callers pass f32 arrays, matrices and struct members.
 *   The calling code is the same (a reference is passed as a pointer). The
 *   Xbox prototypes take float * and float (*)[4].
 * MWCC rejects the two views in one C++ unit ("illegal function overloading"),
 * so a C++ unit picks one. */

#include "types.h"

#if defined(__cplusplus) && !defined(G3DMATH3D_C_VIEW)
class vec3;
class vec4;
class mat44;
typedef vec3& G3DVec3Ref;
typedef vec4& G3DVec4Ref;
typedef mat44& G3DMat44Ref;
typedef const vec3& G3DVec3CRef;
typedef const vec4& G3DVec4CRef;
typedef const mat44& G3DMat44CRef;
typedef vec3* G3DVec3Ptr;
typedef vec4* G3DVec4Ptr;
typedef mat44* G3DMat44Ptr;
#else
typedef void* G3DVec3Ref;
typedef void* G3DVec4Ref;
typedef void* G3DMat44Ref;
typedef const void* G3DVec3CRef;
typedef const void* G3DVec4CRef;
typedef const void* G3DMat44CRef;
typedef void* G3DVec3Ptr;
typedef void* G3DVec4Ptr;
typedef void* G3DMat44Ptr;
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox vucode.obj */
f32 pbVec3LenSq(G3DVec3Ref vec);
void pbApplySRMatrix(G3DVec4Ref dst, G3DVec4Ref v, G3DMat44Ref m);
void pbApplyMatrix(G3DVec4Ref dst, G3DVec4Ref v, G3DMat44Ref m);

/* Xbox fakelib.obj: empty stubs. The PS2 callers' arguments are still passed. */
s32 DelayThread(s32 usec);
void sceSdSetSwitch(s32 entry, u32 value);
void sceSdSetParam(s32 entry, s32 value);
s32 sceCdMmode(s32 media);
s32 sceCdInit(s32 init_mode);

/* Xbox fakelib.obj: libvu0 */
void sceVu0ClampVector(G3DVec4Ref vOut, G3DVec4Ref vIn, f32 min, f32 max);
void sceVu0LightColorMatrix(G3DMat44Ref m, G3DVec4Ref c0, G3DVec4Ref c1, G3DVec4Ref c2,
                            G3DVec4Ref a);
void sceVu0NormalLightMatrix(G3DMat44Ref m, G3DVec4Ref l0, G3DVec4Ref l1, G3DVec4Ref l2);
void sceVu0CameraMatrix(G3DMat44Ref m, G3DVec4Ref p, G3DVec4Ref zd, G3DVec4Ref yd);
void sceVu0InversMatrix(G3DMat44Ref mOut, G3DMat44Ref mIn);
void sceVu0MulMatrix(G3DMat44Ref mOut, G3DMat44Ref mTransf, G3DMat44Ref mIn);
void sceVu0ApplyMatrix(G3DVec4Ref vOut, G3DMat44Ref m, G3DVec3Ref vIn);
void sceVu0CopyMatrix(G3DMat44Ptr mOut, G3DMat44CRef mIn);
void sceVu0UnitMatrix(G3DMat44Ptr m);
void sceVu0Normalize(G3DVec4Ref vOut, G3DVec4Ref vIn);
void sceVu0OuterProduct(G3DVec4Ref vOut, G3DVec4Ref vIn1, G3DVec4Ref vIn2);
f32 sceVu0InnerProduct(G3DVec3Ref vIn1, G3DVec3Ref vIn2);
void sceVu0DivVectorXYZ(G3DVec3Ref vOut, G3DVec3Ref vIn, f32 q);
void sceVu0DivVector(G3DVec4Ref vOut, G3DVec4Ref vIn, f32 q);
void sceVu0MulVectorXYZ(G3DVec3Ref vOut, G3DVec3Ref vIn1, G3DVec3Ref vIn2);
void sceVu0MulVector(G3DVec4Ref vOut, G3DVec4Ref vIn1, G3DVec4Ref vIn2);
void sceVu0SubVector(G3DVec4Ref vOut, G3DVec4Ref vIn1, G3DVec4Ref vIn2);
void sceVu0AddVector(G3DVec4Ref vOut, G3DVec4Ref vIn1, G3DVec4Ref vIn2);
void sceVu0ScaleVectorXYZ(G3DVec3Ref vOut, G3DVec3Ref vIn, f32 s);
void sceVu0ScaleVector(G3DVec4Ref vOut, G3DVec4Ref vIn, f32 s);
void sceVu0FTOI0Vector(long* vOut, G3DVec4Ref vIn);
void sceVu0CopyVectorXYZ(G3DVec3Ptr vOut, G3DVec3CRef vIn);
void sceVu0CopyVector(G3DVec4Ptr vOut, G3DVec4CRef vIn);

#ifdef __cplusplus
}
#endif

#endif
