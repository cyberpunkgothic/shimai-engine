/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* shcon: run a game's scripts in the console (no pictures or sound), to test the machine.
 *   shcon GAMEDIR FIRST.OVL VER play            interactive: Enter for keys, numbers for choices
 *   shcon GAMEDIR FIRST.OVL VER auto SEED STEPS [-v]
 *                                               random choices; prints scripts entered and problems
 * VER is 2 (3SIS, Runaway City) or 3 (Season of the Sakura). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sh_vm.h"
#include "../core/sh_fix.h"
#include "../host/sh_pick.h"

static char gamedir[512];

static FILE *open_ci(const char *sub, const char *name, const char *ext)
{
    char path[1024], up[64];
    int i;
    FILE *f;
    for (i = 0; name[i] && i < 60; i++) up[i] = (char)(name[i] >= 'a' && name[i] <= 'z' ? name[i] - 32 : name[i]);
    up[i] = 0;
    sprintf(path, "%s/%s%s%s", gamedir, sub, up, ext);
    f = fopen(path, "rb");
    if (!f && *sub) { sprintf(path, "%s/%s%s", gamedir, up, ext); f = fopen(path, "rb"); }
    return f;
}

static sh_u8 *load(FILE *f, sh_u32 *len)
{
    long n;
    sh_u8 *d;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    d = (sh_u8 *)malloc((size_t)n + 1);
    if (fread(d, 1, (size_t)n, f) != (size_t)n) n = 0;
    fclose(f);
    *len = (sh_u32)n;
    return d;
}

static int box_empty(const sh_vm *vm)
{
    int i;
    for (i = 0; i < SH_TEXT_LINES; i++) if (vm->text[i][0]) return 0;
    return 1;
}

static void show_text(const sh_vm *vm)
{
    int i, last = -1;
    if (!vm->box_open || box_empty(vm)) { printf("  | (empty box)\n"); return; }
    for (i = 0; i < SH_TEXT_LINES; i++) if (vm->text[i][0]) last = i;
    for (i = 0; i <= last; i++) printf("  | %s\n", vm->text[i]);
}

int main(int argc, char **argv)
{
    static sh_vm vm;
    sh_u8 *script = NULL;
    int ver, autoplay, verbose = 0, ev;
    long steps = 0, maxsteps = 0, keys = 0, choices = 0, empty = 0;
    unsigned long seed = 1;
    if (argc < 5) { fprintf(stderr, "usage: shcon GAMEDIR FIRST VER play|auto [SEED STEPS] [-v]\n"); return 2; }
    strcpy(gamedir, argv[1]);
    ver = atoi(argv[3]);
    autoplay = !strcmp(argv[4], "auto");
    if (autoplay) { seed = strtoul(argv[5], NULL, 0); maxsteps = atol(argv[6]); verbose = argc > 7; }
    sh_pick_seed(seed);
    sh_vm_init(&vm, argv[2], seed);
    strcpy(vm.names[0], "Hero");

    for (;;) {
        ev = sh_vm_run(&vm);
        if (ev == SH_EV_TEXT) continue;                     /* (the text is in vm.text) */
        if (autoplay && ++steps > maxsteps) { printf("STOP after %ld steps (%ld keys, %ld on an empty box, %ld choices) in %s\n", maxsteps, keys, empty, choices, vm.cur); return 0; }
        switch (ev) {
        case SH_EV_SCRIPT: {
            sh_u32 len;
            FILE *f = open_ci("OVL/", vm.want, "");
            if (!f) { printf("PROBLEM missing script %s (from %s)\n", vm.want, vm.cur); return 1; }
            free(script);
            script = load(f, &len);
            vm.fix_text = !getenv("SH_ORIGINAL_BUGS");          /* typing slips put right (quirks.md Q27) */
            if (script && vm.fix_text) sh_script_fix(vm.want, script, len);
            if (vm.resume ? verbose : 1) printf("%s %s\n", vm.resume ? "return to" : "script", vm.want);
            if (sh_vm_enter(&vm, script, len, ver) != SH_OK) { printf("PROBLEM %s: %s\n", vm.want, vm.err); return 1; }
            break;
        }
        case SH_EV_WAITKEY:
            keys++;
            if (!vm.box_open || box_empty(&vm)) empty++;
            if (!autoplay) { char b[16]; show_text(&vm); if (!fgets(b, sizeof b, stdin)) return 0; }
            else if (verbose) show_text(&vm);
            sh_vm_key(&vm);
            break;
        case SH_EV_CHOICE: {
            int v, s, nv = 0, pick, opts[64][2], n = 0;
            for (v = 0; v < vm.sc.nverbs; v++) {
                if (!sh_vm_verb_on(&vm, v)) continue;
                nv++;
                if (!vm.sc.nsubj[v]) { opts[n][0] = v; opts[n][1] = -1; n++; }
                for (s = 0; s < vm.sc.nsubj[v]; s++)
                    if (sh_vm_subj_on(&vm, v, s) && n < 64) { opts[n][0] = v; opts[n][1] = s; n++; }
            }
            if (!n) { printf("PROBLEM no choices offered in %s\n", vm.cur); return 1; }
            choices++;
            if (!autoplay) {
                int i;
                show_text(&vm);
                for (i = 0; i < n; i++)
                    printf("  %2d) %s %s\n", i + 1, sh_script_str(&vm.sc, vm.sc.verb[opts[i][0]]),
                           opts[i][1] < 0 ? "" : sh_script_str(&vm.sc, vm.sc.subj[opts[i][0]][opts[i][1]]));
                {
                    char b[16];
                    if (!fgets(b, sizeof b, stdin)) return 0;
                    pick = atoi(b) - 1;
                    if (pick < 0 || pick >= n) pick = 0;
                }
            } else pick = sh_pick(n);
            if (verbose) printf("  > %s %s\n", sh_script_str(&vm.sc, vm.sc.verb[opts[pick][0]]),
                                opts[pick][1] < 0 ? "" : sh_script_str(&vm.sc, vm.sc.subj[opts[pick][0]][opts[pick][1]]));
            if (sh_vm_choose(&vm, opts[pick][0], opts[pick][1]) != SH_OK) {
                printf("PROBLEM choice %s %s has no record in %s\n", sh_script_str(&vm.sc, vm.sc.verb[opts[pick][0]]),
                       opts[pick][1] < 0 ? "" : sh_script_str(&vm.sc, vm.sc.subj[opts[pick][0]][opts[pick][1]]), vm.cur);
                return 1;
            }
            (void)nv;
            break;
        }
        case SH_EV_GFX:
            if (vm.gfx.name[0] && (vm.gfx.kind == SH_G_SHOW || vm.gfx.kind == SH_G_ADD || vm.gfx.kind == SH_G_FIRST ||
                                   vm.gfx.kind == SH_G_ANIM_LOAD || (vm.gfx.parts & SH_GS_NAME))) {
                FILE *f = open_ci("GRA/", vm.gfx.name, ".GRA");
                if (!f) printf("PROBLEM missing picture %s in %s\n", vm.gfx.name, vm.cur);
                else fclose(f);
            }
            if (verbose) printf("  [gfx %d %s parts %x style %x]\n", vm.gfx.kind, vm.gfx.name, vm.gfx.parts, vm.gfx.style);
            break;
        case SH_EV_SONG: if (verbose) printf("  [song %d]\n", vm.arg); break;
        case SH_EV_PAUSE: case SH_EV_EFFECT: break;
        case SH_EV_ENDING: printf("ENDING %d in %s after %ld steps\n", vm.arg, vm.cur, steps); return 0;
        case SH_EV_DONE: printf("DONE (last script returned) in %s after %ld steps\n", vm.cur, steps); return 0;
        case SH_EV_ERROR: printf("PROBLEM %s at %s:%04lx (byte %02x)\n", vm.err, vm.cur, (unsigned long)vm.pc,
                                 vm.pc < vm.sc.len ? vm.sc.d[vm.pc] : 0); return 1;
        }
    }
}
