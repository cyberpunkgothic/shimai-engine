/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* shrender: play a game without a window and write what the screen shows, frame by frame,
 * to compare with the original (pictures, transitions, animations, the text box, and the key icon).
 *   shrender GAMEDIR FIRST VER OUTDIR SEED SECONDS [KEYSECS] [FPS] [HZ]
 * A key is pressed KEYSECS (default 3) after the game starts waiting for one; choices are
 * random.  Frames are 8-bit BMPs OUTDIR/f00000.bmp... at FPS (default 30).  HZ is the game
 * timer (default 102.4, as all three programs).  SH_ORIGINAL_BUGS=1 keeps the originals' bugs;
 * with it, SH_PIT=COUNT is the FM driver's timer count that cuts delay() short (quirks.md Q25). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sh_vm.h"
#include "../core/sh_fix.h"
#include "../core/sh_compose.h"
#include "../host/sh_files.h"
#include "../host/sh_pick.h"

static sh_files game;

/* ---- output ---- */

static void put16(FILE *f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }
static void put32(FILE *f, unsigned long v) { put16(f, (unsigned)(v & 0xFFFF)); put16(f, (unsigned)(v >> 16)); }

static sh_u8 vga8(sh_u8 c4) { sh_u8 v = (sh_u8)(c4 * 4); return (sh_u8)((v << 2) | (v >> 4)); }

static void write_frame(const char *dir, long n, const sh_comp *c)
{
    char path[1024];
    FILE *f;
    int y, i;
    sprintf(path, "%s/f%05ld.bmp", dir, n);
    f = fopen(path, "wb");
    if (!f) return;
    fputc('B', f); fputc('M', f);
    put32(f, 14 + 40 + 1024 + (unsigned long)SH_SCR_W * SH_SCR_H);
    put32(f, 0); put32(f, 14 + 40 + 1024);
    put32(f, 40); put32(f, SH_SCR_W); put32(f, SH_SCR_H);
    put16(f, 1); put16(f, 8); put32(f, 0); put32(f, 0);
    put32(f, 2835); put32(f, 2835); put32(f, 256); put32(f, 0);
    for (i = 0; i < 256; i++) {
        sh_u8 r = 0, g = 0, b = 0;
        if (i < 16) { r = vga8(c->pal[i][0]); g = vga8(c->pal[i][1]); b = vga8(c->pal[i][2]); }
        if (c->white && i < 16) r = g = b = vga8(15);
        fputc(b, f); fputc(g, f); fputc(r, f); fputc(0, f);
    }
    for (y = SH_SCR_H - 1; y >= 0; y--) {
        int sy = y + c->shake;
        if (sy < SH_SCR_H) fwrite(c->scr + (size_t)sy * SH_SCR_W, 1, SH_SCR_W, f);
        else for (i = 0; i < SH_SCR_W; i++) fputc(0, f);
    }
    fclose(f);
}

/* ---- the clock ---- */

typedef struct {
    double t, hz, fps;          /* seconds of game time; timer rate; frame rate */
    long frame;
    sh_u32 ticks;
    const char *out;
    double end;
} clock_t2;

static sh_comp comp;

/* Let game time run to t1, drawing frames and ticking the animations on the way. */
static int advance(clock_t2 *k, double t1)
{
    while (k->t < t1) {
        double next_frame = (k->frame) / k->fps, next_tick = (k->ticks + 1) / k->hz;
        double nx = next_frame < next_tick ? next_frame : next_tick;
        if (nx > t1) { k->t = t1; break; }
        k->t = nx;
        if (nx == next_tick) { k->ticks++; sh_comp_tick(&comp, k->ticks); sh_comp_icon_tick(&comp, k->ticks); }
        else { write_frame(k->out, k->frame, &comp); k->frame++; }
        if (k->t >= k->end) return 0;
    }
    return 1;
}

/* Run a transition to its end in game time. */
static int run_transition(clock_t2 *k)
{
    while (sh_comp_busy(&comp)) {
        sh_s32 v = sh_comp_step(&comp);
        if (v == SH_WAIT_TICK) {
            double t0 = k->t;
            if (!advance(k, (k->ticks + 1) / k->hz + 1e-9)) return 0;
            sh_comp_waited(&comp, (sh_u32)((k->t - t0) * 1e6));
        }
        else if (v > 0 && !advance(k, k->t + v / 1e6)) return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    static sh_vm vm;
    static sh_u8 scr[SH_SCR_W * SH_SCR_HX], bufa[SH_WIN_W * SH_WIN_H], bufb[SH_WIN_W * SH_WIN_H];
    sh_gfx_host host;
    sh_u8 *script = NULL, *font = NULL;
    sh_u32 rnd;
    int ver, ev, i;
    double keysecs = 3;
    clock_t2 k;
    if (argc < 7) {
        fprintf(stderr, "usage: shrender GAMEDIR FIRST VER OUTDIR SEED SECONDS [KEYSECS] [FPS] [HZ]\n");
        return 2;
    }
    if (sh_files_open_game(&game, argv[1]) != SH_OK) { fprintf(stderr, "%s: no game found\n", argv[1]); return 1; }
    ver = atoi(argv[3]);
    memset(&k, 0, sizeof k);
    k.out = argv[4];
    rnd = (sh_u32)strtoul(argv[5], NULL, 0);
    sh_pick_seed(rnd);
    k.end = atof(argv[6]);
    if (argc > 7) keysecs = atof(argv[7]);
    k.fps = argc > 8 ? atof(argv[8]) : 30;
    k.hz = argc > 9 ? atof(argv[9]) : game.hz;
    sh_files_gfx_host(&game, &host);
    sh_comp_init(&comp, ver, &host, scr, bufa, bufb, &rnd);
    comp.orig_bugs = getenv("SH_ORIGINAL_BUGS") != NULL;   /* as the DOS programs, for comparisons */
    if (getenv("SH_PIT")) comp.pit_count = (sh_u16)atoi(getenv("SH_PIT"));   /* the FM driver's timer count, for Q25 */
    if (ver == 2) sh_comp_set_frame(&comp, game.frame);
    sh_comp_draw_frame(&comp);
    {
        sh_u32 flen;
        FILE *f = sh_files_open(&game, "", "JAST.FNT", "");
        if (f) { font = sh_files_load(f, &flen); if (flen >= 4096) sh_comp_set_font(&comp, font); }
        sh_comp_set_icon(&comp, "PUSH", game.icon_seq, game.icon_n);
    }
    sh_vm_init(&vm, argv[2], rnd);
    strcpy(vm.names[0], getenv("SH_NAME") ? getenv("SH_NAME") : "Hero");   /* %001 */

    for (;;) {
        ev = sh_vm_run(&vm);
        switch (ev) {
        case SH_EV_SCRIPT: {
            sh_u32 len;
            FILE *f = sh_files_open(&game, "OVL/", vm.want, "");
            if (!f) { printf("missing script %s\n", vm.want); return 1; }
            free(script);
            script = sh_files_load(f, &len);
            vm.fix_text = !comp.orig_bugs;                      /* typing slips put right (quirks.md Q27) */
            if (script && vm.fix_text) sh_script_fix(vm.want, script, len);
            printf("%7.2f script %s\n", k.t, vm.want);
            if (sh_vm_enter(&vm, script, len, ver) != SH_OK) { printf("%s: %s\n", vm.want, vm.err); return 1; }
            break;
        }
        case SH_EV_TEXT:
            sh_comp_text(&comp, vm.t_op, vm.t_col, vm.t_row, vm.t_str, vm.t_len);
            break;
        case SH_EV_WAITKEY:
            sh_comp_icon_start(&comp);
            if (!advance(&k, k.t + keysecs)) goto done;
            sh_comp_icon_end(&comp);
            sh_vm_key(&vm);
            break;
        case SH_EV_CHOICE: {
            int v, s, opts[64][2], n = 0;
            for (v = 0; v < vm.sc.nverbs; v++) {
                if (!sh_vm_verb_on(&vm, v)) continue;
                if (!vm.sc.nsubj[v]) { opts[n][0] = v; opts[n][1] = -1; n++; }
                for (s = 0; s < vm.sc.nsubj[v]; s++)
                    if (sh_vm_subj_on(&vm, v, s) && n < 64) { opts[n][0] = v; opts[n][1] = s; n++; }
            }
            if (!n) { printf("no choices\n"); goto done; }
            if (!advance(&k, k.t + keysecs)) goto done;
            i = sh_pick(n);
            sh_vm_choose(&vm, opts[i][0], opts[i][1]);
            break;
        }
        case SH_EV_GFX: {
            const sh_gfxcmd *g = &vm.gfx;
            printf("%7.2f gfx %d %s style %x\n", k.t, g->kind, g->name, g->style);
            switch (g->kind) {
            case SH_G_SET: case SH_G_STASH_SAVE: case SH_G_STASH_LOAD:
                sh_comp_v3(&comp, g->raw, g->rawlen); break;
            case SH_G_BLACKOUT: sh_comp_blackout(&comp, g->style, 0x0A); break;
            case SH_G_ANIM_LOAD: sh_comp_anim(&comp, 1, g->slot, g->x, g->y, g->name); break;
            case SH_G_ANIM_SHOW: sh_comp_anim(&comp, 3, g->slot, 0, 0, ""); break;
            case SH_G_ANIM_STOP: sh_comp_anim(&comp, g->parts ? 5 : 4, 0, 0, 0, ""); break;
            case SH_G_SHOW: case SH_G_FIRST: sh_comp_v2_show(&comp, &vm.sc, g->index); break;
            case SH_G_ADD: sh_comp_v2_pending(&comp, g->index); break;
            }
            if (!run_transition(&k)) goto done;
            break;
        }
        case SH_EV_PAUSE:
            if (!advance(&k, k.t + vm.arg * 10 / k.hz)) goto done;
            break;
        case SH_EV_EFFECT:
            if (vm.arg2 == SH_FX_FLASH) {
                for (i = 0; i < vm.arg; i++) {
                    sh_comp_flash(&comp, 1); if (!advance(&k, k.t + 0.010)) goto done;
                    sh_comp_flash(&comp, 0); if (!advance(&k, k.t + 0.010)) goto done;
                }
            } else {
                for (i = 0; i < vm.arg; i++) {
                    comp.shake = 16; if (!advance(&k, k.t + 10 / k.hz)) goto done;
                    comp.shake = 0; if (!advance(&k, k.t + 10 / k.hz)) goto done;
                }
            }
            break;
        case SH_EV_SONG: printf("%7.2f song %d\n", k.t, vm.arg); break;
        case SH_EV_ENDING: case SH_EV_DONE: case SH_EV_ERROR:
            printf("%7.2f end (%d) %s\n", k.t, ev, ev == SH_EV_ERROR ? vm.err : "");
            advance(&k, k.end);
            goto done;
        }
    }
done:
    printf("%ld frames\n", k.frame);
    sh_comp_free(&comp);
    return 0;
}
