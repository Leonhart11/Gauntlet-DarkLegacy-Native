#ifndef GAME_PS2_ML_FFSINCOS_H
#define GAME_PS2_ML_FFSINCOS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Fast polynomial sine/cosine; ffcos(x) = ffsin(x + pi/2). */
f32 ffsin(f32 x);
f32 ffcos(f32 x);

#ifdef __cplusplus
}
#endif

#endif
