/* Memory below 2 GB for the older 64-bit build (--pointers 4): see lowmem.c. The true 64-bit build (PC_PTR8)
 * and the 32-bit one use the C library and plain threads. */
#ifndef PORT_LOWMEM_H
#define PORT_LOWMEM_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void* low_alloc(size_t size);      /* 32-byte aligned and zeroed: for anything the game gets a pointer to; NULL when full */
void low_free(void* p);
/* a thread that runs the game's code: its stack is where the game's pointers can reach it. func is a LPTHREAD_START_ROUTINE,
   the result the thread's HANDLE */
void* low_thread(void* func, void* arg, int suspended);
void low_report(const char* when);  /* what lies where, to gdl_memory.txt beside the program */
void low_tick(void);                /* once a frame: a short line there every few minutes */
#ifdef __cplusplus
}
#endif
#endif
