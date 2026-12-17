#ifndef GAME_G3D_AUXANIM_H
#define GAME_G3D_AUXANIM_H

#include "types.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Layouts of Xbox graphics.h types under other names: TEXMOD = `texmod` (0x58,
 * same field names), OANIM = `objanim` (0x28: mbdesc, mbidx, nframes, startframe),
 * OANIMHDR = `objanimheader` (8: oanims, numoanims). */
typedef struct TEXMOD {
    /* 0x00 */ short atree;
    /* 0x02 */ short seqidx;
    /* 0x04 */ char name[0x20];
    /* 0x24 */ char sourcename[0x20];
    /* 0x44 */ int texidx;
    /* 0x48 */ int sourceidx;
    /* 0x4C */ short nframes;
    /* 0x4E */ short startframe;
    /* 0x50 */ int rate;
    /* 0x54 */ int frame;
} TEXMOD; /* size 0x58 */

typedef struct OANIM {
    /* 0x00 */ char name[0x20];
    /* 0x20 */ int tex;
    /* 0x24 */ short frames;
    /* 0x26 */ short start;
} OANIM; /* size 0x28 */

typedef struct OANIMHDR {
    /* 0x00 */ int oanims;
    /* 0x04 */ int numoanims;
} OANIMHDR;

float CalcTexScroll(float t, float lo, float hi, int frame, float* out);
void DoSpecialTexmods(void);
void DelSpecialTexmod(int idx);
int AddSpecialTexmod(int texidx1, char* name1, int texidx2, char* name2, int frames, int rate);
void InitTexMod(TEXMOD* tm, int texidx);
void DoTexModSub(TEXMOD* tm);
void DoTexModSeqSub(mbnode *ctx, TEXMOD* tm, int frame);
void ResetTexmods(void);
void DoObjAnimation(OANIM* nodes, mbnode *ctx, int idx, int frame);
void InitOAnimList(OANIMHDR* hdr, int arg);

#ifdef __cplusplus
}
#endif

#endif
