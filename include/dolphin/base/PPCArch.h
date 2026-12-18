#ifndef DOLPHIN_BASE_PPCARCH_H
#define DOLPHIN_BASE_PPCARCH_H

#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* special-purpose register numbers (mfspr/mtspr) */
#define HID0 1008
#define HID1 1009
#define HID2 920
#define WPAR 921
#define L2CR 1017
#define MMCR0 952
#define MMCR1 956
#define PMC1 953
#define PMC2 954
#define PMC3 957
#define PMC4 958
#define SIA 955

u32 PPCMfmsr(void);
void PPCMtmsr(u32 newMSR);
u32 PPCOrMsr(u32 value);
u32 PPCAndMsr(u32 value);
u32 PPCAndCMsr(u32 value);
u32 PPCMfhid0(void);
void PPCMthid0(u32 newHID0);
u32 PPCMfhid1(void);
u32 PPCMfl2cr(void);
void PPCMtl2cr(u32 newL2cr);
void PPCMtdec(u32 newDec);
u32 PPCMfdec(void);
void PPCSync(void);
void PPCEieio(void);
void PPCHalt(void);
u32 PPCMfmmcr0(void);
void PPCMtmmcr0(u32 newMmcr0);
u32 PPCMfmmcr1(void);
void PPCMtmmcr1(u32 newMmcr1);
u32 PPCMfpmc1(void);
void PPCMtpmc1(u32 newPmc1);
u32 PPCMfpmc2(void);
void PPCMtpmc2(u32 newPmc2);
u32 PPCMfpmc3(void);
void PPCMtpmc3(u32 newPmc3);
u32 PPCMfpmc4(void);
void PPCMtpmc4(u32 newPmc4);
u32 PPCMfsia(void);
void PPCMtsia(u32 newSia);
u32 PPCMfhid2(void);
void PPCMthid2(u32 newhid2);
u32 PPCMfwpar(void);
void PPCMtwpar(u32 newwpar);

#ifdef __cplusplus
}
#endif

#endif /* DOLPHIN_BASE_PPCARCH_H */
