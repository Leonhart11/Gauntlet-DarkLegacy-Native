# TRK_MINNOW_DOLPHIN/ppc/Generic/__exception.s: 0x80003124-0x80005058 (.init).
# MetroTRK interrupt vector table. __TRK_copy_vectors copies 0x100-byte slices of this
# table over the low-memory exception vectors; each slot saves r2-r4 in SPRG1-3 and
# enters TRKInterruptHandler with the vector number in r3.

.include "macros.inc"

.section .init, "ax"

.global gTRKInterruptVectorTable
gTRKInterruptVectorTable:
	.asciz "Metrowerks Target Resident Kernel for PowerPC"
	.balign 4, 0
	.skip 0xD0
	b __TRK_reset
	.skip 0xFC
	mtsprg 1, r2
	mfsrr0 r2
	icbi r0, r2
	mfdar r2
	dcbi r0, r2
	mfsprg r2, 1
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x200
	rfi
	.skip 0xB4
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x300
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x400
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x500
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x600
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x700
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x800
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x900
	rfi
	.skip 0x2CC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0xc00
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0xd00
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0xe00
	rfi
	.skip 0xA8
	.skip 0x24
	b .L_80004078
	.skip 0x1C
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0xf20
	rfi
.L_80004078:
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0xf00
	rfi
	.skip 0x54
	.skip 0x24
	mtsprg 1, r2
	mfcr r2
	mtsprg 2, r2
	mfmsr r2
	andis. r2, r2, 0x2
	beq .L_80004154
	mfmsr r2
	xoris r2, r2, 0x2
	sync
	mtmsr r2
	sync
	mtsprg 1, r2
.L_80004154:
	mfsprg r2, 2
	mtcrf 255, r2
	mfsprg r2, 1
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1000
	rfi
	.skip 0x90
	mtsprg 1, r2
	mfcr r2
	mtsprg 2, r2
	mfmsr r2
	andis. r2, r2, 0x2
	beq .L_80004254
	mfmsr r2
	xoris r2, r2, 0x2
	sync
	mtmsr r2
	sync
	mtsprg 1, r2
.L_80004254:
	mfsprg r2, 2
	mtcrf 255, r2
	mfsprg r2, 1
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1100
	rfi
	.skip 0x90
	mtsprg 1, r2
	mfcr r2
	mtsprg 2, r2
	mfmsr r2
	andis. r2, r2, 0x2
	beq .L_80004354
	mfmsr r2
	xoris r2, r2, 0x2
	sync
	mtmsr r2
	sync
	mtsprg 1, r2
.L_80004354:
	mfsprg r2, 2
	mtcrf 255, r2
	mfsprg r2, 1
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1200
	rfi
	.skip 0x90
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1300
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1400
	rfi
	.skip 0x1CC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1600
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1700
	rfi
	.skip 0x4CC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1c00
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1d00
	rfi
	.skip 0xCC
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1e00
	rfi
	.skip 0xA8
	.skip 0x24
	mtsprg 1, r2
	mtsprg 2, r3
	mtsprg 3, r4
	mfsrr0 r2
	mfsrr1 r4
	mfmsr r3
	ori r3, r3, 0x30
	mtsrr1 r3
	lis r3, TRKInterruptHandler@h
	ori r3, r3, TRKInterruptHandler@l
	mtsrr0 r3
	li r3, 0x1f00
	rfi

.global gTRKInterruptVectorTableEnd
gTRKInterruptVectorTableEnd:
