#ifndef GAME_PS2_ML_FMATH_H
#define GAME_PS2_ML_FMATH_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern f32 sint;
extern f32 cost;
extern u32 latest_seed;

/* Shared unit vectors and basis matrices. */
extern f32 zerovector[4];
extern f32 unitvector[4];
extern f32 uvector[4];
extern f32 lvector[4];
extern f32 fvector[4];
extern f32 bvector[4];
extern f32 unitmat[16];
extern f32 downmat[16];

f32 smallsqrt(f32 x);
f32 fqdist(f32 x, f32 y);
u32 RandInt(u32 max);
f32 Random(f32 max);
void Randomize(u32 seed);
void ExtractYPR(const f32* mat, f32* pyr);
void ExtractPYR(const f32* mat, f32* pyr);
f32 AddAngle(f32 a, f32 b);
f32 SubAngle(f32 a, f32 b);
f32 FixAngle(f32 a);
void GetYawPitch(const f32* dvec, f32* yawp, f32* pitp);
void CreateYPRMatrix(f32* mat, const f32* pyr);
void CreateRYPMatrix(f32* mat, const f32* pyr);
void CreatePYRMatrix(f32* mat, const f32* pyr);
void CreateDirMatrix(f32* mat, f32* dir, f32* camz);

void ReflectVector2D(const f32* v1, const f32* norm, f32* v2);
void ReflectVector(const f32* v1, const f32* norm, f32* v2);
f64 SlowNormalVector2D(f32* v);
f32 NormalVector2D(f32* v);
f64 SlowNormalVector(f32* v);
f32 NormalVector(f32* v);

void MulBodyVecMat4(const f32* vin, f32* vout, const f32* M);
void MulVec4Mat3(const f32* vin, f32* vout, const f32* M);
void MulVecMat3(const f32* vin, f32* vout, const f32* M);
void MulVec4Mat4(const f32* vin, f32* vout, const f32* M);
void MulVecMat4(const f32* vin, f32* vout, const f32* M);
void PitchVec3(const f32* src, f32* dst, f32 pitch);
void YawVec3(const f32* src, f32* dst, f32 yaw);
void WorldVector(const f32* bodvec, f32* uvec, const f32* uvs);
void BodyVector(const f32* uvec, f32* bodvec, const f32* uvs);

void MulMat3(f32* b, f32* a, f32* c);
void ExtractScaleMat4(const f32* m, f32* s);
void MulMat4Scale(f32* a, f32* b, f32* c, f32* sc);
void MulMat4(f32* a, f32* b, f32* c);
void RollMat3(f32* uv, f32 angle);
void PitchMat3(f32* uv, f32 angle);
void YawMat3(f32* uv, f32 angle);
void WRollMat3(f32* uv, f32 angle);
void WPitchMat3(f32* uv, f32 angle);
void WYawMat3(f32* uv, f32 angle);
void ScaleMat3Vec3(const f32* a, f32* b, const f32* s);
void InvertMat4(const f32* mat, f32* mat2);
void CopyMat3(const f32* a, f32* b);
void CopyMat4(const f32* a, f32* b);
s32 Round(f32 x);

#ifdef __cplusplus
}
#endif

#endif
