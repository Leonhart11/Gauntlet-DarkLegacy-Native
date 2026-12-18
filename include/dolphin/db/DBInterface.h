#ifndef _DOLPHIN_DB_DBINTERFACE_H_
#define _DOLPHIN_DB_DBINTERFACE_H_

#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DBInterface {
    /* 0x0 */ u32 bPresent;
    /* 0x4 */ u32 exceptionMask;
    /* 0x8 */ u32 ExceptionDestination;
    /* 0xC */ u32 exceptionReturn;
} DBInterface;

extern DBInterface* __DBInterface;

#ifdef __cplusplus
}
#endif

#endif
