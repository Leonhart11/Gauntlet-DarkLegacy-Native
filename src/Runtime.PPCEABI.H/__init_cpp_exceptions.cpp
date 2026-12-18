/* Runtime.PPCEABI.H/__init_cpp_exceptions.cpp: 0x800E5320-0x800E539C. From sabishii-bit's Gauntlet decomp (Runtime.PPCEABI.H/__init_cpp_exceptions.cpp), names mapped to this project's symbols. */
#include <types.h>
#include <NMWException.h>
#include <__ppc_eabi_linker.h>

#if __MWERKS__
#pragma exceptions off
#pragma internal on
#endif

#ifdef __cplusplus
extern "C" {
#endif

extern void __init_cpp_exceptions(void);
extern void __fini_cpp_exceptions(void);

#ifdef __cplusplus
}
#endif

static int fragmentID = -2;

/* clang-format off */
static ASM char* GetR2__Fv() {
#ifdef __MWERKS__
    nofralloc;
    mr r3, r2
    blr
#endif
}
/* clang-format on */

void __fini_cpp_exceptions(void) {
    if (fragmentID != -2) {
        __unregister_fragment(fragmentID);
        fragmentID = -2;
    }
}

void __init_cpp_exceptions(void) {
    char* R2;
    if (fragmentID == -2) {
        R2 = GetR2__Fv();
        fragmentID = __register_fragment(_eti_init_info, R2);
    }
}

/* clang-format off */
__declspec(section ".ctors")
static void* const __init_cpp_exceptions_reference = __init_cpp_exceptions;
__declspec(section ".dtors")
static void* const __destroy_global_chain_reference = __destroy_global_chain;
__declspec(section ".dtors")
static void* const __fini_cpp_exceptions_reference = __fini_cpp_exceptions;
/* clang-format on */
