/* game/world/btricol.c: 0x8002109c-0x80022734, merged from 5 single-function units. */
#include "common.h"

#pragma exceptions on

/* ===== auto/text_8002109C.c ===== */
#pragma push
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

typedef struct {
    s32 miny_maxy;
    f32 scale;
    f32 norm[3];
    f32 V1[3];
    s16 v2xz_v3xz[4];
} coltri;

extern f32 col_end_local[]; /* [0..3] query end, [4..7] = col_start_local query origin */
void BodyVectorNorm(f32 *in, f32 *out, f32 *v, f32 s);
void WorldVectorNorm(f32 *out, f32 *v, f32 x, f32 y, f32 z, f32 s);
f32 fqdist(f32 x, f32 z);
#pragma optimize_for_size on
s32 TriLineCol(coltri *o, f32 *out) {
    f32 pos[3];
    f32 n[4];
    f32 b[4];
    f32 a[4];
    f32 d[4];
    f32 tri[5];
    f32 px, py, pz;
    f32 dx, dz;
    f32 t, sum;
    f32 x, z;
    f32 x0, z0, x1, z1;

    px = o->V1[0];
    py = o->V1[1];
    pz = o->V1[2];
    n[0] = o->norm[0];
    n[1] = o->norm[1];
    n[2] = o->norm[2];
    d[0] = col_end_local[4] - px;
    d[1] = col_end_local[5] - py;
    d[2] = col_end_local[6] - pz;
    BodyVectorNorm(d, b, n, o->scale);
    if (b[1] < 0.0) {
        return 0;
    }
    d[0] = col_end_local[0] - px;
    d[1] = col_end_local[1] - py;
    d[2] = col_end_local[2] - pz;
    BodyVectorNorm(d, a, n, o->scale);
    if (b[1] < a[1]) {
        return 0;
    }
    if ((b[1] > 0.0 && a[1] > 0.0) || (b[1] < 0.0 && a[1] < 0.0)) {
        return 0;
    }
    dx = a[0] - b[0];
    dz = a[2] - b[2];
    if (fqdist(dx, dz) > 0.01) {
        sum = fabsf_inline(b[1]) + fabsf_inline(a[1]);
        if (0.0f == sum) {
            t = 1000.0 * fabsf_inline(b[1]);
        } else {
            t = fabsf_inline(b[1]) / sum;
        }
        x = dx * t + b[0];
        z = dz * t + b[2];
    } else {
        x = b[0];
        z = b[2];
    }
    x0 = 0.015625 * o->v2xz_v3xz[0];
    z0 = 0.015625 * o->v2xz_v3xz[1];
    x1 = 0.015625 * o->v2xz_v3xz[2];
    z1 = 0.015625 * o->v2xz_v3xz[3];
    if (x0 * z - z0 * x > 0.0) {
        return 0;
    }
    if ((x1 - x0) * (z - z0) - (z1 - z0) * (x - x0) > 0.0) {
        return 0;
    }
    if (-x1 * (z - z1) - -z1 * (x - x1) > 0.0) {
        return 0;
    }
    if (out != NULL) {
        WorldVectorNorm(out, n, x, 0.0f, z, o->scale);
        out[0] += px;
        out[1] += py;
        out[2] += pz;
    }
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800213E0.c ===== */
#pragma push

#pragma optimize_for_size on
extern f32 col_end_local[];
void BodyVectorNorm(f32 *in, f32 *out, f32 *v, f32 s);
void WorldVectorNorm(f32 *out, f32 *v, f32 x, f32 y, f32 z, f32 s);
f32 LineLineDist3D2D(f32 *a, f32 *b, f32 *out, f32 *c, f32 *d, s32 flag);
f32 fqdist(f32, f32);
#pragma optimize_for_size on
f32 BTriLineCol(u8 *obj, f32 *res, f32 r) {
    f32 r2;
    f32 best;
    f32 ox;
    f32 oy;
    f32 oz;
    f32 px, pz;
    f32 a, b;
    s32 inside;
    f32 dir[10];
    f32 p0[4];
    f32 p1[4];
    f32 d[4];
    f32 hit[4];
    f32 q2[5];
    f32 q1[4];
    f32 q0[4];
    f32 tmp[6];
    f32 tmp2[5];
    f32 *lt;

    px = 0.0f;
    ox = *(f32 *)(obj + 0x14);
    oy = *(f32 *)(obj + 0x18);
    oz = *(f32 *)(obj + 0x1C);
    lt = col_end_local;
    dir[0] = *(f32 *)(obj + 8);
    pz = px;
    dir[1] = *(f32 *)(obj + 0xC);
    best = px;
    dir[2] = *(f32 *)(obj + 0x10);
    d[0] = lt[4] - ox;
    d[1] = lt[5] - oy;
    d[2] = lt[6] - oz;
    BodyVectorNorm(d, p0, dir, *(f32 *)(obj + 4));
    if (p0[1] < 0.0) {
        return -1.0f;
    }
    d[0] = lt[0] - ox;
    d[1] = lt[1] - oy;
    d[2] = lt[2] - oz;
    BodyVectorNorm(d, p1, dir, *(f32 *)(obj + 4));
    if (p0[1] < p1[1]) {
        return -1.0f;
    }
    r2 = r * r;
    if ((p0[1] > 0.0 && p1[1] > 0.0) || (p0[1] < 0.0 && p1[1] < 0.0)) {
        if ((p0[1] > r && p1[1] > r) || (p0[1] < -r && p1[1] < -r)) {
            return -1.0f;
        }
        inside = 0;
    } else {
        inside = 1;
        a = p1[0] - p0[0];
        b = p1[2] - p0[2];
        if (fqdist(a, b) > 0.001) {
            f32 s = fabsf_inline(p0[1]) + fabsf_inline(p1[1]);
            if (0.0 == s) {
                inside = 0;
            } else {
                f32 t = fabsf_inline(p0[1]) / s;
                px = a * t + p0[0];
                pz = b * t + p0[2];
            }
        } else {
            px = p0[0];
            pz = p0[2];
        }
    }
    q2[0] = 0.0f;
    q2[1] = 0.0f;
    q2[2] = 0.0f;
    q1[0] = 0.015625 * *(s16 *)(obj + 0x20);
    q1[2] = 0.015625 * *(s16 *)(obj + 0x22);
    q0[0] = 0.015625 * *(s16 *)(obj + 0x24);
    q0[2] = 0.015625 * *(s16 *)(obj + 0x26);
    if (inside) {
        s32 ok = 1;
        if (q1[0] * pz - q1[2] * px > 0.0) {
            best = LineLineDist3D2D(p0, p1, hit, q2, q1, 1);
            ok = 0;
        }
        if ((q0[0] - q1[0]) * (pz - q1[2]) - (q0[2] - q1[2]) * (px - q1[0]) > 0.0) {
            f32 t = LineLineDist3D2D(p0, p1, tmp, q1, q0, 1);
            if (ok || t < best) {
                best = t;
                hit[0] = tmp[0];
                hit[1] = tmp[1];
                hit[2] = tmp[2];
            }
            ok = 0;
        }
        if (-q0[0] * (pz - q0[2]) - -q0[2] * (px - q0[0]) > 0.0) {
            f32 t = LineLineDist3D2D(p0, p1, tmp, q2, q0, 1);
            if (ok || t < best) {
                best = t;
                hit[0] = tmp[0];
                hit[1] = tmp[1];
                hit[2] = tmp[2];
            }
            ok = 0;
        }
        if (!ok) {
            if (best > r2) {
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
        if (fabsf_inline(p0[1]) < fabsf_inline(p1[1])) {
            m = 1;
        } else if (p0[1] == p1[1]) {
            m = 3;
        } else {
            m = 2;
        }
        x0 = p0[0];
        z0 = p0[2];
        x1 = p1[0];
        z1 = p1[2];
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
            hit[1] = p0[1];
            hit[2] = z0;
            hit[1] = 0.0f;
        } else if (e1 && (m & 2)) {
            hit[0] = x1;
            hit[1] = p1[1];
            hit[2] = z1;
            hit[1] = 0.0f;
        } else {
            f32 t;
            best = LineLineDist3D2D(p0, p1, hit, q2, q1, 0);
            t = LineLineDist3D2D(p0, p1, tmp2, q1, q0, 0);
            if (t < best) {
                best = t;
                hit[0] = tmp2[0];
                hit[1] = tmp2[1];
                hit[2] = tmp2[2];
            }
            t = LineLineDist3D2D(p0, p1, tmp2, q2, q0, 0);
            if (t < best) {
                best = t;
                hit[0] = tmp2[0];
                hit[1] = tmp2[1];
                hit[2] = tmp2[2];
            }
            if (best > r2) {
                return -1.0f;
            }
        }
    }
    if (res != NULL) {
        WorldVectorNorm(res, dir, hit[0], hit[1], hit[2], *(f32 *)(obj + 4));
        res[0] += ox;
        res[1] += oy;
        res[2] += oz;
    }
    return best;
}
#pragma pop

/* ===== auto/text_80021AE8.c ===== */
#pragma push
/* Functions from 0x80021AE8 to 0x80021C4C, found by decomp-toolkit. */
#include "common.h"

void BodyVectorNorm(f32 *in, f32 *out, f32 *v, f32 s) {
    f32 vy = v[1];
    f32 vx, vz;
    f32 xs, zs;
    f32 x, y, z;

    if (vy > 0.999999) {
        out[0] = in[0];
        out[1] = in[1];
        out[2] = in[2];
        return;
    }
    if (vy < (-0.999999)) {
        out[0] = in[0];
        out[1] = -in[1];
        out[2] = -in[2];
        return;
    }
    x = in[0];
    y = in[1];
    z = in[2];
    vx = v[0];
    vz = v[2];
    xs = vx * s;
    zs = vz * s;
    out[0] = -x * zs + z * xs;
    out[1] = x * vx + y * vy + z * vz;
    out[2] = vy * (-x * xs) + s * (y * (1.0f - vy * vy)) + zs * (-z * vy);
}

void WorldVectorNorm(f32 *out, f32 *v, f32 x, f32 y, f32 z, f32 s) {
    f32 vy = v[1];
    f32 nz;
    f32 vx;
    f32 xs;
    f32 vz;
    f32 zs;

    if (vy > 0.999999) {
        out[0] = x;
        out[1] = y;
        out[2] = z;
        return;
    }
    if (vy < (-0.999999)) {
        out[0] = x;
        out[1] = -y;
        out[2] = -z;
        return;
    }
    vx = v[0];
    nz = -z;
    vz = v[2];
    xs = vx * s;
    zs = vz * s;
    out[0] = vy * (nz * xs) + (-x * zs + y * vx);
    out[1] = y * vy + s * (z * (1.0f - vy * vy));
    out[2] = zs * (nz * vy) + (x * xs + y * vz);
}
#pragma pop

/* ===== auto/text_80021C4C.c ===== */
#pragma push


f32 PointLineDist2D(f32 *, f32 *, f32 *, f32 *);
f32 SlowNormalVector(f32 *);
#pragma push
#pragma optimize_for_size on
f32 LineLineDist3D2D(f32 *a, f32 *b, f32 *out, f32 *c, f32 *d, s32 flag) {
    f32 ab[4];
    f32 cd[4];
    f32 dist;
    /* real call shape (7 args); the definition below carries unused register params that
       reserve the original's 28-byte parameter-home area, so it cannot share one prototype */
    f32 LineLineDist(f32 *, f32 *, f32 *, f32 *, f32 *, f32, f32);

    ab[0] = b[0] - a[0];
    ab[1] = b[1] - a[1];
    ab[2] = b[2] - a[2];
    cd[0] = d[0] - c[0];
    cd[1] = d[1] - c[1];
    cd[2] = d[2] - c[2];
    dist = sqrtf_accurate(ab[0] * ab[0] + ab[2] * ab[2]);
    if (dist < 0.001) {
        f32 y;
        f32 r = PointLineDist2D(a, c, cd, out);
        if (flag) {
            y = 0.0f;
        } else if (fabsf_inline(a[1]) <= fabsf_inline(b[1])) {
            y = a[1];
        } else {
            y = b[1];
        }
        out[1] = 0.0f;
        return y * y + r;
    } else {
        f32 tmp[2];
        f32 p[4];
        f32 l1, l2;
        p[0] = c[0];
        p[1] = c[1];
        p[2] = c[2];
        p[1] = 0.0f;
        cd[1] = 0.0f;
        l1 = SlowNormalVector(cd);
        l2 = SlowNormalVector(ab);
        return LineLineDist(p, cd, out, a, ab, l1, l2);
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_80021E48.c ===== */
#pragma push
/* Functions from 0x80021E48 to 0x80022734, found by decomp-toolkit. */
#include "common.h"


static inline f32 closestOnSeg(f32 *p, f32 *d, f32 *q, f32 max, f32 *out) {
    f32 tmp[3];
    f32 t;

    if (out == NULL) {
        out = tmp;
    }
    t = (q[0] - p[0]) * d[0] + (q[1] - p[1]) * d[1] + (q[2] - p[2]) * d[2];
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
    return (out[0] - q[0]) * (out[0] - q[0]) + (out[1] - q[1]) * (out[1] - q[1]) +
           (out[2] - q[2]) * (out[2] - q[2]);
}

static inline f32 det3(f32 ax, f32 ay, f32 az, f32 bx, f32 by, f32 bz, f32 cx, f32 cy, f32 cz) {
    f32 m0 = cz * (ax * by);
    f32 m1 = cx * (ay * bz);
    f32 m2 = cy * (az * bx);
    f32 m3 = az * (cx * by);
    f32 m4 = ax * (cy * bz);
    f32 m5 = ay * (cz * bx);

    return m2 + (m0 + m1) - m3 - m4 - m5;
}

static inline f32 det3v(f32 *a, f32 *b, f32 *c) {
    f32 m0 = c[2] * (a[0] * b[1]);
    f32 m1 = c[0] * (a[1] * b[2]);
    f32 m2 = c[1] * (a[2] * b[0]);
    f32 m3 = a[2] * (c[0] * b[1]);
    f32 m4 = a[0] * (c[1] * b[2]);
    f32 m5 = a[1] * (c[2] * b[0]);

    return m2 + (m0 + m1) - m3 - m4 - m5;
}

static inline f32 dotVec(f32 *a, f32 *b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static inline void crossVec(f32 *r, f32 *a, f32 *b) {
    r[0] = a[1] * b[2] - a[2] * b[1];
    r[1] = a[2] * b[0] - a[0] * b[2];
    r[2] = a[0] * b[1] - a[1] * b[0];
}

static inline void crossVec2(f32 *r, f32 *a, f32 *b) {
    f32 ax = a[0], ay = a[1], az = a[2];
    f32 bx = b[0], by = b[1], bz = b[2];

    r[0] = ay * bz - az * by;
    r[1] = az * bx - ax * bz;
    r[2] = ax * by - ay * bx;
}

static inline void subVec(f32 *r, f32 *a, f32 *b) {
    r[0] = a[0] - b[0];
    r[1] = a[1] - b[1];
    r[2] = a[2] - b[2];
}

static inline f32 closestOnSeg2(f32 *p, f32 *d, f32 *q, f32 max, f32 *out) {
    f32 tmp[3];
    f32 v[3];
    f32 e[3];
    f32 t;

    if (out == NULL) {
        out = tmp;
    }
    v[0] = q[0] - p[0];
    v[1] = q[1] - p[1];
    v[2] = q[2] - p[2];
    t = v[0] * d[0] + v[1] * d[1] + v[2] * d[2];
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
    return e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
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

static inline f32 closestOnSeg3(f32 *p, f32 *d, f32 *q, f32 max, f32 *out) {
    f32 tmp[3];
    f32 v[3];
    f32 e[3];
    f32 t;

    if (out == NULL) {
        out = tmp;
    }
    subVec(v, q, p);
    t = v[0] * d[0] + v[1] * d[1] + v[2] * d[2];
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
    subVec(e, out, q);
    return e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
}

static inline f32 distSqVec(f32 *a, f32 *b) {
    f32 e[3];

    subVec(e, a, b);
    return e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
}

static inline void pointOnSeg(f32 *out, f32 *p, f32 *d, f32 *q, f32 max) {
    f32 v[3];
    f32 t;

    subVec(v, q, p);
    t = v[0] * d[0] + v[1] * d[1] + v[2] * d[2];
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
}

static inline f32 closestOnSeg4(f32 *p, f32 *d, f32 *q, f32 max, f32 *out) {
    f32 tmp[3];

    if (out == NULL) {
        out = tmp;
    }
    pointOnSeg(out, p, d, q, max);
    return distSqVec(out, q);
}

static inline f32 closestOnSeg5(f32 *p, f32 *d, f32 *q, f32 max, f32 *out) {
    f32 v[3];
    f32 e[3];
    f32 tmp[3];
    f32 t;

    if (out == NULL) {
        out = tmp;
    }
    v[0] = q[0] - p[0];
    v[1] = q[1] - p[1];
    v[2] = q[2] - p[2];
    t = v[0] * d[0] + v[1] * d[1] + v[2] * d[2];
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
    return e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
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

#pragma optimize_for_size on
f32 LineLineDist(f32 *p0, f32 *d0, f32 *out, f32 *p1, f32 *d1, f32 max0, f32 max1, int x8, int x9, int x10, f32 y3, f32 y4, f32 y5, f32 y6) {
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
    f32 n2[3];
    f32 m0, m1, m2, m3, m4, m5;

    subVec(w, p1, p0);
    crossVec(c, d0, d1);
    det = c[0] * c[0] + c[1] * c[1] + c[2] * c[2];
    if (det) {
        f32 *r0 = NULL;
        f32 *r1 = NULL;
        f32 blk[8];

        inv = 1.0 / det;
        m0 = c[2] * (w[0] * d1[1]);
        m1 = c[0] * (w[1] * d1[2]);
        m2 = c[1] * (w[2] * d1[0]);
        m3 = w[2] * (c[0] * d1[1]);
        m4 = w[0] * (c[1] * d1[2]);
        m5 = w[1] * (c[2] * d1[0]);
        t0 = inv * (m2 + (m0 + m1) - m3 - m4 - m5);
        if (t0 <= 0.0f) {
            r0 = p0;
        } else if (t0 >= max0) {
            r0 = pt0;
            pt0[0] = d0[0] * max0 + p0[0];
            pt0[1] = d0[1] * max0 + p0[1];
            pt0[2] = d0[2] * max0 + p0[2];
        }
        m0 = c[2] * (w[0] * d0[1]);
        m1 = c[0] * (w[1] * d0[2]);
        m2 = c[1] * (w[2] * d0[0]);
        m3 = w[2] * (c[0] * d0[1]);
        m4 = w[0] * (c[1] * d0[2]);
        m5 = w[1] * (c[2] * d0[0]);
        t1 = inv * (m2 + (m0 + m1) - m3 - m4 - m5);
        if (t1 <= 0.0f) {
            r1 = p1;
        } else if (t1 >= max1) {
            r1 = pt1;
            pt1[0] = d1[0] * max1 + p1[0];
            pt1[1] = d1[1] * max1 + p1[1];
            pt1[2] = d1[2] * max1 + p1[2];
        }
        if (r0 != NULL || r1 != NULL) {
            f32 b;
            if (r0 != NULL) {
                closestOnSegV(p1, d1, r0, max1, NULL, &res);
            } else {
                res = 1e21f;
            }
            if (r1 != NULL) {
                closestOnSegV(p0, d0, r1, max0, out, &b);
            } else {
                b = 1e21f;
            }
            if (res < b) {
                out[0] = r0[0];
                out[1] = r0[1];
                out[2] = r0[2];
            } else {
                res = b;
            }
        } else {
            f32 dx, dy, dz;
            out[0] = d0[0] * t0 + p0[0];
            out[1] = d0[1] * t0 + p0[1];
            out[2] = d0[2] * t0 + p0[2];
            pt1[0] = d1[0] * t1 + p1[0];
            pt1[1] = d1[1] * t1 + p1[1];
            pt1[2] = d1[2] * t1 + p1[2];
            dx = pt1[0] - out[0];
            dy = pt1[1] - out[1];
            dz = pt1[2] - out[2];
            res = dx * dx + dy * dy + dz * dz;
        }
    } else {
        f32 t = w[0] * d0[0] + w[1] * d0[1] + w[2] * d0[2];
        if (t < 0.0f) {
            closestOnSegV(p1, d1, p0, max1, NULL, &res);
            out[0] = p0[0];
            out[1] = p0[1];
            out[2] = p0[2];
        } else if (t >= max0) {
            out[0] = d0[0] * max0 + p0[0];
            out[1] = d0[1] * max0 + p0[1];
            out[2] = d0[2] * max0 + p0[2];
            closestOnSegV(p1, d1, out, max1, NULL, &res);
        } else {
            f32 dx, dy, dz;
            out[0] = d0[0] * t + p0[0];
            out[1] = d0[1] * t + p0[1];
            out[2] = d0[2] * t + p0[2];
            dx = out[0] - p1[0];
            dy = out[1] - p1[1];
            dz = out[2] - p1[2];
            res = dx * dx + dy * dy + dz * dz;
        }
    }
    return res;
}
f32 PointLineDist2D(f32 *a, f32 *b, f32 *dir, f32 *out) {
    f32 d[3];
    f32 n[3];
    f32 len;
    f32 inv;
    f32 t;
    f32 e[3];

    len = sqrtf_accurate(dir[0] * dir[0] + dir[2] * dir[2]);
    if (0.0 == len) {
        d[0] = b[0] - a[0];
        d[2] = b[2] - a[2];
        out[0] = b[0];
        out[1] = b[1];
        out[2] = b[2];
        return d[0] * d[0] + d[2] * d[2];
    }
    inv = 1.0 / len;
    n[0] = dir[0] * inv;
    n[1] = dir[1] * inv;
    n[2] = dir[2] * inv;
    d[0] = a[0] - b[0];
    d[1] = a[1] - b[1];
    d[2] = a[2] - b[2];
    t = d[0] * n[0] + d[2] * n[2];
    if (t < 0.0f) {
        out[0] = b[0];
        out[1] = b[1];
        out[2] = b[2];
    } else if (t >= len) {
        out[0] = dir[0] + b[0];
        out[1] = dir[1] + b[1];
        out[2] = dir[2] + b[2];
    } else {
        out[0] = n[0] * t + b[0];
        out[1] = n[1] * t + b[1];
        out[2] = n[2] * t + b[2];
    }
    e[0] = a[0] - out[0];
    e[2] = a[2] - out[2];
    return e[0] * e[0] + e[2] * e[2];
}
#pragma pop

/* this file's .bss (0x8023F7E8..0x8023F808): the object-space query segment
 * shared with worldcol.c/items.c; defined after the code (so it is addressed
 * as an extern above) and in reverse address order */
f32 col_start_local[4]; /* query origin */
f32 col_end_local[4]; /* query end */
