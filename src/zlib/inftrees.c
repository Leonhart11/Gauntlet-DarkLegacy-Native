/* zlib/inftrees.c: 0x800B1C08-0x800B263C. From sabishii-bit's Gauntlet decomp (zlib/inftrees.c), names mapped to this project's symbols. */
/* inftrees.c -- generate Huffman trees for efficient decoding
 * Copyright (C) 1995-1996 Mark Adler
 * From zlib 1.0.4. Midway reordered the functions and reused the
 * literal/length error strings for the distance tree.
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

char inflate_copyright[] = " inflate 1.0.4 Copyright 1995-1996 Mark Adler ";
/*
  If you use the zlib library in a product, an acknowledgment is welcome
  in the documentation of your product. If for some reason you cannot
  include such an acknowledgment, I would appreciate that you keep this
  copyright string in the executable of your product.
 */

/* Tables for deflate from PKZIP's appnote.txt. */
static uInt cplens[31] = { /* Copy lengths for literal codes 257..285 */
    3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258, 0,  0};
/* see note #13 above about 258 */
static uInt cplext[31] = { /* Extra bits for literal codes 257..285 */
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0, 192, 192}; /* 192==invalid */
static uInt cpdist[30] = { /* Copy offsets for distance codes 0..29 */
    1,   2,   3,   4,   5,    7,    9,    13,   17,   25,   33,   49,   65,   97,  129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static uInt cpdext[30] = { /* Extra bits for distance codes */
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

/* Huffman code decoding is performed using a multi-level table lookup. */

#define BMAX 15   /* maximum bit length of any code (16 for explode) */
#define N_MAX 288 /* maximum number of codes in any set */

static int huft_build(uIntf* b, uInt n, uInt s, uIntf* d, uIntf* e, inflate_huft** t, uIntf* m,
                      z_streamp zs);
static voidpf falloc(voidpf q, uInt n, uInt s);

int inflate_trees_free(inflate_huft* t, z_streamp z)
{
    inflate_huft *p, *q, *r;

    /* Reverse linked list */
    p = Z_NULL;
    q = t;
    while (q != Z_NULL) {
        r = (q - 1)->next;
        (q - 1)->next = p;
        p = q;
        q = r;
    }
    /* Go through linked list, freeing from the malloced (t[-1]) address. */
    while (p != Z_NULL) {
        q = (p - 1)->next;
        ZFREE(z, --p);
        p = q;
    }
    return Z_OK;
}

/* build fixed tables only once--keep them here */
static int fixed_built = 0;
#define FIXEDH 530 /* number of hufts used by fixed tables */
static inflate_huft fixed_mem[FIXEDH];
static uInt fixed_bl;
static uInt fixed_bd;
static inflate_huft* fixed_tl;
static inflate_huft* fixed_td;

int inflate_trees_fixed(uIntf* bl, uIntf* bd, inflate_huft** tl, inflate_huft** td)
{
    /* build fixed tables if not already (multiple overlapped executions ok) */
    if (!fixed_built) {
        int k;           /* temporary variable */
        uInt c[288];     /* length list for huft_build */
        z_stream z;      /* for falloc function */
        int f = FIXEDH;  /* number of hufts left in fixed_mem */

        /* set up fake z_stream for memory routines */
        z.zalloc = falloc;
        z.zfree = Z_NULL;
        z.opaque = (voidpf) &f;

        /* literal table */
        for (k = 0; k < 144; k++) {
            c[k] = 8;
        }
        for (; k < 256; k++) {
            c[k] = 9;
        }
        for (; k < 280; k++) {
            c[k] = 7;
        }
        for (; k < 288; k++) {
            c[k] = 8;
        }
        fixed_bl = 7;
        huft_build(c, 288, 257, cplens, cplext, &fixed_tl, &fixed_bl, &z);

        /* distance table */
        for (k = 0; k < 30; k++) {
            c[k] = 5;
        }
        fixed_bd = 5;
        huft_build(c, 30, 0, cpdist, cpdext, &fixed_td, &fixed_bd, &z);

        /* done */
        fixed_built = 1;
    }
    *bl = fixed_bl;
    *bd = fixed_bd;
    *tl = fixed_tl;
    *td = fixed_td;
    return Z_OK;
}

/* allocate function for fixed tables */
static voidpf falloc(voidpf q, uInt n, uInt s)
{
    *(intf*) q -= n + s - s; /* s-s to avoid warning */
    return (voidpf) (fixed_mem + *(intf*) q);
}

int inflate_trees_dynamic(uInt nl, uInt nd, uIntf* c, uIntf* bl, uIntf* bd, inflate_huft** tl,
                          inflate_huft** td, z_streamp z)
{
    int r;

    /* build literal/length tree */
    if ((r = huft_build(c, nl, 257, cplens, cplext, tl, bl, z)) != Z_OK) {
        if (r == Z_DATA_ERROR) {
            z->msg = (char*) "oversubscribed literal/length tree";
        } else if (r == Z_BUF_ERROR) {
            inflate_trees_free(*tl, z);
            z->msg = (char*) "incomplete literal/length tree";
            r = Z_DATA_ERROR;
        }
        return r;
    }

    /* build distance tree */
    if ((r = huft_build(c + nl, nd, 0, cpdist, cpdext, td, bd, z)) != Z_OK) {
        if (r == Z_DATA_ERROR) {
            z->msg = (char*) "oversubscribed literal/length tree";
        } else if (r == Z_BUF_ERROR) {
            inflate_trees_free(*td, z);
            z->msg = (char*) "incomplete literal/length tree";
            r = Z_DATA_ERROR;
        }
        inflate_trees_free(*tl, z);
        return r;
    }

    /* done */
    return Z_OK;
}

int inflate_trees_bits(uIntf* c, uIntf* bb, inflate_huft** tb, z_streamp z)
{
    int r;

    r = huft_build(c, 19, 19, (uIntf*) Z_NULL, (uIntf*) Z_NULL, tb, bb, z);
    if (r == Z_DATA_ERROR) {
        z->msg = (char*) "oversubscribed dynamic bit lengths tree";
    } else if (r == Z_BUF_ERROR) {
        inflate_trees_free(*tb, z);
        z->msg = (char*) "incomplete dynamic bit lengths tree";
        r = Z_DATA_ERROR;
    }
    return r;
}

/* Given a list of code lengths and a maximum table size, make a set of
   tables to decode that set of codes.  Return Z_OK on success, Z_BUF_ERROR
   if the given code set is incomplete (the tables are still built in this
   case), Z_DATA_ERROR if the input is invalid (an over-subscribed set of
   lengths), or Z_MEM_ERROR if not enough memory. */
static int huft_build(uIntf* b, uInt n, uInt s, uIntf* d, uIntf* e, inflate_huft** t, uIntf* m,
                      z_streamp zs)
{
    uInt a;                 /* counter for codes of length k */
    uInt c[BMAX + 1];       /* bit length count table */
    uInt f;                 /* i repeats in table every f entries */
    int g;                  /* maximum code length */
    int h;                  /* table level */
    register uInt i;        /* counter, current code */
    register uInt j;        /* counter */
    register int k;         /* number of bits in current code */
    int l;                  /* bits per table (returned in m) */
    register uIntf* p;      /* pointer into c[], b[], or v[] */
    inflate_huft* q;        /* points to current table */
    struct inflate_huft_s r; /* table entry for structure assignment */
    inflate_huft* u[BMAX];  /* table stack */
    uInt v[N_MAX];          /* values in order of bit length */
    register int w;         /* bits before this table == (l * h) */
    uInt x[BMAX + 1];       /* bit offsets, then code stack */
    uIntf* xp;              /* pointer into x */
    int y;                  /* number of dummy codes added */
    uInt z;                 /* number of entries in current table */

    /* Generate counts for each bit length */
    p = c;
#define C0 *p++ = 0;
#define C2 C0 C0 C0 C0
#define C4 C2 C2 C2 C2
    C4 /* clear c[]--assume BMAX+1 is 16 */
    p = b;
    i = n;
    do {
        c[*p++]++; /* assume all entries <= BMAX */
    } while (--i);
    if (c[0] == n) { /* null input--all zero length codes */
        *t = (inflate_huft*) Z_NULL;
        *m = 0;
        return Z_OK;
    }

    /* Find minimum and maximum length, bound *m by those */
    l = *m;
    for (j = 1; j <= BMAX; j++) {
        if (c[j]) {
            break;
        }
    }
    k = j; /* minimum code length */
    if ((uInt) l < j) {
        l = j;
    }
    for (i = BMAX; i; i--) {
        if (c[i]) {
            break;
        }
    }
    g = i; /* maximum code length */
    if ((uInt) l > i) {
        l = i;
    }
    *m = l;

    /* Adjust last length count to fill out codes, if needed */
    for (y = 1 << j; j < i; j++, y <<= 1) {
        if ((y -= c[j]) < 0) {
            return Z_DATA_ERROR;
        }
    }
    if ((y -= c[i]) < 0) {
        return Z_DATA_ERROR;
    }
    c[i] += y;

    /* Generate starting offsets into the value table for each length */
    x[1] = j = 0;
    p = c + 1;
    xp = x + 2;
    while (--i) { /* note that i == g from above */
        *xp++ = (j += *p++);
    }

    /* Make a table of values in order of bit lengths */
    p = b;
    i = 0;
    do {
        if ((j = *p++) != 0) {
            v[x[j]++] = i;
        }
    } while (++i < n);

    /* Generate the Huffman codes and for each, make the table entries */
    x[0] = i = 0;                  /* first Huffman code is zero */
    p = v;                         /* grab values in bit order */
    h = -1;                        /* no tables yet--level -1 */
    w = -l;                        /* bits decoded == (l * h) */
    u[0] = (inflate_huft*) Z_NULL; /* just to keep compilers happy */
    q = (inflate_huft*) Z_NULL;    /* ditto */
    z = 0;                         /* ditto */

    /* go through the bit lengths (k already is bits in shortest code) */
    for (; k <= g; k++) {
        a = c[k];
        while (a--) {
            /* here i is the Huffman code of length k bits for value *p */
            /* make tables up to required level */
            while (k > w + l) {
                h++;
                w += l; /* previous table always l bits */

                /* compute minimum size table less than or equal to l bits */
                z = (z = g - w) > (uInt) l ? l : z; /* upper limit on table size */
                if ((f = 1 << (j = k - w)) > a + 1) { /* try a k-w bit table */
                    /* too few codes for k-w bit table */
                    f -= a + 1; /* deduct codes from patterns left */
                    xp = c + k;
                    if (j < z) {
                        while (++j < z) { /* try smaller tables up to z bits */
                            if ((f <<= 1) <= *++xp) {
                                break; /* enough codes to use up j bits */
                            }
                            f -= *xp; /* else deduct codes from patterns */
                        }
                    }
                }
                z = 1 << j; /* table entries for j-bit table */

                /* allocate and link in new table */
                if ((q = (inflate_huft*) ZALLOC(zs, z + 1, sizeof(inflate_huft))) == Z_NULL) {
                    if (h) {
                        inflate_trees_free(u[0], zs);
                    }
                    return Z_MEM_ERROR; /* not enough memory */
                }
                *t = q + 1; /* link to list for huft_free() */
                *(t = &(q->next)) = Z_NULL;
                u[h] = ++q; /* table starts after link */

                /* connect to last table, if there is one */
                if (h) {
                    x[h] = i;           /* save pattern for backing up */
                    r.bits = (Byte) l;  /* bits to dump before this table */
                    r.exop = (Byte) j;  /* bits in this table */
                    r.next = q;         /* pointer to this table */
                    j = i >> (w - l);   /* (get around Turbo C bug) */
                    u[h - 1][j] = r;    /* connect to last table */
                }
            }

            /* set up table entry in r */
            r.bits = (Byte) (k - w);
            if (p >= v + n) {
                r.exop = 128 + 64; /* out of values--invalid code */
            } else if (*p < s) {
                r.exop = (Byte) (*p < 256 ? 0 : 32 + 64); /* 256 is end-of-block code */
                r.base = *p++;                            /* simple code is just the value */
            } else {
                r.exop = (Byte) (e[*p - s] + 16 + 64); /* non-simple--look up in lists */
                r.base = d[*p++ - s];
            }

            /* fill code-like entries with r */
            f = 1 << (k - w);
            for (j = i >> w; j < z; j += f) {
                q[j] = r;
            }

            /* backwards increment the k-bit code i */
            for (j = 1 << (k - 1); i & j; j >>= 1) {
                i ^= j;
            }
            i ^= j;

            /* backup over finished tables */
            while ((i & ((1 << w) - 1)) != x[h]) {
                h--; /* don't need to update q */
                w -= l;
            }
        }
    }

    /* Return Z_BUF_ERROR if we were given an incomplete table */
    return y != 0 && g != 1 ? Z_BUF_ERROR : Z_OK;
}
