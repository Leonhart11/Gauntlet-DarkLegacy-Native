/* code/fakeps2/vucode.c (Xbox vucode.obj), .text 0x800ADE30-0x800ADEAC: the
 * PS2 VU0 routines of pb_vumath.S, on top of fakelib's sceVu0* and mathfunc's
 * sceSamp0* functions. Xbox vucode.obj also has pbScaleMatrix, pbVec3Len and
 * init_pb_clip_vucode_info; GC has no copy of them (unreferenced, stripped). */

#include "types.h"
#include "code/fakeps2/vucode.h"
#include "code/fakeps2/fakelib.h"
#include "code/game/mathfunc.h"

/* 0x800ADE30 */
f32 pbVec3LenSq(f32* vec)
{
    return sceVu0InnerProduct(vec, vec);
}

/* 0x800ADE54 */
void pbApplySRMatrix(f32* dst, f32* v, f32 (*m)[4])
{
    sceSamp0ApplyMatrix(dst, m, v);
}

/* 0x800ADE80 */
void pbApplyMatrix(f32* dst, f32* v, f32 (*m)[4])
{
    sceVu0ApplyMatrix(dst, m, v);
}
