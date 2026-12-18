#ifndef CODE_FAKEPS2_VUCODE_H
#define CODE_FAKEPS2_VUCODE_H

/* Xbox code\fakeps2\vucode.c: C versions of the PS2 VU0 assembly routines
 * (PS2 pb_vumath.S). Parameter names are the Xbox PDB's. */

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

f32 pbVec3LenSq(f32* vec);
void pbApplySRMatrix(f32* dst, f32* v, f32 (*m)[4]);
void pbApplyMatrix(f32* dst, f32* v, f32 (*m)[4]);

#ifdef __cplusplus
}
#endif

#endif
