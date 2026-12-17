#ifndef GAME_G3D_G3DMATH3D_H
#define GAME_G3D_G3DMATH3D_H

#include "types.h"

/* g3d/g3dMath3D.cpp: Midway 3D math helpers on the C++ classes vec3 (f32[3]),
 * vec4 (f32[4]) and mat44 (f32[4][4]). The unit defines every function with C
 * linkage under its C++ mangled name, so C units call them by that name.
 *
 * Two views of the same functions:
 * - C++ (g3dMath3D.cpp, pb_tree.cpp): reference parameters to the classes.
 * - C, or C++ with G3DMATH3D_C_VIEW defined (pb_objregs.cpp): untyped
 *   pointers, because the callers pass f32 arrays, matrices and struct members
 *   that are not vec3/vec4/mat44 objects. The calling code is the same (a
 *   reference is passed as a pointer).
 * MWCC rejects the two views in one C++ unit ("illegal function overloading"),
 * so a C++ unit picks one. */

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

f32 vec3LengthSquared__FR4vec3(G3DVec3Ref v);
void vec4Apply__FR4vec4R4vec4R5mat44(G3DVec4Ref d, G3DVec4Ref v, G3DMat44Ref m);
void vec4ApplyTrans__FR4vec4R4vec4R5mat44(G3DVec4Ref d, G3DVec4Ref v, G3DMat44Ref m);
void vec4ApplyTransBody__FR4vec4R5mat44R4vec3(G3DVec4Ref d, G3DMat44Ref m, G3DVec3Ref v);
void vec3Clamp__FR4vec4R4vec4ff(G3DVec4Ref d, G3DVec4Ref v, f32 lo, f32 hi);

void mat44SetRows__FR5mat44R4vec4R4vec4R4vec4R4vec4(G3DMat44Ref m, G3DVec4Ref r0, G3DVec4Ref r1,
                                                    G3DVec4Ref r2, G3DVec4Ref r3);
void mat44InvBasis__FR5mat44R4vec4R4vec4R4vec4(G3DMat44Ref d, G3DVec4Ref r0, G3DVec4Ref r1,
                                               G3DVec4Ref r2);
void mat44LookAt__FR5mat44R4vec4R4vec4R4vec4(G3DMat44Ref m, G3DVec4Ref p, G3DVec4Ref zd,
                                             G3DVec4Ref yd);
void mat44InvRigid__FR5mat44R5mat44(G3DMat44Ref d, G3DMat44Ref s);
void mat44Mult__FR5mat44R5mat44R5mat44(G3DMat44Ref d, G3DMat44Ref a, G3DMat44Ref b);

/* operator= and mat44::identity, this first */
void __as__4vec3FRC4vec3(G3DVec3Ptr self, G3DVec3CRef o);
void __as__4vec4FRC4vec4(G3DVec4Ptr self, G3DVec4CRef o);
void __as__5mat44FRC5mat44(G3DMat44Ptr self, G3DMat44CRef o);
void identity__5mat44Fv(G3DMat44Ptr self);
f32 DotProduct__8Math3D_BFR4vec3R4vec3(G3DVec3Ref a, G3DVec3Ref b);

/* The GCN port rewrites the Xbox by-value operators as void dst-first
   helpers; callers routinely pass the same object as dst and src (the
   serialized per-component codegen follows from that aliasing).
   These names are invented -- no 3-arg forms exist in the Xbox PDB. */
void vec4Normalize__FR4vec4R4vec4(G3DVec4Ref d, G3DVec4Ref v);
void vec4Cross__FR4vec4R4vec4R4vec4(G3DVec4Ref d, G3DVec4Ref a, G3DVec4Ref b);
void vec3Div__FR4vec3R4vec3f(G3DVec3Ref d, G3DVec3Ref v, f32 s);
void vec4Div__FR4vec4R4vec4f(G3DVec4Ref d, G3DVec4Ref v, f32 s);
void vec3Mul__FR4vec3R4vec3R4vec3(G3DVec3Ref d, G3DVec3Ref a, G3DVec3Ref b);
void vec4Mul__FR4vec4R4vec4R4vec4(G3DVec4Ref d, G3DVec4Ref a, G3DVec4Ref b);
void vec4Sub__FR4vec4R4vec4R4vec4(G3DVec4Ref d, G3DVec4Ref a, G3DVec4Ref b);
void vec4Add__FR4vec4R4vec4R4vec4(G3DVec4Ref d, G3DVec4Ref a, G3DVec4Ref b);
void vec3Scale__FR4vec3R4vec3f(G3DVec3Ref d, G3DVec3Ref v, f32 s);
void vec4Scale__FR4vec4R4vec4f(G3DVec4Ref d, G3DVec4Ref v, f32 s);
void vec4FTOI__FPlR4vec4(long* d, G3DVec4Ref v);

/* Empty stubs standing in for PS2 calls. The mangled names take no
 * arguments, but the C callers (dcsdrv.c, mempool.c, psx2.c) still pass the
 * PS2 call's arguments, so the C view declares those. */
#if defined(__cplusplus)
long mathStub0__Fv(void);
void mathStub1__Fv(void);
void mathStub1b__Fv(void);
long mathStub2__Fv(void);
long mathStub3__Fv(void);
#else
long mathStub0__Fv(s32 a);
void mathStub1__Fv(s32 a);
void mathStub1b__Fv(s32 a, s32 b);
long mathStub2__Fv(s32 a);
long mathStub3__Fv(s32 a);
#endif

#ifdef __cplusplus
}
#endif

#endif
