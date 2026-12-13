// SPDX-License-Identifier: MIT
/* booleos/user/lib/nosstdlib.c - numbers in and out of text (Phase 34-A0,
   docs/sdk.md): atoi, atof, abs, fabs and a small sscanf. */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

static int digit_value(int c) {
    if (isdigit(c)) return c - '0';
    if (isalpha(c)) return tolower(c) - 'a' + 10;
    return 99;
}

/* An integer at *s in base (0 = from its prefix, like %i). Returns 0 and
   leaves *s alone when there is no digit. */
static int parse_int(const char **s, int base, unsigned *out) {
    const char *p = *s;
    int neg = 0, any = 0;
    unsigned v = 0;
    while (isspace((unsigned char)*p)) p++;
    if (*p == '+' || *p == '-') neg = (*p++ == '-');
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')
        && digit_value((unsigned char)p[2]) < 16) {
        p += 2;
        base = 16;
    } else if (base == 0) {
        base = (*p == '0') ? 8 : 10;
    }
    for (; digit_value((unsigned char)*p) < base; p++, any = 1)
        v = v * (unsigned)base + (unsigned)digit_value((unsigned char)*p);
    if (!any) return 0;
    *out = neg ? 0u - v : v;
    *s = p;
    return 1;
}

int atoi(const char *s) {
    unsigned v = 0;
    parse_int(&s, 10, &v);
    return (int)v;
}

double atof(const char *s) {
    double v = 0, scale = 1;
    int neg = 0;
    while (isspace((unsigned char)*s)) s++;
    if (*s == '+' || *s == '-') neg = (*s++ == '-');
    for (; isdigit((unsigned char)*s); s++) v = v * 10 + (*s - '0');
    if (*s == '.')
        for (s++; isdigit((unsigned char)*s) && scale < 1e18; s++) {
            v = v * 10 + (*s - '0');   /* one division at the end rounds once */
            scale *= 10;
        }
    while (isdigit((unsigned char)*s)) s++;
    v /= scale;
    if (*s == 'e' || *s == 'E') {
        const char *p = s + 1;
        unsigned e = 0;
        if (!isspace((unsigned char)*p) && parse_int(&p, 10, &e)) {
            int n = (int)e;
            for (; n > 0 && n < 400; n--) v *= 10;
            for (; n < 0 && n > -400; n++) v /= 10;
        }
    }
    return neg ? -v : v;
}

int  abs(int v)     { return v < 0 ? -v : v; }
long labs(long v)   { return v < 0 ? -v : v; }
double fabs(double v) { return __builtin_fabs(v); }

int system(const char *command) {
    (void)command;
    return -1;
}

/* %d %i %u %x %o (to int), %c, %s (with a width) and %%. Anything else stops
   the scan, like a mismatch. */
int sscanf(const char *s, const char *fmt, ...) {
    va_list ap;
    int done = 0;
    va_start(ap, fmt);
    while (*fmt) {
        if (isspace((unsigned char)*fmt)) {
            while (isspace((unsigned char)*s)) s++;
            fmt++;
            continue;
        }
        if (*fmt != '%' || fmt[1] == '%') {
            if (*fmt == '%') fmt++;
            if (*s != *fmt) break;
            s++;
            fmt++;
            continue;
        }
        fmt++;
        int width = 0;
        while (isdigit((unsigned char)*fmt)) width = width * 10 + (*fmt++ - '0');
        char conv = *fmt ? *fmt++ : '\0';
        if (conv == 'd' || conv == 'i' || conv == 'u' || conv == 'x' || conv == 'o') {
            unsigned v;
            int base = conv == 'i' ? 0 : conv == 'x' ? 16 : conv == 'o' ? 8 : 10;
            if (!parse_int(&s, base, &v)) break;
            *va_arg(ap, int *) = (int)v;
        } else if (conv == 'c') {
            if (!*s) break;
            *va_arg(ap, char *) = *s++;
        } else if (conv == 's') {
            while (isspace((unsigned char)*s)) s++;
            if (!*s) break;
            char *out = va_arg(ap, char *);
            for (int n = 0; *s && !isspace((unsigned char)*s) && (!width || n < width); n++) *out++ = *s++;
            *out = '\0';
        } else {
            break;
        }
        done++;
    }
    va_end(ap);
    return done;
}
