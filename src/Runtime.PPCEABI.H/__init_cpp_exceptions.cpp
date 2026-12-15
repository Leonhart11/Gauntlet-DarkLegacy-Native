/* Runtime.PPCEABI.H/__init_cpp_exceptions.cpp: 0x800E5320-0x800E539C. From sabishii-bit's Gauntlet decomp (Runtime.PPCEABI.H/__init_cpp_exceptions.cpp), names mapped to this project's symbols. */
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
/* ---- from NMWException.h ---- */
#ifndef NMWEXCEPTION_H
#define NMWEXCEPTION_H

/* types.h: already included above */
/* ---- from __ppc_eabi_linker.h ---- */
#ifndef __PPC_EABI_LINKER
#define __PPC_EABI_LINKER

#ifdef __cplusplus
extern "C" {
#endif

extern char _stack_addr[];
extern char _stack_end[];
extern char _heap_addr[];
extern char _heap_end[];

extern char _SDA_BASE_[];
extern char _SDA2_BASE_[];

typedef struct __eti_init_info {
    void* eti_start;
    void* eti_end;
    void* code_start;
    unsigned long code_size;
} __eti_init_info;

extern __eti_init_info _eti_init_info[];

#ifdef __cplusplus
}
#endif

#endif

/* ---- end __ppc_eabi_linker.h ---- */

#ifdef __cplusplus
extern "C" {
#endif

#define DTORCALL(dtor, objptr) (((void (*)(void*, int))dtor)(objptr, -1))

typedef s16 vbase_ctor_arg_type;
typedef char local_cond_type;

typedef struct CatchInfo {
    void* location;
    void* typeinfo;
    void* dtor;
    void* sublocation;
    s32 pointercopy;
    void* stacktop;
} CatchInfo;

typedef struct DestructorChain {
    struct DestructorChain* next;
    void* destructor;
    void* object;
} DestructorChain;

void __unregister_fragment(int fragmentID);
int __register_fragment(struct __eti_init_info* info, char* TOC);
void* __register_global_object(void* object, void* destructor, void* regmem);
void __destroy_global_chain(void);

extern void __end__catch(CatchInfo* catchinfo);
extern void __throw(char* throwtype, void* location, void* dtor);
extern char __throw_catch_compare(const char* throwtype, const char* catchtype,
                                  s32* offset_result);
extern void __unexpected(CatchInfo* catchinfo);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
namespace std {

// User-approved runtime compatibility exception (2026-09-11): this existing
// home-emission split is retained for the destructor and what(). Different
// class definitions across TUs are a strict C++ ODR caveat, despite MWCC's
// exact linked result; the original uniform vendor header is not recovered.
class exception {
public:
    exception() throw() {}
#ifdef NMWEXCEPTION_CPP
    // The runtime TU defines the destructor out-of-line (emitted first, at
    // 0x800E31D4); every other TU sees it inline so mwcc can inline it into
    // derived-class destructors (e.g. ~bad_exception in ExceptionPPC.cpp).
    virtual ~exception() throw();
    virtual const char* what() const;
#else
    virtual ~exception() throw() {}
    // ExceptionPPC retains this weak method's string after the linker selects
    // NMWException's out-of-line definition. Keep the ordinary inline body:
    // a declaration alone loses the trailing "exception" in its literal pool.
    virtual const char* what() const { return "exception"; }
#endif
};

class bad_exception : public exception {
public:
    bad_exception() throw() {}
    virtual ~bad_exception() throw();
    virtual const char* what() const { return "bad_exception"; }
};

typedef void (*terminate_handler)();
typedef void (*unexpected_handler)();

extern void terminate();
extern void unexpected();

} // namespace std
#endif /* __cplusplus */

#endif /* NMWEXCEPTION_H */

/* ---- end NMWException.h ---- */
/* __ppc_eabi_linker.h: already included above */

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
