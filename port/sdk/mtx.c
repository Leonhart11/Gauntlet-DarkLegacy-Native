/* PC version of the Nintendo SDK: the matrix and vector calls the game uses (MTX library, plain C). */
#include "types.h"
#include <dolphin/mtx.h>
#include <math.h>

void PSMTXIdentity(Mtx m) {
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++) m[i][j] = (i == j) ? 1.0f : 0.0f;
}

void PSMTXCopy(Mtx src, Mtx dst) {
    int i, j;
    if (src == dst) return;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++) dst[i][j] = src[i][j];
}

void PSMTXConcat(Mtx a, Mtx b, Mtx ab) {
    Mtx t;
    int i, j;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + (j == 3 ? a[i][3] : 0.0f);
        }
    }
    PSMTXCopy(t, ab);
}

void PSMTXTranspose(Mtx src, Mtx xPose) {
    Mtx t;
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) t[i][j] = src[j][i];
    t[0][3] = t[1][3] = t[2][3] = 0.0f;
    PSMTXCopy(t, xPose);
}

void PSMTXMultVec(Mtx m, Vec* src, Vec* dst) {
    Vec v = *src;
    dst->x = m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z + m[0][3];
    dst->y = m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z + m[1][3];
    dst->z = m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z + m[2][3];
}

void PSVECCrossProduct(Vec* a, Vec* b, Vec* axb) {
    Vec r;
    r.x = a->y * b->z - a->z * b->y;
    r.y = a->z * b->x - a->x * b->z;
    r.z = a->x * b->y - a->y * b->x;
    *axb = r;
}

void PSVECNormalize(Vec* src, Vec* unit) {
    f32 len = src->x * src->x + src->y * src->y + src->z * src->z;
    f32 inv = (f32)(1.0 / sqrt(len));
    unit->x = src->x * inv;
    unit->y = src->y * inv;
    unit->z = src->z * inv;
}

void C_MTXOrtho(Mtx44 m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f) {
    f32 tmp;
    tmp = 1.0f / (r - l);
    m[0][0] = 2.0f * tmp; m[0][1] = 0.0f; m[0][2] = 0.0f; m[0][3] = -(r + l) * tmp;
    tmp = 1.0f / (t - b);
    m[1][0] = 0.0f; m[1][1] = 2.0f * tmp; m[1][2] = 0.0f; m[1][3] = -(t + b) * tmp;
    tmp = 1.0f / (f - n);
    m[2][0] = 0.0f; m[2][1] = 0.0f; m[2][2] = -1.0f * tmp; m[2][3] = -f * tmp;
    m[3][0] = 0.0f; m[3][1] = 0.0f; m[3][2] = 0.0f; m[3][3] = 1.0f;
}
