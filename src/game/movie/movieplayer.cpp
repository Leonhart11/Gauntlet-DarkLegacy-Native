/*
 * game/movie/movieplayer.cpp: 0x800D860C-0x800DB29C.  The second half (0x800DB29C-0x800DBE04: ring-buffer/stream
 * helpers, MovieStream, VQCodec dtor) is game/movie/moviestream.cpp.  The split is forced by the data: the .data
 * of the pair is [MoviePlayer bases, vt MoviePlayer, vt MoviePlayerBase | pad | VQCodec bases, vt VQCodec]
 * with the 8-aligned seam at 0x801296C0, VQCodec's vtable (key function = its dtor) lives in the second unit.
 *
 * MWCC GC/1.2.5, cflags_demo + -RTTI on, C++.
 *
 * Classes recovered from the target's vtables/RTTI/extab (names from the binary's RTTI strings):
 *   MoviePlayerBase (abstract: dtor + Open/Update/Close) <- MoviePlayer (members MovieStream at +0x20,
 *   VQCodec at +0x150); Codec <- VQCodec.  VQCodec::~VQCodec is only declared here (so MoviePlayer's dtor calls it).
 *
 * How the layout is reproduced (all measured):
 *  - `#pragma defer_codegen on` (never turned off, i.e. like -inline deferred) queues every function from
 *    ~MoviePlayerBase (moviebase_dtor.h) to PlayVQMovie and code-generates them at the end of the unit in
 *    REVERSE source order: PlayVQMovie, Close, Update, Open, MovieParseAviHeader, dtor, ctor, ~MoviePlayerBase.  This
 *    lets earlier callers inline later-defined functions ("dtor inlines the base dtor, but the base dtor's text
 *    comes last").  The extern "C" prototypes __dla__FPv/__dl__FPv are used by the group members because the
 *    target calls them out of line.
 *  - .rodata order: MWCC generates the vtables/RTTI (class-name strings "MoviePlayer", "MoviePlayerBase") at
 *    the end of the unit BEFORE flushing the deferred functions, so Open's string literals ("...KnotVQ.avi",
 *    "MoviePlayer.cpp") come after the RTTI names, as in the target.  Code generated before that point (an
 *    earlier flush) would put the literals first.  Only the optimizer state at the end of the unit applies to
 *    the deferred functions (e.g. a per-function `opt_propagation off` is ignored).
 *
 *  - Built with -sym on.  MWCC then emits the code of every function whose body comes from an #included file into a
 *    per-file ".text" section placed after the main one, while extab stays in code-generation order.  operator
 *    delete[] / operator delete / MoviePlayerBase::~MoviePlayerBase are therefore defined in include/game/movie/
 *    (movie_delete_arr.h, movie_delete.h, moviebase_dtor.h): their extab follows PlayVQMovie's, Close's and the
 *    ctor's, their text comes last.  extab/extabindex now match the target (checked in a Matching link).
 *
 *  - .sdata2 pool {0.0f, 1.0f, -1.0f, -0.5f, ...}: PlayVQMovie is generated first and pools its inlined
 *    SetViewportHeight(1.0f) before dt = 0.0f, so the unreferenced static MovieResetClock (dead-stripped by mwld,
 *    as in g3dMath3D.cpp / mathfunc.c) is compiled before it to pool 0.0f first.
 */
#include "common.h"

extern "C" {
#undef NULL
#define NULL 0

/* Shared declarations for the whole translation unit. */
void* AllocHiMem(u32 size);
void __dla__FPv(void* p);
void __dl__FPv(void* p);
void ResetAllocTot(void);
void DCFlushRange(void* addr, u32 nBytes);
void DCInvalidateRange(void* addr, u32 nBytes);
void GXInvalidateTexAll(void);
u16 ReadU16LE(u8* src);
u32 ReadU32LE(u8* src);
u32 ReadF32LE(u8* src);
void* memcpy(void* dst, const void* src, u32 n);
void* memset(void* dst, int c, u32 n);
void adsPoll(void);
s32 sndCmd16(s32);
s32 sndCmd17(u8* arg0, s32 arg1);
s32 sceLseek(s32, s32, s32);
s32 sceRead(s32 fd, void* dst, s32 size);
void VQYCbCrToRGB(void* arg0, u8* p);
void VQCodebookToYUY2(void* arg0, u8* src, s32 n);
void VQCodebookToUYVY(void* arg0, u8* src, s32 n);

#include "game/movie/movie.h"
#include "dolphin/pad.h"
#include "dolphin/gx/GXStruct.h"

s32 VQDecodeFrame(VQDecoder* arg0, s32 arg1, s32 arg2, u8* arg3, BmpHeader* arg4, u8* arg5);
s32 VQUnpack(void* arg0, u8* arg1, s32 arg2, u8* arg3);

/* .sbss */
u8 gMovieFrameTimeReset;
s32 gMovieAllocCount;
MoviePlayer* gMovieStreamState __attribute__((aligned(8)));

/* .bss */
u8 gMovieTexObj[0x20];
char gMovieAudioCallback[0x18];
u8 MovieStreamReadAudio(MovieStream* arg0, u8* arg1, s32 arg2, s32 arg3);
struct RingBuf;
u8 VQMaskBitCount(void* arg0, s32 x);
u8 VQMaskShift(void* arg0, s32 x);
u8 MovieDecoderInitBuffers(MovieStream* this_, u32 size, u8 flag);
void MovieStreamStart(MovieStream* obj, s32 arg1, s32 arg2);
void MovieStreamPopChunk(MovieStream* arg0);
void* MovieStreamGetChunk(MovieStream* arg0);
void MovieStreamFill(MovieStream* s, s32 file, s32 size);
s32 RingBufRead(struct RingBuf* rb, u8* dst, s32 len, u8 consume);
s32 RingBufWrite(struct RingBuf* rb, u8* src, s32 len);
extern "C++" {
void operator delete(void* p) throw();
void operator delete[](void* p) throw();
}
struct RingBufHeap;
struct RingBufDataOwner;
void RingBufAlloc(struct RingBufHeap* this_, s32 arg1);
struct RingBufDataOwner* RingBufDestroy(struct RingBufDataOwner* this_, s16 flags);
void MovieStreamFreeBuffers(MovieStream* dec, s32 fd);
void VQLzDecompress(u8* src, s32 size, u8* dst, s32* outSize);

/* A movie-heap block: deleting one only drops the movie allocation count (the cleanup the target's
 * delete sites inline). */
struct MovieHeapObj {
    ~MovieHeapObj() throw() {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
    static void operator delete(void*) {}
};

/* ===== auto/text_800D860C.c ===== */
#pragma push
/* Functions from 0x800D860C to 0x800D8784, found by decomp-toolkit. */
#include "common.h"

static inline s32 ScaleLuma(u8 c) {
    return c * 0xE0 / 256 + 0x10;
}

static inline s32 ScaleChroma(u8 c) {
    return c * 0xE0 / 512 + 8;
}

#pragma dont_inline on
#pragma optimize_for_size on
#pragma opt_propagation off
#pragma opt_lifetimes off
void VQCodebookToYUY2(void* arg0, u8* src, s32 n) {
    u32* dst = (u32*)src;
    s32 i;

    for (i = 0; i < n * 2; i++) {
        s32 u0, u1;

        u0 = src[1] * 0xE0 / 512 + 8;
        u1 = src[4] * 0xE0 / 512 + 8;
        u1 = ((u0 + u1) << 8) | (((src[2] * 0xE0 / 512 + 8) + (src[5] * 0xE0 / 512 + 8)) << 24);
        u1 |= (src[0] * 0xE0 / 256 + 0x10) | ((src[3] * 0xE0 / 256 + 0x10) << 16);
        dst[i] = u1;
        src += 6;
    }
}
#pragma optimize_for_size on
#pragma opt_propagation off
#pragma opt_lifetimes off
void VQCodebookToUYVY(void* arg0, u8* src, s32 n) {
    u32* dst = (u32*)src;
    s32 i;

    for (i = 0; i < n * 2; i++) {
        s32 u0, u1;

        u0 = src[1] * 0xE0 / 512 + 8;
        u1 = src[4] * 0xE0 / 512 + 8;
        u1 = (u0 + u1) | (((src[2] * 0xE0 / 512 + 8) + (src[5] * 0xE0 / 512 + 8)) << 16);
        u1 |= ((src[0] * 0xE0 / 256 + 0x10) << 8) | ((src[3] * 0xE0 / 256 + 0x10) << 24);
        dst[i] = u1;
        src += 6;
    }
}
#pragma opt_lifetimes reset
#pragma opt_propagation reset
#pragma optimize_for_size reset
#pragma dont_inline reset
#pragma pop

/* ===== auto/text_800D8784.c ===== */
#pragma push




/* Codec seen as the owner of its frame buffer. */
struct CodecDataOwner {
    /* 0x00 */ u8 pad_0x00[0x18];
    /* 0x18 */ MovieHeapObj* data;
};

#pragma optimize_for_size on
s32 VQCodec::Release() {
    CodecDataOwner* this_ = (CodecDataOwner*)this;
    if (this_->data != 0) {
        delete this_->data;
    }
    this_->data = 0;
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D87FC.c ===== */
#pragma push

static inline void ConvertRGB565_87FC(u8* table, s32 count, VQDecoder* arg0) {
    u16* dst = (u16*)table;
    u8 s39 = 8 - arg0->greenBits;
    u8 s38 = 8 - arg0->blueBits;
    u8 s37 = 8 - arg0->redBits;
    s32 i;
    s32 n = count * 4;
    u8* src = table;

    for (i = 0; i < n; i++) {
        VQYCbCrToRGB(arg0, src);
        dst[i] = ((src[2] >> s37) << arg0->redShift) | (((src[0] >> s38) << arg0->blueShift) | ((src[1] >> s39) << arg0->greenShift));
        src += 3;
    }
}

#pragma optimize_for_size on
s32 VQDecodeDelta16(VQDecoder* arg0, s32 arg1, u8* arg2, s32 mode, BmpHeader* arg3, u8* dst) {
    u8* mask;
    u8* table;
    u8* idx;
    s32 count;
    s32 nbits;
    u8* m;
    u8* bitp;
    s32 dir;
    u8 bit;
    u8 bits;
    u8* p0;
    u8* p1;
    s32 row;
    s32 y;
    s32 x;

    count = ReadU16LE(arg0->data);
    nbits = ReadF32LE(arg0->data + 4);
    mask = arg0->data + 8;
    table = mask + arg0->maskSize;
    idx = table + count * 12;
    DCInvalidateRange(dst, arg0->width * arg0->height * 2);
    switch (mode) {
    case 0:
        VQCodebookToUYVY(arg0, table, count);
        break;
    case 1:
        VQCodebookToYUY2(arg0, table, count);
        break;
    case 2:
        ConvertRGB565_87FC(table, count, arg0);
        break;
    default:
        return -1;
    }
    if (arg3->height < 0) {
        dir = -1;
        row = arg0->height - 1;
    } else {
        row = 0;
        dir = 1;
    }
    if (count > 0x100) {
        bits = *idx;
        bitp = idx + 1;
        idx += (nbits + 7) / 8;
        bit = 0;
        arg0->width *= 2;
        for (y = 0; y < arg0->height; y += 2) {
            p0 = dst + (row & ~3) * arg0->width;
            p0 += (row & 3) * 8;
            p1 = p0 + dir * 8;
            m = mask + (y / 4) * arg0->maskStride;
            x = 0;
            do {
                if ((1 << ((x >> 3) & 7)) & m[(x >> 3) / 8]) {
                    u32 k = *idx;
                    u32* entry;
                    k = (k & 0xFF) | (((bits >> bit) & 1) << 8);
                    entry = (u32*)(table + k * 8);
                    *(u32*)p0 = entry[0];
                    bit++;
                    idx++;
                    *(u32*)p1 = entry[1];
                    if (bit == 8) {
                        bits = *bitp++;
                        bit = 0;
                    }
                }
                p0 += (x & 4) * 6 + 4;
                p1 += (x & 4) * 6 + 4;
                x += 4;
            } while (x < arg0->width);
            row += dir * 2;
        }
        arg0->width /= 2;
    } else {
        arg0->width *= 2;
        for (y = 0; y < arg0->height; y += 2) {
            p0 = dst + (row & ~3) * arg0->width;
            p0 += (row & 3) * 8;
            p1 = p0 + dir * 8;
            m = mask + (y / 4) * arg0->maskStride;
            x = 0;
            do {
                if ((1 << ((x >> 3) & 7)) & m[(x >> 3) / 8]) {
                    u32* entry = (u32*)(table + *idx * 8);
                    idx++;
                    *(u32*)p0 = entry[0];
                    *(u32*)p1 = entry[1];
                }
                p0 += (x & 4) * 6 + 4;
                p1 += (x & 4) * 6 + 4;
                x += 4;
            } while (x < arg0->width);
            row += dir * 2;
        }
        arg0->width /= 2;
    }
    DCFlushRange(dst, arg0->width * arg0->height * 2);
    GXInvalidateTexAll();
    arg0->frameCount++;
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D8BCC.c ===== */
#pragma push


static inline void ConvertRGB565(u8* data, s32 count, VQDecoder* arg0) {
    s32 i;
    s32 n = count * 4;
    u8* src = data;
    u8 s39 = 8 - arg0->greenBits;
    u8 s38 = 8 - arg0->blueBits;
    u8 s37 = 8 - arg0->redBits;

    for (i = 0; i < n; i++) {
        VQYCbCrToRGB(arg0, src);
        ((u16*)data)[i] = ((src[2] >> s37) << arg0->redShift) | (((src[0] >> s38) << arg0->blueShift) | ((src[1] >> s39) << arg0->greenShift));
        src += 3;
    }
}

#pragma optimize_for_size on
s32 VQDecodeFull16(VQDecoder* arg0, s32 arg1, u8* arg2, s32 mode, BmpHeader* arg3, u8* dst) {
    u8* table;
    u8* idx;
    s32 count;
    s32 dir;
    s32 off;
    u32 c;
    s32 step;
    u8* p0;
    u8* p1;
    s32 x;

    count = ReadU16LE(arg0->data);
    table = arg0->data + 4;
    idx = table + count * 12;
    DCInvalidateRange(dst, arg0->width * arg0->height * 2);
    switch (mode) {
    case 0:
        VQCodebookToUYVY(arg0, table, count);
        break;
    case 1:
        VQCodebookToYUY2(arg0, table, count);
        break;
    case 2:
        ConvertRGB565(table, count, arg0);
        break;
    default:
        return -1;
    }
    {
        u8* bitp;
        u8 bit;
        u8 bits;
        s32 y;
        s32 row;

        if (arg3->height < 0) {
            dir = -1;
            row = arg0->height - 1;
        } else {
            row = 0;
            dir = 1;
        }
        if (count > 0x100) {
            bits = *idx;
            bitp = idx + 1;
            off = dir * 8;
            idx += arg0->width / 2 * arg0->height / 2 / 8;
            bit = 0;
            arg0->width *= 2;
            step = dir * 2;
            for (y = 0; y < arg0->height; y += 2) {
                p0 = dst + (row & ~3) * arg0->width;
                p0 += (row & 3) * 8;
                p1 = p0 + off;
                x = 0;
                do {
                    u32 k;
                    u32* entry;
                    k = c = *idx;
                    k = (k & 0xFF) | (((bits >> bit) & 1) << 8);
                    entry = (u32*)(table + k * 8);
                    *(u32*)p0 = entry[0];
                    bit++;
                    idx++;
                    *(u32*)p1 = entry[1];
                    if (bit == 8) {
                        bits = *bitp++;
                        bit = 0;
                    }
                    p0 += (x & 4) * 6 + 4;
                    p1 += (x & 4) * 6 + 4;
                    x += 4;
                } while (x < arg0->width);
                row += step;
            }
            arg0->width /= 2;
        } else {
            arg0->width *= 2;
            for (y = 0; y < arg0->height; y += 2) {
                p0 = dst + (row & ~3) * arg0->width;
                p0 += (row & 3) * 8;
                p1 = p0 + dir * 8;
                x = 0;
                do {
                    u32* entry = (u32*)(table + *idx * 8);
                    *(u32*)p0 = entry[0];
                    idx++;
                    *(u32*)p1 = entry[1];
                    p0 += (x & 4) * 6 + 4;
                    p1 += (x & 4) * 6 + 4;
                    x += 4;
                } while (x < arg0->width);
                row += dir * 2;
            }
            arg0->width /= 2;
        }
    }
    DCFlushRange(dst, arg0->width * arg0->height * 2);
    GXInvalidateTexAll();
    arg0->frameCount++;
    return 0;
}
#pragma pop

/* ===== auto/text_800D8F28.c ===== */
#pragma push


typedef struct {
    u8 color[4][3];
} PaletteEntry;

static inline void ConvertEntry(VQDecoder* arg0, u8* entry) {
    VQYCbCrToRGB(arg0, entry);
    VQYCbCrToRGB(arg0, entry + 3);
    VQYCbCrToRGB(arg0, entry + 6);
    VQYCbCrToRGB(arg0, entry + 9);
}

#pragma opt_propagation off
s32 VQDecodeDelta24(VQDecoder* arg0, s32 arg1, u8* arg2, BmpHeader* arg3, u8* dst) {
    u8* row;
    s32 nbits;
    u8* mask;
    u8* table;
    s32 stride;
    u8* idx;
    u8* bitp;
    u8 bit;
    s32 count;
    s32 bits;
    s32 y;
    s32 x;
    u8* entry;
    s32 i;

    count = ReadU16LE(arg0->data);
    nbits = ReadF32LE(arg0->data + 4);
    mask = arg0->data + 8;
    table = mask + arg0->maskSize;
    idx = table + count * sizeof(PaletteEntry);
    for (i = 0; i < count; i++) {
        ConvertEntry(arg0, table + i * sizeof(PaletteEntry));
    }
    if (arg3->height < 0) {
        dst += arg0->width * (arg0->height - 1) * 3;
        stride = -arg0->width * 3;
    } else {
        stride = arg0->width * 3;
    }
    if (count > 0x100) {
        bitp = idx;
        idx += (nbits + 7) / 8;
        bits = *bitp++;
        bit = 0;
        for (y = 0; y < arg0->height; y += 2) {
            row = mask + (y / 4) * arg0->maskStride;
            for (x = 0; x < arg0->width; x += 2) {
                if (row[(x >> 2) / 8] & (1 << ((x >> 2) & 7))) {
                    entry = table + (*idx | ((bits >> bit) & 1) << 8) * 12;
                    idx++;
                    memcpy(dst, entry, 6);
                    memcpy(dst + stride, entry + 6, 6);
                    if (++bit == 8) {
                        bits = *bitp++;
                        bit = 0;
                    }
                }
                dst += 6;
            }
            dst += stride;
        }
    } else {
        s32 y;
        s32 x;
        for (y = 0; y < arg0->height; y += 2) {
            row = mask + (y / 4) * arg0->maskStride;
            for (x = 0; x < arg0->width; x += 2) {
                s32 col = x >> 2;
                if (row[col >> 3] & (1 << (col & 7))) {
                    entry = table + *idx * 12;
                    idx++;
                    memcpy(dst, entry, 6);
                    memcpy(dst + stride, entry + 6, 6);
                }
                dst += 6;
            }
            dst += stride;
        }
    }
    arg0->frameCount++;
    return 0;
}
#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_800D91B4.c ===== */
#pragma push



s32 VQDecodeFull24(VQDecoder* arg0, s32 arg1, u8* arg2, BmpHeader* arg3, u8* dst) {
    u8* table;
    s32 stride;
    u8* idx;
    u8* bitp;
    u8 bit;
    s32 bits;
    s32 count;
    s32 off;
    s32 y;
    s32 x;
    u8* entry;
    s32 i;

    count = ReadU16LE(arg0->data);
    table = arg0->data + 4;
    idx = table + count * 12;
    for (i = 0, off = 0; i < count; i++, off += 12) {
        entry = table + off;
        VQYCbCrToRGB(arg0, entry);
        VQYCbCrToRGB(arg0, entry + 3);
        VQYCbCrToRGB(arg0, entry + 6);
        VQYCbCrToRGB(arg0, entry + 9);
    }
    if (arg3->height < 0) {
        dst += arg0->width * (arg0->height - 1) * 3;
        stride = -arg0->width * 3;
    } else {
        stride = arg0->width * 3;
    }
    if (count > 0x100) {
        bitp = idx;
        idx += arg0->width / 2 * arg0->height / 2 / 8;
        bits = *bitp++;
        bit = 0;
        for (y = 0; y < arg0->height; y += 2) {
            for (x = 0; x < arg0->width; x += 2) {
                entry = table + (*idx | ((bits >> bit) & 1) << 8) * 12;
                idx++;
                memcpy(dst, entry, 6);
                memcpy(dst + stride, entry + 6, 6);
                if (++bit == 8) {
                    bits = *bitp++;
                    bit = 0;
                }
                dst += 6;
            }
            dst += stride;
        }
    } else {
        for (y = 0; y < arg0->height; y += 2) {
            for (x = 0; x < arg0->width; x += 2) {
                entry = table + *idx * 12;
                idx++;
                memcpy(dst, entry, 6);
                memcpy(dst + stride, entry + 6, 6);
                dst += 6;
            }
            dst += stride;
        }
    }
    arg0->frameCount++;
    return 0;
}
#pragma pop

/* ===== auto/text_800D93D4.c ===== */
#pragma push
s32 VQDecodeFrame(VQDecoder* arg0, s32 arg1, s32 arg2, u8* arg3, BmpHeader* arg4, u8* arg5) {
    u8 sp20[8];
    s32 size;
    u8 compressed;

    size = ((s32*)arg2)[5];
    if ((s32)ReadF32LE(arg3) > 1) {
        size = ReadF32LE(arg3);
        arg3 += 8;
    }
    VQUnpack(sp20, arg3, size, arg0->data);
    compressed = ReadU16LE(arg0->data + 2) != 0;
    if (!compressed) {
        switch (arg4->compression) {
        case 0:
        case 3:
            if (arg4->bitCount == 24) {
                return VQDecodeDelta24(arg0, arg2, arg3, arg4, arg5);
            }
            if (arg4->bitCount == 16) {
                return VQDecodeDelta16(arg0, arg2, arg3, 2, arg4, arg5);
            }
            break;
        case 0x59565955:
            return VQDecodeDelta16(arg0, arg2, arg3, 0, arg4, arg5);
        case 0x32595559:
            return VQDecodeDelta16(arg0, arg2, arg3, 1, arg4, arg5);
        }
    } else {
        switch (arg4->compression) {
        case 0:
        case 3:
            if (arg4->bitCount == 24) {
                return VQDecodeFull24(arg0, arg2, arg3, arg4, arg5);
            }
            if (arg4->bitCount == 16) {
                return VQDecodeFull16(arg0, arg2, arg3, 2, arg4, arg5);
            }
            break;
        case 0x59565955:
            return VQDecodeFull16(arg0, arg2, arg3, 0, arg4, arg5);
        case 0x32595559:
            return VQDecodeFull16(arg0, arg2, arg3, 1, arg4, arg5);
        }
    }
    return -1;
}
#pragma pop

/* ===== auto/text_800D9614.c ===== */
#pragma push
void VQCodec::DecodeAlt(VQDecodeArgs* arg1) {
    s32 a = arg1->srcFormat;
    BmpHeader* b = arg1->dstFormat;
    u8* c = arg1->srcData;
    u8* d = arg1->dstData;
    VQDecodeFrame(this, arg1->unk_0x0, a, c, b, d);
}
#pragma pop

/* ===== auto/text_800D9648.c ===== */
#pragma push
void VQCodec::Decode(VQDecodeArgs* arg1) {
    s32 a = arg1->srcFormat;
    BmpHeader* b = arg1->dstFormat;
    u8* c = arg1->srcData;
    u8* d = arg1->dstData;
    VQDecodeFrame(this, arg1->unk_0x0, a, c, b, d);
}
#pragma pop

/* ===== auto/text_800D967C.c ===== */
#pragma push


void VQCodec::SetFormatArgs(VQSetFormatArgs *arg1) {
    s32 b = arg1->dstFormat;
    s32 a = arg1->srcFormat;

    SetFormat(a, (BmpHeader*)b);
}
#pragma pop

/* ===== auto/text_800D96B0.c ===== */
#pragma push



#define NOTHROW throw()

static inline void* alloc_800D96B0(s32 size) {
    gMovieAllocCount++;
    void* ref = AllocHiMem(size);
    return ref;
}

#pragma optimize_for_size on
s32 VQCodec::SetFormat(s32 unused, BmpHeader* hdr) {
    s32 size;
    s32 half;

    width = hdr->width;
    height = hdr->height >= 0 ? hdr->height : -hdr->height;
    bitCount = hdr->bitCount;
    maskStride = (width + 31) / 32;
    maskSize = (height / 4) * maskStride;
    half = ((width / 2) * height) / 2;
    size = half + 0x1802;
    size += half / 8;
    size += maskSize;
    if (hdr->bitCount == 16) {
        if (hdr->compression == 0) {
            redShift = 0;
            redBits = 5;
            greenShift = 5;
            greenBits = 5;
            blueShift = 10;
            blueBits = 5;
        } else if (hdr->compression == 3) {
            redShift = VQMaskShift(this, hdr->masks[0]);
            redBits = VQMaskBitCount(this, hdr->masks[0]);
            greenShift = VQMaskShift(this, hdr->masks[1]);
            greenBits = VQMaskBitCount(this, hdr->masks[1]);
            blueShift = VQMaskShift(this, hdr->masks[2]);
            blueBits = VQMaskBitCount(this, hdr->masks[2]);
        }
    }
    if (data != NULL) {
        delete (MovieHeapObj*)data;
    }
    data = (u8*)alloc_800D96B0(size + 0x134);
    frameCount = 0;
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D9874.c ===== */
#pragma push
/* Functions from 0x800D9874 to 0x800D99AC, found by decomp-toolkit. */
#include "common.h"

s32 MovieValidateFrameFormat(void *unused, void *arg1, s32 unused2) {
    BmpHeader *dst;
    BmpHeader *src;
    s32 w;
    s32 h;
    s32 dh;

    src = *(BmpHeader **)((u8 *)arg1 + 4);
    dst = *(BmpHeader **)((u8 *)arg1 + 0xC);
    w = src->width;
    h = src->height;

    if ((w % 4) != 0 || (h % 4) != 0) {
        return -2;
    }
    if (src->compression != 0x5644564D || src->bitCount != 0x18) {
        return -2;
    }
    if (dst == NULL) {
        return 0;
    }
    dh = dst->height;
    if (dst->width != w || (dh != h && dh != -h)) {
        return -2;
    }
    switch (dst->compression) {
    case 0:
        if (dst->bitCount != 0x18 && dst->bitCount != 0x10) {
            return -2;
        }
        break;
    case 3:
        if (dst->bitCount != 0x10) {
            return -2;
        }
        break;
    case 0x32595559:
    case 0x59565955:
        if (dst->bitCount != 0x10) {
            return -2;
        }
        break;
    default:
        return -2;
    }
    return 0;
}
#pragma pop

/* ===== auto/text_800D99AC.c ===== */
#pragma push

#pragma auto_inline off
s32 VQGetOutputFormat(void* arg0, BmpHeader *arg1, BmpHeader *arg2) {
    s32 width;
    s32 height;

    if (arg2 == NULL) {
        return 0x38;
    }
    memcpy(arg2, arg1, arg1->size);
    width = arg2->width;
    height = arg2->height;
    arg2->bitCount = 0x18;
    arg2->compression = 0;
    arg2->sizeImage = width * height * 3;
    return 0;
}
#pragma auto_inline reset
#pragma pop

/* ===== auto/text_800D9A14.c ===== */
#pragma push



#pragma optimize_for_size on
s32 RingBufRead(RingBuf *rb, u8 *dst, s32 len, u8 consume) {
    s32 used;
    s32 n;

    if (rb->head >= rb->tail) {
        used = rb->head - rb->tail;
    } else {
        used = rb->size + (rb->head - rb->tail);
    }
    if (len > used) {
        return 0;
    }
    if (consume) {
        n = rb->size - rb->tail;
        if (n > len) {
            n = len;
        }
        memcpy(dst, rb->data + rb->tail, n);
        dst += n;
        len -= n;
        rb->tail += n;
        if (rb->tail == rb->size) {
            rb->tail = 0;
        }
        if (len != 0) {
            memcpy(dst, rb->data, len);
            rb->tail += len;
        }
    } else {
        n = rb->size - rb->tail;
        if (n > len) {
            n = len;
        }
        memcpy(dst, rb->data + rb->tail, n);
        dst += n;
        len -= n;
        if (len != 0) {
            memcpy(dst, rb->data, len);
        }
    }
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D9B48.c ===== */
#pragma push



#pragma optimize_for_size on
s32 RingBufWrite(RingBuf *rb, u8 *src, s32 len) {
    s32 used;
    s32 n;

    if (rb->head >= rb->tail) {
        used = rb->head - rb->tail;
    } else {
        used = rb->size + (rb->head - rb->tail);
    }
    if (len > rb->size - used - 1) {
        return 0;
    }
    n = rb->size - rb->head;
    if (n > len) {
        n = len;
    }
    memcpy(rb->data + rb->head, src, n);
    src += n;
    len -= n;
    rb->head += n;
    if (rb->head == rb->size) {
        rb->head = 0;
    }
    if (len != 0) {
        memcpy(rb->data, src, len);
        rb->head += len;
    }
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D9C34.c ===== */
#pragma push
/* Functions from 0x800D9C34 to 0x800D9C5C, found by decomp-toolkit. */
#include "common.h"

#pragma dont_inline on
s32 RingBufUsed(RingBuf *arg0) {
    s32 temp_r0;
    s32 temp_r4;

    temp_r4 = arg0->head;
    temp_r0 = arg0->tail;
    if (temp_r4 >= temp_r0) {
        return temp_r4 - temp_r0;
    }
    return arg0->size + (temp_r4 - temp_r0);
}
#pragma dont_inline reset
#pragma pop

/* ===== auto/text_800D9C5C.c ===== */
#pragma push



/* RingBuf whose buffer is a movie-heap block. */
typedef struct RingBufHeap {
    /* 0x00 */ struct MovieHeapObj* data;
    /* 0x04 */ s32 size;
    /* 0x08 */ s32 head;
    /* 0x0C */ s32 tail;
} RingBufHeap;


static inline MovieHeapObj* newRef_800D9C5C(s32 size) {
    gMovieAllocCount++;
    MovieHeapObj* ref = (MovieHeapObj*)AllocHiMem(size);
    return ref;
}

#pragma optimize_for_size on
#pragma auto_inline off
extern "C" void RingBufAlloc(RingBufHeap* this_, s32 arg1) {
    delete this_->data;
    this_->data = 0;
    this_->size = arg1;
    this_->data = newRef_800D9C5C(this_->size);
    this_->tail = 0;
    this_->head = 0;
}
#pragma auto_inline reset
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D9CF4.c ===== */
#pragma push



/* RingBuf seen as the owner of its buffer. */
struct RingBufDataOwner {
    /* 0x00 */ MovieHeapObj* data;
};

static inline void free_800D9CF4(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

#pragma optimize_for_size on
#pragma auto_inline off
extern "C" RingBufDataOwner* RingBufDestroy(RingBufDataOwner* this_, s16 flags) {
    if (this_ != NULL) {
        delete this_->data;
        if (flags > 0) {
            free_800D9CF4(this_);
        }
    }
    return this_;
}
#pragma auto_inline reset
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D9DA4.c ===== */
#pragma push
/* Functions from 0x800D9DA4 to 0x800D9DBC, found by decomp-toolkit. */
#include "common.h"

#pragma dont_inline on
void RingBufInit(RingBuf *arg0) {
    arg0->size = 0;
    arg0->data = 0;
    arg0->tail = 0;
    arg0->head = 0;
}
#pragma dont_inline reset
#pragma pop

/* ===== auto/text_800D9DBC.c ===== */
#pragma push

s32 VQUnpack(void* arg0, u8* arg1, s32 arg2, u8* arg3) {
    s32 result;

    VQLzDecompress(arg1, arg2, arg3, &result);
    return result;
}
#pragma pop

/* ===== auto/text_800D9DF0.c ===== */
#pragma push

#pragma optimize_for_size on
void VQLzDecompress(u8 *src, s32 size, u8 *dst, s32 *outSize) {
    u8 *out;
    u8 *limit;
    u32 flags = 1;
    u8 *end = src + size;
    s32 count;
    u8 *p;

    out = dst;
    p = src + 4;
    limit = end - 0x20;
    if (*src == 1) {
        memcpy(dst, p, size - 4);
        *outSize = size - 4;
        return;
    }
    while (p != end) {
        if (flags == 1) {
            flags = p[0] | 0x10000;
            flags |= p[1] << 8;
            p += 2;
        }
        if (p <= limit) {
            count = 16;
        } else {
            count = 1;
        }
        while (count--) {
            if (flags & 1) {
                u32 len = p[0];
                u8 *copy = out - (((len << 4) & 0xF00) | p[1]);
                p += 2;
                len &= 0xF;
                out[0] = copy[0];
                out[1] = copy[1];
                out[2] = copy[2];
                copy += 3;
                out += 3;
                while (len--) {
                    *out++ = *copy++;
                }
            } else {
                *out++ = *p++;
            }
            flags >>= 1;
        }
    }
    *outSize = out - dst;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D9F20.c ===== */
#pragma push


static inline u8 fn_800D9F20_read(u8 *dst, u32 offset, u32 size) {
    return MovieStreamReadAudio(&gMovieStreamState->stream, dst, offset, size);
}

#pragma auto_inline off
void MovieServeAudio(MovieAudioState *p) {
    u32 n;
    if (p->active != 0) {
        adsPoll();
        if (p->pending != 0) {
            p->pending -= sndCmd17(p->buffer + p->blockSize - p->pending, p->pending);
        }
        if (p->pending == 0) {
            n = gMovieStreamState->audioInfo.length - p->readPos;
            if (n > 0xC000) {
                n = 0xC000;
            }
            p->blockSize = n;
            if (fn_800D9F20_read(p->buffer, p->readPos, p->blockSize)) {
                p->pending = p->blockSize;
                p->readPos += p->blockSize;
            }
        }
    }
}
#pragma auto_inline reset
#pragma pop

/* ===== auto/text_800D9FEC.c ===== */
#pragma push





extern "C" {
void SetMultiPassTextureParams(s32);
void SetCullMode(s32);
void SetPerspectiveMode(s32);
void SetViewportHeight(f32);
void SetVertexFormat(s32);
void pbTextureFormatTextureCache(s32);
void pbPulseTime(void);
void DEMODoneRender(void);
void DEMOSwapBuffers(void);
void sysResetService(void);
PADStatus *G3DGetPadStatusBuffer(void);
void GXBegin(s32, s32, s32);
void GXSetChanMatColor(s32, GXColor);
void GXInitTexObj(void *obj, void *image, u16 width, u16 height, s32 format, s32 wrapS, s32 wrapT, u8 mipmap);
void GXLoadTexObj(void *obj, s32 id);
void GXSetZMode(s32, s32, s32);

extern u8 gMsgBoxShown;
extern u32 sSeconds;
}

static inline void *alloc_800D9FEC(s32 size) {
    void *p;

    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

static inline void free_800D9FEC(void *p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

inline void *operator new[](unsigned long size) {
    void *p;
    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

static inline void setup_800D9FEC(u8 *t) {
    GXColor color;

    color.r = 0xFF;
    color.g = 0xFF;
    color.b = 0xFF;
    color.a = 0xFF;
    SetMultiPassTextureParams(0);
    SetCullMode(0);
    SetPerspectiveMode(0);
    SetViewportHeight(1.0f);
    SetVertexFormat(2);
    pbTextureFormatTextureCache(1);
    GXInvalidateTexAll();
    GXLoadTexObj(t, 0);
    GXSetChanMatColor(4, color);
    GXSetZMode(1, 6, 1);
}

static inline void updateLock_800D9FEC(MovieAudioState *p) {
    u32 n;

    if (p->active != 0) {
        adsPoll();
        if (p->pending != 0) {
            p->pending -= sndCmd17(p->buffer + p->blockSize - p->pending, p->pending);
        }
        if (p->pending == 0) {
            n = gMovieStreamState->audioInfo.length - p->readPos;
            if (n > 0xC000) {
                n = 0xC000;
            }
            p->blockSize = n;
            {
                s32 d = p->blockSize;
                s32 c = p->readPos;
                u8 *b = p->buffer;
                MovieStream *a = &gMovieStreamState->stream;

                if (MovieStreamReadAudio(a, b, c, d)) {
                    p->pending = p->blockSize;
                    p->readPos += p->blockSize;
                }
            }
        }
    }
}

typedef union {
    u8 u8;
    u16 u16;
    u32 u32;
    u64 u64;
    s8 s8;
    s16 s16;
    s32 s32;
    s64 s64;
    f32 f32;
    f64 f64;
} PPCWGPipe_800D9FEC;
volatile PPCWGPipe_800D9FEC GXWGFifo_800D9FEC : 0xCC008000;

static inline void vertex_800D9FEC(f32 x, f32 y, f32 z, f32 s, f32 t) {
    GXWGFifo_800D9FEC.f32 = x;
    GXWGFifo_800D9FEC.f32 = y;
    GXWGFifo_800D9FEC.f32 = z;
    GXWGFifo_800D9FEC.f32 = s;
    GXWGFifo_800D9FEC.f32 = t;
}

#pragma pop

/* ===== auto/text_800DA60C.c ===== */
#pragma push




typedef struct MoviePath {
    char str[0x100];
} MoviePath;

/* .rodata of the movie player: the first two blocks of the string area.  The RTTI class-name strings
 * and Open's two string literals follow (see the note at the top of the file). */
typedef struct VQMoviePaths {
    /* 0x000 */ MoviePath path;
    /* 0x100 */ char midway[0x20];
} VQMoviePaths;

const VQMoviePaths gVQMoviePaths = {
    {"Gauntlet/VQMovies/@"},
    "Gauntlet/VQMovies/midway.avi",
};




void AudioStreamStop(void);
void sceClose(s32);
#define NOTHROW throw()

static inline void* alloc_800DA60C(s32 size) {
    void* p;

    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

/* MovieAudioState with its constructor (Update allocates it with new). */
class MovieAudioStateObj {
public:
    /* 0x00 */ s32 unk_0x00;
    /* 0x04 */ u8* buffer;
    /* 0x08 */ s32 pending;
    /* 0x0C */ s32 readPos;
    /* 0x10 */ s32 blockSize;
    /* 0x14 */ u8 active;
    void* operator new(unsigned long size) { return alloc_800DA60C(size); }
    MovieAudioStateObj() {
        unk_0x00 = sndCmd16(0xC000);
        buffer = (u8*)alloc_800DA60C(0xC000);
        blockSize = 0;
        readPos = 0;
        pending = 0;
        active = 0;
    }
};


/* The VQCodec member seen through its vtable (vptr at +0x20), so the calls stay virtual. */
class CodecVtblView {
public:
    u8 pad_0x00[0x20];
    virtual void Dtor();
    virtual void SetFormat();
    virtual void SetFormatArgs(void* arg0, s32 arg1);
    virtual void Decode();
    virtual void DecodeAlt(void* arg0, s32 arg1);
    virtual void Release();
};

static inline void free_800DA60C(void* p) NOTHROW {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}


/* Unreferenced in the shipped game, so mwld dead-strips its code, but it is compiled before PlayVQMovie and its
 * 0.0f is therefore the first entry of this unit's .sdata2 pool ({0.0f, 1.0f, -1.0f, -0.5f, ...}; PlayVQMovie
 * alone would pool its inlined SetViewportHeight(1.0f) first).  Same reset as the start of MoviePlayer::Open.
 * Must stay a leaf (no call, no extab record). */
static void MovieResetClock(MoviePlayer* player) {
    player->playTime = 0.0f;
    player->frameIndex = 0;
}

u8 MovieParseAviHeader(MoviePlayer* this_, u8* data);
#pragma defer_codegen on
#include "game/movie/moviebase_dtor.h"
MoviePlayer::MoviePlayer() {
    fd = 0;
    audio = 0;
}
#pragma optimize_for_size on
MoviePlayer::~MoviePlayer() {
    MovieAudioState* lock;

    if (fd != 0) {
        sceClose(fd);
    }
    if (audio != NULL) {
        AudioStreamStop();
        if ((lock = audio) != NULL) {
            AudioStreamStop();
            __dla__FPv(lock->buffer);
            __dl__FPv(lock);
        }
    }
}
#pragma optimize_for_size reset
static inline void readStrh_800DA60C(AviStreamInfo* dst, u8* p) {
    dst->fccType = ReadF32LE(p);
    dst->fccHandler = ReadF32LE(p + 0x4);
    dst->flags = ReadF32LE(p + 0x8);
    dst->caps = ReadF32LE(p + 0xC);
    dst->priority = ReadU16LE(p + 0x10);
    dst->language = ReadU16LE(p + 0x12);
    dst->scale = ReadF32LE(p + 0x14);
    dst->rate = ReadF32LE(p + 0x18);
    dst->start = ReadF32LE(p + 0x1C);
    dst->length = ReadF32LE(p + 0x20);
    dst->initialFrames = ReadF32LE(p + 0x24);
    dst->suggestedBufferSize = ReadF32LE(p + 0x28);
    dst->quality = ReadF32LE(p + 0x2C);
    dst->sampleSize = ReadF32LE(p + 0x30);
}

static inline void readStrf_800DA60C(BmpHeader* dst, u8* p) {
    dst->size = ReadF32LE(p);
    dst->width = ReadU32LE(p + 0x4);
    dst->height = ReadU32LE(p + 0x8);
    dst->planes = ReadU16LE(p + 0xC);
    dst->bitCount = ReadU16LE(p + 0xE);
    dst->compression = ReadF32LE(p + 0x10);
    dst->sizeImage = ReadF32LE(p + 0x14);
    dst->xPelsPerMeter = ReadU32LE(p + 0x18);
    dst->yPelsPerMeter = ReadU32LE(p + 0x1C);
    dst->clrUsed = ReadF32LE(p + 0x20);
    dst->clrImportant = ReadF32LE(p + 0x24);
    dst->masks[0] = ReadF32LE(p + 0x28);
    dst->masks[1] = ReadF32LE(p + 0x2C);
    dst->masks[2] = ReadF32LE(p + 0x30);
}

static inline s32 chunkSize_800DA60C(u8* p) {
    return ReadF32LE(p + 0x4) + 0x8;
}
u8 MovieParseAviHeader(MoviePlayer* this_, u8* data) {
    u8* p;
    u8* hdr;
    s32 off;
    s32 next;

    this_->hasAudio = 0;
    if (ReadF32LE(data) != 0x46464952 || ReadF32LE(data + 8) != 0x20495641) {
        return 0;
    }
    off = ReadF32LE(data + 0x1C) + 0x20;
    if (ReadF32LE(data + off) != 0x5453494C) {
        return 0;
    }
    next = off + ReadF32LE(data + off + 4) + 8;
    off += 0x10;
    if (ReadF32LE(data + off + 4) != 0x73646976) {
        return 0;
    }
    p = data + off + 4;
    readStrh_800DA60C(&this_->videoInfo, p);
    off += ReadF32LE(data + off);
    if (ReadF32LE(data + off + 4) != 0x66727473) {
        return 0;
    }
    hdr = data + (off + 0xC);
    readStrf_800DA60C(&this_->fileFormat, hdr);
    hdr = data + next;
    if (ReadF32LE(hdr) == 0x5453494C && ReadF32LE(hdr + 0x14) == 0x73647561) {
        this_->hasAudio = 1;
        readStrh_800DA60C(&this_->audioInfo, hdr += 0x14);
    }
    return 1;
}

u8 sceFileExists(char*);
s32 sceOpen(char*, ...);
void sysAssertFailed(char*, char*, s32);
#pragma readonly_strings on
s32 MoviePlayer::Open(char* name) {
    const VQMoviePaths* strings = &gVQMoviePaths;
    u8 raw[0x1020];
    u8* data;
    char* file;
    s32 i;
    MovieAudioState* lock;

    data = raw;
    data += (0x20 - ((u32)data & 0x1F)) & 0x1F;
    playTime = 0.0f;
    frameIndex = 0;
    if (fd != 0) {
        sceClose(fd);
        fd = 0;
    }
    if (audio != 0) {
        AudioStreamStop();
        if ((lock = audio) != 0) {
            AudioStreamStop();
            __dla__FPv(lock->buffer);
            __dl__FPv(lock);
        }
        audio = 0;
    }
    file = name;
    if (!sceFileExists(file)) {
        MoviePath path = strings->path;
        s32 j;
        char* ext;

        for (i = 0; path.str[i] != '@'; i++) {
        }
        for (j = 0; name[j] != 0; j++, i++) {
            path.str[i] = name[j];
        }
        path.str[i] = '.';
        path.str[i + 1] = 'a';
        path.str[i + 2] = 'v';
        path.str[i + 3] = 'i';
        path.str[i + 4] = 0;
        file = path.str;
        if (!sceFileExists(file)) {
            file = "Gauntlet/VQMovies/KnotVQ.avi";
            if (!sceFileExists(file)) {
                sysAssertFailed(name, "MoviePlayer.cpp", 0xC0);
                return 0;
            }
        }
    }
    fd = sceOpen(file, 1);
    sceRead(fd, data, 0x1000);
    if (!MovieParseAviHeader((MoviePlayer*)this, data)) {
        return 0;
    }
    frameRate = (f64)videoInfo.rate / (f64)videoInfo.scale;
    frameInterval = 1.0f / frameRate;
    moviOffset = 0;
    {
        int pos;

        for (pos = 0; pos < 0x1000; pos += 4) {
            if (ReadF32LE(data + pos) == 0x4B4E554A) {
                moviOffset = pos + 4;
                break;
            }
        }
        if (moviOffset != 0) {
            moviOffset = 0;
            for (; pos < 0x1000; pos += 4) {
                if (ReadF32LE(data + pos) == 0x69766F6D) {
                    moviOffset = pos + 4;
                    break;
                }
            }
        }
    }
    if (moviOffset == 0) {
        moviOffset = 0x800;
    }
    sceLseek(fd, moviOffset, 0);
    VQGetOutputFormat(&codec, &fileFormat, &outFormat);
    outFormat.bitCount = 0x10;
    outFormat.compression = 3;
    outFormat.masks[0] = 0xF800;
    outFormat.masks[1] = 0x7E0;
    outFormat.masks[2] = 0x1F;
    outFormat.sizeImage = outFormat.width * outFormat.height * 2;
    outFormat.height = -outFormat.height;
    decodeArgs.srcFormat = (s32)&fileFormat;
    decodeArgs.dstFormat = &outFormat;
    if (MovieValidateFrameFormat(&codec, &decodeArgs, 0) != 0) {
        return 0;
    }
    ((CodecVtblView*)&codec)->SetFormatArgs(&decodeArgs, 0);
    MovieDecoderInitBuffers(&stream, 0x80000, hasAudio);
    MovieStreamStart(&stream, fd, moviOffset);
    stream.maxFrames = videoInfo.length;
    firstUpdate = 1;
    stopped = 0;
    gMovieFrameTimeReset = 0;
    return 1;
}
#undef this_
#pragma readonly_strings reset
void sndCmdA(s32, s32, s32, char*);
void MovieServeAudio(MovieAudioState*);
u32 __cvt_fp2unsigned(f32);
extern s32 sAudioVolMusic;
u8 MovieParseAviHeader(MoviePlayer* this_, u8* data);
bool MoviePlayer::Update(void* buf, f32 dt) {
    MoviePlayer* this_ = (MoviePlayer*)this;
    u32 arg1 = (u32)buf;
    MovieChunk* e;
    CodecVtblView* codec;
    MovieAudioStateObj* newLock;

    if (this_->fd == 0 || this_->stopped != 0) {
        return false;
    }
    if (gMovieFrameTimeReset != 0) {
        dt = 0.0f;
        gMovieFrameTimeReset = 0;
    }
    if (dt > 0.05f) {
        dt = 0.016666668f;
    }
    MovieStreamFill(&this_->stream, this_->fd, 0xA000);
    if (this_->firstUpdate != 0) {
        if (this_->hasAudio != 0) {
            MovieAudioState* lock;

            newLock = new MovieAudioStateObj;
            this_->audio = (MovieAudioState*)newLock;
            lock = this_->audio;
            lock->active = MovieStreamReadAudio(&gMovieStreamState->stream, lock->buffer, 0, 0xC000);
            if (lock->active != 0) {
                lock->pending = lock->readPos = 0xC000;
                lock->pending -= sndCmd17(lock->buffer, 0x6000);
                lock->pending -= sndCmd17(lock->buffer + 0x6000, 0x6000);
                MovieServeAudio(lock);
                sndCmdA(sAudioVolMusic, 0, 1, gMovieAudioCallback);
            }
        }
        this_->firstUpdate = 0;
    } else {
        this_->playTime += dt;
    }
    if (__cvt_fp2unsigned(this_->playTime / this_->frameInterval) > this_->frameIndex) {
        this_->frameIndex++;
        e = (MovieChunk*)MovieStreamGetChunk(&this_->stream);
        while (e != NULL && (u32)e->video == 0) {
            MovieStreamPopChunk(&this_->stream);
            e = (MovieChunk*)MovieStreamGetChunk(&this_->stream);
        }
        if (e == NULL) {
            return this_->frameIndex < this_->videoInfo.length;
        }
        if (arg1 == 0) {
            MovieStreamPopChunk(&this_->stream);
            return true;
        }
        this_->fileFormat.sizeImage = e->videoSize;
        this_->decodeArgs.srcData = e->video;
        this_->decodeArgs.dstData = (u8*)arg1;
        codec = (CodecVtblView*)&this_->codec;
        codec->DecodeAlt(&this_->decodeArgs, 0);
        MovieStreamPopChunk(&this_->stream);
    }
    return true;
}
#include "game/movie/movie_delete.h"
#pragma optimize_for_size on
void MoviePlayer::Close() {
    MoviePlayer* this_ = (MoviePlayer*)this;
    MovieAudioState* lock;

    if (this_->audio != 0) {
        AudioStreamStop();
        if ((lock = this_->audio) != 0) {
            AudioStreamStop();
            __dla__FPv(lock->buffer);
            __dl__FPv(lock);
        }
        this_->audio = 0;
    }
    ((CodecVtblView*)&this_->codec)->Release();
    MovieStreamFreeBuffers(&this_->stream, this_->fd);
    if (this_->fd != 0) {
        sceClose(this_->fd);
    }
    this_->fd = 0;
}
#include "game/movie/movie_delete_arr.h"
#pragma optimize_for_size on
extern "C" void PlayVQMovie(char *name)
{
  u8 unused[0x20];
  void *buf;
  void *mem;
  s32 done = 0;
  s32 size;
  u32 now;
  s32 height;
  f32 ratio;
  PADStatus *pads;
  s32 texHeight;
  u32 last;
  PADStatus prev[4];
  f32 dt;
  gMovieStreamState = new MoviePlayer[1];
  gMovieStreamState->Open(name);
  if (gMovieStreamState->fileFormat.width != 0x200)
  {
    gMovieStreamState->Close();
    delete[] gMovieStreamState;
    ResetAllocTot();
    return;
  }
  {
    s32 v;
    s32 ones = 0;
    s32 bits = 0;
    for (v = (height = gMovieStreamState->fileFormat.height); v != 0; v >>= 1)
    {
      bits++;
      if (v & 1)
      {
        ones++;
      }
    }

    texHeight = height;
    if (ones > 1)
    {
      texHeight = 1 << bits;
    }
  }
  ratio = ((f32) height) / ((f32) texHeight);
  size = (gMovieStreamState->fileFormat.width * texHeight) * 2;
  buf = alloc_800D9FEC(size);
  memset(buf, 0, size);
  GXInitTexObj(gMovieTexObj, buf, gMovieStreamState->fileFormat.width, texHeight, 4, 1, 1, 0);
  setup_800D9FEC(gMovieTexObj);
  pads = G3DGetPadStatusBuffer();
  for (int i = 0; i < 4; i++)
  {
    prev[i] = pads[i];
  }

  pbPulseTime();
  last = sSeconds;
  dt = 0.0f;
  while ((done < 3) && gMovieStreamState->Update(buf, dt))
  {
    if (done)
    {
      ++done;
    }
    if (gMsgBoxShown)
    {
      setup_800D9FEC(gMovieTexObj);
      gMsgBoxShown = 0;
    }
    sysResetService();
    for (int i = 0; i < 4; i++)
    {
      if ((((pads[i].err == 0) && (prev[i].err == 0)) && (pads[i].button != 0)) && (prev[i].button == 0))
      {
        ++done;
        setup_800D9FEC(gMovieTexObj);
      }
      prev[i] = pads[i];
    }

    DCFlushRange(buf, size);
    DEMOSwapBuffers();
    GXBegin(0x90, 0, 6);
    vertex_800D9FEC(-1.0f, -1.0f, -0.5f, 0.0f, ratio);
    vertex_800D9FEC(1.0f, -1.0f, -0.5f, 1.0f, ratio);
    vertex_800D9FEC(1.0f, 1.0f, -0.5f, 1.0f, 0.0f);
    vertex_800D9FEC(1.0f, 1.0f, -0.5f, 1.0f, 0.0f);
    vertex_800D9FEC(-1.0f, 1.0f, -0.5f, 0.0f, 0.0f);
    vertex_800D9FEC(-1.0f, -1.0f, -0.5f, 0.0f, ratio);
    DEMODoneRender();
    GXSetZMode(1, 6, 1);
    updateLock_800D9FEC(gMovieStreamState->audio);
    pbPulseTime();
    now = sSeconds;
    dt = ((f32) (now - last)) / 1000.0f;
    last = now;
  }

  gMovieStreamState->Close();
  free_800D9FEC(buf);
  delete[] gMovieStreamState;
  ResetAllocTot();
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800DB21C.c ===== */
}