/* Runtime.PPCEABI.H/NMWException.cpp: 0x800E324C-0x800E38C4. From sabishii-bit's Gauntlet decomp (Runtime.PPCEABI.H/NMWException.cpp), headers flattened as in ExceptionPPC.cpp. */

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
/* ---- from MWCPlusLib.h ---- */
#ifndef MWCPLUSLIB_H
#define MWCPLUSLIB_H

/* types.h: already included above */

#ifdef __cplusplus
extern "C" {
#endif

#define CTORARG_TYPE int
#define CTORARG_PARTIAL (0)
#define CTORARG_COMPLETE (1)

#define CTORCALL_COMPLETE(ctor, objptr) \
    (((void (*)(void*, CTORARG_TYPE))ctor)(objptr, CTORARG_COMPLETE))

#define DTORARG_TYPE int

#define DTORCALL_COMPLETE(dtor, objptr) (((void (*)(void*, DTORARG_TYPE))dtor)(objptr, -1))
#define DTORCALL_PARTIAL(dtor, objptr) (((void (*)(void*, DTORARG_TYPE))dtor)(objptr, 0))

typedef void* ConstructorDestructor;

extern void __construct_array(void* ptr, ConstructorDestructor ctor, ConstructorDestructor dtor,
                              size_t size, size_t n);
extern void __destroy_arr(void* block, ConstructorDestructor* dtor, size_t size, size_t n);
extern void* __construct_new_array(void* block, ConstructorDestructor ctor,
                                   ConstructorDestructor dtor_arg, size_t size, size_t n);
extern void __destroy_new_array(void* block, ConstructorDestructor dtor);

#ifdef __cplusplus
}
#endif

#endif /* MWCPLUSLIB_H */

/* ---- end MWCPlusLib.h ---- */
#define ARRAY_HEADER_SIZE 8

extern "C" {
extern void abort(void);
}

namespace std {

static void dthandler();
static void duhandler();

static terminate_handler thandler = dthandler;
static unexpected_handler uhandler = duhandler;

} // namespace std

extern void __destroy_new_array(void* block, ConstructorDestructor dtor) {
    if (block) {
        if (dtor) {
            size_t i, objects, objectsize;
            char* p;

            objectsize = *(size_t*)((char*)block - ARRAY_HEADER_SIZE);
            objects = ((size_t*)((char*)block - ARRAY_HEADER_SIZE))[1];
            p = (char*)block + (objectsize * objects);

            for (i = 0; i < objects; i++) {
                p -= objectsize;
                DTORCALL_COMPLETE(dtor, p);
            }
        }

        ::operator delete[]((char*)block - ARRAY_HEADER_SIZE);
    }
}

extern void __destroy_arr(void* block, ConstructorDestructor* dtor, size_t size, size_t n) {
    char* p;

    for (p = (char*)block + size * n; n > 0; n--) {
        p -= size;
        DTORCALL_COMPLETE(dtor, p);
    }
}

class __partial_array_destructor {
private:
    void* p;
    size_t size;
    size_t n;
    ConstructorDestructor dtor;

public:
    size_t i;

    __partial_array_destructor(void* array, size_t elementsize, size_t nelements,
                               ConstructorDestructor destructor) {
        p = array;
        size = elementsize;
        n = nelements;
        dtor = destructor;
        i = n;
    }

    ~__partial_array_destructor() {
        char* ptr;

        if (i < n && dtor) {
            for (ptr = (char*)p + size * i; i > 0; i--) {
                ptr -= size;
                DTORCALL_COMPLETE(dtor, ptr);
            }
        }
    }
};

extern void __construct_array(void* ptr, ConstructorDestructor ctor, ConstructorDestructor dtor,
                              size_t size, size_t n) {
    __partial_array_destructor pad(ptr, size, n, dtor);
    char* p;

    for (pad.i = 0, p = (char*)ptr; pad.i < n; pad.i++, p += size) {
        CTORCALL_COMPLETE(ctor, p);
    }
}

extern void* __construct_new_array(void* block, ConstructorDestructor ctor,
                                   ConstructorDestructor dtor, size_t size, size_t n) {
    char* ptr;

    if ((ptr = (char*)block) != 0L) {
        size_t* p = (size_t*)ptr;

        p[0] = size;
        p[1] = n;
        ptr += ARRAY_HEADER_SIZE;

        if (ctor) {
            __partial_array_destructor pad(ptr, size, n, dtor);
            char* p;

            for (pad.i = 0, p = (char*)ptr; pad.i < n; pad.i++, p += size) {
                CTORCALL_COMPLETE(ctor, p);
            }
        }
    }
    return ptr;
}

extern char __throw_catch_compare(const char* throwtype, const char* catchtype,
                                  s32* offset_result) {
    const char *cptr1, *cptr2;

    *offset_result = 0;

    if ((cptr2 = catchtype) == 0) {
        return true;
    }

    cptr1 = throwtype;

    if (*cptr2 == 'P') {
        cptr2++;
        if (*cptr2 == 'C')
            cptr2++;
        if (*cptr2 == 'V')
            cptr2++;
        if (*cptr2 == 'v') {
            if (*cptr1 == 'P' || *cptr1 == '*') {
                return true;
            }
        }
        cptr2 = catchtype;
    }

    switch (*cptr1) {
    case '*':
    case '!':
        if (*cptr1++ != *cptr2++)
            return false;
        for (;;) {
            if (*cptr1 == *cptr2++) {
                if (*cptr1++ == '!') {
                    s32 offset;

                    for (offset = 0; *cptr1 != '!';) {
                        offset = offset * 10 + *cptr1++ - '0';
                    }
                    *offset_result = offset;
                    return true;
                }
            } else {
                while (*cptr1++ != '!') { }
                while (*cptr1++ != '!') { }
                if (*cptr1 == 0)
                    return false;

                cptr2 = catchtype + 1;
            }
        }
        return false;
    }

    while ((*cptr1 == 'P' || *cptr1 == 'R') && *cptr1 == *cptr2) {
        cptr1++;
        cptr2++;

        if (*cptr2 == 'C') {
            if (*cptr1 == 'C')
                cptr1++;
            cptr2++;
        }
        if (*cptr1 == 'C')
            return false;

        if (*cptr2 == 'V') {
            if (*cptr1 == 'V')
                cptr1++;
            cptr2++;
        }
        if (*cptr1 == 'V')
            return false;
    }

    for (; *cptr1 == *cptr2; cptr1++, cptr2++) {
        if (*cptr1 == 0)
            return true;
    }

    return false;
}

namespace std {

extern void unexpected() { uhandler(); }

extern void terminate() { thandler(); }

static void duhandler() { terminate(); }

static void dthandler() { abort(); }

} // namespace std
