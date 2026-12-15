/* MSL/printf.c: 0x800E629C-0x800E7BB4. From sabishii-bit's Gauntlet decomp (MSL/printf.c), names mapped to this project's symbols. */
/* ---- from printf.h ---- */
#ifndef GALE01_323CF0
#define GALE01_323CF0

/* ---- from placeholder.h ---- */
#ifndef PLACEHOLDER_H
#define PLACEHOLDER_H

/* ---- from platform.h ---- */
#ifndef RUNTIME_PLATFORM_H
#define RUNTIME_PLATFORM_H

/* ---- from stdbool.h ---- */
/// @file
/// @todo Assumes @c __PPCGEKKO__.
#ifndef STDBOOL_H
#define STDBOOL_H

/// A signed integer used to contain boolean values
/// @todo Maybe some versions of MetroWerks support @c _Bool?
typedef int bool;

/// #bool true
/// @todo Make this and #false part of an @c enum. Fake usages, such as
/// assigning to a @c u32, will need to be addressed.
#define true 1

/// #bool false
#define false 0

#endif

/* ---- end stdbool.h ---- */
/* ---- from stddef.h ---- */
#ifndef __STDDEF_H__
#define __STDDEF_H__

typedef unsigned short wchar_t;
typedef signed int ssize_t;

/// @deprecated Use #usize_t.
typedef unsigned long size_t;

/// @todo Rename to @c size_t when #size_t is deleted.
typedef unsigned int usize_t;

typedef signed int intptr_t;
typedef unsigned int uintptr_t;

#define offsetof(type, member) ((size_t) &(((type*) 0)->member))

#ifndef NULL
#define NULL 0L
#endif

#endif

/* ---- end stddef.h ---- */
/* ---- from dolphin/types.h ---- */
#ifndef DOLPHIN_TYPES_H
#define DOLPHIN_TYPES_H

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

#endif

/* ---- end dolphin/types.h ---- */

/// The underlying type of an @c enum, used as a placeholder
typedef int enum_t;

/// A @c void callback with no arguments.
typedef void (*Event)(void);

#if defined(__MWERKS__) && defined(__PPCGEKKO__)
#define MWERKS_GEKKO
#endif

#ifndef ATTRIBUTE_ALIGN
#if defined(__MWERKS__) || defined(__GNUC__)
#define ATTRIBUTE_ALIGN(num) __attribute__((aligned(num)))
#elif defined(_MSC_VER)
#define ATTRIBUTE_ALIGN(num)
#else
#error unknown compiler
#endif
#endif

#ifndef SECTION_INIT
#if defined(__MWERKS__) && !defined(M2CTX)
#define SECTION_INIT __declspec(section ".init")
#else
#define SECTION_INIT
#endif
#endif

#ifndef SECTION_CTORS
#if defined(__MWERKS__) && !defined(M2CTX)
#define SECTION_CTORS __declspec(section ".ctors")
#else
#define SECTION_CTORS
#endif
#endif

#ifndef SECTION_DTORS
#if defined(__MWERKS__) && !defined(M2CTX)
#define SECTION_DTORS __declspec(section ".dtors")
#else
#define SECTION_DTORS
#endif
#endif

#ifndef ATTRIBUTE_NORETURN
#if defined(__clang__) || defined(__GNUC__)
#define ATTRIBUTE_NORETURN __attribute__((noreturn))
#else
#define ATTRIBUTE_NORETURN
#endif
#endif

#ifndef ATTRIBUTE_RESTRICT
#if defined(__MWERKS__) && !defined(M2CTX)
#define ATTRIBUTE_RESTRICT __restrict
#else
#define ATTRIBUTE_RESTRICT
#endif
#endif

#ifdef PERMUTER
#define AT_ADDRESS(x) = FIXEDADDR(x)
#elif defined(__MWERKS__) && !defined(M2CTX)
#define AT_ADDRESS(x) : (x)
#else
#define AT_ADDRESS(x)
#endif

#ifdef __PPCGEKKO__
#define qr0 0
#define qr1 1
#define qr2 2
#define qr3 3
#define qr4 4
#define qr5 5
#define qr6 6
#define qr7 7
#endif

#define U8_MAX 0xFF
#define U16_MAX 0xFFFF
#define U32_MAX 0xFFFFFFFF
#define S8_MAX 0x7F
#define S16_MAX 0x7FFF
#define S32_MAX 0x7FFFFFFF
#define F32_MAX 3.4028235e38f

#define SQ(x) ((x) * (x))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))

#ifdef __cplusplus
#ifndef _Static_assert
#define _Static_assert static_assert
#endif
#endif
#ifdef M2CTX
#define STATIC_ASSERT(cond)
#elif defined(__MWERKS__)
#define STATIC_ASSERT(cond)                                                   \
    struct {                                                                  \
        int x[1 - 2 * !(cond)];                                               \
    };
#else
#define STATIC_ASSERT(cond) _Static_assert((cond), "(" #cond ") failed")
#endif

#define RETURN_IF(cond)                                                       \
    do {                                                                      \
        if ((cond)) {                                                         \
            return;                                                           \
        }                                                                     \
    } while (0)

#if defined(__MWERKS__) && !defined(M2CTX)
#define SDATA __declspec(section ".sdata")
#define DATA __declspec(section ".data")
#define WEAK __declspec(weak)
#else
#define SDATA
#define DATA
#define WEAK
#endif

#endif

/* ---- end platform.h ---- */

void OSReport(const char*, ...);
void OSPanic(const char* file, int line, const char* msg, ...);

/// A label in a jump table
typedef void (*jmp_t)(void);

/// A jump table
typedef jmp_t jtbl_t[];

#if defined(__clang__) || defined(__GNUC__)
#define NOT_IMPLEMENTED                                                       \
    OSPanic(__FILE__, __LINE__, "%s is not implemented!", __func__)
#elif M2CTX
#define NOT_IMPLEMENTED
#elif defined(__MWERKS__) && !defined(BUGFIX)
#define NOT_IMPLEMENTED asm { nop }
#else
#define NOT_IMPLEMENTED                                                       \
    OSPanic(__FILE__, __LINE__, "Function is not implemented!")
#endif

#ifndef UNK_T
#ifdef M2CTX
#define UNK_T M2C_UNK
#else
#define UNK_T void*
#endif
#endif

#ifndef UNK_RET
#ifdef M2CTX
#define UNK_RET M2C_UNK
#else
#define UNK_RET void
#endif
#endif

#ifndef UNK_PARAMS
#ifdef M2CTX
#define UNK_PARAMS
#else
#define UNK_PARAMS void
#endif
#endif

#ifndef UNK_SIZE_ARRAY
#if defined(__MWERKS__) && !defined(M2CTX)
#define UNK_SIZE_ARRAY []
#else
#define UNK_SIZE_ARRAY [0]
#endif
#endif

#define U32_TO_F32 4503599627370496.0
#define S32_TO_F32 4503601774854144.0

#ifdef MWERKS_GEKKO
#define ASM asm
#else
#define ASM
#endif

#ifndef UNUSED
#if defined(__clang__) || defined(__GNUC__)
#define UNUSED __attribute__((unused))
#else
#define UNUSED
#endif
#endif

#define PAD_STACK(bytes)                                                      \
    do {                                                                      \
        UNUSED unsigned char _[(bytes)];                                      \
    } while (0)

/// @warning Creates fake @c .rodata entries!
#define FORCE_PAD_STACK(bytes)                                                \
    do {                                                                      \
        UNUSED unsigned char _[(bytes)] = { 0 };                              \
    } while (0)

#define FORCE_PAD_STACK_4                                                     \
    do {                                                                      \
        UNUSED u32 _0 = 0;                                                    \
    } while (0)

#define FORCE_PAD_STACK_8                                                     \
    do {                                                                      \
        UNUSED u64 _0 = 0;                                                    \
    } while (0)

#define FORCE_PAD_STACK_16                                                    \
    do {                                                                      \
        UNUSED u64 _0 = 0, _1 = 0;                                            \
    } while (0)

#define FORCE_PAD_STACK_32                                                    \
    do {                                                                      \
        UNUSED u64 _0 = 0, _1 = 0, _2 = 0, _3 = 0;                            \
    } while (0)
#endif

/* ---- end placeholder.h ---- */

/* ---- from stdarg.h ---- */
#ifndef _STDARG_H_
#define _STDARG_H_

typedef struct {
    char gpr;
    char fpr;
    char reserved[2];
    char* input_arg_area;
    char* reg_save_area;
} __va_list[1];
typedef __va_list va_list;

extern void __builtin_va_info(void*);

void* __va_arg(va_list v_list, unsigned char type);

#ifndef __MWERKS__
#define _var_arg_typeof(e) 0
#endif

#define va_start(ap, fmt) ((void) fmt, __builtin_va_info(&ap))
#define va_arg(ap, t) (*((t*) __va_arg(ap, _var_arg_typeof(t))))
#define va_end(ap) (void) 0

#endif

/* ---- end stdarg.h ---- */

/* 323CF4 */ int sprintf(char* s, const char* format, ...);
/* 323DC8 */ int vsnprintf(char* s, size_t n, const char* format, va_list);
/* 323DC8 */ int vsprintf(char* s, const char* format, va_list arg);
/* 323E38 */ int vprintf(const char* format, va_list arg);
/* 323EB4 */ int printf(const char*, ...);

#endif

/* ---- end printf.h ---- */

/* ---- from ansi_fp.h ---- */
#ifndef _ANSI_FP
#define _ANSI_FP

#define SIGDIGLEN 36

typedef struct decimal {
    char sign;
    char unk1;
    short exp;
    struct {
        unsigned char length;
        unsigned char text[36];
        unsigned char unk41;
    } sig;
} decimal;

typedef struct decform {
    char style;
    char unk1;
    short digits;
} decform;

void __num2dec(const decform* f, double x, decimal* d);

#endif

/* ---- end ansi_fp.h ---- */
/* ---- from ctype.h ---- */
#ifndef MSL_CTYPE_H
#define MSL_CTYPE_H

extern const unsigned char __ctype_map[];
extern const unsigned char __lower_map[];
extern const unsigned char __upper_map[];

#define EOF -1L
#define __control_char 0x01
#define __motion_char 0x02
#define __space_char 0x04
#define __punctuation 0x08
#define __digit 0x10
#define __hex_digit 0x20
#define __lower_case 0x40
#define __upper_case 0x80

#define __letter (__lower_case | __upper_case)
#define __alphanumeric (__letter | __digit)
#define __graphic (__alphanumeric | __punctuation)
#define __printable (__graphic | __space_char)
#define __whitespace (__motion_char | __space_char)
#define __control (__motion_char | __control_char)
#define __zero_fill(c) ((int) (unsigned char) (c))

inline int isalpha(int c)
{
    return (int) (__ctype_map[(unsigned char) c] & __letter);
}
inline int isdigit(int c)
{
    return (int) (__ctype_map[(unsigned char) c] & __digit);
}
inline int isspace(int c)
{
    return (int) (__ctype_map[(unsigned char) c] & __whitespace);
}
inline int isupper(int c)
{
    return (int) (__ctype_map[(unsigned char) c] & __upper_case);
}
inline int isxdigit(int c)
{
    return (int) (__ctype_map[(unsigned char) c] & __hex_digit);
}

int toupper(int c);
int tolower(int c);

#endif

/* ---- end ctype.h ---- */
/* ---- from limits.h ---- */
#ifndef _STD_LIMITS_H
#define _STD_LIMITS_H

#ifdef __cplusplus
extern "C" {
#endif

#define CHAR_BIT 8

#define SCHAR_MIN (-0x7F - 1)
#define SCHAR_MAX 0x7F
#define UCHAR_MAX 0xFF

#define CHAR_MIN 0
#define CHAR_MAX SCHAR_MAX

#define SHRT_MIN (-0x7FFF - 1)
#define SHRT_MAX 0x7FFF
#define USHRT_MAX 0xFFFF

#define INT_MIN (-0x7FFFFFFF - 1)
#define INT_MAX 0x7FFFFFFF
#define UINT_MAX 0xFFFFFFFF

#define LONG_MIN (-0x7FFFFFFFL - 1)
#define LONG_MAX 0x7FFFFFFFL
#define ULONG_MAX 0xFFFFFFFFUL

#define LLONG_MIN (-0x7FFFFFFFFFFFFFFFLL - 1)
#define LLONG_MAX 0x7FFFFFFFFFFFFFFFLL
#define ULLONG_MAX 0xFFFFFFFFFFFFFFFFULL

#ifdef __cplusplus
}

namespace std {
    template <typename T> class numeric_limits {
    public:
        inline static T min();
        inline static T max();
    };

    template <> class numeric_limits<char> {
    public:
        inline static char min()
        {
            return -0x80;
        }
        inline static char max()
        {
            return 0x7F;
        }
    };

    template <> class numeric_limits<short> {
    public:
        inline static short min()
        {
            return -0x8000;
        }
        inline static short max()
        {
            return 0x7FFF;
        }
    };

    template <> class numeric_limits<int> {
    public:
        inline static int min()
        {
            return -0x80000000;
        }
        inline static int max()
        {
            return 0x7FFFFFFF;
        }
    };

    template <> class numeric_limits<long> {
    public:
        inline static long min()
        {
            return -0x80000000;
        }
        inline static long max()
        {
            return 0x7FFFFFFF;
        }
    };

    template <> class numeric_limits<unsigned char> {
    public:
        inline static unsigned char min()
        {
            return 0x0;
        }
        inline static unsigned char max()
        {
            return 0xFF;
        }
    };

    template <> class numeric_limits<unsigned short> {
    public:
        inline static unsigned short min()
        {
            return 0x0;
        }
        inline static unsigned short max()
        {
            return 0xFFFF;
        }
    };

    template <> class numeric_limits<unsigned int> {
    public:
        inline static unsigned int min()
        {
            return 0x0;
        }
        inline static unsigned int max()
        {
            return 0xFFFFFFFF;
        }
    };

    template <> class numeric_limits<unsigned long> {
    public:
        inline static unsigned long min()
        {
            return 0x0;
        }
        inline static unsigned long max()
        {
            return 0xFFFFFFFF;
        }
    };

} // namespace std
#endif
#endif

/* ---- end limits.h ---- */
/* stdarg.h: already included above */
/* ---- from stdio.h ---- */
#ifndef _STDIO_H_
#define _STDIO_H_

/* stdarg.h: already included above */
/* stddef.h: already included above */

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

#define __ungetc_buffer_size 2

typedef unsigned long __file_handle;
typedef unsigned long fpos_t;

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtypedef-redefinition"
typedef unsigned short wchar_t;
#pragma clang diagnostic pop

enum __io_modes {
    __read = 1,
    __write = 2,
    __read_write = 3,
    __append = 4,
};
enum __file_kinds {
    __closed_file,
    __disk_file,
    __console_file,
    __unavailable_file,
};
enum __file_orientation {
    __unoriented,
    __char_oriented,
    __wide_oriented,
};

enum __io_results {
    __no_io_error,
    __io_error,
    __io_EOF,
};

typedef struct {
    unsigned int open_mode : 2;
    unsigned int io_mode : 3;
    unsigned int buffer_mode : 2;
    unsigned int file_kind : 3;
    unsigned int file_orientation : 2;
    unsigned int binary_io : 1;
} __file_modes;

enum __io_states {
    __neutral,
    __writing,
    __reading,
    __rereading,
};

typedef struct {
    unsigned int io_state : 3;
    unsigned int free_buffer : 1;
    unsigned char eof;
    unsigned char error;
} __file_state;

typedef void (*__idle_proc)(void);
typedef int (*__pos_proc)(__file_handle file, fpos_t* position, int mode,
                          __idle_proc idle_proc);
typedef int (*__io_proc)(__file_handle file, unsigned char* buff,
                         size_t* count, __idle_proc idle_proc);
typedef int (*__close_proc)(__file_handle file);

typedef struct _IO_FILE {
    __file_handle handle;
    __file_modes mode;
    __file_state state;
    unsigned char char_buffer;
    unsigned char char_buffer_overflow;
    unsigned char ungetc_buffer[__ungetc_buffer_size];
    wchar_t ungetwc_buffer[__ungetc_buffer_size];
    unsigned long position;
    unsigned char* buffer;
    unsigned long buffer_size;
    unsigned char* buffer_ptr;
    unsigned long buffer_len;
    unsigned long buffer_alignment;
    unsigned long saved_buffer_len;
    unsigned long buffer_pos;
    __pos_proc position_proc;
    __io_proc read_proc;
    __io_proc write_proc;
    __close_proc close_proc;
    __idle_proc idle_proc;
} FILE;

typedef struct {
    char* CharStr;
    size_t MaxCharCount;
    size_t CharsWritten;
} __OutStrCtrl;

typedef struct {
    char* NextChar;
    int NullCharDetected;
} __InStrCtrl;

#define EOF -1L

enum __ReadProcActions {
    __GetAChar,
    __UngetAChar,
    __TestForError,
};

int __StringRead(void* str, int ch, int behavior);

#define _IONBF 0
#define _IOLBF 1
#define _IOFBF 2

extern FILE __files[3];

#define stdin (&__files[0])
#define stdout (&__files[1])
#define stderr (&__files[2])

int sprintf(char* s, const char* format, ...);
int vprintf(const char* format, va_list arg);
int vsprintf(char* s, const char* format, va_list arg);

size_t fwrite(const void*, size_t memb_size, size_t num_memb, FILE*);

#endif // _STDIO

/* ---- end stdio.h ---- */
/* ---- from stdlib.h ---- */
#ifndef _STDLIB_H_
#define _STDLIB_H_

/* stddef.h: already included above */
/* ---- from wchar.h ---- */
#ifndef _WCHAR_H_
#define _WCHAR_H_

/* stdio.h: already included above */

int fwide(FILE* stream, int mode);

#endif

/* ---- end wchar.h ---- */

#define RAND_MAX 32767

void srand(unsigned int seed);
int rand(void);
void exit(int status);
size_t wcstombs(char* dest, const wchar_t* src, size_t max);
int atoi(const char* str);

typedef int (*_compare_function)(const void*, const void*);
void qsort(void*, size_t, size_t, _compare_function);

#endif

/* ---- end stdlib.h ---- */
/* ---- from string.h ---- */
#ifndef _STRING_H_
#define _STRING_H_

/* stddef.h: already included above */

char* strcpy(char* dst, const char* src);
char* strncpy(char* dst, const char* src, size_t num);
char* strcat(char* dest, const char* src);
size_t strlen(const char* s);
int strcmp(const char* s1, const char* s2);
int strncmp(const char* s1, const char* s2, size_t n);
char* strchr(const char* str, int chr);

void* memchr(const void* p, int val, size_t n);
int memcmp(const void* p1, const void* p2, size_t n);
void* memset(void* dst, int val, size_t n);
void* memcpy(void* dst, const void* src, size_t n);
void* memmove(void* dst, const void* src, size_t n);

#endif

/* ---- end string.h ---- */
/* wchar.h: already included above */

#pragma defer_codegen on

enum justification_options {
    left_justification,
    right_justification,
    zero_fill
};

enum sign_options {
    only_minus,
    sign_always,
    space_holder
};

enum argument_options {
    normal_argument,
    char_argument,
    short_argument,
    long_argument,
    long_long_argument,
    long_double_argument,
    wchar_argument
};

typedef struct {
    unsigned char justification_options;
    unsigned char sign_options;
    unsigned char precision_specified;
    unsigned char alternate_form;
    unsigned char argument_options;
    unsigned char conversion_char;
    int field_width;
    int precision;
} print_format;

static const char* parse_format(const char* format_string, va_list* arg,
                                print_format* format)
{
    print_format f;
    const char* s = format_string;
    int c;
    int flag_found;
    f.justification_options = right_justification;
    f.sign_options = only_minus;
    f.precision_specified = 0;
    f.alternate_form = 0;
    f.argument_options = normal_argument;
    f.field_width = 0;
    f.precision = 0;

    if ((c = *++s) == '%') {
        f.conversion_char = c;
        *format = f;
        return ((const char*) s + 1);
    }

    for (;;) {
        flag_found = 1;

        switch (c) {
        case '-':
            f.justification_options = left_justification;
            break;
        case '+':
            f.sign_options = sign_always;
            break;
        case ' ':
            if (f.sign_options != sign_always) {
                f.sign_options = space_holder;
            }
            break;
        case '#':
            f.alternate_form = 1;
            break;
        case '0':
            if (f.justification_options != left_justification) {
                f.justification_options = zero_fill;
            }
            break;
        default:
            flag_found = 0;
            break;
        }

        if (flag_found) {
            c = *++s;
        } else {
            break;
        }
    }

    if (c == '*') {
        if ((f.field_width = va_arg(*arg, int)) < 0) {
            f.justification_options = left_justification;
            f.field_width = -f.field_width;
        }

        c = *++s;
    } else {
        while (isdigit(c)) {
            f.field_width = (f.field_width * 10) + (c - '0');
            c = *++s;
        }
    }

    if (f.field_width > 509) {
        f.conversion_char = 0xFF;
        *format = f;
        return ((const char*) s + 1);
    }

    if (c == '.') {
        f.precision_specified = 1;

        if ((c = *++s) == '*') {
            if ((f.precision = va_arg(*arg, int)) < 0) {
                f.precision_specified = 0;
            }

            c = *++s;
        } else {
            while (isdigit(c)) {
                f.precision = (f.precision * 10) + (c - '0');
                c = *++s;
            }
        }
    }

    flag_found = 1;

    switch (c) {
    case 'h':
        f.argument_options = short_argument;

        if (s[1] == 'h') {
            f.argument_options = char_argument;
            c = *++s;
        }

        break;

    case 'l':
        f.argument_options = long_argument;

        if (s[1] == 'l') {
            f.argument_options = long_long_argument;
            c = *++s;
        }

        break;

    case 'L':
        f.argument_options = long_double_argument;
        break;
    default:
        flag_found = 0;
        break;
    }

    if (flag_found) {
        c = *++s;
    }

    f.conversion_char = c;

    switch (c) {
    case 'd':
    case 'i':
    case 'u':
    case 'o':
    case 'x':
    case 'X':
        if (f.argument_options == long_double_argument) {
            f.conversion_char = 0xFF;
            break;
        }

        if (!f.precision_specified) {
            f.precision = 1;
        } else if (f.justification_options == zero_fill) {
            f.justification_options = right_justification;
        }
        break;

    case 'f':
        if (f.argument_options == short_argument ||
            f.argument_options == long_long_argument)
        {
            f.conversion_char = 0xFF;
            break;
        }

        if (!f.precision_specified) {
            f.precision = 6;
        }
        break;

    case 'g':
    case 'G':
        if (!f.precision) {
            f.precision = 1;
        }

    case 'e':
    case 'E':
        if (f.argument_options == short_argument ||
            f.argument_options == long_long_argument ||
            f.argument_options == char_argument)
        {
            f.conversion_char = 0xFF;
            break;
        }

        if (!f.precision_specified) {
            f.precision = 6;
        }
        break;

    case 'p':
        f.conversion_char = 'x';
        f.alternate_form = 1;
        f.argument_options = long_argument;
        f.precision = 8;
        break;

    case 'c':
        if (f.argument_options == long_argument) {
            f.argument_options = wchar_argument;
        } else {
            if (f.precision_specified || f.argument_options != normal_argument)
            {
                f.conversion_char = 0xFF;
            }
        }

        break;

    case 's':
        if (f.argument_options == long_argument) {
            f.argument_options = wchar_argument;
        } else {
            if (f.argument_options != normal_argument) {
                f.conversion_char = 0xFF;
            }
        }

        break;

    case 'n':
        if (f.argument_options == long_double_argument) {
            f.conversion_char = 0xFF;
        }

        break;

    default:
        f.conversion_char = 0xFF;
        break;
    }

    *format = f;
    return ((const char*) s + 1);
}

static char* long2str(signed long num, char* buff, print_format* format)
{
    unsigned long unsigned_num, base;
    char* p;
    int n, digits;
    int minus = 0;
    unsigned_num = num;
    minus = 0;

    p = buff;
    *--p = 0;
    digits = 0;

    if (!num && !format->precision &&
        !(format->alternate_form && format->conversion_char == 'o'))
    {
        return p;
    }

    switch (format->conversion_char) {
    case 'd':
    case 'i':
        base = 10;

        if (num < 0) {
            unsigned_num = -unsigned_num;
            minus = 1;
        }
        break;

    case 'o':
        base = 8;
        format->sign_options = only_minus;
        break;

    case 'u':
        base = 10;
        format->sign_options = only_minus;
        break;

    case 'x':
    case 'X':
        base = 16;
        format->sign_options = only_minus;
        break;
    }

    do {
        n = unsigned_num % base;
        unsigned_num /= base;

        if (n < 10) {
            n += '0';
        } else {
            n -= 10;

            if (format->conversion_char == 'x') {
                n += 'a';
            } else {
                n += 'A';
            }
        }

        *--p = n;
        ++digits;
    } while (unsigned_num != 0);

    if (base == 8 && format->alternate_form && *p != '0') {
        *--p = '0';
        ++digits;
    }

    if (format->justification_options == zero_fill) {
        format->precision = format->field_width;

        if (minus || format->sign_options != only_minus) {
            --format->precision;
        }

        if (base == 16 && format->alternate_form) {
            format->precision -= 2;
        }
    }

    if (buff - p + format->precision > 509) {
        return (0);
    }

    while (digits < format->precision) {
        *--p = '0';
        ++digits;
    }

    if (base == 16 && format->alternate_form) {
        *--p = format->conversion_char;
        *--p = '0';
    }

    if (minus) {
        *--p = '-';
    } else if (format->sign_options == sign_always) {
        *--p = '+';
    } else if (format->sign_options == space_holder) {
        *--p = ' ';
    }

    return p;
}

static char* longlong2str(signed long long num, char* pBuf,
                          print_format* format)
{
    unsigned long long unsigned_num, base;
    char* p;
    int n, digits;
    int minus = 0;
    unsigned_num = num;
    minus = 0;
    p = pBuf;
    *--p = 0;
    digits = 0;

    if (!num && !format->precision &&
        !(format->alternate_form && format->conversion_char == 'o'))
    {
        return p;
    }

    switch (format->conversion_char) {
    case 'd':
    case 'i':
        base = 10;

        if (num < 0) {
            unsigned_num = -unsigned_num;
            minus = 1;
        }
        break;
    case 'o':
        base = 8;
        format->sign_options = only_minus;
        break;
    case 'u':
        base = 10;
        format->sign_options = only_minus;
        break;
    case 'x':
    case 'X':
        base = 16;
        format->sign_options = only_minus;
        break;
    }

    do {
        n = unsigned_num % base;
        unsigned_num /= base;

        if (n < 10) {
            n += '0';
        } else {
            n -= 10;
            if (format->conversion_char == 'x') {
                n += 'a';
            } else {
                n += 'A';
            }
        }

        *--p = n;
        ++digits;
    } while (unsigned_num != 0);

    if (base == 8 && format->alternate_form && *p != '0') {
        *--p = '0';
        ++digits;
    }

    if (format->justification_options == zero_fill) {
        format->precision = format->field_width;

        if (minus || format->sign_options != only_minus) {
            --format->precision;
        }

        if (base == 16 && format->alternate_form) {
            format->precision -= 2;
        }
    }

    if (pBuf - p + format->precision > 509) {
        return 0;
    }

    while (digits < format->precision) {
        *--p = '0';
        ++digits;
    }

    if (base == 16 && format->alternate_form) {
        *--p = format->conversion_char;
        *--p = '0';
    }

    if (minus) {
        *--p = '-';
    } else if (format->sign_options == sign_always) {
        *--p = '+';
    } else if (format->sign_options == space_holder) {
        *--p = ' ';
    }

    return p;
}

static void round_decimal(decimal* dec, int new_length)
{
    char c;
    char* p;
    int carry;

    if (new_length < 0) {
    return_zero:
        dec->sign = 0;
        dec->exp = 0;
        dec->sig.length = 1;
        *dec->sig.text = '0';
        return;
    }

    if (new_length >= dec->sig.length) {
        return;
    }

    p = (char*) dec->sig.text + new_length + 1;
    c = *--p - '0';

    if (c == 5) {
        char* q = &((char*) dec->sig.text)[dec->sig.length];

        while (--q > p && *q == '0')
            ;
        carry = (q == p) ? p[-1] & 1 : 1;
    } else {
        carry = (c > 5);
    }

    while (new_length != 0) {
        c = *--p - '0' + carry;

        if ((carry = (c > 9)) != 0 || c == 0) {
            --new_length;
        } else {
            *p = c + '0';
            break;
        }
    }

    if (carry != 0) {
        dec->exp += 1;
        dec->sig.length = 1;
        *dec->sig.text = '1';
        return;
    } else if (new_length == 0) {
        goto return_zero;
    }

    dec->sig.length = new_length;
}

static char* float2str(va_list arg, char* buff, print_format* format,
                       int unused)
{
    decimal dec;
    decform form;
    char* p;
    char* q;
    int n, digits, sign;
    int int_digits, frac_digits;
    double num;

    if (format->argument_options == long_double_argument) {
        num = va_arg(arg, long double);
    } else {
        num = va_arg(arg, double);
    }

    if (format->precision > 509) {
        return 0;
    }

    form.style = 0;
    form.digits = 0x20;
    __num2dec(&form, num, &dec);
    p = (char*) dec.sig.text + dec.sig.length;

    while (dec.sig.length > 1 && *--p == '0') {
        --dec.sig.length;
        ++dec.exp;
    }

    switch (*dec.sig.text) {
    case '0':
        dec.exp = 0;
        break;
    case 'I':
        if (num < 0) {
            p = buff - 5;
            strcpy(p, "-Inf");
        } else {
            p = buff - 4;
            strcpy(p, "Inf");
        }

        return p;

    case 'N':
        p = buff - 4;
        strcpy(p, "NaN");

        return p;
    }

    dec.exp += dec.sig.length - 1;
    p = buff;
    *--p = 0;

    switch (format->conversion_char) {
    case 'g':
    case 'G':

        if (dec.sig.length > format->precision) {
            round_decimal(&dec, format->precision);
        }

        if (dec.exp < -4 || dec.exp >= format->precision) {
            if (format->alternate_form) {
                --format->precision;
            } else {
                format->precision = dec.sig.length - 1;
            }

            if (format->conversion_char == 'g') {
                format->conversion_char = 'e';
            } else {
                format->conversion_char = 'E';
            }

            goto e_format;
        }

        if (format->alternate_form) {
            format->precision -= dec.exp + 1;
        } else {
            if ((format->precision = dec.sig.length - (dec.exp + 1)) < 0) {
                format->precision = 0;
            }
        }

        goto f_format;

    case 'e':
    case 'E':
    e_format:

        if (dec.sig.length > format->precision + 1) {
            round_decimal(&dec, format->precision + 1);
        }

        n = dec.exp;
        sign = '+';

        if (n < 0) {
            n = -n;
            sign = '-';
        }

        for (digits = 0; n || digits < 2; ++digits) {
            *--p = n % 10 + '0';
            n /= 10;
        }

        *--p = sign;
        *--p = format->conversion_char;

        if (buff - p + format->precision > 509) {
            return 0;
        }

        if (dec.sig.length < format->precision + 1) {
            for (n = format->precision + 1 - dec.sig.length + 1; --n;) {
                *--p = '0';
            }
        }

        for (n = dec.sig.length, q = (char*) dec.sig.text + dec.sig.length;
             --n;)
        {
            *--p = *--q;
        }

        if (format->precision || format->alternate_form) {
            *--p = '.';
        }

        *--p = *dec.sig.text;

        if (dec.sign) {
            *--p = '-';
        } else if (format->sign_options == sign_always) {
            *--p = '+';
        } else if (format->sign_options == space_holder) {
            *--p = ' ';
        }

        break;

    case 'f':
    f_format:

        if ((frac_digits = -dec.exp + dec.sig.length - 1) < 0) {
            frac_digits = 0;
        }

        if (frac_digits > format->precision) {
            round_decimal(&dec,
                          dec.sig.length - (frac_digits - format->precision));

            if ((frac_digits = -dec.exp + dec.sig.length - 1) < 0) {
                frac_digits = 0;
            }
        }

        if ((int_digits = dec.exp + 1) < 0) {
            int_digits = 0;
        }

        if (int_digits + frac_digits > 509) {
            return 0;
        }

        q = (char*) dec.sig.text + dec.sig.length;

        for (digits = 0; digits < (format->precision - frac_digits); ++digits)
        {
            *--p = '0';
        }

        for (digits = 0; digits < frac_digits && digits < dec.sig.length;
             ++digits)
        {
            *--p = *--q;
        }

        for (; digits < frac_digits; ++digits) {
            *--p = '0';
        }

        if (format->precision || format->alternate_form) {
            *--p = '.';
        }

        if (int_digits) {
            for (digits = 0; digits < int_digits - dec.sig.length; ++digits) {
                *--p = '0';
            }

            for (; digits < int_digits; ++digits) {
                *--p = *--q;
            }
        } else {
            *--p = '0';
        }

        if (dec.sign) {
            *--p = '-';
        } else if (format->sign_options == sign_always) {
            *--p = '+';
        } else if (format->sign_options == space_holder) {
            *--p = ' ';
        }

        break;
    }

    return p;
}

static int __pformatter(void* (*WriteProc)(void*, const char*, size_t),
                        void* WriteProcArg, const char* format_str,
                        va_list arg)
{
    int num_chars, chars_written, field_width;
    const char* format_ptr;
    const char* curr_format;
    print_format format;
    signed long long_num;
    signed long long long_long_num;
    char buff[512];
    char* buff_ptr;
    char* string_end;
    char fill_char = ' ';

    format_ptr = format_str;
    chars_written = 0;

    while (*format_ptr) {
        if (!(curr_format = strchr(format_ptr, '%'))) {
            num_chars = strlen(format_ptr);
            chars_written += num_chars;

            if (num_chars &&
                !(*WriteProc)(WriteProcArg, format_ptr, num_chars))
            {
                return -1;
            }

            break;
        }

        num_chars = curr_format - format_ptr;
        chars_written += num_chars;

        if (num_chars && !(*WriteProc)(WriteProcArg, format_ptr, num_chars)) {
            return -1;
        }

        format_ptr = curr_format;
        format_ptr = parse_format(format_ptr, (va_list*) arg, &format);

        switch (format.conversion_char) {
        case 'd':
        case 'i':
            if (format.argument_options == long_argument) {
                long_num = va_arg(arg, signed long);
            } else if (format.argument_options == long_long_argument) {
                long_long_num = va_arg(arg, signed long long);
            } else {
                long_num = va_arg(arg, int);
            }

            if (format.argument_options == short_argument) {
                long_num = (signed short) long_num;
            }

            if (format.argument_options == char_argument) {
                long_num = (signed char) long_num;
            }

            if (format.argument_options == long_long_argument) {
                if (!(buff_ptr =
                          longlong2str(long_long_num, buff + 512, &format)))
                {
                    goto conversion_error;
                }
            } else {
                if (!(buff_ptr = long2str(long_num, buff + 512, &format))) {
                    goto conversion_error;
                }
            }

            num_chars = buff + 512 - 1 - buff_ptr;
            break;

        case 'o':
        case 'u':
        case 'x':
        case 'X':
            if (format.argument_options == long_argument) {
                long_num = va_arg(arg, unsigned long);
            } else if (format.argument_options == long_long_argument) {
                long_long_num = va_arg(arg, signed long long);
            } else {
                long_num = va_arg(arg, unsigned int);
            }

            if (format.argument_options == short_argument) {
                long_num = (unsigned short) long_num;
            }

            if (format.argument_options == char_argument) {
                long_num = (unsigned char) long_num;
            }

            if (format.argument_options == long_long_argument) {
                if (!(buff_ptr =
                          longlong2str(long_long_num, buff + 512, &format)))
                {
                    goto conversion_error;
                }
            } else {
                if (!(buff_ptr = long2str(long_num, buff + 512, &format))) {
                    goto conversion_error;
                }
            }

            num_chars = buff + 512 - 1 - buff_ptr;
            break;

        case 'f':
        case 'e':
        case 'E':
        case 'g':
        case 'G':
            if (!(buff_ptr = float2str(arg, buff + 512, &format, 0))) {
                goto conversion_error;
            }

            num_chars = buff + 512 - 1 - buff_ptr;
            break;

        case 's':
            if (format.argument_options == wchar_argument) {
                wchar_t* wcs_ptr = va_arg(arg, wchar_t*);

                if (wcs_ptr == NULL) {
                    wcs_ptr = (wchar_t*) L"";
                }

                if ((num_chars = wcstombs(buff, wcs_ptr, sizeof(buff))) < 0) {
                    goto conversion_error;
                }

                buff_ptr = &buff[0];
            } else {
                buff_ptr = va_arg(arg, char*);
            }

            if (buff_ptr == NULL) {
                buff_ptr = "";
            }

            if (format.alternate_form) {
                num_chars = (unsigned char) *buff_ptr++;

                if (format.precision_specified && num_chars > format.precision)
                {
                    num_chars = format.precision;
                }
            } else if (format.precision_specified) {
                num_chars = format.precision;

                if ((string_end = (char*) memchr((unsigned char*) buff_ptr, 0,
                                                 num_chars)) != 0)
                {
                    num_chars = string_end - buff_ptr;
                }
            } else {
                num_chars = strlen(buff_ptr);
            }

            break;

        case 'n':
            buff_ptr = va_arg(arg, char*);

            switch (format.argument_options) {
            case normal_argument:
                *(int*) buff_ptr = chars_written;
                break;
            case short_argument:
                *(signed short*) buff_ptr = chars_written;
                break;
            case long_argument:
                *(signed long*) buff_ptr = chars_written;
                break;
            case long_long_argument:
                *(signed long long*) buff_ptr = chars_written;
                break;
            }

            continue;

        case 'c':
            buff_ptr = buff;
            *buff_ptr = va_arg(arg, int);
            num_chars = 1;
            break;

        case '%':
            buff_ptr = buff;
            *buff_ptr = '%';
            num_chars = 1;
            break;

        case 0xFF:
        default:
        conversion_error:
            num_chars = strlen(curr_format);
            chars_written += num_chars;

            if (num_chars &&
                !(*WriteProc)(WriteProcArg, curr_format, num_chars))
            {
                return -1;
            }

            return chars_written;
            break;
        }

        field_width = num_chars;

        if (format.justification_options != left_justification) {
            fill_char =
                (format.justification_options == zero_fill) ? '0' : ' ';

            if (((*buff_ptr == '+') || (*buff_ptr == '-')) &&
                (fill_char == '0'))
            {
                if ((*WriteProc)(WriteProcArg, buff_ptr, 1) == 0) {
                    return -1;
                }

                ++buff_ptr;
                num_chars--;
            }

            while (field_width < format.field_width) {
                if ((*WriteProc)(WriteProcArg, &fill_char, 1) == 0) {
                    return -1;
                }

                ++field_width;
            }
        }

        if (num_chars && !(*WriteProc)(WriteProcArg, buff_ptr, num_chars)) {
            return -1;
        }

        if (format.justification_options == left_justification) {
            while (field_width < format.field_width) {
                char blank = ' ';

                if ((*WriteProc)(WriteProcArg, &blank, 1) == 0) {
                    return -1;
                }

                ++field_width;
            }
        }

        chars_written += field_width;
    }

    return chars_written;
}

static void* __FileWrite(void* pFile, const char* pBuffer, size_t char_num)
{
    return (fwrite(pBuffer, 1, char_num, (FILE*) pFile) == char_num ? pFile
                                                                    : 0);
}


int printf(const char* format, ...)
{
    int res;

    if (fwide(stdout, -1) >= 0) {
        return -1;
    }

    {
        va_list args;
        va_start(args, format);
        res = __pformatter(&__FileWrite, (void*) stdout, format, args);
    }

    return res;
}

int vprintf(const char* format, va_list arg)
{
    if (fwide(stdout, -1) >= 0) {
        return -1;
    }

    return __pformatter(&__FileWrite, stdout, format, arg);
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wsign-compare"
#pragma clang diagnostic pop


