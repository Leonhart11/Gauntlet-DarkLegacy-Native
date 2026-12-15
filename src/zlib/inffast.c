/* zlib/inffast.c: 0x800B0F70-0x800B135C. From sabishii-bit's Gauntlet decomp (zlib/inffast.c), names mapped to this project's symbols. */
/* inffast.c -- process literals and length/distance pairs fast
 * Copyright (C) 1995-1996 Mark Adler
 * From zlib 1.0.4.
 */

/* ---- from zlib/infprivate.h ---- */
/* Internal inflate structures and macros, condensed from zlib 1.0.4's
 * zutil.h, inftrees.h, infblock.h, infcodes.h and infutil.h.
 */

#ifndef _INFPRIVATE_H
#define _INFPRIVATE_H

/* ---- from zlib/zlib.h ---- */
/* zlib.h -- interface of the 'zlib' general purpose compression library
 * version 1.0.4, Jul 24th, 1996. Trimmed to the pieces present in the
 * GameCube build (inflate side only).
 */

#ifndef _ZLIB_H
#define _ZLIB_H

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

typedef u8 Byte;
typedef u32 uInt;
typedef u32 uLong;
typedef Byte Bytef;
typedef char charf;
typedef int intf;
typedef uInt uIntf;
typedef uLong uLongf;
typedef void* voidpf;
typedef void* voidp;

typedef voidpf (*alloc_func)(voidpf opaque, uInt items, uInt size);
typedef void (*free_func)(voidpf opaque, voidpf address);

struct internal_state;

typedef struct z_stream_s {
    Bytef* next_in;   /* next input byte */
    uInt avail_in;    /* number of bytes available at next_in */
    uLong total_in;   /* total nb of input bytes read so far */
    Bytef* next_out;  /* next output byte should be put there */
    uInt avail_out;   /* remaining free space at next_out */
    uLong total_out;  /* total nb of bytes output so far */
    char* msg;        /* last error message, NULL if no error */
    struct internal_state* state; /* not visible by applications */
    alloc_func zalloc; /* used to allocate the internal state */
    free_func zfree;   /* used to free the internal state */
    voidpf opaque;     /* private data object passed to zalloc and zfree */
    int data_type;     /* best guess about the data type: ascii or binary */
    uLong adler;       /* adler32 value of the uncompressed data */
    uLong reserved;    /* reserved for future use */
} z_stream;

typedef z_stream* z_streamp;

#define Z_NO_FLUSH 0
#define Z_PARTIAL_FLUSH 1
#define Z_SYNC_FLUSH 2
#define Z_FULL_FLUSH 3
#define Z_FINISH 4

#define Z_OK 0
#define Z_STREAM_END 1
#define Z_NEED_DICT 2
#define Z_ERRNO (-1)
#define Z_STREAM_ERROR (-2)
#define Z_DATA_ERROR (-3)
#define Z_MEM_ERROR (-4)
#define Z_BUF_ERROR (-5)
#define Z_VERSION_ERROR (-6)

#define Z_DEFLATED 8

#define Z_NULL 0

#define ZLIB_VERSION "1.0.4"

int inflateInit_(z_streamp strm, const char* version, int stream_size);
int inflateInit2_(z_streamp strm, int windowBits, const char* version, int stream_size);
int inflate(z_streamp strm, int flush);
int inflateEnd(z_streamp strm);
int uncompress(Bytef* dest, uLongf* destLen, const Bytef* source, uLong sourceLen);
uLong adler32(uLong adler, const Bytef* buf, uInt len);

#define inflateInit(strm) inflateInit_((strm), ZLIB_VERSION, sizeof(z_stream))
#define inflateInit2(strm, windowBits) inflateInit2_((strm), (windowBits), ZLIB_VERSION, sizeof(z_stream))

#endif /* _ZLIB_H */

/* ---- end zlib/zlib.h ---- */

#define ZALLOC(strm, items, size) (*((strm)->zalloc))((strm)->opaque, (items), (size))
#define ZFREE(strm, addr) (*((strm)->zfree))((strm)->opaque, (voidpf) (addr))

#define zmemcpy memcpy
void* memcpy(void* dst, const void* src, u32 n);

typedef uLong (*check_func)(uLong check, const Bytef* buf, uInt len);

/* ---------- inftrees.h ---------- */

typedef struct inflate_huft_s inflate_huft;

struct inflate_huft_s {
    union {
        struct {
            Byte Exop;  /* number of extra bits or operation */
            Byte Bits;  /* number of bits in this code or subcode */
        } what;
        Bytef* pad;     /* pad structure to a power of 2 */
    } word;
    union {
        uInt Base;           /* literal, length base, or distance base */
        inflate_huft* Next;  /* pointer to next level of table */
    } more;
};

int inflate_trees_bits(uIntf* c, uIntf* bb, inflate_huft** tb, z_streamp z);
int inflate_trees_dynamic(uInt nl, uInt nd, uIntf* c, uIntf* bl, uIntf* bd,
                          inflate_huft** tl, inflate_huft** td, z_streamp z);
int inflate_trees_fixed(uIntf* bl, uIntf* bd, inflate_huft** tl, inflate_huft** td);
int inflate_trees_free(inflate_huft* t, z_streamp z);

/* ---------- infcodes.h ---------- */

struct inflate_codes_state;
typedef struct inflate_codes_state inflate_codes_statef;

struct inflate_blocks_state;
typedef struct inflate_blocks_state inflate_blocks_statef;

inflate_codes_statef* inflate_codes_new(uInt bl, uInt bd, inflate_huft* tl, inflate_huft* td,
                                        z_streamp z);
int inflate_codes(inflate_blocks_statef* s, z_streamp z, int r);
void inflate_codes_free(inflate_codes_statef* c, z_streamp z);

/* ---------- infblock.h ---------- */

inflate_blocks_statef* inflate_blocks_new(z_streamp z, check_func c, uInt w);
int inflate_blocks(inflate_blocks_statef* s, z_streamp z, int r);
uLong inflate_blocks_reset(inflate_blocks_statef* s, z_streamp z, uLongf* c);
int inflate_blocks_free(inflate_blocks_statef* s, z_streamp z, uLongf* c);

/* ---------- inffast.h ---------- */

int inflate_fast(uInt bl, uInt bd, inflate_huft* tl, inflate_huft* td,
                 inflate_blocks_statef* s, z_streamp z);

/* ---------- infutil.h ---------- */

typedef enum {
    TYPE,   /* get type bits (3, including end bit) */
    LENS,   /* get lengths for stored */
    STORED, /* processing stored block */
    TABLE,  /* get table lengths */
    BTREE,  /* get bit lengths tree for a dynamic block */
    DTREE,  /* get length, distance trees for a dynamic block */
    CODES,  /* processing fixed or dynamic block */
    DRY,    /* output remaining window bytes */
    DONEB,  /* finished last block, done */
    BADB    /* got a data error--stuck here */
} inflate_block_mode;

struct inflate_blocks_state {
    /* mode */
    inflate_block_mode mode; /* current inflate_block mode */

    /* mode dependent information */
    union {
        uInt left; /* if STORED, bytes left to copy */
        struct {
            uInt table;         /* table lengths (14 bits) */
            uInt index;         /* index into blens (or border) */
            uIntf* blens;       /* bit lengths of codes */
            uInt bb;            /* bit length tree depth */
            inflate_huft* tb;   /* bit length decoding tree */
        } trees; /* if DTREE, decoding info for trees */
        struct {
            inflate_huft* tl;
            inflate_huft* td; /* trees to free */
            inflate_codes_statef* codes;
        } decode; /* if CODES, current state */
    } sub;        /* submode */
    uInt last;    /* true if this block is the last block */

    /* mode independent information */
    uInt bitk;          /* bits in bit buffer */
    uLong bitb;         /* bit buffer */
    Bytef* window;      /* sliding window */
    Bytef* end;         /* one byte after sliding window */
    Bytef* read;        /* window read pointer */
    Bytef* write;       /* window write pointer */
    check_func checkfn; /* check function */
    uLong check;        /* check on output */
};

/* defines for inflate input/output */
/*   update pointers and return */
#define UPDBITS      \
    {                \
        s->bitb = b; \
        s->bitk = k; \
    }
#define UPDIN                            \
    {                                    \
        z->avail_in = n;                 \
        z->total_in += p - z->next_in;   \
        z->next_in = p;                  \
    }
#define UPDOUT        \
    {                 \
        s->write = q; \
    }
#define UPDATE \
    {          \
        UPDBITS UPDIN UPDOUT \
    }
#define LEAVE                            \
    {                                    \
        UPDATE return inflate_flush(s, z, r); \
    }
/*   get bytes and bits */
#define LOADIN           \
    {                    \
        p = z->next_in;  \
        n = z->avail_in; \
        b = s->bitb;     \
        k = s->bitk;     \
    }
#define NEEDBYTE     \
    {                \
        if (n)       \
            r = Z_OK; \
        else         \
            LEAVE    \
    }
#define NEXTBYTE (n--, *p++)
#define NEEDBITS(j)                          \
    {                                        \
        while (k < (j)) {                    \
            NEEDBYTE;                        \
            b |= ((uLong) NEXTBYTE) << k;    \
            k += 8;                          \
        }                                    \
    }
#define DUMPBITS(j) \
    {               \
        b >>= (j);  \
        k -= (j);   \
    }
/*   output bytes */
#define WAVAIL (uInt) (q < s->read ? s->read - q - 1 : s->end - q)
#define LOADOUT            \
    {                      \
        q = s->write;      \
        m = (uInt) WAVAIL; \
    }
#define WRAP                                     \
    {                                            \
        if (q == s->end && s->read != s->window) { \
            q = s->window;                       \
            m = (uInt) WAVAIL;                   \
        }                                        \
    }
#define FLUSH                          \
    {                                  \
        UPDOUT r = inflate_flush(s, z, r); \
        LOADOUT                        \
    }
#define NEEDOUT                  \
    {                            \
        if (m == 0) {            \
            WRAP if (m == 0)     \
            {                    \
                FLUSH WRAP if (m == 0) LEAVE \
            }                    \
        }                        \
        r = Z_OK;                \
    }
#define OUTBYTE(a)          \
    {                       \
        *q++ = (Byte) (a);  \
        m--;                \
    }
/*   load local pointers */
#define LOAD \
    {        \
        LOADIN LOADOUT \
    }

/* masks for lower bits */
extern uInt inflate_mask[17];

/* copy as much as possible from the sliding window to the output area */
int inflate_flush(inflate_blocks_statef* s, z_streamp z, int r);

#endif /* _INFPRIVATE_H */

/* ---- end zlib/infprivate.h ---- */

/* simplify the use of the inflate_huft type with some defines */
#define base more.Base
#define next more.Next
#define exop word.what.Exop
#define bits word.what.Bits

/* macros for bit input with no checking and for returning unused bytes */
#define GRABBITS(j)                       \
    {                                     \
        while (k < (j)) {                 \
            b |= ((uLong) NEXTBYTE) << k; \
            k += 8;                       \
        }                                 \
    }
#define UNGRAB               \
    {                        \
        n += (c = k >> 3);   \
        p -= c;              \
        k &= 7;              \
    }

/* Called with number of bytes left to write in window at least 258
   (the maximum string length) and number of input bytes available
   at least ten.  The ten bytes are six bytes for the longest length/
   distance pair plus four bytes for overloading the bit buffer. */

int inflate_fast(uInt bl, uInt bd, inflate_huft* tl, inflate_huft* td, inflate_blocks_statef* s,
                 z_streamp z)
{
    inflate_huft* t; /* temporary pointer */
    uInt e;          /* extra bits or operation */
    uLong b;         /* bit buffer */
    uInt k;          /* bits in bit buffer */
    Bytef* p;        /* input data pointer */
    uInt n;          /* bytes available there */
    Bytef* q;        /* output window write pointer */
    uInt m;          /* bytes to end of window or read pointer */
    uInt ml;         /* mask for literal/length tree */
    uInt md;         /* mask for distance tree */
    uInt c;          /* bytes to copy */
    uInt d;          /* distance back to copy from */
    Bytef* r;        /* copy source pointer */

    /* load input, output, bit values */
    LOAD

    /* initialize masks */
    ml = inflate_mask[bl];
    md = inflate_mask[bd];

    /* do until not enough input or output space for fast loop */
    do { /* assume called with m >= 258 && n >= 10 */
        /* get literal/length code (the bit-buffer temp lets the compiler
           count this fill loop even though it heads the outer loop body) */
        {
            uLong t_ = b;
            while (k < 20) { /* max bits for literal/length code */
                t_ |= ((uLong) NEXTBYTE) << k;
                k += 8;
            }
            b = t_;
        }
        if ((e = (t = tl + ((uInt) b & ml))->exop) == 0) {
            DUMPBITS(t->bits)
            *q++ = (Byte) t->base;
            m--;
            continue;
        }
        do {
            DUMPBITS(t->bits)
            if (e & 16) {
                /* get extra bits for length */
                e &= 15;
                c = t->base + ((uInt) b & inflate_mask[e]);
                DUMPBITS(e)

                /* decode distance base of block to copy */
                GRABBITS(15); /* max bits for distance code */
                e = (t = td + ((uInt) b & md))->exop;
                do {
                    DUMPBITS(t->bits)
                    if (e & 16) {
                        /* get extra bits to add to distance base */
                        e &= 15;
                        GRABBITS(e) /* get extra bits (up to 13) */
                        d = t->base + ((uInt) b & inflate_mask[e]);
                        DUMPBITS(e)

                        /* do the copy */
                        m -= c;
                        if ((uInt) (q - s->window) >= d) { /* if offset before destination, */
                            r = q - d;                     /*  just copy */
                            *q++ = *r++;                   /* minimum count is three, */
                            c--;                           /*  so unroll loop a little */
                            *q++ = *r++;
                            c--;
                        } else {                             /* else offset after destination */
                            e = d - (uInt) (q - s->window);  /* bytes from offset to end */
                            r = s->end - e;                  /* pointer to offset */
                            if (c > e) {                     /* if source crosses, */
                                c -= e;                      /* copy to end of window */
                                do {
                                    *q++ = *r++;
                                } while (--e);
                                r = s->window; /* copy rest from start of window */
                            }
                        }
                        do { /* copy all or what's left */
                            *q++ = *r++;
                        } while (--c);
                        break;
                    } else if ((e & 64) == 0) {
                        e = (t = t->next + ((uInt) b & inflate_mask[e]))->exop;
                    } else {
                        z->msg = (char*) "invalid distance code";
                        UNGRAB
                        UPDATE
                        return Z_DATA_ERROR;
                    }
                } while (1);
                break;
            }
            if ((e & 64) == 0) {
                if ((e = (t = t->next + ((uInt) b & inflate_mask[e]))->exop) == 0) {
                    DUMPBITS(t->bits)
                    *q++ = (Byte) t->base;
                    m--;
                    break;
                }
            } else if (e & 32) {
                UNGRAB
                UPDATE
                return Z_STREAM_END;
            } else {
                z->msg = (char*) "invalid literal/length code";
                UNGRAB
                UPDATE
                return Z_DATA_ERROR;
            }
        } while (1);
    } while (m >= 258 && n >= 10);

    /* not enough input or output--restore pointers and return */
    UNGRAB
    UPDATE
    return Z_OK;
}
