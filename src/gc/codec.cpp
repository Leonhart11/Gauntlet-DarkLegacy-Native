/*
 * gc/codec.cpp: .text 0x800DBE98-0x800DC180.
 *
 * The codec half that follows moviestream.cpp: the YCbCr -> RGB convert, the Codec base class
 * dtor/ctor (Codec has its own RTTI and vtable here) and the little-endian readers.
 * It is a separate TU from moviestream.cpp: its .sdata2 (0x803493D0) starts with its own "Codec"
 * RTTI name string, although moviestream.cpp's pool already holds one (0x803493C8).
 * The file name is not known (no Xbox counterpart); "codec.cpp" is descriptive.
 *
 * configure.py: cflags_demo + -RTTI on + -inline deferred, C++. The functions come out in
 * reverse source order (moving the readers to the end of the file fails the build), so the
 * source below is in reverse address order.
 */
#include "common.h"
#include "code/mb/ml_mem.h"
#include "gc/codec.h"
#include "gc/movieplayer.h"
#include "game/libc.h"

#undef NULL
#define NULL 0

extern "C++" {
inline void operator delete(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            FreeHiMem();
        }
    }
}
}

typedef struct BmpHeader BmpHeader;
typedef struct VQSetFormatArgs VQSetFormatArgs;
typedef struct VQDecodeArgs VQDecodeArgs;

/* The decoded-frame buffer: freeing it drops the movie allocation count. ~Codec needs this
   destructor: without it the build fails (tested). */
class CodecData {
public:
    ~CodecData() throw() {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            FreeHiMem();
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
    virtual void SetFormatArgs(VQSetFormatArgs* args, s32 unused) = 0;
    virtual void Decode(VQDecodeArgs* args) = 0;
    virtual void DecodeAlt(VQDecodeArgs* args, s32 unused) = 0;
    virtual s32 Release() = 0;
};


/* ---- data (address order) ---- */
extern "C" {
/* .bss 0x80321440 (symbols.txt calls its first 0x100 bytes gDTextColorRamp): clamp table,
 * 0 below / identity / 0xFF above, plus a 5-bit -> 8-bit ramp. gDTextBuf points at the middle. */
static u8 sClampLow[0x100];
static u8 sClampMid[0x100];
static u8 sClampHigh[0x100];
static u8 sRamp5[0x20];
u8* gDTextBuf = sClampMid;
u32 gDTextInitCount;
}

extern "C" {
#ifdef PLATFORM_PC
/* little-endian reads: the PC is little-endian itself, so these are plain (unaligned) loads */
u32 ReadF32LE(u8* src) { u32 v; memcpy(&v, src, 4); return v; }
u32 ReadU32LE(u8* src) { u32 v; memcpy(&v, src, 4); return v; }
u16 ReadU16LE(u8* src) { u16 v; memcpy(&v, src, 2); return v; }
#else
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
#endif
}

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

Codec::~Codec() {
    gDTextInitCount--;
    delete data;
}

extern "C" void VQYCbCrToRGB(void* unused, u8* p) {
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
