#ifndef _DOLPHIN_ARQ_H_
#define _DOLPHIN_ARQ_H_

#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ARQ_DMA_ALIGNMENT 32

#define ARQ_TYPE_MRAM_TO_ARAM 0
#define ARQ_TYPE_ARAM_TO_MRAM 1

#define ARQ_PRIORITY_LOW 0
#define ARQ_PRIORITY_HIGH 1

typedef void (*ARQCallback)(u32 pointerToRequest);

typedef struct ARQRequest ARQRequest;

struct ARQRequest {
    /* 0x00 */ ARQRequest* next;
    /* 0x04 */ u32 owner;
    /* 0x08 */ u32 type;
    /* 0x0C */ u32 priority;
    /* 0x10 */ uptr source;
    /* 0x14 */ uptr destination;
    /* 0x18 */ u32 length;
    /* 0x1C */ ARQCallback callback;
}; // size 0x20

void ARQInit(void);
void ARQPostRequest(ARQRequest* request, u32 owner, u32 type, u32 priority, uptr source, uptr dest,
                    u32 length, ARQCallback callback);

#ifdef __cplusplus
}
#endif

#endif
