/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* shtool: desktop checks of the core's decoders.
 *   shtool gra IN.GRA [OUT.BMP]   header, animation records; the picture as an 8-bit BMP
 *   shtool clean GAMEDIR [--palm] [--delete]
 *                                 the game folder tidied (sh_tidy.h): superfluous files deleted,
 *                                 top-level pictures and scripts moved into GRA\ and OVL\; listed
 *                                 only without --delete; --palm also the music the Palm can't play
 *                                 (the player does the desktop's at start-up)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sh_gra.h"
#include "../core/sh_petals.h"
#include "../core/sh_clean.h"
#include "../host/sh_tidy.h"

static sh_u8 *load(const char *path, sh_u32 *len)
{
    FILE *f = fopen(path, "rb");
    long n;
    sh_u8 *d;
    if (!f) { fprintf(stderr, "can't open %s\n", path); return NULL; }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    d = (sh_u8 *)malloc((size_t)n + 1);
    if (d && fread(d, 1, (size_t)n, f) != (size_t)n) { free(d); d = NULL; }
    fclose(f);
    *len = (sh_u32)n;
    return d;
}

static void put16(FILE *f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }
static void put32(FILE *f, unsigned long v) { put16(f, (unsigned)(v & 0xFFFF)); put16(f, (unsigned)(v >> 16)); }

static int write_bmp(const char *path, const sh_u8 *px, int w, int h, const sh_u8 pal[16][3])
{
    FILE *f = fopen(path, "wb");
    int y, i, pad = (4 - (w & 3)) & 3;
    if (!f) return 1;
    fputc('B', f); fputc('M', f);
    put32(f, 14 + 40 + 1024 + (unsigned long)(w + pad) * h);
    put32(f, 0);
    put32(f, 14 + 40 + 1024);
    put32(f, 40); put32(f, (unsigned long)w); put32(f, (unsigned long)h);
    put16(f, 1); put16(f, 8); put32(f, 0); put32(f, 0);
    put32(f, 2835); put32(f, 2835); put32(f, 256); put32(f, 0);
    for (i = 0; i < 256; i++) {
        if (i < 16) { fputc(pal[i][2], f); fputc(pal[i][1], f); fputc(pal[i][0], f); }
        else { fputc(0, f); fputc(0, f); fputc(0, f); }
        fputc(0, f);
    }
    for (y = h - 1; y >= 0; y--) {
        fwrite(px + (size_t)y * w, 1, (size_t)w, f);
        for (i = 0; i < pad; i++) fputc(0, f);
    }
    fclose(f);
    return 0;
}

static int cmd_gra(int argc, char **argv)
{
    sh_u32 len, wl;
    sh_u8 *d = load(argv[2], &len), *work;
    sh_gra_info info;
    int r, n, i, k;
    if (!d) return 1;
    if (sh_gra_info_read(d, len, &info) != SH_OK) { printf("bad header\n"); return 1; }
    n = sh_gra_anim_count(d, &info);
    printf("size %u x %u, comment %lu bytes, %d animation(s), data at %lu\n",
           info.width, info.height, (unsigned long)info.meta_len, n, (unsigned long)info.data_ofs);
    for (i = 0; i < n; i++) {
        sh_anim a;
        if (sh_gra_anim_get(d, &info, i, &a) != SH_OK) { printf("anim %d: bad\n", i); continue; }
        printf("anim %d: %s picture %ux%u, at %u,%u, frame %ux%u, %u steps:", i, a.name,
               a.img_w, a.img_h, a.x, a.y, a.w, a.h, a.steps);
        for (k = 0; k < a.steps; k++) printf(" %u:%u", a.frame[k], a.delay[k]);
        printf("\n");
    }
    wl = sh_gra_work_size(&info);
    work = (sh_u8 *)malloc(wl);
    r = sh_gra_decode(d, len, &info, work, wl);
    printf("decode: %s\n", r == SH_OK ? "ok" : r == SH_ERR_SHORT ? "damaged (the data end first; the rest colour 0)" : "FAILED");
    if (argc > 3 && write_bmp(argv[3], work + 2 * info.width, info.width, info.height, info.palette))
        printf("can't write %s\n", argv[3]);
    free(work);
    free(d);
    return r != SH_OK;
}

static int cmd_exeanim(char **argv)
{
    sh_u32 len, ofs = 0;
    sh_u8 *d = load(argv[2], &len);
    sh_anim a;
    int n = 0, k;
    if (!d) return 1;
    while (sh_anim_scan(d, len, &ofs, &a) == SH_OK) {
        printf("anim %d: %s picture %ux%u, at %u,%u, frame %ux%u, %u steps:", n++, a.name,
               a.img_w, a.img_h, a.x, a.y, a.w, a.h, a.steps);
        for (k = 0; k < a.steps; k++) printf(" %u:%u", a.frame[k], a.delay[k]);
        printf("  (0x%lX)\n", (unsigned long)ofs);
        ofs += SH_ANIM_REC_SIZE;
    }
    free(d);
    return 0;
}

/* petals LIMIT SEED STEPS: each step's twelve "x y frame" */
static int cmd_petals(char **argv)
{
    static sh_petals ps;
    long n = atol(argv[4]), s;
    int i;
    static sh_u32 seed;
    seed = strtoul(argv[3], NULL, 0);
    sh_petals_init(&ps, atoi(argv[2]), &seed);
    for (s = 0; s <= n; s++) {
        for (i = 0; i < SH_PETALS; i++)
            printf("%d %d %d ", ps.p[i].x & ~7, ps.p[i].y, sh_petals_frame(&ps.p[i]));
        printf("\n");
        sh_petals_step(&ps);
    }
    return 0;
}

/* ------------------------------------------------------------------------ clean */
static void clean_note(void *ctx, int v, const char *path, const char *why, int failed)
{
    int act = *(int *)ctx;
    const char *verdict = failed ? (v == SH_CLEAN_MOVE ? "NOT moved" : "NOT removed")
                        : v == SH_CLEAN_LEAVE ? "left"
                        : v == SH_CLEAN_MOVE ? (act ? "moved" : "to move")
                        : act ? "removed" : "to remove";
    printf("  %-11s %-18s %s\n", verdict, path, why);
}

static int cmd_clean(int argc, char **argv)
{
    sh_tidy_result r;
    int i, act = 0, target = SH_FOR_DESKTOP;
    const char *title;
    for (i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--palm")) target = SH_FOR_PALM;
        else if (!strcmp(argv[i], "--delete")) act = 1;
        else { fprintf(stderr, "shtool clean: what is %s?\n", argv[i]); return 2; }
    }
    if (!sh_tidy(argv[2], target, 0, NULL, NULL, NULL, &r)) {
        printf("%s: not a game folder Shimai Engine knows (no T_ADV1.EXE, J_ADV1.EXE or MEI.EXE)\n", argv[2]);
        return 1;
    }
    title = r.game == SH_GAME_SAKURA ? "Season of the Sakura"
          : r.game == SH_GAME_3SIS ? "The Three Sisters' Story" : "Runaway City";
    printf("%s: %s, for %s%s\n", argv[2], title, target == SH_FOR_PALM ? "the Palm" : "the desktop",
           act ? "" : " (a list only: --delete does it)");
    sh_tidy(argv[2], target, act, NULL, clean_note, &act, &r);
    printf("kept %lu files (%.1f MB); %s %lu (%.1f MB); %s %lu; left %lu (%.1f MB)\n",
           r.n[SH_CLEAN_KEEP] + r.n[SH_CLEAN_MOVE], (r.bytes[SH_CLEAN_KEEP] + r.bytes[SH_CLEAN_MOVE]) / 1048576,
           act ? "removed" : "to remove", r.n[SH_CLEAN_REMOVE], r.bytes[SH_CLEAN_REMOVE] / 1048576,
           act ? "moved" : "to move", r.n[SH_CLEAN_MOVE],
           r.n[SH_CLEAN_LEAVE], r.bytes[SH_CLEAN_LEAVE] / 1048576);
    if (r.failed) printf("%d failed\n", r.failed);
    return r.failed ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && !strcmp(argv[1], "clean")) return cmd_clean(argc, argv);
    if (argc >= 5 && !strcmp(argv[1], "petals")) return cmd_petals(argv);
    if (argc >= 3 && !strcmp(argv[1], "gra")) return cmd_gra(argc, argv);
    if (argc >= 3 && !strcmp(argv[1], "exeanim")) return cmd_exeanim(argv);
    fprintf(stderr, "usage: shtool gra IN.GRA [OUT.BMP] | shtool exeanim PROGRAM.EXE\n"
                    "       shtool clean GAMEDIR [--palm] [--delete]\n");
    return 2;
}
