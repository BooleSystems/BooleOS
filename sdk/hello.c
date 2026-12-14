// SPDX-License-Identifier: MIT
/* booleos/sdk/hello.c — the smallest useful BooleOS program: a template.
 *
 * Build it with `make` in this directory, put it on the disk with
 * `make inject PROG=hello`, then in the BooleOS shell type:  run hello.bapp
 *
 * The rules for a BooleOS program:
 *   - the entry point is `_start` (there is no main() and no C runtime);
 *   - use libnos (booleos.h) for system calls and printf, and the small C
 *     library (<stdio.h>, <stdlib.h>, ...) for the rest;
 *   - the program MUST end with nos_exit(): _start() has nowhere to return to.
 * See docs/sdk.md.
 */
#include "booleos.h"

void _start(int argc, char **argv, char **envp) {
    (void)envp;
    printf("Hello from BooleOS!\n");
    for (int i = 1; i < argc; i++)
        printf("  argument %d: %s\n", i, argv[i]);
    printf("  my pid is %u\n", nos_getpid());
    uint64_t ns = 0;
    if (nos_clock(NOS_CLOCK_MONOTONIC, &ns) == 0)
        printf("  the system has been up for %u ms\n", (unsigned)(ns / 1000000u));

    nos_sysinfo_t si;
    memset(&si, 0, sizeof si);
    si.size = sizeof si;
    if (nos_sysinfo(&si) == 0)
        printf("  %u KB free, %u process(es) running\n",
               (unsigned)(si.mem_free / 1024u), (unsigned)si.procs);

    nos_exit(0);
}
