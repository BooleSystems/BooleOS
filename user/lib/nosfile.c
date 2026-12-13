// SPDX-License-Identifier: MIT
/* booleos/user/lib/nosfile.c - FILE on the file system calls (Phase 34-A0,
   docs/sdk.md). A file has one buffer, holding either what was read ahead or
   what is waiting to be written, so a program that reads or writes a byte at
   a time does not make a system call, and a disk write, for each. stdin,
   stdout and stderr have none. */
#include "booleos.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define F_OPEN   1
#define F_READ   2
#define F_WRITE  4
#define F_APPEND 8

struct nos_file {
    int    fd;
    int    flags;
    int    eof, err;
    size_t rpos, rlen;   /* read ahead: buf[rpos..rlen) not yet given out */
    size_t wlen;         /* to be written: buf[0..wlen) */
    char  *buf;          /* 0: unbuffered */
};

static char buffers[FOPEN_MAX][BUFSIZ];
static struct nos_file files[FOPEN_MAX];
static struct nos_file std_files[3] = {
    { 0, F_OPEN | F_READ,  0, 0, 0, 0, 0, 0 },
    { 1, F_OPEN | F_WRITE, 0, 0, 0, 0, 0, 0 },
    { 2, F_OPEN | F_WRITE, 0, 0, 0, 0, 0, 0 },
};

FILE *stdin  = &std_files[0];
FILE *stdout = &std_files[1];
FILE *stderr = &std_files[2];

static int fail(FILE *f, int code) {
    errno = code;
    if (f) f->err = 1;
    return EOF;
}

static int seek_fd(FILE *f, long offset, int whence, long *pos) {
    int64_t off = offset;
    int how = whence == SEEK_SET ? NOS_SEEK_SET : whence == SEEK_CUR ? NOS_SEEK_CUR : NOS_SEEK_END;
    int r = nos_seek(f->fd, &off, how);
    if (r < 0) return fail(f, -r);
    if (pos) *pos = (long)off;
    return 0;
}

static int write_all(FILE *f, const char *p, size_t n) {
    if ((f->flags & F_APPEND) && n && seek_fd(f, 0, SEEK_END, 0) != 0) return EOF;
    int r = nos_write(f->fd, p, (unsigned)n);
    /* a file write returns the count; the screen and a pipe may return 0 */
    if (r < 0) return fail(f, -r);
    return 0;
}

static int flush_writes(FILE *f) {
    size_t n = f->wlen;
    if (!n) return 0;
    f->wlen = 0;
    return write_all(f, f->buf, n);
}

/* Gives up what was read ahead and puts the file where the program is. */
static int drop_reads(FILE *f) {
    size_t ahead = f->rlen - f->rpos;
    f->rpos = f->rlen = 0;
    return ahead ? seek_fd(f, -(long)ahead, SEEK_CUR, 0) : 0;
}

FILE *fopen(const char *name, const char *mode) {
    int flags = F_OPEN, create = 0, truncate = 0;
    if (mode[0] == 'r') {
        flags |= F_READ;
    } else if (mode[0] == 'w') {
        flags |= F_WRITE;
        create = truncate = 1;
    } else if (mode[0] == 'a') {
        flags |= F_WRITE | F_APPEND;
        create = 1;
    } else {
        errno = EINVAL;
        return 0;
    }
    if (strchr(mode, '+')) flags |= F_READ | F_WRITE;

    int slot = 0;
    while (slot < FOPEN_MAX && files[slot].flags) slot++;
    if (slot == FOPEN_MAX) {
        errno = EMFILE;
        return 0;
    }
    int fd = create ? nos_create(name) : nos_open(name);
    if (fd < 0) {
        errno = -fd;
        return 0;
    }
    if (truncate) {
        int r = nos_write_file(fd, "", 0);
        if (r < 0) {
            /* a file of the ramfs, which is read only, or a disk error */
            errno = -r;
            nos_close(fd);
            return 0;
        }
    }
    FILE *f = &files[slot];
    memset(f, 0, sizeof *f);
    f->fd = fd;
    f->flags = flags;
    f->buf = buffers[slot];
    return f;
}

int fflush(FILE *f) {
    if (f) return flush_writes(f);
    int r = 0;
    for (int i = 0; i < FOPEN_MAX; i++)
        if (files[i].flags && flush_writes(&files[i]) != 0) r = EOF;
    return r;
}

int fclose(FILE *f) {
    if (!f || !f->flags) return fail(0, EBADF);
    int r = flush_writes(f);
    int c = nos_close(f->fd);
    f->flags = 0;
    if (c < 0) return fail(0, -c);
    return r;
}

size_t fread(void *out, size_t size, size_t n, FILE *f) {
    if (!size || !n) return 0;
    if (!(f->flags & F_READ) || n > (size_t)-1 / size) {
        fail(f, EBADF);
        return 0;
    }
    if (flush_writes(f) != 0) return 0;
    char *p = out;
    size_t want = size * n, got = 0;
    while (got < want) {
        if (f->rpos < f->rlen) {
            size_t k = f->rlen - f->rpos;
            if (k > want - got) k = want - got;
            memcpy(p + got, f->buf + f->rpos, k);
            f->rpos += k;
            got += k;
            continue;
        }
        /* large reads go straight to the program's memory */
        int direct = !f->buf || want - got >= BUFSIZ;
        int r = nos_read(f->fd, direct ? p + got : f->buf,
                         (unsigned)(direct ? want - got : BUFSIZ));
        if (r < 0) {
            fail(f, -r);
            break;
        }
        if (r == 0) {
            f->eof = 1;
            break;
        }
        if (direct) {
            got += (size_t)r;
            f->rpos = f->rlen = 0;
        } else {
            f->rpos = 0;
            f->rlen = (size_t)r;
        }
    }
    return got / size;
}

size_t fwrite(const void *in, size_t size, size_t n, FILE *f) {
    if (!size || !n) return 0;
    if (!(f->flags & F_WRITE) || n > (size_t)-1 / size) {
        fail(f, EBADF);
        return 0;
    }
    size_t len = size * n;
    if (drop_reads(f) != 0) return 0;
    if (!f->buf) return write_all(f, in, len) == 0 ? n : 0;
    if (len > BUFSIZ - f->wlen && flush_writes(f) != 0) return 0;
    if (len >= BUFSIZ) return write_all(f, in, len) == 0 ? n : 0;
    memcpy(f->buf + f->wlen, in, len);
    f->wlen += len;
    return n;
}

int fseek(FILE *f, long offset, int whence) {
    if (flush_writes(f) != 0 || drop_reads(f) != 0) return -1;
    if (seek_fd(f, offset, whence, 0) != 0) return -1;
    f->eof = 0;
    return 0;
}

long ftell(FILE *f) {
    long pos = 0;
    if (flush_writes(f) != 0) return -1;
    if (seek_fd(f, 0, SEEK_CUR, &pos) != 0) return -1;
    return pos - (long)(f->rlen - f->rpos);
}

int feof(FILE *f)   { return f->eof; }
int ferror(FILE *f) { return f->err; }

int vfprintf(FILE *f, const char *fmt, va_list ap) {
    char small[256];
    va_list again;
    va_copy(again, ap);
    int n = vsnprintf(small, sizeof small, fmt, ap);
    if (n >= 0 && (size_t)n < sizeof small) {
        if (n && fwrite(small, 1, (size_t)n, f) != (size_t)n) n = EOF;
    } else if (n >= 0) {
        char *big = malloc((size_t)n + 1);
        if (big) {
            vsnprintf(big, (size_t)n + 1, fmt, again);
            if (fwrite(big, 1, (size_t)n, f) != (size_t)n) n = EOF;
            free(big);
        } else {
            n = EOF;
        }
    }
    va_end(again);
    return n;
}

int fprintf(FILE *f, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vfprintf(f, fmt, ap);
    va_end(ap);
    return n;
}

int putchar(int c) {
    char ch = (char)c;
    return nos_write(1, &ch, 1) < 0 ? EOF : (unsigned char)ch;
}

int puts(const char *s) {
    if (nos_write(1, s, (unsigned)strlen(s)) < 0) return EOF;
    return putchar('\n') == EOF ? EOF : 0;
}

void exit(int code) {
    fflush(0);
    nos_exit(code);
}

void abort(void) {
    exit(134);
}

int remove(const char *name) {
    int r = nos_unlink(name);
    if (r == -NOS_EISDIR) r = nos_rmdir(name);
    if (r < 0) return fail(0, -r);
    return 0;
}

/* There is no rename system call: the file is copied and the old one
   removed, so this is not atomic. The old file stays open while the new name
   is cleared: if both names are the same file, the kernel refuses to remove
   it (EBUSY) and nothing is lost. */
int rename(const char *from, const char *to) {
    int in = nos_open(from);
    if (in < 0) return fail(0, -in);
    int r = nos_unlink(to);
    if (r < 0 && r != -NOS_ENOENT) {
        nos_close(in);
        return fail(0, -r);
    }
    int out = nos_create(to);
    if (out < 0) {
        nos_close(in);
        return fail(0, -out);
    }
    char chunk[512];
    int code = 0;
    for (;;) {
        r = nos_read(in, chunk, sizeof chunk);
        if (r == 0) break;
        if (r > 0) r = nos_write(out, chunk, (unsigned)r);
        if (r < 0) {
            code = -r;
            break;
        }
    }
    nos_close(out);
    nos_close(in);
    r = nos_unlink(code ? to : from);
    if (!code && r < 0) code = -r;
    return code ? fail(0, code) : 0;
}

int mkdir(const char *name, mode_t mode) {
    (void)mode;
    int r = nos_mkdir(name);
    if (r < 0) return fail(0, -r);
    return 0;
}
