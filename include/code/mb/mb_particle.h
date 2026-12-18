#ifndef CODE_MB_MB_PARTICLE_H
#define CODE_MB_MB_PARTICLE_H

#include "types.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * MB particle-system types. Every layout below is the Xbox PDB struct of the
 * same name (research/xbox_symbols/misc.h):
 *   struct PSYS         Size=0x130 (Id=3340)
 *   struct PSYSDESCRIP  Size=0xe8  (Id=3429)  - MBNewPsysDescrip input
 *   union  PSYSPARM     Size=0x10  (Id=3549)  + PSYSIPARM/OPARM/KPARM/PPARM
 *   struct PSYSMEMPOOL  Size=0x24  (Id=3547)  + PSYSMEMBLOCK Size=0x10
 * A live psys hangs off a scene node at node->data.psys (mbnode + 0x70).
 *
 * Field offsets as the GC code uses them (build/GUNE5D/asm/game/mb/mb_particle.s):
 *   node->data.psys  mbnode + 0x70  lwz r6,0x70(r3)    0x800D0B14
 *   e_phase   @ 0x37  u8, lbz; setters refuse changes when > 1  0x800D0B44..
 *   flags     @ 0x2c  u16, lhz                          0x800D1010
 *   e_life    @ 0x3a  u16, sth                          0x800D0FD0
 *   e_fade    @ 0x3c  u16, sth                          0x800D100C
 *   e_angle   @ 0x40  f32, stfs                         0x800D0D6C
 *   p_life    @ 0x60  u8, stb                           0x800D0F18
 *   p_fade    @ 0x61  u8, stb                           0x800D0F54
 *   p_speed   @ 0x84  f32, stfs                         0x800D0E28
 *   p_texidx  @ 0x88  u32, stw                          0x800D0B24
 *   p_tex     @ 0x8c  ROMTEX*, stw                      0x800D0B3C
 *   e_rate    @ 0xd0  4 x f32                           0x800D0E84..
 *   p_parms   @ 0xe0  5 x 4 x f32                       0x800D0B98..
 * Setter names (Xbox mb_particle.obj; its setter run, read backwards, is the
 * GC run's order): ETime, PTime, ERate4, PSpeed, setAngle, EAngle, PParm,
 * ScalePParm, PTex. EForever, EOneshot, EVolume and EDirection are not linked
 * on GC; EDirection, EAngle and EVolume bodies survive as inline copies in
 * MBNewPsysDescrip. By position: MBPsysSetPTime (0x800D0EB0, Xbox 0xA3 bytes)
 * stores p_life/p_fade, as MBPsysSetETime stores e_life/e_fade; setAngle
 * (0x800D0D8C, Xbox 0x51; static there, global here) and MBPsysSetEAngle
 * (0x800D0CF0, setAngle inlined) store e_angle = pi*deg/360, the half-angle
 * in radians.
 */
struct mbnode;
struct MBRomTexture; /* code/mb/mb_struct.h */
struct WORLDPSYS;    /* code/game/atree.h */

/* --- per-particle / per-emitter 0x10 parameter cell (union of 4 views) --- */

typedef struct PsysIParm { /* PSYSIPARM: start and end value of the life and fade phases */
    /* 0x00 */ f32 life_start;
    /* 0x04 */ f32 life_end;
    /* 0x08 */ f32 fade_start;
    /* 0x0C */ f32 fade_end;
} PsysIParm;

typedef struct PsysOParm { /* PSYSOPARM: start + slope*t (MBDrawPsys) */
    /* 0x00 */ f32 life_start;
    /* 0x04 */ f32 life_slope;
    /* 0x08 */ f32 fade_start;
    /* 0x0C */ f32 fade_slope;
} PsysOParm;

typedef struct PsysKParm { /* PSYSKPARM: constant value; *_anim != 0 means the o form applies (MBDrawPsys) */
    /* 0x00 */ f32 life_value;
    /* 0x04 */ s32 life_anim;
    /* 0x08 */ f32 fade_value;
    /* 0x0C */ s32 fade_anim;
} PsysKParm;

typedef union PsysParm { /* 0x10 - PSYSPARM (Id=3549) */
    PsysIParm i;
    PsysOParm o;
    PsysKParm k;
    f32 v[4];
} PsysParm;

/* Linked per-particle parameter (PSYSPPARM, Id=3553). */
typedef struct PsysPParm {
    /* 0x00 */ f32 value;
    /* 0x04 */ f32 start;
    /* 0x08 */ f32 slope;
    /* 0x0C */ struct PsysPParm* next;
} PsysPParm;

/* Generator and integrator function pointers; setupNewPMode sets them. */
struct Psys;
typedef int (*PsysDirFunc)(struct Psys*, f32* [4], int);
typedef int (*PsysPosFunc)(struct Psys*, f32* [4], int);
typedef void (*PsysPPosFunc)(struct Psys*, f32*, f32*, f32*, f32);

/* --- live particle system (node->psys, 0x130 bytes) - PSYS (Id=3340) --- */
typedef struct Psys {
    /* 0x000 */ s32 id;
    /* 0x004 */ char* worldname;         /* world psys name; non-NULL: buffers from AllocMem, not the psys pool */
    /* 0x008 */ u16* p_lst;              /* particle ring; each u16 packs age, dir and pos index (age_bits+dir_bits+pos_bits = 16) */
    /* 0x00C */ f32 (*init_dir_lst)[3];  /* direction slots (vec3)             */
    /* 0x010 */ f32 (*init_pos_lst)[3];  /* position slots (vec3)              */
    /* 0x014 */ u8* dir_use_lst;         /* use count per direction slot (saturates at 0xFF) */
    /* 0x018 */ u8* pos_use_lst;         /* use count per position slot (saturates at 0xFF)  */
    /* 0x01C */ u16 dir_next;
    /* 0x01E */ u16 dir_last;
    /* 0x020 */ u16 pos_next;
    /* 0x022 */ u16 pos_last;
    /* 0x024 */ struct Psys* next;       /* link in psi's active list or remove queue */
    /* 0x028 */ struct mbnode* node;     /* owning scene node                  */
    /* 0x02C */ u16 flags;               /* 0x2: emit forever (MBDrawPsys restarts instead of stopping) */
    /* 0x02E */ u16 p_max;               /* ring size (max live particles)     */
    /* 0x030 */ u16 dir_max;
    /* 0x032 */ u16 pos_max;
    /* 0x034 */ u8 age_bits;
    /* 0x035 */ u8 dir_bits;
    /* 0x036 */ u8 pos_bits;
    /* 0x037 */ u8 e_phase;              /* 0 delay, 1 setup, 2 emit, 3 fade, 4/5 hold, 6 drain, 7 remove, 8 removed (MBDrawPsys) */
    /* 0x038 */ u16 e_delay;
    /* 0x03A */ u16 e_life;              /* emit phase length, frames (30 * seconds) */
    /* 0x03C */ u16 e_fade;              /* fade phase length, frames; 0xFFFF with flag 0x2 = hold */
    /* 0x03E */ u8 __align0[2];
    /* 0x040 */ f32 e_angle;             /* cone half-angle, radians; 0 = along e_dir, -1 = sphere */
    /* 0x044 */ f32 e_dir[3];            /* emission direction, node space (getCurrentDir) */
    /* 0x050 */ f32 e_vol[3];            /* spawn box size (getNewPosRect*)    */
    /* 0x05C */ s32 texcnt;
    /* 0x060 */ u8 p_life;               /* particle life, frames, clamped 1..255 */
    /* 0x061 */ u8 p_fade;               /* particle fade, frames, clamped 0..255 */
    /* 0x062 */ u8 __align1[2];
    /* 0x064 */ PsysDirFunc dir_func;    /* getNewDir*                         */
    /* 0x068 */ PsysPosFunc pos_func;    /* getNewPos*                         */
    /* 0x06C */ PsysPPosFunc ppos_func;  /* getPPos*: position at time t       */
    /* 0x070 */ u16* p_oldest_ptr;
    /* 0x074 */ u16* p_newest_ptr;
    /* 0x078 */ u16 p_oldest_age;
    /* 0x07A */ u16 p_newest_age;
    /* 0x07C */ f32 p_save_cnt;
    /* 0x080 */ s16 p_nactive;
    /* 0x082 */ s16 e_isvis;
    /* 0x084 */ f32 p_speed;             /* MBPsysSetPSpeed stores its argument / 30 */
    /* 0x088 */ u32 p_texidx;            /* (model index << 16) | rom texture index */
    /* 0x08C */ struct MBRomTexture* p_tex;    /* the ROMTEX p_texidx names          */
    /* 0x090 */ u32 e_last_time;
    /* 0x094 */ u32 e_age;
    /* 0x098 */ f32 p_gravity;
    /* 0x09C */ f32 p_drag;
    /* 0x0A0 */ f32 nearest_z;
    /* 0x0A4 */ f32 max_dist;
    /* 0x0A8 */ f32 max_width;
    /* 0x0AC */ f32 vol_radius;
    /* 0x0B0 */ f32 pos_start[3];
    /* 0x0BC */ f32 pos_far[3];
    /* 0x0C8 */ f32 distsq;
    /* 0x0CC */ f32 e_rate_rand;
    /* 0x0D0 */ PsysParm e_rate;         /* emission rate (MBPsysSetERate4 stores 4 values / 30) */
    /* 0x0E0 */ PsysParm p_parms[5];     /* per PSYSPPARMS index: blue, green, red, intensity, width */
} Psys; /* 0x130 */

/* MBPsysSetPParm parameter index (PSYSPPARMS enum). */
enum {
    MB_PSYSPPARM_blue = 0,
    MB_PSYSPPARM_green = 1,
    MB_PSYSPPARM_red = 2,
    MB_PSYSPPARM_intensity = 3,
    MB_PSYSPPARM_width = 4,
    MB_PSYSPPARM_END = 5
};

/* --- descriptor consumed by MBNewPsysDescrip (PSYSDESCRIP, 0xe8) --- */
typedef struct PsysDescrip {
    /* 0x00 */ u32 pversion;
    /* 0x04 */ char dynamic;
    /* 0x05 */ char oneshot;
    /* 0x06 */ char forever;
    /* 0x07 */ char gravity;
    /* 0x08 */ char drag;
    /* 0x09 */ char notex_rgb;
    /* 0x0A */ char notex_a;
    /* 0x0B */ char fbadd;
    /* 0x0C */ char fbmul;
    /* 0x0D */ char sort;
    /* 0x0E */ char nozcompare;
    /* 0x0F */ char nozwrite;
    /* 0x10 */ char reserved[20];
    /* 0x24 */ u32 fields_used;          /* which fields MBNewPsysDescrip applies: 1 max_particles,
                                         * 2 max_directions, 4 max_positions, 8 parent,
                                         * 0x20 e_lifefade, 0x40 p_lifefade, 0x100 e_dir,
                                         * 0x200 e_angle, 0x400 e_vol, 0x800 e_rate,
                                         * 0x1000 p_gravity, 0x2000 p_drag, 0x4000 p_speed,
                                         * 0x8000 p_texname1, 0x10000 p_texname2,
                                         * 0x20000 p_texidx, 0x40000 p_texidx+p_romtex,
                                         * 0x80000 p_rgba, 0x100000 p_width. Not the
                                         * WORLDPSYS_EN_* bits. */
    /* 0x28 */ s32 max_particles;
    /* 0x2C */ s32 max_directions;
    /* 0x30 */ s32 max_positions;
    /* 0x34 */ struct mbnode* parent;
    /* 0x38 */ s32 preset_idx;
    /* 0x3C */ f32 e_lifefade[2];
    /* 0x44 */ f32 p_lifefade[2];
    /* 0x4C */ f32 e_pos[3];
    /* 0x58 */ f32 e_dir[3];
    /* 0x64 */ f32 e_angle;
    /* 0x68 */ f32 e_vol[3];
    /* 0x74 */ f32 e_rate[4];
    /* 0x84 */ f32 e_rate_rand;
    /* 0x88 */ f32 p_gravity;
    /* 0x8C */ f32 p_drag;
    /* 0x90 */ f32 p_speed;
    /* 0x94 */ char p_texname1[40];
    /* 0xBC */ char* p_texname2;
    /* 0xC0 */ u32 p_texidx;
    /* 0xC4 */ struct MBRomTexture* p_romtex;
    /* 0xC8 */ u32 p_rgba[4];
    /* 0xD8 */ f32 p_width[4];
} PsysDescrip; /* 0xe8 */

/* --- block pool behind allocPsysMem/freePsysMem (PSYSMEMPOOL/PSYSMEMBLOCK) --- */
typedef struct PsysMemBlock { /* 0x10 - PSYSMEMBLOCK (Id=3548) */
    /* 0x00 */ s32 bytes;
    /* 0x04 */ struct PsysMemBlock* next;
    /* 0x08 */ struct PsysMemBlock* prev;
    /* 0x0C */ s32 id;
} PsysMemBlock;

typedef struct PsysMemPool { /* 0x24 - PSYSMEMPOOL (Id=3547) */
    /* 0x00 */ u32 world_bytes;
    /* 0x04 */ u32 pool_bytes;           /* == 120000 (0x1D4C0) from MBInitPsys */
    /* 0x08 */ u32 free_bytes;
    /* 0x0C */ u32 free_cnt;
    /* 0x10 */ u32 alloc_cnt;
    /* 0x14 */ void* addr;               /* pool base, from AllocMem          */
    /* 0x18 */ PsysMemBlock* frst;
    /* 0x1C */ PsysMemBlock* last;
    /* 0x20 */ PsysMemBlock* next;
} PsysMemPool;

typedef struct PSYSPRESETDEF { s32 id; char* name; } PSYSPRESETDEF;

/* Not declared here: psi and preset_list (their types are local to
 * mb_particle.c), the getNewPos and getNewDir generators other than the two
 * Single2 stubs (used only in mb_particle.c; getNewPosFrame and
 * getNewPosSingle1 take a matrix view local to it), and createPsysNode, which
 * mb_particle.c calls with three and with four arguments. */

extern s32 psys_clip_left;
extern s32 psys_clip_right;
extern s32 psys_clip_top;
extern s32 psys_clip_bot;
extern f32 psys_proj16pix_x;
extern f32 psys_proj16pix_y;
extern s32 preset_list_done;
extern s8 preset_list_done_init;
extern PSYSPRESETDEF psyspreset_list[8];
extern f32 dbg_fw_rate;
extern f32 dbg_fw_power;
extern s32 dbg_fw_count;
extern s32 dbg_fw_color0;
extern s32 dbg_fw_color1;
extern s32 dbg_fw_color2;
extern f32 dbg_fw_scale0;
extern f32 dbg_fw_scale1;
extern f32 dbg_fw_scale2;
extern f32 dbg_flame_f2;
extern f32 dbg_flame_f3;
extern f32 psys_projpix_y;
extern f32 psys_projpix_x;
extern f32 psys_proj_bot;
extern f32 psys_proj_top;
extern f32 psys_proj_right;
extern f32 psys_proj_left;
extern s8 debug_node_cnt_init;
extern s32 debug_node_cnt;
extern s8 presetting_init;
extern s32 presetting;
extern s8 slow_mode_init;
extern s32 slow_mode;
extern s8 psys_last_ticks_init;
extern s32 psys_last_ticks;
extern s32 DiagMenuSaveThePsysNode;
extern s32 MBdebugTask;
extern s32 debug_node_pushed;
extern s32 MBdebugFlag;
extern s32 psys_num_rendered;

void initPresetList(void);
s32 MBDrawPsys(mbnode* node, void* mtx);
void DrawPsysSub(f32 *pos, u32 color, s32 texidx, s32 texw, s32 texh, f32 width);
void getPPosSpeedGrav(Psys *psys, f32 *newvec, f32 *idir, f32 *ipos, f32 age);
void getPPosSpeed(Psys *psys, f32 *newvec, f32 *idir, f32 *ipos, f32 age);
void getPPosGrav(Psys *psys, f32 *newvec, f32 *idir, f32 *ipos, f32 age);
void getPPosLinear(Psys *psys, f32 *newvec, f32 *idir, f32 *ipos, f32 age);
s32 getNewPosSingle2(void);
s32 getNewDirSingle2(void);
void getOrthoVecs(f32 *o1, f32 *o2, f32 *dir);
void getCurrentDir(Psys *psys, f32 *mmtx, f32 *newdir);
f32 getSinCos(f32 *cos_ptr, f32 as);
s32 MBDrawPsysTest(struct mbnode *node, s32 mat);
s32 MBTraversePsys(struct mbnode *node, s32 mtx);
void setupParms(Psys *psys);
s32 MBPsysSetDebugNode(u32 node, s32 clear);
struct mbnode *MBNewWorldPsys(s32 mtx, void *parent, struct WORLDPSYS *wpsys, s32 dynamic, char *name, f32 *e_dir);
void setWorldParms(mbnode *node, Psys *psys, struct WORLDPSYS *wpsys, f32 *e_dir);
mbnode *MBPsysFlame(s32 mtx, s32 parent, f32 *direction, f32 duration, f32 radius, f32 length);
mbnode *MBPsysFirework(s32 mtx, s32 parent, f32 radius, f32 delay, s32 count, s32 color0, s32 color1, s32 color2, f32 width0, f32 width1, f32 width2);
mbnode *MBNewPsysDescrip(s32 mtx, u32 parent, s32 flags, void *descr);
mbnode *MBNewPsysDefault(void *mtx, void *parent, s32 flags, s32 dynamic);
void *allocPsys(s32 world);
void MBPsysSetPTex(struct mbnode *node, u32 mbidx);
void MBPsysScalePParm(struct mbnode *node, s32 parm, f32 scale);
void MBPsysSetPParm(struct mbnode *node, int parm, float a, float b, float c, float d);
void MBPsysSetEAngle(struct mbnode *node, f32 a);
void setAngle(Psys *psys, f32 a);
void MBPsysSetPSpeed(struct mbnode *node, f32 p_speed);
void MBPsysSetERate4(struct mbnode *node, f32 a, f32 b, f32 c, f32 d);
void MBPsysSetETime(struct mbnode *node, f32 e_life, f32 e_fade);
void MBPsysSetPTime(struct mbnode *node, f32 p_life, f32 p_fade);
void MBPsysStartFrame(void);
void MBRemovePsys(u8 *node);
void **listFindHandle(void *psys, void *plist);
void freePsys(Psys *psys);
void *allocPsysMem(s32 size, s32 id);
void freePsysMem(void *ptr);
void MBInitPsys(void);

#ifdef __cplusplus
}
#endif

#endif
