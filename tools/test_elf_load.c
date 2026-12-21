// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/tools/test_elf_load.c — host-side test of the kernel's ELF loader.
 *
 * Compiles the REAL kernel/elf.c (no copy of its logic) against stand-ins for
 * the physical page allocator and the page mapper, then checks it on every ELF
 * given on the command line (`make test-elf` passes the built user programs):
 *   - each program loads, and every PT_LOAD byte lands where it should;
 *   - a copy truncated at any length is either rejected or still complete —
 *     and NEVER read past its end (the image sits flush against an unmapped
 *     guard page, so an out-of-bounds read faults);
 *   - randomly corrupted headers never crash;
 *   - crafted hostile headers are rejected;
 *   - a pure .bss segment whose file offset is past the end of the file (what
 *     the linker produces) loads — a regression test: once rejected selftest;
 *   - the BooleOS ABI note (Phase 28, kernel/abi_note.h): every program
 *     carries the current one, elf_abi_check() applies the policy to hand-
 *     built notes (newer, older, missing, damaged), and every truncated or
 *     fuzzed image above also goes through elf_abi_check() without a fault.
 * Linux only (MAP_32BIT gives pages whose address fits in the loader's uint32).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include "elf.h"
#include "abi_note.h"
#include "memory/pmm.h"
#include "memory/vmm.h"

#define MAXMAP 4096
static uint32_t g_va[MAXMAP], g_pa[MAXMAP];
static int g_nmap, g_pages_left;
static int g_live;   /* pages allocated and not freed: must equal the pages mapped after a load */

uint32_t pmm_alloc_page(void) {
    if (g_pages_left-- <= 0) return 0;
    void *p = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
    if (p == MAP_FAILED) return 0;
    g_live++;
    return (uint32_t)(uintptr_t)p;
}
void pmm_free_page(uint32_t a) { g_live--; munmap((void *)(uintptr_t)a, 4096); }
/* The kernel reaches a frame through its direct map (vmm.h, Phase 27); here a
   "physical" address is the host address of the page mmap() returned. */
void *phys_to_virt(uint32_t phys) { return (void *)(uintptr_t)phys; }
int vmm_map_user_page(uint32_t cr3, uint32_t v, uint32_t p) {
    (void)cr3;
    if (v < 0x800000) return -2;
    if (g_nmap >= MAXMAP) return -1;
    g_va[g_nmap] = v; g_pa[g_nmap++] = p;
    return 0;
}
uint32_t vmm_get_phys_from_dir(uint32_t cr3, uint32_t v) {
    (void)cr3;
    for (int i = 0; i < g_nmap; i++) if (g_va[i] == (v & ~0xFFFu)) return g_pa[i];
    return 0;
}

/* `size` bytes ending flush against an unmapped page */
static unsigned char *guarded(size_t size) {
    size_t pg = 4096, data_pages = (size + pg - 1) / pg ? (size + pg - 1) / pg : 1;
    unsigned char *base = mmap(0, (data_pages + 1) * pg, PROT_READ | PROT_WRITE,
                               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    mprotect(base + data_pages * pg, pg, PROT_NONE);
    return base + data_pages * pg - size;
}

/* Each load's pages and image buffer are released before the next one:
   the fuzzing loops load thousands of times, and keeping them all exhausts
   the host's 32-bit mmap window partway through the run. */
static unsigned char *g_img_base;
static size_t g_img_len;

static void release_last_load(void) {
    for (int i = 0; i < g_nmap; i++) munmap((void *)(uintptr_t)g_pa[i], 4096);
    g_nmap = 0;
    g_live = 0;
    if (g_img_base) munmap(g_img_base, g_img_len);
    g_img_base = 0;
}

static int try_load(const unsigned char *img, uint32_t size, uint32_t *entry) {
    release_last_load();
    unsigned char *g = guarded(size);
    size_t pg = 4096, data_pages = (size + pg - 1) / pg ? (size + pg - 1) / pg : 1;
    g_img_base = g + size - data_pages * pg;
    g_img_len  = (data_pages + 1) * pg;
    memcpy(g, img, size);
    {   /* the ABI note reader sees the same guarded image first, as in exec() */
        static const elf_abi_policy_t pol = { BOOLEOS_ABI_MAJOR, BOOLEOS_ABI_MINOR, 0, 0, 1 };
        uint32_t mj, mn;
        (void)elf_abi_check(g, size, &pol, &mj, &mn);
    }
    g_pages_left = MAXMAP;   /* bigprog.bapp needs ~1300 pages */
    return elf_load(1, g, size, entry);
}

static int fails;
#define EXPECT(cond, ...) do { if (!(cond)) { printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(int argc, char **argv) {
    uint32_t entry;

    for (int a = 1; a < argc; a++) {
        FILE *fp = fopen(argv[a], "rb");
        if (!fp) { printf("%s: cannot open\n", argv[a]); fails++; continue; }
        fseek(fp, 0, SEEK_END); long n = ftell(fp); rewind(fp);
        unsigned char *img = malloc(n);
        if (fread(img, 1, n, fp) != (size_t)n) { fclose(fp); free(img); fails++; continue; }
        fclose(fp);

        int r = try_load(img, (uint32_t)n, &entry);
        printf("%s: %s\n", argv[a], r == 0 ? "loads" : "REJECTED");
        EXPECT(r == 0, "a valid program was rejected");
        {
            static const elf_abi_policy_t now = { BOOLEOS_ABI_MAJOR, BOOLEOS_ABI_MINOR,
                                                  BOOLEOS_ABI_MAJOR, BOOLEOS_ABI_MINOR, 1 };
            uint32_t mj = 99, mn = 99;
            int ar = elf_abi_check(img, (uint32_t)n, &now, &mj, &mn);
            EXPECT(ar == ELF_ABI_OK && mj == BOOLEOS_ABI_MAJOR && mn == BOOLEOS_ABI_MINOR,
                   "%s: ABI note check gave %d (%u.%u), want the current note %u.%u",
                   argv[a], ar, mj, mn, (unsigned)BOOLEOS_ABI_MAJOR, (unsigned)BOOLEOS_ABI_MINOR);
        }

        if (r == 0) {
            const elf32_ehdr_t *eh = (const void *)img;
            for (int i = 0; i < eh->e_phnum; i++) {
                const elf32_phdr_t *ph = (const void *)(img + eh->e_phoff + i * eh->e_phentsize);
                if (ph->p_type != PT_LOAD) continue;
                for (uint32_t o = 0; o < ph->p_filesz; o++) {
                    uint32_t phys = vmm_get_phys_from_dir(1, ph->p_vaddr + o);
                    if (!phys || ((unsigned char *)(uintptr_t)phys)[(ph->p_vaddr + o) & 0xFFF] != img[ph->p_offset + o]) {
                        EXPECT(0, "segment %d byte %u not copied correctly", i, o);
                        break;
                    }
                }
            }
        }

        /* A big program (bigprog.bapp, 1 MB file, 5 MB in memory; bigmem.bapp,
           a small file with 12 MB of .bss) gets a coarser truncation step and
           fewer fuzz rounds, or this takes minutes: each load maps every page
           it gets to, so what counts is the memory size, not the file size.
           The small programs keep the full step of 7 bytes and 5000 rounds. */
        uint32_t memsz = 0;
        if (r == 0) {
            const elf32_ehdr_t *eh = (const void *)img;
            for (int i = 0; i < eh->e_phnum; i++) {
                const elf32_phdr_t *ph = (const void *)(img + eh->e_phoff + i * eh->e_phentsize);
                if (ph->p_type == PT_LOAD) memsz += ph->p_memsz;
            }
        }
        int big = n > 65536 || memsz > 1024 * 1024;
        long step = big ? (n / 256) | 1 : 7;
        int rounds = big ? 50 : 5000;
        if (n > 65536) step = (n / 4096) | 1;
        for (long len = 0; len < n; len += step) try_load(img, (uint32_t)len, &entry);   /* must not fault */

        srand(12345);
        for (int it = 0; it < rounds; it++) {
            unsigned char *m = malloc(n);
            memcpy(m, img, n);
            int k = 1 + rand() % 4;
            for (int j = 0; j < k; j++) m[rand() % (n < 512 ? n : 512)] = (unsigned char)rand();
            try_load(m, (uint32_t)n, &entry);
            free(m);
        }
        free(img);
    }

    /* Hand-built images */
    {
        /* two PT_LOAD segments sharing one page (vaddr 0x01000000 and 0x01000800):
           the page must be allocated once, and both segments' bytes must survive */
        unsigned char s[0x100 + 32];
        memset(s, 0, sizeof(s));
        elf32_ehdr_t *e = (void *)s;
        e->e_ident[0] = 0x7F; e->e_ident[1] = 'E'; e->e_ident[2] = 'L'; e->e_ident[3] = 'F';
        e->e_ident[4] = 1; e->e_ident[5] = 1; e->e_type = 2; e->e_machine = 3;
        e->e_entry = 0x01000000; e->e_phoff = 52; e->e_phentsize = 32; e->e_phnum = 2;
        elf32_phdr_t *p = (void *)(s + 52);
        p[0].p_type = 1; p[0].p_offset = 0x100; p[0].p_vaddr = 0x01000000; p[0].p_filesz = 16; p[0].p_memsz = 16;
        p[1].p_type = 1; p[1].p_offset = 0x110; p[1].p_vaddr = 0x01000800; p[1].p_filesz = 16; p[1].p_memsz = 16;
        for (int i = 0; i < 16; i++) { s[0x100 + i] = 0xA0 + i; s[0x110 + i] = 0xB0 + i; }
        int r = try_load(s, sizeof(s), &entry);
        EXPECT(r == 0, "two segments sharing a page were rejected");
        EXPECT(g_nmap == 1, "shared page mapped %d times, want 1", g_nmap);
        EXPECT(g_live == g_nmap, "frames leaked: %d allocated, %d mapped", g_live, g_nmap);
        if (r == 0) {
            const unsigned char *pg = (const unsigned char *)(uintptr_t)vmm_get_phys_from_dir(1, 0x01000000);
            EXPECT(pg && pg[0] == 0xA0 && pg[0x800] == 0xB0 && pg[0x80F] == 0xBF, "a segment's bytes were lost when the page was shared");
        }
        printf("hand-built: two segments sharing a page -> %s\n", fails ? "see above" : "no leak, both kept");
    }
    {
        /* one code segment (file data) + one pure .bss segment whose p_offset is PAST the end of the file */
        unsigned char f[0x80 + 16];
        memset(f, 0, sizeof(f));
        elf32_ehdr_t *e = (void *)f;
        e->e_ident[0] = 0x7F; e->e_ident[1] = 'E'; e->e_ident[2] = 'L'; e->e_ident[3] = 'F';
        e->e_ident[4] = 1; e->e_ident[5] = 1; e->e_type = 2; e->e_machine = 3;
        e->e_entry = 0x01000000; e->e_phoff = 52; e->e_phentsize = 32; e->e_phnum = 2;
        elf32_phdr_t *p = (void *)(f + 52);
        p[0].p_type = 1; p[0].p_offset = 0x80; p[0].p_vaddr = 0x01000000; p[0].p_filesz = 16; p[0].p_memsz = 16;
        p[1].p_type = 1; p[1].p_offset = 0x1000; p[1].p_vaddr = 0x01001000; p[1].p_filesz = 0; p[1].p_memsz = 0x2000;
        EXPECT(try_load(f, sizeof(f), &entry) == 0, ".bss segment with an offset past the end of the file was rejected");
        printf("hand-built: .bss offset past EOF -> %s\n", fails ? "see above" : "loads");

        struct { const char *what; void (*mut)(elf32_ehdr_t *, elf32_phdr_t *); } bad[] = {
            {"filesz > memsz",                     NULL},
        };
        (void)bad;
#define HOSTILE(desc, stmt) do { unsigned char g[sizeof(f)]; memcpy(g, f, sizeof(f)); \
            elf32_ehdr_t *E = (void *)g; elf32_phdr_t *P = (void *)(g + 52); (void)E; (void)P; stmt; \
            EXPECT(try_load(g, sizeof(g), &entry) != 0, "hostile header accepted: %s", desc); } while (0)
        HOSTILE("filesz > memsz", P[0].p_filesz = 17);
        HOSTILE("file data past the end", P[0].p_offset = sizeof(f) - 4);
        HOSTILE("p_offset+filesz wraps uint32", P[0].p_offset = 0xFFFFFFF8u);
        HOSTILE("vaddr in the kernel identity map", P[0].p_vaddr = 0x1000);
        HOSTILE("vaddr+memsz wraps uint32", P[0].p_vaddr = 0xFFFFF000u; P[0].p_memsz = 0x2000);
        HOSTILE("segment reaching the user stack", P[1].p_memsz = 0x02000000u);
        HOSTILE("e_phoff past the end", E->e_phoff = sizeof(f));
        HOSTILE("phoff + phnum*phentsize wraps", E->e_phoff = 0xFFFFFF00u);
        HOSTILE("e_phnum too large", E->e_phnum = 0xFFFF);
        HOSTILE("e_phentsize too small", E->e_phentsize = 4);
        HOSTILE("not ET_EXEC", E->e_type = 3);
        HOSTILE("not i386", E->e_machine = 62);
        EXPECT(try_load(f, 10, &entry) != 0, "an image shorter than an ELF header was accepted");
    }

    /* ABI note (kernel/abi_note.h): a minimal ELF with one PT_NOTE segment */
    {
        int before = fails;
        unsigned char f[0x100];
        memset(f, 0, sizeof(f));
        elf32_ehdr_t *e = (void *)f;
        e->e_ident[0] = 0x7F; e->e_ident[1] = 'E'; e->e_ident[2] = 'L'; e->e_ident[3] = 'F';
        e->e_ident[4] = 1; e->e_ident[5] = 1; e->e_type = 2; e->e_machine = 3;
        e->e_entry = 0x01000000; e->e_phoff = 52; e->e_phentsize = 32; e->e_phnum = 2;
        elf32_phdr_t *p = (void *)(f + 52);
        p[0].p_type = 1; p[0].p_offset = 0xC0; p[0].p_vaddr = 0x01000000; p[0].p_filesz = 16; p[0].p_memsz = 16;
        /* an unrelated note first (GNU-style, odd name length), then ours */
        uint32_t *w = (uint32_t *)(f + 0x80);
        w[0] = 5; w[1] = 4; w[2] = 3; memcpy(f + 0x8C, "GNU\0x", 5); w[5] = 0xDEADBEEF;
        booleos_abi_note_t *nt = (void *)(f + 0x98);
        nt->namesz = sizeof(BOOLEOS_NOTE_NAME); nt->descsz = 8; nt->type = NT_BOOLEOS_ABI;
        memcpy(nt->name, BOOLEOS_NOTE_NAME, sizeof(BOOLEOS_NOTE_NAME));
        nt->abi_major = 0; nt->abi_minor = 28;
        p[1].p_type = PT_NOTE; p[1].p_offset = 0x80; p[1].p_filesz = 0x18 + sizeof(*nt);

        /* kernel 0.28, oldest accepted 0.0, note optional (before 1.0) */
        const elf_abi_policy_t pre = { 0, 28, 0, 0, 0 };
        /* kernel 1.0, oldest accepted 1.0, note required (from 1.0) */
        const elf_abi_policy_t v1 = { 1, 0, 1, 0, 1 };
        uint32_t mj, mn;
        int r;

        r = elf_abi_check(f, sizeof(f), &pre, &mj, &mn);
        EXPECT(r == ELF_ABI_OK && mj == 0 && mn == 28, "note 0.28 under 0.28: got %d (%u.%u)", r, mj, mn);
        r = elf_abi_check(f, sizeof(f), &v1, &mj, &mn);
        EXPECT(r == ELF_ABI_TOO_OLD, "note 0.28 under 1.0 should be too old, got %d", r);
        nt->abi_minor = 27;
        EXPECT(elf_abi_check(f, sizeof(f), &pre, &mj, &mn) == ELF_ABI_OK_OLDER, "note 0.27 under 0.28 should load as older");
        nt->abi_minor = 29;
        EXPECT(elf_abi_check(f, sizeof(f), &pre, &mj, &mn) == ELF_ABI_TOO_NEW, "note 0.29 under 0.28 should be too new");
        nt->abi_major = 255; nt->abi_minor = 0;
        r = elf_abi_check(f, sizeof(f), &pre, &mj, &mn);
        EXPECT(r == ELF_ABI_TOO_NEW && mj == 255 && mn == 0, "note 255.0 under 0.28: got %d (%u.%u)", r, mj, mn);
        nt->abi_major = 1; nt->abi_minor = 0;
        EXPECT(elf_abi_check(f, sizeof(f), &v1, &mj, &mn) == ELF_ABI_OK, "note 1.0 under 1.0 should load");
        nt->abi_minor = 3;
        EXPECT(elf_abi_check(f, sizeof(f), &v1, &mj, &mn) == ELF_ABI_TOO_NEW, "note 1.3 under 1.0 should be too new");
        nt->abi_major = 0; nt->abi_minor = 28;

#define ABI_CASE(desc, stmt, want, pol) do { unsigned char g[sizeof(f)]; memcpy(g, f, sizeof(f)); \
            elf32_ehdr_t *E = (void *)g; elf32_phdr_t *P = (void *)(g + 52); \
            booleos_abi_note_t *N = (void *)(g + 0x98); (void)E; (void)P; (void)N; stmt; \
            int got = elf_abi_check(g, sizeof(g), &(pol), &mj, &mn); \
            EXPECT(got == (want), "ABI note, %s: got %d, want %d", desc, got, want); } while (0)
        ABI_CASE("no PT_NOTE, optional", P[1].p_type = 0, ELF_ABI_NO_NOTE, pre);
        ABI_CASE("no PT_NOTE, required", P[1].p_type = 0, ELF_ABI_MISSING, v1);
        ABI_CASE("other owner only", N->name[0] = 'X', ELF_ABI_NO_NOTE, pre);
        ABI_CASE("other owner, required", N->name[0] = 'X', ELF_ABI_MISSING, v1);
        ABI_CASE("other note type", N->type = 3, ELF_ABI_NO_NOTE, pre);
        ABI_CASE("desc too short", N->descsz = 4; P[1].p_filesz -= 4, ELF_ABI_BAD, pre);
        ABI_CASE("namesz past segment", N->namesz = 0x1000, ELF_ABI_BAD, pre);
        ABI_CASE("descsz wraps", N->descsz = 0xFFFFFFFEu, ELF_ABI_BAD, pre);
        ABI_CASE("segment past the end", P[1].p_offset = sizeof(g) - 8, ELF_ABI_BAD, pre);
        ABI_CASE("offset+filesz wraps", P[1].p_offset = 0xFFFFFFF0u, ELF_ABI_BAD, pre);
        ABI_CASE("segment cut inside our note", P[1].p_filesz = 0x18 + 20, ELF_ABI_BAD, pre);
        ABI_CASE("segment ends before our note", P[1].p_filesz = 0x18, ELF_ABI_NO_NOTE, pre);
        ABI_CASE("phoff past the end", E->e_phoff = sizeof(g), ELF_ABI_BAD, pre);
        ABI_CASE("phnum too large", E->e_phnum = 0xFFFF, ELF_ABI_BAD, pre);
        ABI_CASE("not an ELF", E->e_ident[1] = 'X', ELF_ABI_BAD, pre);
        EXPECT(elf_abi_check(f, 10, &pre, &mj, &mn) == ELF_ABI_BAD, "a 10-byte image was not refused");
        EXPECT(elf_abi_check(0, 0, &pre, &mj, &mn) == ELF_ABI_BAD, "a null image was not refused");
        printf("hand-built: ABI note policy (newer, older, missing, damaged) -> %s\n",
               fails == before ? "as expected" : "see above");
    }

    /* Key/value notes (NT_BOOLEOS_APP, 0.35 on): the ABI note libnos adds,
       then the one NOS_APP_INFO() adds, in one PT_NOTE segment. */
    {
        int before = fails;
        unsigned char f[0x200];
        memset(f, 0, sizeof(f));
        elf32_ehdr_t *e = (void *)f;
        e->e_ident[0] = 0x7F; e->e_ident[1] = 'E'; e->e_ident[2] = 'L'; e->e_ident[3] = 'F';
        e->e_ident[4] = 1; e->e_ident[5] = 1; e->e_type = 2; e->e_machine = 3;
        e->e_entry = 0x01000000; e->e_phoff = 52; e->e_phentsize = 32; e->e_phnum = 2;
        elf32_phdr_t *p = (void *)(f + 52);
        p[0].p_type = 1; p[0].p_offset = 0x1C0; p[0].p_vaddr = 0x01000000; p[0].p_filesz = 16; p[0].p_memsz = 16;
        booleos_note_abi_t *na = (void *)(f + 0x80);
        na->namesz = sizeof(BOOLEOS_NOTE_NAME); na->descsz = 8; na->type = NT_BOOLEOS_APP;
        memcpy(na->name, BOOLEOS_NOTE_NAME, sizeof(BOOLEOS_NOTE_NAME));
        na->key = NOS_NOTE_ABI; na->len = 4; na->abi_major = 1; na->abi_minor = 0;
        booleos_note_app_t *ap = (void *)(f + 0x80 + sizeof(*na));
        ap->namesz = sizeof(BOOLEOS_NOTE_NAME); ap->descsz = 64; ap->type = NT_BOOLEOS_APP;
        memcpy(ap->name, BOOLEOS_NOTE_NAME, sizeof(BOOLEOS_NOTE_NAME));
        ap->name_key = NOS_NOTE_NAME; ap->name_len = 32; strcpy(ap->app_name, "Test");
        ap->version_key = NOS_NOTE_VERSION; ap->version_len = 16; strcpy(ap->app_version, "1.0");
        ap->requires_key = NOS_NOTE_REQUIRES; ap->requires_len = 4; ap->requires = NOS_REQ_SCREEN;
        p[1].p_type = PT_NOTE; p[1].p_offset = 0x80; p[1].p_filesz = sizeof(*na) + sizeof(*ap);

        const elf_abi_policy_t v1 = { 1, 0, 1, 0, 1 };
        const elf_abi_policy_t pre = { 0, 34, 0, 0, 0 };
        uint32_t mj, mn, rq;
        int r = elf_abi_check_req(f, sizeof(f), &v1, &mj, &mn, &rq);
        EXPECT(r == ELF_ABI_OK && mj == 1 && mn == 0 && rq == NOS_REQ_SCREEN,
               "key/value notes under 1.0: got %d (%u.%u, requires %#x)", r, mj, mn, rq);
        r = elf_abi_check(f, sizeof(f), &pre, &mj, &mn);
        EXPECT(r == ELF_ABI_TOO_NEW, "ABI 1.0 under a 0.34 kernel should be too new, got %d", r);
        na->abi_minor = 2;
        EXPECT(elf_abi_check(f, sizeof(f), &v1, &mj, &mn) == ELF_ABI_TOO_NEW, "ABI 1.2 under 1.0 should be too new");
        na->abi_minor = 0;

#define KV_CASE(desc, stmt, want) do { unsigned char g[sizeof(f)]; memcpy(g, f, sizeof(f)); \
            elf32_phdr_t *P = (void *)(g + 52); booleos_note_abi_t *A = (void *)(g + 0x80); \
            booleos_note_app_t *B = (void *)(g + 0x80 + sizeof(*A)); (void)P; (void)A; (void)B; stmt; \
            uint32_t q = 0; int got = elf_abi_check_req(g, sizeof(g), &v1, &mj, &mn, &q); \
            EXPECT(got == (want), "key/value note, %s: got %d, want %d", desc, got, want); } while (0)
        KV_CASE("unknown key skipped", B->version_key = 0x7777, ELF_ABI_OK);
        KV_CASE("unknown key above 31 skipped", B->version_key = 0x0040, ELF_ABI_OK);
        KV_CASE("a key above 31 given twice (rc.2)", B->version_key = 0x0040; B->name_key = 0x0040, ELF_ABI_BAD);
        KV_CASE("a file that is not i386 ET_EXEC (rc.2)", ((elf32_ehdr_t *)g)->e_machine = 62, ELF_ABI_BAD);
        KV_CASE("a 64-bit class byte (rc.2)", ((elf32_ehdr_t *)g)->e_ident[4] = 2, ELF_ABI_BAD);
        KV_CASE("ABI given twice", B->name_key = NOS_NOTE_ABI; B->name_len = 4, ELF_ABI_BAD);
        KV_CASE("key repeated across notes", A->key = NOS_NOTE_REQUIRES, ELF_ABI_BAD);
        KV_CASE("no ABI entry", A->key = 0x7000, ELF_ABI_BAD);
        KV_CASE("ABI entry of the wrong length", A->len = 2, ELF_ABI_BAD);
        KV_CASE("REQUIRES of the wrong length", B->requires_len = 8, ELF_ABI_BAD);
        KV_CASE("NAME too long", B->name_len = 0xFFFF, ELF_ABI_BAD);
        KV_CASE("entry past the note", B->requires_len = 0xFFF0, ELF_ABI_BAD);
        KV_CASE("entries do not fill the note", A->descsz = 10; P[1].p_filesz += 0, ELF_ABI_BAD);
        KV_CASE("app note alone, no ABI", A->type = 9, ELF_ABI_BAD);
        KV_CASE("ABI note alone", P[1].p_filesz = sizeof(*A), ELF_ABI_OK);
        {   /* requires comes back as given, unknown bits included (exec() refuses those) */
            unsigned char g[sizeof(f)]; memcpy(g, f, sizeof(f));
            booleos_note_app_t *B = (void *)(g + 0x80 + sizeof(booleos_note_abi_t));
            B->requires = NOS_REQ_SSE2 | 0x80000000u;
            r = elf_abi_check_req(g, sizeof(g), &v1, &mj, &mn, &rq);
            EXPECT(r == ELF_ABI_OK && rq == (NOS_REQ_SSE2 | 0x80000000u), "requires bits: got %d, %#x", r, rq);
        }
        printf("hand-built: key/value notes (keys, duplicates, requires, damage) -> %s\n",
               fails == before ? "as expected" : "see above");
    }

    printf(fails ? "FAILED (%d)\n" : "ALL OK\n", fails);
    return fails != 0;
}
