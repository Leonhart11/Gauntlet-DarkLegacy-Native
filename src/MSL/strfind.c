/* MSL/strfind.c: 0x800E7DD0-0x800E7E84. From sabishii-bit's Gauntlet decomp (MSL/strfind.c), names mapped to this project's symbols. */
/* ---- from string.h ---- */
#ifndef _STRING_H_
#define _STRING_H_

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

char* strstr(const char* str, const char* pat)
{
    register const unsigned char* s;
    register const unsigned char* p;
    register unsigned long c;
    register unsigned long ch;

    s = (const unsigned char*) str - 1;
    p = (const unsigned char*) pat - 1;
    if (pat == 0) {
        return (char*) str;
    }
    c = *++p;
    if (c == 0) {
        return (char*) str;
    }
    while ((ch = *++s) != 0) {
        if (ch == c) {
            register unsigned long b;
            register const unsigned char* s2 = s - 1;
            register const unsigned char* p2 = p - 1;

            do {
                ch = *++s2;
                b = *++p2;
                if (ch != b) {
                    break;
                }
            } while (ch != 0);
            if (b == 0) {
                return (char*) s;
            }
        }
    }
    return 0;
}

char* strrchr(const char* str, int chr)
{
    const unsigned char* s = (const unsigned char*) str - 1;
    unsigned long c = chr & 0xff;
    unsigned long ch;
    char* result = 0;

    while ((ch = *++s) != 0) {
        if (ch == c) {
            result = (char*) s;
        }
    }
    if (result != 0) {
        return result;
    }
    return c ? 0 : (char*) s;
}
