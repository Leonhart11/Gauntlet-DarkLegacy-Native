/* TRK_MINNOW_DOLPHIN/Portable/mem_TRK.c: 0x80003100-0x80003124 (.init). Startup code (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"

typedef unsigned long size_t;

__declspec(section ".init") void* TRK_memcpy(void* dst, const void* src, size_t n);

__declspec(section ".init") void* TRK_memcpy(void* dst, const void* src, size_t n) {
    const unsigned char* s = (const unsigned char*)src - 1;
    unsigned char* d = (unsigned char*)dst - 1;

    n++;
    while (--n != 0)
        *++d = *++s;
    return dst;
}
