/* game/crt/vsprintf.c: 0x800c9bd0-0x800caee8, merged from 5 single-function units. */
#include "common.h"

/* ===== auto/text_800C9BD0.c ===== */
#pragma push
#pragma exceptions on

extern f64 modf(f64 x, f64 *ip);
typedef struct __va_list_struct {
    char gpr;
    char fpr;
    char reserved[2];
    char *input_arg_area;
    char *reg_save_area;
} va_list[1];

#define va_start(ap, fmt) ((void)fmt, __builtin_va_info(&ap))

int vsprintf(char *outp, const char *fmt, va_list args);
void sprintf(char *arg0, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsprintf(arg0, fmt, args);
}
#pragma pop

/* ===== auto/text_800C9C50.c ===== */
#pragma push
/* Functions from 0x800C9C50 to 0x800C9D10, found by decomp-toolkit. */
#include "common.h"

#pragma optimize_for_size on
char *exponent(char *p, s32 exp, s32 e) {
    char buf[308];
    char *q;

    *p++ = (s8)e;
    if (exp < 0) {
        *p++ = '-';
        exp = -exp;
    } else {
        *p++ = '+';
    }
    q = buf + sizeof(buf);
    if (exp > 9) {
        do {
            *--q = exp % 10 + '0';
            exp /= 10;
        } while (exp > 9);
        *--q = exp + '0';
        while (q < buf + sizeof(buf)) {
            *p++ = *q++;
        }
    } else {
        *p++ = '0';
        *p++ = exp + '0';
    }
    return p;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800C9D10.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
char *sRound(s32 *arg0, char *arg1, char *arg2, s8 arg3, char *arg4, f64 x) {
    f64 d;
    s8 t;
    if (x) {
        modf(10.0 * x, &d);
    } else {
        d = (f64)(arg3 - 0x30);
    }
    if (d > 4.0) {
        for (;;) {
            if (*arg2 == '.') arg2--;
            t = *arg2 + 1;
            *arg2 = t;
            if (t > '9') {
                *arg2 = '0';
                if (arg2 == arg1) {
                    if (arg0 != 0) {
                        *arg2 = '1';
                        (*arg0)++;
                    } else {
                        arg2[-1] = '1';
                        arg1--;
                    }
                    break;
                }
                arg2--;
            } else break;
        }
    } else if (*arg4 == '-') {
        for (;;) {
            if (*arg2 == '.') arg2--;
            if (*arg2 != '0') break;
            if (arg2 == arg1) *arg4 = 0;
            arg2--;
        }
    }
    return arg1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800C9E50.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on

int cvt(f64 number, int prec, int flags, char *signp, int fmtch, char *startp, char *endp) {
    char *p;
    char *t;
    f64 fract;
    int dotrim;
    s32 expcnt;
    int gformat;
    f64 integer;
    f64 tmp;

    dotrim = expcnt = gformat = 0;
    if (number < 0.0) {
        number = -number;
        *signp = '-';
    } else {
        *signp = 0;
    }

    fract = modf(number, &integer);
    t = ++startp;

    if (number >= 1.0) {
        p = endp - 1;
        for (; integer; ++expcnt) {
            tmp = modf(integer / 10.0, &integer);
            *p-- = (int)((tmp + .01) * 10.0) + '0';
        }
    } else {
        p = endp - 1;
    }
    switch (fmtch) {
    case 'f':
        if (expcnt) {
            for (; ++p < endp; *t++ = *p)
                ;
        } else {
            *t++ = '0';
        }
        if (prec || flags & 8) {
            *t++ = '.';
        }
        if (fract) {
            if (prec) {
                do {
                    fract = modf(fract * 10.0, &tmp);
                    *t++ = (int)tmp + '0';
                } while (--prec && fract);
            }
            if (fract) {
                startp = sRound(NULL, startp, t - 1, 0, signp, fract);
            }
        }
        for (; prec--; *t++ = '0')
            ;
        break;
    case 'e':
    case 'E':
    eformat:
        if (expcnt) {
            *t++ = *++p;
            if (prec || flags & 8) {
                *t++ = '.';
            }
            for (; prec && ++p < endp; --prec) {
                *t++ = *p;
            }
            if (!prec && ++p < endp) {
                fract = 0.0;
                startp = sRound(&expcnt, startp, t - 1, *p, signp, fract);
            }
            --expcnt;
        } else if (fract) {
            for (expcnt = -1;; --expcnt) {
                fract = modf(fract * 10.0, &tmp);
                if (tmp) {
                    break;
                }
            }
            *t++ = (int)tmp + '0';
            if (prec || flags & 8) {
                *t++ = '.';
            }
        } else {
            *t++ = '0';
            if (prec || flags & 8) {
                *t++ = '.';
            }
        }
        if (fract) {
            if (prec) {
                do {
                    fract = modf(fract * 10.0, &tmp);
                    *t++ = (int)tmp + '0';
                } while (--prec && fract);
            }
            if (fract) {
                startp = sRound(&expcnt, startp, t - 1, 0, signp, fract);
            }
        }
        for (; prec--; *t++ = '0')
            ;
        if (gformat && !(flags & 8)) {
            while (t > startp && *--t == '0')
                ;
            if (*t == '.') {
                --t;
            }
            ++t;
        }
        t = exponent(t, expcnt, fmtch);
        break;
    case 'g':
    case 'G':
        if (!prec) {
            ++prec;
        }
        if (expcnt > prec || (!expcnt && fract && fract < .0001)) {
            gformat = 1;
            --prec;
            fmtch -= 2;
            goto eformat;
        }
        if (expcnt) {
            for (; ++p < endp; *t++ = *p, --prec)
                ;
        } else {
            *t++ = '0';
        }
        if (prec || flags & 8) {
            *t++ = '.';
            dotrim = 1;
        } else {
            dotrim = 0;
        }
        if (fract) {
            if (prec) {
                do {
                    fract = modf(fract * 10.0, &tmp);
                    *t++ = (int)tmp + '0';
                } while (!tmp);
                while (--prec && fract) {
                    fract = modf(fract * 10.0, &tmp);
                    *t++ = (int)tmp + '0';
                }
            }
            if (fract) {
                startp = sRound(NULL, startp, t - 1, 0, signp, fract);
            }
        }
        if (flags & 8) {
            for (; prec--; *t++ = '0')
                ;
        } else if (dotrim) {
            while (t > startp && *--t == '0')
                ;
            if (*t != '.') {
                ++t;
            }
        }
        break;
    }
    return t - startp;
}
#pragma pop

/* ===== auto/text_800CA484.c ===== */
#pragma push
#pragma exceptions on


void *__va_arg(struct __va_list_struct *list, unsigned char type);
#define va_arg(ap, t) (*((t *)__va_arg(ap, _var_arg_typeof(t))))

void *memcpy(void *dst, const void *src, unsigned long n);
void *memchr(const void *s, int c, unsigned long n);
unsigned long strlen(const char *s);
int cvt(double number, int prec, int flags, char *signp, int fmtch, char *startp, char *endp);

#define __HI(x) (*(int *)&x)
#define __LO(x) (*(1 + (int *)&x))

static inline int __fpclassifyd(double x) {
    switch (__HI(x) & 0x7ff00000) {
    case 0x7ff00000:
        if ((__HI(x) & 0x000fffff) || (__LO(x) & 0xffffffff))
            return 1;
        else
            return 2;
    case 0:
        if ((__HI(x) & 0x000fffff) || (__LO(x) & 0xffffffff))
            return 5;
        else
            return 3;
    }
    return 4;
}

#define isinf(x) (__fpclassifyd(x) == 2)
#define isnan(x) (__fpclassifyd(x) == 1)

#define MAXEXP 308
#define MAXFRACT 39
#define BUF (MAXEXP + MAXFRACT + 1)
#define DEFPREC 6
#define PADSIZE 16

#define to_digit(c) ((c) - '0')
#define is_digit(c) ((unsigned)to_digit(c) <= 9)
#define to_char(n) ((n) + '0')

#define LONGINT 0x01
#define LONGDBL 0x02
#define SHORTINT 0x04
#define ALT 0x08
#define LADJUST 0x10
#define ZEROPAD 0x20
#define HEXPREFIX 0x40

#define PRINT(ptr, len) \
    { \
        memcpy(outp, (ptr), (len)); \
        outp += (len); \
    }

#define PAD(howmany, with) \
    { \
        if ((n = (howmany)) > 0) { \
            while (n > PADSIZE) { \
                PRINT(with, PADSIZE); \
                n -= PADSIZE; \
            } \
            PRINT(with, n); \
        } \
    }

#pragma readonly_strings on
#pragma optimize_for_size on
int vsprintf(char *outp, const char *fmt0, va_list ap) {
    const char *fmt;
    int ch;
    int n;
    char *cp;
    int flags;
    int ret;
    int width;
    int prec;
    char sign;
    char softsign;
    double _double;
    int fpprec;
    unsigned long _ulong;
    enum { OCT, DEC, HEX, BIN } base;
    int dprec;
    int fieldsz;
    int realsz;
    int size;
    char *xdigs;
    char *start;
    char buf[BUF];
    char ox[2];
    char blanks[PADSIZE] = {' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
    char zeroes[PADSIZE] = {'0', '0', '0', '0', '0', '0', '0', '0', '0', '0', '0', '0', '0', '0', '0', '0'};

    start = outp;
    fmt = fmt0;
    xdigs = NULL;
    ret = 0;

    for (;;) {
        cp = (char *)fmt;
        while ((ch = *fmt) != '\0' && ch != '%')
            fmt++;
        if ((n = fmt - cp) != 0) {
            PRINT(cp, n);
            ret += n;
        }
        if (ch == '\0')
            goto done;
        fmt++;

        flags = 0;
        dprec = 0;
        fpprec = 0;
        width = 0;
        prec = -1;
        sign = '\0';

rflag:
        ch = *fmt++;
reswitch:
        switch (ch) {
        case ' ':
            if (!sign)
                sign = ' ';
            goto rflag;
        case '#':
            flags |= ALT;
            goto rflag;
        case '*':
            if ((width = va_arg(ap, int)) >= 0)
                goto rflag;
            width = -width;
        case '-':
            flags |= LADJUST;
            goto rflag;
        case '+':
            sign = '+';
            goto rflag;
        case '.':
            if ((ch = *fmt++) == '*') {
                n = va_arg(ap, int);
                prec = n < 0 ? -1 : n;
                goto rflag;
            }
            n = 0;
            while (is_digit(ch)) {
                n = 10 * n + to_digit(ch);
                ch = *fmt++;
            }
            prec = n < 0 ? -1 : n;
            goto reswitch;
        case '0':
            flags |= ZEROPAD;
            goto rflag;
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            n = 0;
            do {
                n = 10 * n + to_digit(ch);
                ch = *fmt++;
            } while (is_digit(ch));
            width = n;
            goto reswitch;
        case 'L':
            flags |= LONGDBL;
            goto rflag;
        case 'h':
            flags |= SHORTINT;
            goto rflag;
        case 'l':
            flags |= LONGINT;
            goto rflag;
        case 'c':
            *(cp = buf) = va_arg(ap, int);
            size = 1;
            sign = '\0';
            break;
        case 'D':
            flags |= LONGINT;
        case 'd':
        case 'i':
            _ulong = flags & LONGINT ? va_arg(ap, long) : flags & SHORTINT ? (long)(short)va_arg(ap, int) : (long)va_arg(ap, int);
            if ((long)_ulong < 0) {
                _ulong = -_ulong;
                sign = '-';
            }
            base = DEC;
            goto number;
        case 'e':
        case 'E':
        case 'f':
        case 'g':
        case 'G':
            _double = va_arg(ap, double);
            if (isinf(_double)) {
                if (_double < 0)
                    sign = '-';
                cp = "Inf";
                size = 3;
                break;
            }
            if (isnan(_double)) {
                cp = "NaN";
                size = 3;
                break;
            }
            if (prec > MAXFRACT) {
                if ((ch != 'g' && ch != 'G') || (flags & ALT))
                    fpprec = prec - MAXFRACT;
                prec = MAXFRACT;
            } else if (prec == -1)
                prec = DEFPREC;
            cp = buf;
            *cp = '\0';
            size = cvt(_double, prec, flags, &softsign, ch, cp, buf + sizeof(buf));
            if (softsign)
                sign = '-';
            if (*cp == '\0')
                cp++;
            break;
        case 'n':
            if (flags & LONGINT)
                *va_arg(ap, long *) = ret;
            else if (flags & SHORTINT)
                *va_arg(ap, short *) = ret;
            else
                *va_arg(ap, int *) = ret;
            continue;
        case 'O':
            flags |= LONGINT;
        case 'o':
            _ulong = flags & LONGINT ? va_arg(ap, unsigned long) : flags & SHORTINT ? (unsigned long)(unsigned short)va_arg(ap, int) : (unsigned long)va_arg(ap, unsigned int);
            base = OCT;
            goto nosign;
        case 'p':
            _ulong = (unsigned long)va_arg(ap, void *);
            base = HEX;
            xdigs = "0123456789abcdef";
            flags |= HEXPREFIX;
            ch = 'x';
            goto nosign;
        case 's':
            if ((cp = va_arg(ap, char *)) == NULL)
                cp = "(null)";
            if (prec >= 0) {
                char *p = memchr(cp, 0, prec);

                if (p != NULL) {
                    size = p - cp;
                    if (size > prec)
                        size = prec;
                } else
                    size = prec;
            } else
                size = strlen(cp);
            sign = '\0';
            break;
        case 'U':
            flags |= LONGINT;
        case 'u':
            _ulong = flags & LONGINT ? va_arg(ap, unsigned long) : flags & SHORTINT ? (unsigned long)(unsigned short)va_arg(ap, int) : (unsigned long)va_arg(ap, unsigned int);
            base = DEC;
            goto nosign;
        case 'B':
        case 'b':
            _ulong = flags & LONGINT ? va_arg(ap, unsigned long) : flags & SHORTINT ? (unsigned long)(unsigned short)va_arg(ap, int) : (unsigned long)va_arg(ap, unsigned int);
            base = BIN;
            goto nosign;
        case 'X':
            xdigs = "0123456789ABCDEF";
            goto hex;
        case 'x':
            xdigs = "0123456789abcdef";
hex:
            _ulong = flags & LONGINT ? va_arg(ap, unsigned long) : flags & SHORTINT ? (unsigned long)(unsigned short)va_arg(ap, int) : (unsigned long)va_arg(ap, unsigned int);
            base = HEX;
            if (flags & ALT && _ulong != 0)
                flags |= HEXPREFIX;
nosign:
            sign = '\0';
number:
            if ((dprec = prec) >= 0)
                flags &= ~ZEROPAD;
            cp = buf + BUF;
            if (_ulong != 0 || prec != 0) {
                switch (base) {
                case OCT:
                    do {
                        *--cp = to_char(_ulong & 7);
                        _ulong >>= 3;
                    } while (_ulong);
                    if (flags & ALT && *cp != '0')
                        *--cp = '0';
                    break;
                case DEC:
                    while (_ulong >= 10) {
                        *--cp = to_char(_ulong % 10);
                        _ulong /= 10;
                    }
                    *--cp = to_char(_ulong);
                    break;
                case HEX:
                    do {
                        *--cp = xdigs[_ulong & 15];
                        _ulong >>= 4;
                    } while (_ulong);
                    break;
                case BIN:
                    do {
                        *--cp = to_char(_ulong & 1);
                        _ulong >>= 1;
                    } while (_ulong);
                    break;
                default:
                    cp = "bug in vsprintf: bad base";
                    size = strlen(cp);
                    goto skipsize;
                }
            }
            size = buf + BUF - cp;
skipsize:
            break;
        default:
            if (ch == '\0')
                goto done;
            cp = buf;
            *cp = ch;
            size = 1;
            sign = '\0';
            break;
        }

        fieldsz = size + fpprec;
        if (sign)
            fieldsz++;
        else if (flags & HEXPREFIX)
            fieldsz += 2;
        realsz = dprec > fieldsz ? dprec : fieldsz;

        if ((flags & (LADJUST | ZEROPAD)) == 0)
            PAD(width - realsz, blanks);

        if (sign) {
            PRINT(&sign, 1);
        } else if (flags & HEXPREFIX) {
            ox[0] = '0';
            ox[1] = ch;
            PRINT(ox, 2);
        }

        if ((flags & (LADJUST | ZEROPAD)) == ZEROPAD)
            PAD(width - realsz, zeroes);

        PAD(dprec - fieldsz, zeroes);

        PRINT(cp, size);

        PAD(fpprec, zeroes);

        if (flags & LADJUST)
            PAD(width - realsz, blanks);

        ret += width > realsz ? width : realsz;
        *outp = '\0';
    }
done:
    *outp = '\0';
    return strlen(start);
}
#pragma optimize_for_size reset
#pragma readonly_strings reset
#pragma pop
