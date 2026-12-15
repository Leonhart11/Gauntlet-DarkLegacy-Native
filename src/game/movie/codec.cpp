/*
 * game/movie/codec.cpp: 0x800DBE98-0x800DC180 (merged from 4 single-function units).
 *
 * The codec half that follows moviestream.cpp: the YCbCr -> RGB convert, the Codec base class
 * dtor/ctor (Codec has its own RTTI and vtable here) and the little-endian readers.
 * It is a separate TU from moviestream.cpp: its sdata2 pool restarts (the 0x4330000000000000 double
 * exists a second time at 0x803493F0) and it carries its own "Codec" RTTI name string.
 * The file name is not known (no symbols); "codec.cpp" is descriptive.
 *
 * MWCC GC/1.2.5, cflags_demo (-O4, -Cpp_exceptions on, -str reuse,readonly) + -RTTI on + -inline deferred, C++.
 * Deferred inlining emits the functions in reverse source order and creates the "Codec" RTTI name at
 * parse time, which is why it leads the sdata2 pool; the source below is therefore in reverse address order.
 */
#include "common.h"

extern "C" {
#undef NULL
#define NULL 0

void* memset(void* dst, int c, u32 n);
void ResetAllocTot(void);
extern s32 gMovieAllocCount;
}

extern "C++" {
inline void operator delete(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}
}

typedef struct BmpHeader BmpHeader;
typedef struct VQSetFormatArgs VQSetFormatArgs;
typedef struct VQDecodeArgs VQDecodeArgs;

/* The decoded-frame buffer: freeing it drops the movie allocation count (matches the extab cleanup
   actions of ~Codec, which need a class with a destructor here). */
class CodecData {
public:
    ~CodecData() throw() {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
    static void operator delete(void*) {}
};

class Codec {
public:
    /* 0x00 */ s32 width;
    /* 0x04 */ s32 height;
    /* 0x08 */ s32 bitCount;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ s32 unk14;
    /* 0x18 */ CodecData* data;
    /* 0x1C */ s32 frameCount;
    /* 0x20 vptr */

    Codec();
    virtual ~Codec();
    virtual s32 SetFormat(s32 unused, BmpHeader* hdr) = 0;
    virtual void SetFormatArgs(VQSetFormatArgs* arg1) = 0;
    virtual void Decode(VQDecodeArgs* arg1) = 0;
    virtual void DecodeAlt(VQDecodeArgs* arg1) = 0;
    virtual s32 Release() = 0;
};


/* ---- data (address order) ---- */
extern "C" {
/* gDTextColorRamp: clamp table, 0 below / identity / 0xFF above, plus a 5-bit -> 8-bit ramp. */
static u8 sClampLow[0x100];
static u8 sClampMid[0x100];
static u8 sClampHigh[0x100];
static u8 sRamp5[0x20];
u8* gDTextBuf = sClampMid;
u32 gDTextInitCount;
}

/* ===== auto/text_800DC100.c ===== */
extern "C" {
u32 ReadF32LE(u8* src) {
    u32 val;
    u8* dst = (u8*)&val;

    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return val;
}

u32 ReadU32LE(u8* src) {
    u32 val;
    u8* dst = (u8*)&val;

    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return val;
}

u16 ReadU16LE(u8* src) {
    u16 val;
    u8* dst = (u8*)&val;

    dst[0] = src[1];
    dst[1] = src[0];
    return val;
}
}

/* ===== auto/text_800DC034.c ===== */
#pragma push
#pragma optimize_for_size on
Codec::Codec() {
    s32 i;

    if (gDTextInitCount == 0) {
        memset(sClampLow, 0, 0x100);
        memset(sClampHigh, 0xFF, 0x100);
        for (i = 0; i < 256; i++) {
            gDTextBuf[i] = i;
        }
        for (i = 0; i < 32; i++) {
            sRamp5[i] = (i * 255 + 16) / 31;
        }
    }
    gDTextInitCount++;
    data = 0;
}
#pragma pop

/* ===== auto/text_800DBF6C.c ===== */
#pragma push
#pragma optimize_for_size on
Codec::~Codec() {
    gDTextInitCount--;
    delete data;
}
#pragma pop

/* ===== auto/text_800DBE98.c ===== */
extern "C" void VQYCbCrToRGB(void* arg0, u8* p) {
    f32 y, cb, cr;
    f32 r, g, b;
    s32 ir, ig, ib;

    y = p[0];
    cb = p[1] - 128.0f;
    cr = p[2] - 128.0f;
    r = 1.402f * cr + y;
    ir = 0.5f + r;
    p[2] = gDTextBuf[ir];
    g = y - 0.34414f * cb - 0.71414f * cr;
    ig = 0.5f + g;
    p[1] = gDTextBuf[ig];
    b = 1.772f * cb + y;
    ib = 0.5f + b;
    p[0] = gDTextBuf[ib];
}
