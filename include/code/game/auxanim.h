#ifndef CODE_GAME_AUXANIM_H
#define CODE_GAME_AUXANIM_H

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

struct WORLDPSYS;

struct mbnode *InitPsysData(struct mbnode *parent, struct WORLDPSYS *wpsys, float *e_dir);
float CalcTexScroll(float fframe, float mframe, float nframes, int iframe, float* scalep);
void DoSpecialTexmods(void);
void DelSpecialTexmod(int idx);
int AddSpecialTexmod(int dstmodel, char* dest, int srcmodel, char* source, int nframes, int rate);
void InitTexMod(TEXMOD* texmod, int model);
void DoTexModSub(TEXMOD* texmod);
void DoTexModSeqSub(mbnode *node, TEXMOD* texmod, int frame);
void ResetTexmods(void);
void DoObjAnimation(OANIM* oanim, mbnode *node, int seq, int frame);
void InitOAnimList(OANIMHDR* header, int model);

#ifdef __cplusplus
}
#endif

#endif
