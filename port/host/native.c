/* Native copies of the disc's records for the build with 8-byte pointers: port/include/pc_native.h says what for. */
#include "types.h"
#include "host.h"
#ifdef PC_PTR8
#include <stdlib.h>
#include <string.h>

typedef struct { const unsigned char* disc; void* native; size_t size; } Copy;
static Copy* s_copies;      /* in no order */
static int s_num, s_max;

/* Copies that went are kept a while: the game now and then still looks at something it has just let go, and on the
 * GameCube that was harmless. */
#define KEEP_BYTES (64u << 20)
static struct { void* p; size_t size; } s_old[4096];
static unsigned s_old_in, s_old_out;
static size_t s_old_bytes;

static void let_go(void* p, size_t size) {
    while (s_old_in - s_old_out == 4096 || (s_old_out != s_old_in && s_old_bytes > KEEP_BYTES)) {
        s_old_bytes -= s_old[s_old_out % 4096].size;
        free(s_old[s_old_out++ % 4096].p);
    }
    s_old[s_old_in % 4096].p = p;
    s_old[s_old_in++ % 4096].size = size;
    s_old_bytes += size;
}

void* pc_native_find(const void* disc) {
    int i;
    for (i = 0; i < s_num; i++)
        if (s_copies[i].disc == disc) return s_copies[i].native;
    return NULL;
}

void* pc_native_new(const void* disc, size_t size) {
    int i;
    void* p = calloc(1, size + 64);     /* + 64: some loops of the game read one record past the end */
    if (!p) host_fatal("Out of memory (%u KB for the game's data).", (unsigned)(size >> 10));
    for (i = 0; i < s_num && s_copies[i].disc != disc; i++) {}
    if (i < s_num) let_go(s_copies[i].native, s_copies[i].size);
    else if (s_num++ == s_max) {
        s_max = s_max ? s_max * 2 : 256;
        s_copies = (Copy*)realloc(s_copies, s_max * sizeof *s_copies);
        if (!s_copies) host_fatal("Out of memory (the list of the game's data).");
    }
    s_copies[i].disc = (const unsigned char*)disc;
    s_copies[i].native = p;
    s_copies[i].size = size;
    return p;
}

void pc_native_forget(const void* from, size_t size) {
    const unsigned char* a = (const unsigned char*)from;
    int i;
    for (i = 0; i < s_num;) {
        if (s_copies[i].disc < a || (size_t)(s_copies[i].disc - a) >= size) { i++; continue; }
        let_go(s_copies[i].native, s_copies[i].size);
        s_copies[i] = s_copies[--s_num];
    }
}

void pc_unpack(void* native, size_t native_size, const void* disc, size_t disc_size, const char* layout, int count) {
    int i;
    for (i = 0; i < count; i++) {
        const unsigned char* src = (const unsigned char*)disc + i * disc_size;
        unsigned char* dst = (unsigned char*)native + i * native_size;
        size_t from = 0, to = 0;
        const char* s = layout;
        while (*s) {
            char* end;
            if (*s == 'a') {
                to = (to + 7) & ~(size_t)7;
                s += s[1] == ' ' ? 2 : 1;
                continue;
            }
            int pointers = *s == 'p';
            size_t n = strtoul(s + pointers, &end, 0);
            if (end == s + pointers) host_fatal("Bad layout \"%s\".", layout);
            s = *end == ' ' ? end + 1 : end;
            if (!pointers) {
                memcpy(dst + to, src + from, n);
                from += n;
                to += n;
                continue;
            }
            to = (to + sizeof(void*) - 1) & ~(sizeof(void*) - 1);
            for (; n; n--, from += 4, to += sizeof(void*)) {
                u32 offset;
                memcpy(&offset, src + from, 4);
                *(uptr*)(dst + to) = offset;
            }
        }
        to = (to + sizeof(void*) - 1) & ~(sizeof(void*) - 1);
        if (from != disc_size || to != native_size)
            host_fatal("Layout \"%s\" is %u and %u bytes, not %u and %u.", layout, (unsigned)from, (unsigned)to, (unsigned)disc_size, (unsigned)native_size);
    }
}

void* pc_native_array(const void* disc, int count, size_t native_size, size_t disc_size, const char* layout) {
    void* p = pc_native_new(disc, (count > 0 ? count : 0) * native_size);
    pc_unpack(p, native_size, disc, disc_size, layout, count);
    return p;
}

void* pc_native_get(const void* disc, int count, size_t native_size, size_t disc_size, const char* layout) {
    int i;
    for (i = 0; i < s_num; i++)     /* an empty table can begin where the next one does: the size tells them apart */
        if (s_copies[i].disc == disc && s_copies[i].size == (count > 0 ? count : 0) * native_size) return s_copies[i].native;
    return pc_native_array(disc, count, native_size, disc_size, layout);
}
#endif
