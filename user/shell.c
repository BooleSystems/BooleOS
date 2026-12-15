// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/shell.c — interactive shell */

#include "version.h"
#include "lib/booleos.h"
#include "lib/messages.h"

/* ── string helpers ─────────────────────────────────────────────── */

static void sh_puts(const char *s) {
    nos_write(1, s, strlen(s));
}

/* ── commands ───────────────────────────────────────────────────── */

static void cmd_uname(void) {
    sh_puts(BOOLEOS_SHORT_BANNER " i686\n");
}

/* Free pages, kernel heap bytes and processes, from sysinfo() (meminfo()
   is obsolete since 1.0). Leaves zeros if the call fails. */
static void sh_meminfo(uint32_t *pmm_pages, uint32_t *heap_bytes, uint32_t *nprocs) {
    static nos_sysinfo_t si;
    memset(&si, 0, sizeof si);
    si.size = sizeof si;
    if (nos_sysinfo(&si) != 0 || si.page_size == 0) return;
    *pmm_pages  = (uint32_t)(si.mem_free / si.page_size);
    *heap_bytes = si.kheap_free > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)si.kheap_free;
    *nprocs     = si.procs;
}

static void cmd_fetch(void) {
    static const umsg_id_t logo[] = {
        UMSG_SH_LOGO_1, UMSG_SH_LOGO_2, UMSG_SH_LOGO_3, UMSG_SH_LOGO_4, UMSG_SH_LOGO_5,
    };

    uint32_t pmm_pages = 0, heap_bytes = 0, nprocs = 0;
    sh_meminfo(&pmm_pages, &heap_bytes, &nprocs);

    uint64_t ns = 0;
    nos_clock(NOS_CLOCK_MONOTONIC, &ns);
    uint32_t uptime = (uint32_t)(ns / 1000000000u);   /* seconds */

    char nbuf[16];
    char *n;

    /* line 0: logo + OS */
    sh_puts(msg(logo[0])); sh_puts("  OS: " BOOLEOS_SHORT_BANNER " i686\n");

    /* line 1: logo + Arch */
    sh_puts(msg(logo[1])); sh_puts(msg(UMSG_SH_FETCH_ARCH));

    /* line 2: logo + Uptime */
    sh_puts(msg(logo[2]));
    sh_puts(msg(UMSG_SH_FETCH_UPTIME));
    n = nos_uitoa(uptime, nbuf, sizeof(nbuf));
    sh_puts(n); sh_puts(msg(UMSG_SH_FETCH_SECONDS_NL));

    /* line 3: logo + PMM */
    sh_puts(msg(logo[3]));
    sh_puts(msg(UMSG_SH_FETCH_MEM_PMM));
    n = nos_uitoa(pmm_pages * 4, nbuf, sizeof(nbuf));
    sh_puts(n); sh_puts(msg(UMSG_SH_FETCH_KB_FREE_NL));

    /* line 4: logo + Heap */
    sh_puts(msg(logo[4]));
    sh_puts(msg(UMSG_SH_FETCH_HEAP));
    n = nos_uitoa(heap_bytes, nbuf, sizeof(nbuf));
    sh_puts(n); sh_puts(msg(UMSG_SH_FETCH_B_FREE_NL));

    /* line 5: padding + Procs */
    sh_puts(msg(UMSG_SH_FETCH_PROCS));
    n = nos_uitoa(nprocs, nbuf, sizeof(nbuf));
    sh_puts(n); sh_puts(msg(UMSG_SH_FETCH_RUNNING_NL));
}

static void cmd_ps(void) {
    nos_ps();
}

static void cmd_mem(void) {
    uint32_t pmm_pages = 0, heap_bytes = 0, nprocs = 0;
    sh_meminfo(&pmm_pages, &heap_bytes, &nprocs);

    char nbuf[16];
    char *n;

    sh_puts(msg(UMSG_SH_MEM_PMM_LINE));
    n = nos_uitoa(pmm_pages, nbuf, sizeof(nbuf));
    sh_puts(n);
    sh_puts(msg(UMSG_SH_MEM_FREE_PAGES));
    n = nos_uitoa(pmm_pages * 4, nbuf, sizeof(nbuf));
    sh_puts(n);
    sh_puts(msg(UMSG_SH_MEM_KB_CLOSE_NL));

    sh_puts(msg(UMSG_SH_MEM_HEAP_LINE));
    n = nos_uitoa(heap_bytes, nbuf, sizeof(nbuf));
    sh_puts(n);
    sh_puts(msg(UMSG_SH_FETCH_B_FREE_NL));
}

static void cmd_echo(const char *line) {
    /* skip "echo " */
    if (line[0] == 'e' && line[1] == 'c' && line[2] == 'h' &&
        line[3] == 'o' && line[4] == ' ') {
        sh_puts(line + 5);
        sh_puts("\n");
    } else {
        sh_puts("\n");
    }
}

/* DEBUG TOOL — `crash <de|pf|gpf|fb>` makes this (user-mode) process raise a known
   CPU exception on purpose, so the crash pipeline (the exception handler saving
   the dump, the reset, Safe Mode showing it) can be tested repeatably without
   waiting for a real bug. Since 0.30 a fault in a program ends only that
   program, but the boot shell is the one process nothing restarts, so a
   fault in it still takes the fatal path (docs/scheduler.md, "Faults in
   programs"). `crash` run from a second shell started with `run shell`
   ends only that shell. See docs/safemode.md. */
static void cmd_crash(const char *arg) {
    if (strcmp(arg, "de") == 0) {
        sh_puts(msg(UMSG_SH_CRASH_DE));
        nos_debug_fault(NOS_FAULT_DIVIDE);
    } else if (strcmp(arg, "pf") == 0) {
        sh_puts(msg(UMSG_SH_CRASH_PF));
        nos_debug_fault(NOS_FAULT_BAD_ADDRESS);
    } else if (strcmp(arg, "fb") == 0) {
        /* #DE while this program has the framebuffer (Phase 28-B) and has
           painted it white: the crash text must still reach the screen. */
        sh_puts(msg(UMSG_SH_CRASH_FB));
        fb_info_t fi;
        if (nos_fb_info(&fi) == 0 && nos_fb_take(1) == 0) {
            static const uint32_t white = 0x00FFFFFFu;
            fb_rect_t r = { 0, 0, 1, fi.height, 0, 0 };
            for (uint32_t x = 0; x < fi.width; x++) { r.x = (int32_t)x; nos_fb_blit(&r, &white); }
        }
        nos_debug_fault(NOS_FAULT_DIVIDE);
    } else if (strcmp(arg, "gpf") == 0) {
        sh_puts(msg(UMSG_SH_CRASH_GP));
        nos_debug_fault(NOS_FAULT_PROTECTION);
    } else {
        sh_puts(msg(UMSG_SH_CRASH_USAGE));
    }
}

/* "a.b.c.d" -> host-order IPv4 address. Four decimal parts, 0..255 each,
   nothing else on the line. Returns 0 on success, -1 otherwise. */
static int parse_ipv4(const char *s, uint32_t *out) {
    uint32_t ip = 0;
    for (int part = 0; part < 4; part++) {
        if (*s < '0' || *s > '9') return -1;
        uint32_t v = 0;
        int digits = 0;
        while (*s >= '0' && *s <= '9') {
            v = v * 10 + (uint32_t)(*s++ - '0');
            if (++digits > 3 || v > 255) return -1;
        }
        ip = (ip << 8) | v;
        if (part < 3 && *s++ != '.') return -1;
    }
    if (*s) return -1;
    *out = ip;
    return 0;
}

static void sh_put_ip(uint32_t ip) {
    char nbuf[4];
    for (int i = 3; i >= 0; i--) {
        sh_puts(nos_uitoa((ip >> (8 * i)) & 0xFF, nbuf, sizeof(nbuf)));
        if (i) sh_puts(".");
    }
}

/* `ping <a.b.c.d>`: 4 echo requests, one after the other (the next goes
   out as soon as the previous one is answered or times out; there is no
   sleep syscall for a 1 s interval). Stops early on an error that a retry
   would hit again (no card, no ARP answer, send failure). */
static void cmd_ping(const char *arg) {
    uint32_t ip;
    if (!arg || parse_ipv4(arg, &ip) != 0) { sh_puts(msg(UMSG_SH_USAGE_PING)); return; }

    char nbuf[12];
    unsigned sent = 0, received = 0;
    sh_puts(msg(UMSG_SH_PING_HEADER));
    sh_put_ip(ip);
    sh_puts(msg(UMSG_SH_PING_HEADER_END));

    for (unsigned seq = 1; seq <= 4; seq++) {
        nos_echo_t e;
        e.size = sizeof e; e.ip = ip; e.seq = seq; e.timeout_ms = 0; e.rtt_ns = 0;
        int r = nos_icmp_echo(&e);
        if (r >= 0) {
            sent++;
            received++;
            sh_puts(msg(UMSG_SH_PING_REPLY_FROM));
            sh_put_ip(ip);
            sh_puts(msg(UMSG_SH_PING_SEQ));
            sh_puts(nos_uitoa(seq, nbuf, sizeof(nbuf)));
            sh_puts(msg(UMSG_SH_PING_TIME));
            if (e.rtt_ns == 0) {
                sh_puts(msg(UMSG_SH_PING_UNDER_ONE_TICK_NL));
            } else {
                sh_puts(nos_uitoa((uint32_t)(e.rtt_ns / 1000000u), nbuf, sizeof(nbuf)));
                sh_puts(msg(UMSG_SH_PING_MS_NL));
            }
        } else if (r == -NOS_ETIMEDOUT) {
            sent++;
            sh_puts(msg(UMSG_SH_PING_TIMED_OUT));
            sh_puts(nos_uitoa(seq, nbuf, sizeof(nbuf)));
            sh_puts("\n");
        } else {
            sh_puts(msg(r == -NOS_ENODEV ? UMSG_SH_PING_NO_CARD :
                        r == -NOS_EHOSTUNREACH ? UMSG_SH_PING_NO_ARP :
                        r == -NOS_EBUSY ? UMSG_SH_PING_BUSY : UMSG_SH_PING_SEND_FAILED));
            break;
        }
    }
    sh_puts(msg(UMSG_SH_PING_STATS));
    sh_puts(nos_uitoa(sent, nbuf, sizeof(nbuf)));
    sh_puts(msg(UMSG_SH_PING_SENT));
    sh_puts(nos_uitoa(received, nbuf, sizeof(nbuf)));
    sh_puts(msg(UMSG_SH_PING_RECEIVED_NL));
}

static void cmd_kill(const char *arg) {
    if (!arg || !*arg) { sh_puts(msg(UMSG_SH_USAGE_KILL_PID)); return; }

    uint32_t pid = 0;
    while (*arg >= '0' && *arg <= '9')
        pid = pid * 10 + (uint32_t)(*arg++ - '0');

    if (pid == 0) { sh_puts(msg(UMSG_SH_INVALID_PID)); return; }

    /* warn if it's the shell itself */
    if (pid == nos_getpid()) {
        sh_puts(msg(UMSG_SH_SHUTTING_DOWN_SHELL));
        nos_exit(0);
    }

    int r = nos_kill(pid);
    if (r == 0) {
        sh_puts(msg(UMSG_SH_KILL_PROCESS));
        char nbuf[16];
        sh_puts(nos_uitoa(pid, nbuf, sizeof(nbuf)));
        sh_puts(msg(UMSG_SH_KILL_TERMINATED_NL));
    } else {
        sh_puts(msg(UMSG_SH_PID_NOT_FOUND));
    }
}

static void cmd_touch(const char *arg) {
    if (!arg || !*arg) { sh_puts(msg(UMSG_SH_USAGE_TOUCH_FILE)); return; }
    int fd = nos_create(arg);
    if (fd < 0) {
        sh_puts(msg(UMSG_SH_TOUCH_CANNOT_CREATE));
        return;
    }
    nos_close(fd);
}

static char *sh_trim(char *s);

static void cmd_rm(const char *arg) {
    if (!arg || !*arg) { sh_puts(msg(UMSG_SH_USAGE_RM)); return; }
    if (nos_unlink(arg) < 0) {
        sh_puts(msg(UMSG_SH_RM_FAILED));
        sh_puts(arg);
        sh_puts("\n");
    }
}

static void cmd_rmdir(const char *arg) {
    if (!arg || !*arg) { sh_puts(msg(UMSG_SH_USAGE_RMDIR)); return; }
    if (nos_rmdir(arg) < 0) {
        sh_puts(msg(UMSG_SH_RMDIR_FAILED));
        sh_puts(arg);
        sh_puts("\n");
    }
}

/* Splits "a b" into two words; 0 unless there are exactly two. */
static int sh_two_words(char *s, char **a, char **b) {
    s = sh_trim(s);
    char *p = s;
    while (*p && *p != ' ' && *p != '\t') p++;
    if (!*p || p == s) return 0;
    *p++ = '\0';
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) return 0;
    char *q = p;
    while (*q && *q != ' ' && *q != '\t') q++;
    if (*q) return 0;           /* a third word */
    *a = s;
    *b = p;
    return 1;
}

static void sh_cmd_err(const char *cmd, umsg_id_t id, const char *what) {
    sh_puts(cmd);
    sh_puts(msg(id));
    if (what) { sh_puts(what); sh_puts("\n"); }
}

/* cp / mv (Phase 31). The destination is a file path, not a directory to
   copy into. The copy streams 512 bytes at a time through the shell, so
   there is no size limit beyond the disk. Since 0.35 mv is nos_rename(): no
   data is copied, and directories move too. Returns 0 on success. */
static int sh_copy(const char *cmd, const char *src, const char *dst) {
    static char buf[512];
    if (strcmp(src, dst) == 0) { sh_cmd_err(cmd, UMSG_SH_COPY_SAME, 0); return -1; }
    int in = nos_open(src);
    if (in < 0) { sh_cmd_err(cmd, UMSG_SH_COPY_CANNOT_OPEN, src); return -1; }
    /* an existing destination is replaced: stream writes only overwrite
       from position 0 and would leave its old tail (a directory is refused
       by the unlink and then by the create) */
    /* -EBUSY means an open file is in the way: either another program has
       it, or it is the source itself under another spelling (A.TXT and
       a.txt, or dir/../a.txt), which mv would then delete */
    if (nos_unlink(dst) == -NOS_EBUSY) {
        nos_close(in);
        sh_cmd_err(cmd, UMSG_SH_COPY_SAME, 0);
        return -1;
    }
    int out = nos_create(dst);
    if (out < 0) {
        nos_close(in);
        sh_cmd_err(cmd, UMSG_SH_COPY_CANNOT_CREATE, dst);
        return -1;
    }
    int n, ok = 1;
    while ((n = nos_read(in, buf, sizeof buf)) > 0) {
        if (nos_write(out, buf, (unsigned)n) != n) { ok = 0; break; }
    }
    if (n < 0) ok = 0;
    nos_close(in);
    nos_close(out);
    if (!ok) { sh_cmd_err(cmd, UMSG_SH_COPY_WRITE_FAILED, dst); return -1; }
    return 0;
}

static void cmd_cp(char *args) {
    char *src, *dst;
    if (!sh_two_words(args, &src, &dst)) { sh_puts(msg(UMSG_SH_USAGE_CP)); return; }
    sh_copy("cp", src, dst);
}

static void cmd_mv(char *args) {
    char *src, *dst;
    if (!sh_two_words(args, &src, &dst)) { sh_puts(msg(UMSG_SH_USAGE_MV)); return; }
    if (strcmp(src, dst) == 0) { sh_cmd_err("mv", UMSG_SH_COPY_SAME, 0); return; }
    int r = nos_rename(src, dst);
    if (r == -NOS_EEXIST) {
        /* as with cp, an existing file is replaced; a directory is not (the
           unlink refuses it). -EBUSY: the destination is open, or it is the
           source under another spelling. */
        int u = nos_unlink(dst);
        if (u == -NOS_EBUSY) { sh_cmd_err("mv", UMSG_SH_COPY_SAME, 0); return; }
        if (u == 0) r = nos_rename(src, dst);
    }
    if (r == 0) return;
    if (r == -NOS_ENOENT) sh_cmd_err("mv", UMSG_SH_COPY_CANNOT_OPEN, src);
    else                  sh_cmd_err("mv", UMSG_SH_MV_FAILED, dst);
}

static void cmd_mkdir(const char *arg) {
    if (!arg || !*arg) { sh_puts(msg(UMSG_SH_USAGE_MKDIR_DIR)); return; }
    if (nos_mkdir(arg) < 0) {
        sh_puts(msg(UMSG_SH_MKDIR_CANNOT_CREATE));
    }
}

static void cmd_cd(const char *arg) {
    const char *path = (arg && *arg) ? arg : "/";
    if (nos_chdir(path) != 0) {
        sh_puts(msg(UMSG_SH_CD_NO_SUCH_DIRECTORY));
        sh_puts(path);
        sh_puts("\n");
    }
}

static void cmd_pwd(void) {
    static char path[256];   /* long names (0.35): up to 255 bytes */
    int n = nos_getcwd(path, sizeof(path));
    if (n < 0) {
        sh_puts(msg(UMSG_SH_PWD_CANNOT_DETERMINE));
        return;
    }
    sh_puts(path);
    sh_puts("\n");
}

/* Trims leading/trailing spaces (and a trailing '\n'/'\r', in case
   this is the tail end of the raw input line) in place, returning a
   pointer into the same buffer. */
static char *sh_trim(char *s) {
    while (*s == ' ') s++;
    unsigned n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\n' || s[n - 1] == '\r'))
        s[--n] = '\0';
    return s;
}

/* Waits for a program the shell started in the foreground. Ctrl+C ends it
   unless it reads the keyboard itself (NOS_WAIT_CTRL_C, docs/shell.md). */
static void sh_wait(int pid) {
    nos_wait_status_t st;
    st.size = sizeof st;
    if (nos_wait_status(pid, &st, NOS_WAIT_CTRL_C) < 0)
        nos_wait(pid);
}

/* "cmd1 | cmd2": creates a pipe, launches both sides via
   SYS_EXEC_PIPE (cmd1's stdout redirected to the pipe's write end,
   cmd2's stdin to its read end), then — critically — closes the
   shell's OWN copies of both raw pipe fds before waiting on either
   child. See docs/pipes.md for why that close is not optional: fork()
   never happens here (SYS_EXEC_PIPE spawns each stage directly, see
   its own doc comment in kernel/syscall.c), but the shell's own
   fd_table entries from nos_pipe() are a real, separate reference to
   each end — if left open, cmd1 exiting would drop the write end's
   refcount to 1 (the shell's own lingering copy), never reaching 0,
   and cmd2 would block forever waiting for an EOF that can no longer
   arrive. Neither pipeline stage can take an exec-style argument in
   this first cut — SYS_EXEC_PIPE's 3 registers are fully spent on
   name+stdin_fd+stdout_fd, with no room left for one (a real, stated
   scope limit, not an oversight). */
static void run_pipeline(const char *cmd1, const char *cmd2) {
    int fds[2];
    if (nos_pipe(fds) != 0) {
        sh_puts(msg(UMSG_SH_PIPE_COULD_NOT_CREATE_PIPE));
        return;
    }
    int read_fd = fds[0], write_fd = fds[1];

    int pid1 = nos_exec_pipe(cmd1, -1, write_fd);
    if (pid1 < 0) {
        sh_puts(msg(UMSG_SH_PIPE_PROGRAM_NOT_FOUND));
        sh_puts(cmd1);
        sh_puts("\n");
        nos_close(read_fd);
        nos_close(write_fd);
        return;
    }

    int pid2 = nos_exec_pipe(cmd2, read_fd, -1);
    if (pid2 < 0) {
        sh_puts(msg(UMSG_SH_PIPE_PROGRAM_NOT_FOUND));
        sh_puts(cmd2);
        sh_puts("\n");
        nos_close(read_fd);
        nos_close(write_fd);
        nos_kill((uint32_t)pid1);
        return;
    }

    /* the shell needs neither raw end anymore — see the comment above */
    nos_close(read_fd);
    nos_close(write_fd);

    sh_wait(pid1);
    sh_wait(pid2);
}

/* "cmd [< infile] [> outfile]": SYS_EXEC_PIPE with the redirect fds being
   plain FAT16/ramfs file fds instead of pipe ends — the kernel side never
   cared which kind of fd it copies (see docs/pipes.md). `>` creates the
   file if needed and truncates it (nos_write_file with length 0 replaces
   the content with nothing); the program's writes then accumulate at the
   fd's position. Only external programs can be redirected: builtins print
   from inside the shell process (or the kernel), and a process cannot
   redirect its own fd 1 — that would need a dup2-style syscall. Like the
   pipeline stages, the program is launched by name only, no arguments
   (SYS_EXEC_PIPE has no register left for one). `line` is modified in
   place. */
static void run_redirected(char *line) {
    char *in_name = 0, *out_name = 0;
    int dup = 0;

    char *q = line;
    while (*q && *q != '<' && *q != '>') q++;
    char c = *q;
    *q = '\0';
    char *cmd = sh_trim(line);

    while (c) {
        char *start = q + 1;
        q = start;
        while (*q && *q != '<' && *q != '>') q++;
        char next = *q;
        *q = '\0';
        char *target = sh_trim(start);
        if (c == '<') { if (in_name)  dup = 1; in_name  = target; }
        else          { if (out_name) dup = 1; out_name = target; }
        c = next;
    }

    if (!*cmd || dup || (in_name && !*in_name) || (out_name && !*out_name)) {
        sh_puts(msg(UMSG_SH_USAGE_CMD_INFILE_OUTFILE));
        return;
    }
    for (const char *p = cmd; *p; p++) {
        if (*p == ' ') {
            sh_puts(msg(UMSG_SH_REDIRECT_NO_ARGS));
            return;
        }
    }

    int in_fd = -1, out_fd = -1;

    if (in_name) {
        in_fd = nos_open(in_name);
        if (in_fd < 0) {
            sh_puts(msg(UMSG_SH_REDIRECT_CANNOT_OPEN));
            sh_puts(in_name);
            sh_puts("\n");
            return;
        }
    }
    if (out_name) {
        out_fd = nos_create(out_name);
        if (out_fd < 0 || nos_write_file(out_fd, "", 0) != 0) {
            sh_puts(msg(UMSG_SH_REDIRECT_CANNOT_WRITE_TO));
            sh_puts(out_name);
            sh_puts(msg(UMSG_SH_REDIRECT_NOT_FAT16_NL));
            if (out_fd >= 0) nos_close(out_fd);
            if (in_fd >= 0)  nos_close(in_fd);
            return;
        }
    }

    int pid = nos_exec_pipe(cmd, in_fd, out_fd);
    if (pid < 0) {
        sh_puts(msg(UMSG_SH_REDIRECT_PROGRAM_NOT_FOUND));
        sh_puts(cmd);
        sh_puts(msg(UMSG_SH_REDIRECT_BUILTIN_NL));
    }

    /* the shell needs neither file fd anymore: the child holds its own
       copies (SYS_EXEC_PIPE duplicated them) */
    if (in_fd >= 0)  nos_close(in_fd);
    if (out_fd >= 0) nos_close(out_fd);

    if (pid >= 0) sh_wait(pid);
}

/* "run <prog> [args]" waits for the program (since 0.35); "run <prog>
   [args] &" starts it in the background and returns its pid, as every run
   did before 0.35. Returns -1 on usage error / not found, 0 after a
   foreground run. The single implementation of "run": run_command() and
   _start()'s foreground path both call it, so validation cannot diverge. */
static int cmd_run(char *name) {
    name = sh_trim(name);
    int background = 0;
    size_t len = strlen(name);
    if (len > 0 && name[len - 1] == '&') {
        background = 1;
        name[len - 1] = '\0';
        name = sh_trim(name);
    }
    if (!*name) { sh_puts(msg(UMSG_SH_USAGE_RUN_PROGRAM)); return -1; }
    /* "run prog a b": everything after the program name is its argument
       string, which the kernel also splits into argv (Phase 31,
       docs/sdk.md "Starting a program"). */
    char *arg = 0;
    for (char *p = name; *p; p++) {
        if (*p == ' ' || *p == '\t') {
            *p = '\0';
            arg = sh_trim(p + 1);
            if (!*arg) arg = 0;
            break;
        }
    }
    int pid = nos_exec(name, arg);
    if (pid < 0) {
        sh_puts(msg(UMSG_SH_RUN_NOT_FOUND));
        return -1;
    }
    if (!background) {
        sh_wait(pid);
        return 0;
    }
    sh_puts(msg(UMSG_SH_RUN_RUNNING));
    sh_puts(name);
    sh_puts("\n");
    return pid;
}

static const char *clear_text =
    "\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n";

static void run_command(char *line, int len) {
    if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';
    if (len == 0) return;

    if (strcmp(line, "help") == 0) {
        sh_puts(msg(UMSG_SH_HELP_TEXT));
    } else if (strcmp(line, "uname") == 0) {
        cmd_uname();
    } else if (strcmp(line, "fetch") == 0) {
        cmd_fetch();
    } else if (strcmp(line, "ps") == 0) {
        cmd_ps();
    } else if (strcmp(line, "mem") == 0) {
        cmd_mem();
    } else if (strcmp(line, "ls") == 0) {
        nos_readdir(0);
    } else if (strncmp(line, "ls", 2) == 0 && line[2] == ' ') {
        nos_readdir(line + 3);
    } else if (strcmp(line, "lspci") == 0) {
        nos_pci_list();
    } else if (strcmp(line, "lsusb") == 0) {
        nos_usb_list();
    } else if (strcmp(line, "pwd") == 0) {
        cmd_pwd();
    } else if (strcmp(line, "reboot") == 0) {
        nos_reboot();      /* only returns if the reset failed; the kernel says why */
    } else if (strcmp(line, "shutdown") == 0) {
        nos_shutdown();    /* only returns if unsupported/failed; the kernel says why */
    } else if (strncmp(line, "touch", 5) == 0 && (line[5] == ' ' || line[5] == '\0')) {
        cmd_touch(line[5] == ' ' ? line + 6 : "");
    } else if (strncmp(line, "mkdir", 5) == 0 && (line[5] == ' ' || line[5] == '\0')) {
        cmd_mkdir(line[5] == ' ' ? line + 6 : "");
    } else if (strncmp(line, "rmdir", 5) == 0 && (line[5] == ' ' || line[5] == '\0')) {
        cmd_rmdir(line[5] == ' ' ? sh_trim(line + 6) : "");
    } else if (strncmp(line, "rm", 2) == 0 && (line[2] == ' ' || line[2] == '\0')) {
        cmd_rm(line[2] == ' ' ? sh_trim(line + 3) : "");
    } else if (strncmp(line, "cp", 2) == 0 && (line[2] == ' ' || line[2] == '\0')) {
        cmd_cp(line[2] == ' ' ? line + 3 : line + 2);
    } else if (strncmp(line, "mv", 2) == 0 && (line[2] == ' ' || line[2] == '\0')) {
        cmd_mv(line[2] == ' ' ? line + 3 : line + 2);
    } else if (strncmp(line, "cd", 2) == 0 && (line[2] == ' ' || line[2] == '\0')) {
        cmd_cd(line[2] == ' ' ? line + 3 : "");
    } else if (strncmp(line, "echo", 4) == 0 && (line[4] == ' ' || line[4] == '\0')) {
        cmd_echo(line);
    } else if (strncmp(line, "ping", 4) == 0 && (line[4] == ' ' || line[4] == '\0')) {
        cmd_ping(sh_trim(line[4] == ' ' ? line + 5 : line + 4));
    } else if (strncmp(line, "kill", 4) == 0 && (line[4] == ' ' || line[4] == '\0')) {
        cmd_kill(line[4] == ' ' ? line + 5 : "");
    } else if (strncmp(line, "crash", 5) == 0 && (line[5] == ' ' || line[5] == '\0')) {
        cmd_crash(sh_trim(line[5] == ' ' ? line + 6 : line + 5));
    } else if (strncmp(line, "run", 3) == 0 && (line[3] == ' ' || line[3] == '\0')) {
        cmd_run(line[3] == ' ' ? line + 4 : line + 3);
    } else if (strcmp(line, "clear") == 0) {
        sh_puts(clear_text);
    } else if (strcmp(line, "exit") == 0) {
        sh_puts(msg(UMSG_SH_BYE));
        nos_exit(0);
    } else {
        sh_puts(msg(UMSG_SH_COMMAND_NOT_FOUND));
        sh_puts(line);
        sh_puts("\n");
    }
}

/* ── entry point ────────────────────────────────────────────────── */

/* The program the shell waits on, or the last one `run` started: Ctrl+C
   kills it. File scope since Phase 31 (sh_line uses it too). */
static int foreground_pid = 0;

/* One command (Phase 31: the main loop splits a line on ';' and calls this
   for each part, in order). Pipelines, redirection and every built-in are
   handled here, exactly as a whole line was before. */
static void sh_line(char *line) {
    /* "cmd1 | cmd2" — checked first, before any other dispatch,
       so it can never be shadowed by "edit"/"run" special-casing
       below (a pipeline's LHS could itself be named "run..." as
       plain text, e.g. "run1 | cat", and must still split on '|'
       correctly). Splitting on '|' commits to pipeline handling
       for the rest of this line — including the invalid-usage
       case below — since '|' is never a valid character in any
       other command form here. */
    char *bar = 0;
    for (char *p = line; *p; p++) { if (*p == '|') { bar = p; break; } }

    int has_redirect = 0;
    for (char *p = line; *p; p++) { if (*p == '<' || *p == '>') { has_redirect = 1; break; } }

    if (bar && has_redirect) {
        sh_puts(msg(UMSG_SH_REDIRECT_WITH_PIPE));
    } else if (bar) {
        *bar = '\0';
        char *cmd1 = sh_trim(line);
        char *cmd2 = sh_trim(bar + 1);
        if (!*cmd1 || !*cmd2) {
            sh_puts(msg(UMSG_SH_USAGE_CMD1_CMD2));
        } else {
            foreground_pid = 0;
            run_pipeline(cmd1, cmd2);
        }
    } else if (has_redirect) {
        foreground_pid = 0;
        run_redirected(line);
    } else if (strncmp(line, "cat", 3) == 0 && (line[3] == ' ' || line[3] == '\0')) {
        char *arg = sh_trim(line + 3);
        if (!*arg) {
            sh_puts(msg(UMSG_SH_USAGE_CAT_FILE));
        } else {
            int pid = nos_exec("cat", arg);
            if (pid < 0) {
                sh_puts(msg(UMSG_SH_ERROR_CAT_NOT_FOUND));
            } else {
                foreground_pid = pid;
                sh_wait(pid);   /* the output appears before the next prompt */
                foreground_pid = 0;
            }
        }
    } else if (strncmp(line, "edit", 4) == 0 && (line[4] == ' ' || line[4] == '\0')) {
        char *arg = line[4] == ' ' ? line + 5 : "";
        unsigned int alen = strlen(arg);
        if (alen > 0 && arg[alen - 1] == '\n') arg[alen - 1] = '\0';
        int pid = nos_exec("edit", arg);
        if (pid < 0) {
            sh_puts(msg(UMSG_SH_ERROR_EDIT_NOT_FOUND));
        } else {
            foreground_pid = pid;
            sh_wait(pid);   /* blocks until the editor exits */
            foreground_pid = 0;
        }
    } else if (strcmp(line, "raster") == 0) {
        /* foreground, like inputmon: Raster reads every input event */
        int pid = nos_exec("raster", "");
        if (pid >= 0) {
            foreground_pid = pid;
            sh_wait(pid);
            foreground_pid = 0;
        }
    } else if (strcmp(line, "inputmon") == 0) {
        /* foreground: the shell must not read the keyboard meanwhile */
        int pid = nos_exec("inputmon", "");
        if (pid >= 0) {
            foreground_pid = pid;
            sh_wait(pid);
            foreground_pid = 0;
        }
    } else if (strncmp(line, "run", 3) == 0 && (line[3] == ' ' || line[3] == '\0')) {
        int pid = cmd_run(line[3] == ' ' ? line + 4 : line + 3);
        foreground_pid = pid > 0 ? pid : 0;
    } else {
        foreground_pid = 0;
        run_command(line, (int)strlen(line));
    }
}

void _start(void) {
    static char line[128];

    sh_puts(msg(UMSG_SH_WELCOME));

    /* The default GRUB entry passes "gui": open Raster before the first
       prompt. Leaving Raster (Esc, Super or the exit tile) lands here. */
    {
        char arg[16];
        if (nos_getarg(arg, sizeof(arg)) > 0 && strcmp(arg, "gui") == 0) {
            int pid = nos_exec("raster", "");
            if (pid >= 0) {
                foreground_pid = pid;
                sh_wait(pid);
                foreground_pid = 0;
            }
        }
    }

    for (;;) {
        sh_puts(msg(UMSG_SH_PROMPT));
        int n = nos_read(0, line, 127);
        if (n <= 0) continue;
        if (n == 1 && line[0] == 0x03) {
            if (foreground_pid > 0) {
                nos_kill((uint32_t)foreground_pid);
                foreground_pid = 0;
            }
            continue;
        }
        line[n] = '\0';

        /* nos_read() returns the line WITH its trailing '\n'. Drop it (and a
           stray '\r') before any dispatch below: the "edit"/"run"/"cat"
           branches test for "the command name followed by ' ' or the end of
           the string", so with the '\n' still attached a bare "edit" matched
           neither and fell through to "command not found: edit". */
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = '\0';
        if (n == 0) continue;

        /* "a ; b ; c": each part runs in order (Phase 31, docs/shell.md).
           Each part waits for its program, except `run ... &`. */
        char *part = line;
        for (;;) {
            char *semi = part;
            while (*semi && *semi != ';') semi++;
            int last = (*semi == '\0');
            *semi = '\0';
            char *cmd = sh_trim(part);
            if (*cmd) sh_line(cmd);
            if (last) break;
            part = semi + 1;
        }
    }
}
