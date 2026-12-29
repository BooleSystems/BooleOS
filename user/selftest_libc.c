// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/selftest_libc.c - the selftest of the C library (Phase 34-A0,
   docs/sdk.md). Its own file: it includes the standard headers, the way a
   ported program does. Returns 0, or what failed. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

const char *selftest_libc(int have_disk);

#define CHECK(cond, what) do { if (!(cond)) return what; } while (0)

static const char *strings(void) {
    char b[16];
    CHECK(strcmp(strcpy(b, "boole"), "boole") == 0, "strcpy");
    strncpy(b, "ab", 5);
    CHECK(b[1] == 'b' && b[2] == 0 && b[4] == 0, "strncpy does not fill with zeros");
    CHECK(strcasecmp("DooM", "doom") == 0 && strcasecmp("a", "B") < 0, "strcasecmp");
    CHECK(strncasecmp("E1M1x", "e1m1y", 4) == 0, "strncasecmp");
    const char *s = "a/b/c";
    CHECK(strchr(s, '/') == s + 1 && strrchr(s, '/') == s + 3 && !strchr(s, 'z'), "strchr/strrchr");
    CHECK(strstr(s, "b/") == s + 2 && !strstr(s, "bb"), "strstr");
    CHECK(isspace('\n') && isalpha('Q') && !isalpha('1') && isprint(' ') && !isprint(7), "ctype");
    CHECK(toupper('a') == 'A' && tolower('Z') == 'z' && toupper('1') == '1', "toupper/tolower");
    return 0;
}

static const char *numbers(void) {
    int x = 0, y = 0;
    char word[8];
    CHECK(atoi("  -42z") == -42, "atoi");
    CHECK(atof("2.5") == 2.5 && atof("-0.125e2") == -12.5, "atof");
    CHECK(abs(-3) == 3, "abs");
    CHECK(sscanf(" 0x1F", " 0x%x", &x) == 1 && x == 31, "sscanf %x");
    CHECK(sscanf("017", "%i", &x) == 1 && x == 15, "sscanf %i octal");
    CHECK(sscanf("-7 up 9", "%d %7s %d", &x, word, &y) == 3 && x == -7 && y == 9
          && strcmp(word, "up") == 0, "sscanf of three fields");
    CHECK(sscanf("z", "%d", &x) == 0, "sscanf matched a letter as a number");
    char b[32];
    snprintf(b, sizeof b, "%f|%.2f|%6.1f|%.0f", 1.5, -0.005, 3.25, 2.6);
    CHECK(strcmp(b, "1.500000|-0.01|   3.3|3") == 0, "printf %f");
    return 0;
}

static const char *memory(void) {
    CHECK(nos_heap_size(2u * 1024u * 1024u) == 0, "nos_heap_size");
    char *a = malloc(100), *b = malloc(5000), *c = malloc(100);
    CHECK(a && b && c && ((size_t)a & 15) == 0 && ((size_t)b & 15) == 0, "malloc");
    CHECK(nos_heap_size(4096) == -1, "nos_heap_size after the first malloc");
    memset(a, 1, 100);
    memset(b, 2, 5000);
    memset(c, 3, 100);
    CHECK(a[99] == 1 && b[0] == 2 && b[4999] == 2 && c[0] == 3, "blocks overlap");
    free(b);
    char *d = malloc(4000);
    CHECK(d == b, "a freed block is not reused");
    a = realloc(a, 20000);
    CHECK(a && a[0] == 1 && a[99] == 1, "realloc lost the contents");
    free(a);
    free(c);
    free(d);
    char *big = malloc(1900u * 1024u);
    CHECK(big, "free blocks do not join");
    free(big);
    errno = 0;
    CHECK(!malloc(8u * 1024u * 1024u) && errno == ENOMEM, "malloc past the heap");
    CHECK(!calloc((size_t)-1, 16), "calloc overflow");
    char *z = calloc(10, 10);
    CHECK(z && z[0] == 0 && z[99] == 0, "calloc");
    free(z);
    char *s = strdup("zone");
    CHECK(s && strcmp(s, "zone") == 0, "strdup");
    free(s);
    return 0;
}

static const char *files(void) {
    remove("libc.tmp");
    remove("libc2.tmp");
    CHECK(!fopen("libc.tmp", "r") && errno == ENOENT, "fopen of a missing file");
    FILE *f = fopen("libc.tmp", "wb");
    CHECK(f, "fopen for writing");
    for (int i = 0; i < 6000; i++) {
        unsigned char ch = (unsigned char)(i % 251);
        CHECK(fwrite(&ch, 1, 1, f) == 1, "fwrite of one byte");
    }
    CHECK(ftell(f) == 6000, "ftell after writing");
    CHECK(fclose(f) == 0, "fclose");

    f = fopen("libc.tmp", "rb");
    CHECK(f, "fopen for reading");
    unsigned char two[2];
    CHECK(fread(two, 1, 2, f) == 2 && two[1] == 1 && ftell(f) == 2, "fread and ftell");
    CHECK(fseek(f, 4998, SEEK_CUR) == 0 && ftell(f) == 5000, "fseek from here");
    CHECK(fread(two, 2, 1, f) == 1 && two[0] == 5000 % 251, "fread after fseek");
    CHECK(fseek(f, -1, SEEK_END) == 0 && fread(two, 1, 2, f) == 1 && feof(f), "end of file");
    CHECK(rename("libc.tmp", "LIBC.TMP") == -1 && errno == EBUSY, "rename of a file onto itself");
    fclose(f);

    f = fopen("libc.tmp", "a");
    CHECK(f && fprintf(f, "%d\n", 12345) == 6 && fclose(f) == 0, "append with fprintf");
    CHECK(rename("libc.tmp", "libc2.tmp") == 0, "rename");
    CHECK(!fopen("libc.tmp", "r"), "the old name is still there");
    f = fopen("libc2.tmp", "r+");
    char tail[8] = { 0 };
    CHECK(f && fseek(f, 6000, SEEK_SET) == 0 && fread(tail, 1, 7, f) == 6
          && strcmp(tail, "12345\n") == 0, "the renamed file lost data");
    CHECK(fseek(f, 0, SEEK_SET) == 0 && fwrite("XY", 1, 2, f) == 2 && fseek(f, 0, SEEK_SET) == 0
          && fread(two, 1, 2, f) == 2 && two[0] == 'X' && two[1] == 'Y', "r+ overwrite");
    fclose(f);
    f = fopen("libc2.tmp", "w");
    CHECK(f && ftell(f) == 0 && fseek(f, 0, SEEK_END) == 0 && ftell(f) == 0, "w does not empty the file");
    fclose(f);
    f = fopen("libc3.tmp", "w");
    CHECK(f && fwrite("new", 1, 3, f) == 3 && fclose(f) == 0, "write a second file");
    CHECK(rename("libc3.tmp", "libc2.tmp") == 0, "rename onto an existing file");
    f = fopen("libc2.tmp", "r");
    CHECK(f && fread(tail, 1, 7, f) == 3 && memcmp(tail, "new", 3) == 0,
          "rename did not replace the existing file");
    fclose(f);
    CHECK(!fopen("libc3.tmp", "r"), "the replaced file's old name is still there");
    CHECK(remove("libc2.tmp") == 0 && remove("libc2.tmp") == -1, "remove");

    /* two streams on one file: the second has to see what the first wrote
       inside the file's last cluster before it appends */
    f = fopen("libc4.tmp", "w");
    CHECK(f && fwrite("AAAAA", 1, 5, f) == 5 && fflush(f) == 0, "write through the first stream");
    FILE *g = fopen("libc4.tmp", "r+");
    CHECK(g && fwrite("BBBBB", 1, 5, f) == 5 && fflush(f) == 0, "write past the second stream's size");
    CHECK(fseek(g, 0, SEEK_END) == 0 && fwrite("CCCCC", 1, 5, g) == 5 && fclose(g) == 0, "append through the second");
    fclose(f);
    char all[16] = { 0 };
    f = fopen("libc4.tmp", "r");
    CHECK(f && fread(all, 1, 15, f) == 15 && memcmp(all, "AAAAABBBBBCCCCC", 15) == 0,
          "one stream overwrote what the other wrote");
    fclose(f);
    remove("libc4.tmp");
    return 0;
}

/* For the disk-full test (selftest.c): 1 if stdio said all of n bytes were
   written to name. */
int selftest_short_fwrite(const char *name, const void *p, unsigned n) {
    FILE *f = fopen(name, "wb");
    if (!f) return 0;
    size_t w = fwrite(p, 1, n, f);
    return fclose(f) == 0 && w == n;
}

/* have_disk: a FAT volume is mounted. Without one the FILE part cannot run
   and is left out (the parent says so). */
const char *selftest_libc(int have_disk) {
    const char *why = strings();
    if (!why) why = numbers();
    if (!why) why = memory();
    if (!why && have_disk) why = files();
    return why;
}
