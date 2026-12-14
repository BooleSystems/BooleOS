// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/raster.c - Raster, the launcher of Phase 28-B (docs/graphics.md).
   A grid of tiles on the framebuffer, one per program. Arrows or the mouse
   pick a tile, Enter or a left click runs it, Esc leaves. While a program
   runs, Raster gives the screen back to the console, waits for the program,
   asks for a key and takes the screen again.

   The tiles are data, not code: Raster reads the system list raster.apps
   (in the ramfs, from user/raster.apps) and then /apps.txt on the disk, where
   anyone can add a program without rebuilding anything. Each line is
   "program|label|description|arguments" (docs/graphics.md). A {.ext} in
   the arguments makes Raster show the disk's files ending in .ext as tiles
   first, and run the program with the one picked (DOOM and its WADs). The grid takes as many
   columns and rows as the screen holds; more tiles than that go on further
   pages (PgUp/PgDn, arrows past the edge, or the < > buttons).

   Everything is drawn into a back buffer in .bss and copied to the screen
   with SYS_FB_BLIT, only the part that changed. The font is the console's
   (kernel/drivers/font_data.c, built into this program too). */
#include "lib/booleos.h"
#include "lib/messages.h"
#include "drivers/font.h"
#include "version.h"

NOS_APP_INFO("Raster", BOOLEOS_VERSION, NOS_REQ_SCREEN);

#define MAX_W 1280
#define MAX_H 1024

/* colors, 0x00RRGGBB */
#define C_DESKTOP   0x00203040u
#define C_TITLEBAR  0x00304a68u
#define C_TITLE     0x00ffffffu
#define C_TILE      0x00384858u
#define C_TILE_SEL  0x00d08030u
#define C_BORDER    0x00708090u
#define C_LABEL     0x00ffffffu
#define C_DESC      0x00c0c8d0u
#define C_HINT      0x00a0a8b0u
#define C_CUR_EDGE  0x00000000u
#define C_CUR_FILL  0x00ffffffu

#define TITLE_H     48
#define HINT_H      80      /* the hint line and the page buttons, at the bottom */
#define TILE_W      240
#define TILE_H      128
#define TILE_GAP    32
#define MARGIN      32      /* at least this much desktop left and right of the grid */
#define BTN_W       48      /* the < and > page buttons */
#define BTN_H       48

#define MAX_TILES   64      /* the exit tile included */
#define PROG_MAX    31
#define LABEL_MAX   12      /* what fits on a tile at scale 3 */
#define DESC_MAX    38      /* at scale 1 */
#define LIST_MAX    4096    /* bytes read from one list file */
#define ARGS_MAX    63
#define EXT_MAX     8       /* the .ext of {.ext}, dot included */

static uint32_t back[MAX_W * MAX_H];
static int scr_w, scr_h;

typedef struct {
    char prog[PROG_MAX + 1];    /* exec name; "" = leave Raster */
    char label[LABEL_MAX + 1];
    char desc[DESC_MAX + 1];
    char args[ARGS_MAX + 1];    /* "" = none; {.ext} = a file picked from the disk */
} tile_t;

static tile_t tiles[MAX_TILES];
static int ntiles;

static int cols, rows, per_page, npages, page;
static char title[LABEL_MAX + 24];   /* the title bar: "Raster", or "<label>: pick a file" */
static umsg_id_t hint_id = UMSG_RA_HINT;
static int grid_x, grid_y;   /* top-left of the first tile of a page */

static void out(const char *s) { nos_write(1, s, (unsigned)strlen(s)); }

/* ── drawing into the back buffer ─────────────────────────────── */

static void fill(int x, int y, int w, int h, uint32_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > scr_w) w = scr_w - x;
    if (y + h > scr_h) h = scr_h - y;
    for (int j = 0; j < h; j++) {
        uint32_t *row = &back[(y + j) * scr_w + x];
        for (int i = 0; i < w; i++) row[i] = c;
    }
}

static void frame(int x, int y, int w, int h, int t, uint32_t c) {
    fill(x, y, w, t, c);
    fill(x, y + h - t, w, t, c);
    fill(x, y, t, h, c);
    fill(x + w - t, y, t, h, c);
}

static int text_width(const char *s, int scale) {
    return (int)strlen(s) * (FONT_W + 1) * scale;
}

static void text(int x, int y, const char *s, int scale, uint32_t fg) {
    for (; *s; s++, x += (FONT_W + 1) * scale) {
        const uint8_t *g = font_glyph((unsigned char)*s);
        for (int r = 0; r < FONT_H; r++)
            for (int col = 0; col < FONT_W; col++)
                if (g[r] & (0x10 >> col))
                    fill(x + col * scale, y + r * scale, scale, scale, fg);
    }
}

/* ── copying to the screen ────────────────────────────────────── */

static void present(int x, int y, int w, int h) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > scr_w) w = scr_w - x;
    if (y + h > scr_h) h = scr_h - y;
    if (w <= 0 || h <= 0) return;
    fb_rect_t r = { x, y, (uint32_t)w, (uint32_t)h, (uint32_t)scr_w, 0 };
    nos_fb_blit(&r, &back[y * scr_w + x]);
}

/* ── the list of tiles ──────────────────────────────────────── */

static void copy_field(char *dst, int max, const char *from, const char *to) {
    while (from < to && (*from == ' ' || *from == '\t')) from++;
    while (to > from && (to[-1] == ' ' || to[-1] == '\t' || to[-1] == '\r')) to--;
    int n = 0;
    while (from < to && n < max) dst[n++] = *from++;
    dst[n] = '\0';
}

static void put_dec(unsigned v) {
    char b[16];
    out(nos_uitoa(v, b, sizeof b));
}

/* Adds the lines of one list file. A missing file is not an error: the
   disk list exists only once someone writes it. Returns the tiles added. */
static int load_list(const char *path) {
    static char buf[LIST_MAX];
    int fd = nos_open(path);
    if (fd < 0) return 0;
    int len = 0;
    for (;;) {
        int r = nos_read(fd, buf + len, (unsigned)(LIST_MAX - 1 - len));
        if (r <= 0) break;
        len += r;
        if (len >= LIST_MAX - 1) break;
    }
    nos_close(fd);
    buf[len] = '\0';

    int added = 0;
    const char *p = buf;
    while (*p) {
        const char *end = p;
        while (*end && *end != '\n') end++;
        const char *q = p;
        while (q < end && (*q == ' ' || *q == '\t')) q++;
        if (q < end && *q != '#' && *q != '\r') {
            if (ntiles >= MAX_TILES - 1) {           /* one place stays for exit */
                out(msg(UMSG_RA_FULL)); out(path); out("\n");
                break;
            }
            const char *bar1 = q, *bar2, *bar3;
            while (bar1 < end && *bar1 != '|') bar1++;
            bar2 = bar1 < end ? bar1 + 1 : end;
            while (bar2 < end && *bar2 != '|') bar2++;
            bar3 = bar2 < end ? bar2 + 1 : end;
            while (bar3 < end && *bar3 != '|') bar3++;
            tile_t *t = &tiles[ntiles];
            copy_field(t->prog, PROG_MAX, q, bar1);
            copy_field(t->label, LABEL_MAX, bar1 < end ? bar1 + 1 : end, bar2);
            copy_field(t->desc, DESC_MAX, bar2 < end ? bar2 + 1 : end, bar3);
            copy_field(t->args, ARGS_MAX, bar3 < end ? bar3 + 1 : end, end);
            if (t->prog[0]) {
                if (!t->label[0]) copy_field(t->label, LABEL_MAX, t->prog, t->prog + strlen(t->prog));
                ntiles++;
                added++;
            }
        }
        p = *end ? end + 1 : end;
    }
    return added;
}

/* The last tile, which leaves the grid: exit, or back from a file pick. */
static void add_leave_tile(umsg_id_t label, umsg_id_t desc) {
    tile_t *t = &tiles[ntiles++];
    t->prog[0] = '\0';
    t->args[0] = '\0';
    copy_field(t->label, LABEL_MAX, msg(label), msg(label) + strlen(msg(label)));
    copy_field(t->desc, DESC_MAX, msg(desc), msg(desc) + strlen(msg(desc)));
}

static void load_tiles(void) {
    ntiles = 0;
    load_list("raster.apps");      /* ramfs: the system programs */
    load_list("/apps.txt");        /* disk: whatever the user added */
    add_leave_tile(UMSG_RA_EXIT_LABEL, UMSG_RA_EXIT_DESC);   /* always last */
}

/* ── layout ───────────────────────────────────────────────────── */

/* As many columns and rows as the screen holds, at least one of each. */
static void layout(void) {
    cols = (scr_w - 2 * MARGIN + TILE_GAP) / (TILE_W + TILE_GAP);
    rows = (scr_h - TITLE_H - HINT_H - 2 * TILE_GAP + TILE_GAP) / (TILE_H + TILE_GAP);
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;
    if (ntiles < cols) cols = ntiles;
    per_page = cols * rows;
    npages = (ntiles + per_page - 1) / per_page;
    int used_rows = (ntiles + cols - 1) / cols;
    if (used_rows > rows) used_rows = rows;
    grid_x = (scr_w - (cols * TILE_W + (cols - 1) * TILE_GAP)) / 2;
    grid_y = TITLE_H + (scr_h - TITLE_H - HINT_H - (used_rows * TILE_H + (used_rows - 1) * TILE_GAP)) / 2;
}

static int page_of(int i) { return i / per_page; }

static void tile_rect(int i, int *x, int *y) {
    int k = i % per_page;
    *x = grid_x + (k % cols) * (TILE_W + TILE_GAP);
    *y = grid_y + (k / cols) * (TILE_H + TILE_GAP);
}

static int tile_at(int px, int py) {
    int first = page * per_page;
    for (int i = first; i < ntiles && i < first + per_page; i++) {
        int x, y;
        tile_rect(i, &x, &y);
        if (px >= x && px < x + TILE_W && py >= y && py < y + TILE_H) return i;
    }
    return -1;
}

/* The page buttons sit in the hint area, at the left and right edges. */
static void button_rect(int which, int *x, int *y) {   /* -1 = previous, 1 = next */
    *x = which < 0 ? MARGIN : scr_w - MARGIN - BTN_W;
    *y = scr_h - HINT_H + (HINT_H - BTN_H) / 2;
}

static int button_at(int px, int py) {
    if (npages < 2) return 0;
    for (int which = -1; which <= 1; which += 2) {
        int x, y;
        button_rect(which, &x, &y);
        if (px >= x && px < x + BTN_W && py >= y && py < y + BTN_H) return which;
    }
    return 0;
}

static void draw_tile(int i, int selected) {
    int x, y;
    tile_rect(i, &x, &y);
    fill(x, y, TILE_W, TILE_H, selected ? C_TILE_SEL : C_TILE);
    frame(x, y, TILE_W, TILE_H, 2, C_BORDER);
    const tile_t *t = &tiles[i];
    text(x + (TILE_W - text_width(t->label, 3)) / 2, y + 32, t->label, 3, C_LABEL);
    text(x + (TILE_W - text_width(t->desc, 1)) / 2, y + 84, t->desc, 1, C_DESC);
}

static void draw_button(int which) {
    int x, y;
    button_rect(which, &x, &y);
    int live = which < 0 ? page > 0 : page < npages - 1;
    fill(x, y, BTN_W, BTN_H, live ? C_TILE : C_DESKTOP);
    frame(x, y, BTN_W, BTN_H, 2, C_BORDER);
    const char *g = which < 0 ? "<" : ">";
    text(x + (BTN_W - text_width(g, 3)) / 2, y + (BTN_H - FONT_H * 3) / 2, g, 3,
         live ? C_LABEL : C_BORDER);
}

static int append(char *dst, int n, int size, const char *src) {
    while (*src && n < size - 1) dst[n++] = *src++;
    dst[n] = '\0';
    return n;
}

static void draw_all(int sel) {
    fill(0, 0, scr_w, scr_h, C_DESKTOP);
    fill(0, 0, scr_w, TITLE_H, C_TITLEBAR);
    text(16, (TITLE_H - FONT_H * 3) / 2, title, 3, C_TITLE);
    const char *ver = BOOLEOS_SHORT_BANNER;
    text(scr_w - 16 - text_width(ver, 2), (TITLE_H - FONT_H * 2) / 2, ver, 2, C_TITLE);
    int first = page * per_page;
    for (int i = first; i < ntiles && i < first + per_page; i++) draw_tile(i, i == sel);
    const char *hint = msg(npages > 1 && hint_id == UMSG_RA_HINT ? UMSG_RA_HINT_PAGES : hint_id);
    int scale = text_width(hint, 2) <= scr_w - 2 * (MARGIN + BTN_W + 16) ? 2 : 1;
    int hy = scr_h - HINT_H + (HINT_H - FONT_H * scale) / 2;
    if (npages > 1) {
        char pg[32], nb[12];
        int n = 0;
        n = append(pg, n, sizeof pg, msg(UMSG_RA_PAGE));
        n = append(pg, n, sizeof pg, nos_uitoa((unsigned)page + 1, nb, sizeof nb));
        n = append(pg, n, sizeof pg, msg(UMSG_RA_OF));
        append(pg, n, sizeof pg, nos_uitoa((unsigned)npages, nb, sizeof nb));
        text((scr_w - text_width(pg, 2)) / 2, hy - FONT_H * 2 - 4, pg, 2, C_HINT);
        hy += FONT_H;
        draw_button(-1);
        draw_button(1);
    }
    text((scr_w - text_width(hint, scale)) / 2, hy, hint, scale, C_HINT);
}

/* ── mouse pointer: drawn over the screen, never into the back buffer ── */

#define CUR_W 11
#define CUR_H 16
/* 0 = clear, 1 = edge, 2 = fill */
static const char cursor_shape[CUR_H][CUR_W + 1] = {
    "1          ",
    "11         ",
    "121        ",
    "1221       ",
    "12221      ",
    "122221     ",
    "1222221    ",
    "12222221   ",
    "122222221  ",
    "1222222221 ",
    "12222211111",
    "1221221    ",
    "121 1221   ",
    "11  1221   ",
    "1    1221  ",
    "     111   ",
};
static uint32_t cur_buf[CUR_W * CUR_H];
static int cur_x, cur_y, cur_shown;

static void cursor_hide(void) {
    if (cur_shown) present(cur_x, cur_y, CUR_W, CUR_H);
    cur_shown = 0;
}

static void cursor_show(void) {
    int w = CUR_W, h = CUR_H;
    if (cur_x + w > scr_w) w = scr_w - cur_x;
    if (cur_y + h > scr_h) h = scr_h - cur_y;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            char c = cursor_shape[j][i];
            uint32_t under = back[(cur_y + j) * scr_w + cur_x + i];
            cur_buf[j * CUR_W + i] = c == '1' ? C_CUR_EDGE : c == '2' ? C_CUR_FILL : under;
        }
    fb_rect_t r = { cur_x, cur_y, (uint32_t)w, (uint32_t)h, CUR_W, 0 };
    nos_fb_blit(&r, cur_buf);
    cur_shown = 1;
}

/* ── main loop ────────────────────────────────────────────────── */

static void redraw_tile(int i, int selected) {
    int x, y;
    tile_rect(i, &x, &y);
    draw_tile(i, selected);
    present(x, y, TILE_W, TILE_H);
}

/* A new page: the whole screen is drawn again, and the serial log says
   which page it is (the test reads it). */
static void show_page(int sel) {
    cursor_hide();
    page = page_of(sel);
    draw_all(sel);
    present(0, 0, scr_w, scr_h);
    out("raster: "); out(msg(UMSG_RA_PAGE)); put_dec((unsigned)page + 1);
    out(msg(UMSG_RA_OF)); put_dec((unsigned)npages); out("\n");
}

static int take_screen(int sel) {
    if (nos_fb_take(1) < 0) return -1;
    draw_all(sel);
    present(0, 0, scr_w, scr_h);
    cursor_show();
    return 0;
}

/* Drops the events queued so far (the keys the program before us read
   end with key-ups we must not act on). Done before the prompt or the
   screen that asks for a key, so a key pressed after it is never lost. */
static void flush_input(void) {
    input_event_t ev;
    nos_input_event(&ev, INPUT_EV_FLUSH);
}

static void wait_key(void) {
    input_event_t ev;
    for (;;) {
        if (nos_input_event(&ev, INPUT_EV_BLOCK) != 1) return;
        if (ev.type == INPUT_EV_KEY_DOWN || ev.type == INPUT_EV_BUTTON_DOWN) return;
    }
}

/* Runs tile i with the console on the screen; returns when the user is
   back. 0 = Raster has the screen again, -1 = it could not take it back.
   arg is what the program gets ("" for none). */
static int run_tile(int i, int sel, const char *arg) {
    const char *prog = tiles[i].prog;
    nos_fb_take(0);
    int pid = nos_exec(prog, arg);
    if (pid < 0) {
        out(msg(UMSG_RA_EXEC_FAILED)); out(prog); out("\n");
    } else {
        out(msg(UMSG_RA_RUNNING)); out(prog);
        if (arg[0]) { out(" "); out(arg); }
        out("\n");
        nos_wait(pid);
    }
    flush_input();
    out(msg(UMSG_RA_PRESS_KEY));
    wait_key();
    return take_screen(sel);
}

/* Moves through the grid until a tile is run: its number, or -2 when the
   user leaves (Esc, Super alone). *selp is where the selection starts and
   ends. */
static int choose(int *selp) {
    int sel = *selp;
    input_event_t ev;
    int super_alone = 0;   /* Super is down and no other key went down since */
    for (;;) {
        if (nos_input_event(&ev, INPUT_EV_BLOCK) != 1) { *selp = sel; return -2; }
        int next = sel, run = -1;
        /* The Super key pressed and released alone closes Raster, like Esc
           (it also opens it from anywhere: kernel/launcher.h). */
        if (ev.type == INPUT_EV_KEY_DOWN)
            super_alone = (ev.code == KEY_LEFTMETA || ev.code == KEY_RIGHTMETA) &&
                          !(ev.modifiers & ~(uint32_t)INPUT_MOD_META);
        else if (ev.type == INPUT_EV_BUTTON_DOWN)
            super_alone = 0;
        else if (ev.type == INPUT_EV_KEY_UP && super_alone &&
                 (ev.code == KEY_LEFTMETA || ev.code == KEY_RIGHTMETA)) {
            out(msg(UMSG_RA_SUPER));
            run = -2;
        }
        if (ev.type == INPUT_EV_KEY_DOWN) {
            switch (ev.code) {
            case KEY_ESC:   run = -2; break;
            case KEY_LEFT:     if (sel > 0) next = sel - 1; break;
            case KEY_RIGHT:    if (sel + 1 < ntiles) next = sel + 1; break;
            case KEY_UP:       if (sel >= cols) next = sel - cols; break;
            case KEY_DOWN:
                if (sel + cols < ntiles) next = sel + cols;
                else if (page_of(ntiles - 1) > page) next = ntiles - 1;   /* short last row */
                break;
            case KEY_PAGEUP:   if (page > 0) next = (page - 1) * per_page; break;
            case KEY_PAGEDOWN: if (page < npages - 1) next = (page + 1) * per_page; break;
            case KEY_HOME:     next = 0; break;
            case KEY_END:      next = ntiles - 1; break;
            case KEY_ENTER: run = sel; break;
            default: break;
            }
        } else if (ev.type == INPUT_EV_MOVE) {
            cursor_hide();
            cur_x += ev.dx;
            cur_y += ev.dy;
            if (cur_x < 0) cur_x = 0;
            if (cur_y < 0) cur_y = 0;
            if (cur_x > scr_w - 1) cur_x = scr_w - 1;
            if (cur_y > scr_h - 1) cur_y = scr_h - 1;
            int t = tile_at(cur_x, cur_y);
            if (t >= 0) next = t;
        } else if (ev.type == INPUT_EV_BUTTON_DOWN && ev.code == BTN_LEFT) {
            int t = tile_at(cur_x, cur_y);
            int b = button_at(cur_x, cur_y);
            if (t >= 0) { next = t; run = t; }
            else if (b < 0 && page > 0) next = (page - 1) * per_page;
            else if (b > 0 && page < npages - 1) next = (page + 1) * per_page;
        }
        if (next != sel) {
            if (page_of(next) != page) {
                sel = next;
                show_page(sel);
            } else {
                cursor_hide();
                redraw_tile(sel, 0);
                redraw_tile(next, 1);
                sel = next;
            }
        }
        if (!cur_shown) cursor_show();
        if (run != -1) { *selp = sel; return run; }
    }
}

/* ── picking a file for a tile ({.ext} in its arguments) ────────── */

static tile_t saved[MAX_TILES];

static const char *find_char(const char *s, char c) {
    for (; *s; s++) if (*s == c) return s;
    return 0;
}

static int ends_with(const char *name, const char *ext) {
    size_t n = strlen(name), e = strlen(ext);
    if (n <= e) return 0;
    for (size_t k = 0; k < e; k++) {
        char a = name[n - e + k], b = ext[k];
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
        if (a != b) return 0;
    }
    return 1;
}

/* The files of the top directory whose names end in ext become the tiles
   (label: the name without ext, description: the whole name), with "back"
   last: the boot image's files first (the Freedoom WAD BooleOS ships), then
   the disk's. Returns how many files were found. */
static int file_tiles(const tile_t *owner, const char *ext) {
    ntiles = 0;
    nos_dirent_t ent;
    for (uint32_t idx = 0; ntiles < MAX_TILES - 1; idx++) {
        ent.size = sizeof ent;
        if (nos_dir_read("/", idx, &ent) != 1) break;
        if (ent.type != NOS_FILE_REGULAR) continue;
        if (!ends_with(ent.name, ext) || strlen(ent.name) > ARGS_MAX) continue;
        tile_t *t = &tiles[ntiles++];
        copy_field(t->prog, PROG_MAX, owner->prog, owner->prog + strlen(owner->prog));
        const char *stem_end = ent.name + strlen(ent.name) - strlen(ext);
        copy_field(t->label, LABEL_MAX, ent.name, stem_end);
        copy_field(t->desc, DESC_MAX, ent.name, ent.name + strlen(ent.name));
        copy_field(t->args, ARGS_MAX, ent.name, ent.name + strlen(ent.name));
    }
    int found = ntiles;
    add_leave_tile(UMSG_RA_BACK_LABEL, UMSG_RA_BACK_DESC);
    return found;
}

/* arg = the tile's arguments with {.ext} replaced by file. */
static void fill_args(char *arg, int size, const char *tmpl, const char *file) {
    int n = 0;
    const char *open = find_char(tmpl, '{');
    const char *close = open ? find_char(open, '}') : 0;
    if (!close) { append(arg, 0, size, tmpl); return; }
    while (tmpl < open && n < size - 1) arg[n++] = *tmpl++;
    arg[n] = '\0';
    n = append(arg, n, size, file);
    append(arg, n, size, close + 1);
}

/* Runs tile i. For a tile with {.ext} it first asks for the file: none
   found says so on the console, one is taken as it is, more are shown as
   tiles. Same return as run_tile(). */
static int start_tile(int i, int sel) {
    const tile_t *t = &tiles[i];
    const char *open = find_char(t->args, '{');
    const char *close = open ? find_char(open, '}') : 0;
    if (!close || close - open - 1 > EXT_MAX || close - open < 2)
        return run_tile(i, sel, t->args);

    char ext[EXT_MAX + 1], file[ARGS_MAX + 1], arg[ARGS_MAX + 1];
    copy_field(ext, EXT_MAX, open + 1, close);
    tile_t owner = *t;
    int old_n = ntiles;
    memcpy(saved, tiles, sizeof saved);

    int found = file_tiles(&owner, ext);
    out(msg(UMSG_RA_PICK_FOUND)); put_dec((unsigned)found); out(" "); out(ext); out("\n");
    int picked = -2;
    if (found == 1) {
        picked = 0;
    } else if (found > 1) {
        int n = append(title, 0, sizeof title, owner.label);
        append(title, n, sizeof title, msg(UMSG_RA_PICK_TITLE));
        hint_id = UMSG_RA_PICK_HINT;
        layout();
        int psel = 0;
        show_page(psel);
        cursor_show();
        picked = choose(&psel);
        if (picked >= 0 && !tiles[picked].prog[0]) picked = -2;   /* back */
    }
    if (picked >= 0) copy_field(file, ARGS_MAX, tiles[picked].args, tiles[picked].args + strlen(tiles[picked].args));

    memcpy(tiles, saved, sizeof saved);
    ntiles = old_n;
    append(title, 0, sizeof title, msg(UMSG_RA_TITLE));
    hint_id = UMSG_RA_HINT;
    layout();
    page = page_of(sel);

    if (found == 0) {             /* say so on the console, like a program would */
        nos_fb_take(0);
        out(msg(UMSG_RA_PICK_NONE)); out(ext); out("\n");
        flush_input();
        out(msg(UMSG_RA_PRESS_KEY));
        wait_key();
        return take_screen(sel);
    }
    if (picked < 0) return take_screen(sel);
    fill_args(arg, sizeof arg, owner.args, file);
    return run_tile(i, sel, arg);
}

void _start(void) {
    fb_info_t fi;
    if (nos_fb_info(&fi) < 0) { out(msg(UMSG_RA_NO_FB)); nos_exit(1); }
    if (fi.width > MAX_W || fi.height > MAX_H) { out(msg(UMSG_RA_TOO_BIG)); nos_exit(1); }
    scr_w = (int)fi.width;
    scr_h = (int)fi.height;
    append(title, 0, sizeof title, msg(UMSG_RA_TITLE));

    load_tiles();
    layout();

    int sel = 0;
    cur_x = scr_w / 2;
    cur_y = scr_h / 2;
    flush_input();   /* the Enter that started us */
    if (take_screen(sel) < 0) { out(msg(UMSG_RA_BUSY)); nos_exit(1); }
    /* With the screen taken this goes to the serial log only, not to the
       console behind the picture. */
    out(msg(UMSG_RA_LIST)); put_dec((unsigned)ntiles);
    out(", "); put_dec((unsigned)cols); out("x"); put_dec((unsigned)rows);
    out(" per page, pages "); put_dec((unsigned)npages); out("\n");

    for (;;) {
        int run = choose(&sel);
        if (run == -2 || !tiles[run].prog[0]) break;
        if (start_tile(run, sel) < 0) { out(msg(UMSG_RA_BUSY)); nos_exit(1); }
    }
    out(msg(UMSG_RA_BYE));   /* before giving the screen back: serial only */
    nos_fb_take(0);
    nos_exit(0);
}
