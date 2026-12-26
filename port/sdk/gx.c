/* PC version of the Nintendo SDK: gx.
 * Keeps the GameCube graphics state the game sets, gathers the vertices it writes to the pipe (GXVert.h: one
 * 8-byte slot per write) and hands each finished draw to the renderer (port/host/gfx_gl.c). A draw ends at the
 * next GX call or at the end of the frame, since the game does not always call GXEnd. */
#include <string.h>
#include <stddef.h>
#include "types.h"
#include <dolphin/gx.h>
#include "../host/gfx.h"
#include "../host/host.h"

#define SLOTS (1 << 20)
static PPCWGPipe s_slots[SLOTS + 64];
volatile PPCWGPipe* P32 gx_pc_wp = s_slots;

typedef struct { u8 cnt, type, frac; } AttrFmt;
typedef struct {
    void* P32 data;
    u16 w, h;
    u8 fmt, wrap_s, wrap_t, mip;
    u32 tlut;
    void* P32 user;
    u8 ci, linear, le;
} PcTexObj;   /* lives in GXTexObj (32 bytes) */
typedef struct { void* P32 lut; u16 fmt, n; } PcTlutObj;   /* lives in GXTlutObj (12 bytes) */
typedef char pc_texobj_fits[sizeof(PcTexObj) <= sizeof(GXTexObj) ? 1 : -1];
typedef char pc_tlutobj_fits[sizeof(PcTlutObj) <= sizeof(GXTlutObj) ? 1 : -1];

static struct {
    int init;
    u8 desc[GX_VA_MAX_ATTR];
    AttrFmt fmt[8][GX_VA_MAX_ATTR];
    float proj[16];
    float pnmtx[10][12];
    float vp[6];
    u32 sc[4];
    int cull, z_on, z_func, z_upd, bl_type, bl_src, bl_dst, bl_logic, color_upd;
    int ac[5];
    int nstages, ntexgens, nchans;
    int cin[16][4], ain[16][4], cop[16][4], aop[16][4], order[16][4], kasel[16];
    float kcol[4][4], treg[4][4];
    int texgen[8];
    int chan_mat[2];   /* COLOR0, ALPHA0: material colour from the vertex (1) or the register (0) */
    u8 matc[4];
    u8 clear[4];
    u32 clear_z;
    PcTexObj bound[8];
    int prompt_player;        /* whose device the button pictures drawn now show (gx_pc_prompt_player) */
    PcTlutObj tluts[1024];
    /* the open draw */
    int open, prim, vfmt, nverts;
    int changed;              /* something the renderer's state is made of was set since the last draw */
} g;

static void gx_init(void);

/* ---- decoding the gathered vertices ---- */
static float comp(const volatile PPCWGPipe* s, int type, float scale) {
    switch (type) {
    case GX_U8: return s->u8 * scale;
    case GX_S8: return s->s8 * scale;
    case GX_U16: return s->u16 * scale;
    case GX_S16: return s->s16 * scale;
    default: return s->f32;
    }
}

static GfxVtx s_vtx[65536 * 4];
static int s_warned;

static void build_state(GfxState* st) {
    int i;
    memset(st, 0, sizeof *st);
    memcpy(st->mvp_proj, g.proj, sizeof g.proj);
    memcpy(st->mvp_pos, g.pnmtx[0], 12 * sizeof(float));
    st->mvp_pos[15] = 1;
    st->depth[0] = g.vp[5];
    st->depth[1] = g.vp[5] - g.vp[4];
    for (i = 0; i < 4; i++) {
        st->vp[i] = (int)(g.vp[i] + 0.5f);
        st->sc[i] = (int)g.sc[i];
    }
    st->cull = g.cull;
    st->z_on = g.z_on; st->z_func = g.z_func; st->z_upd = g.z_upd;
    st->bl_type = g.bl_type; st->bl_src = g.bl_src; st->bl_dst = g.bl_dst; st->bl_logic = g.bl_logic;
    st->color_upd = g.color_upd;
    memcpy(st->ac, g.ac, sizeof g.ac);
    st->nstages = g.nstages > GFX_STAGES ? GFX_STAGES : g.nstages < 1 ? 1 : g.nstages;
    for (i = 0; i < GFX_STAGES; i++) {
        memcpy(st->cin[i], g.cin[i], sizeof st->cin[i]);
        memcpy(st->ain[i], g.ain[i], sizeof st->ain[i]);
        memcpy(st->cop[i], g.cop[i], sizeof st->cop[i]);
        memcpy(st->aop[i], g.aop[i], sizeof st->aop[i]);
        memcpy(st->order[i], g.order[i], sizeof st->order[i]);
        st->kasel[i] = g.kasel[i];
    }
    memcpy(st->kcol, g.kcol, sizeof g.kcol);
    memcpy(st->treg, g.treg, sizeof g.treg);
    for (i = 0; i < 8; i++) st->texgen[i] = i < g.ntexgens ? g.texgen[i] : -1;
}

static void bound_tex(GfxTex* t, int map) {
    const PcTexObj* o = &g.bound[map];
    memset(t, 0, sizeof *t);
    if (!o->data) return;
    t->data = o->data;
    t->prompt_player = g.prompt_player;
    t->w = o->w; t->h = o->h; t->fmt = o->fmt;
    t->wrap_s = o->wrap_s; t->wrap_t = o->wrap_t; t->linear = o->linear; t->le = o->le;
    if (o->ci) {
        const PcTlutObj* l = &g.tluts[o->tlut & 1023];
        t->tlut = l->lut; t->tlut_fmt = l->fmt; t->tlut_n = l->n;
    }
}

static void decode_color(const volatile PPCWGPipe* s, int nslots, int type, u8 c[4]) {
    c[0] = c[1] = c[2] = c[3] = 255;
    if (nslots >= 3) {
        int k;
        for (k = 0; k < nslots && k < 4; k++) c[k] = s[k].u8;
    } else if (nslots == 1) {
        u32 w = s->u32;
        u16 h = s->u16;
        switch (type) {
        case GX_RGB565:
            c[0] = (u8)(((h >> 11) & 31) * 255 / 31); c[1] = (u8)(((h >> 5) & 63) * 255 / 63); c[2] = (u8)((h & 31) * 255 / 31);
            break;
        case GX_RGBA4:
            c[0] = (u8)((h >> 12) * 17); c[1] = (u8)(((h >> 8) & 15) * 17); c[2] = (u8)(((h >> 4) & 15) * 17); c[3] = (u8)((h & 15) * 17);
            break;
        default:
            c[0] = (u8)(w >> 24); c[1] = (u8)(w >> 16); c[2] = (u8)(w >> 8);
            c[3] = type == GX_RGBA8 ? (u8)w : 255;
        }
    }
}

/* -gfxlog N: in frame N, one line per distinct kind of draw (state, texture format, palette), with its first
   vertex; the first one also gets the matrices */
static void log_draw(const GfxState* st, const GfxVtx* v, int n) {
    static unsigned seen[256];
    static int nseen, ndraw;
    unsigned h = 2166136261u;
    const unsigned char* b = (const unsigned char*)st;
    const PcTexObj* t = &g.bound[st->order[0][1] & 7];
    const PcTlutObj* l = &g.tluts[t->tlut & 1023];
    unsigned tl0 = 0;
    int i, k;
    ndraw++;
    for (i = 0; i < (int)sizeof *st; i++)
        if (i >= (int)offsetof(GfxState, cull)) { h ^= b[i]; h *= 16777619u; }   /* not the matrices or viewport */
    h ^= t->fmt * 131u + t->ci * 7u + l->fmt * 31u + g.desc[GX_VA_CLR0] * 3u + g.desc[GX_VA_TEX1] * 5u + g.chan_mat[0] * 11u + g.chan_mat[1] * 13u;
    h *= 16777619u;
    for (i = 0; i < nseen; i++) if (seen[i] == h) return;
    if (nseen == 256) return;
    seen[nseen++] = h;
    if (t->ci && l->lut) tl0 = ((const unsigned char*)l->lut)[0] << 8 | ((const unsigned char*)l->lut)[1];
    host_log("draw#%d prim 0x%02X n %d persp %d vp %d %d %d %d cull %d z %d/%d/%d bl %d %d %d cu %d ac %d %d %d %d %d st %d "
             "desc clr%d tex1 %d mat %d%d matc %02X%02X%02X%02X tex %dx%d f%d ci %d tlut %d/%d e0 %04X\n",
             ndraw, g.prim, n, st->mvp_proj[14] == -1, st->vp[0], st->vp[1], st->vp[2], st->vp[3], st->cull, st->z_on, st->z_func,
             st->z_upd, st->bl_type, st->bl_src, st->bl_dst, st->color_upd, st->ac[0], st->ac[1], st->ac[2], st->ac[3], st->ac[4],
             st->nstages, g.desc[GX_VA_CLR0], g.desc[GX_VA_TEX1], g.chan_mat[0], g.chan_mat[1], g.matc[0], g.matc[1], g.matc[2],
             g.matc[3], t->w, t->h, t->fmt, t->ci, l->fmt, l->n, tl0);
    for (i = 0; i < st->nstages; i++)
        host_log("  tev%d ord %d %d %d k%d ka%d c %d %d %d %d op %d %d %d %d a %d %d %d %d op %d %d %d %d\n", i, st->order[i][0],
                 st->order[i][1], st->order[i][2], st->order[i][3], st->kasel[i], st->cin[i][0], st->cin[i][1], st->cin[i][2],
                 st->cin[i][3], st->cop[i][0], st->cop[i][1], st->cop[i][2], st->cop[i][3], st->ain[i][0], st->ain[i][1],
                 st->ain[i][2], st->ain[i][3], st->aop[i][0], st->aop[i][1], st->aop[i][2], st->aop[i][3]);
    host_log("  v0 pos %g %g %g col %d %d %d %d tc %g %g\n", v[0].pos[0], v[0].pos[1], v[0].pos[2], v[0].col[0], v[0].col[1],
             v[0].col[2], v[0].col[3], v[0].tc[0][0], v[0].tc[0][1]);
    (void)k;
}

static int plain_format(const AttrFmt* f) {
    int a;
    if (g.desc[GX_VA_POS] != GX_DIRECT || f[GX_VA_POS].cnt == GX_POS_XY || f[GX_VA_POS].type != GX_F32) return 0;
    for (a = GX_VA_PNMTXIDX; a <= GX_VA_TEX7; a++) {
        if (g.desc[a] == GX_NONE || a == GX_VA_POS || a == GX_VA_CLR0) continue;
        if ((a != GX_VA_TEX0 && a != GX_VA_TEX1) || f[a].cnt == GX_TEX_S || f[a].type != GX_F32) return 0;
    }
    return 1;
}

/* what the renderer is told with the draws: made anew only after something was set, and compared, since the game sets most
 * things again for every piece without changing them. Draws whose state is the same can go to the graphics driver together. */
static GfxState s_st;
static GfxTex s_tex[GFX_MAPS];
static int s_st_made, s_turn;     /* s_turn: the triangles go round the other way */
static int update_state(void) {   /* 1: the same as for the draw before */
    GfxState st;
    GfxTex tex[GFX_MAPS];
    int i, used = 0, same = s_st_made, turn;
    if (!g.changed && s_st_made) return 1;
    build_state(&st);
    /* a strip's triangles face forwards and backwards by turns, and the game changes the side it leaves out with every strip:
     * in the 3D view it is always the back here, and the triangles are turned instead */
    turn = st.mvp_proj[14] == -1 && st.cull == GX_CULL_FRONT;
    if (turn) st.cull = GX_CULL_BACK;
    for (i = 0; i < st.nstages; i++)
        if ((unsigned)st.order[i][1] < GFX_MAPS) used |= 1 << st.order[i][1];
    for (i = 0; i < GFX_MAPS; i++) bound_tex(&tex[i], i);
    if (same) same = !memcmp(&st, &s_st, sizeof st);
    for (i = 0; same && i < GFX_MAPS; i++)
        if ((used & 1 << i) && memcmp(&tex[i], &s_tex[i], sizeof tex[i])) same = 0;
    if (!same) {
        s_st = st;
        memcpy(s_tex, tex, sizeof tex);
    }
    s_turn = turn;
    s_st_made = 1;
    g.changed = 0;
    return same;
}

static void flush(void) {
    int nslots = (int)(gx_pc_wp - s_slots), per = 0, ncolors = 0, cslots = 0, n = g.nverts, i, a, out = 0, prim = GFX_TRIS;
    const volatile PPCWGPipe* s = s_slots;
    AttrFmt* f = g.fmt[g.vfmt & 7];
    GfxVtx* raw;
    int same;
    gx_pc_wp = s_slots;
    if (!g.open) return;
    g.open = 0;
    if (n <= 0 || nslots == 0) return;
    if (nslots > SLOTS) {
        if (s_warned++ < 8) host_log("gx: draw of %d slots overflowed the pipe buffer\n", nslots);
        return;
    }
    /* slots per vertex without the colours; a direct RGBA8 colour is 4 slots (GXColor4u8) or 1 (GXColor1u32) */
    for (a = GX_VA_PNMTXIDX; a <= GX_VA_TEX7; a++) {
        if (g.desc[a] == GX_NONE) continue;
        if (g.desc[a] != GX_DIRECT) {
            if (s_warned++ < 8) host_log("gx: indexed vertex data (attribute %d) is not supported\n", a);
            return;
        }
        if (a == GX_VA_CLR0 || a == GX_VA_CLR1) ncolors++;
        else if (a == GX_VA_POS) per += f[a].cnt == GX_POS_XY ? 2 : 3;
        else if (a == GX_VA_NRM) per += 3;
        else if (a >= GX_VA_TEX0) per += f[a].cnt == GX_TEX_S ? 1 : 2;
        else per += 1;
    }
    {
        int left = nslots - per * n;
        cslots = ncolors && left > 0 ? left / (n * ncolors) : 0;
        if (left != cslots * n * ncolors) {
            if (s_warned++ < 8) host_log("gx: %d slots for %d vertices do not fit the vertex format\n", nslots, n);
            return;
        }
    }
    if (n > 65536) n = 65536;
    raw = s_vtx + 65536 * 3;    /* the vertices as written; the triangles go to the front of s_vtx */
    if (plain_format(f)) {      /* the game's models, particles and letters: floats and a whole colour */
        int col = g.desc[GX_VA_CLR0] != GX_NONE, t0 = g.desc[GX_VA_TEX0] != GX_NONE, t1 = g.desc[GX_VA_TEX1] != GX_NONE;
        for (i = 0; i < n; i++) {
            GfxVtx* v = &raw[i];
            v->pos[0] = s[0].f32; v->pos[1] = s[1].f32; v->pos[2] = s[2].f32;
            s += 3;
            if (col && cslots == 4) { v->col[0] = s[0].u8; v->col[1] = s[1].u8; v->col[2] = s[2].u8; v->col[3] = s[3].u8; s += 4; }
            else if (col) { decode_color(s, cslots, f[GX_VA_CLR0].type, v->col); s += cslots; }
            else v->col[0] = v->col[1] = v->col[2] = v->col[3] = 255;
            v->tc[0][0] = v->tc[0][1] = v->tc[1][0] = v->tc[1][1] = 0;
            if (t0) { v->tc[0][0] = s[0].f32; v->tc[0][1] = s[1].f32; s += 2; }
            if (t1) { v->tc[1][0] = s[0].f32; v->tc[1][1] = s[1].f32; s += 2; }
            if (!g.chan_mat[0]) memcpy(v->col, g.matc, 3);
            if (!g.chan_mat[1]) v->col[3] = g.matc[3];
            if (g.nchans == 0) memset(v->col, 0, 4);
        }
    } else for (i = 0; i < n; i++) {
        GfxVtx* v = &raw[i];
        memset(v, 0, sizeof *v);
        v->col[0] = v->col[1] = v->col[2] = v->col[3] = 255;
        for (a = GX_VA_PNMTXIDX; a <= GX_VA_TEX7; a++) {
            float sc;
            if (g.desc[a] == GX_NONE) continue;
            sc = 1.0f / (float)(1 << (f[a].frac & 31));
            if (a == GX_VA_POS) {
                v->pos[0] = comp(s++, f[a].type, sc);
                v->pos[1] = comp(s++, f[a].type, sc);
                v->pos[2] = f[a].cnt == GX_POS_XY ? 0 : comp(s++, f[a].type, sc);
            } else if (a == GX_VA_NRM) {
                s += 3;
            } else if (a == GX_VA_CLR0 || a == GX_VA_CLR1) {
                u8 c[4];
                decode_color(s, cslots, f[a].type, c);
                s += cslots;
                if (a == GX_VA_CLR0) memcpy(v->col, c, 4);
            } else if (a >= GX_VA_TEX0) {
                float t0 = comp(s++, f[a].type, sc), t1 = f[a].cnt == GX_TEX_S ? 0 : comp(s++, f[a].type, sc);
                if (a - GX_VA_TEX0 < 2) {
                    v->tc[a - GX_VA_TEX0][0] = t0;
                    v->tc[a - GX_VA_TEX0][1] = t1;
                }
            } else {
                s++;
            }
        }
        /* the colour channel (lighting is never on in this game): the material colour, from the vertex or the register */
        if (!g.chan_mat[0]) memcpy(v->col, g.matc, 3);
        if (!g.chan_mat[1]) v->col[3] = g.matc[3];
        if (g.nchans == 0) memset(v->col, 0, 4);
    }
    /* primitives to triangle (or line, point) lists */
    switch (g.prim) {
    case GX_QUADS:
        for (i = 0; i + 3 < n; i += 4) {
            s_vtx[out++] = raw[i]; s_vtx[out++] = raw[i + 1]; s_vtx[out++] = raw[i + 2];
            s_vtx[out++] = raw[i]; s_vtx[out++] = raw[i + 2]; s_vtx[out++] = raw[i + 3];
        }
        break;
    case GX_TRIANGLES:
        for (i = 0; i + 2 < n; i += 3) {
            s_vtx[out++] = raw[i]; s_vtx[out++] = raw[i + 1]; s_vtx[out++] = raw[i + 2];
        }
        break;
    case GX_TRIANGLESTRIP:
        for (i = 0; i + 2 < n; i++) {
            if (i & 1) { s_vtx[out++] = raw[i + 1]; s_vtx[out++] = raw[i]; }
            else { s_vtx[out++] = raw[i]; s_vtx[out++] = raw[i + 1]; }
            s_vtx[out++] = raw[i + 2];
        }
        break;
    case GX_TRIANGLEFAN:
        for (i = 1; i + 1 < n; i++) {
            s_vtx[out++] = raw[0]; s_vtx[out++] = raw[i]; s_vtx[out++] = raw[i + 1];
        }
        break;
    case GX_LINES:
        prim = GFX_LINES;
        for (i = 0; i + 1 < n; i += 2) { s_vtx[out++] = raw[i]; s_vtx[out++] = raw[i + 1]; }
        break;
    case GX_LINESTRIP:
        prim = GFX_LINES;
        for (i = 0; i + 1 < n; i++) { s_vtx[out++] = raw[i]; s_vtx[out++] = raw[i + 1]; }
        break;
    default:
        prim = GFX_POINTS;
        for (i = 0; i < n; i++) s_vtx[out++] = raw[i];
    }
    if (!out) return;
    same = update_state();
    if (g_host.gfxlog && host_frame_number() + 1 == g_host.gfxlog) log_draw(&s_st, raw, n);
    if (s_turn && prim == GFX_TRIS)
        for (i = 0; i + 2 < out; i += 3) {
            GfxVtx v = s_vtx[i + 1];
            s_vtx[i + 1] = s_vtx[i + 2];
            s_vtx[i + 2] = v;
        }
    gfx_draw(prim, s_vtx, out, &s_st, s_tex, same);
}

/* every state change ends the open draw first */
#define STATE() do { if (g.open) flush(); else gx_pc_wp = s_slots; if (!g.init) gx_init(); } while (0)
/* ... and these also change what the renderer is told with a draw */
#define SET() do { STATE(); g.changed = 1; } while (0)

void gx_pc_end_frame(void) { STATE(); gfx_flush(); }
void gx_pc_clear_color(u8 out[4], u32* z) { STATE(); memcpy(out, g.clear, 4); *z = g.clear_z; }

void GXBegin(GXPrimitive type, GXVtxFmt vtxfmt, u16 nverts) {
    STATE();
    g.open = 1;
    g.prim = type;
    g.vfmt = vtxfmt;
    g.nverts = nverts;
}

/* ---- vertex format ---- */
void GXClearVtxDesc(void) { STATE(); memset(g.desc, 0, sizeof g.desc); g.desc[GX_VA_POS] = GX_DIRECT; }
void GXSetVtxDesc(GXAttr attr, GXAttrType type) { STATE(); if ((unsigned)attr < GX_VA_MAX_ATTR) g.desc[attr] = (u8)type; }
void GXSetVtxAttrFmt(GXVtxFmt vtxfmt, GXAttr attr, GXCompCnt cnt, GXCompType type, u8 frac) {
    STATE();
    if ((unsigned)attr < GX_VA_MAX_ATTR) {
        AttrFmt* f = &g.fmt[vtxfmt & 7][attr];
        f->cnt = (u8)cnt; f->type = (u8)type; f->frac = frac;
    }
}
void GXSetTexCoordGen2(GXTexCoordID dst_coord, GXTexGenType func, GXTexGenSrc src_param, u32 mtx, GXBool normalize, u32 pt_texmtx) {
    SET();
    if ((unsigned)dst_coord < 8) g.texgen[dst_coord] = src_param == GX_TG_TEX0 ? 0 : src_param == GX_TG_TEX1 ? 1 : -1;
}
void GXSetNumTexGens(u8 nTexGens) { SET(); g.ntexgens = nTexGens; }

/* ---- transform ---- */
void GXLoadPosMtxImm(f32 mtx[3][4], u32 id) {
    SET();
    if (id / 3 < 10) memcpy(g.pnmtx[id / 3], mtx, 12 * sizeof(float));
}
/* only the entries the hardware takes; the bottom row is (0 0 -1 0) for perspective, (0 0 0 1) for orthographic */
void GXSetProjection(f32 mtx[4][4], GXProjectionType type) {
    SET();
    memset(g.proj, 0, sizeof g.proj);
    g.proj[0] = mtx[0][0];
    g.proj[5] = mtx[1][1];
    g.proj[10] = mtx[2][2];
    g.proj[11] = mtx[2][3];
    if (type == GX_PERSPECTIVE) {
        g.proj[2] = mtx[0][2];
        g.proj[6] = mtx[1][2];
        g.proj[14] = -1;
    } else {
        g.proj[3] = mtx[0][3];
        g.proj[7] = mtx[1][3];
        g.proj[15] = 1;
    }
}
void GXSetViewport(f32 left, f32 top, f32 wd, f32 ht, f32 nearz, f32 farz) {
    SET();
    g.vp[0] = left; g.vp[1] = top; g.vp[2] = wd; g.vp[3] = ht; g.vp[4] = nearz; g.vp[5] = farz;
}
void GXGetViewportv(f32* vp) { STATE(); memcpy(vp, g.vp, sizeof g.vp); }
void GXSetScissor(u32 left, u32 top, u32 wd, u32 ht) { SET(); g.sc[0] = left; g.sc[1] = top; g.sc[2] = wd; g.sc[3] = ht; }
void GXSetCullMode(GXCullMode mode) { SET(); g.cull = mode; }

/* ---- colour channels ---- */
void GXSetNumChans(u8 nChans) { STATE(); g.nchans = nChans; }
void GXSetChanCtrl(GXChannelID chan, GXBool enable, GXColorSrc amb_src, GXColorSrc mat_src, u32 light_mask, GXDiffuseFn diff_fn, GXAttnFn attn_fn) {
    STATE();
    if (enable) {
        static int warned;
        if (!warned++) host_log("gx: lit colour channels are not supported (drawn unlit)\n");
    }
    if (chan == GX_COLOR0 || chan == GX_COLOR0A0) g.chan_mat[0] = mat_src == GX_SRC_VTX;
    if (chan == GX_ALPHA0 || chan == GX_COLOR0A0) g.chan_mat[1] = mat_src == GX_SRC_VTX;
}
void GXSetChanMatColor(GXChannelID chan, GXColor mat_color) {
    STATE();
    if (chan == GX_COLOR0 || chan == GX_COLOR0A0) { g.matc[0] = mat_color.r; g.matc[1] = mat_color.g; g.matc[2] = mat_color.b; }
    if (chan == GX_ALPHA0 || chan == GX_COLOR0A0) g.matc[3] = mat_color.a;
}
/* mb_blit.c's callers pass the colour by address, as CodeWarrior did for a structure argument */
void pc_GXSetChanMatColorPtr(GXChannelID chan, GXColor* mat_color) { GXSetChanMatColor(chan, *mat_color); }

/* ---- TEV ---- */
void GXSetNumTevStages(u8 nStages) { SET(); g.nstages = nStages; }
void GXSetTevColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d) {
    SET();
    g.cin[stage & 15][0] = a; g.cin[stage & 15][1] = b; g.cin[stage & 15][2] = c; g.cin[stage & 15][3] = d;
}
void GXSetTevAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d) {
    SET();
    g.ain[stage & 15][0] = a; g.ain[stage & 15][1] = b; g.ain[stage & 15][2] = c; g.ain[stage & 15][3] = d;
}
void GXSetTevColorOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp, GXTevRegID out_reg) {
    SET();
    g.cop[stage & 15][0] = op; g.cop[stage & 15][1] = bias; g.cop[stage & 15][2] = scale; g.cop[stage & 15][3] = (clamp ? 1 : 0) | out_reg << 1;
}
void GXSetTevAlphaOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp, GXTevRegID out_reg) {
    SET();
    g.aop[stage & 15][0] = op; g.aop[stage & 15][1] = bias; g.aop[stage & 15][2] = scale; g.aop[stage & 15][3] = (clamp ? 1 : 0) | out_reg << 1;
}
/* as the SDK's GXSetTevOp: stage 0 takes the rasterized colour where later stages take the previous stage's */
void GXSetTevOp(GXTevStageID id, GXTevMode mode) {
    GXTevColorArg carg = id == GX_TEVSTAGE0 ? GX_CC_RASC : GX_CC_CPREV;
    GXTevAlphaArg aarg = id == GX_TEVSTAGE0 ? GX_CA_RASA : GX_CA_APREV;
    switch (mode) {
    case GX_MODULATE:
        GXSetTevColorIn(id, GX_CC_ZERO, GX_CC_TEXC, carg, GX_CC_ZERO);
        GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_TEXA, aarg, GX_CA_ZERO);
        break;
    case GX_DECAL:
        GXSetTevColorIn(id, carg, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ZERO);
        GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, aarg);
        break;
    case GX_BLEND:
        GXSetTevColorIn(id, carg, GX_CC_ONE, GX_CC_TEXC, GX_CC_ZERO);
        GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_TEXA, aarg, GX_CA_ZERO);
        break;
    case GX_REPLACE:
        GXSetTevColorIn(id, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
        GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
        break;
    default:   /* GX_PASSCLR */
        GXSetTevColorIn(id, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, carg);
        GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, aarg);
    }
    GXSetTevColorOp(id, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(id, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}
void GXSetTevOrder(GXTevStageID stage, GXTexCoordID coord, GXTexMapID map, GXChannelID color) {
    SET();
    g.order[stage & 15][0] = coord;
    g.order[stage & 15][1] = map;
    g.order[stage & 15][2] = color;
}
void GXSetTevColor(GXTevRegID id, GXColor color) {
    SET();
    g.treg[id & 3][0] = color.r / 255.f; g.treg[id & 3][1] = color.g / 255.f;
    g.treg[id & 3][2] = color.b / 255.f; g.treg[id & 3][3] = color.a / 255.f;
}
void GXSetTevKColor(GXTevKColorID id, GXColor color) {
    SET();
    g.kcol[id & 3][0] = color.r / 255.f; g.kcol[id & 3][1] = color.g / 255.f;
    g.kcol[id & 3][2] = color.b / 255.f; g.kcol[id & 3][3] = color.a / 255.f;
}
void GXSetTevKColorSel(GXTevStageID stage, GXTevKColorSel sel) { SET(); g.order[stage & 15][3] = sel; }
void GXSetTevKAlphaSel(GXTevStageID stage, GXTevKAlphaSel sel) { SET(); g.kasel[stage & 15] = sel; }

/* ---- pixel processing ---- */
void GXSetAlphaCompare(GXCompare comp0, u8 ref0, GXAlphaOp op, GXCompare comp1, u8 ref1) {
    SET();
    g.ac[0] = comp0; g.ac[1] = ref0; g.ac[2] = op; g.ac[3] = comp1; g.ac[4] = ref1;
}
void GXSetBlendMode(GXBlendMode type, GXBlendFactor src_factor, GXBlendFactor dst_factor, GXLogicOp op) {
    SET();
    g.bl_type = type; g.bl_src = src_factor; g.bl_dst = dst_factor; g.bl_logic = op;
}
void GXSetZMode(GXBool compare_enable, GXCompare func, GXBool update_enable) {
    SET();
    g.z_on = compare_enable; g.z_func = func; g.z_upd = update_enable;
}
void GXSetZCompLoc(GXBool before_tex) {}
void GXSetColorUpdate(GXBool update_enable) { SET(); g.color_upd = update_enable; }
void GXSetAlphaUpdate(GXBool update_enable) {}   /* the frame buffer has no alpha (RGB8, as the game sets it up) */
void GXSetCopyClear(GXColor clear_clr, u32 clear_z) {
    STATE();
    g.clear[0] = clear_clr.r; g.clear[1] = clear_clr.g; g.clear[2] = clear_clr.b; g.clear[3] = clear_clr.a;
    g.clear_z = clear_z;
}

/* ---- textures ---- */
static void init_tex(GXTexObj* obj, void* image_ptr, u16 width, u16 height, int format, int wrap_s, int wrap_t, u8 mipmap) {
    PcTexObj* o = (PcTexObj*)obj;
    memset(obj, 0, sizeof *obj);
    o->data = image_ptr;
    o->w = width; o->h = height;
    o->fmt = (u8)format; o->wrap_s = (u8)wrap_s; o->wrap_t = (u8)wrap_t; o->mip = mipmap;
    o->linear = 1;
}
void GXInitTexObj(GXTexObj* obj, void* image_ptr, u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrap_s, GXTexWrapMode wrap_t, u8 mipmap) {
    init_tex(obj, image_ptr, width, height, format, wrap_s, wrap_t, mipmap);
}
void GXInitTexObjCI(GXTexObj* obj, void* image_ptr, u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrap_s, GXTexWrapMode wrap_t, u8 mipmap, u32 tlut_name) {
    init_tex(obj, image_ptr, width, height, format, wrap_s, wrap_t, mipmap);
    ((PcTexObj*)obj)->ci = 1;
    ((PcTexObj*)obj)->tlut = tlut_name;
}
/* PC: texels written by the game's own code as 16-bit words are little-endian (the movie picture) */
void pc_GXInitTexObjNativeEndian(GXTexObj* obj) { ((PcTexObj*)obj)->le = 1; }
void GXInitTexObjTlut(GXTexObj* obj, u32 tlut_name) { ((PcTexObj*)obj)->tlut = tlut_name; }
void GXInitTexObjUserData(GXTexObj* obj, void* user_data) { ((PcTexObj*)obj)->user = user_data; }
/* mb_blit.c: the button pictures drawn from here on are the ones on this player's device (1-8; 0: player 1's) */
void gx_pc_prompt_player(int player) {
    if (player == g.prompt_player) return;
    SET();
    g.prompt_player = player;
}
void GXLoadTexObj(GXTexObj* obj, GXTexMapID id) {
    SET();
    if ((unsigned)id < 8) g.bound[id] = *(PcTexObj*)obj;
}
void GXInitTlutObj(GXTlutObj* tlut_obj, void* lut, GXTlutFmt fmt, u16 n_entries) {
    PcTlutObj* t = (PcTlutObj*)tlut_obj;
    t->lut = lut; t->fmt = (u16)fmt; t->n = n_entries;
}
void GXLoadTlut(GXTlutObj* tlut_obj, u32 tlut_name) { SET(); g.tluts[tlut_name & 1023] = *(PcTlutObj*)tlut_obj; }
void GXInitTlutRegion(GXTlutRegion* region, u32 tmem_addr, GXTlutSize tlut_size) {}
GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback f) { return 0; }
void GXInvalidateTexAll(void) { STATE(); gfx_invalidate_textures(); }

/* GXInit's defaults, the ones this game relies on */
static void gx_init(void) {
    int i;
    static const float ident[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    g.init = 1;
    for (i = 0; i < 10; i++) memcpy(g.pnmtx[i], ident, sizeof ident);
    g.proj[0] = g.proj[5] = g.proj[10] = g.proj[15] = 1;
    g.vp[2] = 640; g.vp[3] = 480; g.vp[5] = 1;
    g.sc[2] = 640; g.sc[3] = 480;
    g.cull = GX_CULL_BACK;
    g.z_on = 1; g.z_func = GX_LEQUAL; g.z_upd = 1;
    g.bl_type = GX_BM_NONE; g.bl_src = GX_BL_SRCALPHA; g.bl_dst = GX_BL_INVSRCALPHA;
    g.color_upd = 1;
    g.ac[0] = GX_ALWAYS; g.ac[2] = GX_AOP_AND; g.ac[3] = GX_ALWAYS;
    g.nstages = 1; g.ntexgens = 1; g.nchans = 1;
    for (i = 0; i < 16; i++) {
        GXSetTevOp((GXTevStageID)i, GX_REPLACE);
        g.order[i][0] = i < 8 ? i : 0xFF;
        g.order[i][1] = i < 8 ? i : 0xFF;
        g.order[i][2] = GX_COLOR0A0;
        g.order[i][3] = GX_TEV_KCSEL_1_4;
        g.kasel[i] = GX_TEV_KASEL_1;
    }
    for (i = 0; i < 8; i++) g.texgen[i] = i < 2 ? i : -1;
    g.chan_mat[0] = g.chan_mat[1] = 1;
    g.matc[0] = g.matc[1] = g.matc[2] = g.matc[3] = 255;
    g.clear_z = 0xFFFFFF;
    g.desc[GX_VA_POS] = GX_DIRECT;
}
