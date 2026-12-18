/* dolphin/os/OSLink.c: 0x80107408-0x80107420. From sabishii-bit's Gauntlet decomp (dolphin/os/OSLink.c), names mapped to this project's symbols. */
#include <types.h>

typedef struct OSModuleQueue {
    void* head;
    void* tail;
} OSModuleQueue;

OSModuleQueue __OSModuleInfoList : 0x800030C8;
const void* __OSStringTable : 0x800030D0;

void __OSModuleInit(void) {
    __OSModuleInfoList.head = __OSModuleInfoList.tail = 0;
    __OSStringTable = 0;
}
