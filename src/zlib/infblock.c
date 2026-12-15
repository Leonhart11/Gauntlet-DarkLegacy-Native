/* zlib/infblock.c: 0x800AF59C-0x800B05A4. From sabishii-bit's Gauntlet decomp (zlib/infblock.c), names mapped to this project's symbols. */
/* infblock.c -- interpret and process block types to last block
 * Copyright (C) 1995-1996 Mark Adler
 * From zlib 1.0.4. Midway reordered the functions (free, blocks, new, reset).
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

/* Table for deflate from PKZIP's appnote.txt. */
static uInt border[] = { /* Order of the bit length code lengths */
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

int inflate_blocks_free(inflate_blocks_statef* s, z_streamp z, uLongf* c)
{
    inflate_blocks_reset(s, z, c);
    ZFREE(z, s->window);
    ZFREE(z, s);
    return Z_OK;
}

int inflate_blocks(inflate_blocks_statef* s, z_streamp z, int r)
{
    uInt t;   /* temporary storage */
    uLong b;  /* bit buffer */
    uInt k;   /* bits in bit buffer */
    Bytef* p; /* input data pointer */
    uInt n;   /* bytes available there */
    Bytef* q; /* output window write pointer */
    uInt m;   /* bytes to end of window or read pointer */

    /* copy input/output information to locals (UPDATE macro restores) */
    LOAD

    /* process input based on current state */
    while (1) {
        switch (s->mode) {
        case TYPE:
            NEEDBITS(3)
            t = (uInt) b & 7;
            s->last = t & 1;
            switch (t >> 1) {
            case 0: /* stored */
                DUMPBITS(3)
                t = k & 7; /* go to byte boundary */
                DUMPBITS(t)
                s->mode = LENS; /* get length of stored block */
                break;
            case 1: /* fixed */
            {
                uInt bl, bd;
                inflate_huft *tl, *td;

                inflate_trees_fixed(&bl, &bd, &tl, &td);
                s->sub.decode.codes = inflate_codes_new(bl, bd, tl, td, z);
                if (s->sub.decode.codes == Z_NULL) {
                    r = Z_MEM_ERROR;
                    LEAVE
                }
                s->sub.decode.tl = Z_NULL; /* don't try to free these */
                s->sub.decode.td = Z_NULL;
            }
                DUMPBITS(3)
                s->mode = CODES;
                break;
            case 2: /* dynamic */
                DUMPBITS(3)
                s->mode = TABLE;
                break;
            case 3: /* illegal */
                DUMPBITS(3)
                s->mode = BADB;
                z->msg = (char*) "invalid block type";
                r = Z_DATA_ERROR;
                LEAVE
            }
            break;
        case LENS:
            NEEDBITS(32)
            if ((((~b) >> 16) & 0xffff) != (b & 0xffff)) {
                s->mode = BADB;
                z->msg = (char*) "invalid stored block lengths";
                r = Z_DATA_ERROR;
                LEAVE
            }
            s->sub.left = (uInt) b & 0xffff;
            b = k = 0; /* dump bits */
            s->mode = s->sub.left ? STORED : (s->last ? DRY : TYPE);
            break;
        case STORED:
            if (n == 0) {
                LEAVE
            }
            NEEDOUT
            t = s->sub.left;
            if (t > n) {
                t = n;
            }
            if (t > m) {
                t = m;
            }
            zmemcpy(q, p, t);
            p += t;
            n -= t;
            q += t;
            m -= t;
            if ((s->sub.left -= t) != 0) {
                break;
            }
            s->mode = s->last ? DRY : TYPE;
            break;
        case TABLE:
            NEEDBITS(14)
            s->sub.trees.table = t = (uInt) b & 0x3fff;
            if ((t & 0x1f) > 29 || ((t >> 5) & 0x1f) > 29) {
                s->mode = BADB;
                z->msg = (char*) "too many length or distance symbols";
                r = Z_DATA_ERROR;
                LEAVE
            }
            t = 258 + (t & 0x1f) + ((t >> 5) & 0x1f);
            if (t < 19) {
                t = 19;
            }
            if ((s->sub.trees.blens = (uIntf*) ZALLOC(z, t, sizeof(uInt))) == Z_NULL) {
                r = Z_MEM_ERROR;
                LEAVE
            }
            DUMPBITS(14)
            s->sub.trees.index = 0;
            s->mode = BTREE;
        case BTREE:
            while (s->sub.trees.index < 4 + (s->sub.trees.table >> 10)) {
                NEEDBITS(3)
                s->sub.trees.blens[border[s->sub.trees.index++]] = (uInt) b & 7;
                DUMPBITS(3)
            }
            while (s->sub.trees.index < 19) {
                s->sub.trees.blens[border[s->sub.trees.index++]] = 0;
            }
            s->sub.trees.bb = 7;
            t = inflate_trees_bits(s->sub.trees.blens, &s->sub.trees.bb, &s->sub.trees.tb, z);
            if (t != Z_OK) {
                r = t;
                if (r == Z_DATA_ERROR) {
                    s->mode = BADB;
                }
                LEAVE
            }
            s->sub.trees.index = 0;
            s->mode = DTREE;
        case DTREE:
            while (t = s->sub.trees.table, s->sub.trees.index < 258 + (t & 0x1f) + ((t >> 5) & 0x1f)) {
                inflate_huft* h;
                uInt i, j, c;

                t = s->sub.trees.bb;
                NEEDBITS(t)
                h = s->sub.trees.tb + ((uInt) b & inflate_mask[t]);
                t = h->word.what.Bits;
                c = h->more.Base;
                if (c < 16) {
                    DUMPBITS(t)
                    s->sub.trees.blens[s->sub.trees.index++] = c;
                } else { /* c == 16..18 */
                    i = c == 18 ? 7 : c - 14;
                    j = c == 18 ? 11 : 3;
                    NEEDBITS(t + i)
                    DUMPBITS(t)
                    j += (uInt) b & inflate_mask[i];
                    DUMPBITS(i)
                    i = s->sub.trees.index;
                    t = s->sub.trees.table;
                    if (i + j > 258 + (t & 0x1f) + ((t >> 5) & 0x1f) || (c == 16 && i < 1)) {
                        s->mode = BADB;
                        z->msg = (char*) "invalid bit length repeat";
                        r = Z_DATA_ERROR;
                        LEAVE
                    }
                    c = c == 16 ? s->sub.trees.blens[i - 1] : 0;
                    do {
                        s->sub.trees.blens[i++] = c;
                    } while (--j);
                    s->sub.trees.index = i;
                }
            }
            inflate_trees_free(s->sub.trees.tb, z);
            s->sub.trees.tb = Z_NULL;
            {
                uInt bl, bd;
                inflate_huft *tl, *td;
                inflate_codes_statef* c;

                bl = 9; /* must be <= 9 for lookahead assumptions */
                bd = 6; /* must be <= 6 for lookahead assumptions */
                t = s->sub.trees.table;
                t = inflate_trees_dynamic(257 + (t & 0x1f), 1 + ((t >> 5) & 0x1f),
                                          s->sub.trees.blens, &bl, &bd, &tl, &td, z);
                if (t != Z_OK) {
                    if (t == (uInt) Z_DATA_ERROR) {
                        s->mode = BADB;
                    }
                    r = t;
                    LEAVE
                }
                if ((c = inflate_codes_new(bl, bd, tl, td, z)) == Z_NULL) {
                    inflate_trees_free(td, z);
                    inflate_trees_free(tl, z);
                    r = Z_MEM_ERROR;
                    LEAVE
                }
                ZFREE(z, s->sub.trees.blens);
                s->sub.decode.codes = c;
                s->sub.decode.tl = tl;
                s->sub.decode.td = td;
            }
            s->mode = CODES;
        case CODES:
            UPDATE
            if ((r = inflate_codes(s, z, r)) != Z_STREAM_END) {
                return inflate_flush(s, z, r);
            }
            r = Z_OK;
            inflate_codes_free(s->sub.decode.codes, z);
            inflate_trees_free(s->sub.decode.td, z);
            inflate_trees_free(s->sub.decode.tl, z);
            LOAD
            if (!s->last) {
                s->mode = TYPE;
                break;
            }
            if (k > 7) { /* return unused byte, if any */
                k -= 8;
                n++;
                p--; /* can always return one */
            }
            s->mode = DRY;
        case DRY:
            FLUSH
            if (s->read != s->write) {
                LEAVE
            }
            s->mode = DONEB;
        case DONEB:
            r = Z_STREAM_END;
            LEAVE
        case BADB:
            r = Z_DATA_ERROR;
            LEAVE
        default:
            r = Z_STREAM_ERROR;
            LEAVE
        }
    }
}

inflate_blocks_statef* inflate_blocks_new(z_streamp z, check_func c, uInt w)
{
    inflate_blocks_statef* s;

    if ((s = (inflate_blocks_statef*) ZALLOC(z, 1, sizeof(struct inflate_blocks_state))) == Z_NULL) {
        return s;
    }
    if ((s->window = (Bytef*) ZALLOC(z, 1, w)) == Z_NULL) {
        ZFREE(z, s);
        return Z_NULL;
    }
    s->end = s->window + w;
    s->checkfn = c;
    s->mode = TYPE;
    inflate_blocks_reset(s, z, &s->check);
    return s;
}

uLong inflate_blocks_reset(inflate_blocks_statef* s, z_streamp z, uLongf* c)
{
    /* no return statement: the original falls off the end and returns
       register residue (the checkfn result on that path, garbage otherwise) */
    if (s->checkfn != Z_NULL) {
        *c = s->check;
    }
    if (s->mode == BTREE || s->mode == DTREE) {
        ZFREE(z, s->sub.trees.blens);
    }
    if (s->mode == CODES) {
        inflate_codes_free(s->sub.decode.codes, z);
        inflate_trees_free(s->sub.decode.td, z);
        inflate_trees_free(s->sub.decode.tl, z);
    }
    s->mode = TYPE;
    s->bitk = 0;
    s->bitb = 0;
    s->read = s->write = s->window;
    if (s->checkfn != Z_NULL) {
        z->adler = s->check = (*s->checkfn)(0L, Z_NULL, 0);
    }
}
