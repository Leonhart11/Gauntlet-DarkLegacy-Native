/* game/world/btricol.c: .text 0x8002109C..0x80022734. */
#include "common.h"
#include "game/world/btricol.h"


static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

static inline f32 sqrtf_accurate(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

void BodyVectorNorm(f32 *uvec, f32 *bodvec, f32 *n, f32 s);
void WorldVectorNorm(f32 *uvec, f32 *n, f32 bv0, f32 bv1, f32 bv2, f32 s);
/* ps2/ml_fmath.c; not via its header, see the note at SlowNormalVector. */
f32 fqdist(f32 x, f32 z);
s32 TriLineCol(coltri *tri, f32 *col) {
    f32 pos[3];
    f32 norm[4];
    f32 tpB[4];
    f32 tpA[4];
    f32 tmp[4];
    f32 delta[2];
    f32 hit[3];
    f32 t, sum;
    f32 x0, z0, v3x, v3z;

    pos[0] = tri->V1[0];
    pos[1] = tri->V1[1];
    pos[2] = tri->V1[2];
    norm[0] = tri->norm[0];
    norm[1] = tri->norm[1];
    norm[2] = tri->norm[2];
    tmp[0] = TColLastP[4] - pos[0];
    tmp[1] = TColLastP[5] - pos[1];
    tmp[2] = TColLastP[6] - pos[2];
    BodyVectorNorm(tmp, tpB, norm, tri->scale);
    if (tpB[1] < 0.0) {
        return 0;
    }
    tmp[0] = TColLastP[0] - pos[0];
    tmp[1] = TColLastP[1] - pos[1];
    tmp[2] = TColLastP[2] - pos[2];
    BodyVectorNorm(tmp, tpA, norm, tri->scale);
    if (tpB[1] < tpA[1]) {
        return 0;
    }
    if ((tpB[1] > 0.0 && tpA[1] > 0.0) || (tpB[1] < 0.0 && tpA[1] < 0.0)) {
        return 0;
    }
    delta[0] = tpA[0] - tpB[0];
    delta[1] = tpA[2] - tpB[2];
    if (fqdist(delta[0], delta[1]) > 0.01) {
        sum = fabsf_inline(tpB[1]) + fabsf_inline(tpA[1]);
        if (0.0f == sum) {
            t = 1000.0 * fabsf_inline(tpB[1]);
        } else {
            t = fabsf_inline(tpB[1]) / sum;
        }
        hit[0] = delta[0] * t + tpB[0];
        hit[2] = delta[1] * t + tpB[2];
    } else {
        hit[0] = tpB[0];
        hit[2] = tpB[2];
    }
    x0 = 0.015625 * tri->v2x;
    z0 = 0.015625 * tri->v2z;
    v3x = 0.015625 * tri->v3x;
    v3z = 0.015625 * tri->v3z;
    if (x0 * hit[2] - z0 * hit[0] > 0.0) {
        return 0;
    }
    if ((v3x - x0) * (hit[2] - z0) - (v3z - z0) * (hit[0] - x0) > 0.0) {
        return 0;
    }
    if (-v3x * (hit[2] - v3z) - -v3z * (hit[0] - v3x) > 0.0) {
        return 0;
    }
    if (col != NULL) {
        WorldVectorNorm(col, norm, hit[0], 0.0f, hit[2], tri->scale);
        col[0] += pos[0];
        col[1] += pos[1];
        col[2] += pos[2];
    }
    return 1;
}

void BodyVectorNorm(f32 *uvec, f32 *bodvec, f32 *n, f32 s);
void WorldVectorNorm(f32 *uvec, f32 *n, f32 bv0, f32 bv1, f32 bv2, f32 s);
f32 LineLineDist3D2D(f32 *l1A, f32 *l1B, f32 *col, f32 *l2A, f32 *l2B, s32 onplane);
f32 BTriLineCol(coltri *tri, f32 *col, f32 rad) {
    f32 sqrad;
    f32 best;
    f32 ox;
    f32 oy;
    f32 oz;
    f32 px, pz;
    f32 dx1, dz1;
    s32 inside;
    f32 norm[10];
    f32 tpB[4];
    f32 tpA[4];
    f32 d[4];
    f32 hit[4];
    f32 q2[5];
    f32 q1[4];
    f32 q0[4];
    f32 tmp[6];
    f32 tmp2[5];
    f32 *lt;

    px = 0.0f;
    ox = tri->V1[0];
    oy = tri->V1[1];
    oz = tri->V1[2];
    lt = TColLastP;
    norm[0] = tri->norm[0];
    pz = px;
    norm[1] = tri->norm[1];
    best = px;
    norm[2] = tri->norm[2];
    d[0] = lt[4] - ox;
    d[1] = lt[5] - oy;
    d[2] = lt[6] - oz;
    BodyVectorNorm(d, tpB, norm, tri->scale);
    if (tpB[1] < 0.0) {
        return -1.0f;
    }
    d[0] = lt[0] - ox;
    d[1] = lt[1] - oy;
    d[2] = lt[2] - oz;
    BodyVectorNorm(d, tpA, norm, tri->scale);
    if (tpB[1] < tpA[1]) {
        return -1.0f;
    }
    sqrad = rad * rad;
    if ((tpB[1] > 0.0 && tpA[1] > 0.0) || (tpB[1] < 0.0 && tpA[1] < 0.0)) {
        if ((tpB[1] > rad && tpA[1] > rad) || (tpB[1] < -rad && tpA[1] < -rad)) {
            return -1.0f;
        }
        inside = 0;
    } else {
        inside = 1;
        dx1 = tpA[0] - tpB[0];
        dz1 = tpA[2] - tpB[2];
        if (fqdist(dx1, dz1) > 0.001) {
            f32 s = fabsf_inline(tpB[1]) + fabsf_inline(tpA[1]);
            if (0.0 == s) {
                inside = 0;
            } else {
                f32 t = fabsf_inline(tpB[1]) / s;
                px = dx1 * t + tpB[0];
                pz = dz1 * t + tpB[2];
            }
        } else {
            px = tpB[0];
            pz = tpB[2];
        }
    }
    q2[0] = 0.0f;
    q2[1] = 0.0f;
    q2[2] = 0.0f;
    q1[0] = 0.015625 * tri->v2x;
    q1[2] = 0.015625 * tri->v2z;
    q0[0] = 0.015625 * tri->v3x;
    q0[2] = 0.015625 * tri->v3z;
    if (inside) {
        s32 ok = 1;
        if (q1[0] * pz - q1[2] * px > 0.0) {
            best = LineLineDist3D2D(tpB, tpA, hit, q2, q1, 1);
            ok = 0;
        }
        if ((q0[0] - q1[0]) * (pz - q1[2]) - (q0[2] - q1[2]) * (px - q1[0]) > 0.0) {
            f32 t = LineLineDist3D2D(tpB, tpA, tmp, q1, q0, 1);
            if (ok || t < best) {
                best = t;
                hit[0] = tmp[0];
                hit[1] = tmp[1];
                hit[2] = tmp[2];
            }
            ok = 0;
        }
        if (-q0[0] * (pz - q0[2]) - -q0[2] * (px - q0[0]) > 0.0) {
            f32 t = LineLineDist3D2D(tpB, tpA, tmp, q2, q0, 1);
            if (ok || t < best) {
                best = t;
                hit[0] = tmp[0];
                hit[1] = tmp[1];
                hit[2] = tmp[2];
            }
            ok = 0;
        }
        if (!ok) {
            if (best > sqrad) {
                return -1.0f;
            }
        } else {
            hit[0] = px;
            hit[1] = 0.0f;
            hit[2] = pz;
        }
    } else {
        s32 m;
        s32 e0 = 1;
        s32 e1 = 1;
        f32 x0, z0, x1, z1;
        if (fabsf_inline(tpB[1]) < fabsf_inline(tpA[1])) {
            m = 1;
        } else if (tpB[1] == tpA[1]) {
            m = 3;
        } else {
            m = 2;
        }
        x0 = tpB[0];
        z0 = tpB[2];
        x1 = tpA[0];
        z1 = tpA[2];
        if (q1[0] * z0 - q1[2] * x0 > 0.0) {
            e0 = 0;
            if (!(m & 2)) {
                goto chk;
            }
        }
        if (q1[0] * z1 - q1[2] * x1 > 0.0) {
            e1 = 0;
            if (!(m & 1)) {
                goto chk;
            }
        }
        if ((q0[0] - q1[0]) * (z0 - q1[2]) - (q0[2] - q1[2]) * (x0 - q1[0]) > 0.0) {
            e0 = 0;
            if (!(m & 2)) {
                goto chk;
            }
        }
        if ((q0[0] - q1[0]) * (z1 - q1[2]) - (q0[2] - q1[2]) * (x1 - q1[0]) > 0.0) {
            e1 = 0;
            if (!(m & 1)) {
                goto chk;
            }
        }
        if (-q0[0] * (z0 - q0[2]) - -q0[2] * (x0 - q0[0]) > 0.0) {
            e0 = 0;
            if (!(m & 2)) {
                goto chk;
            }
        }
        if (-q0[0] * (z1 - q0[2]) - -q0[2] * (x1 - q0[0]) > 0.0) {
            e1 = 0;
        }
    chk:
        if (e0 && (m & 1)) {
            hit[0] = x0;
            hit[1] = tpB[1];
            hit[2] = z0;
            hit[1] = 0.0f;
        } else if (e1 && (m & 2)) {
            hit[0] = x1;
            hit[1] = tpA[1];
            hit[2] = z1;
            hit[1] = 0.0f;
        } else {
            f32 t;
            best = LineLineDist3D2D(tpB, tpA, hit, q2, q1, 0);
            t = LineLineDist3D2D(tpB, tpA, tmp2, q1, q0, 0);
            if (t < best) {
                best = t;
                hit[0] = tmp2[0];
                hit[1] = tmp2[1];
                hit[2] = tmp2[2];
            }
            t = LineLineDist3D2D(tpB, tpA, tmp2, q2, q0, 0);
            if (t < best) {
                best = t;
                hit[0] = tmp2[0];
                hit[1] = tmp2[1];
                hit[2] = tmp2[2];
            }
            if (best > sqrad) {
                return -1.0f;
            }
        }
    }
    if (col != NULL) {
        WorldVectorNorm(col, norm, hit[0], hit[1], hit[2], tri->scale);
        col[0] += ox;
        col[1] += oy;
        col[2] += oz;
    }
    return best;
}

void BodyVectorNorm(f32 *uvec, f32 *bodvec, f32 *n, f32 s) {
    f32 vy = n[1];
    f32 vx, vz;
    f32 xs, zs;
    f32 x, y, z;

    if (vy > 0.999999) {
        bodvec[0] = uvec[0];
        bodvec[1] = uvec[1];
        bodvec[2] = uvec[2];
        return;
    }
    if (vy < (-0.999999)) {
        bodvec[0] = uvec[0];
        bodvec[1] = -uvec[1];
        bodvec[2] = -uvec[2];
        return;
    }
    x = uvec[0];
    y = uvec[1];
    z = uvec[2];
    vx = n[0];
    vz = n[2];
    xs = vx * s;
    zs = vz * s;
    bodvec[0] = -x * zs + z * xs;
    bodvec[1] = x * vx + y * vy + z * vz;
    bodvec[2] = vy * (-x * xs) + s * (y * (1.0f - vy * vy)) + zs * (-z * vy);
}

void WorldVectorNorm(f32 *uvec, f32 *n, f32 bv0, f32 bv1, f32 bv2, f32 s) {
    f32 vy = n[1];
    f32 nz;
    f32 vx;
    f32 xs;
    f32 vz;
    f32 zs;

    if (vy > 0.999999) {
        uvec[0] = bv0;
        uvec[1] = bv1;
        uvec[2] = bv2;
        return;
    }
    if (vy < (-0.999999)) {
        uvec[0] = bv0;
        uvec[1] = -bv1;
        uvec[2] = -bv2;
        return;
    }
    vx = n[0];
    nz = -bv2;
    vz = n[2];
    xs = vx * s;
    zs = vz * s;
    uvec[0] = vy * (nz * xs) + (-bv0 * zs + bv1 * vx);
    uvec[1] = bv1 * vy + s * (bv2 * (1.0f - vy * vy));
    uvec[2] = zs * (nz * vy) + (bv0 * xs + bv1 * vz);
}


f32 PointLineDist2D(f32 *pt, f32 *lA, f32 *dA, f32 *col);
/* Not via game/ps2/ml_fmath.h: this code was compiled against an f32 return
 * (no frsp after the call; the f64 prototype changes the code); ml_fmath.c
 * defines it returning f64. */
f32 SlowNormalVector(f32 *);
f32 LineLineDist3D2D(f32 *l1A, f32 *l1B, f32 *col, f32 *l2A, f32 *l2B, s32 onplane) {
    f32 l1d[4];
    f32 l2d[4];
    f32 dist;
    /* the original's 7 parameters (Xbox PDB); the definition below adds
     * 7 frame-pad parameters, so it cannot share this prototype */
    f32 LineLineDist(f32 *L1pt, f32 *L1dir, f32 L1len, f32 *L1isect,
                     f32 *L2pt, f32 *L2dir, f32 L2len);

    l1d[0] = l1B[0] - l1A[0];
    l1d[1] = l1B[1] - l1A[1];
    l1d[2] = l1B[2] - l1A[2];
    l2d[0] = l2B[0] - l2A[0];
    l2d[1] = l2B[1] - l2A[1];
    l2d[2] = l2B[2] - l2A[2];
    dist = sqrtf_accurate(l1d[0] * l1d[0] + l1d[2] * l1d[2]);
    if (dist < 0.001) {
        f32 y;
        f32 r = PointLineDist2D(l1A, l2A, l2d, col);
        if (onplane) {
            y = 0.0f;
        } else if (fabsf_inline(l1A[1]) <= fabsf_inline(l1B[1])) {
            y = l1A[1];
        } else {
            y = l1B[1];
        }
        col[1] = 0.0f;
        return y * y + r;
    } else {
        f32 tmp[2];
        f32 l2pt[4];
        f32 l2len, l1len;
        l2pt[0] = l2A[0];
        l2pt[1] = l2A[1];
        l2pt[2] = l2A[2];
        l2pt[1] = 0.0f;
        l2d[1] = 0.0f;
        l2len = SlowNormalVector(l2d);
        l1len = SlowNormalVector(l1d);
        return LineLineDist(l2pt, l2d, l2len, col, l1A, l1d, l1len);
    }
}


static inline void crossVec(f32 *r, f32 *a, f32 *b) {
    r[0] = a[1] * b[2] - a[2] * b[1];
    r[1] = a[2] * b[0] - a[0] * b[2];
    r[2] = a[0] * b[1] - a[1] * b[0];
}

static inline void subVec(f32 *r, f32 *a, f32 *b) {
    r[0] = a[0] - b[0];
    r[1] = a[1] - b[1];
    r[2] = a[2] - b[2];
}

static inline void closestOnSegV(f32 *p, f32 *d, f32 *q, f32 max, f32 *out, f32 *res) {
    f32 tmp[3];
    f32 vx, vy, vz;
    f32 e[3];
    f32 t;

    if (out == NULL) {
        out = tmp;
    }
    vx = q[0] - p[0];
    vy = q[1] - p[1];
    vz = q[2] - p[2];
    t = vx * d[0] + vy * d[1] + vz * d[2];
    if (t < 0.0f) {
        out[0] = p[0];
        out[1] = p[1];
        out[2] = p[2];
    } else if (t >= max) {
        out[0] = d[0] * max + p[0];
        out[1] = d[1] * max + p[1];
        out[2] = d[2] * max + p[2];
    } else {
        out[0] = d[0] * t + p[0];
        out[1] = d[1] * t + p[1];
        out[2] = d[2] * t + p[2];
    }
    e[0] = out[0] - q[0];
    e[1] = out[1] - q[1];
    e[2] = out[2] - q[2];
    *res = e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
}

#define CLOSEST_ON_SEG(res, p, d, q, max, outp)                 \
    {                                                           \
        f32 tmp_[3];                                            \
        f32 v_[3];                                              \
        f32 e_[3];                                              \
        f32 t_;                                                 \
        f32 *o_ = (outp);                                       \
        if (o_ == NULL) {                                       \
            o_ = tmp_;                                          \
        }                                                       \
        v_[0] = (q)[0] - (p)[0];                                \
        v_[1] = (q)[1] - (p)[1];                                \
        v_[2] = (q)[2] - (p)[2];                                \
        t_ = v_[0] * (d)[0] + v_[1] * (d)[1] + v_[2] * (d)[2];  \
        if (t_ < 0.0f) {                                        \
            o_[0] = (p)[0];                                     \
            o_[1] = (p)[1];                                     \
            o_[2] = (p)[2];                                     \
        } else if (t_ >= (max)) {                               \
            o_[0] = (d)[0] * (max) + (p)[0];                    \
            o_[1] = (d)[1] * (max) + (p)[1];                    \
            o_[2] = (d)[2] * (max) + (p)[2];                    \
        } else {                                                \
            o_[0] = (d)[0] * t_ + (p)[0];                       \
            o_[1] = (d)[1] * t_ + (p)[1];                       \
            o_[2] = (d)[2] * t_ + (p)[2];                       \
        }                                                       \
        e_[0] = o_[0] - (q)[0];                                 \
        e_[1] = o_[1] - (q)[1];                                 \
        e_[2] = o_[2] - (q)[2];                                 \
        res = e_[0] * e_[0] + e_[1] * e_[1] + e_[2] * e_[2];    \
    }

/* Xbox BTRICOL.OBJ static LineLineDist (PDB): float(float *L1pt, float
 * *L1dir, float L1len, float *L1isect, float *L2pt, float *L2dir, float
 * L2len); the only caller passes these 7. pad0..pad6 are not original
 * parameters: never read, they only give the 28 bytes at the bottom of the
 * frame that the original has (without them the frame is 376, not 408;
 * everything else is identical; tested). What took that space in the
 * original is unknown; the pads n, h, blk below likewise.
 * Near miss with 7 parameters: Xbox Det3Vectors as an inline for the two
 * m0..m5 determinants, a dot-product inline with a result local for t and
 * for this function's e.e, and n/h kept: frame 408 and identical code except
 * the first two closestOnSegV copies sit 4 bytes high. */
f32 LineLineDist(f32 *L1pt, f32 *L1dir, f32 L1len, f32 *L1isect, f32 *L2pt, f32 *L2dir, f32 L2len,
                 int pad0, int pad1, int pad2, f32 pad3, f32 pad4, f32 pad5, f32 pad6) {
    f32 w[3];
    f32 c[3];
    f32 n[3];
    f32 det;
    f32 inv;
    f32 t0, t1;
    f32 pt0[3];
    f32 h[1];
    f32 res;
    f32 pt1[3];
    f32 m0, m1, m2, m3, m4, m5;

    subVec(w, L2pt, L1pt);
    crossVec(c, L1dir, L2dir);
    det = c[0] * c[0] + c[1] * c[1] + c[2] * c[2];
    if (det) {
        f32 *r0 = NULL;
        f32 *r1 = NULL;
        f32 blk[8];

        inv = 1.0 / det;
        m0 = c[2] * (w[0] * L2dir[1]);
        m1 = c[0] * (w[1] * L2dir[2]);
        m2 = c[1] * (w[2] * L2dir[0]);
        m3 = w[2] * (c[0] * L2dir[1]);
        m4 = w[0] * (c[1] * L2dir[2]);
        m5 = w[1] * (c[2] * L2dir[0]);
        t0 = inv * (m2 + (m0 + m1) - m3 - m4 - m5);
        if (t0 <= 0.0f) {
            r0 = L1pt;
        } else if (t0 >= L1len) {
            r0 = pt0;
            pt0[0] = L1dir[0] * L1len + L1pt[0];
            pt0[1] = L1dir[1] * L1len + L1pt[1];
            pt0[2] = L1dir[2] * L1len + L1pt[2];
        }
        m0 = c[2] * (w[0] * L1dir[1]);
        m1 = c[0] * (w[1] * L1dir[2]);
        m2 = c[1] * (w[2] * L1dir[0]);
        m3 = w[2] * (c[0] * L1dir[1]);
        m4 = w[0] * (c[1] * L1dir[2]);
        m5 = w[1] * (c[2] * L1dir[0]);
        t1 = inv * (m2 + (m0 + m1) - m3 - m4 - m5);
        if (t1 <= 0.0f) {
            r1 = L2pt;
        } else if (t1 >= L2len) {
            r1 = pt1;
            pt1[0] = L2dir[0] * L2len + L2pt[0];
            pt1[1] = L2dir[1] * L2len + L2pt[1];
            pt1[2] = L2dir[2] * L2len + L2pt[2];
        }
        if (r0 != NULL || r1 != NULL) {
            f32 b;
            if (r0 != NULL) {
                closestOnSegV(L2pt, L2dir, r0, L2len, NULL, &res);
            } else {
                res = 1e21f;
            }
            if (r1 != NULL) {
                closestOnSegV(L1pt, L1dir, r1, L1len, L1isect, &b);
            } else {
                b = 1e21f;
            }
            if (res < b) {
                L1isect[0] = r0[0];
                L1isect[1] = r0[1];
                L1isect[2] = r0[2];
            } else {
                res = b;
            }
        } else {
            /* Exactly one of this e and the outer else's dx/dy/dz must be
             * an array (both or neither: frame wrong); the two choices build
             * identical code, so which one is arbitrary here. The Xbox PDB
             * lists a second, block-scoped float[4] dvec, which fits either. */
            f32 e[3];
            L1isect[0] = L1dir[0] * t0 + L1pt[0];
            L1isect[1] = L1dir[1] * t0 + L1pt[1];
            L1isect[2] = L1dir[2] * t0 + L1pt[2];
            pt1[0] = L2dir[0] * t1 + L2pt[0];
            pt1[1] = L2dir[1] * t1 + L2pt[1];
            pt1[2] = L2dir[2] * t1 + L2pt[2];
            e[0] = pt1[0] - L1isect[0];
            e[1] = pt1[1] - L1isect[1];
            e[2] = pt1[2] - L1isect[2];
            res = e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
        }
    } else {
        f32 t = w[0] * L1dir[0] + w[1] * L1dir[1] + w[2] * L1dir[2];
        if (t < 0.0f) {
            closestOnSegV(L2pt, L2dir, L1pt, L2len, NULL, &res);
            L1isect[0] = L1pt[0];
            L1isect[1] = L1pt[1];
            L1isect[2] = L1pt[2];
        } else if (t >= L1len) {
            L1isect[0] = L1dir[0] * L1len + L1pt[0];
            L1isect[1] = L1dir[1] * L1len + L1pt[1];
            L1isect[2] = L1dir[2] * L1len + L1pt[2];
            closestOnSegV(L2pt, L2dir, L1isect, L2len, NULL, &res);
        } else {
            f32 dx, dy, dz;
            L1isect[0] = L1dir[0] * t + L1pt[0];
            L1isect[1] = L1dir[1] * t + L1pt[1];
            L1isect[2] = L1dir[2] * t + L1pt[2];
            dx = L1isect[0] - L2pt[0];
            dy = L1isect[1] - L2pt[1];
            dz = L1isect[2] - L2pt[2];
            res = dx * dx + dy * dy + dz * dz;
        }
    }
    return res;
}
f32 PointLineDist2D(f32 *pt, f32 *lA, f32 *dA, f32 *col) {
    f32 d[3];
    f32 dirA[3];
    f32 llen;
    f32 inv;
    f32 t;
    f32 e[3];

    llen = sqrtf_accurate(dA[0] * dA[0] + dA[2] * dA[2]);
    if (0.0 == llen) {
        d[0] = lA[0] - pt[0];
        d[2] = lA[2] - pt[2];
        col[0] = lA[0];
        col[1] = lA[1];
        col[2] = lA[2];
        return d[0] * d[0] + d[2] * d[2];
    }
    inv = 1.0 / llen;
    dirA[0] = dA[0] * inv;
    dirA[1] = dA[1] * inv;
    dirA[2] = dA[2] * inv;
    d[0] = pt[0] - lA[0];
    d[1] = pt[1] - lA[1];
    d[2] = pt[2] - lA[2];
    t = d[0] * dirA[0] + d[2] * dirA[2];
    if (t < 0.0f) {
        col[0] = lA[0];
        col[1] = lA[1];
        col[2] = lA[2];
    } else if (t >= llen) {
        col[0] = dA[0] + lA[0];
        col[1] = dA[1] + lA[1];
        col[2] = dA[2] + lA[2];
    } else {
        col[0] = dirA[0] * t + lA[0];
        col[1] = dirA[1] * t + lA[1];
        col[2] = dirA[2] * t + lA[2];
    }
    e[0] = pt[0] - col[0];
    e[2] = pt[2] - col[2];
    return e[0] * e[0] + e[2] * e[2];
}

/* this file's .bss (0x8023F7E8..0x8023F808): the object-space query segment
 * shared with worldcol.c/items.c; defined after the code (so it is addressed
 * as an extern above) and in reverse address order */
f32 TColFirstP[4]; /* query origin */
f32 TColLastP[4]; /* query end */
