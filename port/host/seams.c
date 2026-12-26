/* Capes, coats, loincloths, hair and beards are chains of stiff pieces, each on a joint of its own. On the disc the edges of two
 * neighbours don't quite meet: corners are rounded to 1/128 and joints lie a little beside them, up to 0.04 apart. That is less than
 * a pixel on the GameCube's 640x480 picture, but a dark line across the cloth on a large one. Here the corners of such an edge
 * are drawn where the neighbour's edge is. Only drawing changes: the files, the poses and the rules of the game stay as they are.
 *
 * Which edges belong together is worked out once for each pair of pieces, in the pose the model was made in (pc_seams_find): both
 * are open edges (one triangle has them), their corners lie at most GAP apart, and the pieces go on in opposite directions. A piece
 * that lies on top of another, as a cloth on the hip, fits the first two and not the third, so it stays in front. Knees and elbows
 * overlap on purpose and their edges run around the joint: they are left out as short edges that don't go through it. */
#include "types.h"
#include "game/atree.h"
#include "game/mbnode.h"
#include "code/mb/mb_model.h"
#include "pc_seams.h"
#include <stdlib.h>
#include <string.h>

#define GAP 0.04f        /* the model's units; a hero is about 5 tall */
#define SHORT 0.25f      /* an edge shorter than this has to go through the joint, */
#define JOINT 0.03f      /* ... at most this far beside it */
#define OPPOSITE -0.7f   /* cosine between the ways the two pieces go on */
#define NEAR 0.08f       /* a corner this close to its place goes there; twice as far it stays (a twisted waist), between them in part */
#define CORNERS 8        /* of one piece: a wide hem has 3, a waist 6 */

typedef struct { s32 a[3], b[3], c[3]; } Edge;   /* a before b; c is the triangle's third corner; in 1/128 units as in the file */
typedef struct {
    const ROMOBJECT *piece, *on;
    int next, count;
    f32 from[CORNERS][3], to[CORNERS][3];        /* a corner of the piece, and its place on the neighbour */
} Seam;

static Seam* s_seams;
static int s_count, s_room;
static int s_first[1024];   /* index + 1 */

int pc_seam_count;
static f32 s_from[CORNERS][3], s_to[CORNERS][3];

static int* bucket(const ROMOBJECT* piece, const ROMOBJECT* on) {
    uptr h = (uptr)piece / 16 * 31 + (uptr)on / 16;
    return &s_first[(h ^ h >> 10) & 1023];
}

static Seam* find(const ROMOBJECT* piece, const ROMOBJECT* on) {
    int i;
    for (i = *bucket(piece, on); i; i = s_seams[i - 1].next)
        if (s_seams[i - 1].piece == piece && s_seams[i - 1].on == on) return &s_seams[i - 1];
    return NULL;
}

static void link_seam(int i) {
    int* b = bucket(s_seams[i].piece, s_seams[i].on);
    s_seams[i].next = *b;
    *b = i + 1;
}

/* ---- a piece's open edges ---- */
static int compare_corner(const s32* a, const s32* b) {
    int i;
    for (i = 0; i < 3; i++)
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}
static int compare_edge(const void* a, const void* b) {
    const Edge *x = (const Edge*)a, *y = (const Edge*)b;
    int c = compare_corner(x->a, y->a);
    return c ? c : compare_corner(x->b, y->b);
}

typedef struct { Edge* e; int n, room; } Edges;

static void add_triangle(Edges* l, s32 (*p)[3]) {
    int i;
    if (!compare_corner(p[0], p[1]) || !compare_corner(p[1], p[2]) || !compare_corner(p[2], p[0])) return;
    if (l->n + 3 > l->room) {
        int room = l->room ? l->room * 2 : 256;
        Edge* e = (Edge*)realloc(l->e, room * sizeof *e);
        if (!e) return;
        l->e = e;
        l->room = room;
    }
    for (i = 0; i < 3; i++) {
        const s32 *a = p[i], *b = p[(i + 1) % 3];
        Edge* e = &l->e[l->n++];
        int swap = compare_corner(a, b) > 0;
        memcpy(e->a, swap ? b : a, sizeof e->a);
        memcpy(e->b, swap ? a : b, sizeof e->b);
        memcpy(e->c, p[(i + 2) % 3], sizeof e->c);
    }
}

/* the strips of one part, laid out as in sDrawGeom (pb_objregs.cpp) */
static void read_part(Edges* l, const u32* geom) {
    u32 i = 2, end = ((u16)geom[0] + 1) * 4, j, k;
    while (i < end && geom[i]) {
        u32 n = geom[i + 1], kind;
        const u8* pos = (const u8*)&geom[i + 6];
        const u16* normal;
        s32 p[3][3];
        int run = 0;   /* corners in this strip so far */
        i += 5;
        kind = geom[i] >> 24;
        i += (kind == 0x69 ? ((n + 1) * 0x30 + 31) >> 5 : kind == 0x6A ? ((n + 1) * 0x18 + 31) >> 5 : (n + 1) * 3) + 1;
        normal = (const u16*)&geom[i + 1];
        i += ((n * 16 + 31) >> 5) + 1;
        if ((geom[i] & 0xFFF) == 3) i += ((n * 16 + 31) >> 5) + 1;
        i += (geom[i] >> 24 == 0x6D ? n * 2 : geom[i] >> 24 == 0x66 ? (n * 16 + 31) >> 5 : n) + 2;
        for (j = 0; j < n; j++) {
            if (normal[j] >> 15 && run > 1) run = 1;   /* a new strip from the corner before (sFlushVertBuffer) */
            memcpy(p[0], p[1], sizeof p[0]);
            memcpy(p[1], p[2], sizeof p[0]);
            for (k = 0; k < 3; k++)
                p[2][k] = kind == 0x69 ? ((const s16*)pos)[j * 3 + k] : kind == 0x6A ? ((const s8*)pos)[j * 3 + k] : ((const s32*)pos)[j * 3 + k];
            if (++run >= 3) add_triangle(l, p);
        }
    }
}

static Edges open_edges(const ROMOBJECT* o) {
    Edges l = {0};
    const u32* geom = o->DataPtr;
    int i, j, n = 0;
    for (i = 0; i < o->SubObjCnt; i++) {
        read_part(&l, geom);
        geom += (i ? o->SubObjPtr[i - 1].QWC : o->SubObj0_QWC) * 4;
    }
    if (l.n) qsort(l.e, l.n, sizeof(Edge), compare_edge);
    for (i = 0; i < l.n; i = j) {
        for (j = i + 1; j < l.n && !compare_edge(&l.e[i], &l.e[j]); j++) {}
        if (j == i + 1) l.e[n++] = l.e[i];
    }
    l.n = n;
    return l;
}

/* ---- which edges belong together ---- */
static f32 dot(const f32* a, const f32* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static f32 distance(const f32* a, const f32* b) {
    f32 d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return __builtin_sqrtf(dot(d, d));
}
static void corner(const s32* p, f32* out) {
    int i;
    for (i = 0; i < 3; i++) out[i] = p[i] / 128.0f;
}
/* the way from the edge into its triangle, one long; the edge's length */
static f32 inward(const f32* a, const f32* b, const f32* c, f32* out) {
    f32 e[3], length = distance(a, b), t, size;
    int i;
    for (i = 0; i < 3; i++) {
        e[i] = (b[i] - a[i]) / length;
        out[i] = c[i] - a[i];
    }
    t = dot(e, out);
    for (i = 0; i < 3; i++) out[i] -= t * e[i];
    size = __builtin_sqrtf(dot(out, out));
    for (i = 0; i < 3; i++) out[i] = size > 0 ? out[i] / size : 0;
    return length;
}
/* how far the edge passes beside the piece's joint, its zero point */
static f32 beside_joint(const f32* a, const f32* b) {
    static const f32 zero[3];
    f32 e[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, p[3], t = -dot(a, e) / dot(e, e);
    int i;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    for (i = 0; i < 3; i++) p[i] = a[i] + t * e[i];
    return distance(p, zero);
}

static void add_corner(Seam* s, const f32* from, const f32* to, const f32* rest) {
    f32 at[3] = {from[0] + rest[0], from[1] + rest[1], from[2] + rest[2]};
    int i;
    for (i = 0; i < s->count && memcmp(s->from[i], from, sizeof s->from[i]); i++) {}
    if (i == CORNERS || (i < s->count && distance(at, s->to[i]) <= distance(at, to))) return;
    if (i == s->count) s->count++;
    memcpy(s->from[i], from, sizeof s->from[i]);
    memcpy(s->to[i], to, sizeof s->to[i]);
}

static void match(Seam* s, const f32* rest) {
    Edges mine = open_edges(s->piece), other = open_edges(s->on);
    int i, j, k, turned;
    for (i = 0; i < mine.n; i++) {
        f32 p[3][3], at[3][3], way[3], length;
        corner(mine.e[i].a, p[0]);
        corner(mine.e[i].b, p[1]);
        corner(mine.e[i].c, p[2]);
        for (j = 0; j < 3; j++)
            for (k = 0; k < 3; k++) at[j][k] = p[j][k] + rest[k];
        length = inward(at[0], at[1], at[2], way);
        if (length < 2 * GAP || (length < SHORT && beside_joint(p[0], p[1]) > JOINT)) continue;
        for (j = 0; j < other.n; j++) {
            f32 q[3][3], its[3];
            corner(other.e[j].a, q[0]);
            corner(other.e[j].b, q[1]);
            turned = distance(at[0], q[0]) > distance(at[0], q[1]);
            if (distance(at[0], q[turned]) > GAP || distance(at[1], q[!turned]) > GAP) continue;
            corner(other.e[j].c, q[2]);
            inward(q[0], q[1], q[2], its);
            if (dot(way, its) > OPPOSITE) continue;
            add_corner(s, p[0], q[turned], rest);
            add_corner(s, p[1], q[!turned], rest);
        }
    }
    free(mine.e);
    free(other.e);
}

static const ROMOBJECT* object_of(const mbnode* node) {
    const ROMOBJECT* o = node->type == 2 && node->index ? node->data.romobj : NULL;
    return o && o->SubObjCnt > 0 ? o : NULL;
}

void pc_seams_find(anode* piece) {
    const ROMOBJECT *o = object_of((const mbnode*)piece->node), *on = NULL;
    const anode* up;
    f32 rest[3] = {piece->initpos[0], piece->initpos[1], piece->initpos[2]};
    Seam* s;
    int i;
    if (!o) return;
    for (up = piece->parent; up && !(on = object_of((const mbnode*)up->node)); up = up->parent)
        for (i = 0; i < 3; i++) rest[i] += up->initpos[i];
    if (!on || find(o, on)) return;
    if (s_count == s_room) {
        int room = s_room ? s_room * 2 : 256;
        s = (Seam*)realloc(s_seams, room * sizeof *s);
        if (!s) return;
        s_seams = s;
        s_room = room;
    }
    s = &s_seams[s_count];
    memset(s, 0, sizeof *s);
    s->piece = o;
    s->on = on;
    match(s, rest);
    link_seam(s_count++);   /* also without a seam, so that the next tree need not look again */
}

void pc_seams_forget(const void* from, size_t size) {
    const char *lo = (const char*)from, *hi = lo + size;
    int i, n = 0;
#define IN(p) ((const char*)(p) >= lo && (const char*)(p) < hi)
    for (i = 0; i < s_count; i++)
        if (!IN(s_seams[i].piece) && !IN(s_seams[i].on)) s_seams[n++] = s_seams[i];
#undef IN
    if (n == s_count) return;
    s_count = n;
    memset(s_first, 0, sizeof s_first);
    for (i = 0; i < n; i++) link_seam(i);
}

/* ---- drawing ---- */
/* from the space of the node's parent into the node's own */
static int into(const mbnode* node, f32* p) {
    const f32(*m)[4] = (const f32(*)[4])node->mat;
    f32 d[3] = {p[0] - m[3][0], p[1] - m[3][1], p[2] - m[3][2]}, c[3][3], det;
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) c[i][j] = m[(i + 1) % 3][(j + 1) % 3] * m[(i + 2) % 3][(j + 2) % 3] - m[(i + 1) % 3][(j + 2) % 3] * m[(i + 2) % 3][(j + 1) % 3];
    det = dot(m[0], c[0]);
    if (__builtin_fabsf(det) < 1e-6f) return 0;
    for (i = 0; i < 3; i++) {
        p[i] = dot(d, c[i]) / det;
        if (node->flags & 8) {   /* scaled (pbTraverseDrawObjects) */
            if (__builtin_fabsf(node->scale[i]) < 1e-3f) return 0;
            p[i] /= node->scale[i];
        }
    }
    return 1;
}

void pc_seams_draw(const mbnode* node) {
    const mbnode *chain[8], *up;
    const ROMOBJECT* on = NULL;
    const Seam* s;
    int i, j, n = 0;
    pc_seam_count = 0;
    if (!node || !s_count || node->type != 2) return;
    for (up = node; up && !on; up = up->parent) {
        if (up != node && (on = object_of(up)) != NULL) break;
        if (n == 8 || (up->flags & 0x0F000000)) return;   /* turned to the camera: not where the tree says */
        chain[n++] = up;
    }
    if (!on || !(s = find(node->data.romobj, on))) return;
    for (i = 0; i < s->count; i++) {
        f32 to[3] = {s->to[i][0], s->to[i][1], s->to[i][2]}, far;
        for (j = n - 1; j >= 0 && into(chain[j], to); j--) {}
        if (j >= 0) continue;
        far = distance(s->from[i], to);
        if (far >= 2 * NEAR) continue;
        far = far <= NEAR ? 1 : 2 - far / NEAR;
        memcpy(s_from[pc_seam_count], s->from[i], sizeof s_from[0]);
        for (j = 0; j < 3; j++) s_to[pc_seam_count][j] = s->from[i][j] + far * (to[j] - s->from[i][j]);
        pc_seam_count++;
    }
}

void pc_seam_move(f32* pos) {
    int i;
    for (i = 0; i < pc_seam_count; i++)
        if (pos[0] == s_from[i][0] && pos[1] == s_from[i][1] && pos[2] == s_from[i][2]) {
            memcpy(pos, s_to[i], sizeof s_to[i]);
            return;
        }
}
