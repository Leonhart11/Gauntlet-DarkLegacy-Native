/*
 * Movie file stream and VQCodec setup: .text 0x800DB29C..0x800DBE98
 * (splits.txt), C++ (cflags_demo plus -RTTI on). codec.cpp follows from
 * VQYCbCrToRGB on.
 *
 * Classes (game/movie/movie.h; names from the DOL's RTTI strings):
 * MoviePlayerBase (dtor + pure Open/Update/Close) <- MoviePlayer (MovieStream
 * at +0x20, VQCodec at +0x150); Codec <- VQCodec (data first, vptr at +0x20,
 * five virtual functions after the dtor). MovieStream has no virtuals.
 */
#include "common.h"
#include "game/ps2/fakelib.h"
#include "game/sys/ml_mem.h"
#include "game/audio/adstream.h"
#include "game/audio/soundmgr.h"

extern "C" {
#undef NULL
#define NULL 0

void DCFlushRange(void* addr, u32 nBytes);
void DCInvalidateRange(void* addr, u32 nBytes);
void GXInvalidateTexAll(void);
void* memcpy(void* dst, const void* src, u32 n);
void* memset(void* dst, int c, u32 n);

#include "game/movie/movie.h"
#include "game/movie/codec.h"
#include "game/movie/moviestream.h"
#include "game/movie/movieplayer.h"

struct RingBuf;
extern "C++" {
inline void operator delete(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}
void operator delete[](void* p) throw();
}
struct RingBufHeap;
struct RingBufDataOwner;

void MovieStreamPopChunk(MovieStream *stream) {
    MovieChunk *node = stream->chunks;

    stream->chunks = node->next;
    stream->tail = node->offset + node->size;
    node->next = stream->freeList;
    stream->freeList = node;
    if (stream->chunks != NULL && stream->tail + stream->chunks->size >= stream->capacity) {
        stream->tail = 0;
    }
}

/* GUESS: an inlined accessor whose stored result takes a frame slot. The plain
 * call (with or without a caller local) does not match; an 8-byte pad local in
 * MovieStreamReadAudio does too (tested), so the helper itself is unproven. */
static inline s32 MovieStreamAudioUsed(MovieStream *stream) {
    s32 used = RingBufUsed(&stream->audio);
    return used;
}

u8 MovieStreamReadAudio(MovieStream *stream, u8 *dst, s32 unused, s32 size) {
    if (MovieStreamAudioUsed(stream) < size) {
        memset(dst, 0, size);
        return 0;
    }
    stream->consumeAudio = 1;
    RingBufRead(&stream->audio, dst, size, stream->consumeAudio);
    return 1;
}


void* MovieStreamGetChunk(MovieStream* stream) {
    MovieChunk *chunk;

    chunk = stream->chunks;
    if ((chunk == NULL) || (((u32) chunk->video == 0U) && ((u32) chunk->audio == 0U) && (chunk->junkSize == 0U))) {
        return NULL;
    }
    if (((u32) chunk->next == 0U) && (stream->filePos != stream->fileSize)) {
        return NULL;
    }
    return chunk;
}


static inline MovieChunk* lastChunk(MovieStream* s) {
    MovieChunk* c;

    for (c = s->chunks; c != NULL && c->next != NULL; c = c->next) {
    }
    return c;
}

static inline void linkChunk(MovieStream* s, MovieChunk* prev) {
    prev->next = s->freeList;
    s->freeList = s->freeList->next;
}

static inline void clearSizes(MovieChunk* c) {
    c->junkSize = 0;
    c->videoSize = 0;
    c->audioSize = 0;
}

static inline u32 parseStep(MovieChunk* c, MovieStream* s, u32 pos) {
    s32 tag;
    u8* p;
    u32 len;

    p = s->buf + c->offset + pos;
    tag = ReadF32LE(p);
    len = ReadF32LE(p + 4);
    if (tag == 'TSIL') {
        pos += 0xC;
    } else {
        pos += len + 8;
        switch (tag) {
        case 'bw10':
            c->audio = p + 8;
            c->audioSize = len;
            c->audioPos = s->audioTotal;
            s->audioTotal += len;
            RingBufWrite(&s->audio, p + 8, len);
            break;
        case 'KNUJ':
            c->junkSize = len;
            break;
        case 'bd00':
        case 'cd00':
            c->video = p + 8;
            c->videoSize = len;
            c->frame = s->numFrames;
            s->numFrames++;
            break;
        }
        pos = (pos + 1) & ~1;
    }
    return pos;
}

static inline u32 readTag(MovieStream* s, u32 offset) {
    u32 tag;

    if (offset >= s->capacity) {
        tag = ReadF32LE(s->buf);
    } else {
        tag = ReadF32LE(s->buf + offset);
    }
    return tag;
}

static inline void roundUp(s32* v) {
    *v = (*v + 0x7FF) & ~0x7FF;
}

static inline void clampMaxLt(s32* v, s32 max) {
    if (max < *v) {
        *v = max;
    }
}

static inline void clampMin(s32* v, s32 min) {
    if (*v < min) {
        *v = min;
    }
}

static inline s32 freeSpace(MovieStream* s) {
    if (s->head >= s->tail) {
        if (s->tail != 0) {
            return s->capacity - s->head;
        }
        return s->capacity - s->head - 0x800;
    }
    return s->tail - s->head - 0x800;
}

void MovieStreamFill(MovieStream* s, s32 file, s32 size) {
    MovieChunk* c;
    unsigned end;
    unsigned int n;
    register unsigned long len;
    long off;
    s32* req = &size;
    MovieChunk* nc;
    int sizeFieldOfs;
    u32 sz;
    u32 t;
    u32 tmp;
    u32 pos;
    s32 tag;
    u8* p;
    u32 clen;

    if (s->pending != 0 || s->head > s->capacity - 0x800) {
        if (s->pending <= 0x10000) {
            memcpy(s->buf + s->head, s->readBuf, s->pending);
        }
        s->filePos += s->pending;
        s->head += s->pending;
        s->pending = 0;
        for (;;) {
            c = lastChunk(s);
            off = c->offset;
            end = off + c->size;
            if (end >= s->capacity - 0x800) {
                n = s->head - off;
                if (n != 0) {
                    if (s->tail <= s->head && s->tail > n) {
                    } else {
                        return;
                    }
                    memcpy(s->buf, s->buf + off, n);
                    s->head = n;
                    c->offset = 0;
                    break;
                }
            }
            if (s->head > s->tail) {
                if (end >= s->head - 8) {
                    break;
                }
            } else if (off < s->head - 8 && end >= s->head - 8) {
                break;
            }
            clearSizes(c);
            pos = 0;
            do {
                pos = parseStep(c, s, pos);
            } while (pos < c->size);
            if (s->filePos == s->fileSize) {
                break;
            }
            if (s->numFrames == s->maxFrames) {
                break;
            }
            n = c->offset + c->size + 8;
            if (n > s->head) {
                break;
            }
            switch (readTag(s, c->offset + c->size)) {
            case 'bd00':
            case 'TSIL':
            case 'KNUJ':
            case 'cd00':
            case 'bw10':
                break;
            default:
                s->numFrames = s->maxFrames;
                return;
            }
            if (c->offset + (sz = c->size + (sizeFieldOfs = 4)) >= s->capacity) {
                tmp = ReadF32LE(s->buf);
                len = tmp;
            } else {
                len = ReadF32LE(s->buf + sizeFieldOfs + (c->offset + c->size));
            }
            linkChunk(s, c);
            nc = c->next;
            nc->next = NULL;
            nc->offset = end;
            nc->size = len + 8 + (t = len & 1);
            nc->video = NULL;
            nc->audio = NULL;
            nc->junkSize = 0;
            nc->videoSize = 0;
            nc->audioSize = 0;
        }
    }
    roundUp(req);
    clampMaxLt(req, freeSpace(s));
    if (*req > (s32)(s->fileSize - s->filePos)) { *req = s->fileSize - s->filePos; }
    clampMin(req, 0);
    *req &= ~0x7FF;
    if (*req > 0 && s->numFrames < s->maxFrames) {
        sceRead(file, s->readBuf, *req);
        s->pending = *req;
    }
}


void MovieStreamStart(MovieStream *obj, s32 fd, s32 offset) {
    obj->fileSize = sceLseek(fd, 0, 2);
    sceLseek(fd, offset, 0);
    obj->filePos = offset;
    obj->pending = (obj->capacity - 0x2000) & ~0x7FF;
    sceRead(fd, obj->buf, obj->pending);
    obj->chunks = obj->freeList;
    obj->freeList = obj->freeList->next;
    obj->chunks->next = NULL;
    obj->chunks->offset = 0;
    obj->chunks->size = ReadF32LE(obj->buf + 4) + 8;
    obj->chunks->size += obj->chunks->size & 1;
    obj->chunks->video = 0;
    obj->chunks->audio = 0;
    obj->chunks->junkSize = 0;
    obj->numFrames = 0;
    obj->consumeAudio = 0;
}


static inline void *MovieAlloc(s32 size) {
    void *p;
    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

u8 MovieDecoderInitBuffers(MovieStream *this_, u32 size, u8 flag) {
    s32 i;

    operator delete[](this_->rawBuf);
    this_->rawBuf = 0;
    this_->buf = 0;
    operator delete[](this_->rawReadBuf);
    this_->rawReadBuf = 0;
    this_->readBuf = 0;
    operator delete[](this_->chunkPool);
    this_->capacity = 0;
    this_->tail = 0;
    this_->head = 0;
    this_->unk20 = 0;
    this_->unk24 = 0;
    this_->freeList = 0;
    this_->chunks = 0;
    this_->chunkPool = 0;
    if (flag) {
        RingBufAlloc((RingBufHeap*)&this_->audio, 0x40000);
    }
    this_->capacity = size & ~0x7FF;
    this_->rawBuf = (u8*)MovieAlloc(this_->capacity + 0x20);
    this_->rawReadBuf = (u8*)MovieAlloc(0x10020);
    this_->buf = (u8*)(((u32)this_->rawBuf + 0x20) & ~0x1F);
    this_->readBuf = (u8*)(((u32)this_->rawReadBuf + 0x20) & ~0x1F);
    this_->chunkPool = (MovieChunk*)MovieAlloc(0x2800);
    this_->freeList = this_->chunkPool;
    for (i = 0; i < 0xFF; i++) {
        this_->chunkPool[i].next = &this_->chunkPool[i + 1];
    }
    this_->chunkPool[i].next = NULL;
    return (this_->buf != 0) & 0xFF;
}


extern "C" void MovieStreamFreeBuffers(MovieStream *dec, s32 fd) {
    MovieStream *self = dec;

    ::operator delete(self->rawBuf);
    self->rawBuf = 0;
    self->buf = 0;
    ::operator delete(self->rawReadBuf);
    self->rawReadBuf = 0;
    self->readBuf = 0;
    ::operator delete(self->chunkPool);
    self->capacity = 0;
    self->tail = 0;
    self->head = 0;
    self->unk20 = 0;
    self->unk24 = 0;
    self->freeList = 0;
    self->chunks = 0;
    self->chunkPool = 0;
}


MovieStream::~MovieStream() {
    MovieStream* this_ = this;
    {
        operator delete[](this_->rawBuf);
        this_->rawBuf = 0;
        this_->buf = 0;
        operator delete[](this_->rawReadBuf);
        this_->rawReadBuf = 0;
        this_->readBuf = 0;
        operator delete[](this_->chunkPool);
        this_->capacity = 0;
        this_->tail = 0;
        this_->head = 0;
        this_->unk20 = 0;
        this_->unk24 = 0;
        this_->freeList = 0;
        this_->chunks = 0;
        this_->chunkPool = 0;
        RingBufDestroy((RingBufDataOwner*)&this_->audio, -1);
    }
}


MovieStream::MovieStream() {
    MovieStream* self = this;
    RingBufInit(&self->audio);
    self->buf = self->rawBuf = self->readBuf = self->rawReadBuf = 0;
    self->head = self->tail = self->capacity = 0;
    self->unk20 = 0;
    self->unk24 = 0;
    self->chunks = self->chunkPool = self->freeList = 0;
}


u8 VQMaskBitCount(void* unused, s32 x) {
    s32 n;

    if (x == 0) {
        return 0;
    }
    n = 0;
    while (x != 0) {
        n += x & 1;
        x >>= 1;
    }
    return n;
}

u8 VQMaskShift(void* unused, s32 x) {
    s32 n;

    if (x == 0) {
        return 0;
    }
    n = 0;
    while (!(x & 1)) {
        x >>= 1;
        n++;
    }
    return n;
}


/* VQCodec's 8-bit -> 5-bit table, (i * 31 + 128) / 255, filled by the first
 * VQCodec constructed, and the live VQCodec count. */
u8 gVQQuant5Table[256];
u32 gVQCodecCount;
static inline void MovieFree(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

VQCodec::~VQCodec() {
    MovieFree(unk30);
    gVQCodecCount--;
}

VQCodec::VQCodec() {
    s32 i;

    if (gVQCodecCount == 0) {
        for (i = 0; i < 256; i++) {
            gVQQuant5Table[i] = (i * 31 + 128) / 255;
        }
    }
    gVQCodecCount++;
    unk30 = 0;
}

}
