/* The build with 8-byte pointers (PC_PTR8, build_pc.py --pointers 8): copies of the disc's records that hold pointers.
 * A loaded file stays as it is on the disc, with 4-byte offsets; the function that turned them into pointers in place
 * makes a native copy of the record instead, and remembers it under the address the record has in the file. The copies
 * go when that memory is given back or another file is read there. In port/host/native.c. */
#ifndef PC_NATIVE_H
#define PC_NATIVE_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void* pc_native_find(const void* disc);                 /* the copy made from this address, or NULL */
void* pc_native_new(const void* disc, size_t size);     /* a new one, zeroed; takes the place of an older one */
void pc_native_forget(const void* from, size_t size);   /* [from, from + size) gets new contents */
/* count records of a file, disc_size bytes each there and native_size here. layout names the parts in order: "12" is
 * 12 bytes to copy, "p3" three pointers (an offset on the disc: it arrives as that number), "a" the start of a struct
 * inside the record that holds pointers itself (it begins at a multiple of 8). The program stops when
 * the parts don't add up to both sizes. */
void pc_unpack(void* native, size_t native_size, const void* disc, size_t disc_size, const char* layout, int count);
void* pc_native_array(const void* disc, int count, size_t native_size, size_t disc_size, const char* layout);  /* new and unpack */
void* pc_native_get(const void* disc, int count, size_t native_size, size_t disc_size, const char* layout);    /* the same, but only the first time */
#ifdef __cplusplus
}
#endif
#endif
