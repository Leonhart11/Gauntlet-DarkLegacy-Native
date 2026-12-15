/* MSL/ansi_files.c: .data 0x802384B0-0x80238588 (__files). Data-only: this
 * SDK's ansi_files.c functions (__flush_all, __close_all) are not linked. */

#define __ungetc_buffer_size 2

typedef unsigned short wchar_t;
typedef unsigned long size_t;
typedef unsigned long __file_handle;
typedef unsigned long fpos_t;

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
enum __open_modes {
    __must_exist,
    __create_if_necessary,
    __create_or_truncate,
};
enum __io_states {
    __neutral,
    __writing,
    __reading,
    __rereading,
};

#define _IONBF 0
#define _IOLBF 1
#define _IOFBF 2

typedef struct {
    unsigned int open_mode : 2;
    unsigned int io_mode : 3;
    unsigned int buffer_mode : 2;
    unsigned int file_kind : 3;
    unsigned int file_orientation : 2;
    unsigned int binary_io : 1;
} __file_modes;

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

int __read_console(__file_handle handle, unsigned char* buffer, size_t* count,
                   __idle_proc idle_proc);
int __write_console(__file_handle handle, unsigned char* buffer, size_t* count,
                    __idle_proc idle_proc);
int __close_console(__file_handle handle);

FILE __files[3] = {
    { 0,
      { __must_exist, __read, _IONBF, __console_file, __unoriented, 0 },
      { __neutral, 0, 0, 0 },
      0, 0, { 0, 0 }, { 0, 0 }, 0,
      &__files[0].char_buffer, 1, &__files[0].char_buffer,
      0, 0, 0, 0,
      0, __read_console, __write_console, __close_console, 0 },
    { 0,
      { __must_exist, __write, _IONBF, __console_file, __unoriented, 0 },
      { __neutral, 0, 0, 0 },
      0, 0, { 0, 0 }, { 0, 0 }, 0,
      &__files[1].char_buffer, 1, &__files[1].char_buffer,
      0, 0, 0, 0,
      0, __read_console, __write_console, __close_console, 0 },
    { 0,
      { __must_exist, __write, _IONBF, __console_file, __unoriented, 0 },
      { __neutral, 0, 0, 0 },
      0, 0, { 0, 0 }, { 0, 0 }, 0,
      &__files[2].char_buffer, 1, &__files[2].char_buffer,
      0, 0, 0, 0,
      0, __read_console, __write_console, __close_console, 0 },
};
