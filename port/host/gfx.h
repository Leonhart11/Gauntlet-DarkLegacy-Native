/* The PC renderer: a window with OpenGL 3.3 that draws what port/sdk/gx.c decodes from the game's GX calls.
 * gx.c keeps the GameCube state; each draw hands over the vertices, the state that matters for drawing them and
 * the bound textures. */
#ifndef PORT_GFX_H
#define PORT_GFX_H

#ifdef __cplusplus
extern "C" {
#endif

#define GFX_STAGES 4      /* TEV stages the shader runs (the game uses 3) */
#define GFX_MAPS 4        /* texture maps (the game uses 2) */

typedef struct GfxVtx {
    float pos[3];
    unsigned char col[4];  /* the rasterized colour channel (vertex colour or material colour) */
    float tc[2][2];        /* TEX0, TEX1 */
} GfxVtx;

typedef struct GfxTex {
    const void* data;      /* NULL: no texture */
    int w, h, fmt, wrap_s, wrap_t, linear;
    int le;                /* 16-bit texels in little-endian order (made by the game's code, not loaded) */
    const void* tlut;      /* colour-indexed formats: the palette loaded at the texture's TLUT name */
    int tlut_fmt, tlut_n;
    int prompt_player;     /* a button picture: whose device it shows (prompts.c), 0: player 1's */
} GfxTex;

/* GameCube state as the shader and the GL state need it; compared whole between draws */
typedef struct GfxState {
    float mvp_proj[16];    /* row-major 4x4 */
    float mvp_pos[16];     /* row-major 4x4 (the 3x4 position matrix and 0 0 0 1) */
    float depth[2];        /* viewport far, far - near */
    int vp[4], sc[4];      /* viewport, scissor: left, top, width, height in 640x480 screen pixels */
    int cull;              /* GX_CULL_* */
    int z_on, z_func, z_upd;
    int bl_type, bl_src, bl_dst, bl_logic;
    int color_upd;
    int ac[5];             /* alpha compare: comp0, ref0, op, comp1, ref1 */
    int nstages;
    int cin[GFX_STAGES][4], ain[GFX_STAGES][4];
    int cop[GFX_STAGES][4], aop[GFX_STAGES][4];   /* op, bias, scale, clamp | out << 1 */
    int order[GFX_STAGES][4];                       /* texcoord, texmap, channel, kcolor sel */
    int kasel[GFX_STAGES];
    float kcol[4][4], treg[4][4];
    int texgen[8];         /* per texcoord: 0 = TEX0, 1 = TEX1, -1 = other */
} GfxState;

enum { GFX_TRIS, GFX_LINES, GFX_POINTS };

int gfx_init(int headless);     /* 0: no OpenGL (draws are dropped) */
/* same: state and textures are those of the draw before */
void gfx_draw(int prim, const GfxVtx* v, int n, const GfxState* st, const GfxTex tex[GFX_MAPS], int same);
void gfx_kick(void);            /* the view is drawn: the graphics chip starts on it */
void gfx_flush(void);           /* draws of the 3D view wait to be handed over together: hands them over now */
void gfx_present(const unsigned char clear_rgba[4], unsigned clear_z, int frame);
void gfx_pump(void);            /* window messages; between frames too (loading, card waits) */
int gfx_focused(void);
float gfx_wide_factor(void);
int gfx_paces_frames(void);
int gfx_game_fps(void);        /* FrameRate: 30 = GameCube timing, else real frames a second, 0 = unlimited */
double gfx_frame_dt(void);
void gfx_hud_menu(void);       /* with gfx_hud_frame: a menu is up too, drawn over the panels (it is not scaled) */
void gfx_hud_frame(void);      /* the play screen with its status panels shows this frame (UI Scale) */     /* seconds the last frame took (paced/measured) */
void gfx_frame_wait(void);     /* paces the game to gfx_game_fps (MBEndFrame) */   /* 1: gfx_present keeps the game to its 34 ms frames itself (frame rates above 30) */   /* widescreen: how many times wider than 4:3 the 3D view is (1 = 4:3) */
void gfx_invalidate_textures(void);
/* the mouse over the game's 512x384 2D screen (menus, text and blits use it) */
typedef struct GfxMouse {
    int x, y;        /* position in 2D screen units; outside the picture it is past the edges */
    unsigned moves;  /* counts mouse moves, so a change means it moved */
    int wheel;       /* notches turned since the last call, + = away from the player */
} GfxMouse;
void gfx_mouse(GfxMouse* m);
int gfx_wheel_total(void);     /* all notches turned so far, + = away from the player: for the bound actions (pc_wheel_notches) */
int gfx_text_pop(void);        /* next typed character (WM_CHAR), 0 if none */
void gfx_cursor_visible(int on);
void gfx_cursor_shape(int shape);     /* 0 the gauntlet, 1 moving a window, 2 resizing it by its lower right corner */
void gfx_cursor_colour(int colour);   /* the pointer's colour: 0 steel, 1-8 yellow, blue, red, green, teal, purple, orange, white */
void gfx_mark_text_texture(const void* start, int bytes); /* a font page: drawn sharp (4x copy) */
void gfx_mark_prompt_texture(const void* data, int which); /* the game's A/B/X/Y picture (PROMPT_A..) */ /* the pointer shows over the game only while this is on */

#ifdef __cplusplus
}
#endif
#endif
