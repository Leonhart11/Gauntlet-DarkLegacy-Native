#ifndef CODE_GAME_MATHFUNC_H
#define CODE_GAME_MATHFUNC_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* PS2 SDK sample math library (sceSamp0*), kept with its PS2 argument order
 * (destination first) and 4x4 matrices. */
typedef f32 SAMPVECTOR[4];
typedef f32 SAMPMATRIX[4][4];

void sceSamp0RotCameraMatrix(SAMPMATRIX m, SAMPVECTOR p, SAMPVECTOR zd, SAMPVECTOR yd);
void sceSamp0MulMatrix(SAMPMATRIX m0, SAMPMATRIX m1, SAMPMATRIX m2);
void sceSamp0ApplyMatrix(SAMPVECTOR v0, SAMPMATRIX m0, SAMPVECTOR v1);
void sceSamp0MultVec(SAMPVECTOR v0, SAMPMATRIX m, SAMPVECTOR v1);
void sceSamp0TransposeMatrix(SAMPMATRIX m0, SAMPMATRIX m1);
void sceSamp0InversMatrix(SAMPMATRIX m0, SAMPMATRIX m1);
void sceSamp0CopyMatrix(SAMPMATRIX m0, SAMPMATRIX m1);
void sceSamp0CopyMatrix34(SAMPMATRIX m0, SAMPMATRIX m1);
void sceSamp0Normalize(SAMPVECTOR v0, SAMPVECTOR v1);
void sceSamp0OuterProduct(SAMPVECTOR v0, SAMPVECTOR v1, SAMPVECTOR v2);

#ifdef __cplusplus
}
#endif

#endif
