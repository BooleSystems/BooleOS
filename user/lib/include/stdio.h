// SPDX-License-Identifier: MIT
/* booleos/user/lib/include/stdio.h - BooleOS C library (Phase 34-A0, docs/sdk.md). */
#ifndef NOS_STDIO_H
#define NOS_STDIO_H

#include <stddef.h>
#include <stdarg.h>

typedef struct nos_file FILE;
extern FILE *stdin, *stdout, *stderr;

#define EOF       (-1)
#define BUFSIZ    4096
#define FOPEN_MAX 8
#define SEEK_SET  0
#define SEEK_CUR  1
#define SEEK_END  2

FILE  *fopen(const char *name, const char *mode);
int    fclose(FILE *f);
size_t fread(void *buf, size_t size, size_t n, FILE *f);
size_t fwrite(const void *buf, size_t size, size_t n, FILE *f);
int    fseek(FILE *f, long offset, int whence);
long   ftell(FILE *f);
int    fflush(FILE *f);
int    feof(FILE *f);
int    ferror(FILE *f);
int    remove(const char *name);
int    rename(const char *from, const char *to);

int printf(const char *fmt, ...);
int vprintf(const char *fmt, va_list ap);
int sprintf(char *buf, const char *fmt, ...);
int snprintf(char *buf, size_t size, const char *fmt, ...);
int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int fprintf(FILE *f, const char *fmt, ...);
int vfprintf(FILE *f, const char *fmt, va_list ap);
int puts(const char *s);
int putchar(int c);
int sscanf(const char *s, const char *fmt, ...);
#endif
