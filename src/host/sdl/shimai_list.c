/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* shimai: the games list.  The games are folders in Games\ beside Shimai Engine; "Add game"
 * copies one there (the original is never touched), leaving out the files no game needs, and
 * tidies the copy as the player does (sh_tidy).
 *
 * The screen is drawn as a PC-98 intro of the time would be: 640x400 in one palette of 16
 * colours (the most-used colours of the screen, by median cut, and five fixed ones), with an
 * ordered dither; behind everything Runaway City's night skyline, baked into the program
 * (skyline.h), so it is always there; on it pieces of the games installed, each in its picture's
 * own colours: the chosen game's art in a diamond and its logo (Runaway City's animated, as its
 * title plays it).  Apart from the skyline, nothing of a game that isn't installed is shown.  The text is JAST.FNT, the games' font (beside Shimai Engine), with a western
 * backslash in place of its yen sign.  The music: a tune of one of the games installed, picked
 * at start-up (The Three Sisters' Story's SS_09, Season of the Sakura's SK_09, Runaway City's
 * MT_07), in the mode chosen for that game.
 *
 * Keys: up / down choose, Enter plays, F1 the options (the music mode), F2 the info screen (the
 * version, who made it, the credits), Insert adds a
 * game (or drop its folder on the window), Delete removes one, Esc quits. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#ifdef _WIN32
#define COBJMACROS
#include <windows.h>
#include <shobjidl.h>
#include <direct.h>
#include <io.h>
#include <SDL_syswm.h>
#define make_dir(p) _mkdir(p)
#define remove_dir(p) _rmdir(p)
#define chmod _chmod
#define S_IRUSR _S_IREAD
#define S_IWUSR _S_IWRITE
#else
#include <dirent.h>
#include <unistd.h>
#define make_dir(p) mkdir(p, 0777)
#define remove_dir(p) rmdir(p)
#endif
#include "shimai.h"
#include "../sh_tidy.h"
#include "../sh_version.h"
#include "../../core/sh_gra.h"
#include "../../core/sh_clean.h"
#include "skyline.h"                  /* Runaway City's night skyline, baked in */

#define W 640
#define H 400
#define MAX_GAMES 24
#define ROWS 5                       /* titles shown at once */
#define ART 232                      /* the diamond's picture, square */
#define ART_R 112                    /* the diamond's half-diagonal */
#define ART_X (124 - ART / 2)        /* where the picture's top-left goes */
#define ART_Y (186 - ART / 2)

/* the games' kinds */
enum { G_3SIS, G_3SIS10, G_SAKURA, G_RUNAWAY };

/* the palette's fixed colours */
#define C_BLACK  0
#define C_VIOLET 12
#define C_PINK   13
#define C_GOLD   14
#define C_WHITE  15

typedef struct { sh_u8 *rgb, *mask; int w, h; } layer;

typedef struct {
    char   dir[260];                 /* its folder's name in Games\ */
    char   path[1400];
    char   label[96];                /* its title (and folder, when two share a title) */
    int    kind;
    sh_files *files;
    int    modes;                    /* the music modes it can play (1 << SH_MUSIC_*) */
    layer  art;                      /* ART x ART, or none */
    layer  logo[8];                  /* by frame: Runaway City's animated, the others' frame 0 */
    int    nseq;                     /* Runaway City: the animation's steps */
    sh_u8  seq[SH_ANIM_STEPS];
    sh_u16 delay[SH_ANIM_STEPS];
} game;

/* a window over the list */
enum { D_NONE, D_ADD, D_OPTIONS, D_REMOVE, D_MESSAGE, D_COPY, D_INFO };
enum { R_TEXT, R_MODES, R_GREY };

typedef struct {
    int    kind;
    char   title[64];
    int    nrows;
    struct { int type; char label[12]; char value[64]; } row[32];
    int    view, scroll;             /* rows shown at once (0: all), the first shown */
    int    nbut;
    char   but[2][12];
    int    focus;                    /* the row focused, or nrows: the buttons */
    int    button;
    int    mode, modes;              /* the music mode chosen, those offered */
    /* where things were drawn, for the mouse */
    int    mode_x[SH_MUSIC_MODES], mode_w[SH_MUSIC_MODES], modes_y, but_x[2], but_w[2], but_y;
    int    game;                     /* D_OPTIONS / D_REMOVE: which */
} dialog;

static struct {
    game   g[MAX_GAMES];
    int    n, sel, top, scanned;
    char   games_dir[1100];
    sh_u8  font[4096];
    sh_u8  bg[W * H * 3], work[W * H * 3], cover[W * H], idx[W * H];
    sh_u8  pal[16][3];
    Uint32 pal32[16];
    sh_u8  lut[32768];
    layer  skyline;
    int    built;                    /* the background drawn for this selection (-1: none) */
    int    title_x;                  /* the heading's left edge (姉妹 COLLECTION lines up with it) */
    int    pal_ok;                   /* the palette made (for this scan) */
    int    dx0, dy0, dx1, dy1;       /* the window drawn over the list, if any */
    int    logo_x, logo_y;
    Uint64 t0;
    dialog d;
    int    music_kind;               /* the tune picked at start-up: G_3SIS, G_SAKURA, G_RUNAWAY, or -1 */
    int    music_on;
    char   want_sel[260];            /* the folder to choose after a rescan */
    /* adding a game */
    char   src[1400], dst[1400];
    sh_files *src_files;
    int    src_game;                 /* SH_GAME_* */
    SDL_Thread *copier;
} L;

/* ---- files and folders ---- */

typedef void (*entry_fn)(void *ctx, const char *name, int is_dir, double size);

static void dir_entries(const char *path, entry_fn fn, void *ctx)
{
    char p[1500];
#ifdef _WIN32
    struct _finddata_t fd;
    intptr_t h;
    snprintf(p, sizeof p, "%s/*", path);
    if ((h = _findfirst(p, &fd)) == -1) return;
    do {
        if (strcmp(fd.name, ".") && strcmp(fd.name, ".."))
            fn(ctx, fd.name, (fd.attrib & _A_SUBDIR) != 0, (double)fd.size);
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
#else
    DIR *d;
    struct dirent *e;
    struct stat st;
    if ((d = opendir(path)) == NULL) return;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(p, sizeof p, "%s/%s", path, e->d_name);
        if (stat(p, &st)) continue;
        fn(ctx, e->d_name, S_ISDIR(st.st_mode), (double)st.st_size);
    }
    closedir(d);
#endif
}

static int is_dir(const char *path)
{
    struct stat st;
    return !stat(path, &st) && (st.st_mode & S_IFMT) == S_IFDIR;
}

static void count_fn(void *ctx, const char *name, int dir, double size)
{
    (void)name; (void)dir; (void)size;
    ++*(int *)ctx;
}

static int has_files(const char *path)
{
    int n = 0;
    dir_entries(path, count_fn, &n);
    return n > 0;
}

/* a folder and all in it (the read-only flag the floppy release's files have taken off) */
typedef struct { char path[1500]; int failed; } rm_ctx;

static void rm_fn(void *ctx, const char *name, int dir, double size)
{
    rm_ctx *c = (rm_ctx *)ctx, sub;
    (void)size;
    snprintf(sub.path, sizeof sub.path, "%s/%s", c->path, name);
    sub.failed = 0;
    if (dir) {
        dir_entries(sub.path, rm_fn, &sub);
        if (remove_dir(sub.path)) sub.failed = 1;
    } else if (remove(sub.path)) {
        chmod(sub.path, S_IRUSR | S_IWUSR);
        if (remove(sub.path)) sub.failed = 1;
    }
    c->failed |= sub.failed;
}

static int remove_tree(const char *path)
{
    rm_ctx c;
    snprintf(c.path, sizeof c.path, "%s", path);
    c.failed = 0;
    dir_entries(path, rm_fn, &c);
    if (remove_dir(path)) c.failed = 1;
    return !c.failed;
}

/* the files under a folder, with the tidy's verdict on each */
typedef struct { char rel[600]; double size; } cfile;
typedef struct { cfile *f; int n, cap; double total; int skipped; double skipped_bytes; int game;
                 char root[1400]; } file_list;

static void walk(file_list *l, const char *folder);

typedef struct { file_list *l; const char *folder; } walk_ctx;

static void walk_fn(void *ctx, const char *name, int dir, double size)
{
    walk_ctx *w = (walk_ctx *)ctx;
    char rel[600];
    snprintf(rel, sizeof rel, "%s%s%s", w->folder, *w->folder ? "/" : "", name);
    if (dir) { walk(w->l, rel); return; }
    if (sh_clean_judge(w->l->game, SH_FOR_DESKTOP, w->folder, name, NULL) == SH_CLEAN_REMOVE) {
        w->l->skipped++;
        w->l->skipped_bytes += size;
        return;
    }
    if (w->l->n == w->l->cap) {
        int cap = w->l->cap ? w->l->cap * 2 : 256;
        cfile *f = (cfile *)realloc(w->l->f, (size_t)cap * sizeof *f);
        if (!f) return;
        w->l->f = f;
        w->l->cap = cap;
    }
    snprintf(w->l->f[w->l->n].rel, sizeof w->l->f[w->l->n].rel, "%s", rel);
    w->l->f[w->l->n].size = size;
    w->l->total += size;
    w->l->n++;
}

static void walk(file_list *l, const char *folder)
{
    char path[2100];
    walk_ctx w;
    w.l = l;
    w.folder = folder;
    snprintf(path, sizeof path, "%s%s%s", l->root, *folder ? "/" : "", folder);
    dir_entries(path, walk_fn, &w);
}

/* ---- the copy (on its own thread) ---- */

static struct {
    file_list l;
    SDL_atomic_t done_kb, finished;
    int failed;
    char err[300];
} C;

static void make_dirs(const char *root, const char *rel)
{
    char p[2100];
    size_t i, n = strlen(root);
    snprintf(p, sizeof p, "%s/%s", root, rel);
    for (i = n + 1; p[i]; i++)
        if (p[i] == '/') { p[i] = 0; make_dir(p); p[i] = '/'; }
}

static int SDLCALL copy_thread(void *ud)
{
    static char buf[1 << 16];
    double done = 0;
    int i;
    (void)ud;
    make_dir(L.dst);
    for (i = 0; i < C.l.n && !C.failed; i++) {
        char a[2100], b[2100];
        FILE *in, *out;
        size_t k;
        snprintf(a, sizeof a, "%s/%s", L.src, C.l.f[i].rel);
        snprintf(b, sizeof b, "%s/%s", L.dst, C.l.f[i].rel);
        make_dirs(L.dst, C.l.f[i].rel);
        in = fopen(a, "rb");
        out = in ? fopen(b, "wb") : NULL;
        if (!in || !out) {
            snprintf(C.err, sizeof C.err, "%s can't be %s.", C.l.f[i].rel, in ? "written" : "read");
            C.failed = 1;
        }
        while (!C.failed && (k = fread(buf, 1, sizeof buf, in)) > 0) {
            if (fwrite(buf, 1, k, out) != k) {
                snprintf(C.err, sizeof C.err, "%s can't be written (is the disk full?).", C.l.f[i].rel);
                C.failed = 1;
            }
            done += (double)k;
            SDL_AtomicSet(&C.done_kb, (int)(done / 1024));
        }
        if (in) fclose(in);
        if (out && fclose(out)) C.failed = 1;
    }
    SDL_AtomicSet(&C.finished, 1);
    return 0;
}

/* ---- pictures ---- */

/* a game's picture: its colour indices (free them) and palette */
static sh_u8 *gra_load(const sh_files *g, const char *name, int *w, int *h, sh_u8 pal[16][3])
{
    FILE *f = sh_files_open(g, "GRA/", name, ".GRA");
    sh_u32 len, n;
    sh_u8 *d, *work, *px = NULL;
    sh_gra_info in;
    if (!f || (d = sh_files_load(f, &len)) == NULL) return NULL;
    if (sh_gra_info_read(d, len, &in) == SH_OK && (work = (sh_u8 *)malloc(n = sh_gra_work_size(&in))) != NULL) {
        if (sh_gra_decode(d, len, &in, work, n) == SH_OK && (px = (sh_u8 *)malloc((size_t)in.width * in.height)) != NULL) {
            memcpy(px, work + 2 * in.width, (size_t)in.width * in.height);
            *w = in.width;
            *h = in.height;
            memcpy(pal, in.palette, sizeof in.palette);
        }
        free(work);
    }
    free(d);
    return px;
}

static void layer_free(layer *l)
{
    free(l->rgb); free(l->mask);
    memset(l, 0, sizeof *l);
}

static int layer_new(layer *l, int w, int h)
{
    l->w = w; l->h = h;
    l->rgb = (sh_u8 *)calloc((size_t)w * h, 3);
    l->mask = (sh_u8 *)calloc((size_t)w * h, 1);
    if (!l->rgb || !l->mask) { layer_free(l); return 0; }
    return 1;
}

/* the diamond's picture: part of a picture (x, y, w, h), scaled to ART x ART, in the picture's
 * own 16 colours (scaled smoothly, each pixel is put back to the nearest of them) */
static void art_from(layer *out, const sh_u8 *px, int pw, const sh_u8 pal[16][3],
                     int x0, int y0, int w, int h, int smooth)
{
    int x, y, c;
    if (!layer_new(out, ART, ART)) return;
    for (y = 0; y < ART; y++)
        for (x = 0; x < ART; x++) {
            sh_u8 *o = out->rgb + ((size_t)y * ART + x) * 3;
            if (smooth) {                               /* bilinear */
                double fx = (x + 0.5) * w / ART - 0.5, fy = (y + 0.5) * h / ART - 0.5;
                int ix = (int)floor(fx), iy = (int)floor(fy);
                double ax = fx - ix, ay = fy - iy;
                int xa = ix < 0 ? 0 : ix, xb = ix + 1 >= w ? w - 1 : ix + 1;
                int ya = iy < 0 ? 0 : iy, yb = iy + 1 >= h ? h - 1 : iy + 1;
                for (c = 0; c < 3; c++) {
                    double p00 = pal[px[(size_t)(y0 + ya) * pw + x0 + xa]][c], p01 = pal[px[(size_t)(y0 + ya) * pw + x0 + xb]][c];
                    double p10 = pal[px[(size_t)(y0 + yb) * pw + x0 + xa]][c], p11 = pal[px[(size_t)(y0 + yb) * pw + x0 + xb]][c];
                    o[c] = (sh_u8)((p00 * (1 - ax) + p01 * ax) * (1 - ay) + (p10 * (1 - ax) + p11 * ax) * ay + 0.5);
                }
                {
                    long best = 1L << 30;
                    int k, pick = 0;
                    for (k = 0; k < 16; k++) {
                        long dr = o[0] - pal[k][0], dg = o[1] - pal[k][1], db = o[2] - pal[k][2];
                        long d = dr * dr + dg * dg + db * db;
                        if (d < best) { best = d; pick = k; }
                    }
                    memcpy(o, pal[pick], 3);
                }
            } else {
                int sx = x * w / ART, sy = y * h / ART;
                memcpy(o, pal[px[(size_t)(y0 + sy) * pw + x0 + sx]], 3);
            }
            out->mask[y * ART + x] = 1;
        }
}

/* a logo: the part (x0, y0, w, h) of a picture where mask is set, shrunk by f, each pixel then
 * put back to one of the colours the logo uses, so that it keeps its own */
static void logo_from(layer *out, const sh_u8 *px, int pw, const sh_u8 pal[16][3], const sh_u8 *mask,
                      int x0, int y0, int w, int h, double f)
{
    int used[16] = { 0 }, x, y, i, nw = (int)(w * f), nh = (int)(h * f);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if (mask[y * w + x]) used[px[(size_t)(y0 + y) * pw + x0 + x]] = 1;
    if (!layer_new(out, nw, nh)) return;
    for (y = 0; y < nh; y++)
        for (x = 0; x < nw; x++) {
            int sx0 = (int)(x / f), sx1 = (int)((x + 1) / f), sy0 = (int)(y / f), sy1 = (int)((y + 1) / f);
            double s[3] = { 0, 0, 0 }, m = 0, best = 1e18;
            int n = 0, sx, sy, pick = 0;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sy1 <= sy0) sy1 = sy0 + 1;
            for (sy = sy0; sy < sy1 && sy < h; sy++)
                for (sx = sx0; sx < sx1 && sx < w; sx++) {
                    const sh_u8 *c = pal[px[(size_t)(y0 + sy) * pw + x0 + sx]];
                    s[0] += c[0]; s[1] += c[1]; s[2] += c[2];
                    m += mask[sy * w + sx];
                    n++;
                }
            if (!n) continue;
            for (i = 0; i < 16; i++) {
                double dr = s[0] / n - pal[i][0], dg = s[1] / n - pal[i][1], db = s[2] / n - pal[i][2];
                double d = dr * dr + dg * dg + db * db;
                if (used[i] && d < best) { best = d; pick = i; }
            }
            memcpy(out->rgb + ((size_t)y * nw + x) * 3, pal[pick], 3);
            out->mask[y * nw + x] = m / n > 0.43;
        }
}

/* Runaway City's logo: inside its red outline, the city behind it left out */
static void outline_mask(sh_u8 *mask, const sh_u8 *px, int pw, const sh_u8 pal[16][3], int x0, int y0, int w, int h)
{
    int *stack = (int *)malloc(sizeof(int) * (size_t)w * h * 4 + 16), sp = 0, x, y, i;
    sh_u8 *red = (sh_u8 *)malloc((size_t)w * h);
    if (!stack || !red) { free(stack); free(red); return; }
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            const sh_u8 *c = pal[px[(size_t)(y0 + y) * pw + x0 + x]];
            red[y * w + x] = c[0] > 178 && c[1] < 77 && c[2] < 77;
            mask[y * w + x] = 1;                        /* inside, until reached from the edge */
        }
    for (x = 0; x < w; x++) { stack[sp++] = x; stack[sp++] = (h - 1) * w + x; }
    for (y = 0; y < h; y++) { stack[sp++] = y * w; stack[sp++] = y * w + w - 1; }
    while (sp) {
        i = stack[--sp];
        if (!mask[i] || red[i]) continue;
        mask[i] = 0;
        x = i % w; y = i / w;
        if (y > 0) stack[sp++] = i - w;
        if (y < h - 1) stack[sp++] = i + w;
        if (x > 0) stack[sp++] = i - 1;
        if (x < w - 1) stack[sp++] = i + 1;
    }
    free(stack); free(red);
}

/* Season of the Sakura's logo: SAKU_T is its six lettered tiles cut from the title with the
 * picture between and around them (which lines up with SAKU_P on the title).  Only the tiles
 * are taken, each shrunk on its own, and spaced as on the title: a tile's width and the gap
 * after it kept in the same proportion (72 and 11 pixels there), on a whole-pixel stride.  A
 * tile's 1-pixel border is drawn round its shrunk inside, not shrunk with it (shrinking dropped
 * the right and bottom sides). */
static void sakura_logo(layer *out, const sh_u8 *px, int w, int h, const sh_u8 pal[16][3])
{
    int x0[8], n = 0, x, y, k, tw = 0, stride, S, T;
    sh_u8 *mask;
    for (x = 0; x < w && n < 8; ) {                     /* the tiles' top borders: long runs of one colour */
        int s = x, c = px[x];
        while (x < w && px[x] == c) x++;
        if (x - s >= h / 2 && px[(size_t)(h - 1) * w + s] == c && px[(size_t)(h - 1) * w + x - 1] == c) {
            if (n && x - s != tw) return;               /* tiles all the same width, or not ours */
            tw = x - s; x0[n++] = s;
        }
    }
    if (n < 2 || tw != h) return;
    stride = x0[1] - x0[0];
    for (k = 2; k < n; k++)
        if (x0[k] - x0[k - 1] != stride) return;
    S = (int)(stride * 0.62 + 0.5);                     /* on screen: 51 between tiles, 44 a tile */
    T = (int)((double)S * tw / stride + 0.5);
    if (!(mask = (sh_u8 *)malloc((size_t)tw * h))) return;
    memset(mask, 1, (size_t)tw * h);
    if (layer_new(out, (n - 1) * S + T, T))
        for (k = 0; k < n; k++) {
            layer t;
            const sh_u8 *edge = pal[px[x0[k]]];         /* the border's colour: the tile's corner */
            for (y = 0; y < T; y++)
                for (x = 0; x < T; x++)
                    if (x == 0 || y == 0 || x == T - 1 || y == T - 1) {
                        size_t o = (size_t)y * out->w + k * S + x;
                        memcpy(out->rgb + o * 3, edge, 3);
                        out->mask[o] = 1;
                    }
            logo_from(&t, px, w, pal, mask, x0[k] + 1, 1, tw - 2, h - 2, (T - 2 + 0.01) / (tw - 2));
            if (t.rgb)
                for (y = 0; y < t.h && y < T - 2; y++)
                    for (x = 0; x < t.w && x < T - 2; x++) {
                        size_t o = (size_t)(y + 1) * out->w + k * S + x + 1;
                        memcpy(out->rgb + o * 3, t.rgb + ((size_t)y * t.w + x) * 3, 3);
                        out->mask[o] = 1;
                    }
            layer_free(&t);
        }
    free(mask);
}

static void game_art(game *g)
{
    sh_u8 pal[16][3], *px, *mask;
    int w, h, x, y;
    if (g->kind == G_SAKURA) {
        if ((px = gra_load(g->files, "SAKU_P", &w, &h, pal)) != NULL && w >= 532 && h >= ART)
            art_from(&g->art, px, w, pal, 300, 0, ART, ART, 0);   /* the girls of the title */
        free(px);
        if ((px = gra_load(g->files, "SAKU_T", &w, &h, pal)) != NULL)
            sakura_logo(&g->logo[0], px, w, h, pal);
        free(px);
    } else if (g->kind == G_3SIS || g->kind == G_3SIS10) {
        /* the second scene: Risa on the hero's arm, Emi looking back; Emi's side */
        if ((px = gra_load(g->files, "SE_003", &w, &h, pal)) != NULL && w >= 180 && h >= 180)
            art_from(&g->art, px, w, pal, 0, 0, 180, 180, 1);
        free(px);
        if ((px = gra_load(g->files, "SANSI", &w, &h, pal)) != NULL && w >= 590 && h >= 302
            && (mask = (sh_u8 *)malloc(510 * 207)) != NULL) {
            for (y = 0; y < 207; y++)                    /* the lettering, not the gold corners */
                for (x = 0; x < 510; x++) {
                    const sh_u8 *c = pal[px[(y + 95) * w + x + 80]];
                    int gold = c[0] > 153 && c[1] > 140 && c[2] < 115;
                    mask[y * 510 + x] = c[0] + c[1] + c[2] > 63 && !(gold && x < 40) && x >= 8;
                }
            logo_from(&g->logo[0], px, w, pal, mask, 80, 95, 510, 207, 0.42);
            free(mask);
        }
        free(px);
    } else if (g->kind == G_RUNAWAY) {
        sh_u8 apal[16][3], *a;
        int aw, ah, k, ax = 136, ay = 147, fw = 376, fh = 76, per;
        if ((px = gra_load(g->files, "OP_011", &w, &h, pal)) != NULL && w >= 276 && h >= 200)
            art_from(&g->art, px, w, pal, 44, 0, 232, 200, 0);   /* the city, sketched */
        free(px);
        /* the title's logo, OP_013, with its animation OP_013A0's frames in place */
        g->nseq = 0;
        for (k = 0; k < g->files->n_anims; k++)
            if (!SDL_strcasecmp(g->files->anims[k].name, "op_013a0")) {
                const sh_anim *r = &g->files->anims[k];
                int s;
                ax = r->x; ay = r->y; fw = r->w; fh = r->h;
                for (s = 0; s < r->steps && s < SH_ANIM_STEPS; s++) {
                    g->seq[s] = (sh_u8)(r->frame[s] < 8 ? r->frame[s] : 0);
                    g->delay[s] = r->delay[s] ? r->delay[s] : 12;
                }
                g->nseq = s;
            }
        if (!g->nseq) {                                 /* five frames, 12 ticks each */
            for (k = 0; k < 5; k++) { g->seq[k] = (sh_u8)k; g->delay[k] = 12; }
            g->nseq = 5;
        }
        px = gra_load(g->files, "OP_013", &w, &h, pal);
        a = gra_load(g->files, "OP_013A0", &aw, &ah, apal);
        if (px && w == W && h == H && (mask = (sh_u8 *)malloc(452 * 166)) != NULL) {
            per = a && fh ? ah / fh : 1;
            if (per < 1) per = 1;
            for (k = 0; k < 8; k++) {
                int s, used = k == 0;
                for (s = 0; s < g->nseq; s++) used |= g->seq[s] == k;
                if (!used) continue;
                if (a && fw == aw && ax + fw <= W && ay + fh <= H && (k / per + 1) * fw <= aw
                    && (k % per + 1) * fh <= ah)
                    for (y = 0; y < fh; y++)
                        memcpy(px + (size_t)(ay + y) * W + ax, a + (size_t)((k % per) * fh + y) * aw + (k / per) * fw, (size_t)fw);
                outline_mask(mask, px, W, pal, 96, 66, 452, 166);
                logo_from(&g->logo[k], px, W, pal, mask, 96, 66, 452, 166, 0.5);
            }
            free(mask);
        }
        free(px); free(a);
    }
}

/* ---- the games in Games\ ---- */

static int song_file(const sh_files *f, const char *name)
{
    FILE *fp = sh_files_open(f, "", name, "");
    if (fp) fclose(fp);
    return fp != NULL;
}

/* the music modes a game folder can play: FM always; GS with its .MID files and the user's
 * SC-55mk2 ROMs; PC-98 with its .O files (NAX is Shimai Engine's); CD with the recordings */
static int game_modes(const sh_files *f)
{
    static const char *const songs[3][4] = { { "SS_01.MID", "SS_01.O", "Sis01.mp3" },
                                             { "SK_01.MID", "SK_01.O", "Sos01.mp3" },
                                             { "MT_01.MID", "MT_01.O", "Run01.mp3" } };
    char roms[sizeof P.base + 32];
    int k = f->ver == 3 ? 1 : !strcmp(f->id, "Runaway") ? 2 : 0, m = 1 << SH_MUSIC_FM;
    sprintf(roms, "%sROMs/SC-55mk2", P.base);
    if (song_file(f, songs[k][0]) && has_files(roms)) m |= 1 << SH_MUSIC_GS;
    if (song_file(f, songs[k][1])) m |= 1 << SH_MUSIC_PC98;
    if (song_file(f, songs[k][2])) m |= 1 << SH_MUSIC_CD;
    return m;
}

static int kind_of(const sh_files *f)
{
    if (f->ver == 3) return G_SAKURA;
    if (!strcmp(f->id, "Runaway")) return G_RUNAWAY;
    return !strcmp(f->id, "3SIS-1.0") ? G_3SIS10 : G_3SIS;
}

static void game_free(game *g)
{
    int k;
    layer_free(&g->art);
    for (k = 0; k < 8; k++) layer_free(&g->logo[k]);
    free(g->files);
    memset(g, 0, sizeof *g);
}

static void scan_fn(void *ctx, const char *name, int dir, double size)
{
    game *g;
    (void)ctx; (void)size;
    if (!dir || L.n >= MAX_GAMES) return;
    g = &L.g[L.n];
    memset(g, 0, sizeof *g);
    snprintf(g->dir, sizeof g->dir, "%s", name);
    snprintf(g->path, sizeof g->path, "%s/%s", L.games_dir, name);
    if ((g->files = (sh_files *)malloc(sizeof *g->files)) == NULL) return;
    if (sh_files_open_game(g->files, g->path) != SH_OK) { free(g->files); g->files = NULL; return; }
    g->kind = kind_of(g->files);
    g->modes = game_modes(g->files);
    snprintf(g->label, sizeof g->label, "%s", g->files->title);
    L.n++;
}

/* alphabetical by title (two copies of one game: by folder) */
static int by_title(const void *a, const void *b)
{
    const game *x = (const game *)a, *y = (const game *)b;
    int c = SDL_strcasecmp(x->files->title, y->files->title);
    return c ? c : SDL_strcasecmp(x->dir, y->dir);
}

/* Runaway City's night skyline (its OP_012, rows 40-249), darkened: baked into the program
 * (skyline.h, tools/bake_skyline.py), so it shows whichever games are installed */
static void skyline_make(void)
{
    int x, y;
    if (L.skyline.rgb || !layer_new(&L.skyline, SKYLINE_W, SKYLINE_H)) return;
    for (y = 0; y < SKYLINE_H; y++)
        for (x = 0; x < SKYLINE_W; x++) {
            int i = y * SKYLINE_W + x, k = skyline_px[i >> 1] >> (i & 1 ? 0 : 4) & 15;
            const sh_u8 *c = skyline_pal[k];
            sh_u8 *o = L.skyline.rgb + (size_t)i * 3;
            L.skyline.mask[i] = c[0] + c[1] + c[2] > 46;
            o[0] = (sh_u8)(c[0] * 0.34 + 15); o[1] = (sh_u8)(c[1] * 0.34); o[2] = (sh_u8)(c[2] * 0.34 + 36);
        }
}

static void scan(void)
{
    int i, j;
    for (i = 0; i < L.n; i++) game_free(&L.g[i]);
    L.n = 0;
    skyline_make();
    dir_entries(L.games_dir, scan_fn, NULL);
    qsort(L.g, (size_t)L.n, sizeof L.g[0], by_title);
    for (i = 0; i < L.n; i++) {
        game_art(&L.g[i]);
        for (j = 0; j < L.n; j++)                       /* two of one title: the folders too */
            if (j != i && !strcmp(L.g[j].files->title, L.g[i].files->title)) {
                snprintf(L.g[i].label, sizeof L.g[i].label, "%.40s (%.16s)", L.g[i].files->title, L.g[i].dir);
                break;
            }
    }
    if (L.sel >= L.n) L.sel = L.n ? L.n - 1 : 0;
    for (i = 0; i < L.n && L.want_sel[0]; i++)
        if (!strcmp(L.g[i].dir, L.want_sel)) L.sel = i;
    L.want_sel[0] = 0;
    L.built = -1;
    L.pal_ok = 0;
    L.scanned = 1;
}

/* ---- the 16 colours ---- */

typedef struct { int lo, hi; } box;
static int cut_ch;
static int by_ch(const void *a, const void *b) { return ((const sh_u8 *)a)[cut_ch] - ((const sh_u8 *)b)[cut_ch]; }

/* the k most-used colours of the background (median cut), then the fixed ones; PC-98's 4 bits
 * a component */
static void make_palette(void)
{
    static sh_u8 s[W * H / 3 * 3 + 3];
    box b[16];
    int n = 0, nb = 1, i, k = 11, c;
    for (i = 0; i < W * H; i += 3, n++) memcpy(s + n * 3, L.bg + (size_t)i * 3, 3);
    b[0].lo = 0; b[0].hi = n;
    while (nb < k) {
        int best = -1, bch = 0;
        double bscore = 0;
        for (i = 0; i < nb; i++) {
            int lo[3] = { 255, 255, 255 }, hi[3] = { 0, 0, 0 }, j;
            for (j = b[i].lo; j < b[i].hi; j++)
                for (c = 0; c < 3; c++) {
                    if (s[j * 3 + c] < lo[c]) lo[c] = s[j * 3 + c];
                    if (s[j * 3 + c] > hi[c]) hi[c] = s[j * 3 + c];
                }
            for (c = 0; c < 3; c++) {
                double score = (double)(hi[c] - lo[c]) * (b[i].hi - b[i].lo);
                if (b[i].hi - b[i].lo > 1 && score > bscore) { bscore = score; best = i; bch = c; }
            }
        }
        if (best < 0) break;
        cut_ch = bch;
        qsort(s + b[best].lo * 3, (size_t)(b[best].hi - b[best].lo), 3, by_ch);
        b[nb].hi = b[best].hi;
        b[best].hi = b[nb].lo = (b[best].lo + b[best].hi) / 2;
        nb++;
    }
    memset(L.pal, 0, sizeof L.pal);
    for (i = 0; i < nb; i++) {
        double sum[3] = { 0, 0, 0 };
        int j;
        for (j = b[i].lo; j < b[i].hi; j++) for (c = 0; c < 3; c++) sum[c] += s[j * 3 + c];
        for (c = 0; c < 3; c++) L.pal[1 + i][c] = (sh_u8)(sum[c] / (b[i].hi - b[i].lo) + 0.5);
    }
    {
        static const sh_u8 fixed[4][3] = { { 33, 0, 69 }, { 255, 120, 186 }, { 255, 222, 84 }, { 255, 255, 255 } };
        memcpy(L.pal[C_VIOLET], fixed, sizeof fixed);
    }
    for (i = 0; i < 16; i++) {
        for (c = 0; c < 3; c++) L.pal[i][c] = (sh_u8)((L.pal[i][c] * 15 + 127) / 255 * 17);
        L.pal32[i] = 0xFF000000u | ((Uint32)L.pal[i][0] << 16) | ((Uint32)L.pal[i][1] << 8) | L.pal[i][2];
    }
    for (i = 0; i < 32768; i++) {
        int r = (i >> 10) * 8 + 4, g = ((i >> 5) & 31) * 8 + 4, bl = (i & 31) * 8 + 4, j, pick = 0;
        long best = 1L << 30;
        for (j = 0; j < 16; j++) {
            long dr = r - L.pal[j][0], dg = g - L.pal[j][1], db = bl - L.pal[j][2], d = dr * dr + dg * dg + db * db;
            if (d < best) { best = d; pick = j; }
        }
        L.lut[i] = (sh_u8)pick;
    }
}

static int nearest(int r, int g, int b)
{
    return L.lut[((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3)];
}

/* ---- drawing ---- */

static void rgb_put(int x, int y, int r, int g, int b)
{
    sh_u8 *o;
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    o = L.bg + ((size_t)y * W + x) * 3;
    o[0] = (sh_u8)r; o[1] = (sh_u8)g; o[2] = (sh_u8)b;
}

static void put_cover(int x, int y, int r, int g, int b)
{
    rgb_put(x, y, r, g, b);
    if (x >= 0 && y >= 0 && x < W && y < H) L.cover[y * W + x] = 1;
}

/* 姉妹, drawn for Shimai Engine (16 x 16) */
static const sh_u16 kanji[2][16] = {
    { 0x2010, 0x2010, 0x2000, 0x61FF, 0x4C10, 0xFCFE, 0x4892, 0x4892, 0x5092, 0x9092, 0xA096, 0x6010, 0x3010, 0x4810, 0x8410, 0x0010 },
    { 0x2010, 0x2010, 0x20FE, 0x6010, 0x4C10, 0xFDFF, 0x4810, 0x4838, 0x5054, 0x9092, 0xA111, 0x6010, 0x3010, 0x4810, 0x8410, 0x0000 } };

static double clamp1(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* a glyph row's pixel x (-1..7) set, bold (the row or'd with itself a pixel to the left) */
static int ink(int row, int x) { return x < 0 ? (row & 0x80) != 0 : ((row | (row << 1)) & (0x80 >> x)) != 0; }

/* SHIMAI ENGINE: the font's glyphs at 3 x 3, bold, outlined, a raster-bar gradient through them,
 * each letter as wide as its own strokes and the same gap between every two (the font's fixed
 * 8-pixel cells leave I and M unevenly spaced); 姉妹 beneath */
static void big_title(void)
{
    static const char s[] = "SHIMAI ENGINE";
    enum { SC = 3, TW = 13 * 10 * SC, TH = 16 * SC, Y0 = 10, GAP = 1, SPACE = 5 };
    static sh_u8 m[TH][TW];
    int x, y, i, dx, dy, k, cx = 0, tw, X0;
    memset(m, 0, sizeof m);
    for (i = 0; s[i]; i++) {
        const sh_u8 *g = L.font + (sh_u8)s[i] * 16;
        int lo = 9, hi = -1;                            /* the letter's columns, bold: -1..7 */
        if (s[i] == ' ') { cx += SPACE - GAP; continue; }
        for (y = 0; y < 16; y++)
            for (x = -1; x < 8; x++)
                if (ink(g[y], x)) {
                    if (x < lo) lo = x;
                    if (x > hi) hi = x;
                }
        if (hi < lo) continue;
        if (i) cx += GAP;
        for (y = 0; y < 16; y++)
            for (x = lo; x <= hi; x++) {
                if (ink(g[y], x) && (cx + x - lo + 1) * SC <= TW)
                    for (dy = 0; dy < SC; dy++) for (dx = 0; dx < SC; dx++) m[y * SC + dy][(cx + x - lo) * SC + dx] = 1;
            }
        cx += hi - lo + 1;
    }
    tw = cx * SC;
    X0 = (W - tw) / 2;
    L.title_x = X0;
    for (y = -2; y < TH + 2; y++)                       /* the outline */
        for (x = -2; x < tw + 2; x++) {
            int on = 0;
            for (dy = -2; dy <= 2 && !on; dy++)
                for (dx = -2; dx <= 2 && !on; dx++) {
                    int yy = y + dy, xx = x + dx;
                    on = yy >= 0 && yy < TH && xx >= 0 && xx < tw && m[yy][xx];
                }
            if (on) put_cover(X0 + x, Y0 + y, 15, 5, 36);
        }
    for (y = 0; y < TH; y++) {
        double t = (double)y / (TH - 1), v = clamp1(1.25 - fabs(t - 0.38) * 2.6), hi = clamp1(0.5 - fabs(t - 0.38) * 3) * 0.6;
        double c[3];
        if (v < 0.25) v = 0.25;
        c[0] = v * 1.0 + hi; c[1] = v * 0.86 + hi; c[2] = v * 0.62 + hi;
        if (t > 0.55) { c[1] *= 0.62; c[2] *= 0.82; }
        for (x = 0; x < tw; x++)
            if (m[y][x]) put_cover(X0 + x, Y0 + y, (int)(clamp1(c[0]) * 255), (int)(clamp1(c[1]) * 255), (int)(clamp1(c[2]) * 255));
    }
    for (k = 0; k < 2; k++)                             /* 姉妹, 2 x 2 */
        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++)
                if (kanji[k][y] & (0x8000 >> x))
                    for (dy = 0; dy < 2; dy++) for (dx = 0; dx < 2; dx++)
                        put_cover(X0 + k * 38 + x * 2 + dx, Y0 + TH + 6 + y * 2 + dy, 255, 150, 190);
}

/* the panel's rows: titles shown, and its height */
static int panel_rows(void) { return L.n ? (L.n < ROWS ? L.n : ROWS) : 2; }

#define PX0 258
#define PX1 (W - 18)
#define PY0 170
#define PY1 (PY0 + 30 + panel_rows() * 22)

static void build(void)
{
    static const double stops[5][4] = { { 0.0, 0.02, 0.02, 0.10 }, { 0.35, 0.10, 0.05, 0.28 }, { 0.62, 0.42, 0.12, 0.42 },
                                        { 0.80, 0.95, 0.45, 0.55 }, { 1.0, 1.0, 0.75, 0.55 } };
    const game *g = L.n ? &L.g[L.sel] : NULL;
    sh_u32 r = 3;
    int x, y, k, c;
    memset(L.cover, 0, sizeof L.cover);
    for (y = 0; y < H; y++) {                           /* the sky */
        double t = (double)y / (H - 1), col[3] = { 0, 0, 0 };
        for (k = 0; k < 4; k++)
            if (t >= stops[k][0] && t <= stops[k + 1][0]) {
                double u = (t - stops[k][0]) / (stops[k + 1][0] - stops[k][0]);
                for (c = 0; c < 3; c++) col[c] = stops[k][c + 1] * (1 - u) + stops[k + 1][c + 1] * u;
            }
        for (x = 0; x < W; x++) rgb_put(x, y, (int)(col[0] * 255), (int)(col[1] * 255), (int)(col[2] * 255));
    }
    for (k = 0; k < 90; k++) {                          /* stars */
        int sx, sy;
        r = r * 1103515245u + 12345u; sx = (int)((r >> 8) % W);
        r = r * 1103515245u + 12345u; sy = (int)((r >> 8) % 200);
        r = r * 1103515245u + 12345u;
        if (sy < 64 && sx >= 150 && sx < 490) continue;   /* none on the title */
        if ((r >> 8) % 10 < 7) rgb_put(sx, sy, 204, 217, 255); else rgb_put(sx, sy, 255, 255, 255);
    }
    if (L.skyline.rgb)                                  /* Runaway City's skyline */
        for (y = 0; y < L.skyline.h; y++)
            for (x = 0; x < W; x++)
                if (L.skyline.mask[y * W + x]) {
                    const sh_u8 *s = L.skyline.rgb + ((size_t)y * W + x) * 3;
                    rgb_put(x, H - L.skyline.h - 8 + y, s[0], s[1], s[2]);
                }
    for (y = 384; y < H; y++) for (x = 0; x < W; x++) rgb_put(x, y, 8, 0, 15);
    for (y = 338; y < 378; y++) for (x = 0; x < W; x++) rgb_put(x, y, 5, 0, 20);   /* the scroller's strip */
    {
        static const sh_u8 copper[3][3] = { { 255, 120, 186 }, { 140, 51, 153 }, { 64, 13, 102 } };
        for (k = 0; k < 3; k++)
            for (x = 0; x < W; x++)
                for (c = 0; c < 2; c++) {
                    rgb_put(x, 336 - k * 2 + c, copper[k][0], copper[k][1], copper[k][2]);
                    rgb_put(x, 378 + k * 2 + c, copper[k][0], copper[k][1], copper[k][2]);
                }
    }
    big_title();
    for (y = PY0; y < PY1; y++)                         /* the panel: half-tone over the city */
        for (x = PX0; x < PX1; x++) {
            L.cover[y * W + x] = 1;
            if (!((x + y) & 1)) rgb_put(x, y, 5, 0, 15);
        }
    /* the 16 colours: from what is the same whatever game is chosen, once a scan, so that
     * choosing another game changes nothing else on the screen */
    if (!L.pal_ok) { make_palette(); L.pal_ok = 1; }
    if (g && g->art.rgb) {      /* the game's art in a diamond, outlined; the art itself goes on
                                   after the 16 colours, in its own (cover 2 marks where) */
        for (y = 0; y < ART; y++)
            for (x = 0; x < ART; x++) {
                int d = abs(x - ART / 2) + abs(y - ART / 2);
                if (d <= ART_R) { put_cover(ART_X + x, ART_Y + y, 13, 0, 26); L.cover[(ART_Y + y) * W + ART_X + x] = 2; }
                else if (d <= ART_R + 3) put_cover(ART_X + x, ART_Y + y, 255, 217, 242);
            }
    }
    if (g && g->logo[0].rgb) {                          /* where its logo goes, and its shadow */
        const layer *l = &g->logo[0];
        L.logo_x = 250 + (W - 250 - l->w) / 2;
        L.logo_y = 96 + (64 - l->h) / 2 - (g->kind == G_3SIS || g->kind == G_3SIS10 ? 10 : 0);
        for (y = 0; y < l->h; y++)
            for (x = 0; x < l->w; x++) {
                int sh = y >= 3 && x >= 3 && l->mask[(y - 3) * l->w + x - 3];
                if (l->mask[y * l->w + x]) L.cover[(L.logo_y + y) * W + L.logo_x + x] = 1;
                else if (sh) put_cover(L.logo_x + x, L.logo_y + y, 13, 0, 26);
            }
    }
    if (L.n) {                                          /* a copper bar on the chosen title */
        int by = PY0 + 12 + (L.sel - L.top) * 22;
        for (y = 0; y < 20; y++) {
            double t = y / 19.0, b = clamp1(1 - fabs(t - 0.5) * 2);
            int cr = (int)((b * 1.0 + (1 - b) * 0.25) * 255), cg = (int)((b * 0.45 + (1 - b) * 0.05) * 255);
            int cb = (int)((b * 0.75 + (1 - b) * 0.35) * 255);
            for (x = PX0 + 4; x < PX1 - 4; x++) rgb_put(x, by - 2 + y, cr, cg, cb);
        }
    }
    L.built = L.sel;
}

/* petals falling, behind everything but the sky and the city */
static void petals(double secs)
{
    double t = secs * 20;
    sh_u32 r = 5;
    int k, x, y;
    for (k = 0; k < 26; k++) {
        int x0, y0, w, h, px, py;
        double sp;
        r = r * 1103515245u + 12345u; x0 = (int)((r >> 8) % W);
        r = r * 1103515245u + 12345u; y0 = (int)((r >> 8) % 250);
        r = r * 1103515245u + 12345u; w = 4 + (int)((r >> 8) % 5);
        r = r * 1103515245u + 12345u; h = 3 + (int)((r >> 8) % 3);
        r = r * 1103515245u + 12345u; sp = 0.8 + ((r >> 8) % 1000) / 1000.0;
        py = (y0 + (int)(t * sp * 1.5)) % 250;
        px = ((int)(x0 + t * 0.6 + 6 * sin((py + x0) / 23.0)) % W + W) % W;
        for (y = 0; y <= h; y++)
            for (x = 0; x <= w; x++) {
                double ex = (x - w / 2.0) / (w / 2.0 + 0.5), ey = (y - h / 2.0) / (h / 2.0 + 0.5);
                int X = px + x, Y = py + y;
                sh_u8 *o;
                if (ex * ex + ey * ey > 1 || X >= W || Y >= H || L.cover[Y * W + X]) continue;
                o = L.work + ((size_t)Y * W + X) * 3;
                if (x == 1 && y == 1) { o[0] = 255; o[1] = 225; o[2] = 235; }
                else { o[0] = 255; o[1] = 176; o[2] = 200; }
            }
    }
}

/* the ordered dither into the 16 colours */
static void dither(void)
{
    static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    int x, y, c;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            const sh_u8 *s = L.work + ((size_t)y * W + x) * 3;
            int off = (bayer[y & 3][x & 3] * 2 - 15) * 1753 / 1000, v[3];
            for (c = 0; c < 3; c++) { v[c] = s[c] + off; v[c] = v[c] < 0 ? 0 : v[c] > 255 ? 255 : v[c]; }
            L.idx[y * W + x] = (sh_u8)nearest(v[0], v[1], v[2]);
        }
}

static void text(int x, int y, const char *s, int c, int bold)
{
    for (; *s; s++, x += 8) {
        const sh_u8 *g = L.font + (sh_u8)*s * 16;
        int r, b;
        for (r = 0; r < 16; r++) {
            int bits = bold ? (g[r] | (g[r] << 1)) & 0xFF : g[r];
            for (b = 0; b < 8; b++)
                if (bits & (0x80 >> b) && x + b >= 0 && x + b < W && y + r >= 0 && y + r < H)
                    L.idx[(y + r) * W + x + b] = (sh_u8)c;
        }
    }
}

static void text_sh(int x, int y, const char *s, int c)
{
    text(x + 1, y + 1, s, C_BLACK, 1);
    text(x, y, s, c, 1);
}

static void fill(int x0, int y0, int x1, int y1, int c)
{
    int x, y;
    for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x++) if (x >= 0 && y >= 0 && x < W && y < H) L.idx[y * W + x] = (sh_u8)c;
}

static const char scroll_text[] =
    "SHIMAI ENGINE PRESENTS THREE CLASSICS OF THE PC-98 AGE, PLAYED BY THEIR OWN RULES ...   "
    "UP / DOWN CHOOSE  -  ENTER PLAYS  -  F1 OPTIONS  -  F2 INFO  -  INS ADDS A GAME (OR DROP ITS FOLDER HERE)  -  "
    "DEL REMOVES ONE  -  ESC QUITS   ";

static void scroller(double secs)
{
    int n = (int)sizeof scroll_text - 1, scroll = (int)(secs * 80), first = scroll / 8, sub = scroll % 8, k;
    for (k = 0; k < 82; k++) {
        char ch[2];
        int x = k * 8 - sub, y = 350 + (int)floor(sin((x + scroll) / 38.0) * 8 + 0.5);
        ch[0] = scroll_text[(first + k) % n];
        ch[1] = 0;
        text_sh(x, y, ch, C_GOLD);
    }
}

/* a path as the user's system writes it: backslashes on Windows; long ones cut at the front */
static void show_path(char *out, size_t size, const char *path, int max)
{
    char *p;
    size_t n = strlen(path);
    if ((int)n > max) snprintf(out, size, "...%s", path + n - (max - 3));
    else snprintf(out, size, "%s", path);
#ifdef _WIN32
    for (p = out; *p; p++) if (*p == '/') *p = '\\';
#else
    (void)p;
#endif
}

/* ---- the windows ---- */

static void d_row(int type, const char *label, const char *value)
{
    dialog *d = &L.d;
    if (d->nrows >= 32) return;
    d->row[d->nrows].type = type;
    snprintf(d->row[d->nrows].label, sizeof d->row[d->nrows].label, "%s", label);
    snprintf(d->row[d->nrows].value, sizeof d->row[d->nrows].value, "%s", value);
    d->nrows++;
}

static void d_open(int kind, const char *title, const char *b0, const char *b1)
{
    dialog *d = &L.d;
    memset(d, 0, sizeof *d);
    d->kind = kind;
    snprintf(d->title, sizeof d->title, "%s", title);
    if (b0) { snprintf(d->but[0], sizeof d->but[0], "%s", b0); d->nbut = 1; }
    if (b1) { snprintf(d->but[1], sizeof d->but[1], "%s", b1); d->nbut = 2; }
    d->focus = 0;
}

/* the first row that takes the keys, or the buttons */
static void d_focus_first(void)
{
    dialog *d = &L.d;
    for (d->focus = 0; d->focus < d->nrows; d->focus++)
        if (d->row[d->focus].type == R_MODES) break;
}

static void message(const char *title, const char *l1, const char *l2)
{
    d_open(D_MESSAGE, title, "OK", NULL);
    if (l1) d_row(R_TEXT, "", l1);
    if (l2) d_row(R_TEXT, "", l2);
    L.d.focus = L.d.nrows;
}

static void draw_dialog(void)
{
    dialog *d = &L.d;
    int shown = d->view && d->view < d->nrows ? d->view : d->nrows;
    int h = 40 + shown * 16 + (d->nbut ? 48 : 16), x0 = 80, x1 = W - 81, y0 = (H - h) / 2, y1 = y0 + h, i, y, x;
    int grey = nearest(190, 180, 230);
    L.dx0 = x0; L.dy0 = y0; L.dx1 = x1; L.dy1 = y1;
    for (y = 0; y < H; y++)                             /* the screen behind, half-toned */
        for (x = y & 1; x < W; x += 2) L.idx[y * W + x] = C_BLACK;
    fill(x0, y0, x1, y1, C_BLACK);
    for (i = 0; i < 3; i++) {
        int c = i == 1 ? C_BLACK : C_WHITE;
        fill(x0 + i, y0 + i, x1 - i, y0 + i, c); fill(x0 + i, y1 - i, x1 - i, y1 - i, c);
        fill(x0 + i, y0 + i, x0 + i, y1 - i, c); fill(x1 - i, y0 + i, x1 - i, y1 - i, c);
    }
    text((W - (int)strlen(d->title) * 8) / 2, y0 + 10, d->title, C_PINK, 1);
    fill(x0 + 8, y0 + 30, x1 - 8, y0 + 30, C_WHITE);
    y = y0 + 40;
    if (shown < d->nrows) {                             /* more above / below: small arrows */
        int k;
        for (k = 0; k < 5; k++) {
            if (d->scroll > 0) fill(x1 - 20 - k, y + 4 + k, x1 - 20 + k, y + 4 + k, C_PINK);
            if (d->scroll + shown < d->nrows) fill(x1 - 20 - k, y + shown * 16 - 6 - k, x1 - 20 + k, y + shown * 16 - 6 - k, C_PINK);
        }
    }
    for (i = d->scroll; i < d->scroll + shown; i++, y += 16) {
        int vx = x0 + 24 + 10 * 8, focused = d->focus == i;
        text(x0 + 24, y, d->row[i].label, focused ? C_PINK : grey, 0);
        if (d->row[i].type == R_TEXT) text(vx, y, d->row[i].value, C_WHITE, 1);
        else if (d->row[i].type == R_GREY) text(vx, y, d->row[i].value, grey, 0);
        else if (d->row[i].type == R_MODES) {
            int m;
            d->modes_y = y;
            for (m = 0; m < SH_MUSIC_MODES; m++) {
                int w = (int)strlen(mode_titles[m]) * 8;
                d->mode_x[m] = vx; d->mode_w[m] = w;
                if (m == d->mode) fill(vx - 5, y - 1, vx + w + 3, y + 16, C_PINK);
                text(vx, y, mode_titles[m], d->modes & (1 << m) ? C_WHITE : grey, d->modes & (1 << m) ? 1 : 0);
                vx += w + 24;
            }
        }
    }
    if (d->kind == D_COPY) {                            /* the copy's progress */
        double total = C.l.total / 1024, done = SDL_AtomicGet(&C.done_kb);
        int w = x1 - x0 - 48, n = total > 0 ? (int)(w * (done / total > 1 ? 1 : done / total)) : 0;
        fill(x0 + 24, y + 4, x0 + 24 + w, y + 12, C_VIOLET);
        if (n > 0) fill(x0 + 24, y + 4, x0 + 24 + n, y + 12, C_PINK);
    }
    if (d->nbut) {
        int tw = 0;
        fill(x0 + 8, y1 - 30, x1 - 8, y1 - 30, C_WHITE);
        for (i = 0; i < d->nbut; i++) tw += (int)strlen(d->but[i]) * 8 + (i ? 48 : 0);
        x = (W - tw) / 2;
        d->but_y = y1 - 23;
        for (i = 0; i < d->nbut; i++) {
            int w = (int)strlen(d->but[i]) * 8;
            d->but_x[i] = x; d->but_w[i] = w;
            if (i == d->button) {
                if (d->focus == d->nrows) fill(x - 5, y1 - 24, x + w + 3, y1 - 6, C_PINK);
                else { fill(x - 5, y1 - 24, x + w + 3, y1 - 24, C_PINK); fill(x - 5, y1 - 6, x + w + 3, y1 - 6, C_PINK); }
            }
            text(x, y1 - 23, d->but[i], C_WHITE, 1);
            x += w + 48;
        }
    }
}

/* ---- the frame ---- */

static void frame(void)
{
    double secs = (double)(SDL_GetPerformanceCounter() - L.t0) / (double)SDL_GetPerformanceFrequency();
    const game *g = L.n ? &L.g[L.sel] : NULL;
    const layer *logo = NULL;
    int i, x, y;
    if (L.built != L.sel) build();
    memcpy(L.work, L.bg, sizeof L.work);
    petals(secs);
    dither();
    text_sh(L.title_x + 80, 70, "COLLECTION", C_PINK);
    if (!L.n) {
        text_sh(PX0 + 20, PY0 + 12, "No games yet.", C_WHITE);
        text_sh(PX0 + 20, PY0 + 34, "INS adds one, or drop its folder", C_WHITE);
        text_sh(PX0 + 20, PY0 + 50, "on this window.", C_WHITE);
    }
    for (i = 0; i < panel_rows() && L.top + i < L.n; i++)
        text_sh(PX0 + 20, PY0 + 12 + i * 22, L.g[L.top + i].label, C_WHITE);
    if (L.d.kind) draw_dialog();
    else scroller(secs);
    if (g && !L.d.kind) {                               /* the logo, in its own colours */
        int k = 0;
        if (g->kind == G_RUNAWAY && g->nseq) {           /* its animation, at the game timer's rate */
            sh_u32 total = 0, t;
            for (i = 0; i < g->nseq; i++) total += g->delay[i];
            t = total ? (sh_u32)(secs * SH_TIMER_HZ) % total : 0;
            for (i = 0; i < g->nseq; i++) { if (t < g->delay[i]) break; t -= g->delay[i]; }
            k = g->seq[i < g->nseq ? i : 0];
        }
        logo = g->logo[k].rgb ? &g->logo[k] : g->logo[0].rgb ? &g->logo[0] : NULL;
    }
    for (y = 0; y < DISP_H; y++) {
        Uint32 *d = P.pix + (size_t)y * DISP_W;
        if (y < SCR_Y || y >= SCR_Y + H) { for (x = 0; x < W; x++) d[x] = 0xFF000000u; continue; }
        for (x = 0; x < W; x++) d[x] = L.pal32[L.idx[(y - SCR_Y) * W + x]];
    }
    if (g && g->art.rgb)                                /* the art, in its own colours */
        for (y = 0; y < ART; y++)
            for (x = 0; x < ART; x++) {
                int sx = ART_X + x, sy = ART_Y + y;
                const sh_u8 *s = g->art.rgb + ((size_t)y * ART + x) * 3;
                if (L.cover[sy * W + sx] != 2) continue;
                if (L.d.kind && (!((sx ^ sy) & 1)          /* half-toned behind a window */
                                 || (sx >= L.dx0 && sx <= L.dx1 && sy >= L.dy0 && sy <= L.dy1))) continue;
                P.pix[(size_t)(SCR_Y + sy) * DISP_W + sx] = 0xFF000000u | ((Uint32)s[0] << 16) | ((Uint32)s[1] << 8) | s[2];
            }
    if (logo)
        for (y = 0; y < logo->h; y++)
            for (x = 0; x < logo->w; x++)
                if (logo->mask[y * logo->w + x]) {
                    const sh_u8 *s = logo->rgb + ((size_t)y * logo->w + x) * 3;
                    P.pix[(size_t)(SCR_Y + L.logo_y + y) * DISP_W + L.logo_x + x] =
                        0xFF000000u | ((Uint32)s[0] << 16) | ((Uint32)s[1] << 8) | s[2];
                }
    SDL_UpdateTexture(P.tex, NULL, P.pix, DISP_W * 4);
    SDL_RenderClear(P.ren);
    SDL_RenderCopy(P.ren, P.tex, NULL, NULL);
    SDL_RenderPresent(P.ren);
}

/* ---- the music: one of the games' tunes ---- */

static void list_music_start(void)
{
    static const char *const files[3] = { "SS_09.M", "SK_09.M", "MT_07.M" };
    static const int songs[3] = { 9, 9, 7 };
    int have[3] = { 0, 0, 0 }, n = 0, i, k = -1;
    char v[16];
    if (L.music_on || P.nosound) return;
    for (i = 0; i < L.n; i++)
        have[L.g[i].kind == G_SAKURA ? 1 : L.g[i].kind == G_RUNAWAY ? 2 : 0] = 1;
    if (L.music_kind < 0 || !have[L.music_kind]) {      /* picked once, at start-up */
        L.music_kind = -1;
        n = have[0] + have[1] + have[2];
        if (!n) return;
        n = rand() % n;
        for (i = 0; i < 3; i++) if (have[i] && n-- == 0) L.music_kind = i;
    }
    for (i = 0; i < L.n && k < 0; i++)
        if ((L.g[i].kind == G_SAKURA ? 1 : L.g[i].kind == G_RUNAWAY ? 2 : 0) == L.music_kind) k = i;
    if (k < 0) return;
    P.game = *L.g[k].files;
    P.want = settings_get(&P.game, "music", v, sizeof v) ? mode_of(v) : SH_MUSIC_FM;
    if (P.want < 0 || !(L.g[k].modes & (1 << P.want))) P.want = SH_MUSIC_FM;
    music_start();
    music_song_named(songs[L.music_kind], files[L.music_kind]);
    L.music_on = 1;
}

static void list_music_end(void)
{
    if (!L.music_on) return;
    music_end();
    L.music_on = 0;
}

/* ---- adding a game ---- */

#ifdef _WIN32
/* the system's folder picker */
static int pick_folder(char *out, size_t size)
{
    IFileOpenDialog *d = NULL;
    IShellItem *it = NULL;
    PWSTR p = NULL;
    HWND hwnd = NULL;
    SDL_SysWMinfo info;
    int ok = 0;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    SDL_VERSION(&info.version);
    if (SDL_GetWindowWMInfo(P.win, &info)) hwnd = info.info.win.window;
    if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d))) {
        DWORD o = 0;
        IFileOpenDialog_GetOptions(d, &o);
        IFileOpenDialog_SetOptions(d, o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        IFileOpenDialog_SetTitle(d, L"Add a game: choose its folder");
        if (SUCCEEDED(IFileOpenDialog_Show(d, hwnd)) && SUCCEEDED(IFileOpenDialog_GetResult(d, &it))) {
            if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &p))) {
                ok = WideCharToMultiByte(CP_ACP, 0, p, -1, out, (int)size, NULL, NULL) > 0;
                CoTaskMemFree(p);
            }
            IShellItem_Release(it);
        }
        IFileOpenDialog_Release(d);
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return ok;
}
#endif

/* the add-game window for the folder at path, or a message why it can't be added */
static void add_from(const char *path)
{
    char p[1400], shown[80], v[80], base[260];
    const char *b;
    sh_tidy_result r;
    size_t n;
    int i, modes;
    snprintf(p, sizeof p, "%s", path);
    n = strlen(p);
    while (n > 3 && (p[n - 1] == '/' || p[n - 1] == '\\')) p[--n] = 0;
    if (!is_dir(p)) { message("THAT ISN'T A FOLDER", "Choose or drop a game's folder.", NULL); return; }
    if (!SDL_strncasecmp(p, L.games_dir, strlen(L.games_dir))) {
        message("ALREADY IN THE LIST", "That folder is in Games already.", NULL);
        return;
    }
    free(L.src_files);
    if ((L.src_files = (sh_files *)malloc(sizeof *L.src_files)) == NULL) return;
    if (sh_files_open_game(L.src_files, p) != SH_OK) {
        message("NO GAME IN THAT FOLDER", "Shimai Engine plays Season of the Sakura,",
                "The Three Sisters' Story, and Runaway City.");
        return;
    }
    snprintf(L.src, sizeof L.src, "%s", p);
    /* the copy's name: the folder's own, made unique */
    for (b = p + n; b > p && b[-1] != '/' && b[-1] != '\\' && b[-1] != ':'; b--) ;
    snprintf(base, sizeof base, "%s", *b ? b : L.src_files->id);
    snprintf(L.dst, sizeof L.dst, "%s/%s", L.games_dir, base);
    for (i = 2; is_dir(L.dst) && i < 100; i++) snprintf(L.dst, sizeof L.dst, "%s/%s %d", L.games_dir, base, i);
    /* what the copy leaves out, and what the tidy will move */
    sh_tidy(p, SH_FOR_DESKTOP, 0, NULL, NULL, NULL, &r);
    L.src_game = r.game;
    free(C.l.f);
    memset(&C.l, 0, sizeof C.l);
    C.l.game = r.game;
    snprintf(C.l.root, sizeof C.l.root, "%s", p);
    walk(&C.l, "");
    modes = game_modes(L.src_files);

    d_open(D_ADD, "A NEW GAME HAS BEEN FOUND", "ADD GAME", "CANCEL");
    d_row(R_TEXT, "Game", L.src_files->title);
    show_path(shown, sizeof shown, p, 44);
    d_row(R_TEXT, "From", shown);
    snprintf(v, sizeof v, "Games/%s", L.dst + strlen(L.games_dir) + 1);
    show_path(shown, sizeof shown, v, 44);
    d_row(R_TEXT, "Into", shown);
    d_row(R_TEXT, "", "");
    snprintf(v, sizeof v, "%d files, %.1f MB to copy", C.l.n, C.l.total / 1048576.0);
    d_row(R_TEXT, "Copy", v);
    if (C.l.skipped) {
        snprintf(v, sizeof v, "%d files no game needs left out", C.l.skipped);
        d_row(R_TEXT, "", v);
    }
    if (r.n[SH_CLEAN_MOVE]) {
        snprintf(v, sizeof v, "%lu pictures and scripts to move", r.n[SH_CLEAN_MOVE]);
        d_row(R_TEXT, "Tidy", v);
        show_path(v, sizeof v, "into GRA/ and OVL/, like the others", 60);
        d_row(R_TEXT, "", v);
    }
    d_row(R_TEXT, "", "");
    d_row(R_MODES, "Music", "");
    d_row(R_TEXT, "", "");
    snprintf(v, sizeof v, "Saves/%s/", L.src_files->id);
    show_path(shown, sizeof shown, v, 44);
    d_row(R_TEXT, "Saves", shown);
    L.d.modes = modes;
    L.d.mode = SH_MUSIC_FM;
    d_focus_first();
}

static void add_start(void)
{
    d_open(D_COPY, "COPYING THE GAME", NULL, NULL);
    d_row(R_TEXT, "Game", L.src_files->title);
    {
        char v[80], shown[80];
        snprintf(v, sizeof v, "Games/%s", L.dst + strlen(L.games_dir) + 1);
        show_path(shown, sizeof shown, v, 44);
        d_row(R_TEXT, "Into", shown);
    }
    L.d.focus = -1;
    SDL_AtomicSet(&C.done_kb, 0);
    SDL_AtomicSet(&C.finished, 0);
    C.failed = 0;
    C.err[0] = 0;
    L.copier = SDL_CreateThread(copy_thread, "copy", NULL);
    if (!L.copier) { C.failed = 1; snprintf(C.err, sizeof C.err, "The copy couldn't start."); SDL_AtomicSet(&C.finished, 1); }
}

static void add_finish(int mode)
{
    sh_tidy_result r;
    const char *dir = L.dst + strlen(L.games_dir) + 1;
    if (L.copier) SDL_WaitThread(L.copier, NULL);
    L.copier = NULL;
    if (C.failed) {
        remove_tree(L.dst);
        message("THE GAME COULDN'T BE COPIED", C.err, "Nothing was added.");
        return;
    }
    sh_tidy(L.dst, SH_FOR_DESKTOP, 1, NULL, NULL, NULL, &r);   /* GRA\ and OVL\ */
    settings_set(L.src_files, "music", mode_names[mode]);
    snprintf(L.want_sel, sizeof L.want_sel, "%s", dir);
    L.d.kind = D_NONE;
    scan();
    if (L.sel < L.top) L.top = L.sel;
    if (L.sel >= L.top + ROWS) L.top = L.sel - ROWS + 1;
    list_music_start();
}

static void add_game(void)
{
#ifdef _WIN32
    char path[1400];
    if (pick_folder(path, sizeof path)) add_from(path);
#else
    message("ADD A GAME", "Drop the game's folder on this window", "to add it.");
#endif
}

/* ---- the info screen: the version, who made it, and the credits (CREDITS.md) ---- */

#if defined(_WIN32)
#define PLATFORM "Windows"
#elif defined(__APPLE__)
#define PLATFORM "macOS"
#else
#define PLATFORM "Linux"
#endif

/* The build's date, British style ("4 December 2026"), from __DATE__ ("Dec  4 2026") */
static void built_on(char *out, size_t size)
{
    static const char *const months[12] = { "January", "February", "March", "April", "May",
        "June", "July", "August", "September", "October", "November", "December" };
    const char *d = __DATE__;
    int m;
    for (m = 0; m < 12; m++)
        if (!strncmp(d, months[m], 3)) break;
    if (m == 12) { snprintf(out, size, "built %s", d); return; }
    snprintf(out, size, "built %d %s %s", atoi(d + 4), months[m], d + 7);
}

static void info_open(void)
{
    char built[40];
    built_on(built, sizeof built);
    d_open(D_INFO, "SHIMAI ENGINE", "OK", NULL);
    d_row(R_TEXT, "Version", SH_VERSION " for " PLATFORM);
    d_row(R_GREY, "", built);
    d_row(R_TEXT, "By", "cyberpunkgothic");
    d_row(R_TEXT, "Licence", "GNU GPL, version 2 or later");
    d_row(R_TEXT, "", "");
    d_row(R_TEXT, "Games", "Season of the Sakura, The Three Sisters'");
    d_row(R_TEXT, "", "Story, and Runaway City, brought to");
    d_row(R_TEXT, "", "English-speaking players by JAST USA.");
    d_row(R_GREY, "", "The games, their names, and art are their");
    d_row(R_GREY, "", "owners'; you need your own copies.");
    d_row(R_GREY, "", "JAST.FNT, the JAST logo, the skyline, and");
    d_row(R_GREY, "", "the icon (Reiko) are used with JAST's");
    d_row(R_GREY, "", "permission and aren't covered by Shimai's");
    d_row(R_GREY, "", "licence; to reuse them, contact JAST.");
    d_row(R_TEXT, "", "");
    d_row(R_TEXT, "Music", "PMDIBM 4.6a by M. Kajihara (KAJA)");
    d_row(R_TEXT, "", "NAX 4.06S23 and 6.26 by Packen Software");
    d_row(R_TEXT, "", "ymfm by Aaron Giles (BSD 3-Clause)");
    d_row(R_TEXT, "", "Nuked-SC55 by nukeykt and J.C. Moyer (GPL)");
    d_row(R_TEXT, "", "minimp3 by lieff (CC0)");
    d_row(R_GREY, "", "The SC-55mk2's and YM2608's ROMs are");
    d_row(R_GREY, "", "Roland's and Yamaha's; use your own copies.");
    d_row(R_TEXT, "Window", "SDL2 (zlib licence)");
    d_row(R_TEXT, "", "");
    d_row(R_TEXT, "Thanks", "SuperSakura, for its notes on the files");
    d_row(R_TEXT, "", "Yanagisawa, for the Pi picture format");
    d_row(R_TEXT, "", "JAST USA, for the games");
    L.d.view = 14;                                      /* rows shown; up / down scroll */
    L.d.focus = L.d.nrows;
}

/* ---- options, removing ---- */

static void options_open(void)
{
    const game *g = &L.g[L.sel];
    char v[80], shown[80];
    int m = SH_MUSIC_FM;
    if (settings_get(g->files, "music", v, sizeof v) && mode_of(v) >= 0) m = mode_of(v);
    d_open(D_OPTIONS, "OPTIONS", "OK", "CANCEL");
    L.d.game = L.sel;
    d_row(R_TEXT, "Game", g->files->title);
    d_row(R_TEXT, "", "");
    d_row(R_MODES, "Music", "");
    d_row(R_TEXT, "", "");
    snprintf(v, sizeof v, "Games/%s", g->dir);
    show_path(shown, sizeof shown, v, 44);
    d_row(R_GREY, "Folder", shown);
    snprintf(v, sizeof v, "Saves/%s/", g->files->id);
    show_path(shown, sizeof shown, v, 44);
    d_row(R_GREY, "Saves", shown);
    L.d.modes = g->modes;
    L.d.mode = g->modes & (1 << m) ? m : SH_MUSIC_FM;
    d_focus_first();
}

static void options_save(const dialog *d)
{
    const game *g = &L.g[d->game];
    settings_set(g->files, "music", mode_names[d->mode]);
}

static void remove_open(void)
{
    const game *g = &L.g[L.sel];
    char v[80], shown[80];
    d_open(D_REMOVE, "REMOVE THIS GAME?", "REMOVE", "CANCEL");
    L.d.game = L.sel;
    d_row(R_TEXT, "Game", g->label);
    snprintf(v, sizeof v, "Games/%s", g->dir);
    show_path(shown, sizeof shown, v, 44);
    d_row(R_TEXT, "Folder", shown);
    d_row(R_GREY, "", "this copy is deleted");
    snprintf(v, sizeof v, "Saves/%s/", g->files->id);
    show_path(shown, sizeof shown, v, 44);
    d_row(R_TEXT, "Saves", shown);
    d_row(R_GREY, "", "kept");
    L.d.focus = L.d.nrows;
    L.d.button = 1;                                     /* CANCEL */
}

static void remove_game(int i)
{
    char path[1400];
    int ok;
    snprintf(path, sizeof path, "%s/%s", L.games_dir, L.g[i].dir);
    L.d.kind = D_NONE;
    list_music_end();                                   /* (it may be playing from there) */
    ok = remove_tree(path);
    scan();
    if (L.top > 0 && L.top + ROWS > L.n) L.top = L.n > ROWS ? L.n - ROWS : 0;
    list_music_start();
    if (!ok) message("NOT ALL OF IT WAS REMOVED", "Some files in the folder couldn't be deleted.", NULL);
}

/* ---- keys and the mouse ---- */

static void d_close(void)
{
    L.d.kind = D_NONE;
}

/* the window's button pressed (or Esc: -1) */
static void d_act(int b)
{
    dialog d = L.d;
    if (d.kind == D_COPY) return;
    d_close();
    if (b != 0) return;
    if (d.kind == D_ADD) { add_start(); L.d.mode = d.mode; }   /* (the copy's window keeps the mode) */
    else if (d.kind == D_OPTIONS) options_save(&d);
    else if (d.kind == D_REMOVE) remove_game(d.game);
}

static void d_move(int dir)
{
    dialog *d = &L.d;
    int f = d->focus;
    do {
        f += dir;
        if (f < 0 || f > d->nrows) return;
    } while (f < d->nrows && d->row[f].type != R_MODES);
    d->focus = f;
}

static void d_key(SDL_Keycode k)
{
    dialog *d = &L.d;
    int r = d->focus >= 0 && d->focus < d->nrows ? d->row[d->focus].type : -1;
    if (d->kind == D_COPY) return;
    if (d->kind == D_INFO) {                            /* up / down scroll; Enter or Esc close */
        int shown = d->view < d->nrows ? d->view : d->nrows, last = d->nrows - shown;
        if (k == SDLK_UP && d->scroll > 0) d->scroll--;
        else if (k == SDLK_DOWN && d->scroll < last) d->scroll++;
        else if (k == SDLK_PAGEUP || k == SDLK_HOME) d->scroll = 0;
        else if (k == SDLK_PAGEDOWN || k == SDLK_END) d->scroll = last;
        else if (k == SDLK_ESCAPE || k == SDLK_RETURN || k == SDLK_KP_ENTER) d_close();
        return;
    }
    switch (k) {
    case SDLK_ESCAPE: d_close(); return;
    case SDLK_UP: d_move(-1); return;
    case SDLK_DOWN: case SDLK_TAB: d_move(1); return;
    case SDLK_LEFT: case SDLK_RIGHT: {
        int s = k == SDLK_LEFT ? -1 : 1, m;
        if (d->focus == d->nrows && d->nbut > 1) d->button = (d->button + d->nbut + s) % d->nbut;
        else if (r == R_MODES)
            for (m = d->mode + s; m >= 0 && m < SH_MUSIC_MODES; m += s)
                if (d->modes & (1 << m)) { d->mode = m; break; }
        return;
    }
    case SDLK_RETURN: case SDLK_KP_ENTER:
        if (d->focus == d->nrows) d_act(d->button);
        else d_act(0);                                  /* Enter on a row: the first button */
        return;
    }
}

static void d_click(int x, int y)
{
    dialog *d = &L.d;
    int i;
    for (i = 0; i < d->nbut; i++)
        if (y >= d->but_y - 2 && y < d->but_y + 18 && x >= d->but_x[i] - 6 && x < d->but_x[i] + d->but_w[i] + 6) {
            d->focus = d->nrows; d->button = i; d_act(i); return;
        }
    for (i = 0; i < d->nrows; i++) {
        if (d->row[i].type == R_MODES && y >= d->modes_y && y < d->modes_y + 16) {
            int m;
            for (m = 0; m < SH_MUSIC_MODES; m++)
                if (x >= d->mode_x[m] - 6 && x < d->mode_x[m] + d->mode_w[m] + 6 && d->modes & (1 << m)) d->mode = m;
            d->focus = i;
        }
    }
}

static void choose(int i)
{
    if (!L.n) return;
    L.sel = i < 0 ? 0 : i >= L.n ? L.n - 1 : i;
    if (L.sel < L.top) L.top = L.sel;
    if (L.sel >= L.top + ROWS) L.top = L.sel - ROWS + 1;
}

/* ---- the list ---- */

int games_list(char *dir, size_t size)
{
    char path[sizeof P.base + 16];
    FILE *f;
    if (!L.t0) {                                        /* the first time */
        L.music_kind = -1;
        L.t0 = SDL_GetPerformanceCounter();
        srand((unsigned)time(NULL));
    }
    snprintf(L.games_dir, sizeof L.games_dir, "%sGames", P.base);
    if (!is_dir(L.games_dir)) make_dir(L.games_dir);
    {                                                   /* the games' font, a backslash in it */
        sh_u32 len = 0;
        sh_u8 *d;
        static const sh_u8 backslash[16] = { 0, 0, 0x80, 0xC0, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x03, 0x01, 0, 0, 0, 0, 0 };
        sprintf(path, "%sJAST.FNT", P.base);
        f = fopen(path, "rb");
        d = f ? sh_files_load(f, &len) : NULL;
        if (!d || len < 4096) {
            free(d);
            fail("JAST.FNT is missing: it belongs beside Shimai Engine.");
            return 0;
        }
        memcpy(L.font, d, 4096);
        memcpy(L.font + 0x5C * 16, backslash, 16);
        free(d);
    }
    scan();
    choose(L.sel);
    SDL_SetWindowTitle(P.win, "Shimai Engine");
    SDL_ShowCursor(SDL_ENABLE);
    list_music_start();
    if (P.add_arg) { add_from(P.add_arg); P.add_arg = NULL; }
    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT:
                list_music_end();
                if (L.copier) SDL_WaitThread(L.copier, NULL);
                return 0;
            case SDL_DROPFILE:
                if (!L.d.kind) add_from(e.drop.file);
                SDL_free(e.drop.file);
                break;
            case SDL_KEYDOWN: {
                SDL_Keycode k = e.key.keysym.sym;
                if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && (e.key.keysym.mod & KMOD_ALT)) {
                    Uint32 fs = SDL_GetWindowFlags(P.win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(P.win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    break;
                }
                if (L.d.kind) { d_key(k); break; }
                switch (k) {
                case SDLK_UP: choose(L.sel - 1); break;
                case SDLK_DOWN: choose(L.sel + 1); break;
                case SDLK_HOME: case SDLK_PAGEUP: choose(0); break;
                case SDLK_END: case SDLK_PAGEDOWN: choose(L.n - 1); break;
                case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_z:
                    if (!L.n || e.key.repeat) break;
                    SDL_strlcpy(dir, L.g[L.sel].path, size);
                    list_music_end();
                    return 1;
                case SDLK_F1: case SDLK_o: if (L.n) options_open(); break;
                case SDLK_F2: case SDLK_i: info_open(); break;
                case SDLK_INSERT: case SDLK_a: if (!e.key.repeat) add_game(); break;
                case SDLK_DELETE: if (L.n && !e.key.repeat) remove_open(); break;
                case SDLK_ESCAPE: case SDLK_x:
                    if (e.key.repeat) break;
                    list_music_end();
                    return 0;
                }
                break;
            }
            case SDL_MOUSEWHEEL:
                if (!L.d.kind) choose(L.sel - e.wheel.y);
                else if (L.d.kind == D_INFO) d_key(e.wheel.y > 0 ? SDLK_UP : SDLK_DOWN);
                break;
            case SDL_MOUSEBUTTONDOWN: {
                int x = e.button.x, y = e.button.y - SCR_Y, i;
                if (e.button.button != SDL_BUTTON_LEFT) break;
                if (L.d.kind) { d_click(x, y); break; }
                if (x < PX0 || x >= PX1 || y < PY0 + 10) break;
                i = (y - PY0 - 10) / 22;
                if (i >= panel_rows() || L.top + i >= L.n) break;
                if (L.top + i == L.sel || e.button.clicks >= 2) {   /* the chosen one: play it */
                    SDL_strlcpy(dir, L.g[L.sel].path, size);
                    list_music_end();
                    return 1;
                }
                choose(L.top + i);
                break;
            }
            }
        }
        if (L.d.kind == D_COPY && SDL_AtomicGet(&C.finished)) add_finish(L.d.mode);
        frame();
        SDL_Delay(1);
    }
}
