#include "common.h"
#include "game/mb/mb_particle.h"
#include "game/ps2/mathfunc.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/mb/mb_camera.h"
#include "game/mb/mb_main.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"

/*
 * mb_particle.c - MB particle systems (Xbox MB_PARTICLE.OBJ), .text
 * 0x800CBC4C..0x800D190C.
 *
 * A particle system ("psys") is a 0x130-byte Psys at mbnode->data.psys
 * (mbnode + 0x70). MBInitPsys sets up a 120000-byte block pool
 * (allocPsysMem / freePsysMem), a global direction list (psi.maxEntries
 * vec3s, default 1023) with its use counts, and checksums the preset table
 * (initPresetList).
 *
 * Creation: MBNewPsysDefault, MBNewWorldPsys and MBNewPsysDescrip build a scene
 * node through createPsysNode -> allocPsys; MBNewWorldPsys applies a WORLDPSYS
 * record (setWorldParms), MBNewPsysDescrip a PsysDescrip. The MBPsysSet*
 * setters refuse changes once e_phase > 1. MBPsysStartFrame advances the
 * psys clock, frees the remove queue and starts a pending debug descriptor.
 *
 * Per frame MBDrawPsys runs the emitter phase machine (e_phase @ 0x37), sets
 * up the generators on its first frame (setupParms, setupNewPMode),
 * spawns particles through pos_func / dir_func, places live ones with
 * ppos_func and draws each with DrawPsysSub (one GX quad). MBDrawPsysTest is
 * the visibility test.
 *
 * Symbol names vs behaviour: see the note at the top of mb_particle.h.
 */
#include "types.h"
#include "types.h"
#include "game/mb/mb_particle.h"
#include "game/mbobject.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pbutils.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_window.h"
#include "game/pb/pb_objregs.h"
#include "game/game/clock.h"
#include "game/pbwindow.h"
#include "game/mb/mb_struct.h"
#include "game/g3d/g3dMath3D.h"



/* --- declarations from other units --- */
void* memset(void* p, int c, u32 n);
void  GXBegin(s32 prim, s32 fmt, s32 count);

/* Module .bss, in address order: descr1 (PS2 mb_particle.c static, 0xE8 =
 * PSYSDESCRIP, between `list` and psd in the PS2 .bss; no GC code reads it;
 * MBPsysSetDebugNode uses its address as the base for debug_node_list, at
 * +0x108), psd (0x20 bytes; MBInitPsys clears the word at
 * +0x14; symbols.txt sizes psd 0x1B0 because it includes debug_node_list), and
 * MBPsysSetDebugNode's 100-entry node stack (Xbox: its static `list`). */
static u8 descr1[0xE8];
static u8 psd[0x20];
static void *debug_node_list[100];

/* Xbox PSPARMSCALE: clamp range per PSYSPPARMS index (blue/green/red/intensity/width), psi+0x9C. */
typedef struct PsysRange {
    f32 scale; /* setter input scale (255 for colours)           */
    f32 min;
    f32 max;
    f32 init;  /* Xbox deflt: initial p_parms value (allocPsys)   */
} PsysRange;

typedef struct PsysModuleGlobals { /* Xbox PSYSINFO (0x9C) followed by ranges[5] */
    /* 0x00 */ s32 active;
    /* 0x04 */ Psys* list;
    /* 0x08 */ s32 removed;
    /* 0x0C */ Psys* removeQueue;
    /* 0x10 */ s32 idCounter;
    /* 0x14 */ s32 frame;
    /* 0x18 */ f32 frameFrac;
    /* 0x1C */ MBRomTexture* defaultTexA;
    /* 0x20 */ MBRomTexture* defaultTexXp;
    /* 0x24 */ PsysMemPool pool;
    /* 0x48 */ s32 maxEntries;
    /* 0x4C */ void* directionEntries;
    /* 0x50 */ void* positionUsage;
    /* 0x54 */ s16 dirSlot;
    /* 0x56 */ s16 posSlot;
    /* 0x58 */ s32 disabled;
    /* 0x5C */ s32 pad5C[2];
    /* 0x64 */ void* ddebug;      /* descriptor to start next frame       */
    /* 0x68 */ void* ndebug;      /* its parent node                      */
    /* 0x6C */ mbnode* debug_node; /* the node started from it            */
    /* 0x70 */ s32 pad70;
    /* 0x74 */ s32 wait[10];
    /* 0x9C */ PsysRange ranges[5];
} PsysModuleGlobals;

typedef struct PsysPresetRecord {
    u32 id;
    u32 payload[76];
    u32 checksum;
} PsysPresetRecord;
typedef struct PsysPresetBlock {
    PsysPresetRecord rec[9];
    PsysDescrip firework; /* scratch descriptors, see MBPsysFirework and MBPsysFlame */
    PsysDescrip flame;
    u32 rest[32];
} PsysPresetBlock;
/* The module's .data as the original addresses it from psyspreset_list: three consecutive
 * variables, for the functions that reach psi and preset_list from that base. */
typedef struct PsysDataView {
    /* 0x000 */ PSYSPRESETDEF psyspreset_list[8];
    /* 0x040 */ PsysModuleGlobals psi;
    /* 0x12C */ PsysPresetBlock presets; /* preset_list (Xbox WORLDPSYS[9], 0xAF8) and the firework/flame `descr` statics */
} PsysDataView;


/* Definitions in the order that gives the original layout; the .sbss
 * variables land in reverse definition order. */
PSYSPRESETDEF psyspreset_list[8] = {
    {0, "FIREWORK"}, {1, "CANNON"}, {2, "SPRAY"}, {3, "SMOKE"},
    {4, "FIREWORKG"}, {5, "CANNONG"}, {6, "SPRAYG"}, {7, "SMOKEG"},
};

/* No code references these, but they are in .rodata at 0x80116D88 (after
 * "FIREWORKG"): three debug labels and two float tables. */
static const char sMidIdxLabel[] = "<--- mid_idx";
static const char sFadIdxLabel[] = "<--- fad_idx";
static const char sEndIdxLabel[] = "<--- end_idx";
static const f32 sQuadTexCoords[8] = { 0.0f, 0.0f, 16.0f, 0.0f, 16.0f, 16.0f, 0.0f, 16.0f };
static const f32 sQuadCorners[8] = { -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f };

PsysModuleGlobals psi = {
    0, 0, 0, 0, 0, 0, 0.0f, 0, 0, {0}, 0, 0, 0, -1, -1, 0, {0}, 0, 0, 0, 0, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3},
    {{255.0f, 0.0f, 255.0f, 255.0f}, {255.0f, 0.0f, 255.0f, 255.0f}, {255.0f, 0.0f, 255.0f, 255.0f},
     {255.0f, 0.0f, 255.0f, 255.0f}, {450.0f, 1.0f, 100000.0f, 225.0f}},
};

PsysPresetBlock preset_list = {
    {
        { 0x00000100,
          {
            0x00000000, 0x00000800, 0x00000800, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3ECCCCCD, 0x3ECCCCCD, 0x00000000, 0x00000000, 0x43B40000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x42C80000, 0x42C80000, 0x42C80000,
            0x42C80000, 0x00000000, 0x00000000, 0x00000000, 0x41200000, 0xFFFF0000, 0xFF0000FF, 0xFF0000FF,
            0x000000FF, 0x3DCCCCCD, 0x3F800000, 0x3F800000, 0x3DCCCCCD, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00010000, 0x00000800, 0x00000800, 0x00072670, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x41200000, 0x40A00000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x3F800000,
            0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x41700000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00020000, 0x00000800, 0x00000800, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3ECCCCCD, 0x3E99999A, 0x00000000, 0x00000000, 0x41A00000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x42700000, 0x42700000, 0x42700000,
            0x42700000, 0x00000000, 0x00000000, 0x00000000, 0x41700000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0x00FFFFFF, 0x3E99999A, 0x3E99999A, 0x3E99999A, 0x3E99999A, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00030000, 0x00000800, 0x00000800, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3F800000, 0x40A00000, 0x00000000, 0x00000000, 0x42200000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x40E00000, 0x40E00000, 0x40E00000,
            0x40E00000, 0x00000000, 0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0x00FFFFFF, 0x3F800000, 0x40400000, 0x40400000, 0x40E00000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00040000, 0x00000808, 0x00000808, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3ECCCCCD, 0x3ECCCCCD, 0x00000000, 0x00000000, 0x43B40000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x42C80000, 0x42C80000, 0x42C80000,
            0x42C80000, 0x00000000, 0x00000000, 0x00000000, 0x41200000, 0xFFFF0000, 0xFF0000FF, 0xFF0000FF,
            0x000000FF, 0x3DCCCCCD, 0x3F800000, 0x3F800000, 0x3DCCCCCD, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00050000, 0x00000808, 0x00000808, 0x00072670, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x41200000, 0x40A00000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x3F800000,
            0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x42340000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00060000, 0x00000808, 0x00000808, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000, 0x41A00000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x42700000, 0x42700000, 0x42700000,
            0x42700000, 0x00000000, 0x00000000, 0x00000000, 0x41F00000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0x3E99999A, 0x3E99999A, 0x3E99999A, 0x3E99999A, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00070000, 0x00000808, 0x00000808, 0x00072A70, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3F800000, 0x40A00000, 0x00000000, 0x00000000, 0x43B40000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x40E00000, 0x40E00000, 0x40E00000,
            0x40E00000, 0x00000000, 0xBDCCCCCD, 0x00000000, 0x40400000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0x3F800000, 0x40400000, 0x40400000, 0x40E00000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0xFFFF0000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
    },
    {
        0x3E8, /* pversion */
        0, /* dynamic */
        1, /* oneshot */
        0, /* forever */
        1, /* gravity */
        1, /* drag */
        0, /* notex_rgb */
        0, /* notex_a */
        1, /* fbadd */
        0, /* fbmul */
        1, /* sort */
        0, /* nozcompare */
        1, /* nozwrite */
        { 0 }, /* reserved */
        0x185241, /* fields_used */
        100, /* max_particles */
        0, /* max_directions */
        0, /* max_positions */
        NULL, /* parent */
        0, /* preset_idx */
        { 0.0f, 0.0f }, /* e_lifefade */
        { 1.0f, 0.25f }, /* p_lifefade */
        { 0.0f, 0.0f, 0.0f }, /* e_pos */
        { 0.0f, 0.0f, 0.0f }, /* e_dir */
        360.0f, /* e_angle */
        { 0.0f, 0.0f, 0.0f }, /* e_vol */
        { 0.0f, 0.0f, 0.0f, 0.0f }, /* e_rate */
        0.0f, /* e_rate_rand */
        0.03f, /* p_gravity */
        0.0f, /* p_drag */
        0.0f, /* p_speed */
        "particle_xp", /* p_texname1 */
        NULL, /* p_texname2 */
        0, /* p_texidx */
        NULL, /* p_romtex */
        { 0, 0, 0, 0 }, /* p_rgba */
        { 0.0f, 0.0f, 0.0f, 0.0f }, /* p_width */
    },
    {
        0x3E8, /* pversion */
        0, /* dynamic */
        0, /* oneshot */
        0, /* forever */
        0, /* gravity */
        0, /* drag */
        1, /* notex_rgb */
        1, /* notex_a */
        1, /* fbadd */
        0, /* fbmul */
        1, /* sort */
        0, /* nozcompare */
        1, /* nozwrite */
        { 0 }, /* reserved */
        0x185F60, /* fields_used */
        0, /* max_particles */
        0, /* max_directions */
        0, /* max_positions */
        NULL, /* parent */
        0, /* preset_idx */
        { 10.0f, 1.0f }, /* e_lifefade */
        { 0.3f, 0.15f }, /* p_lifefade */
        { 0.0f, 0.0f, 0.0f }, /* e_pos */
        { 0.0f, -1.0f, 0.0f }, /* e_dir */
        0.0f, /* e_angle */
        { 0.13f, 0.13f, 0.13f }, /* e_vol */
        { 200.0f, 200.0f, 200.0f, 0.0f }, /* e_rate */
        0.0f, /* e_rate_rand */
        0.0f, /* p_gravity */
        0.0f, /* p_drag */
        5.0f, /* p_speed */
        { 0 }, /* p_texname1 */
        NULL, /* p_texname2 */
        0, /* p_texidx */
        NULL, /* p_romtex */
        { 0xFFFF2020, 0xFFF0F00F, 0xFFF0F00F, 0xFF000000 }, /* p_rgba */
        { 0.01f, 0.05f, 0.05f, 0.01f }, /* p_width */
    },
    {
        0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000, 0x00010000,
        0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000, 0x00010000,
        0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000, 0x00010000,
        0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000, 0x00010000,
    },
};

f32 dbg_fw_rate = 2.0f;
f32 dbg_fw_power = 3.0f;
s32 dbg_fw_count = 0xFF;
s32 dbg_fw_color0 = (s32)0xFFFF0000;
s32 dbg_fw_color1 = (s32)0xFF0000FF;
s32 dbg_fw_color2 = (s32)0xFF000000;
f32 dbg_fw_scale0 = 0.01f;
f32 dbg_fw_scale1 = 0.5f;
f32 dbg_fw_scale2 = 0.1f;
f32 dbg_flame_f2 = 0.28f;
f32 dbg_flame_f3 = 2.0f;

f32 psys_proj16pix_y;
f32 psys_proj16pix_x;
f32 psys_projpix_y; /* min quad height */
f32 psys_projpix_x; /* min quad width */
f32 psys_proj_bot; /* screen cull max y */
f32 psys_proj_top; /* screen cull min y */
f32 psys_proj_right; /* screen cull max x */
f32 psys_proj_left; /* screen cull min x (Xbox: psys_proj_* float, psys_clip_* int) */
s32 psys_clip_bot;
s32 psys_clip_top;
s32 psys_clip_right;
s32 psys_clip_left;
s8 debug_node_cnt_init;
s32 debug_node_cnt;
s8 presetting_init;
s32 presetting;
s8 slow_mode_init;
s32 slow_mode;
/* PS2 MBPsysStartFrame function statics last_ticks/slow_mode; psys_ prefix: the global
 * last_ticks is Xbox CLOCK's. */
s8 psys_last_ticks_init;
s32 psys_last_ticks;
s32 DiagMenuSaveThePsysNode;
s32 MBdebugTask;
s8 preset_list_done_init;
s32 preset_list_done;
s32 debug_node_pushed;
s32 MBdebugFlag;
s32 psys_num_rendered; /* quads drawn this frame */


/* --- forward declarations (most are local functions in the Xbox map) --- */
void DrawPsysSub(f32* pos, u32 color, s32 texidx, s32 texw, s32 texh, f32 width);
void getOrthoVecs(f32* o1, f32* o2, f32* dir);
void getCurrentDir(Psys* psys, f32* mmtx, f32* newdir);
f32 getSinCos(f32* cos_ptr, f32 as);
static void setupNewPMode(Psys* psys);
void setupParms(Psys* psys);
void setWorldParms(mbnode* node, Psys* psys, PsysDescrip* wpsys, f32* e_dir);
void* allocPsys(s32 flag);
void** listFindHandle(void* psys, void* plist);
void freePsys(Psys* psys);
void* allocPsysMem(s32 size, s32 id);
void freePsysMem(void* blk);
void initPresetList(void);
void setAngle(Psys* psys, f32 a);


void* createPsysNode();  /* 4 params; two callers pass only three */
mbnode* MBNewPsysDescrip(s32 mtx, u32 parent, s32 flags, void* descr);
mbnode* MBPsysFirework(s32 mtx, s32 parent, f32 radius, f32 delay, s32 count, s32 color0, s32 color1, s32 color2,
                         f32 width0, f32 width1, f32 width2);
mbnode* MBPsysFlame(s32 mtx, s32 parent, f32* direction, f32 duration, f32 radius, f32 length);

typedef struct PsysModelHeader {
    /* 0x00 */ u8 _pad00[0x58];
    /* 0x58 */ MBRomTexture *romtexs;
} PsysModelHeader;

typedef struct PsysList {
    s32 cnt;
    Psys* list;
} PsysList;

static inline void psysListAdd(PsysList* l, Psys* p) {
    l->cnt++;
    p->next = l->list;
    l->list = p;
}


/* Per-frame emitter phase machine (e_phase 0 delay .. 8 removed) and draw
 * pass: spawn particles through pos_func/dir_func, place each live one with
 * ppos_func and draw it with DrawPsysSub. */
s32 MBDrawPsys(mbnode* node, void* mtx) {
    PsysDataView* pi = (PsysDataView*)psyspreset_list;
    Psys* p = node->data.psys;
    f32 rate = 1000.0f;
    u32 dt;
    u32 age;
    f32 agef;
    u16* ringbase;
    u16* ringend;
    u16* oldest;
    u16* emitStart;
    u16* cursor;
    u16* stop;
    u32 agemask;
    s32 age_bits, dir_bits, shiftDA;
    s32 plsum;
    s32 over;
    PsysPParm* list;
    u32 color[2]; /* [0]: packed RGBA, [1]: mask of the channels animated per particle */
    u8 pad[4];
    f32 pos[4];
    PsysPParm slots[5];
    PsysPPosFunc ppfn;
    s32 texw;
    s32 texh;
    f32 budget;
    u16 dmask;
    PsysModuleGlobals* blk;

    pi->psi.dirSlot = -1;
    blk = &pi->psi;
    pi->psi.posSlot = -1;
    list = NULL;
    dt = pi->psi.frame - p->e_last_time;
    if (dt > 15) {
        dt = 1;
    }
    age = p->e_age + dt;
    agef = (f32)age;
    p->e_last_time = blk->frame;

    switch (p->e_phase) {
    case 0:
    {
        u32 d = p->e_delay;
        if (d != 0) {
            if (age <= d) {
                p->e_age = age;
                return 0;
            }
            age -= d;
            dt = age;
        }
        p->e_phase = 1;
    }
    case 1:
        setupParms(p);
        setupNewPMode(p);
        p->p_oldest_ptr = NULL;
        p->p_oldest_age = 0;
        p->p_newest_age = 0;
        p->p_newest_ptr = (u16*)((u8*)p->p_lst + p->p_max * 2 - 2);
        p->p_save_cnt = 0.0f;
        p->nearest_z = 30.0f;
        if (p->p_lst == NULL) {
            {
                PsysList* al = (PsysList*)&pi->psi.active;
                Psys** h = (Psys**)listFindHandle(p, al);
                ((PsysList*)&pi->psi.active)->cnt--;
                *h = p->next;
                p->next = NULL;
            }
            psysListAdd((PsysList*)&pi->psi.removed, p);
            p->flags |= 0x8000;
            p->e_phase = 8;
            p->e_phase = 8;
            return 0;
        }
        if (dt == 0) {
            dt = 1;
            age += 1;
            agef += 1.0f;
        }
        p->e_phase = 2;
        if (p->flags & 1) {
            rate = 100000.0f;
            dt = 1;
            p->e_phase = 6;
            age = 1;
            goto phaseD;
        }
        if ((p->flags & 2) && p->e_life == 0xFFFF) {
            p->e_phase = 4;
    case 4:
            rate = p->e_rate.o.life_start;
            goto phaseD;
        }
    case 2:
        if (age <= p->e_life) {
            rate = p->e_rate.o.life_slope * agef + p->e_rate.o.life_start;
            goto phaseD;
        }
        if ((p->flags & 2) && p->e_fade == 0xFFFF) {
            p->e_phase = 5;
    case 5:
            rate = p->e_rate.o.fade_start;
            goto phaseD;
        }
        p->e_phase = 3;
    case 3:
        if (age <= (u32)p->e_life + p->e_fade) {
            rate = p->e_rate.o.fade_slope * agef + p->e_rate.o.fade_start;
            goto phaseD;
        }
        if (p->flags & 2) {
            p->e_phase = 2;
            age = 0;
            rate = p->e_rate.o.life_start;
            goto phaseD;
        }
        p->e_phase = 6;
    case 6:
        p->p_save_cnt = rate = 0.0f;
        if (p->p_oldest_ptr == NULL) {
    case 7:
        {
            {
                PsysList* al = (PsysList*)&pi->psi.active;
                Psys** h = (Psys**)listFindHandle(p, al);
                ((PsysList*)&pi->psi.active)->cnt--;
                *h = p->next;
                p->next = NULL;
            }
            psysListAdd((PsysList*)&pi->psi.removed, p);
            p->flags |= 0x8000;
            p->e_phase = 8;
            p->e_phase = 8;
        }
    case 8:
            return 0;
        }
        break;
    }
phaseD:
    if (p->e_isvis == 0 || (node->flags & 0x200000)) {
        rate = 0.0f;
    }
    p->e_age = age;
    ringbase = p->p_lst;
    ringend = ringbase + p->p_max;
    if (rate > 0.0f) {
        f32 rr = p->e_rate_rand;
        if (rr > 0.0f) {
            f32 r = (f32)(pbRand() & 0x7FFF);
            rate = (f32)(rate * (rr * (6.103701895199438e-05 * r - 1.0) + 1.0));
        }
    }
    {
        u32 nfl = node->flags;
        u32 m;
        if (p->p_tex != NULL) {
            pbBlitSetTexture(p->p_texidx);
            texw = p->p_tex->width;
            texh = p->p_tex->height;
        } else {
            texw = 16;
            texh = 16;
        }
        m = 0;
        if (p->flags & 0x20) {
            m |= 0x100000;
        } else if (p->flags & 0x10) {
            m |= 0x200000;
        }
        pbBlitSetDrawRegs(m, nfl, 0);
    }
    {
    u16 entry;
    u16* newest;
    age_bits = p->age_bits;
    newest = p->p_newest_ptr;
    oldest = p->p_oldest_ptr;
    dir_bits = p->dir_bits;
    agemask = (1 << age_bits) - 1;
    shiftDA = dir_bits + age_bits;
    plsum = (u32)p->p_life + p->p_fade;
    over = (s32)(dt + p->p_oldest_age) - plsum;
    dmask = (1 << dir_bits) - 1;
    if (over >= 0 && oldest != NULL) {
        entry = *oldest;
        stop = (newest >= oldest) ? newest : ringend - 1;
        do {
            if (p->pos_use_lst != NULL) {
                p->pos_use_lst[(s32)entry >> shiftDA] -= 1;
            }
            if (p->dir_use_lst != NULL) {
                p->dir_use_lst[dmask & ((s32)entry >> age_bits)] -= 1;
            }
            if (oldest == stop) {
                if (oldest == newest) {
                    newest = ringend - 1;
                    oldest = NULL;
                    break;
                }
                oldest = ringbase - 1;
                stop = newest;
            }
            oldest += 1;
            entry = *oldest;
            over -= entry & (agemask & 0xFFFF);
        } while (over >= 0);
        if (oldest != NULL) {
            p->pos_last = (s32)entry >> shiftDA;
            p->dir_last = dmask & ((s32)entry >> age_bits);
        } else {
            p->pos_last = 0xFFFF;
            p->dir_last = 0xFFFF;
        }
    }
    p->p_oldest_age = plsum + over;
    budget = rate * (f32)dt + p->p_save_cnt;
    stop = (oldest > newest) ? oldest : ringend;
    cursor = emitStart = (newest == ringend - 1) ? ringbase : newest + 1;
    if (cursor == oldest) {
        p->p_save_cnt = 0.0f;
        p->p_newest_age = p->p_newest_age + dt;
    } else {
        f32 startBudget = budget;
        u16 am16;
        f32 zero = 0.0f;
        while (budget > zero) {
            s32 posIdx;
            s32 dirIdx;
            if ((posIdx = ((s32(*)(Psys*,void*,s32))p->pos_func)(p, mtx, 0)) < 0) {
                break;
            }
            dirIdx = ((s32(*)(Psys*,void*,s32))p->dir_func)(p, mtx, 0);
            if (dirIdx < 0) {
                if (p->pos_use_lst != NULL) {
                    p->pos_use_lst[dirIdx] -= 1;
                }
                break;
            }
            budget = (f32)(budget - 1.0);
            *cursor = (posIdx << shiftDA) | (dirIdx << age_bits);
            cursor += 1;
            if (cursor == stop) {
                if (cursor != ringend) {
                    break;
                }
                if (oldest == NULL) {
                    oldest = emitStart;
                }
                if (oldest == ringbase) {
                    break;
                }
                cursor = ringbase;
                stop = oldest;
            }
        }
        p->p_save_cnt = (budget > 0.0f) ? 0.0f : budget;
        if (budget == startBudget) {
            p->p_newest_age = p->p_newest_age + dt;
        } else {
            u16* last;
            u16* limit;
            s32 filled;
            f32 acc;
            if (oldest == NULL) {
                oldest = emitStart;
            }
            p->p_newest_ptr = (cursor == ringbase) ? ringend - 1 : cursor - 1;
            acc = rate;
            last = cursor;
            filled = 0;
            if (emitStart < last) { limit = emitStart; } else { limit = ringbase - 1; }
            am16 = agemask;
            while (1) {
                cursor -= 1;
                acc = acc - 1.0f;
                if (cursor == limit) {
                    if (cursor == emitStart) {
                        break;
                    }
                    cursor = ringend - 1;
                    limit = emitStart;
                    if (cursor == emitStart) {
                        break;
                    }
                }
                if (acc <= 0.0f) {
                    s32 n = 0;
                    do {
                        acc = acc + rate;
                        n += 1;
                        filled += 1;
                    } while (acc <= 0.0f && n != (s32)am16);
                    *cursor = *cursor | n;
                }
            }
            if (oldest == emitStart) {
                p->p_oldest_age = filled;
                p->p_newest_age = 0;
            } else {
                s32 carry;
                u32 e;
                carry = p->p_newest_age;
                p->p_newest_age = 0;
                carry = (carry + dt) - filled;
                e = *cursor;
                limit = (last > cursor) ? last : ringend;
                if (carry > (s32)am16) {
                    do {
                        *cursor = e | am16;
                        cursor += 1;
                        if (cursor == limit) {
                            if (cursor == last) {
                                e = 0;
                                carry = *cursor & am16;
                                p->p_newest_age = carry;
                                break;
                            }
                            limit = last;
                            cursor = ringbase;
                        }
                        e = *cursor;
                        carry = carry + ((e & am16) - am16);
                    } while (carry > (s32)am16);
                    e = e & ~am16;
                }
                *cursor = e | carry;
            }
        }
    }
    }
    p->p_oldest_ptr = oldest;
    {
        u16* newest;
        u16* prevOld = oldest - 1;
        PsysPParm* sl;
        f32 page;
        f32 plf = (f32)(u32)p->p_life;
        u32 e8;
        u16* wrapStop;
        color[0] = 0xFFFFFFFF;
        color[1] = 0;
        page = (f32)(u32)p->p_newest_age;
        cursor = newest = p->p_newest_ptr;
        if (oldest <= newest) {
            wrapStop = prevOld;
        } else {
            wrapStop = ringbase - 1;
        }
        e8 = *cursor;
        if (page < plf) {
            PsysParm* src;
            sl = &slots[4];
            src = &p->p_parms[4];
            list = NULL;
            do {
                if (src->k.life_anim == 0) {
                    sl->value = src->k.life_value;
                } else {
                    sl->start = src->o.life_start;
                    sl->slope = src->o.life_slope;
                    sl->next = list;
                    list = sl;
                    if (sl <= &slots[3]) {
                        color[1] = color[1] | (0xFF << (sl - slots) * 8);
                    }
                }
                src--;
            } while (sl-- != &slots[0]);
            color[0] = (s32)(p->p_parms[0].k.life_value) |
                    ((s32)(p->p_parms[1].k.life_value) << 8) |
                    ((s32)(p->p_parms[2].k.life_value) << 16) |
                    ((s32)(p->p_parms[3].k.life_value) << 24);
        }
        ppfn = p->ppos_func;
        {
            PBGLOBAL* g = pbg;
            PBGLOBAL_BLIT* w = g->blit_p;
            PBGLOBAL_BLIT** gp = &pbg->blit_p;
            psys_clip_left = w->screen_left - 256;
            psys_clip_right = (*gp)->screen_left +
                           (*gp)->screen_width + 256;
            psys_clip_top = (*gp)->screen_top - 256;
            psys_clip_bot = (*gp)->screen_top +
                           (*gp)->screen_height - 256;
            psys_proj16pix_x = 16.0f /
                           ((f32)((*gp)->screen_width) / 16.0f / 2.0f);
            psys_projpix_x = psys_proj16pix_x / 16.0f;
            psys_proj_left = -1.0f - psys_proj16pix_x;
            psys_proj_right = 1.0f + psys_proj16pix_x;
            psys_proj16pix_y = 16.0f /
                           ((f32)((*gp)->screen_height) / 16.0f / 2.0f);
            psys_projpix_y = psys_proj16pix_y / 16.0f;
            psys_proj_top = -1.0f - psys_proj16pix_y;
            psys_proj_bot = 1.0f + psys_proj16pix_y;
        }
        p->p_nactive = 0;
        if (oldest != NULL) {
            do {
                u32 ent = e8 & 0xFFFF;
                u32 di = dmask & ((s32)ent >> age_bits);
                s32 pIdx = (s32)ent >> shiftDA;
                if (page >= plf) {
                    PsysParm* src = &p->p_parms[4];
                    sl = &slots[4];
                    plf = 65536.0f;
                    color[1] = 0;
                    list = NULL;
                    do {
                        if (src->k.fade_anim == 0) {
                            sl->value = src->k.fade_value;
                        } else {
                            sl->start = src->o.fade_start;
                            sl->slope = src->o.fade_slope;
                            sl->next = list;
                            list = sl;
                            if (sl <= &slots[3]) {
                                color[1] = color[1] | (0xFF << (sl - slots) * 8);
                            }
                        }
                        src--;
                    } while (sl-- != &slots[0]);
                    color[0] = (s32)(p->p_parms[0].k.fade_value) |
                            ((s32)(p->p_parms[1].k.fade_value) << 8) |
                            ((s32)(p->p_parms[2].k.fade_value) << 16) |
                            ((s32)(p->p_parms[3].k.fade_value) << 24);
                }
                { f32* dd = p->init_dir_lst[di]; f32* pp = p->init_pos_lst[pIdx]; ppfn(p, pos, dd, pp, page); }
                pos[3] = 1.0f;
                SetMultiPassTextureParams(0);
                SetVertexFormat(2);
                SetCullMode(0);
                SetPerspectiveMode(1);
                SetViewportHeight(gVpScaleY);
                {
                    sl = list;
                    if (color[1] != 0) {
                        color[0] = color[0] & ~color[1];
                        while (sl != NULL && sl <= &slots[3]) {
                            s32 v = (s32)(sl->slope * page + sl->start);
                            color[0] = color[0] | (v << (sl - slots) * 8);
                            sl = sl->next;
                        }
                    }
                    for (; sl != NULL; sl = sl->next) {
                        sl->value = sl->slope * page + sl->start;
                    }
                }
                {
                    f32 sz = slots[4].value /
                                pi->psi.ranges[4].scale;
                    sz = sz * node->scale[1];
                    p->p_nactive = p->p_nactive + 1;
                    DrawPsysSub(pos, color[0], p->p_texidx, texw, texh, sz);
                }
                cursor -= 1;
                if (cursor == wrapStop) {
                    if (cursor == prevOld) {
                        break;
                    }
                    cursor = ringend - 1;
                    wrapStop = prevOld;
                }
                e8 = *cursor;
                page = page + (f32)(s32)(ent & (agemask & 0xFFFF));
            } while (1);
        }
    }
    return 0;
}


/* Xbox WORLDPSYS (0x138): a particle-system record from the game data
 * (world.c hands one per world object to MBNewWorldPsys). setWorldParms
 * applies one to a live psys, walking `enables` (WORLDPSYS_EN_*);
 * preset_list.rec[] holds nine of them. */
typedef struct WorldPsys { /* Id=3284 */
    /* 0x00 */ u32 version;
    /* 0x04 */ s16 preset;
    /* 0x06 */ s8 id;
    /* 0x07 */ s8 dummy;
    /* 0x08 */ u32 flags;
    /* 0x0C */ u32 flag_enables;
    /* 0x10 */ u32 enables;      /* WORLDPSYS_EN_* field-present mask      */
    /* 0x14 */ s32 maxp;
    /* 0x18 */ s32 maxdir;
    /* 0x1C */ s32 maxpos;
    /* 0x20 */ f32 e_lifefade[2];
    /* 0x28 */ f32 p_lifefade[2];
    /* 0x30 */ u32 reserved1;
    /* 0x34 */ u32 reserved2;
    /* 0x38 */ f32 e_angle;
    /* 0x3C */ s32 p_texcnt;
    /* 0x40 */ char p_texname[32];
    /* 0x60 */ f32 e_dir[3];
    /* 0x6C */ f32 e_vol[3];
    /* 0x78 */ f32 e_rate[4];
    /* 0x88 */ f32 e_rate_rand;
    /* 0x8C */ f32 p_gravity;
    /* 0x90 */ f32 p_drag;
    /* 0x94 */ f32 p_speed;
    /* 0x98 */ u32 p_rgba[4];    /* packed per-key RGBA colour envelope    */
    /* 0xA8 */ f32 p_width[4];
    /* 0xB8 */ f32 e_delay;
    /* 0xBC */ u32 p_reserved1b;
    /* 0xC0 */ u32 p_reserved1c;
    /* 0xC4 */ u32 p_reserved1d;
    /* 0xC8 */ u32 p_reserved2[4];
    /* 0xD8 */ u32 p_reserved3[4];
    /* 0xE8 */ u32 p_reserved4[4];
    /* 0xF8 */ u32 p_reserved5[4];
    /* 0x108 */ u32 p_reserved6[4];
    /* 0x118 */ u32 p_reserved7[4];
    /* 0x128 */ u32 p_reserved8a;
    /* 0x12C */ u32 p_reserved8b;
    /* 0x130 */ u32 p_reserved8c;
    /* 0x134 */ u32 checksum;
} WorldPsys; /* 0x138 */


struct TexPageEnt {
    u32 f0;
    u8* obj;
    u32 f8;
    u32 fC;
};


typedef struct { u8 r, g, b, a; } GXColor;

typedef union {
    u8 u8;
    s32 s32;
    f32 f32;
} PPCWGPipe;

volatile PPCWGPipe GXWGFifo : 0xCC008000;

static inline void GXPosition3f32(f32 x, f32 y, f32 z) {
    GXWGFifo.f32 = x;
    GXWGFifo.f32 = y;
    GXWGFifo.f32 = z;
}

static inline void GXTexCoord2f32(f32 s, f32 t) {
    GXWGFifo.f32 = s;
    GXWGFifo.f32 = t;
}

static inline void VecScaleAdd(f32 *out, f32 *axis, f32 s, f32 *base) {
    out[0] = axis[0] * s + base[0];
    out[1] = axis[1] * s + base[1];
    out[2] = axis[2] * s + base[2];
}

void GXSetChanMatColor(s32, GXColor);

void DrawPsysSub(f32 *pos, u32 color, s32 texidx, s32 texw, s32 texh, f32 width) {
    unsigned int a;
    u8 red;
    u8 g;
    PBGLOBAL *mgr = pbg;
    f32 *cam = MboxWinPtr->worldcammat.mat;
    f32 p[4];
    f32 q[4];
    f32 xpos_cam1[4];
    f32 xpos_cam2[4];
    s16 sv;
    s16 tv;
    s32 TexWidth;
    s32 TexHeight;
    GXColor c;

    if (psys_num_rendered <= 0x800) {
        f32 ProjX1;
        f32 ProjY1;
        f32 ProjX2;
        f32 ProjY2;
        f32 TopV;
        f32 BottomV;
        f32 LeftU;
        f32 RightU;

        a = (color >> 24) & 0xFE;
        red = color >> 16;
        g = color >> 8;
        color &= 0xFF;
        if (a > 0xFF) {
            a = 0xFF;
        }
        c.r = red;
        c.g = g;
        c.b = color;
        c.a = a;
        GXSetChanMatColor(4, c);
        width *= 0.5;
        VecScaleAdd(p, cam, -width, pos);
        VecScaleAdd(p, cam + 4, -width, p);
        __as__4vec3FRC4vec3(q, p);
        sceSamp0MultVec(xpos_cam1, gCameraMtx, q);
        if (xpos_cam1[2] <= mgr->cwin_p->near_z || xpos_cam1[2] >= mgr->cwin_p->far_z) {
            return;
        }
        ProjX1 = xpos_cam1[0] * mgr->cwin_p->projection[0][0] / xpos_cam1[2];
        ProjY1 = xpos_cam1[1] * mgr->cwin_p->projection[1][1] / xpos_cam1[2];
        if (ProjX1 < psys_proj_left || ProjX1 >= psys_proj_right) {
            return;
        }
        if (ProjY1 < psys_proj_top || ProjY1 >= psys_proj_bot) {
            return;
        }
        VecScaleAdd(p, cam, width, pos);
        VecScaleAdd(p, cam + 4, width, p);
        __as__4vec3FRC4vec3(q, p);
        sceSamp0MultVec(xpos_cam2, gCameraMtx, q);
        ProjX2 = xpos_cam2[0] * mgr->cwin_p->projection[0][0] / xpos_cam2[2];
        ProjY2 = xpos_cam2[1] * mgr->cwin_p->projection[1][1] / xpos_cam2[2];
        if (ProjX2 < psys_proj_left || ProjX2 >= psys_proj_right) {
            return;
        }
        if (ProjY2 < psys_proj_top || ProjY2 >= psys_proj_bot) {
            return;
        }
        {
            f32 d = ProjX2 - ProjX1;
            if (d < 0.0f) {
                d = -d;
            }
            if (d < psys_projpix_x) {
                return;
            }
        }
        {
            f32 d = ProjY2 - ProjY1;
            if (d < 0.0f) {
                d = -d;
            }
            if (d < psys_projpix_y) {
                return;
            }
        }
        xpos_cam1[2] *= -1.0f;
        pbGetCurrentTextureDim(&TexWidth, &TexHeight);
        sv = 16.0 * texw + 0.5;
        tv = 16.0 * texh + 0.5;
        LeftU = 8.0f / TexWidth / 16.0f;
        RightU = (f32) (sv - 8) / TexWidth / 16.0f;
        TopV = 8.0f / TexHeight / 16.0f;
        BottomV = (f32) (tv - 8) / TexHeight / 16.0f;
        GXBegin(0x98, 0, 4); /* GX_TRIANGLESTRIP */
        GXPosition3f32(xpos_cam1[0], xpos_cam1[1], xpos_cam1[2]);
        GXTexCoord2f32(LeftU, TopV);
        GXPosition3f32(xpos_cam1[0], xpos_cam2[1], xpos_cam1[2]);
        GXTexCoord2f32(LeftU, BottomV);
        GXPosition3f32(xpos_cam2[0], xpos_cam1[1], xpos_cam1[2]);
        GXTexCoord2f32(RightU, TopV);
        GXPosition3f32(xpos_cam2[0], xpos_cam2[1], xpos_cam1[2]);
        GXTexCoord2f32(RightU, BottomV);
        psys_num_rendered++;
    }
}


void getPPosSpeedGrav(Psys *psys, f32 *newvec, f32 *idir, f32 *ipos, f32 age) {
    newvec[0] = (f32) ((age * (psys->p_speed * idir[0])) + ipos[0]);
    newvec[1] = (f32) ((age * ((psys->p_gravity * age) + (psys->p_speed * idir[1]))) + ipos[1]);
    newvec[2] = (f32) ((age * (psys->p_speed * idir[2])) + ipos[2]);
}

void getPPosSpeed(Psys *psys, f32 *newvec, f32 *idir, f32 *ipos, f32 age) {
    newvec[0] = (f32) ((age * (psys->p_speed * idir[0])) + ipos[0]);
    newvec[1] = (f32) ((age * (psys->p_speed * idir[1])) + ipos[1]);
    newvec[2] = (f32) ((age * (psys->p_speed * idir[2])) + ipos[2]);
}

void getPPosGrav(Psys *psys, f32 *newvec, f32 *idir, f32 *ipos, f32 age) {
    newvec[0] = (f32) ((idir[0] * age) + ipos[0]);
    newvec[1] = (f32) ((age * ((psys->p_gravity * age) + idir[1])) + ipos[1]);
    newvec[2] = (f32) ((idir[2] * age) + ipos[2]);
}

void getPPosLinear(Psys *psys, f32 *newvec, f32 *idir, f32 *ipos, f32 age) {
    newvec[0] = (f32) ((idir[0] * age) + ipos[0]);
    newvec[1] = (f32) ((idir[1] * age) + ipos[1]);
    newvec[2] = (f32) ((idir[2] * age) + ipos[2]);
}

typedef struct PsysVec3 {
    f32 x, y, z;
} PsysVec3;


static inline s32 Emitter_PopIndex(Psys* e) {
    s32 idx = e->pos_next;
    s32 end = e->pos_last;
    s32 count = e->pos_max;
    s32 ret;
    if (idx == end) {
        ret = -1;
    } else {
        if (idx == 0) {
            e->pos_next = count - 1;
        } else {
            e->pos_next = idx - 1;
        }
        ret = idx;
    }
    return ret;
}

static inline void Emitter_InitPoint(Psys* e, PsysVec3* p, f32 (*m)[4]) {
    f32 x, y, z;

    x = e->e_vol[0] * ((f32)(pbRand() & 0x7FFF) * (1.0 / 32767.0) - 0.5);
    y = e->e_vol[1] * ((f32)(pbRand() & 0x7FFF) * (1.0 / 32767.0) - 0.5);
    z = e->e_vol[2] * ((f32)(pbRand() & 0x7FFF) * (1.0 / 32767.0) - 0.5);
    p->x = x * m[0][0] + y * m[1][0] + z * m[2][0] + m[3][0];
    p->y = x * m[0][1] + y * m[1][1] + z * m[2][1] + m[3][1];
    p->z = x * m[0][2] + y * m[1][2] + z * m[2][2] + m[3][2];
}

static inline PsysVec3* Emitter_GetPoint(Psys* e, s32 idx) {
    return (PsysVec3*)e->init_pos_lst[idx];
}

s32 getNewPosRectShare(Psys* psys, f32 (*mmtx)[4]) {
    s32 idx;

    idx = Emitter_PopIndex(psys);
    if (idx < 0) {
        return idx;
    }
    Emitter_InitPoint(psys, Emitter_GetPoint(psys, idx), mmtx);
    return idx;
}


s32 getNewPosRectUnique(Psys *psys, f32 (*mmtx)[4]) {
    s32 count;
    s32 idx;
    u8 *used;
    s32 start;
    s32 c;
    f32 *p;
    f32 z, y, x;
    u8 pad[4];

    used = psys->pos_use_lst;
    count = psys->pos_max;
    idx = (1.0 / 32767.0) * (f32)count * (f32)(pbRand() & 0x7FFF);
    if (idx >= count) {
        idx = count - 1;
    }
    c = used[idx];
    if (c == 0xFF) {
        start = idx;
        do {
            if (idx-- == 0) {
                idx = count - 1;
            }
            if (idx == start) {
                idx = 0;
                goto done;
            }
            c = used[idx];
        } while (c == 0xFF);
    }
    used[idx] = c + 1;
done:
    if (idx < 0) {
        return idx;
    }
    if (psys->pos_use_lst[idx] > 1) {
        return idx;
    }
    p = psys->init_pos_lst[idx];
    x = psys->e_vol[0] * ((1.0 / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.5);
    y = psys->e_vol[1] * ((1.0 / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.5);
    z = psys->e_vol[2] * ((1.0 / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.5);
    p[0] = x * mmtx[0][0] + y * mmtx[1][0] + z * mmtx[2][0] + mmtx[3][0];
    p[1] = x * mmtx[0][1] + y * mmtx[1][1] + z * mmtx[2][1] + mmtx[3][1];
    p[2] = x * mmtx[0][2] + y * mmtx[1][2] + z * mmtx[2][2] + mmtx[3][2];
    return idx;
}


typedef struct {
    u8 pad0[0x30];
    f32 trans_x;
    f32 trans_y;
    f32 trans_z;
} PsysMtxTrans;

static inline s32 prevPosSlot(Psys *e) {
    s32 idx = e->pos_next;
    s32 start = e->pos_last;
    s32 count = e->pos_max;

    if (idx == start) {
        return -1;
    }
    if (idx == 0) {
        e->pos_next = count - 1;
    } else {
        e->pos_next = idx - 1;
    }
    return idx;
}

s32 getNewPosFrame(Psys *psys, PsysMtxTrans *mmtx) {
    PsysModuleGlobals *s = &psi;
    s32 idx;
    f32 *v;

    if (s->posSlot >= 0) {
        return s->posSlot;
    }
    idx = prevPosSlot(psys);
    if (idx < 0) {
        return idx;
    }
    v = psys->init_pos_lst[idx];
    v[0] = mmtx->trans_x;
    v[1] = mmtx->trans_y;
    v[2] = mmtx->trans_z;
    s->posSlot = idx;
    return idx;
}

s32 getNewPosSingle2(void) {
    return 0;
}

s32 getNewPosSingle1(Psys *psys, PsysMtxTrans *mmtx) {
    f32 *v;

    psys->pos_func = (PsysPosFunc)getNewPosSingle2;
    psys->flags &= ~8;
    v = psys->init_pos_lst[0];
    v[0] = mmtx->trans_x;
    v[1] = mmtx->trans_y;
    v[2] = mmtx->trans_z;
    return 0;
}

static inline s32 prevDirSlotCopy(Psys *e) {
    s32 count = e->dir_max;
    s32 idx = e->dir_next;

    if (idx == e->dir_last) {
        return -1;
    }
    if (idx == 0) {
        e->dir_next = count - 1;
    } else {
        e->dir_next = idx - 1;
    }
    return idx;
}

static inline PsysVec3 *dirSlotPoint(Psys *e, s32 idx) {
    return (PsysVec3 *)e->init_dir_lst[idx];
}


s32 getNewDirConeShare(Psys *psys, s32 mmtx) {
    s32 idx;
    f32 o1[3];
    f32 o2[3];
    f32 dir[3];
    f32 unused;
    f32 yaw_cos;
    f32 pitch_cos;
    PsysVec3 *p;
    f32 scale;
    f32 a;
    f32 pitch_sin;
    f32 yaw_sin;

    idx = prevDirSlotCopy(psys);
    if (idx < 0) {
        return idx;
    }
    getCurrentDir(psys, (f32 *)mmtx, dir);
    getOrthoVecs(o1, o2, dir);
    scale = psys->e_angle;
    p = dirSlotPoint(psys, idx);
    a = (1.0 / 32767.0) * scale * (f32)(pbRand() & 0x7FFF);
    pitch_sin = getSinCos(&pitch_cos, a);
    a = (3.1415927f / 32767.0) * (f32)(pbRand() & 0x7FFF);
    yaw_sin = getSinCos(&yaw_cos, a);
    if (pbRand() & 4) {
        yaw_sin = -yaw_sin;
    }
    yaw_sin *= pitch_sin;
    yaw_cos *= pitch_sin;
    p->x = pitch_cos * dir[0] + yaw_cos * o1[0] + yaw_sin * o2[0];
    p->y = pitch_cos * dir[1] + yaw_cos * o1[1] + yaw_sin * o2[1];
    p->z = pitch_cos * dir[2] + yaw_cos * o1[2] + yaw_sin * o2[2];
    return idx;
}


static inline s32 getRandomIdx(Psys *e) {
    u8 *used;
    s32 count;
    s32 idx;
    s32 start;
    s32 c;

    used = e->dir_use_lst;
    count = e->dir_max;
    idx = (1.0 / 32767.0) * (f32)count * (f32)(pbRand() & 0x7FFF);
    if (idx >= count) {
        idx = count - 1;
    }
    c = used[idx];
    if (c == 0xFF) {
        start = idx;
        do {
            if (idx-- == 0) {
                idx = count - 1;
            }
            if (idx == start) {
                return 0;
            }
            c = used[idx];
        } while (c == 0xFF);
    }
    used[idx] = c + 1;
    return idx;
}


s32 getNewDirConeUnique(Psys *psys, s32 mmtx)
{
  s32 idx;
  f32 o1[4];
  f32 o2[3];
  f32 dir[3];
  f32 yaw_cos;
  f32 pitch_cos;
  f32 *orthoA;
  f32 unused;
  PsysVec3 *p;
  f32 a;
  f32 pitch_sin;
  f32 yaw_sin;
  idx = getRandomIdx(psys);
  if (idx < 0)
  {
    return idx;
  }
  if (psys->dir_use_lst[idx] > 1)
  {
    return idx;
  }
  getCurrentDir(psys, (f32 *)(mmtx & 0xFFFFFFFFFFFFFFFF), dir);
  orthoA = o1;
  getOrthoVecs(orthoA, o2, dir);
  p = (PsysVec3 *)psys->init_dir_lst[idx];
  {
    f32 scale = psys->e_angle;
    a = ((1.0 / 32767.0) * scale) * ((f32) (pbRand() & 0x7FFF));
  }
  pitch_sin = getSinCos(&pitch_cos, a);
  a = (3.1415927f / 32767.0) * ((f32) (pbRand() & 0x7FFF));
  yaw_sin = getSinCos(&yaw_cos, a);
  if (pbRand() & 4)
  {
    yaw_sin = -yaw_sin;
  }
  yaw_sin *= pitch_sin;
  yaw_cos *= pitch_sin;
  p->x = ((pitch_cos * dir[0]) + (yaw_cos * o1[0])) + (yaw_sin * o2[0]);
  p->y = ((pitch_cos * dir[1]) + (yaw_cos * o1[1])) + (yaw_sin * o2[1]);
  p->z = ((pitch_cos * dir[2]) + (yaw_cos * o1[2])) + (yaw_sin * o2[2]);
  return idx;
}

/* Xbox PDB places static getConeDir here (between getNewDirSphere and
 * getNewDirConeUnique; void(float *newvec, float (*mmtx)[4], float a,
 * float *dir, float *o1, float *o2), 0xDE bytes, locals pitch_cos/pitch_sin/
 * yaw_cos/yaw_sin). The GC DOL has no function here: an unreferenced static
 * was compiled and stripped by the linker, leaving getSinCos's constants (pi/2,
 * pi, the sine polynomial) in .sdata2 ahead of getNewDirSphere's; without it
 * those two groups swap and main.dol differs. Recovered: its position, the
 * constants, and the PDB signature. The body below is the cone math both
 * getNewDirCone* carry written out, with getSinCos inlined (a call would emit
 * no constants); a bare copy of getSinCos also matches, so the DOL does not
 * fix the body. A shared getConeDir inline does not match both callers
 * (tested: Share needs a frame slot between yaw_cos and the vectors that Unique
 * lacks, and Unique's e/mtx registers swap). */
static inline f32 getSinCosCopy(f32 *out, f32 x) {
    f32 c = 1.570796327 - x;
    f32 c2, x2;
    f32 t, u;

    if (x > 1.570796327) {
        x = 3.141592654 - x;
    }
    c2 = c * c;
    x2 = x * x;
    t = x2;
    t *= -1.9841270e-4f;
    t = 8.3333338e-3f + t;
    *out = c * (c2 * (-0.16666667f + c2 * (8.3333338e-3f + c2 * -1.9841270e-4f))) + c;
    u = x2 * t;
    t = -0.16666667f + u;
    u = x2 * t;
    return x * u + x;
}

static void getConeDir(f32 *newvec, f32 (*mmtx)[4], f32 a, f32 *dir, f32 *o1, f32 *o2) {
    f32 pitch_cos, pitch_sin, yaw_cos, yaw_sin;

    pitch_sin = getSinCosCopy(&pitch_cos, a);
    a = (3.1415927f / 32767.0) * (f32)(pbRand() & 0x7FFF);
    yaw_sin = getSinCosCopy(&yaw_cos, a);
    if (pbRand() & 4) {
        yaw_sin = -yaw_sin;
    }
    yaw_sin *= pitch_sin;
    yaw_cos *= pitch_sin;
    newvec[0] = pitch_cos * dir[0] + yaw_cos * o1[0] + yaw_sin * o2[0];
    newvec[1] = pitch_cos * dir[1] + yaw_cos * o1[1] + yaw_sin * o2[1];
    newvec[2] = pitch_cos * dir[2] + yaw_cos * o1[2] + yaw_sin * o2[2];
}

s32 getNewDirSphere(Psys *psys) {
    s32 count;
    s32 idx;
    u8 *used;
    s32 start;
    s32 c;
    f32 *p;
    f32 x, y, z, len, inv;

    used = psys->dir_use_lst;
    count = psys->dir_max;
    idx = (1.0 / 32767.0) * (f32)count * (f32)(pbRand() & 0x7FFF);
    if (idx >= count) {
        idx = count - 1;
    }
    c = used[idx];
    if (c == 0xFF) {
        start = idx;
        do {
            if (idx-- == 0) {
                idx = count - 1;
            }
            if (idx == start) {
                idx = 0;
                goto done;
            }
            c = used[idx];
        } while (c == 0xFF);
    }
    used[idx] = c + 1;
done:
    if (idx < 0) {
        return idx;
    }
    if (psys->dir_use_lst[idx] > 1) {
        return idx;
    }
    p = psys->init_dir_lst[idx];
    {
        f32 v[4];
        v[0] = (0.2f / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.1;
        v[1] = (0.2f / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.1;
        v[2] = (0.2f / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.1;
        x = v[0];
        y = v[1];
        z = v[2];
    }
    len = fqdist(fqdist(x, z), y);
    if (len > 0.0) {
        inv = 1.0 / len;
        p[2] = z * inv;
        p[1] = y * inv;
        p[0] = x * inv;
    } else {
        p[2] = z;
        p[1] = y;
        p[0] = x;
    }
    return idx;
}

static inline s32 prevDirSlot(Psys *e) {
    s32 idx = e->dir_next;
    s32 start = e->dir_last;
    s32 count = e->dir_max;

    if (idx == start) {
        return -1;
    }
    if (idx == 0) {
        e->dir_next = count - 1;
    } else {
        e->dir_next = idx - 1;
    }
    return idx;
}

s32 getNewDirFrame(Psys *psys, s32 mmtx) {
    PsysModuleGlobals *s = &psi;
    s32 idx;

    if (s->dirSlot >= 0) {
        return s->dirSlot;
    }
    idx = prevDirSlot(psys);
    if (idx < 0) {
        return idx;
    }
    getCurrentDir(psys, (f32 *)mmtx, psys->init_dir_lst[idx]);
    s->dirSlot = idx;
    return idx;
}


s32 getNewDirSingle2(void) {
    return 0;
}

s32 getNewDirSingle1(Psys *psys, s32 mmtx) {
    psys->dir_func = (PsysDirFunc)getNewDirSingle2;
    psys->flags &= ~8;
    getCurrentDir(psys, (f32 *)mmtx, psys->init_dir_lst[0]);
    return 0;
}


void getOrthoVecs(f32 *o1, f32 *o2, f32 *dir) {
    f32 x = dir[0];
    f32 y = dir[1];
    f32 z = dir[2];

    if (x < 0.1 && y < 0.1 && 0.0 != z) {
        o1[0] = -z;
        o1[1] = 0.0f;
        o1[2] = x;
        o2[0] = y * x;
        o2[1] = -(z * z) - x * x;
        o2[2] = y * z;
        return;
    }
    o1[0] = y;
    o1[1] = -x;
    o1[2] = 0.0f;
    o2[0] = z * x;
    o2[1] = z * y;
    o2[2] = -(x * x) - y * y;
}

void getCurrentDir(Psys *psys, f32 *mmtx, f32 *newdir) {
    f32 x2, y2, z2;
    f32 m;
    f32 scale;

    x2 = psys->e_dir[0] * mmtx[0] + psys->e_dir[1] * mmtx[4] + psys->e_dir[2] * mmtx[8];
    y2 = psys->e_dir[0] * mmtx[1] + psys->e_dir[1] * mmtx[5] + psys->e_dir[2] * mmtx[9];
    z2 = psys->e_dir[0] * mmtx[2] + psys->e_dir[1] * mmtx[6] + psys->e_dir[2] * mmtx[10];
    m = x2 * x2 + y2 * y2 + z2 * z2;

    if (m < 0.7 || m > 1.3) {
        scale = psys->p_speed * mbInvSqrtLookup(m);
    } else {
        scale = psys->p_speed;
    }
    newdir[0] = x2 * scale;
    newdir[1] = y2 * scale;
    newdir[2] = z2 * scale;
}



static inline f32 sinPoly(f32 x2) {
    f32 t;

    t = x2;
    t *= -1.9841270e-4f;
    t = 8.3333338e-3f + t;
    t = x2 * t;
    t = -0.16666667f + t;
    return x2 * t;
}

f32 getSinCos(f32 *cos_ptr, f32 as) {
    f32 c = 1.570796327 - as;
    f32 c2, x2;
    f32 t, u;

    if (as > 1.570796327) {
        as = 3.141592654 - as;
    }
    c2 = c * c;
    x2 = as * as;
    t = x2;
    t *= -1.9841270e-4f;
    t = 8.3333338e-3f + t;
    *cos_ptr = c * sinPoly(c2) + c;
    u = x2 * t;
    t = -0.16666667f + u;
    u = x2 * t;
    return as * u + as;
}

static inline s32 psysVisibleTest(Psys *p, s32 mtx) {
    s32 visible;

    if (p->e_phase >= 6U) {
        visible = 1;
    } else {
        visible = MBWorldSphereVisible3((f32 *)(mtx + 0x30), p->max_dist);
    }
    p->e_isvis = visible;
    if ((visible == 0) && (p->p_nactive != 0)) {
        visible = 1;
    }
    return visible;
}

s32 MBDrawPsysTest(mbnode *node, s32 mat) {
    if (psysVisibleTest(node->data.psys, mat) != 0) {
        return 1;
    }
    return 0;
}

s32 MBTraversePsys(mbnode *node, s32 mtx) {
    Psys *p;
    PsysModuleGlobals *g;

    p = node->data.psys;
    g = &psi;
    if (p == NULL || g->disabled != 0) {
        if (p == NULL) {
            Errorf("MBTraversePsys: PSYS node with psys=0");
            return 1;
        }
        if (g->disabled != p->id) {
            return 0;
        }
    }
    AddPsysObject((void *)mtx, node);
    return 0;
}

#pragma push
/* Particle count of a linear rate segment: average rate times duration. */
static inline f32 calcLineArea(f32 avg, f32 time) {
    return avg * time;
}
/* 1 when flags bit 0x80 is set (MBNewPsysDescrip: dynamic 1 or 2); it selects
 * getNewDirFrame, one direction per frame from the node, when e_angle is 0. */
static inline s32 psysDirFlag(u16 fl) {
    s32 m;
    if (fl & 0x80) {
        m = 1;
    } else {
        m = 0;
    }
    return m;
}

/* 1 unless e_vol[0], e_vol[1] and e_vol[2] are all 0 (no spawn box). */
static inline u8 psysHasVolume(Psys* p) {
    u8 area;
    u8 vol;
    vol = 1;
    area = 1;
    if (0.0 == p->e_vol[0] && 0.0 == p->e_vol[1]) {
        area = 0;
    }
    if (area == 0 && 0.0 == p->e_vol[2]) {
        vol = 0;
    }
    return vol;
}

static inline int psysDirPosBits(Psys *dirPsys, Psys *posPsys)
{
  return dirPsys->dir_bits + posPsys->pos_bits;
}

/* Estimates the particle count, picks pos_func/dir_func/ppos_func from the
 * flags, e_angle, e_vol, p_drag and p_gravity, then allocates the ring and
 * slot buffers from the psys pool (world psys: AllocMem). */
/* needs #pragma opt_propagation off: without it setupNewPMode's frame grows from 312 to 432 bytes and its code changes throughout ; no pragma-free source found */
#pragma opt_propagation off
static void setupNewPMode(Psys* psys) {
    char msg[200];
    s32 n;
    f32 c0;
    f32 d0;
    f32 a0;
    f32 b0;
    f32 est = 0.0f;
    f32 elife;
    f32 efade;
    f32 pl = 0.0f;
    f32 el;
    f32 t;
    f32 pt;
    s32*  pi = (s32*)psyspreset_list;
    u16 fl = psys->flags;
    s32 posUse;
    s32 hasDir;
    s32 dirUse;
    s32 nPos;
    s32 nDir;
    s32 ringHalf;
    s32 total;
    u8* buf;
    s32 dirCap;
    void* dirFn;
    void* posFn;
    s32 posMode;
    s32 dirMode;
    s32 mode0;
    s32 flag40;
    s32 r8;
    u8 vf;
    s32 bits;
    u8* nxt;
    s32 b;
    s32 one;
    u16 pm;
    s32 posCap;
    u16 dm;
    s32 ab;

    if ((fl & 1) || (u32)(n = psys->p_max) != 0) {
        n = psys->p_max ? psys->p_max : (s32)(30.0 * psys->e_rate.o.life_start);
    } else {
        s32 n32;

        {
        u16 fd;
        u16 lf;
        lf = psys->e_life;
        fd = psys->e_fade;
        elife = (f32)lf;
        efade = (f32)fd;
        pt = (f32)psys->p_life + (f32)psys->p_fade;
        el = (f32)lf + (f32)fd;
        }
        a0 = psys->e_rate.o.life_start;
        b0 = psys->e_rate.o.fade_start;
        c0 = psys->e_rate.o.life_slope;
        d0 = psys->e_rate.o.fade_slope;
        pl = pt;
        t = el;
        if (el > pt) {
            if (c0 <= 0.0f && d0 < 0.0f) {
                if (pl > elife) {
                    f32 rem = pl - elife;
                    f32 q0 = (f32)(a0 + 0.5 * (c0 * elife));
                    f32 q1 = (f32)(b0 + 0.5 * (d0 * rem));
                    q1 = q1 * rem;
                    est = q0 * elife + q1;
                    est = est / pl;
                } else {
                    est = (f32)(a0 + 0.5 * (c0 * pl));
                }
            } else if (c0 <= 0.0f) {
                f32 rem;
                f32 avg1;
                if (pl > elife) {
                    f32 q0;
                    f32 q1;
                    rem = pl - elife;
                    q0 = (f32)(a0 + 0.5 * (c0 * elife));
                    q1 = (f32)(b0 + 0.5 * (d0 * rem));
                    q1 = q1 * rem;
                    q1 = q0 * elife + q1;
                    avg1 = q1 / pl;
                } else {
                    avg1 = (f32)(a0 + 0.5 * (c0 * pl));
                }
                if (pl > efade) {
                    f32 q2;
                    f32 s;
                    rem = pl - efade;
                    s = a0 + c0 * elife;
                    q2 = (f32)(s + 0.5 * (-c0 * rem));
                    est = q2 * rem + calcLineArea((f32)(b0 + 0.5 * (d0 * efade)), efade);
                    est = est / pl;
                } else {
                    {
                        f32 s;
                        f32 k;
                        s = b0 + d0 * efade;
                        k = -d0;
                        est = (f32)(s + 0.5 * (k * pl));
                    }
                }
                if (avg1 > est) {
                    est = avg1;
                }
            } else if (d0 < 0.0f) {
                f32 up;
                f32 dn;
                f32 x = d0 / b0;
                x = -x;
                up = pl * x;
                dn = pl - up;
                if (up > elife) {
                    up = elife;
                    dn = pl - elife;
                } else if (dn > efade) {
                    dn = efade;
                    up = pl - efade;
                }
                {
                    f32 q2;
                    f32 s;
                    s = a0 + c0 * elife;
                    q2 = (f32)(s + 0.5 * (-c0 * up));
                    est = q2 * up + calcLineArea((f32)(b0 + 0.5 * (d0 * dn)), dn);
                    est = est / pl;
                }
            } else {
                if (pl > efade) {
                    f32 rem = pl - efade;
                    f32 q2;
                    f32 s;
                    s = a0 + c0 * elife;
                    q2 = (f32)(s + 0.5 * (-c0 * rem));
                    est = q2 * rem + calcLineArea((f32)(b0 + 0.5 * (d0 * efade)), efade);
                    est = est / pl;
                } else {
                    {
                        f32 s;
                        f32 k;
                        s = b0 + d0 * efade;
                        k = -d0;
                        est = (f32)(s + 0.5 * (k * pl));
                    }
                }
            }
        } else {
            pl = t;
            {
                f32 q0 = (f32)(a0 + 0.5 * (c0 * elife));
                est = (q0 * elife + calcLineArea((f32)(b0 + 0.5 * (d0 * efade)), efade)) / t;
            }
        }
        n32 = (s32)(est * pl);
        n = psys->p_max ? psys->p_max : 300;
        if (n32 < n) {
            n = n32;
        }
    }
    if (n < 1) {
        n = 1;
    }

    mode0 = psysDirFlag(fl);
    dirMode = mode0 | ((0.0 == psys->e_angle) ? 0 : ((-1.0 == psys->e_angle) ? 2 : 4));
    vf = psysHasVolume(psys);
    r8 = (u8)vf;
    flag40 = (fl & 0x40) ? 1 : 0;
    posMode = flag40 | ((r8 != 0) ? 2 : 0);
    if (psys->flags & 1) {
        s32 dm2;
        if (0.0 == psys->e_angle) {
            dm2 = 0;
        } else if (-1.0 == psys->e_angle) {
            dm2 = 3;
        } else {
            dm2 = 5;
        }
        dirMode = dm2;
        if (r8 != 0) {
            dm2 = 3;
        } else {
            dm2 = 0;
        }
        posMode = dm2;
    }

    pm = psys->pos_max;
    posUse = 0;
    posCap = 100;
    if (pm != 0) {
        posCap = pm;
    }
    if (posCap > n) {
        posCap = n;
    }
    switch (posMode) {
    case 0:
    {
        void* t = (void*)getNewPosSingle1;
        psys->flags |= 4;
        posFn = t;
        nPos = 1;
        break;
    }
    case 1:
        nPos = (s32)pl;
        { void* tt = (void*)getNewPosFrame;
        psys->flags |= 4;
        posFn = tt; }
        break;
    case 2:
    case 4:
    {
        s32 t2;
        if (pl < 10.0f) {
            t2 = n;
        } else {
            t2 = (s32)(10.0f * est);
        }
        if (t2 < 8) {
            t2 = 8;
        }
        if (t2 < 1) {
            nPos = 1;
        } else if (t2 > n) {
            nPos = n;
        } else {
            nPos = t2;
        }
        if (pm != 0) {
            nPos = pm;
        }
    }
        { void* tt = (void*)getNewPosRectUnique;
        psys->flags |= 4;
        posFn = tt; }
        posUse = 1;
        break;
    case 3:
    case 5:
    default:
        { void* tt = (void*)getNewPosRectShare;
        psys->flags |= 4;
        posFn = tt; }
        nPos = n;
        break;
    }
    if (nPos > posCap) {
        nPos = posCap;
    }

    dm = psys->dir_max;
    hasDir = 1;
    dirUse = 0;
    dirCap = 31;
    if (dm != 0) {
        dirCap = dm;
    }
    if (dirCap > n) {
        dirCap = n;
    }
    switch (dirMode) {
    case 0:
        { void* tt = (void*)getNewDirSingle1;
        psys->flags |= 8;
        dirFn = tt; }
        nDir = 1;
        break;
    case 1:
        nDir = (s32)pl;
        { void* tt = (void*)getNewDirFrame;
        psys->flags |= 8;
        dirFn = tt; }
        break;
    case 2:
    case 3:
        nDir = pi[34];
        { void* tt = (void*)getNewDirSphere;
        dirFn = tt; }
        psys->init_dir_lst = (f32(*)[3])pi[35];
        hasDir = 0;
        dirCap = nDir;
        psys->dir_use_lst = (u8*)pi[36];
        break;
    case 4:
    {
        s32 t3;
        if (pl < 10.0f) {
            t3 = n;
        } else {
            t3 = (s32)(10.0f * est);
        }
        if (t3 < 8) {
            t3 = 8;
        }
        if (t3 < 1) {
            nDir = 1;
        } else if (t3 > n) {
            nDir = n;
        } else {
            nDir = t3;
        }
    }
        if (dm != 0) {
            nDir = psys->dir_max;
        }
        { void* tt = (void*)getNewDirConeUnique;
        psys->flags |= 8;
        dirFn = tt; }
        dirUse = 1;
        break;
    case 5:
    default:
        dirFn = (void*)getNewDirConeShare;
        psys->flags |= 8;
        nDir = n;
        break;
    }
    if (nDir > dirCap) {
        nDir = dirCap;
    }
    if (nDir < 1) {
        nDir = 1;
    }
    if (nDir > 31) {
        nDir = 31;
    }

    {
        u16 pm2 = psys->pos_max;
        s32 lim2;
        if (pm2 == 0 && nPos > 100) {
            nPos = 100;
        }
        if (pm2 == 0 && nPos > 100) {
            nPos = 100;
        }
        lim2 = 100;
        if (pm2 != 0) {
            lim2 = pm2;
        }
        if (nPos < lim2) {
            /* without this statement (an empty block is not enough) the `b` over the else goes */
            (void)nPos;
        } else {
            nPos = lim2;
        }
    }

    bits = 0;
    if (psys->init_dir_lst == (f32(*)[3])pi[35]) {
        bits |= 1;
    }
    if (0.0 != psys->p_drag) {
        bits |= 2;
    }
    if (0.0 != psys->p_gravity) {
        bits |= 4;
    }
    switch (bits) {
    case 0: psys->ppos_func = getPPosLinear;    break;
    case 1: psys->ppos_func = getPPosSpeed;     break;
    case 2: psys->ppos_func = getPPosLinear;    break;
    case 3: psys->ppos_func = getPPosSpeed;     break;
    case 4: psys->ppos_func = getPPosGrav;      break;
    case 5: psys->ppos_func = getPPosSpeedGrav; break;
    case 6: psys->ppos_func = getPPosGrav;      break;
    case 7: psys->ppos_func = getPPosSpeedGrav; break;
    }

    psys->p_max = n;
    ringHalf = (n + 1) & ~1;
    psys->pos_max = nPos;
    psys->dir_max = nDir;
    psys->pos_func = (PsysPosFunc)posFn;
    psys->dir_func = (PsysDirFunc)dirFn;
    if (hasDir != 0) {
        hasDir = nDir;
    }
    if (posUse != 0) {
        posUse = nPos;
    }
    if (dirUse != 0) {
        dirUse = nDir;
    }
    total = ringHalf * 2;
    total += hasDir * 12;
    total += nPos * 12;
    total += dirUse;
    total += posUse;
    if (psys->worldname != NULL) {
        buf = AllocMem(total);
        pi[25] += total;
    } else {
        buf = allocPsysMem(total, psys->id);
    }
    if (buf == NULL) {
        if (psys->worldname != NULL) {
            Errorf("No mem for world psys %s", psys->worldname);
        } else {
            Errorf("No mem for psys id=%d", psys->id);
        }
        psys->p_lst = NULL;
        return;
    }
    memset(buf, 0, total);
    psys->p_lst = (u16*)buf;
    nxt = (u8*)psys->p_lst + (ringHalf << 1);
    if (hasDir != 0) {
        psys->init_dir_lst = (f32(*)[3])nxt;
        nxt = (u8*)psys->init_dir_lst + (u32)hasDir * 12;
    }
    if (nPos != 0) {
        psys->init_pos_lst = (f32(*)[3])nxt;
        nxt = (u8*)psys->init_pos_lst + (u32)nPos * 12;
    }
    if (dirUse != 0) {
        psys->dir_use_lst = nxt;
        nxt = psys->dir_use_lst + dirUse;
    }
    if (posUse != 0) {
        psys->pos_use_lst = nxt;
    }
    for (b = 0; (1 << b) < nDir + 1; b++) {
    }
    psys->dir_bits = b;
    for (b = 0; (1 << b) < nPos + 1; b++) {
    }
    psys->pos_bits = b;
    ab = 16 - psys->dir_bits - psys->pos_bits;
    psys->age_bits = ab;
    if (ab < 1) {
        Errorf("PSYS requires too many bits (%d+%d+1=%d > %d)\n", psys->pos_bits, psys->dir_bits,
                    psysDirPosBits(psys, psys) + 1, 16);
        {
            Psys* q = (Psys*)((mbnode*)psys->node)->data.psys;
            if (q->e_phase < 7) {
                q->e_phase = 7;
            }
        }
    } else {
        psys->dir_next = nDir - 1;
        psys->pos_next = nPos - 1;
        psys->dir_last = 0xFFFF;
        psys->pos_last = 0xFFFF;
    }
}
#pragma pop


void setupParms(Psys *psys) {
    PBGLOBAL *g = pbg;
    f32 life_start;
    f32 life_end;
    f32 fade_start;
    f32 fade_end;
    f32 m;
    f32 lfratio;
    f32 inv;
    f32 inv2;
    PsysOParm *k;

    if (psys->e_life == 0) {
        psys->e_life = 1;
    }
    if (psys->e_fade == 0) {
        inv2 = 0.0f;
    } else {
        inv2 = 1.0 / psys->e_fade;
    }
    inv = 1.0 / psys->e_life;
    lfratio = (f32)psys->e_life * inv2;
    life_start = psys->e_rate.o.life_start;
    life_end = psys->e_rate.o.life_slope;
    fade_start = psys->e_rate.o.fade_start;
    fade_end = psys->e_rate.o.fade_slope;
    psys->e_rate.o.life_start = life_start;
    psys->e_rate.o.life_slope = inv * (life_end - life_start);
    if (0.0 == inv2) {
        psys->e_rate.o.fade_start = fade_start;
        psys->e_rate.o.fade_slope = 0.0f;
    } else {
        psys->e_rate.o.fade_start = lfratio * (fade_start - fade_end) + fade_start;
        psys->e_rate.o.fade_slope = inv2 * (fade_end - fade_start);
    }
    m = psys->p_parms[4].o.life_start;
    m = psys->p_parms[4].o.life_slope > m ? psys->p_parms[4].o.life_slope : m;
    m = psys->p_parms[4].o.fade_start > m ? psys->p_parms[4].o.fade_start : m;
    m = psys->p_parms[4].o.fade_slope > m ? psys->p_parms[4].o.fade_slope : m;
    psys->max_width = 0.5 * m;

    if (psys->p_life == 0) {
        psys->p_life = 1;
    }
    if (psys->p_fade == 0) {
        inv = 0.0f;
    } else {
        inv = 1.0 / psys->p_fade;
    }
    inv2 = 1.0 / psys->p_life;
    lfratio = (f32)psys->p_life * inv;
    k = &psys->p_parms[5].o;
    while (k-- != &psys->p_parms[0].o) {
        f32 b2;
        f32 db2;
        life_start = k->life_start;
        life_end = k->life_slope;
        b2 = k->fade_start;
        db2 = k->fade_slope;
        if (0.0 == inv2 || life_start == life_end) {
            k->life_start = life_start;
            *(s32 *)&k->life_slope = 0;
        } else {
            k->life_start = life_start;
            k->life_slope = inv2 * (life_end - life_start);
        }
        if (0.0 == inv || b2 == db2) {
            k->fade_start = b2;
            *(s32 *)&k->fade_slope = 0;
        } else {
            k->fade_start = lfratio * (b2 - db2) + b2;
            k->fade_slope = inv * (db2 - b2);
        }
    }
    if (psys->p_tex == NULL) {
        psys->p_tex = psi.defaultTexA;
        if ((psys->node->flags & 0x800000) && psi.defaultTexXp != NULL) {
            psys->p_tex = psi.defaultTexXp;
        }
        if (psys->p_tex == NULL) {
            psys->p_tex = ((PsysModelHeader *)g->model_p->info[0].header)->romtexs;
            psys->flags |= 0x30;
        }
    }
}


/* Node stack (100 entries): remove == 0 pushes node (a full stack overwrites
 * entry 0), remove != 0 removes every copy of node; returns the top or 0. The
 * Xbox map puts the static `list` (0x190 bytes) and `cnt` right after
 * MBPsysSetDebugNode, matching debug_node_list and debug_node_cnt. */
s32 MBPsysSetDebugNode(u32 node, s32 clear) {
    s32 i;
    s32 j;

    if (debug_node_cnt_init == 0) {
        debug_node_cnt = 0;
        debug_node_cnt_init = 1;
    }
    if (node != 0) {
        if (clear != 0) {
            for (i = 0, j = 0; i < debug_node_cnt; i++, j++) {
                debug_node_list[j] = debug_node_list[i];
                if (debug_node_list[i] == (void *)node) {
                    j--;
                }
            }
            debug_node_cnt = j;
        } else {
            if (debug_node_cnt > 99) {
                debug_node_list[0] = (void *)node;
            } else {
                debug_node_list[debug_node_cnt++] = (void *)node;
            }
            debug_node_pushed = 1;
        }
    }
    if (debug_node_cnt > 0) {
        return (s32)debug_node_list[debug_node_cnt - 1];
    }
    return 0;
}

mbnode *MBNewWorldPsys(s32 mtx, void *parent, PsysDescrip *wpsys, s32 dynamic, char *name, f32 *e_dir) {
    Psys *data;
    mbnode *obj;

    if (presetting_init == 0) {
        presetting = 0;
        presetting_init = 1;
    }
    obj = createPsysNode(mtx, parent, name != 0 ? 1 : 0);
    if (obj == 0) {
        return 0;
    }
    data = obj->data.psys;
    if (name != 0 && *name != 0) {
        data->worldname = name;
    } else {
        data->worldname = 0;
    }
    if (wpsys != 0) {
        setWorldParms(obj, data, wpsys, e_dir);
    }
    if (name != 0) {
        data->flags |= 2;
    }
    return obj;
}

/* Texture lookup through the pb model table: a texture handle is
 * (model index << 16) | rom-texture index.  Xbox: PBGLOBAL.model_p (@0x30) ->
 * PBGLOBAL_MODEL { count; PBMODELINFO info[21]; } -> MODELHEADER.romtexs (@0x58). */
/* psi's clamp ranges and the WORLDPSYS preset records, addressed from psyspreset_list's base. */
#define WPSYS_CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : (x) > (hi) ? (hi) : (x))

static inline void MBPsysSetPParmCopy(PsysDataView *defs, mbnode *obj, s32 type, f32 a, f32 b,
                                     f32 c, f32 d) {
    Psys *mat = obj->data.psys;

    if (mat->e_phase > 1) {
        Errorf("Setting PSYS attribute after draw begins");
    } else {
        f32 scale = defs->psi.ranges[type].scale;
        f32 min = defs->psi.ranges[type].min;
        f32 max = defs->psi.ranges[type].max;

        mat->p_parms[type].v[0] = WPSYS_CLAMP(a * scale, min, max);
        mat->p_parms[type].v[1] = WPSYS_CLAMP(b * scale, min, max);
        mat->p_parms[type].v[2] = WPSYS_CLAMP(c * scale, min, max);
        mat->p_parms[type].v[3] = WPSYS_CLAMP(d * scale, min, max);
    }
}


void setWorldParms(mbnode *node, Psys *psys, PsysDescrip *wpsys, f32 *e_dir) {
    mbnode *obj = (mbnode *)node;
    Psys *emit = (Psys *)psys;
    WorldPsys *param = (WorldPsys *)wpsys;
    PsysDataView *defs = (PsysDataView *)psyspreset_list;
    u32 flags;
    s32 i;
    WorldPsys *def;
    u8 unused[4];

    if (param->version < 0x100 || (u8 *)&param->preset - (u8 *)param != 4 || (u8 *)&param->flags - (u8 *)param != 8 ||
        (u8 *)&param->flag_enables - (u8 *)param != 0xC || (u8 *)&param->enables - (u8 *)param != 0x10 ||
        (u8 *)&param->e_delay - (u8 *)param != 0xB8) {
        Errorf("setWorldParms: WORLDPSYS type is bad");
        return;
    }
    if (param->enables & 1) {
        for (i = 0; def = &((WorldPsys *)defs->presets.rec)[i], ((WorldPsys *)defs->presets.rec)[i].preset != -1; i++) {
            if (param->preset == ((WorldPsys *)defs->presets.rec)[i].preset) {
                setWorldParms(node, psys, (PsysDescrip *)def, NULL);
                break;
            }
        }
    }
    if (param->enables & 2) {
        emit->p_max = param->maxp;
    }
    if (param->enables & 8) {
        emit->pos_max = param->maxpos;
    }
    if (param->enables & 4) {
        emit->dir_max = param->maxdir;
    }
    if (param->enables & 0x10) {
        emit->e_life = WPSYS_CLAMP(30.0 * param->e_lifefade[0], 1.0, 65535.0);
        emit->e_fade = WPSYS_CLAMP(30.0 * param->e_lifefade[1], 0.0, 65535.0);
        if (param->e_lifefade[0] < 0.0f) {
            emit->e_life = 0xFFFF;
            emit->flags |= 2;
        } else if (param->e_lifefade[1] < 0.0f) {
            emit->e_fade = 0xFFFF;
            emit->flags |= 2;
        }
    }
    if (param->enables & 0x20) {
        emit->p_life = WPSYS_CLAMP(30.0 * param->p_lifefade[0], 1.0, 255.0);
        emit->p_fade = WPSYS_CLAMP(30.0 * param->p_lifefade[1], 0.0, 255.0);
    }
    if (param->enables & 0x40) {
        if (param->e_angle < 0.0f) {
            emit->e_angle = -1.0f;
        } else if (param->e_angle < 1.0f) {
            emit->e_angle = 0.0f;
        } else if (param->e_angle < 359.0f) {
            emit->e_angle = 3.141592654 * param->e_angle / 360.0;
        } else {
            emit->e_angle = -1.0f;
        }
    }
    if (param->enables & 0x80000) {
        emit->e_delay = 30.0 * param->e_delay > 0.0 ? 30.0 * param->e_delay : 0.0;
    }
    if (param->enables & 0x80) {
        emit->e_dir[0] = param->e_dir[0];
        emit->e_dir[1] = param->e_dir[1];
        emit->e_dir[2] = param->e_dir[2];
    } else if (e_dir != NULL && (e_dir[0] || e_dir[1] || e_dir[2])) {
        emit->e_dir[0] = e_dir[0];
        emit->e_dir[1] = e_dir[1];
        emit->e_dir[2] = e_dir[2];
    } else {
        emit->e_dir[0] = 0.0f;
        emit->e_dir[1] = 1.0f;
        emit->e_dir[2] = 0.0f;
    }
    if (param->enables & 0x100) {
        emit->e_vol[0] = param->e_vol[0];
        emit->e_vol[1] = param->e_vol[1];
        emit->e_vol[2] = param->e_vol[2];
    }
    if (param->enables & 0x200) {
        emit->e_rate.v[0] = (1.0 / 30.0) * param->e_rate[0];
        emit->e_rate.v[1] = (1.0 / 30.0) * param->e_rate[1];
        emit->e_rate.v[2] = (1.0 / 30.0) * param->e_rate[2];
        emit->e_rate.v[3] = (1.0 / 30.0) * param->e_rate[3];
    }
    if (param->enables & 0x400) {
        emit->e_rate_rand = 0.01 * param->e_rate_rand;
    }
    if (param->enables & 0x800) {
        emit->p_gravity = (-32.0 / 900.0) * param->p_gravity;
    }
    if (param->enables & 0x1000) {
        emit->p_drag = -1.0 * param->p_drag;
    }
    if (param->enables & 0x2000) {
        emit->p_speed = (1.0 / 30.0) * param->p_speed;
    }
    if (param->enables & 0x10000) {
        MBPsysSetPParmCopy(defs, obj, 2, (1.0 / 255.0) * (f32)((param->p_rgba[0] >> 16) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[1] >> 16) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[2] >> 16) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[3] >> 16) & 0xFF));
        MBPsysSetPParmCopy(defs, obj, 1, (1.0 / 255.0) * (f32)((param->p_rgba[0] >> 8) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[1] >> 8) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[2] >> 8) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[3] >> 8) & 0xFF));
        MBPsysSetPParmCopy(defs, obj, 0, (1.0 / 255.0) * (f32)(param->p_rgba[0] & 0xFF),
                          (1.0 / 255.0) * (f32)(param->p_rgba[1] & 0xFF),
                          (1.0 / 255.0) * (f32)(param->p_rgba[2] & 0xFF),
                          (1.0 / 255.0) * (f32)(param->p_rgba[3] & 0xFF));
    }
    if (param->enables & 0x20000) {
        MBPsysSetPParmCopy(defs, obj, 3, (1.0 / 255.0) * (f32)(param->p_rgba[0] >> 24),
                          (1.0 / 255.0) * (f32)(param->p_rgba[1] >> 24),
                          (1.0 / 255.0) * (f32)(param->p_rgba[2] >> 24),
                          (1.0 / 255.0) * (f32)(param->p_rgba[3] >> 24));
    }
    if (param->enables & 0x40000) {
        MBPsysSetPParmCopy(defs, obj, 4, param->p_width[0], param->p_width[1], param->p_width[2],
                          param->p_width[3]);
    }
    if (param->enables & 0x4000) {
        u32 tex = MBOX_FindTexture(param->p_texname, 0);
        Psys *mat;
        PBGLOBAL *mgr;

        mgr = pbg;
        mat = obj->data.psys;
        mat->p_texidx = tex;
        mat->p_tex = &((PsysModelHeader *)mgr->model_p->info[tex >> 16].header)->romtexs[tex & 0xFFFF];
    }
    if (param->enables & 0x8000) {
        emit->texcnt = param->p_texcnt;
    }
    if ((param->flags & 8) && 0.0 == emit->p_gravity) {
        emit->p_gravity = -32.0 / 900.0;
    }
    if ((param->flags & 0x10) && 0.0 == emit->p_drag) {
        emit->p_drag = -1.0f;
    }
    flags = emit->flags;
    if (param->flag_enables & 1) {
        flags = (flags & ~0xC0) | ((param->flags & 1) ? 0xC0 : 0);
    }
    if (param->flag_enables & 2) {
        flags = (flags & ~1) | ((param->flags & 2) ? 1 : 0);
    }
    if (param->flag_enables & 4) {
        flags = (flags & ~2) | ((param->flags & 4) ? 2 : 0);
    }
    if (param->flag_enables & 0x40) {
        flags = (flags & ~0x20) | ((param->flags & 0x40) ? 0x20 : 0);
    }
    if (param->flag_enables & 0x20) {
        flags = (flags & ~0x10) | ((param->flags & 0x20) ? 0x10 : 0);
    }
    emit->flags = flags;
    flags = obj->flags;
    if (param->flag_enables & 0x80) {
        flags = (flags & ~0x800000) | ((param->flags & 0x80) ? 0x800000 : 0);
    }
    if (param->flag_enables & 0x100) {
        flags = (flags & ~0x40000000) | ((param->flags & 0x100) ? 0x40000000 : 0);
    }
    if (param->flag_enables & 0x200) {
        flags = (flags & ~0x800) | ((param->flags & 0x200) ? 0x800 : 0);
    }
    if (param->flag_enables & 0x400) {
        flags = (flags & ~0x40) | ((param->flags & 0x400) ? 0x40 : 0);
    }
    if (param->flag_enables & 0x800) {
        flags = (flags & ~0x80) | ((param->flags & 0x800) ? 0x80 : 0);
    }
    obj->flags = flags;
}


static inline void normalize(f32 *out, f32 *in) {
    f32 len;
    f32 s;
    f32 z;
    f32 y;
    f32 x;

    x = in[0];
    y = in[1];
    z = in[2];
    len = x * x + y * y + z * z;

    if (0.0f == len) {
        x = z = 0.0f;
        y = -1.0f;
    } else if (len < 0.94 || len > 1.06) {
        s = mbInvSqrtLookup(len);
        x *= s;
        y *= s;
        z *= s;
    }
    out[0] = x;
    out[1] = y;
    out[2] = z;
}
mbnode *MBPsysFlame(s32 mtx, s32 parent, f32 *direction, f32 duration, f32 radius, f32 length) {
    PsysDataView *g = (PsysDataView *)psyspreset_list;

    if (length <= 0.0f) {
        g->presets.flame.p_lifefade[0] = 0.3f;
        g->presets.flame.p_lifefade[1] = 0.15f;
    } else {
        g->presets.flame.p_lifefade[0] = 0.2 * length;
        g->presets.flame.p_lifefade[1] = 0.1 * length;
    }
    radius *= 0.5;
    if (radius <= 0.0f) {
        g->presets.flame.e_vol[0] = 0.13f;
        g->presets.flame.e_vol[1] = 0.13f;
        g->presets.flame.e_vol[2] = 0.13f;
    } else {
        g->presets.flame.e_vol[0] = radius;
        g->presets.flame.e_vol[1] = radius;
        g->presets.flame.e_vol[2] = radius;
    }
    if (duration <= 0.0f) {
        g->presets.flame.e_lifefade[0] = 10.0f;
        g->presets.flame.e_lifefade[1] = 1.0f;
    } else {
        g->presets.flame.e_lifefade[0] = duration;
        g->presets.flame.e_lifefade[1] = 0.1 * duration;
    }
    if (direction != NULL) {
        normalize(g->presets.flame.e_dir, direction);
    } else {
        g->presets.flame.e_dir[0] = 0.0f;
        g->presets.flame.e_dir[1] = -1.0f;
        g->presets.flame.e_dir[2] = 0.0f;
    }
    return MBNewPsysDescrip(mtx, parent, 0, &g->presets.flame);
}

mbnode *MBPsysFirework(s32 mtx, s32 parent, f32 radius, f32 delay, s32 count, s32 color0, s32 color1, s32 color2, f32 width0, f32 width1, f32 width2) {
    PsysDataView *g = (PsysDataView *)psyspreset_list;
    mbnode *r;

    g->presets.firework.p_width[0] = width0;
    g->presets.firework.p_width[1] = width1;
    g->presets.firework.p_width[2] = width1;
    g->presets.firework.p_width[3] = width2;
    g->presets.firework.p_rgba[0] = color0;
    g->presets.firework.p_rgba[1] = color1;
    g->presets.firework.p_rgba[2] = color1;
    g->presets.firework.p_rgba[3] = color2;
    g->presets.firework.p_speed = radius / 1.25;
    g->presets.firework.notex_rgb = 0;
    g->presets.firework.notex_a = 0;
    if (count == 0) {
        g->presets.firework.max_particles = 100;
    } else {
        g->presets.firework.max_particles = count;
    }
    r = MBNewPsysDescrip(mtx, parent, 0, &g->presets.firework);
    if (r != NULL) {
        r->data.psys->e_delay = 30.0 * delay;
    }
    return r;
}

#define PSYS_CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#define PSYS_BYTE(c, shift) ((1.0f / 255.0f) * (u8)((c) >> (shift)))


#define PSYS_ERRORS() Errorf("Setting PSYS attribute after draw begins")

static inline void psysSetLifeS(Psys *s, f32 a, f32 b) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->e_life = (s32)PSYS_CLAMP(30.0 * a, 1.0, 65535.0);
        s->e_fade = (s32)PSYS_CLAMP(30.0 * b, 0.0, 65535.0);
        s->flags &= ~1;
        if (a < 0.0f) {
            s->e_life = 0xFFFF;
            s->flags |= 2;
        } else if (b < 0.0f) {
            s->e_fade = 0xFFFF;
            s->flags |= 2;
        }
    }
}

static inline void psysSetRateS(Psys *s, f32 a, f32 b) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->p_life = (s32)PSYS_CLAMP(30.0 * a, 1.0, 255.0);
        s->p_fade = (s32)PSYS_CLAMP(30.0 * b, 0.0, 255.0);
    }
}

static inline void psysSetVec44S(Psys *s, f32 x, f32 y, f32 z) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->e_dir[0] = x;
        s->e_dir[1] = y;
        s->e_dir[2] = z;
    }
}

static inline void psysSetUnk40S(Psys *s, f32 v) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        setAngle(s, v);
    }
}

static inline void psysSetVec50S(Psys *s, f32 x, f32 y, f32 z) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->e_vol[0] = x;
        s->e_vol[1] = y;
        s->e_vol[2] = z;
    }
}

static inline void psysSetTimesS(Psys *s, f32 a, f32 b, f32 c, f32 d) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->e_rate.v[0] = (1.0 / 30.0) * a;
        s->e_rate.v[1] = (1.0 / 30.0) * b;
        s->e_rate.v[2] = (1.0 / 30.0) * c;
        s->e_rate.v[3] = (1.0 / 30.0) * d;
    }
}

static inline void psysSetUnk84S(Psys *s, f32 v) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->p_speed = (1.0 / 30.0) * v;
    }
}

static inline void psysSetColorS(Psys *s, PsysDataView *g, s32 i, f32 a, f32 b, f32 c, f32 d) {
    f32 scale;
    f32 min;

    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        f32 max;

        scale = g->psi.ranges[i].scale;
        min = g->psi.ranges[i].min;
        max = g->psi.ranges[i].max;

        s->p_parms[i].v[0] = PSYS_CLAMP(a * scale, min, max);
        s->p_parms[i].v[1] = PSYS_CLAMP(b * scale, min, max);
        s->p_parms[i].v[2] = PSYS_CLAMP(c * scale, min, max);
        s->p_parms[i].v[3] = PSYS_CLAMP(d * scale, min, max);
    }
}

static inline void psysSetEmitS(Psys *s, u16 v) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->flags |= 1;
        s->p_max = v;
    }
}

static inline void psysSetForeverS(Psys *s) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->flags |= 2;
    }
}

static inline void psysSetTexObj(mbnode *obj, u32 id) {
    PBGLOBAL *mgr = pbg;
    Psys *s = obj->data.psys;

    s->p_texidx = id;
    s->p_tex = &((PsysModelHeader *)mgr->model_p->info[id >> 16].header)->romtexs[id & 0xFFFF];
}

static inline void psysSetTexName(mbnode *obj, char *name) {
    u32 id = MBOX_FindTexture(name, 0);

    psysSetTexObj(obj, id);
}

mbnode *MBNewPsysDescrip(s32 mtx, u32 parent, s32 flags, void *descr) {
    PsysDataView *g = (PsysDataView *)psyspreset_list;
    PsysDescrip *p = descr;
    Psys *psys;
    mbnode *obj;

    if (p->fields_used & 8) {
        parent = (u32)p->parent;
    }
    if (parent == 0) {
        return NULL;
    }
    obj = createPsysNode(mtx, parent, 0, 1);
    if (obj == NULL) {
        return NULL;
    }
    psys = obj->data.psys;
    if (p->fields_used & 1) {
        psys->p_max = p->max_particles;
    }
    if (p->fields_used & 2) {
        psys->dir_max = p->max_directions;
    }
    if (p->fields_used & 4) {
        psys->pos_max = p->max_positions;
    }
    if (p->fields_used & 0x20) {
        psysSetLifeS(obj->data.psys, p->e_lifefade[0], p->e_lifefade[1]);
    }
    if (p->fields_used & 0x40) {
        psysSetRateS(obj->data.psys, p->p_lifefade[0], p->p_lifefade[1]);
    }
    if (p->fields_used & 0x100) {
        psysSetVec44S(obj->data.psys, p->e_dir[0], p->e_dir[1], p->e_dir[2]);
    }
    if (p->fields_used & 0x200) {
        psysSetUnk40S(obj->data.psys, p->e_angle);
    }
    if (p->fields_used & 0x400) {
        psysSetVec50S(obj->data.psys, p->e_vol[0], p->e_vol[1], p->e_vol[2]);
    }
    if (p->fields_used & 0x800) {
        psysSetTimesS(obj->data.psys, p->e_rate[0], p->e_rate[1], p->e_rate[2], p->e_rate[3]);
    }
    if (p->fields_used & 0x1000) {
        psys->p_gravity = (-32.0 / 900.0) * p->p_gravity;
    }
    if (p->fields_used & 0x2000) {
        psys->p_drag = -1.0 * p->p_drag;
    }
    if (p->fields_used & 0x4000) {
        psysSetUnk84S(obj->data.psys, p->p_speed);
    }
    if (p->fields_used & 0x8000) {
        psysSetTexName(obj, p->p_texname1);
    }
    if (p->fields_used & 0x10000) {
        psysSetTexName(obj, p->p_texname2);
    }
    if (p->fields_used & 0x20000) {
        psysSetTexObj(obj, p->p_texidx);
    }
    if (p->fields_used & 0x40000) {
        obj->data.psys->p_texidx = p->p_texidx;
        obj->data.psys->p_tex = p->p_romtex;
    }
    if (p->fields_used & 0x80000) {
        psysSetColorS(obj->data.psys, g, 3, (1.0f / 255.0f) * (p->p_rgba[0] >> 24), (1.0f / 255.0f) * (p->p_rgba[1] >> 24),
                      (1.0f / 255.0f) * (p->p_rgba[2] >> 24), (1.0f / 255.0f) * (p->p_rgba[3] >> 24));
        psysSetColorS(obj->data.psys, g, 2, (1.0f / 255.0f) * ((p->p_rgba[0] >> 16) & 0xFF), (1.0f / 255.0f) * ((p->p_rgba[1] >> 16) & 0xFF),
                      (1.0f / 255.0f) * ((p->p_rgba[2] >> 16) & 0xFF), (1.0f / 255.0f) * ((p->p_rgba[3] >> 16) & 0xFF));
        psysSetColorS(obj->data.psys, g, 1, (1.0f / 255.0f) * ((p->p_rgba[0] >> 8) & 0xFF), (1.0f / 255.0f) * ((p->p_rgba[1] >> 8) & 0xFF),
                      (1.0f / 255.0f) * ((p->p_rgba[2] >> 8) & 0xFF), (1.0f / 255.0f) * ((p->p_rgba[3] >> 8) & 0xFF));
        psysSetColorS(obj->data.psys, g, 0, (1.0f / 255.0f) * (p->p_rgba[0] & 0xFF), (1.0f / 255.0f) * (p->p_rgba[1] & 0xFF),
                      (1.0f / 255.0f) * (p->p_rgba[2] & 0xFF), (1.0f / 255.0f) * (p->p_rgba[3] & 0xFF));
    }
    if (p->fields_used & 0x100000) {
        psysSetColorS(obj->data.psys, g, 4, p->p_width[0], p->p_width[1], p->p_width[2], p->p_width[3]);
    }
    if (p->dynamic != 0) {
        switch (p->dynamic) {
        case -1:
            psys->flags &= ~0xC0;
            break;
        case 2:
            psys->flags |= 0x80;
            break;
        case 3:
            psys->flags |= 0x40;
            break;
        case 1:
        default:
            psys->flags |= 0xC0;
            break;
        }
    }
    if (p->oneshot > 0) {
        psysSetEmitS(obj->data.psys, psys->p_max);
    }
    if (p->forever > 0) {
        psysSetForeverS(obj->data.psys);
    }
    if (p->notex_rgb > 0) {
        psys->flags |= 0x10;
    }
    if (p->notex_a > 0) {
        psys->flags |= 0x20;
    }
    if (p->fbadd > 0) {
        obj->flags |= 0x800000;
    }
    if (p->fbmul > 0) {
        obj->flags |= 0x40000000;
    }
    if (p->sort > 0) {
        obj->flags |= 0x800;
    }
    if (p->nozcompare > 0) {
        obj->flags |= 0x40;
    }
    if (p->nozwrite > 0) {
        obj->flags |= 0x80;
    }
    return obj;
}

mbnode *MBNewPsysDefault(void *mtx, void *parent, s32 flags, s32 dynamic) {
    mbnode *ret;
    void *def;

    if (parent == NULL) {
        def = (flags & 0x2000) ? MBFirstParentNode : MBObjectParentNode;
        parent = def;
    }
    ret = createPsysNode(mtx, parent, 0);
    if (ret == NULL) {
        return NULL;
    }
    ret->flags = flags;
    return ret;
}


void *createPsysNode(s32 mtx, s32 parent, s32 world, s32 dynamic) {
    PsysModuleGlobals *g = &psi;
    mbnode *obj;
    Psys *psys;

    if (g->disabled == -1) {
        return NULL;
    }
    obj = MBNewNode((mbnode *)parent, (void *)mtx, 0xE);
    if (obj == NULL) {
        return NULL;
    }
    psys = allocPsys(world);
    if (psys == NULL) {
        obj->data.psys = NULL;
        MBRemoveNode(obj, 1);
        return NULL;
    }
    obj->data.psys = psys;
    psys->node = obj;
    if (dynamic != 0) {
        if (dynamic == -1) {
            psys->flags |= 0x80;
        } else if (dynamic == -2) {
            psys->flags |= 0x40;
        } else {
            psys->flags |= 0xC0;
        }
    }
    psys->e_last_time = g->frame;
    psys->e_phase = 0;
    psys->max_dist = 10.0f;
    return obj;
}




static inline PBGLOBAL *psysWinGlobals(void) {
    return pbg;
}

static inline u32 psysRomTex(PBGLOBAL *mgr, long id) {
    return (u32)&((PsysModelHeader *)mgr->model_p->info[id >> 16].header)->romtexs[id & 0xFFFF];
}

void *allocPsys(s32 world)
{
  PBGLOBAL *mgr = psysWinGlobals();
  PsysModuleGlobals *s = &psi;
  Psys *obj;
  s32 i;
  psi.idCounter++;
  if (world != 0)
  {
    obj = AllocMem(sizeof(Psys));
    psi.pool.world_bytes += sizeof(Psys);
  }
  else
  {
    obj = allocPsysMem(sizeof(Psys), s->idCounter);
  }
  if (obj == NULL)
  {
    return NULL;
  }
  memset(obj, 0, sizeof(Psys));
  psi.active++;
  obj->next = (Psys *)((PsysModuleGlobals *)&psi)->list;
  psi.list = obj;
  obj->flags |= 0x4000;
  obj->id = s->idCounter;
  obj->e_life = 300;
  obj->e_fade = 300;
  obj->e_dir[0] = 0.0f;
  obj->e_dir[1] = 1.0f;
  obj->e_dir[2] = 0.0f;
  obj->e_angle = -1.0f;
  obj->e_vol[0] = 0.0f;
  obj->e_vol[1] = 0.0f;
  obj->e_vol[2] = 0.0f;
  obj->e_rate_rand = 0.0f;
  obj->e_rate.v[0] = 1.0f;
  obj->e_rate.v[1] = 1.0f;
  obj->e_rate.v[2] = 1.0f;
  obj->e_rate.v[3] = 1.0f;
  obj->p_life = 20;
  obj->p_fade = 10;
  obj->p_speed = 0.06f;
  for (i = 0; i < 5; i++)
  {
    {
    obj->p_parms[i].v[0] = psi.ranges[i].init;
    obj->p_parms[i].v[1] = psi.ranges[i].init;
    obj->p_parms[i].v[2] = psi.ranges[i].init;
    obj->p_parms[i].v[3] = psi.ranges[i].init;
  }
  }

  if (((u32)s->defaultTexXp == 0) || ((u32)s->defaultTexA == 0))
  {
    s32 a = MBOX_FindTexture("particle2_a", 0);
    s32 b = MBOX_FindTexture("particle2_xp", 0);
    if (a)
    {
      s->defaultTexA = (MBRomTexture *)psysRomTex(mgr, a);
      s->defaultTexXp = (MBRomTexture *)psysRomTex(mgr, b);
    }
    else
    {
      s->defaultTexA = (MBRomTexture *)((PsysModelHeader *)mgr->model_p->info[0].header)->romtexs;
      s->defaultTexXp = 0;
    }
  }
  obj->p_texidx = 0;
  obj->p_tex = 0;
  return obj;
}


void MBPsysSetPTex(mbnode *node, u32 mbidx) {
    PBGLOBAL *g;
    Psys *psys;

    psys = node->data.psys;
    g = pbg;
    psys->p_texidx = mbidx;
    psys->p_tex =
        &((PsysModelHeader *)g->model_p->info[mbidx >> 16].header)->romtexs[mbidx & 0xFFFF];
}


void MBPsysScalePParm(mbnode *node, s32 parm, f32 scale) {
    Psys *p = node->data.psys;
    if (p->e_phase > 1) {
        Errorf("Setting PSYS attribute after draw begins");
    } else if (parm >= 5) {
        Errorf("MBPsysSetPParm: parm %d too big");
    } else {
        p->p_parms[parm].v[0] *= scale;
        p->p_parms[parm].v[1] *= scale;
        p->p_parms[parm].v[2] *= scale;
        p->p_parms[parm].v[3] *= scale;
    }
}


void MBPsysSetPParm(mbnode *node, int parm, float a, float b, float c, float d) {
    Psys *p = node->data.psys;
    PsysDataView *tb = (PsysDataView *)psyspreset_list;
    float s, min, max, v;
    if (p->e_phase > 1) {
        Errorf("Setting PSYS attribute after draw begins");
        return;
    }
    if (parm >= 5) {
        Errorf("MBPsysSetPParm: parm %d too big");
        return;
    }
    s = tb->psi.ranges[parm].scale;
    min = tb->psi.ranges[parm].min;
    max = tb->psi.ranges[parm].max;
    v = a * s;
    if (v < min) v = min; else if (v > max) v = max;
    p->p_parms[parm].v[0] = v;
    v = b * s;
    if (v < min) v = min; else if (v > max) v = max;
    p->p_parms[parm].v[1] = v;
    v = c * s;
    if (v < min) v = min; else if (v > max) v = max;
    p->p_parms[parm].v[2] = v;
    v = d * s;
    if (v < min) v = min; else if (v > max) v = max;
    p->p_parms[parm].v[3] = v;
}


void MBPsysSetEAngle(mbnode *node, f32 a) {
    Psys *p = node->data.psys;
    if (p->e_phase > 1) {
        Errorf("Setting PSYS attribute after draw begins");
    } else if (a < 0.0f) {
        p->e_angle = -1.0f;
    } else if (a < 1.0f) {
        p->e_angle = 0.0f;
    } else if (a < 359.0f) {
        p->e_angle = (3.141592654 * a) / 360.0;
    } else {
        p->e_angle = -1.0f;
    }
}


void setAngle(Psys *psys, f32 a) {
    if (a < 0.0f) {
        psys->e_angle = (f32) -1.0f;
        return;
    }
    if (a < 1.0f) {
        psys->e_angle = (f32) 0.0f;
        return;
    }
    if (a < 359.0f) {
        psys->e_angle = (f32) ((3.141592654 * (f64) a) / 360.0);
        return;
    }
    psys->e_angle = (f32) -1.0f;
}

void MBPsysSetPSpeed(mbnode *node, f32 p_speed) {
    Psys *p = node->data.psys;
    if (p->e_phase > 1) {
        Errorf("Setting PSYS attribute after draw begins");
    } else {
        p->p_speed = (1.0 / 30.0) * p_speed;
    }
}

void MBPsysSetERate4(mbnode *node, f32 a, f32 b, f32 c, f32 d) {
    Psys *p = node->data.psys;
    if (p->e_phase > 1) {
        Errorf("Setting PSYS attribute after draw begins");
    } else {
        f64 scale = (1.0 / 30.0);
        p->e_rate.v[0] = scale * a;
        p->e_rate.v[1] = scale * b;
        p->e_rate.v[2] = scale * c;
        p->e_rate.v[3] = scale * d;
    }
}

void MBPsysSetPTime(mbnode *node, f32 p_life, f32 p_fade) {
    Psys *p = node->data.psys;
    f64 v;
    if (p->e_phase > 1) {
        Errorf("Setting PSYS attribute after draw begins");
        return;
    }
    v = 30.0 * p_life;
    p->p_life = (v < 1.0) ? 1.0 : ((v > 255.0) ? 255.0 : v);
    v = 30.0 * p_fade;
    p->p_fade = (v < 0.0) ? 0.0 : ((v > 255.0) ? 255.0 : v);
}


void MBPsysSetETime(mbnode *node, f32 e_life, f32 e_fade) {
    Psys *p = node->data.psys;
    f64 v;
    if (p->e_phase > 1) {
        Errorf("Setting PSYS attribute after draw begins");
        return;
    }
    v = 30.0 * e_life;
    p->e_life = (v < 1.0) ? 1.0 : ((v > 65535.0) ? 65535.0 : v);
    v = 30.0 * e_fade;
    p->e_fade = (v < 0.0) ? 0.0 : ((v > 65535.0) ? 65535.0 : v);
    p->flags &= ~1;
    if (e_life < 0.0f) {
        p->e_life = 0xFFFF;
        p->flags |= 2;
        return;
    }
    if (e_fade < 0.0f) {
        p->e_fade = 0xFFFF;
        p->flags |= 2;
    }
}


static inline void freeQueuedPsys(PsysDataView *b) {
    PsysModuleGlobals *x = &b->psi;
    Psys *n = x->removeQueue;
    Psys *next;
    while (n != NULL) {
        next = n->next;
        freePsys(n);
        n = next;
    }
    x->removeQueue = NULL;
    x->removed = 0;
}

static inline void startDebugPsys(PsysDataView *b, void *p) {
    PsysModuleGlobals *x = &b->psi;
    void *r = x->ndebug;
    if (r == NULL) {
        r = (void *)MBPsysSetDebugNode(0, 0);
    }
    x->debug_node = MBNewPsysDescrip(0, (s32)r, 0, p);
}

static inline void flushPendingDebugPsys(PsysDataView *b, PsysModuleGlobals *s) {
    void *p = s->ddebug;
    if (p != NULL) {
        startDebugPsys(b, p);
        s->ddebug = NULL;
    }
}

void MBPsysStartFrame(void) {
    PsysDataView *b = (PsysDataView *)psyspreset_list;
    PsysModuleGlobals *s = &b->psi;
    u32 t;
    u32 limit;

    if (!psys_last_ticks_init) {
        psys_last_ticks = 0;
        psys_last_ticks_init = 1;
    }
    if (!slow_mode_init) {
        slow_mode = 0;
        slow_mode_init = 1;
    }
    psys_num_rendered = 0;
    t = ticks_elapsed + 5000000;
    limit = 150000000;
    if (t > limit) {
        s->frame++;
        s->frameFrac = 0.0f;
        if (slow_mode <= 15) {
            slow_mode = 15;
        }
    } else if (slow_mode != 0) {
        s->frame++;
        s->frameFrac = 0.0f;
        if (slow_mode <= 15) {
            slow_mode--;
        }
    } else {
        s->frameFrac = (f32)t / 10000000.0f;
        s->frame += (s32)s->frameFrac;
        s->frameFrac -= (s32)s->frameFrac;
    }
    freeQueuedPsys(b);
    flushPendingDebugPsys(b, s);
    if (MBdebugTask != 0) {
        if (MBdebugTask == 1) {
            DiagMenuSaveThePsysNode = (s32)MBPsysFirework(0, MBPsysSetDebugNode(0, 0), dbg_fw_rate, dbg_fw_power, dbg_fw_count, dbg_fw_color0, dbg_fw_color1, dbg_fw_color2, dbg_fw_scale0, dbg_fw_scale1, dbg_fw_scale2);
        } else if (MBdebugTask == 2) {
            DiagMenuSaveThePsysNode = (s32)MBPsysFlame(0, MBPsysSetDebugNode(0, 0), NULL, 10.0f, dbg_flame_f2, dbg_flame_f3);
        }
        MBdebugTask = 0;
    }
    if (MBdebugFlag != 0) {
        MBdebugFlag = 0;
    }
}

void MBRemovePsys(u8 *node) {
    Psys *p;

    if (node == NULL) {
        return;
    }
    if ((s32)((mbnode *)node)->type != 0xE) {
        node = (u8 *)((mbnode *)node)->child;
    }
    if (node == NULL || (s32)((mbnode *)node)->type != 0xE) {
        Errorf("MBRemovePsys: Non psys node");
        return;
    }
    p = ((mbnode *)node)->data.psys;
    if (p->e_phase < 6) {
        p->e_phase = 6;
    }
}

void **listFindHandle(void *psys, void *plist) {
    Psys *node = (Psys *)psys;
    PsysList *list = (PsysList *)plist;
    Psys **link;

    for (link = &list->list; *link != NULL && *link != node; link = &(*link)->next) {
    }
    return (void **)link;
}

void freePsys(Psys *psys) {
    if (psys->node != NULL) {
        ((mbnode *)psys->node)->data.psys = NULL;
        MBRemoveNode((mbnode *)psys->node, 1);
        psys->node = NULL;
    }
    if (psys->worldname == NULL) {
        if (psys->p_lst != NULL) {
            freePsysMem(psys->p_lst);
            psys->p_lst = NULL;
        }
        freePsysMem(psys);
    }
}

void *allocPsysMem(s32 size, s32 id) {
    PsysMemPool *heap = &psi.pool;
    PsysMemBlock *start;
    PsysMemBlock *blk;
    PsysMemBlock *nb;
    PsysMemBlock *next;
    s32 bsize;
    s32 n;

    if (size <= 0 || size > (s32)heap->free_bytes) {
        return NULL;
    }
    start = heap->next;
    bsize = (size + 0x1F) & ~0xF;
    blk = start;
    for (;;) {
        if (blk->bytes >= bsize) {
            break;
        }
        blk = blk->next;
        if (blk == NULL) {
            blk = heap->frst;
        }
        if (blk == start) {
            return NULL;
        }
    }
    blk->id = id;
    if ((u32)(blk->bytes - bsize) > 0x130) {
        next = blk->next;
        nb = (PsysMemBlock *)((u8 *)blk + bsize);
        blk->next = nb;
        nb->prev = blk;
        nb->next = next;
        if (next != NULL) {
            next->prev = nb;
        } else {
            heap->last = nb;
        }
        heap->next = nb;
        nb->bytes = blk->bytes - bsize;
        blk->bytes = -bsize;
        heap->alloc_cnt++;
        heap->free_bytes -= bsize;
        return (u8 *)blk + 0x10;
    }
    if (blk->next == NULL) {
        heap->next = heap->frst;
    } else {
        heap->next = blk->next;
    }
    n = blk->bytes;
    blk->bytes = -n;
    heap->alloc_cnt++;
    heap->free_cnt--;
    heap->free_bytes -= n;
    return (u8 *)blk + 0x10;
}


void freePsysMem(void *ptr) {
    s32 err;
    PsysMemBlock *mnext;
    s32 n;
    PsysMemBlock *nextCopy;
    PsysMemBlock *next;
    PsysMemPool *heap;
    unsigned nextbytes;
    int size;
    PsysMemBlock *prev;
    PsysMemBlock *blk;
    s32 psize;

    heap = &psi.pool;
    blk = (PsysMemBlock *)((u8 *)ptr - 0x10);
    nextbytes = 0;
    psize = 0;
    size = -blk->bytes;
    next = blk->next;
    prev = blk->prev;
    mnext = next;
    if (next == NULL) {
        if (heap->last != blk) {
            err = 1;
            goto error;
        }
        if ((u8 *)blk + size != (u8 *)((u32)heap->addr + heap->pool_bytes)) {
            err = 0xB;
            goto error;
        }
    } else {
        mnext = next;
        if (blk != next->prev) {
            err = 2;
            goto error;
        }
        if (size != (u8 *)next - (u8 *)blk) {
            err = 3;
            goto error;
        }
        n = next->bytes;
        nextbytes = n;
        if (n <= 0) {
            if (n == 0) {
                err = 0xA;
                goto error;
            }
            mnext = NULL;
        }
    }
    if (prev == NULL) {
        prev = NULL;
        if (heap->frst != blk) {
            err = 4;
            goto error;
        }
    } else {
        psize = (s32)prev->next;
        if ((PsysMemBlock *)psize != blk) {
            err = 5;
            goto error;
        }
        psize = prev->bytes;
        if (psize <= 0) {
            if (psize == 0) {
                err = 9;
                goto error;
            }
            psize = -psize;
            prev = NULL;
        } else if (psize != (u8 *)blk - (u8 *)prev) {
            err = 6;
            goto error;
        }
    }
    heap->free_bytes += size;
    heap->free_cnt += 1;
    heap->alloc_cnt -= 1;
    if (mnext != NULL) {
        nextCopy = mnext->next;
        next = nextCopy;
        ((PsysMemBlock *)((u8 *)ptr - 0x10))->next = next;
        heap->next = (PsysMemBlock *)((u8 *)ptr - 0x10);
        if (next != NULL) {
            nextCopy->prev = (PsysMemBlock *)((u8 *)ptr - 0x10);
        } else {
            heap->last = (PsysMemBlock *)((u8 *)ptr - 0x10);
        }
        size += nextbytes;
        heap->free_cnt--;
    }
    if (prev != NULL) {
        prev->next = (next = blk->next);
        heap->next = prev;
        if (next != NULL) {
            next->prev = prev;
        } else {
            heap->last = prev;
        }
        blk = prev;
        size += psize;
        heap->free_cnt -= 1;
    }
    blk->bytes = size;
    blk->id = -1;
    return;
error:
    FatalErrorf("freePsysMem: bad free block. Error=%d", err);
}


void initPresetList(void) {
    s32 i;
    WorldPsys* e;
    u32 sum;
    u8* p;
    s32 n;

    if (preset_list_done_init == 0) {
        preset_list_done = 0;
        preset_list_done_init = 1;
    }
    if (preset_list_done == 0) {
        for (i = 8; i >= 0; i--) {
            if ((e = (WorldPsys*)((u32)&preset_list + i * sizeof(WorldPsys)))->version < 0x101) {
                e->checksum = 0;
                continue;
            }
            p = (u8*)e;
            sum = 0;
            n = sizeof(WorldPsys);
            while ((n -= 4) != 0) {
                if (p >= (u8*)e + 0x40 && p <= (u8*)e + 0x60) {
                    sum += *p++;
                    sum += *p++;
                    sum += *p++;
                    sum += *p++;
                } else {
                    sum += *(u32*)p;
                    p += 4;
                }
            }
            e->checksum = sum ^ 0xAAAA5555;
        }
        preset_list_done = 1;
    }
}

typedef struct {
    s32 bytes;
    s32 next;
    s32 prev;
    s32 id;
} PsysMemBlockWords;

typedef struct {
    s32 active_cnt;
    s32 active_list;
    s32 removeq_cnt;
    s32 removeq_list;
    s32 max_id;
    s32 current_time;
    f32 time_frac;
    s32 default_tex_a;
    s32 default_tex_xp;
    s32 world_bytes;
    s32 pool_bytes;
    s32 free_bytes;
    s32 free_cnt;
    s32 alloc_cnt;
    PsysMemBlockWords *addr;
    PsysMemBlockWords *frst;
    PsysMemBlockWords *last;
    PsysMemBlockWords *next;
    s32 global_dir_max;
    void *global_dir_lst;
    void *global_dir_use_lst;
} PsysInfoFlat;

typedef struct {
    u8 pad0[0x40];
    s32 active_cnt;
    s32 active_list;
    s32 removeq_cnt;
    s32 removeq_list;
    s32 max_id;
    s32 current_time;
    f32 time_frac;
    s32 default_tex_a;
    s32 default_tex_xp;
    s32 world_bytes;
    s32 pool_bytes;
    s32 free_bytes;
    s32 free_cnt;
    s32 alloc_cnt;
    PsysMemBlockWords *addr;
    PsysMemBlockWords *frst;
    PsysMemBlockWords *last;
    PsysMemBlockWords *next;
    s32 global_dir_max;
    void *global_dir_lst;
    void *global_dir_use_lst;
} PsysInfoFlatFromPresetList;


void MBInitPsys(void) {
    PsysDataView *g = (PsysDataView *)psyspreset_list;
    u32 *psize = &g->psi.pool.free_bytes;
    PsysModuleGlobals *m = &g->psi;
    s32 size;
    s32 *q;

    g->psi.list = NULL;
    g->psi.active = 0;
    g->psi.removeQueue = NULL;
    g->psi.removed = 0;
    g->psi.idCounter = 0;
    g->psi.defaultTexA = NULL;
    g->psi.defaultTexXp = NULL;
    g->psi.frame = 0;
    g->psi.frameFrac = 0.0f;
    *(s32 *)(psd + 20) = 0; /* psd's type is not recovered */
    g->psi.pool.world_bytes = 0;
    size = 120000;
    g->psi.pool.pool_bytes = size;
    *psize = size;
    g->psi.pool.free_cnt = 1;
    g->psi.pool.alloc_cnt = 0;
    g->psi.pool.addr = AllocMem(size);
    g->psi.pool.next = g->psi.pool.addr;
    g->psi.pool.frst = g->psi.pool.addr;
    g->psi.pool.last = g->psi.pool.addr;
    q = (s32 *)&g->psi.pool.next;
    q = *(s32 **)q;
    q[0] = *psize;
    q[1] = 0;
    q[2] = 0;
    q[3] = 0;
    if (m->maxEntries == 0) {
        m->maxEntries = 1023;
    }
    size = m->maxEntries;
    m->directionEntries = AllocMem(size * 12);
    m->positionUsage = AllocMem(size);
    memset(m->positionUsage, 0, size);
    initPresetList();
}
