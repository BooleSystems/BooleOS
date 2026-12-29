// SPDX-License-Identifier: MIT
/* booleos/user/lib/messages.c — the userland message table (see messages.h). */

#include "messages.h"

#define UMSG_FALLBACK "(?)"

static const char *const g_umsgs[] = {
    /* shell (shell.c) */
    [UMSG_SH_LOGO_1] = "  ____                 _         ___   ____  ",
    [UMSG_SH_LOGO_2] = " | __ )   ___    ___  | |  ___  / _ \\ / ___| ",
    [UMSG_SH_LOGO_3] = " |  _ \\  / _ \\  / _ \\ | | / _ \\| | | |\\___ \\ ",
    [UMSG_SH_LOGO_4] = " | |_) || (_) || (_) || ||  __/| |_| | ___) |",
    [UMSG_SH_LOGO_5] = " |____/  \\___/  \\___/ |_| \\___| \\___/ |____/ ",
    [UMSG_SH_FETCH_ARCH] = "  Arch: i686\n",
    [UMSG_SH_FETCH_UPTIME] = "  Uptime: ",
    [UMSG_SH_FETCH_SECONDS_NL] = "s\n",
    [UMSG_SH_FETCH_MEM_PMM] = "  Mem PMM: ",
    [UMSG_SH_FETCH_KB_FREE_NL] = " KB free\n",
    [UMSG_SH_FETCH_HEAP] = "  Heap: ",
    [UMSG_SH_FETCH_B_FREE_NL] = " B free\n",
    [UMSG_SH_FETCH_PROCS] = "                                   Procs: ",
    [UMSG_SH_FETCH_RUNNING_NL] = " running\n",
    [UMSG_SH_MEM_PMM_LINE] = "PMM:  ",
    [UMSG_SH_MEM_FREE_PAGES] = " free pages (",
    [UMSG_SH_MEM_KB_CLOSE_NL] = " KB)\n",
    [UMSG_SH_MEM_HEAP_LINE] = "Heap: ",
    [UMSG_SH_USAGE_KILL_PID] = "usage: kill <pid>\n",
    [UMSG_SH_INVALID_PID] = "kill: not a valid pid\n",
    [UMSG_SH_SHUTTING_DOWN_SHELL] = "shutting down shell...\n",
    [UMSG_SH_KILL_PROCESS] = "process ",
    [UMSG_SH_KILL_TERMINATED_NL] = " terminated\n",
    [UMSG_SH_PID_NOT_FOUND] = "kill: no such process\n",
    [UMSG_SH_USAGE_TOUCH_FILE] = "usage: touch <file>\n",
    [UMSG_SH_TOUCH_CANNOT_CREATE] = "touch: could not create the file (no disk, path missing, or a directory)\n",
    [UMSG_SH_USAGE_MKDIR_DIR] = "usage: mkdir <dir>\n",
    [UMSG_SH_MKDIR_CANNOT_CREATE] = "mkdir: could not create the directory (no disk, path missing, or the name is taken)\n",
    [UMSG_SH_CD_NO_SUCH_DIRECTORY] = "cd: no such directory: ",
    [UMSG_SH_PWD_CANNOT_DETERMINE] = "pwd: cannot determine the current directory\n",
    [UMSG_SH_PIPE_COULD_NOT_CREATE_PIPE] = "pipe: could not create pipe\n",
    [UMSG_SH_PIPE_PROGRAM_NOT_FOUND] = "pipe: program not found: ",
    [UMSG_SH_USAGE_CMD_INFILE_OUTFILE] = "usage: cmd [< infile] [> outfile]\n",
    [UMSG_SH_REDIRECT_NO_ARGS] = "redirect: the program is launched by name only, no arguments\n",
    [UMSG_SH_REDIRECT_CANNOT_OPEN] = "redirect: cannot open: ",
    [UMSG_SH_REDIRECT_CANNOT_WRITE_TO] = "redirect: cannot write to: ",
    [UMSG_SH_REDIRECT_NOT_FAT16_NL] = " (no disk, or not a FAT16 file)\n",
    [UMSG_SH_REDIRECT_PROGRAM_NOT_FOUND] = "redirect: program not found: ",
    [UMSG_SH_REDIRECT_BUILTIN_NL] = " (built-in commands can't be redirected)\n",
    [UMSG_SH_USAGE_RUN_PROGRAM] = "usage: run <program>\n",
    [UMSG_SH_RUN_NOT_FOUND] = "run: could not start the program (reason above)\n",
    [UMSG_SH_RUN_RUNNING] = "running: ",
    [UMSG_SH_BYE] = "bye!\n",
    [UMSG_SH_COMMAND_NOT_FOUND] = "shell: command not found: ",
    [UMSG_SH_WELCOME] = "BooleOS shell - type 'help'\n",
    [UMSG_SH_PROMPT] = "> ",
    [UMSG_SH_REDIRECT_WITH_PIPE] = "shell: redirection can't be combined with a pipe yet\n",
    [UMSG_SH_USAGE_CMD1_CMD2] = "usage: cmd1 | cmd2\n",
    [UMSG_SH_USAGE_CAT_FILE] = "usage: cat <file>\n",
    [UMSG_SH_ERROR_CAT_NOT_FOUND] = "cat: the cat program is missing\n",
    [UMSG_SH_ERROR_EDIT_NOT_FOUND] = "edit: the edit program is missing\n",
    [UMSG_SH_HELP_TEXT] = "commands:\n  help           this message\n  uname          system version\n  fetch          system info\n  ps             process table\n  mem            memory usage\n  ls [dir]       list files (cwd, or a given path)\n  lspci          list PCI devices\n  lsusb          list USB devices\n  inputmon       print keyboard and mouse events (Esc quits)\n  raster         the graphical launcher (Esc quits)\n  ping <ip>      send 4 ICMP echo requests (IPv4, a.b.c.d)\n  touch <name>   create an empty file (path allowed, e.g. docs/a.txt)\n  mkdir <dir>    create a directory (path allowed)\n  rm <file>      delete a file\n  rmdir <dir>    delete an empty directory\n  cp <a> <b>     copy file a to file b\n  mv <a> <b>     move file a to file b (copy, then delete a)\n  cd [dir]       change the current directory (no arg = root)\n  pwd            print the current directory\n  echo <text>    print text\n  kill <pid>     terminate a process\n  run <prog> [args]  run a program in the background\n  edit <file>    open the text editor\n  cat <file>     print a file\n  cmd < in       run a program with stdin read from a file\n  cmd > out      run a program with stdout written to a file (truncates;\n                 program name only, no arguments, no builtins)\n  reboot         restart the machine\n  shutdown       power the machine off\n  crash <de|pf|gpf|fb>  DEBUG tool: fault on purpose (tests the crash handler)\n  cmd1 | cmd2    pipe cmd1's stdout into cmd2's stdin (both must\n                 be programs, not builtins, e.g. \"forktest | cat\")\n  a ; b          run a, then b (each part is one command)\n  clear          clear the screen\n  exit           exit the shell\n",
    [UMSG_SH_CRASH_USAGE] = "usage: crash <de|pf|gpf|fb>   (debug tool: makes this program fault on purpose;\nthe machine crashes, saves the crash and restarts into Safe Mode)\n",
    [UMSG_SH_CRASH_DE] = "crash: dividing by zero (#DE) on purpose...\n",
    [UMSG_SH_CRASH_PF] = "crash: reading the invalid address 0xDEADBEEF (#PF) on purpose...\n",
    [UMSG_SH_CRASH_GP] = "crash: loading an invalid segment selector (#GP) on purpose...\n",
    [UMSG_SH_CRASH_FB] = "crash: taking the framebuffer, then dividing by zero (#DE) on purpose...\n",
    [UMSG_SH_USAGE_PING] = "usage: ping <a.b.c.d>\n",
    [UMSG_SH_PING_HEADER] = "PING ",
    [UMSG_SH_PING_HEADER_END] = ": 32 bytes of data\n",
    [UMSG_SH_PING_REPLY_FROM] = "Reply from ",
    [UMSG_SH_PING_SEQ] = ": seq=",
    [UMSG_SH_PING_TIME] = " time=",
    [UMSG_SH_PING_MS_NL] = " ms\n",
    [UMSG_SH_PING_UNDER_ONE_TICK_NL] = "<10 ms\n",
    [UMSG_SH_PING_TIMED_OUT] = "Request timed out: seq=",
    [UMSG_SH_PING_NO_CARD] = "ping: no network card\n",
    [UMSG_SH_PING_NO_ARP] = "ping: no ARP reply from the next hop\n",
    [UMSG_SH_PING_BUSY] = "ping: another ping is in flight, try again\n",
    [UMSG_SH_PING_SEND_FAILED] = "ping: the network card did not send the request\n",
    [UMSG_SH_PING_STATS] = "Packets: ",
    [UMSG_SH_PING_SENT] = " sent, ",
    [UMSG_SH_PING_RECEIVED_NL] = " received\n",

    /* editor (edit.c) */
    [UMSG_ED_HELP_BAR] = "^S save  ^Q quit  Arrows: navigate",
    [UMSG_ED_NO_NAME] = "[no name]",
    [UMSG_ED_SAVED] = "saved",
    [UMSG_ED_SAVED_NO_DISK] = "saved (no disk)",
    [UMSG_ED_PARTIAL] = "too big or unreadable: will not save",

    /* cat (cat.c) */
    [UMSG_CAT_CANNOT_OPEN] = "cat: cannot open ",

    /* inputmon */
    [UMSG_IM_BANNER] = "inputmon: printing input events, Esc quits\n",
    [UMSG_IM_KEY_DOWN] = "ev key_down code=",
    [UMSG_IM_KEY_UP] = "ev key_up code=",
    [UMSG_IM_MOVE] = "ev move dx=",
    [UMSG_IM_BUTTON_DOWN] = "ev button_down code=",
    [UMSG_IM_BUTTON_UP] = "ev button_up code=",
    [UMSG_IM_UNKNOWN] = "ev type=",
    [UMSG_IM_DEV] = " dev=",
    [UMSG_IM_MODS] = " mods=",
    [UMSG_IM_BYE] = "inputmon: done\n",

    /* raster */
    [UMSG_RA_NO_FB] = "raster: the screen is in text mode, boot the default entry for graphics\n",
    [UMSG_RA_TOO_BIG] = "raster: screens up to 1280x1024 are supported\n",
    [UMSG_RA_BUSY] = "raster: another program has the screen\n",
    [UMSG_RA_TITLE] = "Raster",
    [UMSG_RA_HINT] = "Arrows or mouse to pick, Enter or click to run, Esc to leave",
    [UMSG_RA_RUNNING] = "raster: running ",
    [UMSG_RA_EXEC_FAILED] = "raster: cannot run ",
    [UMSG_RA_PRESS_KEY] = "raster: press a key to go back\n",
    [UMSG_RA_BYE] = "raster: done\n",
    [UMSG_RA_SUPER] = "raster: closed with the Super key\n",
    [UMSG_RA_HINT_PAGES] = "Arrows, mouse or PgUp/PgDn to pick, Enter or click to run, Esc to leave",
    [UMSG_RA_EXIT_LABEL] = "exit",
    [UMSG_RA_EXIT_DESC] = "back to the shell",
    [UMSG_RA_LIST] = "raster: entries ",
    [UMSG_RA_PAGE] = "page ",
    [UMSG_RA_OF] = " of ",
    [UMSG_RA_FULL] = "raster: list full, ignored the rest of ",
    [UMSG_SH_USAGE_RM] = "usage: rm <file>\n",
    [UMSG_SH_RM_FAILED] = "rm: could not delete (no such file, a directory, or a program has it open): ",
    [UMSG_SH_USAGE_RMDIR] = "usage: rmdir <dir>\n",
    [UMSG_SH_RMDIR_FAILED] = "rmdir: could not delete (no such directory, not empty, or someone's current directory): ",
    [UMSG_SH_USAGE_CP] = "usage: cp <file> <new file>\n",
    [UMSG_SH_USAGE_MV] = "usage: mv <file or directory> <new name>\n",
    [UMSG_SH_COPY_CANNOT_OPEN] = ": cannot open: ",
    [UMSG_SH_COPY_CANNOT_CREATE] = ": cannot create (no disk, path missing, or a directory): ",
    [UMSG_SH_COPY_WRITE_FAILED] = ": write failed (disk full?): ",
    [UMSG_SH_COPY_SAME] = ": the destination is the source itself or a file in use\n",
    [UMSG_SH_MV_KEPT_SOURCE] = "mv: copied, but could not delete the original: ",
    [UMSG_SH_MV_FAILED] = ": cannot move (file in use, a directory, a directory into itself, or a name the disk cannot hold): ",
    [UMSG_RA_PICK_TITLE] = ": pick a file",
    [UMSG_RA_PICK_HINT] = "Arrows or mouse to pick, Enter or click to start, Esc to go back",
    [UMSG_RA_PICK_FOUND] = "raster: files to pick: ",
    [UMSG_RA_PICK_NONE] = "raster: no file of this kind on the disk: ",
    [UMSG_RA_BACK_LABEL] = "back",
    [UMSG_RA_BACK_DESC] = "back to the programs",
};

/* Compile-time check: the table must reach exactly UMSG_COUNT entries (its
   size is set by the highest designated initializer). Fails to compile
   (negative array size) if an ID was added at the end of the enum without a
   text. C99 has no _Static_assert. A gap in the middle is caught at run time
   by the "(?)" fallback. */
typedef char umsg_table_size_check[
    (sizeof(g_umsgs) / sizeof(g_umsgs[0]) == UMSG_COUNT) ? 1 : -1];

const char *msg(umsg_id_t id) {
    if ((unsigned)id >= (unsigned)UMSG_COUNT) return UMSG_FALLBACK;
    const char *s = g_umsgs[id];
    return s ? s : UMSG_FALLBACK;
}
