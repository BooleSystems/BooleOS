// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#include "exec.h"
#include "nos_errno.h"
#include "ramfs.h"
#include "elf.h"
#include "scheduler.h"
#include "memory/vmm.h"
#include "memory/pmm.h"
#include "hal.h"
#include "fs/vfs.h"
#include "memory/heap.h"
#include "messages.h"
#include "abi_note.h"
#include "serial.h"
#include "fs/fat16.h"
#include <arch/cpu.h>

#define USER_STACK_VIRT  0x02000000U   /* virtual base of user stack */
#define USER_STACK_PAGES 2             /* 8 KB user stack */

/* A program file bigger than this is refused. It is read whole into a kernel
   heap buffer before loading, and the heap grows on demand up to 64 MB
   (Phase 27-A, docs/memory.md); 16 MB is also as much as a program linked at
   16 MB can use below the user stack (ELF_USER_LIMIT). Before Phase 27 the
   heap could not grow once processes existed and the limit was 192 KB. */
#define EXEC_MAX_FILE_SIZE 0x01000000u

static void exec_fail(msg_id_t id, const char *name);

/* App directories (docs/compatibility.md, "Apps with more than one
   architecture"). The path is NAME.APP/ARCH_APP_ELF; 64 bytes is far more
   than any 8.3 path a program name can hold today. */
#define EXEC_APP_PATH_MAX 64

static char exec_lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

/* 1 if the last path component ends in ".app", in any case. */
static int exec_is_app(const char *name) {
    uint32_t n = 0;
    while (name[n]) n++;
    if (n < 5) return 0;   /* at least one character before ".app" */
    const char *t = name + n - 4;
    return t[0] == '.' && exec_lower(t[1]) == 'a' && exec_lower(t[2]) == 'p'
        && exec_lower(t[3]) == 'p' && t[-1] != '/';
}

/* NAME.APP -> NAME.APP/ARCH_APP_ELF in out; 0 if it does not fit. */
static int exec_app_path(const char *name, char out[EXEC_APP_PATH_MAX]) {
    const char *suffix = "/" ARCH_APP_ELF;
    uint32_t i = 0, j = 0;
    while (name[i]) {
        if (i >= EXEC_APP_PATH_MAX - 1) return 0;
        out[i] = name[i];
        i++;
    }
    while (suffix[j]) {
        if (i + j >= EXEC_APP_PATH_MAX - 1) return 0;
        out[i + j] = suffix[j];
        j++;
    }
    out[i + j] = 0;
    return 1;
}

/* 1 if NAME.APP is a directory on the disk (so its ELF for this
   architecture is what is missing, not the app). */
static int exec_app_dir_exists(uint32_t cwd_cluster, const char *name) {
    uint32_t cluster = 0;
    return fat16_available() && fat16_resolve_dir(cwd_cluster, name, &cluster) == 1;
}

/* The policy every program is checked against before it is loaded
   (kernel/abi_note.h, docs/compatibility.md R10). Before 1.0 a program with
   no note, or one built for an older ABI, still runs and a line goes to the
   serial log; one built for a newer ABI never runs. From 1.0 the note is
   required and the oldest accepted ABI is 1.0. */
static const elf_abi_policy_t exec_abi_policy = {
    BOOLEOS_ABI_MAJOR, BOOLEOS_ABI_MINOR,
    BOOLEOS_ABI_OLDEST_MAJOR, BOOLEOS_ABI_OLDEST_MINOR,
    BOOLEOS_ABI_NOTE_REQUIRED
};

static void serial_puts_e(const char *t) { while (*t) serial_putchar(*t++); }

static int g_exec_quiet;   /* exec_quiet_next(): the next spawn line on serial only */

void exec_quiet_next(void) { g_exec_quiet = 1; }

static void serial_put_dec_e(uint32_t v) {
    char b[11];
    int n = 0;
    do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) serial_putchar(b[--n]);
}

/* Applies the ABI policy: 0 = load it, -1 = refused (already reported). */
static int exec_abi_gate(const uint8_t *data, uint32_t size, const char *name) {
    uint32_t maj = 0, min = 0;
    int r = elf_abi_check(data, size, &exec_abi_policy, &maj, &min);
    switch (r) {
    case ELF_ABI_OK:
        return 0;
    case ELF_ABI_NO_NOTE:
    case ELF_ABI_OK_OLDER:
        /* Allowed before 1.0: serial only, the screen stays the program's. */
        serial_puts_e(msg(r == ELF_ABI_NO_NOTE ? MSG_EXEC_ABI_WARN_NO_NOTE
                                               : MSG_EXEC_ABI_WARN_OLDER));
        serial_puts_e(name);
        if (r == ELF_ABI_OK_OLDER) {
            serial_puts_e(" (");
            serial_put_dec_e(maj);
            serial_putchar('.');
            serial_put_dec_e(min);
            serial_puts_e(")");
        }
        serial_puts_e("\n");
        return 0;
    case ELF_ABI_TOO_NEW:
        console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
        console_puts(msg(MSG_EXEC_ABI_TOO_NEW));
        console_put_dec(maj);
        console_putc('.');
        console_put_dec(min);
        console_puts(msg(MSG_EXEC_ABI_TOO_NEW_2));
        console_puts(name);
        console_puts("\n");
        console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
        return -1;
    case ELF_ABI_TOO_OLD:
    case ELF_ABI_MISSING:
        exec_fail(MSG_EXEC_ABI_TOO_OLD, name);
        return -1;
    default:
        exec_fail(MSG_EXEC_ABI_BAD, name);
        return -1;
    }
}

static void exec_fail(msg_id_t id, const char *name) {
    console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
    console_puts(msg(id));
    console_puts(name);
    console_puts("\n");
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
}

process_t *exec(const char *name, uint32_t cwd_cluster, int start_blocked) {
    return exec_err(name, cwd_cluster, start_blocked, 0);
}

process_t *exec_err(const char *name, uint32_t cwd_cluster, int start_blocked, int *err) {
    int dummy_err;
    if (!err) err = &dummy_err;
    *err = 0;
    int quiet = g_exec_quiet;   /* taken now, so a failed exec() does not leave it set */
    g_exec_quiet = 0;
    /* The program is found by the SAME lookup every file open uses,
       vfs_open(): the ramfs first (flat, read-only, system programs — a disk
       file can never shadow one), then FAT16 resolved against the caller's
       cwd (so "run tools/hello.elf" works like "cat tools/x.txt"). There is
       no second lookup loop here on purpose: a duplicated dirent lookup is
       exactly how earlier FAT16 bugs happened. The vfs_fd_t is a local, never
       entered in any process's fd table. */
    /* An app directory (NAME.APP) holds one ELF per architecture; this
       system loads the one named ARCH_APP_ELF inside it. The manifest next to
       it is for people and installers: the kernel reads no text format, and
       the ELF's own ABI note decides whether it may run (exec_abi_gate). */
    char app_path[EXEC_APP_PATH_MAX];
    const char *open_name = name;
    if (exec_is_app(name)) {
        if (!exec_app_path(name, app_path)) {
            *err = -NOS_EINVAL;
            exec_fail(MSG_EXEC_NOT_FOUND, name);
            return 0;
        }
        open_name = app_path;
    }
    vfs_fd_t file;
    int r_open = vfs_open(cwd_cluster, open_name, &file);
    if (r_open < 0 && open_name != name) {
        /* The app exists only for other architectures, or not at all. */
        *err = (r_open == -NOS_ENOENT && exec_app_dir_exists(cwd_cluster, name))
                   ? -NOS_ENOEXEC : r_open;
        exec_fail(*err == -NOS_ENOEXEC ? MSG_EXEC_APP_NO_ARCH : MSG_EXEC_NOT_FOUND, name);
        return 0;
    }
    if (r_open < 0) {
        *err = r_open;
        exec_fail(MSG_EXEC_NOT_FOUND, name);
        return 0;
    }

    const uint8_t *elf_data;
    uint32_t       elf_size = file.size;
    void          *disk_copy = 0;      /* heap buffer for a FAT16 program, freed below */

    if (file.backend == VFS_RAMFS) {
        /* The ramfs image is already in memory: load straight from it. */
        elf_data = ramfs_base + file.first;
    } else {
        /* FAT16: the size is the directory entry's, never assumed. The file
           is READ from disk into a heap buffer (nothing about it is in
           memory yet), then elf_load() copies its segments into the new
           address space. */
        if (elf_size == 0 || elf_size > EXEC_MAX_FILE_SIZE) {
            vfs_close(&file);
            *err = -NOS_ENOEXEC;
            exec_fail(MSG_EXEC_BAD_SIZE, name);
            return 0;
        }
        disk_copy = kmalloc(elf_size);
        if (!disk_copy) {
            vfs_close(&file);
            *err = -NOS_ENOMEM;
            exec_fail(MSG_EXEC_OUT_OF_MEMORY_FILE, name);
            return 0;
        }
        /* vfs_read() blocks on the disk: if the caller is killed there,
           process_exit() frees what is registered here. */
        process_track_kbuf(PROCESS_KBUF_EXEC, disk_copy);
        uint32_t got = 0;
        while (got < elf_size) {
            int r = vfs_read(&file, (char *)disk_copy + got, elf_size - got);
            if (r <= 0) {                 /* error, or the file ended early */
                process_track_kbuf(PROCESS_KBUF_EXEC, 0);
                kfree(disk_copy);
                vfs_close(&file);
                *err = -NOS_EIO;
                exec_fail(MSG_EXEC_READ_FAILED, name);
                return 0;
            }
            got += (uint32_t)r;
        }
        elf_data = (const uint8_t *)disk_copy;
    }
    process_track_kbuf(PROCESS_KBUF_EXEC, 0);   /* the read is done; freed below */
    vfs_close(&file);

    if (exec_abi_gate(elf_data, elf_size, name) < 0) {
        *err = -NOS_ENOEXEC;
        if (disk_copy) kfree(disk_copy);
        return 0;
    }

    uint32_t cr3 = vmm_create_directory();
    if (!cr3) {
        *err = -NOS_ENOMEM;
        if (disk_copy) kfree(disk_copy);        /* it leaked here before */
        console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
        console_puts(msg(MSG_EXEC_FAILED_TO_CREATE_PAGE));
        console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
        return 0;
    }

    uint32_t entry = 0;
    int loaded = elf_load(cr3, elf_data, elf_size, &entry);
    if (disk_copy) kfree(disk_copy);      /* the segments were copied out (or loading failed) */
    if (loaded != 0) {
        vmm_destroy_directory(cr3);       /* the pages elf_load() already mapped, the PTs, the PD */
        *err = -NOS_ENOEXEC;
        exec_fail(MSG_EXEC_ELF_LOAD_FAILED, name);
        return 0;
    }

    /* Allocate and map user stack pages */
    for (uint32_t i = 0; i < USER_STACK_PAGES; i++) {
        uint32_t va   = USER_STACK_VIRT + i * PAGE_SIZE;
        uint32_t phys = pmm_alloc_page();
        if (!phys) {
            *err = -NOS_ENOMEM;
            vmm_destroy_directory(cr3);
            console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
            console_puts(msg(MSG_EXEC_OUT_OF_MEMORY_FOR));
            console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
            return 0;
        }
        /* A frame can hold whatever its last owner left there. */
        uint32_t *w = (uint32_t *)phys_to_virt(phys);
        for (uint32_t k = 0; k < PAGE_SIZE / 4; k++) w[k] = 0;
        if (vmm_map_user_page(cr3, va, phys) != 0) {
            *err = -NOS_ENOMEM;
            pmm_free_page(phys);
            vmm_destroy_directory(cr3);
            console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
            console_puts(msg(MSG_EXEC_FAILED_TO_MAP_USER));
            console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
            return 0;
        }
    }

    uint32_t user_esp = USER_STACK_VIRT + USER_STACK_PAGES * PAGE_SIZE;

    process_t *p = scheduler_spawn_user(name, entry, user_esp, cr3, cwd_cluster, start_blocked);
    if (!p) {
        *err = -NOS_EAGAIN;               /* the process table is full */
        vmm_destroy_directory(cr3);       /* no process ever saw this directory */
        console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
        console_puts(msg(MSG_EXEC_SCHEDULER_SPAWN_USER_FAILED));
        console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
        return 0;
    }

    if (quiet) {
        /* Started by the Super key over whatever is on the console: the
           line goes to the serial log only, not into the middle of a
           program's screen (kernel/launcher.c). */
        serial_puts_e(msg(MSG_EXEC_SPAWNED));
        serial_puts_e(name);
        serial_puts_e("\n");
        return p;
    }
    console_set_color(CONSOLE_LIGHT_GREEN, CONSOLE_BLACK);
    console_puts(msg(MSG_EXEC_SPAWNED));
    console_puts(name);
    console_puts(msg(MSG_EXEC_ENTRY_0X));
    console_put_hex(entry);
    console_puts(msg(MSG_EXEC_ESP_0X));
    console_put_hex(user_esp);
    console_puts("\n");
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    return p;
}
