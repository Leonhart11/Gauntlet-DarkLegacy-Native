/* dolphin/ax/AX.c: 0x800ED650-0x800ED684. From sabishii-bit's Gauntlet decomp (dolphin/ax/AX.c), names mapped to this project's symbols. */
#include <types.h>
#include <dolphin/ax.h>

#include <__ax.h>

void AXInit(void)
{
    __AXAllocInit();
    __AXVPBInit();
    __AXSPBInit();
    __AXAuxInit();
    __AXClInit();
    __AXOutInit();
}
