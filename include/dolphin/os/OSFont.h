#ifndef DOLPHIN_OS_OSFONT_H
#define DOLPHIN_OS_OSFONT_H

#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_FONT_ENCODE_ANSI 0u
#define OS_FONT_ENCODE_SJIS 1u

u16 OSGetFontEncode(void);

#ifdef __cplusplus
}
#endif

#endif /* DOLPHIN_OS_OSFONT_H */
