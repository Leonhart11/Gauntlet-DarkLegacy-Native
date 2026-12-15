/* MSL/buffer_io.c: 0x800E5A04-0x800E5B04. From sabishii-bit's Gauntlet decomp (MSL/buffer_io.c), names mapped to this project's symbols. */
/* ---- from buffer_io.h ---- */
#ifndef _BUFFER_IO
#define _BUFFER_IO

/* ---- from stdio.h ---- */
#ifndef _STDIO_H_
#define _STDIO_H_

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

enum {
    __align_buffer,
    __dont_align_buffer
};

void __convert_from_newlines(unsigned char* p, size_t* n);
void __convert_to_newlines(unsigned char* p, size_t* n);
void __prep_buffer(FILE*);
int __load_buffer(FILE*, size_t* bytes_loaded, int alignment);
int __flush_buffer(FILE*, size_t* bytes_flushed);

#endif // _BUFFER_IO

/* ---- end buffer_io.h ---- */

#pragma defer_codegen on

void __prep_buffer(FILE* file)
{
    file->buffer_ptr = file->buffer;
    file->buffer_len = file->buffer_size;
    file->buffer_len -= file->position & file->buffer_alignment;
    file->buffer_pos = file->position;
}

int __flush_buffer(FILE* file, size_t* bytes_flushed)
{
    size_t len;
    int res;

    len = file->buffer_ptr - file->buffer;
    if (len != 0) {
        file->buffer_len = len;
        if (file->mode.binary_io) {
            (void) (file->mode.binary_io != 0);
        }
        res = file->write_proc(file->handle, file->buffer, &file->buffer_len,
                               file->idle_proc);
        if (bytes_flushed != NULL) {
            *bytes_flushed = file->buffer_len;
        }
        if (res != 0) {
            return res;
        }
        file->position += file->buffer_len;
    }

    __prep_buffer(file);
    return 0;
}
