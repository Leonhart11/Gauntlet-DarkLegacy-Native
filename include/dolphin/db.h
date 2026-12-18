#ifndef _DOLPHIN_DB_H_
#define _DOLPHIN_DB_H_

#include <dolphin/types.h>
#include <dolphin/db/DBInterface.h>
#include <dolphin/os/OSException.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_DBINTERFACE_ADDR 0x00000040

extern BOOL DBVerbose;

/* db.c */
void DBInit(void);
BOOL DBIsDebuggerPresent(void);
void DBPrintf(char* format, ...);
void __DBExceptionDestinationAux(void);
void __DBExceptionDestination(void);
BOOL __DBIsExceptionMarked(__OSException exception);
void __DBMarkException(__OSException exception, BOOL value);
void __DBSetPresent(u32 value);

/* odenotstub.c: debugger communication over EXI */
void DBInitComm(int* inputFlagPtr, int* mtrCallback);
int DBInitInterrupts(void);
int DBQueryData(void);
int DBRead(void* data, u32 size);
int DBWrite(const void* data, u32 size);
void DBOpen(void);
void DBClose(void);

#ifdef __cplusplus
}
#endif

#endif
