#pragma opt_propagation off
/* game/ui/select.c: 0x8008c52c-0x800911c8, merged from 21 single-function units. */
#include "common.h"
/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#define ASM asm
#else
#define DECL_SECT(name)
#define WEAKFUNC
#define ASM
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */
/* ---- from game/options.h ---- */
#ifndef GAME_OPTIONS_H
#define GAME_OPTIONS_H

/* types.h: already included above */

/* Debug/game option words (Xbox shell3D.pdb struct OPTIONS, type 0x3f45,
 * size 0x30; the Xbox global is `Options`). The GameCube object is
 * gGameOptions (.bss 0x80257590, 0x30 bytes). */
typedef struct OPTIONS {
    /* 0x00 */ s32 no_damage;
    /* 0x04 */ s32 unlimited;
    /* 0x08 */ s32 gen_active;
    /* 0x0C */ s32 players;
    /* 0x10 */ s32 items;
    /* 0x14 */ s32 showcam;
    /* 0x18 */ s32 fly;
    /* 0x1C */ s32 showfps;
    /* 0x20 */ s32 showpos;
    /* 0x24 */ s32 startwave;
    /* 0x28 */ s32 testai;
    /* 0x2C */ s32 skip;
} OPTIONS;

extern OPTIONS gGameOptions;

#endif

/* ---- end game/options.h ---- */
/* ---- from game/controls.h ---- */
#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H

/* types.h: already included above */

/* Per-player assembled control state (Xbox shell3D.pdb struct PLAYERCONTROL,
 * type 0x6187, size 0x3C; every offset is verified by controls.c's own
 * accesses on the GameCube). The four records are `PlayerControl`. */
typedef struct PLAYERCONTROL {
    /* 0x00 */ u32 inactive;     /* clear/hold-off countdown */
    /* 0x04 */ s32 levels;       /* held buttons */
    /* 0x08 */ s32 edges;        /* new presses (new_* family reads) */
    /* 0x0C */ s32 repedges;     /* auto-repeat edges */
    /* 0x10 */ s32 specialdelay; /* special-move cooldown */
    /* 0x14 */ s32 special;      /* CheckSpecials result this frame */
    /* 0x18 */ s32 lastspecial;  /* last special id */
    /* 0x1C */ f32 joyang;       /* analog stick state */
    /* 0x20 */ f32 joymag;
    /* 0x24 */ f32 fireang;
    /* 0x28 */ f32 firemag;
    /* 0x2C */ s32 scheme;       /* enum CTRL_SCHEME: control scheme (SpecialData row) */
    /* 0x30 */ s32 rumble;       /* abHasActuator */
    /* 0x34 */ s32 autoaim;
    /* 0x38 */ s32 autoattack;
} PLAYERCONTROL;

extern PLAYERCONTROL PlayerControl[4];

#endif

/* ---- end game/controls.h ---- */
/* ---- from __va_arg.h ---- */
#ifndef __VA_ARG_H
#define __VA_ARG_H

/* types.h: already included above */

typedef struct __va_list_struct {
    char gpr;
    char fpr;
    char reserved[2];
    char* input_arg_area;
    char* reg_save_area;
} _va_list_struct;

typedef _va_list_struct __va_list[1];

#ifdef __cplusplus
extern "C" void* __va_arg(_va_list_struct*, u8);
#else
void* __va_arg(_va_list_struct*, u8);
#endif

#ifndef __MWERKS__
#define __builtin_va_info(...)
#define _var_arg_typeof(...)
#endif

// from defined-string in mwcceppc.exe:
// __builtin_va_info: initialize the __va_list_struct
// _var_arg_typeof: convert type to integer for __va_arg
#define __va_start(list, fmt) __builtin_va_info(&list)
#define __va_arg(list, type) (*((type*)__va_arg(list, _var_arg_typeof(type))))
#define va_start __va_start
#define va_arg __va_arg
#define va_end __va_end
#define va_list __va_list
#define __va_end(list) ((void)0)

#define __va_copy(a, b) (*(a) = *(b))

#endif /* __VA_ARG_H */

/* ---- end __va_arg.h ---- */
/* ---- from game/gamemode.h ---- */
#ifndef GAME_GAMEMODE_H
#define GAME_GAMEMODE_H

/*
 * e_mode -- the game-mode vocabulary held in the global `gGameMode`.
 *
 * Source of names + values: shell3D.pdb "enum e_mode", see
 * research/xbox_symbols/misc.h.  Every value below was re-verified against
 * that dump verbatim (the dump spells them in decimal; the hex spelling here
 * is the same value in the form the GC target disassembly compares against),
 * and the declaration order is the PDB's own -- note MG_WORLD_SELECT precedes
 * MG_ROUND_START there, which is why they appear out of numeric order.
 *
 * The mode id carries its group in the high bits: 0x8000 marks the
 * attract-loop modes (MA_*) and 0x4000 the in-game modes (MG_*), which is why
 * the code tests `gGameMode & 0x8000` / `& 0x4000` to classify a mode without
 * listing its members.  The bare M_* ids are the ungrouped/base modes and the
 * low byte of a grouped id is its M_* counterpart (MG_SHOP 0x4012 -> M_SHOP
 * 18), so the three families are one numbering scheme, not three.
 *
 * This header holds no prototypes and no aggregate types: it is pure enum
 * text, so adopting it is a value-identity respelling that constant-folds and
 * is byte-neutral by construction
 * (claim.law.raw-offset-form-supplies-value-identity-not-addressing-shape).
 * It is deliberately NOT the place for a gamemain.h with declarations -- see
 * claim.gamemode-enum-needs-a-header-owner.20260831.v1.
 */
enum e_mode {
    M_CREDITS         = 0,
    M_TITLEMOVIE      = 1,
    M_MOVIE           = 2,
    M_INSTRUCT        = 3,
    M_SCREEN2D        = 4,
    M_CONTEST         = 5,
    M_DEMO            = 6,
    M_HSTABLE         = 7,
    M_FLYBY           = 8,
    M_TITLESCREEN     = 9,
    M_VIEWMENU        = 10,
    M_PLAYER_SELECT   = 11,
    M_ROUND_START     = 12,
    M_WORLD_SELECT    = 13,
    M_GAMEMOVIE       = 14,
    M_MAPSCREEN       = 15,
    M_PLAY            = 16,
    M_VICTORY         = 17,
    M_SHOP            = 18,
    M_LEVEL_ADVANCE   = 19,
    M_OVER            = 20,
    M_ENDING          = 21,
    M_STATS           = 22,
    M_GWIZ_SPEECH     = 23,
    M_CHAR_MANAGEMENT = 24,

    MA_CREDITS        = 0x8000,
    MA_TITLEMOVIE     = 0x8001,
    MA_MOVIE          = 0x8002,
    MA_INSTRUCT       = 0x8003,
    MA_SCREEN2D       = 0x8004,
    MA_CONTEST        = 0x8005,
    MA_DEMO           = 0x8006,
    MA_HSTABLE        = 0x8007,
    MA_FLYBY          = 0x8008,
    MA_TITLESCREEN    = 0x8009,
    MA_VIEWMENU       = 0x800A,

    MG_PLAYER_SELECT  = 0x400B,
    MG_WORLD_SELECT   = 0x400D,
    MG_ROUND_START    = 0x400C,
    MG_GAMEMOVIE      = 0x400E,
    MG_MAPSCREEN      = 0x400F,
    MG_PLAY           = 0x4010,
    MG_VICTORY        = 0x4011,
    MG_SHOP           = 0x4012,
    MG_LEVEL_ADVANCE  = 0x4013,
    MG_OVER           = 0x4014,
    MG_ENDING         = 0x4015,
    MG_STATS          = 0x4016,
    MG_GWIZ_SPEECH    = 0x4017
};

/*
 * Family-bit masks for the groups described above.
 *
 * DERIVATION (from the enum values alone, then corroborated at every use
 * site).  Partitioning all 49 e_mode constants by their high bits gives a
 * clean, disjoint three-way split with no exceptions:
 *
 *   bit 0x8000 set : exactly the 11 MA_* ids, MA_CREDITS(0x8000) through
 *                    MA_VIEWMENU(0x800A) -- i.e. base ids 0..10.
 *   bit 0x4000 set : exactly the 13 MG_* ids, MG_PLAYER_SELECT(0x400B)
 *                    through MG_GWIZ_SPEECH(0x4017) -- i.e. base ids 11..23.
 *   neither set    : exactly the 25 bare M_* ids, 0..24.
 *   both set       : NO constant.  The two groups are disjoint, and no
 *                    grouped id's low bits collide with the other group's
 *                    (MA_* covers base 0..10, MG_* covers base 11..23), so
 *                    `& 0x8000` and `& 0x4000` each select one whole family
 *                    and nothing else.
 *
 * The names come from the enum's own prefixes -- MA_ = attract, MG_ = game --
 * not from an interpretation of behaviour; the use sites merely agree.  They
 * do: gamemain.c tests `& 0x8000` inside the attract-loop dispatch itself
 * (the MA_FLYBY arm's `attract_tail`) and to let a start press assign a
 * controller, and gauntworld.c writes `(gGameMode & 0x8000) && gGameMode !=
 * MA_DEMO && gGameMode != MA_INSTRUCT`, excluding two MA_* ids from the very
 * set the mask selects.  The `& 0x4000` sites are in-game-session work --
 * per-player display setup, shard checks, per-player timers.
 *
 * Spelled as macros rather than enumerators deliberately: an e_mode
 * enumerator would assert these masks are themselves modes (they are not),
 * and a macro expanding to the identical literal token keeps every converted
 * site byte-identical by construction rather than by constant folding.
 */
#define MODE_GROUP_ATTRACT 0x8000
#define MODE_GROUP_GAME    0x4000

#endif /* GAME_GAMEMODE_H */

/* ---- end game/gamemode.h ---- */
/* ---- from game/mbobject.h ---- */
#ifndef GAME_MBOBJECT_H
#define GAME_MBOBJECT_H

/*
 * mbobject.h - Midway "MB" 2D/scene-graph record structs.
 *
 * The MB layer draws menu-board / HUD / billboard content through a small set
 * of fixed-pool record types: textured 2D sprites ("blits"), instanced screen
 * polygons ("poly instances" + their vertex arena), a deferred alpha-sort draw
 * queue, and the shared scene-graph node (mbnode) every drawable hangs off of.
 *
 * Layouts are the Xbox shell3D PDB structs (blitinst / polyinst / PolyVert /
 * polyheader / mbnode, in research/xbox_symbols/misc.h), each field verified
 * offset-for-offset against the GameCube DOL asm (dtk-extracted mb_blit.o /
 * mb_objects.o / mb_poly.o via tools/gdl/fnasm.py). The GC and Xbox record
 * layouts are identical; the one GC-only type is MBObjEntry (the 0x4C
 * alpha-sort queue entry, which has no Xbox PDB counterpart).
 *
 * Sources:
 *   research/xbox_symbols/misc.h:
 *     blitinst   Size=0x38 (Id=2170)   -> MBBlit
 *     polyinst   Size=0x24 (Id=3299)   -> PolyInstance
 *     PolyVert   Size=0x20 (Id=3336)   -> PolyVert
 *     polyheader Size=0x10 (Id=3339)   -> PolyHeader
 *     mbnode     Size=0x80 (Id=3249)   -> MBObject
 *     enum MBNODE_TYPE (Id near 15236) -> MBNodeType
 *   GC asm (offset verification, fnasm.py on the mb_* TUs):
 *     MBCreateBlit / MBNewObject / DrawSortObjectsSub / AddDistObject
 *     MBNewPoly / MBPolyInstUpdateTex / DoPolyInst
 *
 * NonMatching TUs that model these records inline today:
 *   src/game/mb/mb_blit.c    (MBBLIT / MBNODE)
 *   src/game/mb/mb_objects.c (MBObject / MBObjEntry)
 *   src/game/mb/mb_poly.c    (PolyVert / PolyInstance / PolyHeader / PolyContext)
 */

/* types.h: already included above */

struct MBBlit;
struct MBObject;
struct PolyVert;
struct PolyInstance;
struct PolyHeader;

/* Xbox: enum MBNODE_TYPE. The mbnode "type" byte (+0x52) selects both the
 * scene-graph behaviour and, for leaf nodes, which member of MBNodeData is
 * live. Verified in DrawSortObjectsSub (type read via lbz+extsb, compared to
 * 2 / 12 / 14) and in the MBNewNode(...) node-alloc calls across the MB TUs
 * (blit=13, object=2, poly=10). */
typedef enum MBNodeType {
    MB_EMPTY_NODE        = 0,
    MB_NULL_NODE         = 1,
    MB_OBJECT_NODE       = 2,
    MB_ALPHATREE_NODE    = 3,
    MB_NOALPHASORT_NODE  = 4,
    MB_DRAW_SPECIAL_NODE = 5,
    MB_MESH_OBJECT_NODE  = 6,
    MB_SORT_OBJECTS_NODE = 7,
    MB_DIST_OBJECTS_NODE = 8,
    MB_PSYS_DRAW_NODE    = 9,
    MB_POLY_NODE         = 10,
    MB_POLY_SHADOW_NODE  = 11,
    MB_OBJECT_BLIT_NODE  = 12,
    MB_BLIT_NODE         = 13,
    MB_PSYS_NODE         = 14,
    MB_FONT_NODE         = 15
} MBNodeType;

/*
 * One 2D blit (textured screen quad). Xbox: struct blitinst, Size=0x38.
 * GC-verified in MBCreateBlit: pool stride 56 (0x38), flags@0, tex@0x04=-1,
 * argb[4]@0x1C, prev@0x2C, next@0x30, node@0x34; the owning node's list head
 * lives in mbnode.data.blit (+0x70). flags bit1 (0x2) = live/removed marker
 * (tested via rlwinm.,30,30), bit6 (0x40) = hidden-from-window-reproject.
 */
typedef struct MBBlit {
    /* 0x00 */ u32 flags;
    /* 0x04 */ s32 tex_idx;          /* texture handle, init -1 */
    /* 0x08 */ s16 x;                /* screen x */
    /* 0x0A */ s16 y;                /* screen y */
    /* 0x0C */ u32 z;                /* depth / scale (fp -> u32) */
    /* 0x10 */ u16 width;
    /* 0x12 */ u16 height;
    /* 0x14 */ u16 s_left;           /* texcoord rect */
    /* 0x16 */ u16 s_right;
    /* 0x18 */ u16 t_top;
    /* 0x1A */ u16 t_bot;
    /* 0x1C */ u32 argb[4];          /* four corner colors, init 0x80808080 */
    /* 0x2C */ struct MBBlit* prev;
    /* 0x30 */ struct MBBlit* next;
    /* 0x34 */ struct MBObject* node;/* owning scene-graph (BLIT_NODE) */
} MBBlit;                            /* 0x38 */

/*
 * One screen-poly vertex. Xbox: struct PolyVert, Size=0x20.
 * GC-verified in MBNewPoly / MBPolyInstUpdateTex: arena stride 32 (0x20),
 * s@0x18 / t@0x1A written via sth, used@0x1C written via sth. pos[0..2] are
 * model-space x/y/z; pos[3] is the projection clip scratch (mb_poly's sClip).
 */
typedef struct PolyVert {
    /* 0x00 */ f32 pos[4];           /* model-space xyz + clip-w scratch */
    /* 0x10 */ u16 x;                /* projected screen x (12.4) */
    /* 0x12 */ u16 y;                /* projected screen y (12.4) */
    /* 0x14 */ u32 z;                /* projected screen z / clip flag */
    /* 0x18 */ u16 s;                /* texcoord s (fixed point) */
    /* 0x1A */ u16 t;                /* texcoord t (fixed point) */
    /* 0x1C */ u16 used;             /* 1 = active vertex */
    /* 0x1E */ u16 dummy;
} PolyVert;                          /* 0x20 */

/*
 * One poly instance (tri/quad). Xbox: struct polyinst, Size=0x24.
 * GC-verified in MBNewPoly / DoPolyInst: nverts@0 read via lha (signed),
 * hide@0x02 read via lhz (UNSIGNED - so u16, matching prior matching-work
 * notes), tex@0x04, argb@0x08, zmod@0x0C / dzmod@0x0E stored via sth,
 * vertidx@0x10, verts@0x14, prev@0x18, next@0x1C, header@0x20.
 * (mb_poly.c's reconstruction labelled 0x0C/0x0E "texW"/"span"; the
 *  authoritative PDB names are zmod/dzmod, and DoPolyInst uses dzmod as the
 *  running tex/z-offset advance.)
 */
typedef struct PolyInstance {
    /* 0x00 */ s16 nverts;           /* vertex count: 3=tri, 4=quad */
    /* 0x02 */ u16 hide;             /* nonzero = hidden */
    /* 0x04 */ s32 tex_idx;          /* texture id, -1 = none */
    /* 0x08 */ u32 argb;             /* packed color */
    /* 0x0C */ s16 zmod;             /* z-sort modifier */
    /* 0x0E */ s16 dzmod;            /* delta-z / draw advance */
    /* 0x10 */ s32 vertidx;          /* first vertex index in the arena */
    /* 0x14 */ struct PolyVert* verts;
    /* 0x18 */ struct PolyInstance* prev;
    /* 0x1C */ struct PolyInstance* next;
    /* 0x20 */ struct PolyHeader* header;
} PolyInstance;                      /* 0x24 */

/*
 * Poly-instance list header + its vertex arena. Xbox: struct polyheader,
 * Size=0x10. GC-verified in MBCreatePolyHeader / MBNewPoly: polys@0 (list
 * head), vertlist@0x04 (base into the shared vertex pool), maxverts@0x08,
 * numverts@0x0C.
 */
typedef struct PolyHeader {
    /* 0x00 */ struct PolyInstance* polys;
    /* 0x04 */ struct PolyVert* vertlist;
    /* 0x08 */ s32 maxverts;
    /* 0x0C */ s32 numverts;
} PolyHeader;                        /* 0x10 */

/*
 * Leaf-node payload union at mbnode+0x70. Xbox: mbnode.data is a union of
 * { polyheader* poly; blitinst* blit; PSYS* psys; }. On GC an OBJECT_NODE
 * stores its resolved rom-object/texture pointer in the same slot (mb_objects
 * derefs it at +4 / +8), so a generic member is included for that case.
 */
typedef union MBNodeData {
    struct PolyHeader* poly;         /* POLY_NODE / POLY_SHADOW_NODE */
    struct MBBlit*     blit;         /* BLIT_NODE / OBJECT_BLIT_NODE list head */
    void*              psys;         /* PSYS_NODE */
    void*              romobj;       /* OBJECT_NODE resolved rom object/texture */
} MBNodeData;

/*
 * The shared MB scene-graph node. Xbox: struct mbnode, Size=0x80.
 * Every drawable (object, blit list, poly list, particle system) is an mbnode;
 * mb_objects.c calls it "MBObject", mb_blit.c "MBNODE", mb_poly.c "PolyContext"
 * - they are the same 0x80 record viewed through different leaf payloads.
 * GC-verified in MBNewObject / DrawSortObjectsSub / AddDistObject:
 *   type@0x52 (signed byte: MBNodeType), zsort_add@0x54, flags@0x60,
 *   index@0x6C, data@0x70.
 */
typedef struct MBObject {
    /* 0x00 */ f32 mat[4][4];        /* local transform */
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8  type;             /* MBNodeType */
    /* 0x53 */ u8  alpha;
    /* 0x54 */ f32 zsort_add;        /* per-node sort-key bias */
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8  tex_shift_idx;
    /* 0x5F */ u8  extra_byte;
    /* 0x60 */ u32 flags;            /* draw / category flag bits */
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;
    /* 0x6C */ u32 index;            /* rom object index / node index */
    /* 0x70 */ MBNodeData data;      /* leaf payload (poly/blit/psys/romobj) */
    /* 0x74 */ struct MBObject* parent;
    /* 0x78 */ struct MBObject* child;
    /* 0x7C */ struct MBObject* next;
} MBObject;                          /* 0x80 */

/*
 * One deferred alpha-sort draw-queue entry. GC-only (no Xbox PDB struct):
 * the psys/dist/sort queues in mb_objects.c are fixed arrays of this record.
 * GC-verified in AddDistObject: array stride 76 (0x4C); key@0x40 (float),
 * obj@0x44, page@0x48; CopyMat4(mtx, e) fills the 0x40-byte transform.
 */
typedef struct MBObjEntry {
    /* 0x00 */ f32 mtx[16];          /* 4x4 transform */
    /* 0x40 */ f32 key;              /* sort key (camera distance / explicit z) */
    /* 0x44 */ struct MBObject* obj;
    /* 0x48 */ u32 page;             /* blit / texture page */
} MBObjEntry;                        /* 0x4C */

#endif /* GAME_MBOBJECT_H */

/* ---- end game/mbobject.h ---- */
/* ---- from game/player.h ---- */
#include "game/player.h"

/* ---- end game/player.h ---- */

/* Never cast a live u8* player-record pointer to Player* at these call
 * sites -- MWCC's addressing for a walked/multi-field-touching base
 * regresses under a typed alias (see claim.law.multifield-alias-defeats-
 * indexed-addressing) while a bare offsetof()-computed displacement on the
 * raw pointer constant-folds to the identical literal pre-codegen (see
 * claim.law.offsetof-fused-immediate-counter). offsetof() is only used to
 * name a verified include/game/player.h field; never introduce a Player*
 * lvalue alongside it. */
#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* ---- boss-requirement table (this TU, .data 0x80121DD8, 12 x 0x24) ---- */
typedef struct BossRuneReq {
    s32 boss;      /* +0x00 */
    char letter;   /* +0x04 */
    f32 angle;     /* +0x08 */
    s32 _0c;
    s32 beatFlag;  /* +0x10 */
    s32 numRunes;  /* +0x14 */
    s32 _18;
    s32 _1c;
    s32 _20;
} BossRuneReq;     /* 0x24 */

/* ---- select-screen state (small data / bss, shared other TUs) ---- */
extern s32 gSelMenuResetA;
extern s32 gSelMenuResetB;
extern s32 select_load_done;   /* load-in-progress flag */
extern s32 select_model;   /* async load handle      */
extern s32 gDemoMode;
extern u32 active_player_mask;   /* active-player bit mask */
extern s32 gCardState;   /* per-(port+slot) card state (3=ready) */
extern s32 gCardPresent;   /* per-(port+slot) card-present flag    */
extern u8 gCardDirSlots[];  /* vmu dir-info rows, 132B per (port,slot) */
/* sel_file_items: per-player file-entry menu table, declared below */
s32 get_vmu_directory(s32 a, s32 b);
extern s32 gLevelBeatenWorld;   /* front-end screen id (8 = in-game shop?) */
extern s32 gLevelBeatenLevel;   /* front-end sub-state                     */
extern char* player_sumner_desc; /* the Sumner hidden-character tag  */
s32 vmu_directory_exists();
extern s32 gGameMode;
extern char* player_color_uc[]; /* per-class texture-name pointer table  */
extern volatile u32 pbLoad;
void PlayerModel(s32 player);
void setup_player_display(s32 player);
void hide_select_blits(s32 arg0, s32 flag);

typedef struct StrBlock4 {
    char* s[4];
} StrBlock4;
extern s32 mtap_state[2]; /* mtap port status */
extern Player gPlayers[4]; /* 4-player array, stride 0x335C (game/player.h) */
extern s32 sel_msg_y;

extern s32  new_menu_accept(s32 plyr, s32 allow_start);
extern void new_player(s32 i);
void setup_tex(s32 id, s32 slot, s32 flags, s32 hide, const char* fmt, ...);

/* menu structures (game/ui/options.c) */
typedef struct OPTITEM {
    char *text;    /* 0x00 item label (NULL terminates the array) */
    s32 code;      /* 0x04 selection code returned by do_optmenu */
    s32 dy;        /* 0x08 extra line spacing */
    char *text2;   /* 0x0C second label part (drawn after " ~ ") */
    u32 rgb;       /* 0x10 per-item color (flags & 0x200) */
    s32 draw_y;    /* 0x14 last drawn y */
    s32 draw_xend; /* 0x18 last drawn end x */
    s32 on;        /* 0x1C radio/checked state */
    s32 value;     /* 0x20 item value; < 0 = disabled (greyed) */
} OPTITEM;         /* 0x24 */

typedef struct OPTNODE {
    u8 pad0[0x30];
    f32 pos[3];
    u8 pad3C[4];
    f32 scale[3];
} OPTNODE;

typedef struct OPTMENU {
    s32 state;         /* 0x00 menu state id, copied to options_state */
    f32 title_scale;   /* 0x04 */
    char *title;       /* 0x08 */
    s32 x;             /* 0x0C */
    s32 y;             /* 0x10 */
    s32 w;             /* 0x14 */
    s32 h;             /* 0x18 */
    OPTITEM *items;    /* 0x1C */
    s32 flags;         /* 0x20 1=Back 2=Select 4=Change 8=Center ... */
    s32 prompt_y;      /* 0x24 */
    s32 *rgb_off;      /* 0x28 */
    s32 *rgb_on;       /* 0x2C */
    s32 *rgb_hi;       /* 0x30 */
    f32 scale;         /* 0x34 */
    char *icon;        /* 0x38 */
    f32 icon_scale;    /* 0x3C */
    s32 icon_dx;       /* 0x40 */
    char *blit_name;   /* 0x44 */
    s32 bx;            /* 0x48 */
    s32 by;            /* 0x4C */
    s32 bw;            /* 0x50 */
    s32 bh;            /* 0x54 */
    char *burn_name;   /* 0x58 */
    s32 ux;            /* 0x5C */
    s32 uy;            /* 0x60 */
    s32 uw;            /* 0x64 */
    s32 uh;            /* 0x68 */
    s32 active;        /* 0x6C */
    s32 finish_timer;  /* 0x70 */
    s32 sel;           /* 0x74 */
    s32 player;        /* 0x78 */
    s32 time;          /* 0x7C */
    s32 font;          /* 0x80 */
    s32 num_items;     /* 0x84 */
    OPTNODE *icon_node;/* 0x88 */
    u32 *anim;         /* 0x8C message/anim block: first word is the node */
    u8 anim_rest[0x44];
    s32 icon_y;        /* 0xD4 */
    s32 icon_t;        /* 0xD8 */
    void *title_blit;  /* 0xDC */
    void *burn_blit;   /* 0xE0 */
    s32 burn_frames;   /* 0xE4 */
} OPTMENU;             /* 0xE8 */

/* 36-byte option-list record used by the load/save sub-menus (VMU file
 * entries, memcard-slot entries, etc.); verified stride and field offsets
 * against target asm in setup_vmu_entries/sel_set_choice. This is the same
 * 0x24-byte layout as OPTITEM (game/ui/options.c): text@0, code@4, dy@8,
 * value@0x20 -- confirmed by shared semantics (code values 1000-1005 match
 * the do_optmenu() return codes switched on throughout this file; value<0
 * means disabled, matching OPTITEM.value's documented "< 0 = disabled"
 * meaning). text2/rgb/draw_y/draw_xend/on (OPTITEM 0xC-0x1F) are never
 * touched by this TU's dynamic list construction and stay as padding. */
typedef OPTITEM VmuMenuEntry;

/* file-local view: per-slot select blit entry, 12 bytes (handle, mode,
 * timer) -- same layout documented above serve_blits(). */
typedef struct BlitEntry {
    void* handle;
    s32 mode;
    s32 timer;
} BlitEntry;

/* file-local view: the static placement table inside the select-menu data
 * page (sel_xpos), 11 entries of 12 bytes starting at page+0x20 -- one
 * entry per BlitEntry slot, same index and same stride.  Verified entirely
 * in-TU: init_player_select's build loop and serve_blits' animate loop both
 * step j<11 with a 12-byte stride and read exactly +0x20/+0x24/+0x28 off the
 * entry; the first field is summed with the per-player x shift (*xp) before
 * MBCreateBlit/mbBlitCalcWidth's x argument, the second feeds the y
 * argument, and the third is float-converted into mbBlitCvtCoord/
 * mbBlitCalcWidth's scale argument.  Entries 9 and 10 are additionally
 * addressed directly (page+140.. / page+152..) alongside their matching
 * BlitEntry handles at blits+108 / blits+120.  Never cast a live pointer to
 * this type -- it exists only to feed offsetof() so the raw page/pe pointer
 * keeps its fused-immediate displacement addressing (see claim.law.
 * multifield-alias-defeats-indexed-addressing). */
typedef struct BlitPlacement {
    s32 x;      /* +0x00 (page+0x20) blit x, before the per-player *xp shift */
    s32 y;      /* +0x04 (page+0x24) blit y                                  */
    s32 scale;  /* +0x08 (page+0x28) blit scale, converted to f32 at use     */
} BlitPlacement;

/* file-local view of the ROM texture header MBRomTexPtr() returns; only the
 * two fields this TU reads are named.  Same offsets and field names as the
 * MBTextureDef reconstruction already verified in game/mb/mb_blit.c (width
 * 0x0A, height 0x0C) -- reused verbatim rather than introducing a third
 * spelling for one record (mb_struct.c calls it MBRomTexture, mb_poly.c
 * TexInfo).  Only used to feed offsetof(); never cast a live pointer. */
typedef struct MBTextureDef {
    u8 _pad00[0x0A];
    u16 width;   /* +0x0A */
    u16 height;  /* +0x0C */
} MBTextureDef;
extern MBTextureDef* MBRomTexPtr(s32 tex);

/* file-local view of the per-class progression slot update_class_attr reads:
 * a 24-byte record array based at the player record + 0x0A90 and indexed by
 * the selected class (`expslot = pl + sel * 24 + 2704`).  Stride, base and
 * every field offset are verified in-TU from that expression and the four
 * stat reads.  These bytes fall inside include/game/player.h's pad_0A88 run,
 * which this pass is not permitted to split -- hence a file-local view.
 * offsetof() use only.
 *
 * Names are the Xbox PDB record `P_SAVE_ATTS` (research/xbox_symbols
 * xbox_structs.tsv, Size=24 == this record's GC stride).  The identification
 * is corroborated four ways and does not rest on the size alone:
 *   - +0x00 `exp` was already recovered in-TU before this pass, from
 *     ExpToLevel(*(s32*)expslot) and the `*(s32*)expslot > 0` guard;
 *   - the record is size-exact at 0x18 against the GC stride of 24;
 *   - the PDB's four `*_add` stat-bonus fields land exactly on this TU's
 *     four f32 reads at +0x08/+0x0C/+0x10/+0x14;
 *   - the PDB declaration order (fight/armor/magic/speed) EXPLAINS the
 *     otherwise-arbitrary permutation this TU applies when filling stats[]
 *     (0,2,3,1): the display order is fight/speed/armor/magic, so the
 *     mapping below is forced rather than chosen.  A wrong record would
 *     not reproduce that permutation.
 * `health` at +0x04 is the one field this TU never dereferences: its offset
 * is fixed by the size-exact layout but the name is PDB-only, unverified
 * against GC behaviour.  Widths stay as the pre-existing reconstruction had
 * them (every access goes through its own cast). */
typedef struct P_SAVE_ATTS {
    s32 exp;         /* +0x00 experience, fed to ExpToLevel() */
    s32 health;      /* +0x04 PDB name only -- not read in this TU */
    f32 fight_add;   /* +0x08 -> stats[0] */
    f32 armor_add;   /* +0x0C -> stats[2] */
    f32 magic_add;   /* +0x10 -> stats[3] */
    f32 speed_add;   /* +0x14 -> stats[1] */
} P_SAVE_ATTS;       /* size 0x18 */

/* file-local view of the HEAD of the persistent per-player save block, which
 * begins at include/game/player.h's `name[8]` (Player + 0x0A80) and whose
 * body continues into the pad_0A88 run this pass may not split.  Names are
 * the Xbox PDB record `P_SAVE` (xbox_structs.tsv); only the head is modelled
 * here, because the GC block is NOT layout-identical to Xbox's further in --
 * Xbox P_SAVE_STUFF is 596 bytes where GC's PlayerCharSave is 240, so the
 * `stuff[]` region and everything after it diverges and is deliberately
 * excluded from this view.
 *
 * The head mapping rests on four GC-verified anchors, not on the PDB alone:
 *   +0x00 name[8]     == player.h's already-verified `name` member;
 *   +0x08 last_alttype - game/player.c writes `(s16)p->character` to
 *                        Player+0x0A88, exactly a "last alt(ernate) type";
 *   +0x0C class_unlock - the three sites converted below test it as
 *                        `1 << (class - 8)`, i.e. a per-class unlock bitmask,
 *                        which is precisely what the PDB name asserts;
 *   +0x10 atts[]       - Player+0x0A90 stride 24, matched offset-and-stride
 *                        by P_SAVE_ATTS above (itself size-exact).
 *   +0x0B saved        - the two menu-accept sites gate sel_step 1-vs-0 on
 *                        this byte being non-zero, i.e. "has save data",
 *                        which is what the PDB name asserts.
 * last_color/leveltot are carried to keep the offsets honest; this TU never
 * dereferences them, so those two names remain PDB-only. */
typedef struct P_SAVE_HEAD {
    char name[8];        /* +0x00 == offsetof(Player, save.name) */
    s16  last_alttype;   /* +0x08 -> Player + 0x0A88 */
    u8   last_color;     /* +0x0A PDB name only -- not read in this TU */
    u8   saved;          /* +0x0B -> Player + 0x0A8B; GC-corroborated: the
                          * two menu-accept sites gate sel_step 1-vs-0 on
                          * it, i.e. "this player has save data" */
    u16  class_unlock;   /* +0x0C -> Player + 0x0A8C */
    u16  leveltot;       /* +0x0E PDB name only -- not read in this TU */
    /* +0x10 P_SAVE_ATTS atts[]; -> Player + 0x0A90, see above */
} P_SAVE_HEAD;

/* file-local view of the fields of OPTMENU (game/ui/options.c, verified
 * 0xE8-byte struct) actually touched by this TU's per-player menu blocks
 * (do_player_select/setup_sel_menu/sel_set_choice all pass an OPTMENU* to
 * show_optmenu/do_optmenu/remove_optmenu/start_optmenu_nostack). Never cast
 * a live pointer to this type -- it exists only to feed offsetof() so the
 * raw base pointer keeps its fused-immediate-displacement addressing (see
 * claim.law.multifield-alias-defeats-indexed-addressing /
 * offsetof-fused-immediate-counter). Only fields this TU reads/writes are
 * named; the rest of OPTMENU's 0xE8 bytes are left as padding. */
typedef struct OptMenuLayout {
    s32 state;         /* 0x00 == OPTMENU.state */
    u8 _pad04[8];
    s32 x;             /* 0x0C == OPTMENU.x */
    s32 y;             /* 0x10 == OPTMENU.y */
    u8 _pad14[8];
    void* items;       /* 0x1C == OPTMENU.items (OPTITEM*) */
    u8 _pad20[20];
    f32 scale;         /* 0x34 == OPTMENU.scale */
    u8 _pad38[0x34];
    s32 active;         /* 0x6C == OPTMENU.active */
    u8 _pad70[4];
    s32 sel;            /* 0x74 == OPTMENU.sel */
    u8 _pad78[12];
    s32 num_items;      /* 0x84 == OPTMENU.num_items */
} OptMenuLayout;

/* ---- audio / front-end (other TUs) ---- */
extern void AudioWelcome(s32 pidx, s32 flag);
extern void AudioWelcomeBack(s32 pidx, s32 flag);
extern void change_player(s32 i, s32 type);
extern char player_desc_uc[][4]; /* 4-char class name table */
extern void AudioSelectReset(void);
extern void AudioStopSelect(void);
extern void init_titlescreen(void);
extern void init_attract_mode(s32 mode);
extern void LoadTowerAndSelect();
extern void remove_player_geo(int a);
extern void msgInit(void);
extern int  saveFileSize();
extern void AudioSelect(s32 code);
extern void AudioCursorSelect(void);
extern void AudioCursorChar(void);
extern void AudioBuzzer(void);

/* ---- text / MB blit library (other TUs) ---- */
extern int  sprintf(char* buf, const char* fmt, ...);
extern int  vsprintf(char* buf, const char* fmt, va_list ap);
extern int  strncmp(const char* a, const char* b, unsigned long n);
extern void DrawGlowText(s32 x, s32 y, char* txt, f32 scale);
extern s32 DrawNormalText(char* txt, u8 font, f32 scale);
extern s32 DrawTextKeepScale(s32 x, s32 y, s32 font, s32 color, f32 scale, char* txt);
extern char* GetStringText(s32 id, s32 sub, s32 mode);
extern void* MBNewTempBlit(void* tex, int x, int y, int w, int h);
extern int  MBCreateBlit(int a, int b, int c, int d, int e, int f);
extern s32 MBOX_FindTexture_Err(char* name, s32* out, s32 err);
extern void mbBlitInit3414(void* blit, s32 hide);
extern void mbBlitProject(void* blit, s32 w, s32 h);
extern void mbInitBlitEntry(void* blit, s32 tex, s32 frame);
extern void mbBlitUpdateEntry(void* blit, u32 mask, u32 set);
extern void MBBlitSetAlpha(void* blit, s32 alpha);
extern void MBBlitSetColor4(void* blit, u32 a, u32 b, u32 c, u32 d);
extern void* memcpy(void* dst, const void* src, unsigned long size);
extern void ClearPlayerControl(s32 player, s32 code);
extern void start_optmenu_nostack(void* menu, s32 player);

/* ---- async-load primitives (other TUs) ---- */
extern int  MBOX_BGLoadModelStart(void* name, int a);
extern int  MBOX_BGLoadModelDone(void);
extern void LockModels(int a);

/* ===== auto/text_8008C52C.c ===== */
/* Functions from 0x8008C52C to 0x8008C5CC, found by decomp-toolkit. */
#include "common.h"

/* ---- declarations used by the functions below ---- */
extern s32 psel_load_audio;   /* select-audio countdown */
extern s32 psel_abort_req;   /* leave-select flag */
extern s32 psel_idle_frames;   /* all-idle frame counter */
extern s32 psel_save_delay;   /* save-list debounce timer */
extern s32 save_file_size;   /* required save file size */
extern s32 aux_sel_active;   /* in-select flag */
extern s32 sFlags;         /* demo / cpu-select flags */
extern s64 gControllerButtons; /* 64-bit; low half aliases sFlags */
extern s32 gClockStepTicks;
extern s32 gFrameTicks;
extern void show_optmenu();
extern s32 do_optmenu(void* menu, s32 serve);
extern void remove_optmenu(void* menu);
extern s32 saveExists(void);
extern char* strcpy(char* dst, const char* src);
extern void clear_player(s32 i, s32 mode);
extern void abort_player(s32 i);
extern s32 set_hidden_player(u8* pl);
extern void InitGetName(s32 player);
extern s32  DoGetName(s32 player);   /* -1 skipped, 1 done */
extern s32 saveMount(s32 chan, s32 slot, s32 mode);
extern u8 MemCardCreateGaunt(s32 chan, s32 slot);
extern void set_directory_refresh_flags(s32 mask);
extern s32 LoadGauntWorldDone(s32 a, s32 b);  /* async card-op poll */
extern s32 PlayerLoadSaveFile(s32 i, s32 file);
extern s32 PlayerWriteSaveFile(s32 i, s32 file);
extern void add_vmu_file(s32 chan, s32 slot, s32 file, char* name, s32 flags,
                         s32 cls);
extern s32 ShowLoading(void);   /* front-end mode poll */
extern void EndTower(void);  /* front-end teardown */
extern void WritePlayerInfo(s32 i);
extern s32 saveGetFreeBytes(s32 chan, s32 handle);
extern void LoadPlyrData(s32 player, s32 pad, s32 mode);
void setup_sel_menu(s32 player, s32 mode);
void init_player_change(s32 idx, s32 arg1);
s32 setup_file_entries(Player* pl, s32 fromLoad);
s32 verify_vmu_file_ok(Player* pl, s32 v);
s32 other_players_next_level(s32 idx);
void setup_vmu_entries(void);
s32 serve_blits(s32 player);
void update_class_attr(s32 player);
void update_class_spec(s32 player);
void do_sel_menu(s32 player, s32 type);
s32 LimitSeltype(Player *p, s32 sel, s32 step);
extern s32 sel_msg_dy;
extern f32 sel_msg_scale;
extern s32 sel_namemsg_y;
extern s32 sel_vmumsg_dy;
extern s32 sel_msg_font;
extern s32 save_file_size;
extern void* button_d_tex;
extern void* button_u_tex;
extern void* button_r_tex;
extern void* button_l_tex;
extern void* button_tri_tex;
extern void* button_x_tex;
s32 sel_set_choice(s32 player, s32 mode);
extern s32 sel_attr_pos[2];
extern s32 sel_attr_text_font;
extern f32 sel_attr_text_scale;
extern s32 sel_attr_text_dy;
extern s32 sel_attr_lvl_y;
extern f32 sel_attr_lvl_scale;
extern s32 sel_attr_lvl_font;
extern void* gPlyrData[4];
extern s32 ExpToLevel(s32 exp);
extern void* MBOX_FindTexture(char* name, s32 mode);
extern void player_store_in_save(u8* pl);
extern void init_targets(void);
extern void InitCamera(s32 mode);
extern s32 gGameBusy;
extern s32 level_exit_code;
extern s32 good_wiz_exit_timer;
extern s32 gRecordWorldLevel;
extern s32 welcome_timer;
extern s32 psel_abort_req;
extern s32 psel_idle_frames;
extern s32 psel_save_delay;
extern s32 lbl_80344BC8;
extern s32 psel_load_audio;
extern s32 lbl_80344B90;
extern s32 lbl_80344B94;
extern s32 lbl_80344B98;
extern s32 lbl_80344B9C;
extern s32 lbl_80344BA0;
extern s32 lbl_80344BA4;
extern s32 sLastWorldLevel;
extern void AllocMBMem(void);
extern void InitErrors(s32 startLine, s32 count);
extern void towerUpdateCurWorldObj(void);
extern void PlayersRestoreHealth(void);
extern void mbBlitCvtCoord(void* blit, f32 c);
extern void mbBlitCalcWidth(void* blit, s32 x, s32 w, f32 h);

/* ------------------------------------------------------------------ */
/* select.c data (.data 0x80121688-0x80121F88, .bss 0x80284878)       */
/* ------------------------------------------------------------------ */

s32 check_active_players(void);
static s32 sel_xpos[4] = { 0x000, 0x080, 0x100, 0x180 };
static u32 sel_color[4] = { 0x00FFFF80, 0x008080FF, 0x00FF8080, 0x0080FF80 };
static BlitPlacement sel_bg_pos[11] = {
    { 0x00, 0x000, 9 },
    { 0x00, 0x100, 9 },
    { 0x00, 0x000, 8 },
    { 0x00, 0x01C, 7 },
    { 0x00, 0x01C, 6 },
    { 0x00, 0x0A0, 5 },
    { 0x00, 0x0A0, 4 },
    { 0x40, 0x0A0, 4 },
    { 0x08, 0x110, 4 },
    { 0x00, 0x000, 3 },
    { 0x00, 0x100, 3 },
};
static char* sel_attr_tex[4] = {
    "selscrn_strength", "selscrn_armor", "selscrn_magic", "selscrn_speed",
};
static char* const sel_attr_name[4] = { "STRENGTH", "ARMOR", "MAGIC", "SPEED" };
static char* sel_class_name[16] = {
    "WARRIOR", "VALKYRIE", "WIZARD", "ARCHER", "DWARF", "KNIGHT", "SORCERESS", "JESTER",
    "MINOTAUR", "FALCONESS", "JACKAL", "TIGRESS", "OGRE", "UNICORN", "MEDUSA", "HYENA",
};
static s32 sel_rgb_off[3] = { 0xB4, 0x32, 0x0A };
static s32 sel_rgb_on[3] = { 0xFF, 0xFF, 0xFF };
static s32 sel_rgb_hi[3] = { 0x82, 0x00, 0xEA };
static OPTITEM sel_items_new[3] = {
    { "New", 1000 },
    { "Load", 1001 },
    { 0 },
};
static OPTITEM sel_items_change[6] = {
    { "Save", 1002 },
    { "Change", 1003 },
    { "Load", 1001 },
    { "Quit", 1004 },
    { "Done", 1005 },
    { 0 },
};
static OPTITEM sel_items_yesno[3] = {
    { "Yes", 1006 },
    { "No", 1007 },
    { 0 },
};
static OPTMENU sel_menu[4] = { 0 };
static OPTMENU sel_menu_tmpl = {
    0, 1.0f, 0, -64, -128, -1, -1, sel_items_new, 0xC00, 0,
    sel_rgb_off, sel_rgb_on, sel_rgb_hi, 0.667f, 0, 0.033f, -16,
};
BossRuneReq bossRuneReqTable[12] = {
    { 11, 'P', 3.1415927f, 0, 0x6, 2, 0x0, 0x0, 0x2 },
    { 2, 'M', -2.443461f, 0, 0x8, 1, 0x0, 0x0, 0x4 },
    { 7, 'L', -1.7453293f, 1, 0x180, 2, 0x0, 0x0, 0x20 },
    { 1, 'C', -1.0471976f, 1, 0x1, 1, 0x0, 0x0, 0x1 },
    { 4, 'F', -0.34906584f, 1, 0x200, 1, 0x0, 0x0, 0x40 },
    { 9, 'I', 0.34906584f, 2, 0x30, 2, 0x0, 0x0, 0x8 },
    { 3, 'D', 1.0471976f, 2, 0x40, 1, 0x0, 0x0, 0x10 },
    { 10, 'N', 1.7453293f, 2, 0xC00, 2, 0x0, 0x0, 0x80 },
    { -1, 'X', 2.443461f, 3, 0xFFFF, 0, 0xFF, 0x0, 0x0 },
    { 5, 'X', 1.3962634f, 3, 0x0, 0, 0x0, 0x0, 0x100 },
    { 8, 'X', 2.443461f, 3, 0x1000, 1, 0x3FF, 0xFFF, 0x400 },
    { 6, 'X', -2.7925267f, 3, 0x0, 0, 0x1FF, 0xFFF, 0x200 },
};

static BlitEntry sel_blits[4][11];
static OPTITEM sel_file_items[4][9];
static OPTITEM sel_vmu_items[1];
static char sel_vmu_buf[0x5C];

/* .sdata (Xbox PDB names in comments) */
s32 sel_attr_pos[2] = { 0x54, 0xA2 };  /* sel_attr_pos */
s32 sel_attr_text_font = 7;                  /* sel_attr_text_font */
f32 sel_attr_text_scale = 0.5f;               /* sel_attr_text_scale */
s32 sel_attr_text_dy = 16;                 /* sel_attr_text_dy */
s32 sel_attr_lvl_y = 0x124;              /* sel_attr_lvl_y */
f32 sel_attr_lvl_scale = 1.2f;               /* sel_attr_lvl_scale */
s32 select_model = -1;                 /* select model load handle */
s32 sel_msg_y = 100;
s32 sel_msg_dy = 10;                 /* sel_msg_dy */
f32 sel_msg_scale = 1.2f;               /* sel_msg_scale */
s32 sel_namemsg_y = 0xB4;
s32 sel_vmumsg_dy = -8;
s8 letter[4] = { 'A', 'B', 'C', 'D' }; /* letter */

/* .sbss (MWCC lays these out in reverse definition order) */
s32 lbl_80344BC8;
s32 sel_msg_font;   /* sel_msg_font */
s32 select_load_done;
s32 sel_attr_lvl_font;   /* sel_attr_lvl_font */
s32 save_file_size;   /* save_file_size */
s32 psel_save_delay;
s32 psel_load_audio;   /* psel_load_audio? */
s32 psel_idle_frames;
s32 psel_abort_req;
s32 lbl_80344BA4;
s32 lbl_80344BA0;
s32 lbl_80344B9C;
s32 lbl_80344B98;
s32 lbl_80344B94;
s32 lbl_80344B90;

/* Xbox PDB: useable_class (inlined on GC) */
static inline s32 useable_class(Player *p, s32 cls) {
    if (cls < 8) {
        return TRUE;
    }
    if (p->save.class_unlock & (1 << (cls - 8))) {
        return TRUE;
    }
    return FALSE;
}

/* ===== auto/text_80090D6C.c ===== */
typedef struct {
    u8 _pad00[4];
    s32 tex;
} MBBlitView_80090D6C;

static inline f32 pulseScale80090D6C(s32 t) {
    if (t >= 0x20) {
        t = 0x20 - (t & 0x1F);
    }
    return 1.0 + 0.025 * t;
}

static inline s32 clampMax80090D6C(s32 v, s32 max) {
    if (v > max) {
        return max;
    }
    return v;
}

s32 serve_blits(s32 player) {
    s32 i;
    s32 count = 0;
    MBBlitView_80090D6C *obj;

    for (i = 0; i < 11; i++) {
        obj = sel_blits[player][i].handle;
        switch (sel_blits[player][i].mode) {
        case 0:
            break;
        case 1:
            sel_blits[player][i].mode = 0;
            sel_blits[player][i].timer = 0;
            mbBlitInit3414(obj, 1);
            break;
        case 3: {
            MBTextureDef *tex = MBRomTexPtr(obj->tex);
            s32 w = tex->width;
            s32 h = tex->height;
            f32 scale;

            sel_blits[player][i].timer = (sel_blits[player][i].timer + 1) & 0x3F;
            scale = pulseScale80090D6C(sel_blits[player][i].timer);
            {
                s32 nw = w * scale;
                s32 nh = h * scale;
                BlitPlacement *s = &sel_bg_pos[i];

                mbBlitCalcWidth(obj, s->x - nw / 2 + sel_xpos[player],
                            s->y - nh / 2, s->scale);
                mbBlitProject(obj, nw, nh);
            }
            break;
        }
        case 2: {
            s32 sx;
            s32 t;
            s32 v;
            s32 x;

            sel_blits[player][i].timer += gFrameTicks;
            t = sel_blits[player][i].timer;
            v = t * t;
            x = sel_xpos[player] + (sx = v / 8);
            sx = sel_bg_pos[i].x;
            mbBlitCalcWidth(obj, sx + x, v + t * 3, sel_bg_pos[i].scale);
            MBBlitSetAlpha(obj, v);
            mbBlitProject(obj, 0x80, 0x100 - v);
            if (v >= 0x100) {
                sel_blits[player][i].mode = 0;
                sel_blits[player][i].timer = 0;
                mbBlitInit3414(obj, 1);
            } else {
                mbBlitInit3414(obj, 0);
            }
            count++;
            break;
        }
        case 6:
        case 7: {
            s32 t;
            s32 v;

            t = (sel_blits[player][i].timer += gFrameTicks) >> 1;
            if (sel_blits[player][i].mode == 7) {
                t -= 0x10;
                if (t < 0) {
                    t = 0;
                }
            }
            v = t * t;
            MBBlitSetAlpha(obj, v);
            if (v >= 0x100) {
                sel_blits[player][i].mode = 0;
                sel_blits[player][i].timer = 0;
                mbBlitInit3414(obj, 1);
            }
            count++;
            break;
        }
        case 4: {
            s32 t;
            s32 v;
            MBTextureDef *tex;
            s32 w;
            s32 h;
            f32 scale;

            t = (sel_blits[player][i].timer += gFrameTicks) >> 1;
            tex = MBRomTexPtr(obj->tex);
            v = t * t;
            w = tex->width;
            h = tex->height;
            scale = (0x100 - v) / 256.0f;
            {
                s32 nw = w * scale;
                s32 nh = h * scale;

                mbBlitCalcWidth(obj, w / 2 + sel_bg_pos[i].x - nw / 2 + sel_xpos[player],
                            h / 2 + sel_bg_pos[i].y - nh / 2, sel_bg_pos[i].scale);
                mbBlitProject(obj, nw, nh);
            }
            if (v >= 0x100) {
                sel_blits[player][i].mode = 0;
                sel_blits[player][i].timer = 0;
                mbBlitInit3414(obj, 1);
            }
            count++;
            break;
        }
        case 5: {
            s32 t;
            s32 sq;
            s32 v;

            t = (sel_blits[player][i].timer += gFrameTicks) >> 1;
            sq = t * t;
            v = sq;
            if (sq > 0x100) {
                v = 0x100;
            }
            MBBlitSetAlpha(obj, 0x100 - v);
            if (v >= 0x100) {
                sel_blits[player][i].mode = 0;
                sel_blits[player][i].timer = 0;
            }
            count++;
            break;
        }
        }
    }
    return count;
}

/* ===== auto/text_80090C34.c ===== */
void setup_tex(s32 a, s32 b, s32 flags, s32 arg3, const char *fmt, ...) {
    va_list args;
    char buf[32];
    BlitEntry *e;
    s32 r;

    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    va_end(args);
    r = MBOX_FindTexture_Err(buf, 0, 1);
    e = &sel_blits[a][b];
    mbInitBlitEntry(e->handle, r, 0);
    mbBlitInit3414(e->handle, arg3);
    mbBlitProject(e->handle, -1, -1);
    mbBlitUpdateEntry(e->handle, -1, flags);
    MBBlitSetAlpha(e->handle, 0);
    if (flags & 0x4000) {
        MBBlitSetColor4(e->handle, 0x80808080, 0x80808080, 0x80808080, 0x80808080);
    }
}

/* ===== auto/text_80090B6C.c ===== */

void hide_select_blits(s32 arg0, s32 arg1) {
    s32 start;
    BlitEntry *e;
    s32 i;
    s32 j;
    s32 end;

    if (arg0 < 0) {
        start = 0;
        end = 3;
    } else {
        start = end = arg0;
    }
    for (i = start; i <= end; i++) {
        for (j = 0; j < 11; j++) {
            void *h;
            e = &sel_blits[i][j];
            if ((h = e->handle) != 0) {
                if (arg1 != 0 || (j > 1 && j < 9)) {
                    mbBlitInit3414(h, 1);
                } else {
                    mbBlitInit3414(h, 0);
                }
                e->mode = 0;
            }
        }
    }
}

/* ===== auto/text_800907B4.c ===== */
/* auto/text_800907B4.c: init_player_select from sabishii-bit's draft of init_player_select (game/ui/select.c): their file with the other functions removed, names mapped to this project's symbols. */
/*
 * select.c -- GCN SELECT.OBJ (shell3D.pdb module .\Release\SELECT.OBJ).
 *
 * The player / character-select front-end. do_player_select() is the top
 * level state machine (called from game/game/gamemain.c and the attract
 * sequencer); it drives the per-player class picker do_sel_menu(), the
 * boss-rune requirement queries used by the "good wizard" auxscreen, and the
 * asynchronous tower/geometry load that primes the select scene.
 *
 * GC emits this TU with the two large drivers (do_player_select, do_sel_menu)
 * near the low end of the range and the small blit/query helpers after them --
 * NOT clean reverse shell3D source order, so functions are mapped behaviorally
 * and confirmed against the PDB roster rather than by position.
 *
 * Text range 0x8008C52C-0x800911C8 (NonMatching: the final DOL links the
 * original bytes for this range via the splits.txt claim; these bodies exist
 * only so the unit compiles and objdiff has something to diff against). The
 * camera/world scene helpers just below (0x8008BF88-0x8008C52C) belong to the
 * world system (gauntworld caller), not this TU.
 *
 * Function map (GCN addr -> shell3D name; confidence):
 *   0x8008C52C reset_sel_menu       (G) zero sel-menu state globals            [med]
 *   0x8008C53C GetBossNumRunes      (G) boss-req table getter, field 0x14=count[high]
 *   0x8008C584 GetBossBeatFlag      (G) boss-req table getter, field 0x10=flags[high]
 *   0x8008C5CC do_player_select     (G) top-level select state machine         [high]
 *   0x8008E340 LimitSeltype         (L) clamp/wrap class index, skip locked    [high]
 *   0x8008E3BC init_player_change              welcome-back blit (AudioWelcome[Back])
 *   0x8008E4F4 do_sel_menu          (L) per-player class picker (16x from above)[high]
 *   0x8008F768 setup_file_entries              save-name compare helper (strncmp)
 *   0x8008F914 verify_vmu_file_ok              small select helper
 *   0x8008F984 setup_vmu_entries              save-slot text formatter ("SLOT %d")
 *   0x8008FA70 setup_sel_menu              load/save sub-menu state (jumptable)
 *   0x8008FC5C sel_set_inactive              tiny select helper
 *   0x8008FC78 sel_set_choice              select-blit serve/update
 *   0x8008FE70 other_players_next_level              per-player select-state getter (+0x830)
 *   0x8008FED4 check_active_players              small select helper
 *   0x8008FF58 SelectLoadDone        (G) async-load completion poll            [med]
 *   0x8008FFB0 SelectLoadStart       (G) kick off async tower/geo load         [med]
 *   0x8008FFF0 update_class_attr              class-stat text draw (~update_class_attr)
 *   0x80090450 update_class_spec              class-spec draw (~update_class_spec)
 *   0x800907B4 init_player_select    (G) enter/init the select screen          [high]
 *   0x80090B6C hide_select_blits              blit-init helper (mbBlitInit3414)
 *   0x80090C34 setup_tex              blit text printf (vsprintf/mbInitBlit)
 *   0x80090D6C serve_blits              blit build/project helper (jumptable)
 */

/* Enter / initialise the select screen. */

void init_player_select(s32 mode)
{
    s32 i;
    s32 j;
    Player* p;
    u8 _spare[32];

    AudioStopSelect();
    save_file_size = saveFileSize();
    gGameMode = MG_PLAYER_SELECT;
    gGameBusy = 0;
    level_exit_code = 0;
    good_wiz_exit_timer = 0;
    gRecordWorldLevel = -1;
    welcome_timer = 0;
    psel_abort_req = 0;
    psel_idle_frames = 0;
    psel_save_delay = 0;
    if (mode == 1) {
        towerUpdateCurWorldObj();
        PlayersRestoreHealth();
    }
    for (i = 0, p = gPlayers; i < 4; i++, p++) {
        if (!(active_player_mask & (1 << i))) {
            abort_player(i);
        }
        p->index = i;
        if (p->state == 4) {
            p->state = 1;
        }
        if (mode == 2 && p->state == 5) {
            p->state = 2;
            p->motion_state = 1;
        }
        if (p->state == 1) {
            p->state = 3;
            player_store_in_save((u8*)p);
            remove_player_geo(i);
        }
    }
    if (mode == 0) {
        msgInit();
    }
    lbl_80344BC8 = 0;
    init_targets();
    psel_load_audio = 0;
    if (mode != 0) {
        AudioSelectReset();
        psel_load_audio = 4;
    }
    InitErrors(2, -1);
    LoadTowerAndSelect();
    InitCamera(0);
    check_active_players();
    for (i = 0, p = gPlayers; i < 4; i++, p++) {
        for (j = 0; j < 11; j++) {
            sel_blits[i][j].handle = (void*)MBCreateBlit(0, 0, sel_bg_pos[j].x + sel_xpos[i], sel_bg_pos[j].y, -1, -1);
            mbBlitInit3414(sel_blits[i][j].handle, 1);
            mbBlitCvtCoord(sel_blits[i][j].handle, sel_bg_pos[j].scale);
            sel_blits[i][j].mode = 0;
        }
        p->exit_dest = sLastWorldLevel;
        if (!(gGameOptions.skip & 1)) {
            setup_tex(i, 0, 0, 0, "S1_plyr%d", i + 1);
            setup_tex(i, 1, 0, 0, "S2_plyr%d", i + 1);
            setup_tex(i, 9, 0x4000, 0, "S1_border");
            setup_tex(i, 10, 0x4000, 0, "S2_border");
            update_class_spec(i);
        }
        mbBlitCalcWidth(sel_blits[i][9].handle, sel_bg_pos[9].x + sel_xpos[i], sel_bg_pos[9].y, sel_bg_pos[9].scale);
        mbBlitCalcWidth(sel_blits[i][10].handle, sel_bg_pos[10].x + sel_xpos[i], sel_bg_pos[10].y, sel_bg_pos[10].scale);
    }
    if (!(gGameOptions.skip & 1)) {
        lbl_80344B90 = 0;
        lbl_80344B98 = 0;
        lbl_80344B94 = 0;
        lbl_80344BA0 = 0;
        lbl_80344B9C = 0;
    }
    lbl_80344BA4 = 0;
    AllocMBMem();
}

/* Animate the per-player select blits (one 12-byte entry per slot: handle,
 * mode, timer).  Returns how many entries are still mid-animation. */

/* ===== auto/text_80090450.c ===== */
/* auto/text_80090450.c: update_class_spec from sabishii-bit's draft of update_class_spec (game/ui/select.c): their file with the other functions removed, names mapped to this project's symbols. */
/*
 * select.c -- GCN SELECT.OBJ (shell3D.pdb module .\Release\SELECT.OBJ).
 *
 * The player / character-select front-end. do_player_select() is the top
 * level state machine (called from game/game/gamemain.c and the attract
 * sequencer); it drives the per-player class picker do_sel_menu(), the
 * boss-rune requirement queries used by the "good wizard" auxscreen, and the
 * asynchronous tower/geometry load that primes the select scene.
 *
 * GC emits this TU with the two large drivers (do_player_select, do_sel_menu)
 * near the low end of the range and the small blit/query helpers after them --
 * NOT clean reverse shell3D source order, so functions are mapped behaviorally
 * and confirmed against the PDB roster rather than by position.
 *
 * Text range 0x8008C52C-0x800911C8 (NonMatching: the final DOL links the
 * original bytes for this range via the splits.txt claim; these bodies exist
 * only so the unit compiles and objdiff has something to diff against). The
 * camera/world scene helpers just below (0x8008BF88-0x8008C52C) belong to the
 * world system (gauntworld caller), not this TU.
 *
 * Function map (GCN addr -> shell3D name; confidence):
 *   0x8008C52C reset_sel_menu       (G) zero sel-menu state globals            [med]
 *   0x8008C53C GetBossNumRunes      (G) boss-req table getter, field 0x14=count[high]
 *   0x8008C584 GetBossBeatFlag      (G) boss-req table getter, field 0x10=flags[high]
 *   0x8008C5CC do_player_select     (G) top-level select state machine         [high]
 *   0x8008E340 LimitSeltype         (L) clamp/wrap class index, skip locked    [high]
 *   0x8008E3BC init_player_change              welcome-back blit (AudioWelcome[Back])
 *   0x8008E4F4 do_sel_menu          (L) per-player class picker (16x from above)[high]
 *   0x8008F768 setup_file_entries              save-name compare helper (strncmp)
 *   0x8008F914 verify_vmu_file_ok              small select helper
 *   0x8008F984 setup_vmu_entries              save-slot text formatter ("SLOT %d")
 *   0x8008FA70 setup_sel_menu              load/save sub-menu state (jumptable)
 *   0x8008FC5C sel_set_inactive              tiny select helper
 *   0x8008FC78 sel_set_choice              select-blit serve/update
 *   0x8008FE70 other_players_next_level              per-player select-state getter (+0x830)
 *   0x8008FED4 check_active_players              small select helper
 *   0x8008FF58 SelectLoadDone        (G) async-load completion poll            [med]
 *   0x8008FFB0 SelectLoadStart       (G) kick off async tower/geo load         [med]
 *   0x8008FFF0 update_class_attr              class-stat text draw (~update_class_attr)
 *   0x80090450 update_class_spec              class-spec draw (~update_class_spec)
 *   0x800907B4 init_player_select    (G) enter/init the select screen          [high]
 *   0x80090B6C hide_select_blits              blit-init helper (mbBlitInit3414)
 *   0x80090C34 setup_tex              blit text printf (vsprintf/mbInitBlit)
 *   0x80090D6C serve_blits              blit build/project helper (jumptable)
 */

void update_class_spec(s32 player)
{
    u8* blitBase = (u8*)sel_blits;
    u8* pl = (u8*)gPlayers + player * 0x335C;
    s32 boff;
    u8* eWeap;
    u8* eB;
    u8* eC;
    u8* eD;
    u8* eA;
    s32 state;
    s32 cls;
    s32 spec;
    s32 known;
    char* qfmt;
    char* extra;
    char* texName;
    u8 unused[40];
    StrBlock4 tmp;
    u8 pad[8];

    PlayerModel(player);
    setup_player_display(player);
    setup_tex(player, 2, 0, 0, "S12_WEAP_%s",
              player_desc_uc[*(s32*)(pl + offsetof(Player, character)) & 7]);
    boff = player * 132;
    eWeap = blitBase;
    eWeap += boff;
    mbBlitProject(*(void**)(eWeap += 24), -1, 320);
    eA = blitBase;
    eA += boff;
    mbBlitInit3414(*(void**)(eA += 84), 1);
    eB = blitBase;
    eB += boff;
    mbBlitInit3414(*(void**)(eB += 72), 1);
    eC = blitBase;
    eC += boff;
    mbBlitInit3414(*(void**)(eC += 60), 1);
    eD = blitBase;
    eD += boff;
    mbBlitInit3414(*(void**)(eD += 96), 1);

    if (gGameMode == MG_PLAYER_SELECT) {
        state = *(s32*)(pl + offsetof(Player, state));
        if (state == 3) {
            return;
        }
        if (state < 3) {
            if (state >= 2) {
                goto substate;
            }
        }
        hide_select_blits(player, 0);
    }
    return;

substate:
    switch (*(s32*)(pl + offsetof(Player, motion_state))) {
    case 2:
        break;
    case 1:
        cls = *(s32*)(pl + offsetof(Player, character));
        if (cls == 2 && *(char**)(pl + offsetof(Player, hidden_code)) == player_sumner_desc) {
            setup_tex(player, 8, 0, 0, "SUM_NAME");
        } else {
            setup_tex(player, 8, 0, 0, "%s_NAME",
                      player_desc_uc[cls]);
        }
        break;
    case 0:
    case 3:
        hide_select_blits(player, 0);
        break;
    case 4:
        tmp = *(StrBlock4*)sel_attr_name;
        mbBlitInit3414(*(void**)eWeap, 1);
        spec = *(s32*)(pl + offsetof(Player, respawn_char));
        known = useable_class((Player*)pl, spec);
        if (known != 0) {
            texName = tmp.s[0];
            extra = player_color_uc[*(s32*)(pl + offsetof(Player, class_id))];
            qfmt = 0;
        } else {
            qfmt = "selscrn_questmark";
            extra = "shadw";
            texName = 0;
        }
        if (spec == 16) {
            setup_tex(player, 3, 0, 0, "S12_SUM");
        } else {
            setup_tex(player, 3, 0, 0, "S12_%s_%s",
                      player_desc_uc[spec], extra);
        }
        if (texName != 0) {
            char *name = player_desc_uc[*(s32*)(pl + offsetof(Player, respawn_char))];

            /* pbLoad is the unsigned frame counter, so this test is always
             * true; only its (volatile) read survives in the object code. */
            if (pbLoad >= 0) {
                setup_tex(player, 8, 0, 0, "%s_NAME", name);
            }
        } else {
            mbBlitInit3414(*(void**)eB, 1);
            mbBlitInit3414(*(void**)eC, 1);
            mbBlitInit3414(*(void**)eD, 1);
        }
        if (qfmt != 0) {
            setup_tex(player, 7, 0, 0, qfmt);
            *(s32*)(blitBase + boff + 7 * sizeof(BlitEntry) + offsetof(BlitEntry, mode)) = 3;
            *(s32*)(blitBase + boff + 7 * sizeof(BlitEntry) + offsetof(BlitEntry, timer)) = 0;
        } else {
            mbBlitInit3414(*(void**)eA, 1);
        }
        mbBlitInit3414(*(void**)eWeap, 1);
        break;
    }
}
/* Enter / initialise the select screen. */

/* Animate the per-player select blits (one 12-byte entry per slot: handle,
 * mode, timer).  Returns how many entries are still mid-animation. */

/* ===== auto/text_8008FFF0.c ===== */
typedef struct PlyrDataView_8008FFF0 {
    u8 _pad00[0x28];
    f32 fight_min;
    u8 _pad2C[0x30 - 0x2C];
    f32 speed_min;
    u8 _pad34[0x38 - 0x34];
    f32 armor_min;
    u8 _pad3C[0x40 - 0x3C];
    f32 magic_min;
} PlyrDataView_8008FFF0;

static inline void drawText8008FFF0(s32 x, s32 y, s32 font, char* text, f32 scale) {
    DrawTextKeepScale(x, y, font, 0xFFFFFF, scale, text);
}

void update_class_attr(s32 player) {
    s32 i;
    Player* p = &gPlayers[player];
    s32 y;
    s32 level;
    s32 right;
    s32 best;
    PlayerSaveAttributes* stats;
    s32 values[4];
    char buf[0x2C];
    s32 unused;

    LoadPlyrData(player, p->character, 0);
    if (p->level <= 0) {
        p->level = 1;
    }
    switch (p->state) {
    case 2:
        switch (p->motion_state) {
        case 4: {
            s32 index = p->respawn_char;

            if (useable_class(p, index)) {
                if (index == 16) {
                    stats = NULL;
                    for (i = 0; i < 4; i++) {
                        values[i] = 999;
                    }
                    level = 99;
                    best = -1;
                } else {
                    PlyrDataView_8008FFF0* info;
                    s32 bonus;
                    s32 max;

                    stats = &p->save.atts[index];
                    level = ExpToLevel(stats->exp);
                    LoadPlyrData(player, p->respawn_char, 0);
                    bonus = (level - 1) * 5;
                    info = gPlyrData[player];
                    values[0] = stats->fight_add + (info->fight_min + bonus);
                    values[1] = stats->speed_add + (info->speed_min + bonus);
                    values[2] = stats->armor_add + (info->armor_min + bonus);
                    values[3] = stats->magic_add + (info->magic_min + bonus);
                    for (i = 0; i < 4; i++) {
                        values[i] = values[i] < 999 ? values[i] : 999;
                    }
                    max = 0;
                    best = 0;
                    for (i = 0; i < 4; i++) {
                        if (values[i] > max) {
                            max = values[i];
                            best = i;
                        }
                    }
                }
                {
                    f32 scale = sel_attr_text_scale;
                    s32 ly;
                    s32 lx;

                    y = sel_attr_pos[1];
                    right = sel_xpos[player] + 0x51;
                    for (i = 0; i < 4; i++) {
                        char* name = GetStringText(0xA7, i, 0);
                        s32 x = right - DrawNormalText(name, 6, scale);

                        if (best == i) {
                            DrawGlowText(x, y - 2, name, scale);
                        } else {
                            drawText8008FFF0(x, y - 2, 6, name, scale);
                        }
                        x = sel_attr_pos[0] + sel_xpos[player];
                        sprintf(buf, "%03d", values[i]);
                        if (best == i) {
                            MBNewTempBlit(MBOX_FindTexture("ATT_GLOW", 0), x - 6, y - 6, 0x44, -1);
                        }
                        drawText8008FFF0(x, y, sel_attr_text_font, buf, scale);
                        y += sel_attr_text_dy;
                    }
                    ly = sel_attr_lvl_y;
                    lx = -(sel_xpos[player] + 0x40);
                    if (stats != NULL && stats->exp > 0) {
                        sprintf(buf, "Level %d", level);
                    } else {
                        sprintf(buf, "NEW");
                    }
                    DrawTextKeepScale(lx, ly, sel_attr_lvl_font, 0xFFFFFF, sel_attr_lvl_scale, buf);
                }
            }
            break;
        }
        case 1: {
            s32 ly = sel_attr_lvl_y;
            s32 lx = -(sel_xpos[player] + 0x40);

            sprintf(buf, "Level %d", ExpToLevel(p->exp));
            DrawTextKeepScale(lx, ly, sel_attr_lvl_font, 0xFFFFFF, sel_attr_lvl_scale, buf);
            break;
        }
        }
        break;
    }
}

/* ===== auto/text_8008FFB0.c ===== */
void SelectLoadStart(void) {
    if (select_model < 0) {
        select_load_done = 0;
        select_model = MBOX_BGLoadModelStart("select", -1);
    }
}

/* ===== auto/text_8008FF58.c ===== */
s32 SelectLoadDone(void) {
    if (select_load_done == 0) {
        if (MBOX_BGLoadModelDone() != 0) {
            LockModels(2);
            select_load_done = 1;
            return 1;
        }
        return 0;
    }
    return 2;
}

/* ===== auto/text_8008FED4.c ===== */

#pragma auto_inline on
s32 check_active_players(void) {
    s32 i;
    Player *p;
    s32 count;

    count = 0;
    new_menu_accept(-1, 1);
    p = gPlayers;
    i = 0;
    do {
        if (p->state == 0 && (active_player_mask & (1 << i))) {
            new_player(i);
            count++;
        }
        i++;
        p++;
    } while (i < 4);
    return count;
}
#pragma auto_inline reset

/* ===== auto/text_8008FE70.c ===== */
/* Functions from 0x8008FE70 to 0x8008FED4, found by decomp-toolkit. */
#include "common.h"

s32 other_players_next_level(s32 arg0) {
    Player *p = gPlayers;
    s32 i;

    for (i = 0; i < 4; i++, p++) {
        if (i != arg0 && (p->state == 1 || p->state == 4 || p->state == 5)) {
            return p->exit_dest;
        }
    }
    return gPlayers[arg0].exit_dest;
}

/* ===== auto/text_8008FC78.c ===== */

s32 sel_set_choice(s32 arg0, s32 mode) {
    OPTITEM *e;
    s32 result = -1;
    s32 i = 0;

    while (1) {
        e = &sel_menu[arg0].items[i];
        if (e->text == NULL) {
            break;
        }
        switch (e->code) {
        case 0x3E8:
            e->value = 0;
            break;
        case 0x3E9:
            if (gDemoMode != 0) {
                e->value = -1;
            } else if (gLevelBeatenWorld == 8 && gLevelBeatenLevel == 3) {
                e->value = -1;
            } else if (vmu_directory_exists() >= 1) {
                e->value = 0;
            } else {
                e->value = -1;
            }
            break;
        case 0x3EA:
            if (gDemoMode != 0) {
                e->value = -1;
            } else if (vmu_directory_exists() >= 1) {
                e->value = 0;
            } else {
                e->value = -1;
            }
            break;
        case 0x3EC:
            if (gLevelBeatenWorld == 8 && gLevelBeatenLevel == 3) {
                e->value = -1;
            } else {
                e->value = 0;
            }
            break;
        case 0x3EB:
            if (gLevelBeatenWorld == 8 && gLevelBeatenLevel == 3) {
                e->value = -1;
            } else if (gPlayers[arg0].hidden_code != NULL && gPlayers[arg0].hidden_code != player_sumner_desc) {
                e->value = -1;
            } else {
                e->value = 0;
            }
            break;
        case 0x3ED:
            e->value = 0;
            break;
        }
        if (e->value >= 0 && result < 0) {
            result = i;
        }
        i++;
    }
    return result;
}

/* ===== auto/text_8008FC5C.c ===== */
/* Functions from 0x8008FC5C to 0x8008FC78, found by decomp-toolkit. */
#include "common.h"

void sel_set_inactive(s32 arg0) {
    sel_menu[arg0].active = 0;
}

/* ===== auto/text_8008FA70.c ===== */

void setup_sel_menu(s32 id, s32 type) {
    s32 t;
    s32 i;

    ClearPlayerControl(id, 2);
    memcpy(&sel_menu[id], &sel_menu_tmpl, sizeof(OPTMENU));
    sel_menu[id].x -= sel_xpos[id];
    sel_menu[id].state = type;
    switch (type) {
    case 0:
        sel_menu[id].items = sel_items_new;
        sel_menu[id].sel = sel_set_choice(id, type);
        break;
    case 1:
        sel_menu[id].items = sel_items_change;
        sel_menu[id].sel = sel_set_choice(id, type);
        break;
    case 15:
        sel_menu[id].items = sel_items_yesno;
        sel_menu[id].sel = 1;
        sel_menu[id].y = sel_msg_y + 0x40;
        break;
    case 5:
    case 10:
        sel_menu[id].items = sel_vmu_items;
        sel_menu[id].x = sel_xpos[id] + 4;
        sel_menu[id].y = 0x46;
        sel_menu[id].scale = 0.6f;
        sel_menu[id].sel = 0;
        t = gPlayers[id].sel_card_chan + gPlayers[id].sel_card_slot;
        i = 0;
        while (1) {
            if (sel_vmu_items[i].text == 0) {
                break;
            }
            if (t + 1000 == sel_vmu_items[i].code) {
                sel_menu[id].sel = i;
                break;
            }
            i++;
        }
        break;
    case 8:
    case 13:
        sel_menu[id].items = sel_file_items[id];
        sel_menu[id].x = sel_xpos[id] + 8;
        sel_menu[id].y = 0x46;
        sel_menu[id].scale = 0.6f;
        sel_menu[id].sel = gPlayers[id].sel_file_cursor;
        if (sel_menu[id].sel < 0) {
            sel_menu[id].sel = 0;
        }
        break;
    }
    start_optmenu_nostack(&sel_menu[id], id);
}

/* ===== auto/text_8008F984.c ===== */
void setup_vmu_entries(void) {
    char *buf = sel_vmu_buf;
    s32 *state = mtap_state;
    s32 *res = &gCardPresent;
    s32 i;
    s32 n = 0;
    OPTITEM *e;

    for (i = 0; i < 1; i++) {
        if (gCardState == 3) {
            if (state[i] == 2) {
                sprintf(buf, " SLOT  %d%c", i + 1, letter[i]);
            } else if (i > 0) {
                continue;
            } else {
                sprintf(buf, " SLOT  %d", i + 1);
            }
            e = &sel_vmu_items[n];
            e->text = buf;
            e->code = 1000;
            if (res[i] == 1) {
                e->value = 0;
            } else {
                e->value = -1;
            }
            e->dy = 4;
            n++;
        }
    }
    sel_vmu_items[n].text = 0;
}

/* ===== auto/text_8008F914.c ===== */
/* Functions from 0x8008F914 to 0x8008F984, found by decomp-toolkit. */
#include "common.h"

s32 verify_vmu_file_ok(Player *arg0, s32 arg1) {
    s32 i;
    Player *p;
    s32 a = arg0->sel_card_chan;
    s32 b = arg0->sel_card_slot;

    for (i = 0; i < 4; i++) {
        p = &gPlayers[i];
        if (p != arg0 && p->state != 0 && p->sel_card_chan == a &&
            p->sel_card_slot == b && p->sel_file_cursor == arg1) {
            return FALSE;
        }
    }
    return TRUE;
}

/* ===== auto/text_8008F768.c ===== */

typedef struct {
    char unk0[8];
    char name[8];
} DirEntryView;

typedef struct {
    DirEntryView entries[8];
    s32 unk80;
} DirSlotView;

typedef struct {
    char unk0[8];
    char names[8][16];
} DirSlotNamesView;

s32 setup_file_entries(Player *arg0, s32 arg1) {
    s32 n;
    s32 a = arg0->sel_card_chan;
    s32 b = arg0->sel_card_slot;
    DirSlotView *p;
    s32 i;
    s32 failed;
    OPTITEM *e;
    s32 count;

    failed = 1;
    count = 0;
    if (*(&gCardState + arg0->sel_card_chan + arg0->sel_card_slot) == 1) {
        return -1;
    }
    if (*(&gCardState + a + b) == 3 && *(&gCardPresent + a + b) == 1) {
        n = get_vmu_directory(a, b);
        if (n < 0) {
            return 0;
        }
        p = &((DirSlotView (*)[1])gCardDirSlots)[a][b];
        for (i = 0; i < n; i++) {
            e = &sel_file_items[arg0->index][i];
            e->text = p->entries[i].name;
            e->code = i + 1000;
            e->value = 0;
            e->dy = 4;
            if (arg1 == 0) {
                if (strncmp(e->text, "Empty", 5) == 0) {
                    e->value = -1;
                } else {
                    failed = 0;
                }
            }
            if (verify_vmu_file_ok(arg0, i) == 0) {
                e->value = -1;
            }
            if (e->value == 0) {
                count++;
            }
        }
        sel_file_items[arg0->index][i].text = 0;
        if (arg1 == 0 && failed != 0) {
            return 0;
        }
        return 1;
    }
    return -2;
}

/* ===== auto/text_8008E4F4.c ===== */

#define TEXT(x, y, s) DrawTextKeepScale((x), (y), font, 0xFFFFFF, scale, (s))

void do_sel_menu(s32 player, s32 type) {
    s32 y_6;
    s32 x2_2;
    s32 new_var;
    s32 y_13;
    s32 state_12;
    s32 x1_2;
    s32 tx_2;
    s32 showSelect;
    s32 x;
    s32 state_14;
    s32 isSave_14;
    s32 y_7;
    s32 base_12;
    s32 y_5;
    s32 *pos;
    f32 scale;
    s32 y_12;
    char buf[32];
    s32 y_10;
    s32 y_14;
    s32 y_8;
    s32 state_6;
    s32 y_4;
    s32 x2_3;
    s32 line;
    s32 w;
    s32 h;
    s32 y_2;
    s32 font;
    s32 showBack;
    s32 y_3;
    s32 cnt_12;
    s32 base_6;
    Player *p;

    new_var = 8;
    line = sel_msg_dy;
    font = sel_msg_font;
    showSelect = 1;
    p = &gPlayers[player];
    pos = &sel_xpos[player];
    x = *pos;
    scale = sel_msg_scale;
    showBack = 0;
    w = 16.0f * sel_msg_scale;
    h = 16.0f * sel_msg_scale;

    switch (type) {
    case 0:
        showBack = 1;
    case 1:
        sel_set_choice(player, type);
        break;
    case 2: {
        DrawTextKeepScale(-(x + 0x40), 0x40, 6, 0xFFFFFF, 0.8f, "Enter");
        DrawTextKeepScale(-(x + 0x40), 0x5A, 6, 0xFFFFFF, 0.8f, "Your");
        DrawTextKeepScale(-(x + 0x40), 0x74, 6, 0xFFFFFF, 0.8f, "Name");
        line = 0x14;
        x2_2 = *pos + w;
        x2_2 += 0xA;
        x1_2 = x2_2 - w;
        y_2 = sel_namemsg_y;
        MBNewTempBlit(button_u_tex, x1_2, y_2, w, h);
        MBNewTempBlit(button_d_tex, x2_2, y_2, w, h);
        tx_2 = x2_2 + w + new_var;
        TEXT(tx_2, y_2 + 4, "Change");
        MBNewTempBlit(button_l_tex, x1_2, y_2 + 0x14, w, h);
        MBNewTempBlit(button_r_tex, x2_2, y_2 + 0x14, w, h);
        TEXT(tx_2, y_2 + 0x18, "Edit");
        MBNewTempBlit(button_x_tex, x2_2, y_2 + 0x28, w, h);
        TEXT(tx_2, y_2 + 0x2C, "Accept");
        MBNewTempBlit(button_tri_tex, x2_2, y_2 + 0x3C, w, h);
        TEXT(tx_2, y_2 + 0x40, "Cancel");
        showSelect = 0;
        break;
    }
    case 3: {
        y_3 = sel_namemsg_y + 0x34;
        x2_3 = x + w;
        x2_3 += 0xA;
        line = 0x14;
        MBNewTempBlit(button_l_tex, x2_3 - w, y_3, w, h);
        MBNewTempBlit(button_r_tex, x2_3, y_3, w, h);
        TEXT(x2_3 + w + new_var, y_3 + 4, "Change");
        if (useable_class(p, p->respawn_char)) {
            showSelect = 1;
        } else {
            showSelect = 0;
        }
        break;
    }
    case 5:
        if (p->sel_step == 0) {
            y_5 = sel_vmumsg_dy + sel_menu[player].y - line * 6;

            TEXT(-(x + 0x40), y_5, "Current");
            TEXT(-(x + 0x40), y_5 += line, "Character");
            TEXT(-(x + 0x40), y_5 += line, "Not Saved.");
            TEXT(-(x + 0x40), y_5 += line, "Load new");
            TEXT(-(x + 0x40), y_5 += line, "Character");
            TEXT(-(x + 0x40), y_5 += line, "Anyway?");
            break;
        }
    case 10: {
        y_10 = sel_vmumsg_dy + sel_menu[player].y - line * 3;

        TEXT(-(x + 0x40), y_10, "The");
        TEXT(-(x + 0x40), y_10 += line, "Memory");
        TEXT(-(x + 0x40), y_10 += line, "Card");
        TEXT(-(x + 0x40), y_10 += line, "in Slot A");
        TEXT(-(x + 0x40), y_10 += line, "will now be");
        TEXT(-(x + 0x40), y_10 += line, "accessed.");
        TEXT(-(x + 0x40), y_10 += line, "Do not touch");
        TEXT(-(x + 0x40), y_10 += line, "the");
        TEXT(-(x + 0x40), y_10 += line, "POWER Button");
        TEXT(-(x + 0x40), y_10 += line, "or the");
        TEXT(-(x + 0x40), y_10 += line, "Memory Card");
        showBack = 1;
        break;
    }
    case 7: {
        y_7 = sel_msg_y;

        TEXT(-(x + 0x40), y_7, "No Gauntlet");
        TEXT(-(x + 0x40), y_7 += line, "save data on");
        TEXT(-(x + 0x40), y_7 += line, "Memory");
        TEXT(-(x + 0x40), y_7 += line, "Card.");
        break;
    }
    case 8: {
        y_8 = sel_vmumsg_dy + sel_menu[player].y - line * 2;

        TEXT(-(x + 0x40), y_8, "Choose a");
        TEXT(-(x + 0x40), y_8 += line, "File to Load");
        showBack = 1;
        break;
    }
    case 13: {
        y_13 = sel_vmumsg_dy + sel_menu[player].y - line * 3;

        TEXT(-(x + 0x40), y_13, "Choose a");
        TEXT(-(x + 0x40), y_13 += line, "Location to");
        TEXT(-(x + 0x40), y_13 += line, "Write to");
        showBack = 1;
        break;
    }
    case 6: {
        state_6 = p->sel_step;
        base_6 = sel_msg_y;
        y_6 = base_6 - line * 5;

        switch (state_6) {
        case 0:
            TEXT(-(x + 0x40), y_6, "Unformatted");
            TEXT(-(x + 0x40), y_6 += line, "Memory");
            TEXT(-(x + 0x40), y_6 += line, "Card.");
            y_6 += line;
            TEXT(-(x + 0x40), y_6 += line, "Would you");
            TEXT(-(x + 0x40), y_6 += line, "like to");
            TEXT(-(x + 0x40), y_6 += line, "format it?");
            break;
        case 1:
        case 2:
        case 3:
            TEXT(-(x + 0x40), base_6, "Formatting...");
            base_6 += line;
            TEXT(-(x + 0x40), base_6 += line, "Do not touch");
            TEXT(-(x + 0x40), base_6 += line, "the POWER");
            TEXT(-(x + 0x40), base_6 += line, "button");
            TEXT(-(x + 0x40), base_6 += line, "or the");
            TEXT(-(x + 0x40), base_6 += line, "Memory Card!");
            showSelect = 0;
            break;
        default:
            if (state_6 >= 0) {
                TEXT(-(x + 0x40), base_6, "Format");
                TEXT(-(x + 0x40), base_6 += line, "Complete.");
            } else {
                TEXT(-(x + 0x40), base_6, "Format");
                TEXT(-(x + 0x40), base_6 += line, "Failed!");
            }
            showSelect = 0;
            break;
        }
        break;
    }
    case 11:
    case 12: {
        state_12 = p->sel_step;
        base_12 = sel_msg_y;
        y_12 = base_12 - line * 5;

        switch (state_12) {
        case 0:
            if (type == 11) {
                TEXT(-(x + 0x40), y_12, "Unformatted");
                TEXT(-(x + 0x40), y_12 += line, "Memory");
                TEXT(-(x + 0x40), y_12 += line, "Card.");
                y_12 += line;
                TEXT(-(x + 0x40), y_12 += line, "Format Memory");
                TEXT(-(x + 0x40), y_12 += line, "Card");
                TEXT(-(x + 0x40), y_12 += line, "And Create");
                y_12 += line;
                sprintf(buf, "%d Blocks", save_file_size / 0x2000);
                TEXT(-(x + 0x40), y_12, buf);
                TEXT(-(x + 0x40), y_12 += line, "Save File?");
            } else {
                TEXT(-(x + 0x40), y_12, "No Gauntlet");
                TEXT(-(x + 0x40), y_12 += line, "save data on");
                TEXT(-(x + 0x40), y_12 += line, "Memory");
                TEXT(-(x + 0x40), y_12 += line, "Card.");
                y_12 += line;
                TEXT(-(x + 0x40), y_12 += line, "Create");
                y_12 += line;
                sprintf(buf, "%d Blocks", save_file_size / 0x2000);
                TEXT(-(x + 0x40), y_12, buf);
                TEXT(-(x + 0x40), y_12 += line, "Save File?");
                y_12 += line;
                y_12 += line;
                cnt_12 = saveGetFreeBytes(p->sel_card_chan, p->sel_card_slot);
                sprintf(buf, "%d Blocks Free", cnt_12 / 0x2000);
                TEXT(-(x + 0x40), y_12, buf);
            }
            break;
        case 1:
        case 2:
        case 3:
            TEXT(-(x + 0x40), base_12, "Creating");
            TEXT(-(x + 0x40), base_12 += line, "Gauntlet");
            TEXT(-(x + 0x40), base_12 += line, "Save File...");
            base_12 += line;
            TEXT(-(x + 0x40), base_12 += line, "Do not touch");
            TEXT(-(x + 0x40), base_12 += line, "the POWER");
            TEXT(-(x + 0x40), base_12 += line, "button");
            TEXT(-(x + 0x40), base_12 += line, "or the");
            TEXT(-(x + 0x40), base_12 += line, "Memory Card!");
            showSelect = 0;
            break;
        default:
            if (state_12 >= 1000) {
                TEXT(-(x + 0x40), base_12, "Insufficient");
                TEXT(-(x + 0x40), base_12 += line, "Free Space.");
            } else if (state_12 >= 0) {
                TEXT(-(x + 0x40), base_12, "Save File");
                TEXT(-(x + 0x40), base_12 += line, "Created.");
            } else {
                TEXT(-(x + 0x40), base_12, "Create");
                TEXT(-(x + 0x40), base_12 += line, "Save File");
                TEXT(-(x + 0x40), base_12 += line, "Failed!");
            }
            showSelect = 0;
            break;
        }
        break;
    }
    case 9:
    case 14: {
        state_14 = p->sel_step;
        isSave_14 = type == 14;

        switch (state_14) {
        case 0:
            y_14 = sel_msg_y;
            if (isSave_14) {
                TEXT(-(x + 0x40), y_14, "Overwrite");
                TEXT(-(x + 0x40), y_14 += line, "Existing");
                TEXT(-(x + 0x40), y_14 += line, "File?");
                break;
            }
        case 1:
        case 2:
        case 3:
            y_14 = sel_msg_y;
            TEXT(-(x + 0x40), y_14, isSave_14 ? "Writing to" : "Loading from");
            TEXT(-(x + 0x40), y_14 += line, "Memory");
            TEXT(-(x + 0x40), y_14 += line, "Card...");
            y_14 += line;
            TEXT(-(x + 0x40), y_14 += line, "Do not touch");
            TEXT(-(x + 0x40), y_14 += line, "the POWER");
            TEXT(-(x + 0x40), y_14 += line, "button");
            TEXT(-(x + 0x40), y_14 += line, "or the");
            TEXT(-(x + 0x40), y_14 += line, "Memory Card!");
            showSelect = 0;
            break;
        default:
            y_14 = sel_msg_y;
            if (state_14 >= 0) {
                TEXT(-(x + 0x40), y_14, isSave_14 ? "Save" : "Load");
                TEXT(-(x + 0x40), y_14 += line, "Complete");
            } else if (state_14 < -1) {
                TEXT(-(x + 0x40), y_14, isSave_14 ? "Save" : "Load");
                TEXT(-(x + 0x40), y_14 += line, "Failed!");
            }
            showSelect = 0;
            break;
        }
        break;
    }
    case 4: {
        y_4 = sel_msg_y;

        if (gDemoMode != 0) {
            TEXT(-(x + 0x40), y_4, "Are you sure");
            TEXT(-(x + 0x40), y_4 += line, "you want");
            TEXT(-(x + 0x40), y_4 += line, "to Quit?");
        } else {
            TEXT(-(x + 0x40), y_4, "Character");
            TEXT(-(x + 0x40), y_4 += line, "Not Saved.");
            TEXT(-(x + 0x40), y_4 += line, "Quit Anyway?");
        }
        break;
    }
    }

    if (showSelect) {
        s32 px = *pos + 0x14;

        MBNewTempBlit(button_x_tex, px, 0xFC, w, h);
        TEXT(px + w + new_var, 0x100, "Select");
    }
    if (showBack) {
        s32 px;
        s32 py;

        if (showBack == 2) {
            py = 0xFC - (line + 0xA);
        } else {
            py = line + 0x106;
        }
        px = *pos + 0x14;
        MBNewTempBlit(button_tri_tex, px, py, w, h);
        TEXT(px + w + new_var, py + 4, "Back");
    }
}

#undef TEXT

/* ===== auto/text_8008E3BC.c ===== */

static inline s32 FindActiveUnk830(s32 idx) {
    Player *q = gPlayers;
    s32 state;
    s32 i;

    for (i = 0; i < 4; i++, q++) {
        if (i != idx) {
            state = q->state;
            if (state == 1 || state == 4 || state == 5) {
                return q->exit_dest;
            }
        }
    }
    return gPlayers[idx].exit_dest;
}

static inline s32 HasUnkF0(Player *p) {
    if (p->hidden_code != 0) {
        return 0;
    }
    return 1;
}

void init_player_change(s32 arg0, s32 arg1) {
    Player *p = &gPlayers[arg0];
    char* saved;
    s32 flag;

    p->state = 3;
    p->exit_dest = FindActiveUnk830(arg0);
    saved = p->hidden_code;
    change_player(arg0, arg1);
    p->hidden_code = saved;
    setup_tex(arg0, 2, 0, 0, "S12_WEAP_%s", player_desc_uc[arg1 & 7]);
    mbBlitProject(sel_blits[arg0][2].handle, -1, 0x140);
    flag = HasUnkF0(p);
    if (p->exp == 0) {
        AudioWelcomeBack(arg0, flag);
    } else {
        AudioWelcome(arg0, flag);
    }
}

/* ===== auto/text_8008E340.c ===== */
/* Functions from 0x8008E340 to 0x8008E3BC, found by decomp-toolkit. */
#include "common.h"

s32 LimitSeltype(Player *arg0, s32 arg1, s32 arg2) {
    s32 done;

    if (gDemoMode != 0) {
        if (arg1 < 4) {
            arg1 = 7;
        } else if (arg1 > 7) {
            arg1 = 4;
        }
    } else {
        done = 0;
        while (!done) {
            if (arg1 > 0x10) {
                arg1 = 0;
            }
            if (arg1 < 0) {
                arg1 = 0x10;
            }
            done = 1;
            if (arg1 == 0x10 && !(arg0->save.class_unlock & 0x100)) {
                arg1 += arg2;
                done = 0;
            }
        }
    }
    return arg1;
}

/* ===== auto/text_8008C5CC.c ===== */

/* ---- extra externs / protos used by do_player_select ---- */

/* Top-level select state machine (invoked from gamemain / attract).
 * Returns 1 once every pad has sat idle long enough to leave the screen. */
s32 do_player_select(void)
{
    s32 allIdle = 1;
    s32 anySelecting = 0;
    s32 servedMask = 0;
    s32 i;
    s32 pnum;
    u8* pl;
    s32 padoff;
    s32 xoff;
    s32 poff;
    s32 boff;
    s32 moff;
    s32 choice;
    s32 ch;
    u8 unused[36];

    if (psel_load_audio > 0) {
        psel_load_audio--;
        if (psel_load_audio == 0) {
            AudioSelect(1);
        } else {
            DrawGlowText(0x154, 0x104, "Loading...", 1.0f);
        }
    }
    aux_sel_active = 1;
    check_active_players();
    setup_vmu_entries();

    pl = (u8*)gPlayers;
    for (i = 4; i != 0; i--, pl += 13148) {
        switch (*(s32*)(pl + offsetof(Player, state))) {
        case 2:
            anySelecting = 1;
            allIdle = 0;
            break;
        case 3:
            anySelecting = 1;
            break;
        }
    }
    if (active_player_mask == 0) {
        psel_abort_req = 1;
    }
    if (anySelecting) {
        for (i = 0; i < 4; i++) {
            if (serve_blits(i) != 0) {
                servedMask |= 1 << i;
            }
        }
        if (servedMask != 0) {
            allIdle = 0;
        }
    } else {
        hide_select_blits(-1, 1);
    }
    if (psel_save_delay > 0) {
        psel_save_delay -= gClockStepTicks;
        if (psel_save_delay < 0) {
            psel_save_delay = 0;
        }
    }

#define padoff (pnum * 60)
#define xoff (pnum * 4)
#define poff (pnum * 13148)
#define boff (pnum * 132)
#define moff (pnum * 232)
    pl = (u8*)gPlayers;
    for (pnum = 0; pnum < 4; pnum++, pl += 13148) {
        s32 costume = *(s32*)(pl + offsetof(Player, class_id));
        s32 st;
        u8* menu;
        s32 act;

        if (psel_load_audio != 0) {
            allIdle = 0;
            continue;
        }
        if (psel_abort_req != 0) {
            continue;
        }
        st = *(s32*)(pl + offsetof(Player, state));
        switch (st) {
        case 2:
            switch (*(u32*)(pl + offsetof(Player, motion_state))) {
            case 0: /* top select menu */
                *(s32*)(pl + offsetof(Player, motion_state_save)) = *(s32*)(pl + offsetof(Player, motion_state));
                if (gControllerButtons & 4) {
                    *(s32*)(pl + offsetof(Player, state)) = 3;
                    strcpy((char*)(pl + offsetof(Player, save.name)), "JOE");
                } else {
                    menu = (u8*)&sel_menu[pnum];
                    if (((OPTMENU*)menu)->active == 0) {
                        setup_sel_menu(pnum, 0);
                        if (vmu_directory_exists() >= 2 && saveExists() != 0) {
                            VmuMenuEntry* items = *(VmuMenuEntry**)(menu + offsetof(OptMenuLayout, items));
                            s32 found = -1;
                            for (i = 0;; i++) {
                                if (items[i].text == 0) {
                                    break;
                                }
                                if (items[i].code == 1001) {
                                    if (items[i].value >= 0) {
                                        found = i;
                                        break;
                                    }
                                }
                            }
                            if (found >= 0) {
                                *(s32*)(menu + offsetof(OptMenuLayout, sel)) = found;
                            }
                        }
                    }
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    do_sel_menu(pnum, 0);
                    switch (choice) {
                    case -1:
                        remove_optmenu(menu);
                        if ((active_player_mask & ~(1 << pnum)) != 0) {
                            abort_player(pnum);
                        } else {
                            clear_player(pnum, 1);
                            psel_abort_req = 1;
                        }
                        break;
                    case 1000:
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                        *(s32*)(pl + offsetof(Player, motion_state)) = 3;
                        AudioCursorSelect();
                        break;
                    case 1001:
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                        *(s32*)(pl + offsetof(Player, motion_state)) = 5;
                        AudioCursorSelect();
                        break;
                    }
                }
                break;
            case 1: { /* load/save menu */
                *(s32*)(pl + offsetof(Player, motion_state_save)) = *(s32*)(pl + offsetof(Player, motion_state));
                menu = (u8*)&sel_menu[pnum];
                if (((OPTMENU*)menu)->active == 0) {
                    setup_sel_menu(pnum, 1);
                    if (vmu_directory_exists() < 2 || saveExists() == 0) {
                        u8* base = *(u8**)(menu + offsetof(OptMenuLayout, items));
                        s32 found = -1;
                        s32 k = 0;
                        u8* en;
                        s32 off = k;
                        for (;;) {
                            en = base + off;
                            if (*(u32*)en == 0) {
                                break;
                            }
                            if (*(s32*)(en + offsetof(VmuMenuEntry, code)) == 1005) {
                                if (*(s32*)(en + offsetof(VmuMenuEntry, value)) >= 0) {
                                    found = k;
                                    break;
                                }
                            }
                            k++;
                            off += 36;
                        }
                        if (found >= 0) {
                            *(s32*)(menu + offsetof(OptMenuLayout, sel)) = found;
                        }
                    }
                    if (gLevelBeatenWorld == 8 && gLevelBeatenLevel == 3) {
                        u8* en;
                        s32 off2;
                        u8* en2;
                        s32 off3;
                        u8* en3;
                        s32 off4;
                        off2 = 0;
                        for (;;) {
                            en = *(u8**)(menu + offsetof(OptMenuLayout, items)) + off2;
                            if (*(u32*)en == 0) {
                                break;
                            }
                            if (*(s32*)(en + offsetof(VmuMenuEntry, code)) == 1003) {
                                if (*(s32*)(en + offsetof(VmuMenuEntry, value)) >= 0) {
                                    *(s32*)(en + offsetof(VmuMenuEntry, value)) = -1;
                                }
                            }
                            off2 += 36;
                        }
                        off3 = 0;
                        for (;;) {
                            en2 = *(u8**)(menu + offsetof(OptMenuLayout, items)) + off3;
                            if (*(u32*)en2 == 0) {
                                break;
                            }
                            if (*(s32*)(en2 + offsetof(VmuMenuEntry, code)) == 1001) {
                                if (*(s32*)(en2 + offsetof(VmuMenuEntry, value)) >= 0) {
                                    *(s32*)(en2 + offsetof(VmuMenuEntry, value)) = -1;
                                }
                            }
                            off3 += 36;
                        }
                        off4 = 0;
                        for (;;) {
                            en3 = *(u8**)(menu + offsetof(OptMenuLayout, items)) + off4;
                            if (*(u32*)en3 == 0) {
                                break;
                            }
                            if (*(s32*)(en3 + offsetof(VmuMenuEntry, code)) == 1004) {
                                if (*(s32*)(en3 + offsetof(VmuMenuEntry, value)) >= 0) {
                                    *(s32*)(en3 + offsetof(VmuMenuEntry, value)) = -1;
                                }
                            }
                            off4 += 36;
                        }
                    }
                }
                show_optmenu(menu);
                choice = do_optmenu(menu, 1);
                do_sel_menu(pnum, 1);
                switch (choice) {
                case 1005:
                    AudioCursorSelect();
                    remove_optmenu(menu);
                    *(s32*)(pl + offsetof(Player, state)) = 3;
                    break;
                case 1002:
                    remove_optmenu(menu);
                    *(s32*)(pl + offsetof(Player, motion_state)) = 10;
                    break;
                case 1001:
                    remove_optmenu(menu);
                    if (*(s8*)(pl + offsetof(Player, save.name) +
                              offsetof(P_SAVE_HEAD, saved)) != 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                    } else {
                        *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                    }
                    *(s32*)(pl + offsetof(Player, motion_state)) = 5;
                    break;
                case 1003: /* resume character */
                    remove_optmenu(menu);
                    if (set_hidden_player(pl) != 0) {
                        s32 pi = *(s32*)pl;
                        init_player_change(pi, *(s32*)(pl + offsetof(Player, character)));
                        sel_blits[pi][2].mode = 5;
                        sel_blits[pi][2].timer = 0;
                        mbBlitInit3414(((BlitEntry*)sel_blits)[pi * 11 + 2].handle,
                                       0);
                        MBBlitSetAlpha(((BlitEntry*)sel_blits)[pi * 11 + 2].handle,
                                       0xFF);
                        sel_blits[pi][3].mode = 7;
                        sel_blits[pi][3].timer = 0;
                        sel_blits[pi][6].mode = 1;
                        sel_blits[pi][6].timer = 0;
                        sel_blits[pi][5].mode = 1;
                        sel_blits[pi][5].timer = 0;
                    } else {
                        *(s32*)(pl + offsetof(Player, respawn_char)) =
                            LimitSeltype((Player*)pl, *(s32*)(pl + offsetof(Player, character)), 0);
                        *(s32*)(pl + offsetof(Player, motion_state)) = 4;
                    }
                    break;
                case 1004: /* change character */
                    remove_optmenu(menu);
                    if (*(s8*)(pl + offsetof(Player, save.name) +
                              offsetof(P_SAVE_HEAD, saved)) != 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                    } else {
                        *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                    }
                    *(s32*)(pl + offsetof(Player, motion_state)) = 2;
                    break;
                case -1:
                    break;
                }
                break;
            }
            case 2: /* change-character confirm */
                switch (*(s32*)(pl + offsetof(Player, sel_step))) {
                case 0:
                    menu = (u8*)&sel_menu[pnum];
                    if (((OPTMENU*)menu)->active == 0) {
                        setup_sel_menu(pnum, 15);
                    }
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    do_sel_menu(pnum, 4);
                    switch (choice) {
                    case -1:
                    case 1007:
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, motion_state)) = 1;
                        break;
                    case 1006:
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                        break;
                    }
                    break;
                case 1:
                default:
                    if ((active_player_mask & ~(1 << pnum)) != 0) {
                        abort_player(pnum);
                    } else {
                        clear_player(pnum, 1);
                        psel_abort_req = 1;
                    }
                    break;
                }
                break;
            case 5: /* pick a memory card (load) */
                switch (*(s32*)(pl + offsetof(Player, sel_step))) {
                case 0:
                    menu = (u8*)&sel_menu[pnum];
                    if (((OPTMENU*)menu)->active == 0) {
                        setup_sel_menu(pnum, 15);
                    }
                    show_optmenu(menu);
                    switch (do_optmenu(menu, 1)) {
                    case -1:
                    case 1007:
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                        break;
                    case 1006:
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                        break;
                    }
                    do_sel_menu(pnum, 5);
                    break;
                }
                if (*(s32*)(pl + offsetof(Player, sel_step)) != 0) {
                    menu = (u8*)&sel_menu[pnum];
                    if (((OPTMENU*)menu)->active == 0) {
                        setup_sel_menu(pnum, 5);
                    }
                    *(s32*)(menu + offsetof(OptMenuLayout, num_items)) = 0;
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    if (vmu_directory_exists() <= 0) {
                        choice = -1;
                    }
                    do_sel_menu(pnum, 5);
                    switch (choice) {
                    case -1:
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                        break;
                    default:
                    if (choice >= 1000) {
                        s32 r;
                        set_directory_refresh_flags(-1);
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, sel_card_chan)) = choice - 1000;
                        *(s32*)(pl + offsetof(Player, sel_card_slot)) = 0;
                        r = setup_file_entries((Player*)pl, 1);
                        if (r == -1) {
                            s32 busy;
                            u8* q;
                            s32 qoff = 0;
                            s32 n;
                            for (n = 4; n != 0; n--, qoff += 13148) {
                                q = (u8*)gPlayers + qoff;
                                if (((Player *)q)->state == 2 && pl != q &&
                                    ((Player *)q)->sel_card_chan == *(s32*)(pl + offsetof(Player, sel_card_chan)) &&
                                    ((Player *)q)->sel_card_slot == *(s32*)(pl + offsetof(Player, sel_card_slot))) {
                                    switch (((Player *)q)->motion_state) {
                                    case 6:
                                    case 11:
                                    case 12:
                                        busy = 1;
                                        goto got5;
                                    }
                                }
                            }
                            busy = 0;
                            got5:;
                            if (busy) {
                                *(s32*)(pl + offsetof(Player, motion_state)) = 5;
                            } else {
                                *(s32*)(pl + offsetof(Player, motion_state)) = 6;
                            }
                            *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                        } else if (r <= 0) {
                            *(s32*)(pl + offsetof(Player, motion_state)) = 7;
                            *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                        } else {
                            *(s32*)(pl + offsetof(Player, motion_state)) = 8;
                        }
                    }
                        break;
                    }
                }
                break;
            case 7: /* "no files" notice */
                do_sel_menu(pnum, 7);
                *(s32*)(pl + offsetof(Player, sel_step)) += gFrameTicks;
                if (*(s32*)(pl + offsetof(Player, sel_step)) >= 0x78) {
                    *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                    *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                }
                break;
            case 8: /* pick a save file (load) */
                menu = (u8*)&sel_menu[pnum];
                if (((OPTMENU*)menu)->active == 0) {
                    setup_sel_menu(pnum, 8);
                }
                *(s32*)(menu + offsetof(OptMenuLayout, num_items)) = 0;
                show_optmenu(menu);
                choice = do_optmenu(menu, 1);
                if (*(&gCardPresent + *(s32*)(pl + offsetof(Player, sel_card_chan)) + *(s32*)(pl + offsetof(Player, sel_card_slot))) != 1 ||
                    *(&gCardState + *(s32*)(pl + offsetof(Player, sel_card_chan)) + *(s32*)(pl + offsetof(Player, sel_card_slot))) != 3) {
                    choice = -1;
                }
                setup_file_entries((Player*)pl, 0);
                do_sel_menu(pnum, 8);
                switch (choice) {
                case -1:
                    remove_optmenu(menu);
                    *(s32*)(pl + offsetof(Player, motion_state)) = 5;
                    break;
                default:
                    if (choice >= 1000 &&
                        verify_vmu_file_ok((Player*)pl, choice - 1000) != 0) {
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, motion_state)) = 9;
                        *(s32*)(pl + offsetof(Player, sel_save_file)) = choice - 1000;
                        *(s32*)(pl + offsetof(Player, sel_file_cursor)) = choice - 1000;
                        *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                    }
                    break;
                }
                break;
            case 9: { /* load-file progress */
                s32 t = *(s32*)(pl + offsetof(Player, sel_step));
                switch (t) {
                case 0:
                case 1:
                case 2:
                    if (LoadGauntWorldDone(0, 0) != 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += 1;
                    }
                    break;
                case 3:
                    if (PlayerLoadSaveFile(pnum, *(s32*)(pl + offsetof(Player, sel_save_file))) != 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += 1;
                    } else {
                        *(s32*)(pl + offsetof(Player, sel_step)) = -1;
                    }
                    break;
                default:
                if (t >= 0) {
                    *(s32*)(pl + offsetof(Player, sel_step)) += gFrameTicks;
                    if (*(s32*)(pl + offsetof(Player, sel_step)) >= 0x78) {
                        if (set_hidden_player(pl) != 0) {
                            s32 pi = *(s32*)pl;
                            init_player_change(pi, *(s32*)(pl + offsetof(Player, character)));
                            sel_blits[pi][2].mode = 5;
                            sel_blits[pi][2].timer = 0;
                            mbBlitInit3414(
                                ((BlitEntry*)sel_blits)[pi * 11 + 2].handle, 0);
                            MBBlitSetAlpha(
                                ((BlitEntry*)sel_blits)[pi * 11 + 2].handle, 0xFF);
                            sel_blits[pi][3].mode = 7;
                            sel_blits[pi][3].timer = 0;
                            sel_blits[pi][6].mode = 1;
                            sel_blits[pi][6].timer = 0;
                            sel_blits[pi][5].mode = 1;
                            sel_blits[pi][5].timer = 0;
                        } else {
                            *(s32*)(pl + offsetof(Player, respawn_char)) =
                                LimitSeltype((Player*)pl, *(s32*)(pl + offsetof(Player, character)), 0);
                            *(s32*)(pl + offsetof(Player, motion_state)) = 4;
                        }
                        *(s32*)(pl + offsetof(Player, intower)) = 1;
                        *(s32*)(pl + offsetof(Player, sel_step)) = -1;
                    }
                } else {
                    *(s32*)(pl + offsetof(Player, sel_step)) -= gFrameTicks;
                    if (*(s32*)(pl + offsetof(Player, sel_step)) <= -0x78) {
                        *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                        *(s32*)(pl + offsetof(Player, sel_step)) = -1;
                    }
                }
                    break;
                }
                do_sel_menu(pnum, 9);
                break;
            }
            case 10: /* pick a memory card (save) */
                menu = (u8*)&sel_menu[pnum];
                if (((OPTMENU*)menu)->active == 0) {
                    setup_sel_menu(pnum, 10);
                }
                *(s32*)(menu + offsetof(OptMenuLayout, num_items)) = 0;
                show_optmenu(menu);
                choice = do_optmenu(menu, 1);
                if (vmu_directory_exists() <= 0) {
                    choice = -1;
                }
                do_sel_menu(pnum, 10);
                switch (choice) {
                case -1:
                    remove_optmenu(menu);
                    *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                    break;
                default:
                if (choice >= 1000) {
                    s32 r;
                    set_directory_refresh_flags(-1);
                    remove_optmenu(menu);
                    *(s32*)(pl + offsetof(Player, sel_card_chan)) = choice - 1000;
                    *(s32*)(pl + offsetof(Player, sel_card_slot)) = 0;
                    r = setup_file_entries((Player*)pl, 1);
                    if (r == -2) {
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, motion_state)) = 10;
                    } else if (r == -1) {
                        s32 busy;
                        u8* q;
                        s32 qoff = 0;
                        s32 n;
                        for (n = 4; n != 0; n--, qoff += 13148) {
                            q = (u8*)gPlayers + qoff;
                            if (((Player *)q)->state == 2 && pl != q &&
                                ((Player *)q)->sel_card_chan == *(s32*)(pl + offsetof(Player, sel_card_chan)) &&
                                ((Player *)q)->sel_card_slot == *(s32*)(pl + offsetof(Player, sel_card_slot))) {
                                switch (((Player *)q)->motion_state) {
                                case 6:
                                case 11:
                                case 12:
                                    busy = 1;
                                    goto got6;
                                }
                            }
                        }
                        busy = 0;
                        got6:;
                        if (busy) {
                            *(s32*)(pl + offsetof(Player, motion_state)) = 10;
                        } else {
                            *(s32*)(pl + offsetof(Player, motion_state)) = 11;
                        }
                        *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                    } else if (r == 0) {
                        s32 busy;
                        u8* q;
                        s32 qoff = 0;
                        s32 n;
                        for (n = 4; n != 0; n--, qoff += 13148) {
                            q = (u8*)gPlayers + qoff;
                            if (((Player *)q)->state == 2 && pl != q &&
                                ((Player *)q)->sel_card_chan == *(s32*)(pl + offsetof(Player, sel_card_chan)) &&
                                ((Player *)q)->sel_card_slot == *(s32*)(pl + offsetof(Player, sel_card_slot))) {
                                switch (((Player *)q)->motion_state) {
                                case 6:
                                case 11:
                                case 12:
                                    busy = 1;
                                    goto got10a;
                                }
                            }
                        }
                        busy = 0;
                        got10a:;
                        if (busy) {
                            *(s32*)(pl + offsetof(Player, motion_state)) = 10;
                        } else {
                            *(s32*)(pl + offsetof(Player, motion_state)) = 12;
                        }
                        *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                    } else {
                        *(s32*)(pl + offsetof(Player, motion_state)) = 13;
                    }
                }
                    break;
                }
                break;
            case 6:  /* mount / create-file confirm + progress */
            case 11:
            case 12: {
                s32 t = *(s32*)(pl + offsetof(Player, sel_step));
                switch (t) {
                case 0:
                    menu = (u8*)&sel_menu[pnum];
                    if (((OPTMENU*)menu)->active == 0) {
                        setup_sel_menu(pnum, 15);
                    }
                    show_optmenu(menu);
                    choice = do_optmenu(menu, 1);
                    if (*(&gCardPresent + *(s32*)(pl + offsetof(Player, sel_card_chan)) + *(s32*)(pl + offsetof(Player, sel_card_slot))) != 1) {
                        choice = -1;
                    }
                    if (setup_file_entries((Player*)pl, 1) > 0) {
                        choice = -1;
                    }
                    {
                        s32 busy;
                        u8* q;
                        s32 qoff = 0;
                        s32 n;
                        for (n = 4; n != 0; n--, qoff += 13148) {
                            q = (u8*)gPlayers + qoff;
                            if (((Player *)q)->state == 2 && pl != q &&
                                ((Player *)q)->sel_card_chan == *(s32*)(pl + offsetof(Player, sel_card_chan)) &&
                                ((Player *)q)->sel_card_slot == *(s32*)(pl + offsetof(Player, sel_card_slot))) {
                                switch (((Player *)q)->motion_state) {
                                case 6:
                                case 11:
                                case 12:
                                    busy = 1;
                                    goto got6b;
                                }
                            }
                        }
                        busy = 0;
                        got6b:;
                        if (busy) {
                            choice = -1;
                        }
                    }
                    switch (choice) {
                    case -1:
                    case 1007:
                        remove_optmenu(menu);
                        if ((s32)*(u32*)(pl + offsetof(Player, motion_state)) == 6) {
                            *(s32*)(pl + offsetof(Player, motion_state)) = 5;
                            *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                        } else {
                            *(s32*)(pl + offsetof(Player, motion_state)) = 10;
                        }
                        break;
                    case 1006:
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                        break;
                    }
                    break;
                case 1:
                case 2:
                    if (LoadGauntWorldDone(0, 0) != 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += 1;
                    }
                    break;
                case 3: {
                    s32 ok;
                    if ((s32)*(u32*)(pl + offsetof(Player, motion_state)) == 6) {
                        ok = saveMount(*(s32*)(pl + offsetof(Player, sel_card_chan)),
                                       *(s32*)(pl + offsetof(Player, sel_card_slot)), 1);
                        if (ok < 0) {
                            ok = 0;
                        }
                    } else {
                        if ((s32)*(u32*)(pl + offsetof(Player, motion_state)) == 12 &&
                            saveGetFreeBytes(*(s32*)(pl + offsetof(Player, sel_card_chan)),
                                             *(s32*)(pl + offsetof(Player, sel_card_slot))) <
                                save_file_size) {
                            *(s32*)(pl + offsetof(Player, sel_step)) = 1000;
                            goto serve6;
                        }
                        ok = MemCardCreateGaunt(*(s32*)(pl + offsetof(Player, sel_card_chan)),
                                                *(s32*)(pl + offsetof(Player, sel_card_slot)));
                    }
                    if (ok != 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += 1;
                    } else {
                        *(s32*)(pl + offsetof(Player, sel_step)) = -1;
                    }
                    break;
                }
                default:
                    if (t >= 1000) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += gFrameTicks;
                        if (*(s32*)(pl + offsetof(Player, sel_step)) >= 0x460) {
                            *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                            *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                        }
                    } else if (t >= 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += gFrameTicks;
                        if (*(s32*)(pl + offsetof(Player, sel_step)) >= 0x78) {
                            if ((s32)*(u32*)(pl + offsetof(Player, motion_state)) == 6) {
                                *(s32*)(pl + offsetof(Player, motion_state)) = 5;
                                *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                            } else {
                                *(s32*)(pl + offsetof(Player, motion_state)) = 13;
                                setup_file_entries((Player*)pl, 1);
                                *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                            }
                        }
                    } else {
                        *(s32*)(pl + offsetof(Player, sel_step)) -= gFrameTicks;
                        if (*(s32*)(pl + offsetof(Player, sel_step)) <= -0x78) {
                            *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                            *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                        }
                    }
                    break;
                }
            serve6:
                if (*(s32*)(pl + offsetof(Player, motion_state)) == 11) {
                    do_sel_menu(pnum, 11);
                } else if ((s32)*(u32*)(pl + offsetof(Player, motion_state)) == 6) {
                    do_sel_menu(pnum, 6);
                } else {
                    do_sel_menu(pnum, 12);
                }
                break;
            }
            case 13: /* pick a save slot (save target) */
                menu = (u8*)&sel_menu[pnum];
                if (((OPTMENU*)menu)->active == 0) {
                    setup_sel_menu(pnum, 13);
                }
                show_optmenu(menu);
                setup_file_entries((Player*)pl, 1);
                choice = do_optmenu(menu, 1);
                if (vmu_directory_exists() <= 0) {
                    choice = -1;
                }
                do_sel_menu(pnum, 13);
                switch (choice) {
                case -1:
                    remove_optmenu(menu);
                    *(s32*)(pl + offsetof(Player, motion_state)) = 10;
                    break;
                default:
                    if (choice >= 1000 && psel_save_delay == 0) {
                        remove_optmenu(menu);
                        *(s32*)(pl + offsetof(Player, motion_state)) = 14;
                        *(s32*)(pl + offsetof(Player, sel_save_file)) = choice - 1000;
                        *(s32*)(pl + offsetof(Player, sel_file_cursor)) = choice - 1000;
                        *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                        psel_save_delay = 0x1E;
                    }
                    break;
                }
                break;
            case 14: { /* write-file progress */
                s32 t = *(s32*)(pl + offsetof(Player, sel_step));
                switch (t) {
                case 0:
                    if (*(s32*)(gCardDirSlots + *(s32*)(pl + offsetof(Player, sel_card_chan)) * 132 +
                                *(s32*)(pl + offsetof(Player, sel_card_slot)) * 132 +
                                *(s32*)(pl + offsetof(Player, sel_save_file)) * 16) < 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                    } else {
                        menu = (u8*)&sel_menu[pnum];
                        if (((OPTMENU*)menu)->active == 0) {
                            setup_sel_menu(pnum, 15);
                        }
                        show_optmenu(menu);
                        switch (do_optmenu(menu, 1)) {
                        case -1:
                        case 1007:
                            remove_optmenu(menu);
                            *(s32*)(pl + offsetof(Player, motion_state)) = 13;
                            *(s32*)(pl + offsetof(Player, sel_file_cursor)) = -1;
                            break;
                        case 1006:
                            remove_optmenu(menu);
                            *(s32*)(pl + offsetof(Player, sel_step)) = 1;
                            break;
                        }
                    }
                    break;
                case 1:
                case 2:
                    if (LoadGauntWorldDone(0, 0) != 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += 1;
                    }
                    break;
                case 3:
                    if (PlayerWriteSaveFile(pnum, *(s32*)(pl + offsetof(Player, sel_save_file))) != 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += 1;
                        add_vmu_file(*(s32*)(pl + offsetof(Player, sel_card_chan)),
                                     *(s32*)(pl + offsetof(Player, sel_card_slot)),
                                     *(s32*)(pl + offsetof(Player, sel_save_file)),
                                     (char*)(pl + offsetof(Player, save.name)),
                                     *(u16*)(pl + 0xA8E), *(s32*)(pl + offsetof(Player, character)));
                    } else {
                        *(s32*)(pl + offsetof(Player, sel_step)) = -1;
                    }
                    break;
                default:
                    if (t >= 0) {
                        *(s32*)(pl + offsetof(Player, sel_step)) += gFrameTicks;
                        if (*(s32*)(pl + offsetof(Player, sel_step)) >= 0x78) {
                            *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                            *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                            setup_sel_menu(pnum, *(s32*)(pl + offsetof(Player, motion_state)));
                            {
                                VmuMenuEntry* items = (VmuMenuEntry*)sel_menu[pnum].items;
                                s32 found = -1;

                                for (i = 0;; i++) {
                                    if (items[i].text == 0) {
                                        break;
                                    }
                                    if (items[i].code == 1005) {
                                        if (items[i].value >= 0) {
                                            found = i;
                                            break;
                                        }
                                    }
                                }
                                if (found >= 0) {
                                    sel_menu[pnum].sel = found;
                                }
                            }
                        }
                    } else {
                        *(s32*)(pl + offsetof(Player, sel_step)) -= gFrameTicks;
                        if (*(s32*)(pl + offsetof(Player, sel_step)) <= -0x78) {
                            *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                            *(s32*)(pl + offsetof(Player, sel_step)) = 0;
                        }
                    }
                    break;
                }
            serve14:
                do_sel_menu(pnum, 14);
                break;
            }
            case 3: /* name entry */
                switch (*(s32*)(pl + offsetof(Player, sel_step))) {
                case 0:
                case 1:
                    InitGetName(pnum);
                    *(s32*)(pl + offsetof(Player, sel_step)) = 2;
                    break;
                }
                if (DoGetName(pnum) != 0) {
                    if (set_hidden_player(pl) != 0) {
                        s32 pi = *(s32*)pl;
                        init_player_change(pi, *(s32*)(pl + offsetof(Player, character)));
                        sel_blits[pi][2].mode = 5;
                        sel_blits[pi][2].timer = 0;
                        mbBlitInit3414(((BlitEntry*)sel_blits)[pi * 11 + 2].handle,
                                       0);
                        MBBlitSetAlpha(((BlitEntry*)sel_blits)[pi * 11 + 2].handle,
                                       0xFF);
                        sel_blits[pi][3].mode = 7;
                        sel_blits[pi][3].timer = 0;
                        sel_blits[pi][6].mode = 1;
                        sel_blits[pi][6].timer = 0;
                        sel_blits[pi][5].mode = 1;
                        sel_blits[pi][5].timer = 0;
                    } else {
                        *(s32*)(pl + offsetof(Player, respawn_char)) =
                            LimitSeltype((Player*)pl, *(s32*)(pl + offsetof(Player, character)), 0);
                        *(s32*)(pl + offsetof(Player, motion_state)) = 4;
                    }
                    ((Player*)pl)->save_backup = ((Player*)pl)->save;
                }
                choice = do_optmenu((u8*)&sel_menu[pnum], 0);
                do_sel_menu(pnum, 2);
                switch (choice) {
                case -1:
                    *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                    break;
                }
                break;
            case 4: { /* class / costume pick */
                s32 sel = *(s32*)(pl + offsetof(Player, respawn_char));
                s32 moved = 0;
                s32 step = 0;
                s32 known;
                char* texname;

                menu = (u8*)&sel_menu[pnum];
                choice = do_optmenu(menu, 0);
                do_sel_menu(pnum, 3);
                switch (choice) {
                case 7:
                    costume++;
                    if (costume >= 4) {
                        costume = 0;
                    }
                    moved = 1;
                    break;
                case 8:
                    costume--;
                    if (costume < 0) {
                        costume = 3;
                    }
                    moved = 1;
                    break;
                case 3:
                    step = -1;
                    moved = 1;
                    break;
                case 4:
                    step = 1;
                    moved = 1;
                    break;
                case -1:
                    *(s32*)(pl + offsetof(Player, motion_state)) = *(s32*)(pl + offsetof(Player, motion_state_save));
                    if (*(s32*)(pl + offsetof(Player, motion_state)) == 0) {
                        new_player(pnum);
                    }
                    mbBlitInit3414(sel_blits[pnum][3].handle, 1);
                    break;
                }
                sel += step;
                if (!(moved == 0 && sel == *(s32*)(pl + offsetof(Player, respawn_char)) &&
                      *(s32*)(pl + offsetof(Player, prev_state)) == 2)) {
                    *(s32*)(pl + offsetof(Player, prev_state)) = 2;
                    sel = LimitSeltype((Player*)pl, sel, step);
                    if (sel != 16) {
                        LoadPlyrData(pnum, sel, 0);
                    }
                    if (moved != 0 || sel != *(s32*)(pl + offsetof(Player, respawn_char))) {
                        known = useable_class((Player*)pl, *(s32*)(pl + offsetof(Player, respawn_char)));
                        if (known) {
                            texname = player_color_uc[*(s32*)(pl + offsetof(Player, class_id))];
                        } else {
                            texname = "shadw";
                        }
                        AudioCursorChar();
                        if (*(s32*)(pl + offsetof(Player, respawn_char)) == 16) {
                            setup_tex(pnum, 4, 0, 0, "S12_SUM");
                        } else {
                            setup_tex(pnum, 4, 0, 0, "S12_%s_%s",
                                      player_desc_uc[*(s32*)(pl + offsetof(Player, respawn_char))],
                                      texname);
                        }
                        sel_blits[pnum][4].mode = 2;
                        sel_blits[pnum][4].timer = 0;
                        if (serve_blits(pnum) != 0) {
                            servedMask |= 1 << pnum;
                        }
                    }
                    *(s32*)(pl + offsetof(Player, respawn_char)) = sel;
                    *(s32*)(pl + offsetof(Player, class_id)) = costume;
                }
                if (new_menu_accept(pnum, 0) != 0) {
                    if (*(s32*)(pl + offsetof(Player, respawn_char)) < 8) {
                        known = 1;
                    } else if (*(u16*)(pl + offsetof(Player, save.name) +
                                       offsetof(P_SAVE_HEAD, class_unlock)) &
                               (1 << (*(s32*)(pl + offsetof(Player, respawn_char)) - 8))) {
                        known = 1;
                    } else {
                        known = 0;
                    }
                    if (known) {
                        AudioCursorSelect();
                        if (*(s32*)(pl + offsetof(Player, intower)) != 0) {
                            s32 wflag = 1;
                            change_player(pnum, *(s32*)(pl + offsetof(Player, respawn_char)));
                            *(s32*)(pl + offsetof(Player, intower)) = 1;
                            *(s32*)(pl + offsetof(Player, motion_state)) = 1;
                            setup_sel_menu(pnum, *(s32*)(pl + offsetof(Player, motion_state)));
                            {
                                u8* base = *(u8**)(menu + offsetof(OptMenuLayout, items));
                                s32 found = -1;
                                s32 k = 0;
                                u8* en;
                                s32 off = k;
                                for (;;) {
                                    en = base + off;
                                    if (*(u32*)en == 0) {
                                        break;
                                    }
                                    if (*(s32*)(en + offsetof(VmuMenuEntry, code)) == 1005) {
                                        if (*(s32*)(en + offsetof(VmuMenuEntry, value)) >= 0) {
                                            found = k;
                                            break;
                                        }
                                    }
                                    k++;
                                    off += 36;
                                }
                                if (found >= 0) {
                                    *(s32*)(menu + offsetof(OptMenuLayout, sel)) = found;
                                }
                            }
                            setup_tex(pnum, 2, 0, 0, "S12_WEAP_%s",
                                      player_desc_uc[*(s32*)(pl + offsetof(Player, respawn_char)) & 7]);
                            mbBlitProject(sel_blits[pnum][2].handle, -1, 320);
                            if (*(s32*)(pl + offsetof(Player, respawn_char)) == 16 ||
                                *(u32*)(pl + offsetof(Player, hidden_code)) != 0) {
                                wflag = 0;
                            }
                            if (*(s32*)(pl + offsetof(Player, exp)) == 0) {
                                AudioWelcomeBack(pnum, wflag);
                            } else {
                                AudioWelcome(pnum, wflag);
                            }
                        } else {
                            s32 picked = *(s32*)(pl + offsetof(Player, respawn_char));
                            u8* p2 = (u8*)gPlayers + poff;
                            s32 saved;
                            s32 wflag;
                            ((Player *)p2)->state = 3;
                            ((Player *)p2)->exit_dest = other_players_next_level(pnum);
                            saved = *(s32*)(p2 + offsetof(Player, hidden_code));
                            change_player(pnum, picked);
                            *(s32*)(p2 + offsetof(Player, hidden_code)) = saved;
                            setup_tex(pnum, 2, 0, 0, "S12_WEAP_%s",
                                      player_desc_uc[picked & 7]);
                            mbBlitProject(sel_blits[pnum][2].handle,
                                          -1, 320);
                            if (*(u32*)(p2 + offsetof(Player, hidden_code)) != 0) {
                                wflag = 0;
                            } else {
                                wflag = 1;
                            }
                            if (((Player *)p2)->exp == 0) {
                                AudioWelcomeBack(pnum, wflag);
                            } else {
                                AudioWelcome(pnum, wflag);
                            }
                        }
                        sel_blits[pnum][2].mode = 5;
                        sel_blits[pnum][2].timer = 0;
                        mbBlitInit3414(sel_blits[pnum][2].handle, 0);
                        MBBlitSetAlpha(sel_blits[pnum][2].handle, 0xFF);
                        sel_blits[pnum][3].mode = 7;
                        sel_blits[pnum][3].timer = 0;
                        sel_blits[pnum][6].mode = 1;
                        sel_blits[pnum][6].timer = 0;
                        sel_blits[pnum][5].mode = 1;
                        sel_blits[pnum][5].timer = 0;
                    } else {
                        AudioBuzzer();
                    }
                }
                break;
            }

            }

            if (*(s32*)(pl + offsetof(Player, state)) == 2) {
                update_class_spec(pnum);
                update_class_attr(pnum);
            }
            break;
        case 3: /* character locked in */
            if (allIdle == 0 && !(servedMask & (1 << pnum))) {
                s32 nx = -(sel_xpos[pnum] + 64);
                DrawTextKeepScale(nx, 0x8E, 0, 0xFFFFFF, 1.2f, "Press START");
                DrawTextKeepScale(nx, 0x9A, 0, 0xFFFFFF, 1.2f, "to Save/Load");
                DrawTextKeepScale(nx, 0xA6, 0, 0xFFFFFF, 1.2f, "or Change");
                DrawTextKeepScale(nx, 0xB2, 0, 0xFFFFFF, 1.2f, "Character");
                if (((PLAYERCONTROL*)((u8*)PlayerControl + padoff))->edges & 0x40000) {
                    *(s32*)(pl + offsetof(Player, state)) = 2;
                    *(s32*)(pl + offsetof(Player, motion_state)) = 1;
                    *(s32*)(pl + offsetof(Player, motion_state_save)) = 1;
                }
            }
            ch = *(s32*)(pl + offsetof(Player, character));
            if (ch == 2 &&
                *(char**)(pl + offsetof(Player, hidden_code)) == player_sumner_desc) {
                setup_tex(pnum, 8, 0, 0, "SUM_NAME");
            } else {
                setup_tex(pnum, 8, 0, 0, "%s_NAME", player_desc_uc[ch]);
            }
            break;
        case 1:
            break;
        default:
            sel_blits[pnum][2].mode = 1;
            sel_blits[pnum][2].timer = 0;
            break;
        }
    }

    if (gGameMode == MG_PLAYER_SELECT) {
        s32 r = ShowLoading();
        if (r == 0) {
            if (allIdle != 0 || psel_abort_req != 0) {
                DrawGlowText(-0x100, 0xEA, "Loading...", 1.0f);
                WritePlayerInfo(-1);
            }
            allIdle = 0;
        } else if (gLevelBeatenWorld == 8 && gLevelBeatenLevel == 3) {
            if (allIdle != 0 || psel_abort_req != 0) {
                EndTower();
                for (i = 0; i < 4; i++) {
                    abort_player(i);
                }
                init_attract_mode(0x8000);
                aux_sel_active = 0;
                return 0;
            }
        } else if (psel_abort_req != 0) {
            aux_sel_active = 0;
            init_titlescreen();
        }
    }
    if (allIdle != 0) {
        psel_idle_frames++;
    } else {
        psel_idle_frames = 0;
    }
    if (psel_idle_frames > 8) {
        aux_sel_active = 0;
        return 1;
    }
    return 0;
}

/* Enter / initialise the select screen. */

/* Animate the per-player select blits (one 12-byte entry per slot: handle,
 * mode, timer).  Returns how many entries are still mid-animation. */

#undef padoff
#undef xoff
#undef poff
#undef boff
#undef moff

s32 GetBossBeatFlag(s32 arg0) {
    s32 i;

    for (i = 0; i < 13; i++) {
        if (arg0 == bossRuneReqTable[i].boss) {
            return bossRuneReqTable[i].beatFlag;
        }
    }
    return 0;
}

s32 GetBossNumRunes(s32 arg0) {
    s32 i;

    for (i = 0; i < 13; i++) {
        if (arg0 == bossRuneReqTable[i].boss) {
            return bossRuneReqTable[i].numRunes;
        }
    }
    return 0;
}

void reset_sel_menu(void) {
    gSelMenuResetB = 0;
    gSelMenuResetA = 0;
}

