/*
 * gc/MoviePlayer.cpp: the VQ movie player, .text 0x800D860C..0x800DB29C. The next unit,
 * moviestream.cpp (0x800DB29C..0x800DBE98), holds the MovieStream functions, VQMaskBitCount/VQMaskShift and
 * VQCodec's dtor and ctor. The .data of the pair is [MoviePlayer bases, vt MoviePlayer, vt MoviePlayerBase |
 * VQCodec bases, vt VQCodec] with the seam at 0x801296C0; VQCodec's vtable goes with its key function, the
 * dtor, in moviestream.cpp.
 *
 * MWCC GC/1.2.5, cflags_demo + -RTTI on -sym on, C++.
 *
 * Classes (names from the binary's RTTI strings): MoviePlayerBase (abstract: dtor + Open/Update/Close) <-
 * MoviePlayer (members MovieStream at +0x20, VQCodec at +0x150); Codec <- VQCodec. VQCodec::~VQCodec is
 * only declared here (MoviePlayer's dtor calls it).
 *
 * How the layout is reproduced (each point tested):
 *  - `#pragma defer_codegen on` (never turned off) queues every function from ~MoviePlayerBase
 *    (moviebase_dtor.h) to PlayVQMovie and generates them at the end of the unit in REVERSE source order:
 *    PlayVQMovie, Close, Update, Open, MovieParseAviHeader, dtor, ctor, ~MoviePlayerBase. Earlier callers can
 *    so inline later-defined functions. The extern "C" prototypes __dla__FPv/__dl__FPv are used because the
 *    original calls them out of line.
 *  - .rodata order: MWCC emits the vtables/RTTI (class-name strings "MoviePlayer", "MoviePlayerBase") at the
 *    end of the unit before the deferred functions, so Open's string literals ("...KnotVQ.avi",
 *    "MoviePlayer.cpp") follow the RTTI names, as in the original. Only the optimizer settings at the end of
 *    the unit apply to the deferred functions: a per-function `opt_propagation off` is ignored, one after
 *    the final `#pragma pop` is not.
 *  - -sym on: MWCC emits the code of every function whose body comes from an #included file into a
 *    per-file ".text" section placed after the main one, while extab stays in code-generation order.
 *    operator delete[] / operator delete / MoviePlayerBase::~MoviePlayerBase are therefore defined in
 *    include/game/movie/ (movie_delete_arr.h, movie_delete.h, moviebase_dtor.h): their extab follows
 *    PlayVQMovie's, Close's and the ctor's, their text comes last.
 *  - .sdata2 pool {0.0f, 1.0f, -1.0f, -0.5f, 1000.0f, ...}: PlayVQMovie is generated first and would pool its
 *    inlined SetViewportHeight(1.0f) before 0.0f, so the unreferenced static MovieResetClock (dead-stripped
 *    by mwld, as in fakelib.c / mathfunc.c) is compiled before it to pool 0.0f first.
 */
#include "common.h"
#include "code/fakeps2/fakelib.h"
#include "code/mb/ml_mem.h"
#include "gc/sysservice.h"
#include "code/mb/pb_utils.h"
#include "code/mb/pb_objregs.h"
#include "code/mb/pb_texture.h"
#include "code/iop/adstream.h"
#include "code/game/dcs_ps2.h"
#include "code/game/audio.h"
#include "code/game/message.h"
#include "game/libc.h"

extern "C" {
#undef NULL
#define NULL 0

/* Runtime operator delete[] / delete under their mangled names (see above). */
void __dla__FPv(void* p);
void __dl__FPv(void* p);

#include "gc/movie.h"
#include "gc/codec.h"
#include "gc/moviestream.h"
#include "gc/movieplayer.h"
#include "dolphin/pad.h"
#include "dolphin/os.h"
#include "dolphin/demo.h"
#include "dolphin/gx.h"


/* .sbss */
u8 gMovieFrameTimeReset;
s32 gMovieAllocCount;
MoviePlayer* gMovieStreamState __attribute__((aligned(8)));

/* .bss */
#ifdef PLATFORM_PC
extern "C" void pc_GXInitTexObjNativeEndian(GXTexObj* obj);   /* port/sdk/gx.c */
#endif
GXTexObj gMovieTexObj;
#ifdef PC_PTR8
DcsResp gMovieAudioCallback;
#else
char gMovieAudioCallback[0x18];
#endif
struct RingBuf;
extern "C++" {
void operator delete(void* p) throw();
void operator delete[](void* p) throw();
}
struct RingBufHeap;
struct RingBufDataOwner;

/* A movie-heap block (AllocHiMem): deleting one only drops gMovieAllocCount and, at 0, calls
 * FreeHiMem (the cleanup the original's delete sites inline). */
struct MovieHeapObj {
    ~MovieHeapObj() throw() {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            FreeHiMem();
        }
    }
    static void operator delete(void*) {}
};

#pragma push

/* needs dont_inline on: stops VQDecodeFull16 and VQDecodeDelta16 from inlining VQCodebookToYUY2/VQCodebookToUYVY ; no pragma-free source found */
#pragma dont_inline on
/* needs opt_propagation off, opt_lifetimes off: without them VQCodebookToYUY2/UYVY fold the two +8 chroma offsets of src[1]/src[4] into one add chain and reorder the src[1]/src[4] loads ; no pragma-free source found */
#pragma opt_propagation off
#pragma opt_lifetimes off
void VQCodebookToYUY2(void* unused, u8* src, s32 n) {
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
void VQCodebookToUYVY(void* unused, u8* src, s32 n) {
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
#pragma pop


s32 VQCodec::Release() {
    if (data != 0) {
        delete (MovieHeapObj*)data;
    }
    data = 0;
    return 0;
}


static inline void ConvertRGB565Copy(u8* table, s32 count, VQDecoder* dec) {
    u16* dst = (u16*)table;
    u8 s39 = 8 - dec->greenBits;
    u8 s38 = 8 - dec->blueBits;
    u8 s37 = 8 - dec->redBits;
    s32 i;
    s32 n = count * 4;
    u8* src = table;

    for (i = 0; i < n; i++) {
        VQYCbCrToRGB(dec, src);
        dst[i] = ((src[2] >> s37) << dec->redShift) | (((src[0] >> s38) << dec->blueShift) | ((src[1] >> s39) << dec->greenShift));
        src += 3;
    }
}

s32 VQDecodeDelta16(VQDecoder* dec, sptr unused1, u8* unused2, s32 mode, BmpHeader* fmt, u8* dst) {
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

    count = ReadU16LE(dec->data);
    nbits = ReadF32LE(dec->data + 4);
    mask = dec->data + 8;
    table = mask + dec->maskSize;
    idx = table + count * 12;
    DCInvalidateRange(dst, dec->width * dec->height * 2);
    switch (mode) {
    case 0:
        VQCodebookToUYVY(dec, table, count);
        break;
    case 1:
        VQCodebookToYUY2(dec, table, count);
        break;
    case 2:
        ConvertRGB565Copy(table, count, dec);
        break;
    default:
        return -1;
    }
    if (fmt->height < 0) {
        dir = -1;
        row = dec->height - 1;
    } else {
        row = 0;
        dir = 1;
    }
    if (count > 0x100) {
        bits = *idx;
        bitp = idx + 1;
        idx += (nbits + 7) / 8;
        bit = 0;
        dec->width *= 2;
        for (y = 0; y < dec->height; y += 2) {
            p0 = dst + (row & ~3) * dec->width;
            p0 += (row & 3) * 8;
            p1 = p0 + dir * 8;
            m = mask + (y / 4) * dec->maskStride;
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
            } while (x < dec->width);
            row += dir * 2;
        }
        dec->width /= 2;
    } else {
        dec->width *= 2;
        for (y = 0; y < dec->height; y += 2) {
            p0 = dst + (row & ~3) * dec->width;
            p0 += (row & 3) * 8;
            p1 = p0 + dir * 8;
            m = mask + (y / 4) * dec->maskStride;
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
            } while (x < dec->width);
            row += dir * 2;
        }
        dec->width /= 2;
    }
    DCFlushRange(dst, dec->width * dec->height * 2);
    GXInvalidateTexAll();
    dec->frameCount++;
    return 0;
}


static inline void ConvertRGB565(u8* data, s32 count, VQDecoder* dec) {
    s32 i;
    s32 n = count * 4;
    u8* src = data;
    u8 s39 = 8 - dec->greenBits;
    u8 s38 = 8 - dec->blueBits;
    u8 s37 = 8 - dec->redBits;

    for (i = 0; i < n; i++) {
        VQYCbCrToRGB(dec, src);
        ((u16*)data)[i] = ((src[2] >> s37) << dec->redShift) | (((src[0] >> s38) << dec->blueShift) | ((src[1] >> s39) << dec->greenShift));
        src += 3;
    }
}

s32 VQDecodeFull16(VQDecoder* dec, sptr unused1, u8* unused2, s32 mode, BmpHeader* fmt, u8* dst) {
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

    count = ReadU16LE(dec->data);
    table = dec->data + 4;
    idx = table + count * 12;
    DCInvalidateRange(dst, dec->width * dec->height * 2);
    switch (mode) {
    case 0:
        VQCodebookToUYVY(dec, table, count);
        break;
    case 1:
        VQCodebookToYUY2(dec, table, count);
        break;
    case 2:
        ConvertRGB565(table, count, dec);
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

        if (fmt->height < 0) {
            dir = -1;
            row = dec->height - 1;
        } else {
            row = 0;
            dir = 1;
        }
        if (count > 0x100) {
            bits = *idx;
            bitp = idx + 1;
            off = dir * 8;
            idx += dec->width / 2 * dec->height / 2 / 8;
            bit = 0;
            dec->width *= 2;
            step = dir * 2;
            for (y = 0; y < dec->height; y += 2) {
                p0 = dst + (row & ~3) * dec->width;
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
                } while (x < dec->width);
                row += step;
            }
            dec->width /= 2;
        } else {
            dec->width *= 2;
            for (y = 0; y < dec->height; y += 2) {
                p0 = dst + (row & ~3) * dec->width;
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
                } while (x < dec->width);
                row += dir * 2;
            }
            dec->width /= 2;
        }
    }
    DCFlushRange(dst, dec->width * dec->height * 2);
    GXInvalidateTexAll();
    dec->frameCount++;
    return 0;
}


typedef struct {
    u8 color[4][3];
} PaletteEntry;

static inline void ConvertEntry(VQDecoder* dec, u8* entry) {
    VQYCbCrToRGB(dec, entry);
    VQYCbCrToRGB(dec, entry + 3);
    VQYCbCrToRGB(dec, entry + 6);
    VQYCbCrToRGB(dec, entry + 9);
}

s32 VQDecodeDelta24(VQDecoder* dec, sptr unused1, u8* unused2, BmpHeader* fmt, u8* dst) {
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

    count = ReadU16LE(dec->data);
    nbits = ReadF32LE(dec->data + 4);
    mask = dec->data + 8;
    table = mask + dec->maskSize;
    idx = table + count * sizeof(PaletteEntry);
    for (i = 0; i < count; i++) {
        ConvertEntry(dec, table + i * sizeof(PaletteEntry));
    }
    if (fmt->height < 0) {
        dst += dec->width * (dec->height - 1) * 3;
        stride = -dec->width * 3;
    } else {
        stride = dec->width * 3;
    }
    if (count > 0x100) {
        bitp = idx;
        idx += (nbits + 7) / 8;
        bits = *bitp++;
        bit = 0;
        for (y = 0; y < dec->height; y += 2) {
            row = mask + (y / 4) * dec->maskStride;
            for (x = 0; x < dec->width; x += 2) {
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
        for (y = 0; y < dec->height; y += 2) {
            row = mask + (y / 4) * dec->maskStride;
            for (x = 0; x < dec->width; x += 2) {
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
    dec->frameCount++;
    return 0;
}


s32 VQDecodeFull24(VQDecoder* dec, sptr unused1, u8* unused2, BmpHeader* fmt, u8* dst) {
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

    count = ReadU16LE(dec->data);
    table = dec->data + 4;
    idx = table + count * 12;
    for (i = 0, off = 0; i < count; i++, off += 12) {
        entry = table + off;
        VQYCbCrToRGB(dec, entry);
        VQYCbCrToRGB(dec, entry + 3);
        VQYCbCrToRGB(dec, entry + 6);
        VQYCbCrToRGB(dec, entry + 9);
    }
    if (fmt->height < 0) {
        dst += dec->width * (dec->height - 1) * 3;
        stride = -dec->width * 3;
    } else {
        stride = dec->width * 3;
    }
    if (count > 0x100) {
        bitp = idx;
        idx += dec->width / 2 * dec->height / 2 / 8;
        bits = *bitp++;
        bit = 0;
        for (y = 0; y < dec->height; y += 2) {
            for (x = 0; x < dec->width; x += 2) {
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
        for (y = 0; y < dec->height; y += 2) {
            for (x = 0; x < dec->width; x += 2) {
                entry = table + *idx * 12;
                idx++;
                memcpy(dst, entry, 6);
                memcpy(dst + stride, entry + 6, 6);
                dst += 6;
            }
            dst += stride;
        }
    }
    dec->frameCount++;
    return 0;
}

s32 VQDecodeFrame(VQDecoder* dec, s32 flags, sptr srcFormat, u8* src, BmpHeader* fmt, u8* dst) {
    u8 unpackScratch[8];
    s32 size;
    u8 compressed;

    size = ((s32*)srcFormat)[5];
    if ((s32)ReadF32LE(src) > 1) {
        size = ReadF32LE(src);
        src += 8;
    }
    VQUnpack(unpackScratch, src, size, dec->data);
    compressed = ReadU16LE(dec->data + 2) != 0;
    if (!compressed) {
        switch (fmt->compression) {
        case 0:
        case 3:
            if (fmt->bitCount == 24) {
                return VQDecodeDelta24(dec, srcFormat, src, fmt, dst);
            }
            if (fmt->bitCount == 16) {
                return VQDecodeDelta16(dec, srcFormat, src, 2, fmt, dst);
            }
            break;
        case 0x59565955:
            return VQDecodeDelta16(dec, srcFormat, src, 0, fmt, dst);
        case 0x32595559:
            return VQDecodeDelta16(dec, srcFormat, src, 1, fmt, dst);
        }
    } else {
        switch (fmt->compression) {
        case 0:
        case 3:
            if (fmt->bitCount == 24) {
                return VQDecodeFull24(dec, srcFormat, src, fmt, dst);
            }
            if (fmt->bitCount == 16) {
                return VQDecodeFull16(dec, srcFormat, src, 2, fmt, dst);
            }
            break;
        case 0x59565955:
            return VQDecodeFull16(dec, srcFormat, src, 0, fmt, dst);
        case 0x32595559:
            return VQDecodeFull16(dec, srcFormat, src, 1, fmt, dst);
        }
    }
    return -1;
}

/* DecodeAlt and SetFormatArgs take a second parameter they ignore: their
 * only callers (MoviePlayer::Update and ::Open) pass 0 in r5. */
void VQCodec::DecodeAlt(VQDecodeArgs* args, s32 unused) {
    sptr a = args->srcFormat;
    BmpHeader* b = args->dstFormat;
    u8* c = args->srcData;
    u8* d = args->dstData;
    VQDecodeFrame(this, args->flags, a, c, b, d);
}

void VQCodec::Decode(VQDecodeArgs* args) {
    sptr a = args->srcFormat;
    BmpHeader* b = args->dstFormat;
    u8* c = args->srcData;
    u8* d = args->dstData;
    VQDecodeFrame(this, args->flags, a, c, b, d);
}


void VQCodec::SetFormatArgs(VQSetFormatArgs *args, s32 unused) {
    sptr b = args->dstFormat;
    sptr a = args->srcFormat;

    SetFormat(a, (BmpHeader*)b);
}


#define NOTHROW throw()

static inline void* MovieAlloc(s32 size) {
    gMovieAllocCount++;
    void* ref = AllocHiMem(size);
    return ref;
}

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
    data = (u8*)MovieAlloc(size + 0x134);
    frameCount = 0;
    return 0;
}


s32 MovieValidateFrameFormat(void *unused, void *args, s32 unused2) {
    BmpHeader *dst;
    BmpHeader *src;
    s32 w;
    s32 h;
    s32 dh;

    src = (BmpHeader *)((VQDecodeArgs *)args)->srcFormat;
    dst = ((VQDecodeArgs *)args)->dstFormat;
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

#pragma push

/* needs auto_inline off: stops MoviePlayer::Open from inlining VQGetOutputFormat ; no pragma-free source found */
#pragma auto_inline off
s32 VQGetOutputFormat(void* unused, BmpHeader *src, BmpHeader *dst) {
    s32 width;
    s32 height;

    if (dst == NULL) {
        return 0x38;
    }
    memcpy(dst, src, src->size);
    width = dst->width;
    height = dst->height;
    dst->bitCount = 0x18;
    dst->compression = 0;
    dst->sizeImage = width * height * 3;
    return 0;
}
#pragma pop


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


s32 RingBufUsed(RingBuf *rb) {
    s32 tailIdx;
    s32 headIdx;

    headIdx = rb->head;
    tailIdx = rb->tail;
    if (headIdx >= tailIdx) {
        return headIdx - tailIdx;
    }
    return rb->size + (headIdx - tailIdx);
}


/* RingBuf whose buffer is a movie-heap block. */
typedef struct RingBufHeap {
    /* 0x00 */ struct MovieHeapObj* data;
    /* 0x04 */ s32 size;
    /* 0x08 */ s32 head;
    /* 0x0C */ s32 tail;
} RingBufHeap;


static inline MovieHeapObj* MovieAllocCopy(s32 size) {
    gMovieAllocCount++;
    MovieHeapObj* ref = (MovieHeapObj*)AllocHiMem(size);
    return ref;
}

extern "C" void RingBufAlloc(RingBufHeap* this_, s32 size) {
    delete this_->data;
    this_->data = 0;
    this_->size = size;
    this_->data = MovieAllocCopy(this_->size);
    this_->tail = 0;
    this_->head = 0;
}


/* RingBuf seen as the owner of its buffer. */
struct RingBufDataOwner {
    /* 0x00 */ MovieHeapObj* data;
};

static inline void MovieFree(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            FreeHiMem();
        }
    }
}

extern "C" RingBufDataOwner* RingBufDestroy(RingBufDataOwner* this_, s16 flags) {
    if (this_ != NULL) {
        delete this_->data;
        if (flags > 0) {
            MovieFree(this_);
        }
    }
    return this_;
}


void RingBufInit(RingBuf *rb) {
    rb->size = 0;
    rb->data = 0;
    rb->tail = 0;
    rb->head = 0;
}


s32 VQUnpack(void* unused, u8* src, s32 size, u8* dst) {
    s32 result;

    VQLzDecompress(src, size, dst, &result);
    return result;
}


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

#pragma push


static inline u8 MovieReadAudioBlock(u8 *dst, u32 offset, u32 size) {
    return MovieStreamReadAudio(&gMovieStreamState->stream, dst, offset, size);
}

/* needs auto_inline off: stops MoviePlayer::Update from inlining MovieServeAudio ; no pragma-free source found */
#pragma auto_inline off
void MovieServeAudio(MovieAudioState *p) {
    u32 n;
    if (p->active != 0) {
        adsPoll();
        if (p->pending != 0) {
            p->pending -= aud_stream_put_buffer(p->buffer + p->blockSize - p->pending, p->pending);
        }
        if (p->pending == 0) {
            n = gMovieStreamState->audioInfo.length - p->readPos;
            if (n > 0xC000) {
                n = 0xC000;
            }
            p->blockSize = n;
            if (MovieReadAudioBlock(p->buffer, p->readPos, p->blockSize)) {
                p->pending = p->blockSize;
                p->readPos += p->blockSize;
            }
        }
    }
}
#pragma pop


static inline void *MovieAllocCopy2(s32 size) {
    void *p;

    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

static inline void MovieFreeCopy(void *p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            FreeHiMem();
        }
    }
}

#ifdef PLATFORM_PC /* C++ linkage, which CodeWarrior did not insist on */
extern "C++" {
#endif
inline void *operator new[](size_t size) {
    void *p;
    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}
#ifdef PLATFORM_PC
}
#endif

static inline void SetupMovieTexDraw(GXTexObj *t) {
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
    GXLoadTexObj(t, GX_TEXMAP0);
    GXSetChanMatColor(GX_COLOR0A0, color);
    GXSetZMode(GX_TRUE, GX_GEQUAL, GX_TRUE);
}

static inline void MovieAudioUpdate(MovieAudioState *p) {
    u32 n;

    if (p->active != 0) {
        adsPoll();
        if (p->pending != 0) {
            p->pending -= aud_stream_put_buffer(p->buffer + p->blockSize - p->pending, p->pending);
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

static inline void MovieVertex(f32 x, f32 y, f32 z, f32 s, f32 t) {
    GXPosition3f32(x, y, z);
    GXTexCoord2f32(s, t);
}


#pragma push


typedef struct MoviePath {
    char str[0x100];
} MoviePath;

/* gVQMoviePaths, the start of this unit's .rodata (0x80117528); the RTTI class-name strings and Open's
 * two string literals follow it (see the top of the file). */
typedef struct VQMoviePaths {
    /* 0x000 */ MoviePath path;
    /* 0x100 */ char midway[0x20];
} VQMoviePaths;

const VQMoviePaths gVQMoviePaths = {
    {"Gauntlet/VQMovies/@"},
    "Gauntlet/VQMovies/midway.avi",
};


#define NOTHROW throw()

static inline void* MovieAllocCopy3(s32 size) {
    void* p;

    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

/* MovieAudioState with its constructor (Update allocates it with new; operator new takes AllocHiMem). */
class MovieAudioStateObj {
public:
    /* 0x00 */ s32 streamBuffer;
    /* 0x04 */ u8* buffer;
    /* 0x08 */ s32 pending;
    /* 0x0C */ s32 readPos;
    /* 0x10 */ s32 blockSize;
    /* 0x14 */ u8 active;
    void* operator new(size_t size) { return MovieAllocCopy3(size); }
    MovieAudioStateObj() {
        streamBuffer = aud_stream_set_buffer(0xC000);
        buffer = (u8*)MovieAllocCopy3(0xC000);
        blockSize = 0;
        readPos = 0;
        pending = 0;
        active = 0;
    }
};


static inline void MovieFreeCopy2(void* p) NOTHROW {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            FreeHiMem();
        }
    }
}


/* Unreferenced, so mwld dead-strips it, but it is compiled before PlayVQMovie and its 0.0f is therefore
 * the first entry of this unit's .sdata2 pool (without it PlayVQMovie's inlined SetViewportHeight(1.0f)
 * comes first). Same reset as the start of MoviePlayer::Open. */
static void MovieResetClock(MoviePlayer* player) {
    player->playTime = 0.0f;
    player->frameIndex = 0;
}

/* needs defer_codegen on: defers codegen of the rest of the file, which sets the .rodata/.sdata2 literal order used by Open/PlayVQMovie/Update and the frame layout of the MoviePlayerBase destructor (0x80 vs 0x4C bytes without it) ; no pragma-free source found */
#pragma defer_codegen on
#include "gc/moviebase_dtor.h"
MoviePlayer::MoviePlayer() {
    fd = 0;
    audio = 0;
}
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
static inline void ReadAviStrh(AviStreamInfo* dst, u8* p) {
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

static inline void ReadAviStrf(BmpHeader* dst, u8* p) {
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
    ReadAviStrh(&this_->videoInfo, p);
    off += ReadF32LE(data + off);
    if (ReadF32LE(data + off + 4) != 0x66727473) {
        return 0;
    }
    hdr = data + (off + 0xC);
    ReadAviStrf(&this_->fileFormat, hdr);
    hdr = data + next;
    if (ReadF32LE(hdr) == 0x5453494C && ReadF32LE(hdr + 0x14) == 0x73647561) {
        this_->hasAudio = 1;
        ReadAviStrh(&this_->audioInfo, hdr += 0x14);
    }
    return 1;
}

s32 MoviePlayer::Open(char* name) {
    const VQMoviePaths* strings = &gVQMoviePaths;
    u8 raw[0x1020];
    u8* data;
    char* file;
    s32 i;
    MovieAudioState* lock;

    data = raw;
    data += (0x20 - ((uptr)data & 0x1F)) & 0x1F;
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
    decodeArgs.srcFormat = (sptr)&fileFormat;
    decodeArgs.dstFormat = &outFormat;
    if (MovieValidateFrameFormat(&codec, &decodeArgs, 0) != 0) {
        return 0;
    }
    ((Codec*)&codec)->SetFormatArgs((VQSetFormatArgs*)&decodeArgs, 0);
    MovieDecoderInitBuffers(&stream, 0x80000, hasAudio);
    MovieStreamStart(&stream, fd, moviOffset);
    stream.maxFrames = videoInfo.length;
    firstUpdate = 1;
    stopped = 0;
    gMovieFrameTimeReset = 0;
    return 1;
}
/* MWCC runtime float -> unsigned conversion (src/Runtime); no header declares it */
#ifdef PLATFORM_PC /* port/sdk/runtime.c takes a double: a float argument would be read wrong on x86 */
u32 __cvt_fp2unsigned(f64);
#else
u32 __cvt_fp2unsigned(f32);
#endif
bool MoviePlayer::Update(void* buf, f32 dt) {
    MovieChunk* e;
    Codec* c;
    MovieAudioStateObj* newLock;

    if (fd == 0 || stopped != 0) {
        return false;
    }
    if (gMovieFrameTimeReset != 0) {
        dt = 0.0f;
        gMovieFrameTimeReset = 0;
    }
    if (dt > 0.05f) {
        dt = 0.016666668f;
    }
    MovieStreamFill(&stream, fd, 0xA000);
    if (firstUpdate != 0) {
        if (hasAudio != 0) {
            MovieAudioState* lock;

            newLock = new MovieAudioStateObj;
            audio = (MovieAudioState*)newLock;
            lock = audio;
            lock->active = MovieStreamReadAudio(&gMovieStreamState->stream, lock->buffer, 0, 0xC000);
            if (lock->active != 0) {
                lock->pending = lock->readPos = 0xC000;
                lock->pending -= aud_stream_put_buffer(lock->buffer, 0x6000);
                lock->pending -= aud_stream_put_buffer(lock->buffer + 0x6000, 0x6000);
                MovieServeAudio(lock);
                aud_stream_play(volMusic, 0, 1, (DcsResp*)&gMovieAudioCallback);
            }
        }
        firstUpdate = 0;
    } else {
        playTime += dt;
    }
    if (__cvt_fp2unsigned(playTime / frameInterval) > frameIndex) {
        frameIndex++;
        e = (MovieChunk*)MovieStreamGetChunk(&stream);
        while (e != NULL && e->video == NULL) {
            MovieStreamPopChunk(&stream);
            e = (MovieChunk*)MovieStreamGetChunk(&stream);
        }
        if (e == NULL) {
            return frameIndex < videoInfo.length;
        }
        if (buf == NULL) {
            MovieStreamPopChunk(&stream);
            return true;
        }
        fileFormat.sizeImage = e->videoSize;
        decodeArgs.srcData = e->video;
        decodeArgs.dstData = (u8*)buf;
        c = &codec;
        c->DecodeAlt(&decodeArgs, 0);
        MovieStreamPopChunk(&stream);
    }
    return true;
}
#include "gc/movie_delete.h"
void MoviePlayer::Close() {
    MovieAudioState* lock;

    if (audio != 0) {
        AudioStreamStop();
        if ((lock = audio) != 0) {
            AudioStreamStop();
            __dla__FPv(lock->buffer);
            __dl__FPv(lock);
        }
        audio = 0;
    }
    codec.Release();
    MovieStreamFreeBuffers(&stream, fd);
    if (fd != 0) {
        sceClose(fd);
    }
    fd = 0;
}
#include "gc/movie_delete_arr.h"
#ifdef PLATFORM_PC
extern "C" int pc_skip_movies(void); /* port/host/host.c: -nomovies */
#include "../../port/host/net_game.h"
extern "C" void DrawGlowText(f32 scale, s32 x, s32 y, char *text);
extern "C" void pbWinSetup(void);
extern "C" void MBRenderText(void);
extern "C" void MBClearText(void);
/* online: how many want to skip, over the picture. 1: the movie's own drawing has to be set up again */
static s32 pc_movie_text(void) {
    const char *text = net_movie_text();
    if (text == 0) return 0;
    MBClearText();
    DrawGlowText(0.6f, -256, 344, (char *)text);
    pbWinSetup();
    MBRenderText();
    MBClearText();
    return 1;
}
#endif
extern "C" void PlayVQMovie(char *name)
{
#ifdef PLATFORM_PC
  if (pc_skip_movies() || !net_movie_begin(name)) return;
#endif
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
  PADStatus prev[MAX_PLAYERS];
  f32 dt;
  gMovieStreamState = new MoviePlayer[1];
  gMovieStreamState->Open(name);
  if (gMovieStreamState->fileFormat.width != 0x200)
  {
    gMovieStreamState->Close();
    delete[] gMovieStreamState;
    FreeHiMem();
#ifdef PLATFORM_PC
    net_movie_end();
#endif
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
  buf = MovieAllocCopy2(size);
  memset(buf, 0, size);
  GXInitTexObj(&gMovieTexObj, buf, gMovieStreamState->fileFormat.width, texHeight, GX_TF_RGB565, GX_REPEAT, GX_REPEAT, GX_FALSE);
#ifdef PLATFORM_PC
  { /* the decoder writes the pixels as the CPU's own (little-endian) 16-bit words */
    pc_GXInitTexObjNativeEndian(&gMovieTexObj);
  }
#endif
  SetupMovieTexDraw(&gMovieTexObj);
  pads = G3DGetPadStatusBuffer();
  for (int i = 0; i < MAX_PLAYERS; i++)
  {
    prev[i] = pads[i];
  }

  pbPulseTime();
  last = sSeconds;
  dt = 0.0f;
#ifdef PLATFORM_PC
  s32 pc_goes = 1;       /* 0: online, the start or the end is waited for: the picture stands still */
  s32 pc_seen = 0;
  while ((done < 3) && ((pc_goes = net_movie_frame()) == NET_MOVIE_WAITS || (pc_seen && net_movie_seen()) || gMovieStreamState->Update(buf, dt) ||
                        (pc_seen = net_movie_seen()) != 0))
#else
  while ((done < 3) && gMovieStreamState->Update(buf, dt))
#endif
  {
#ifdef PLATFORM_PC
    if (pc_goes == NET_MOVIE_OVER && !done)
    {
      done = 1;
    }
#endif
    if (done)
    {
      ++done;
    }
    if (gMsgBoxShown)
    {
      SetupMovieTexDraw(&gMovieTexObj);
      gMsgBoxShown = 0;
    }
    sysResetService();
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
      if ((((pads[i].err == 0) && (prev[i].err == 0)) && (pads[i].button != 0)) && (prev[i].button == 0))
      {
#ifdef PLATFORM_PC
        if (!net_movie_press(i))
#endif
        ++done;
        SetupMovieTexDraw(&gMovieTexObj);
      }
      prev[i] = pads[i];
    }

    DCFlushRange(buf, size);
    DEMOSwapBuffers();
    GXBegin(GX_TRIANGLES, GX_VTXFMT0, 6);
    MovieVertex(-1.0f, -1.0f, -0.5f, 0.0f, ratio);
    MovieVertex(1.0f, -1.0f, -0.5f, 1.0f, ratio);
    MovieVertex(1.0f, 1.0f, -0.5f, 1.0f, 0.0f);
    MovieVertex(1.0f, 1.0f, -0.5f, 1.0f, 0.0f);
    MovieVertex(-1.0f, 1.0f, -0.5f, 0.0f, 0.0f);
    MovieVertex(-1.0f, -1.0f, -0.5f, 0.0f, ratio);
#ifdef PLATFORM_PC
    if (pc_movie_text())
    {
      SetupMovieTexDraw(&gMovieTexObj);
    }
#endif
    DEMODoneRender();
    GXSetZMode(GX_TRUE, GX_GEQUAL, GX_TRUE);
#ifdef PLATFORM_PC
    if (gMovieStreamState->audio != 0) /* none before the first picture */
#endif
    MovieAudioUpdate(gMovieStreamState->audio);
    pbPulseTime();
    now = sSeconds;
    dt = ((f32) (now - last)) / 1000.0f;
    last = now;
  }

  gMovieStreamState->Close();
  MovieFreeCopy(buf);
  delete[] gMovieStreamState;
  FreeHiMem();
#ifdef PLATFORM_PC
  net_movie_end();
#endif
}
#pragma pop

}