/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the programs' own screens.  See sh_front.h and doc/frontend.md. */
#include "sh_front.h"

/* J_ADV1.EXE, data segment offsets: 1.1's (the CD release), + f->dsh in 1.0 (the floppy
 * release's, 23 October 1996), whose data lie 290 bytes on (the two start-up strings 299) */
#define SIS_PRESENTED_11 0x17E     /* "Presented by (C)JAST" */
#define SIS_PRESENTED_10 0x2A9
#define SIS_PRESENTED (SIS_PRESENTED_11 + f->dsh_str)
#define SIS_TITLE_PIC (0x193 + f->dsh_str)   /* "SANSI" */
#define SIS_THANKS_10 0x10E        /* 1.0 only: 4 near pointers, the Sakura Soft thank-you lines */
#define SIS_SONGS     (0x1AE + f->dsh)       /* the song table (sh_front_song_file) */
#define SIS_PTRS      (0xD38 + f->dsh)       /* the verb and subject menus' pointers (496, 24) */
#define SIS_MENU      (0x648 + f->dsh)       /* the title menu's description */
#define SIS_LOAD_MENU (0x7E6 + f->dsh)       /* LOAD 1-5 */
#define SIS_PRO_PAGES (0xD78 + f->dsh)       /* the prologue: pages of 25 near pointers to lines */
#define SIS_PRO_TIMES (0xF9E + f->dsh)       /* each page's time, in 100 ticks */
#define SIS_PRO_PIC   (0x1917 + f->dsh)      /* "SP_001" */

/* T_ADV1.EXE (Season of the Sakura), data segment offsets */
#define SAK_TITLE_PIC 0x17E        /* "saku_p", the title (640x400) */
#define SAK_TITLE_LOGO 0x185       /* "saku_t", its name (496x72) */
#define SAK_MENU      0x6DE        /* START GAME / LOAD / CHARACTER INTRO / QUIT */
#define SAK_LOAD_MENU 0x87C        /* LOAD 1-5 */
#define SAK_OP_PIC    0x1341       /* "SP_001", the cherry tree */
#define SAK_OP_TEXT   0x1348       /* "OP_01.OVL", the narration */
#define SAK_PETALS    0x1384       /* "sakura", the petals */
#define SAK_SONG      10           /* the opening's and the title's song (0x9926, 0xE675) */
#define OP_COL        10           /* the narration: column 10, line 384 (row 24) */
#define OP_Y          384
#define OP_PIC_Y      32           /* SP_001 at column 10, line 32 */
#define TITLE_LOGO_COL 8           /* saku_t at column 8, line 112 */
#define TITLE_LOGO_Y  112
#define PETALS_OPENING 380         /* the petals' bottom limits (0xE6FD, 0x99F1) */
#define PETALS_TITLE  285

/* MEI.EXE (Runaway City), data segment offsets */
#define RUN_JAST      0x142E       /* "JAST" */
#define RUN_MENU      0x60A        /* New Game / Continue / Game end */
#define RUN_LOAD_MENU 0x7A8        /* LOAD 1-5 */
#define RUN_SS_NAMES  0xE06        /* 13 near pointers: OP_001..OP_012, then the title OP_013 */
#define RUN_SS_TIMES  0xDCE        /* each slide's wait: two rows of 14 words, the second used
                                      when [0x234] (MIDI) is set, which the DOS program never does */
#define RUN_SYS_MENU  0x71E        /* SAVE / LOAD / END */
#define RUN_SAVE_MENU 0x832        /* SAVE 1-5 */
#define RUN_QUIT_MENU 0x9D0        /* CONTINUE / QUIT */
#define RUN_PTRS      0xD8E        /* the verb and subject menus' pointers (496, 24) */
#define RUN_SONG      21          /* the slideshow's song (0xCD48) */
#define RUN_SS_SLIDES 12           /* OP_001-OP_010 black first, OP_011 not; OP_012 whole screen */
#define RUN_SS_COL    20           /* a 40-column, 200-line buffer (0xCD3E) centred: (80 - 40) / 2 */
#define RUN_SS_Y      100          /* (400 - 200) / 2 */

/* Runaway City's ending (MEI 0xDA81) */
#define RUN_CREDITS   0x148E       /* 340 rows: a type byte (1 name, 2 picture, 3 heading), then a
                                      near pointer */
#define RUN_ROWS      340
#define RUN_MASK_OUT  0x144E       /* the picture changes' 16 mask words (0xD6BA out, 0xD8E6 in) */
#define RUN_MASK_IN   0x146E
#define RUN_FLAKES    0x1BEE       /* the flakes' two shapes: a row count, then the rows */
#define RUN_LOGO      0x143E       /* "TIARE_S", "TIARE_P" (0xD15F, as Sakura's 0xEAA0) */
#define RUN_LOGO_STAR 0x1446
#define RUN_END_SONG  16
#define RE_ROW        25           /* a row every 25 ticks, or later when its work takes longer */
#define RE_PIC_Y      52           /* the picture (480x296) at column 10, line 52 */
#define RE_HEAD_Y     370          /* a heading's line, a name's (in the band under the screen) */
#define RE_NAME_Y     400
#define RE_NAME_H     18           /* the name's strip, 640 by 18 */
#define RE_PASS       1            /* ticks a pass of a picture change takes (CPU-bound) */
#define SNOW_N        16
#define SNOW_BOTTOM   368
#define SNOW_STEP     12           /* the snow steps once 12 ticks have gone by */

#define PRO_Y   52                 /* (400 - 296) / 2: the picture's line (column 10) */
#define PRO_LINE 17                /* the text's line spacing */
#define PRO_PAGES_MAX 40

enum {
    ST_START, ST_SONG1, ST_PRESENTED, ST_THANKS, ST_TITLE,ST_TITLE_WHITE, ST_FADE, ST_MENU_OPEN, ST_MENU,
    ST_DONE,
    ST_PRO_START, ST_PRO_PIC, ST_PRO_SHOWN, ST_PRO_DIM, ST_PRO_PAGE, ST_PRO_ERASE, ST_PRO_NEXT,
    ST_PRO_UNDIM, ST_PRO_WHITE, ST_PRO_END, ST_PRO_CLEAR,
    ST_SAK_START, ST_OP_START, ST_OP_SHOWN, ST_OP_BLOCK, ST_OP_CHAR, ST_OP_NEXT, ST_OP_END,
    ST_FADE16, ST_FADE16_SET, ST_OP_DONE, ST_SAK_TITLE, ST_SAK_LOGO, ST_SAK_MENU,
    ST_RUN_START, ST_SS_SONG, ST_SS_JAST, ST_SS_JAST_ON, ST_SS_BLACK, ST_SS_LOAD, ST_SS_SHOW,
    ST_SS_NEXT, ST_SS_LAST, ST_SS_WHITE, ST_RUN_TITLE, ST_RUN_HELD,
    ST_CI_MENU, ST_CI_FADEOUT, ST_CI_PIC, ST_CI_SHOWN, ST_CI_KEYED,
    ST_END_START, ST_END_PIC, ST_END_OPEN, ST_END_PAGE, ST_END_PAGED, ST_END_SLIDE, ST_END_ROLL,
    ST_END_DONE, ST_LOGO, ST_LOGO_FLY, ST_LOGO_OUT, ST_LOGO_END,
    ST_OVER_WHITE, ST_OVER_HOLD, ST_OVER_CLEAR,
    ST_RE_START, ST_RE_SET, ST_RE_ROW, ST_RE_WAIT, ST_RE_PASS, ST_RE_PASSED, ST_RE_LOAD,
    ST_RE_FADE, ST_RE_HEAD, ST_RE_BLACK, ST_RE_COPY, ST_RE_DONE
};

/* Sakura's CHARACTER INTRO (T_ADV1 0xE80C) */
#define SAK_MENUS     0x6DE        /* the menus, 0x8A bytes each */
#define SAK_CI_FIRST  9            /* the character pages are menus 9-12 */
#define SAK_CI_LAST   12
#define SAK_LOOK_MENU 0x768        /* LOOK BACK / DON'T LOOK BACK */
#define SAK_CI_TABLE  0x125C       /* per character: its picture, its scene's script */
#define SAK_CI_SEEN   50           /* cdata.000: '3' at 50 + n once good ending n is reached */
#define SAK_HANKO     0x1362       /* "hanko", the stamp */

/* Sakura's good endings (T_ADV1 0xF713) */
#define SAK_ENDINGS   0x1396       /* per ending n (1-8), at + 4n: its picture, its epilogue */
#define SAK_CREDITS   0x13BA       /* the credits: per row a type byte, then a near pointer */
#define END_PIC_COL   11           /* the picture (464x400) at column 11, line 0 */
#define END_HOLD      400          /* after the epilogue, ticks */
#define END_SLIDE     29           /* the display start moved down a line a step, 5 ticks each */
#define END_STEPS     0x1540       /* the credits: 5440 steps, a row every 16 */
#define END_PETALS    390          /* the petals' bottom limit (0xF946) */
#define END_HEAD_Y    400          /* a heading's line, under the game screen; a name's 25 lower */
#define END_NAME_Y    425
/* the TIARE logo after them (0xEAA0) */
#define SAK_LOGO      0x136E       /* "TIARE_S", the logo (640x400) */
#define SAK_LOGO_STAR 0x1376       /* "TIARE_P", the star (48x32, colour 8 see-through) */
#define LOGO_FROM     181          /* the star's path: i from 179 down by 2 to -1, at */
#define LOGO_CURVE    147          /* (384 + i * i / 147, 180 - i); the screen gets steps 1, 3 .. 91 */
#define LOGO_STEPS_TICK 3          /* its 91 steps have no wait: about 0.3 s in DOSBox-X */
#define LOGO_HOLD     410          /* delay(4000): 4 s in ticks */
#define LOGO_HOLD_DOS 56           /* what it lasts on DOS (quirks.md Q16), as filmed */

static sh_u16 word_at(const sh_front *f, sh_u32 ofs)
{
    sh_u32 p = f->ds + ofs;
    if (p + 1 >= f->exe_len) return 0;
    return (sh_u16)(f->exe[p] | (f->exe[p + 1] << 8));
}

/* A NUL-ended string in the data segment, copied to out (at most max characters). */
static int string_at(const sh_front *f, sh_u32 ofs, char *out, int max)
{
    int n = 0;
    sh_u32 p = f->ds + ofs;
    while (p + n < f->exe_len && f->exe[p + n] && n < max) { out[n] = (char)f->exe[p + n]; n++; }
    out[n] = 0;
    return n;
}

/* 0 when the first n characters of a and b are the same */
static int strcmp_n(const char *a, const char *b, int n)
{
    int i;
    for (i = 0; i < n; i++) if (a[i] != b[i]) return 1;
    return 0;
}

/* Waits: the plain ones (0x105F:0x328, 0xCF65) end when ticks have gone by; the ones a
 * button or Ctrl ends early (0xCF04) only when more than ticks have. */
static void wait_ticks(sh_front *f, sh_u32 now, sh_u32 ticks, int skippable)
{
    f->until = now + ticks + (skippable ? 1 : 0);
    f->skippable = (sh_u8)skippable;
    f->skipped = 0;
    f->no_ctrl = 0;
}

static void pal_fill(sh_comp *c, int v)
{
    int i, k;
    for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) c->pal[i][k] = (sh_u8)v;
}

/* 0xCF0:0x9F: level 0 all white .. 15 the palette */
static void pal_white(sh_comp *c, sh_u8 pal[16][3], int level)
{
    int i, k;
    for (i = 0; i < 16; i++)
        for (k = 0; k < 3; k++) c->pal[i][k] = (sh_u8)(pal[i][k] * level / 15 + (15 - level));
}

/* ---- the pointer (J_ADV1 0x10C6:0x472 / 0x41F): the screen under it saved 5 bytes (40
 * pixels) wide from column x / 8, 32 lines; the 32x32 picture drawn at the exact x, clipped
 * at line 400 ---- */

#define CUR_SAVE_W 40

/* Where pixel (x, y) of the pointer or its saved block lands, or -1.  The program doesn't
 * clip at the right edge: video memory runs on, so what passes column 639 shows at the left
 * of the next line (quirks.md Q13).  Kept with orig_bugs; otherwise clipped. */
static sh_s32 cur_at(const sh_front *f, int x, int y)
{
    sh_s32 a;
    if (y < 0 || x < 0) return -1;
    if (x >= SH_SCR_W && !f->c->orig_bugs) return -1;
    a = (sh_s32)y * SH_SCR_W + x;
    return a < (sh_s32)SH_SCR_W * SH_SCR_H ? a : -1;
}

static void cursor_hide(sh_front *f)
{
    int r, k;
    if (!f->cur_on) return;
    for (r = 0; r < 32; r++)
        for (k = 0; k < CUR_SAVE_W; k++) {
            sh_s32 a = cur_at(f, f->cx + k, f->cy + r);
            if (a >= 0) f->c->scr[a] = f->cur_under[r * CUR_SAVE_W + k];
        }
    f->cur_on = 0;
}

static void cursor_show(sh_front *f, int image)
{
    int r, k;
    if (f->cur_on || !f->cur.pix || f->cur_hidden) return;
    f->cx = (sh_s16)(f->px & ~7);                     /* where the saved block starts */
    f->cy = f->py;
    for (r = 0; r < 32; r++)
        for (k = 0; k < CUR_SAVE_W; k++) {
            sh_s32 a = cur_at(f, f->cx + k, f->cy + r);
            if (a >= 0) f->cur_under[r * CUR_SAVE_W + k] = f->c->scr[a];
        }
    for (r = 0; r < 32 && f->py + r < SH_SCR_H; r++)     /* clipped at line 400 (0x1107F) */
        for (k = 0; k < 32; k++) {
            sh_s32 a = cur_at(f, f->px + k, f->py + r);
            sh_u8 p;
            if (a < 0 || image * 32 + k >= f->cur.w || r >= f->cur.h) continue;
            p = f->cur.pix[(sh_u32)r * f->cur.w + image * 32 + k];
            if (p != 8) f->c->scr[a] = p;
        }
    f->cur_on = 1;
}

/* ---- the menu (J_ADV1 0xA526 draw, 0xA9B3 run, 0xA84D put back) ---- */

/* Which menu is up.  The title's are in the title's form; the rest are the in-game card. */
enum { MK_TITLE, MK_TITLE_LOAD, MK_VERB, MK_SUBJ, MK_SYSTEM, MK_SAVE, MK_LOAD, MK_QUIT,
       MK_INTRO, MK_LOOK };

#define SIS_SYS_MENU  (0x75C + f->dsh)       /* SAVE / LOAD / QUIT */
#define SIS_SAVE_MENU (0x870 + f->dsh)       /* SAVE 1-5 */
#define SIS_QUIT_MENU (0xA0E + f->dsh)       /* CONTINUE / QUIT GAME */
#define GAME_MENU_X   496          /* the verb and subject menus' place (0xC68D) */
#define GAME_MENU_Y   24
#define GAME_PTR_X    615          /* the pointer after a new script (0xC670) */
#define GAME_PTR_Y    32
#define SAK_SYS_MENU  0x7F2        /* T_ADV1: SAVE / LOAD / QUIT */
#define SAK_SAVE_MENU 0x906        /* SAVE 1-5 */
#define SAK_QUIT_MENU 0xAA4        /* CONTINUE / QUIT */
#define SAK_PTRS      0x1224       /* the verb and subject menus' pointers (496, 24) */
#define CELL_W        128          /* Sakura's in-game cells (0x9FE8) */

/* Sakura's in-game form (T_ADV1 0x9FE8 draw, 0xA2F9 run): the box is the text box, the
 * entries four to a row in 128 x 16 cells.  The mouse is held to the rows used: the whole
 * width, or only the cells used when they fit on one row (0xA376). */
static int grid_rows(const sh_front *f) { return f->n ? (f->n * CELL_W - 1) / SH_BOX_W + 1 : 1; }
static int grid_x2(const sh_front *f)
{
    return grid_rows(f) == 1 ? SH_BOX_X + f->n * CELL_W : SH_BOX_X + SH_BOX_W;
}
static int grid_y2(const sh_front *f) { return SH_BOX_Y + grid_rows(f) * 16 - 1; }
static int grid_cell(const sh_front *f)
{
    return (f->px - SH_BOX_X) / CELL_W + (f->py - SH_BOX_Y) / 16 * (SH_BOX_W / CELL_W);
}
static void grid_invert(sh_front *f, int cell)
{
    int x = SH_BOX_X + cell % (SH_BOX_W / CELL_W) * CELL_W, y = SH_BOX_Y + cell / (SH_BOX_W / CELL_W) * 16;
    sh_comp_invert(f->c, x, y, x + CELL_W - 1, y + 15);
}

static void menu_read(sh_front *f, sh_u32 desc)
{
    int i, w = 0;
    f->n = (sh_u8)word_at(f, desc);
    if (f->n > SH_MENU_MAX) f->n = SH_MENU_MAX;
    f->mx = (sh_s16)(word_at(f, desc + 2) & ~7);
    f->my = (sh_s16)word_at(f, desc + 4);
    for (i = 0; i < f->n; i++) {
        sh_u32 e = desc + 0x0A + (sh_u32)i * 8;          /* far pointer, value, type */
        int len = string_at(f, word_at(f, e), f->label[i], SH_MENU_CHARS);
        f->value[i] = (sh_s16)word_at(f, e + 4);
        if (len > w) w = len;
    }
    f->mw = (sh_s16)w;                                  /* the longest entry */
}

static int menu_x2(const sh_front *f) { return f->mx + f->mw * 8; }
static int menu_y2(const sh_front *f) { return f->my + f->n * 16; }

static void menu_save(sh_front *f, int restore)
{
    int r, k;
    if (f->form == 2) {                   /* the text box's own clear (0xC93B), both ways */
        sh_comp_text(f->c, f->box_open ? SH_T_CLEAR : SH_T_OPEN, 0, 0, "", 0);
        f->box_open = 1;
        return;
    }
    if (!restore) {
        if (f->form) {                    /* the card: 160 wide from 2 columns left, 24 up
                                             (MEI: 16 up, 0xA3F0) */
            int top = f->game == SH_FRONT_RUNAWAY ? 16 : 24;
            f->sx = (sh_s16)(f->mx - 16); f->sy = (sh_s16)(f->my - top);
            f->sw = 160; f->sh = (sh_s16)(f->n * 16 + top + 16);
        } else {                          /* the box and its three outlines */
            f->sx = (sh_s16)(f->mx - 3); f->sy = (sh_s16)(f->my - 3);
            f->sw = (sh_s16)(f->mw * 8 + 7); f->sh = (sh_s16)(f->n * 16 + 7);
        }
        if ((sh_u32)f->sw * (sh_u32)f->sh > sizeof f->under) f->sh = (sh_s16)(sizeof f->under / (sh_u32)f->sw);
    }
    for (r = 0; r < f->sh; r++)
        for (k = 0; k < f->sw; k++) {
            int x = f->sx + k, y = f->sy + r;
            sh_u8 *s;
            if (x < 0 || x >= SH_SCR_W || y < 0 || y >= SH_SCR_H) continue;
            s = f->c->scr + (sh_u32)y * SH_SCR_W + x;
            if (restore) *s = f->under[r * f->sw + k]; else f->under[r * f->sw + k] = *s;
        }
}

/* Lines sy.. (h of them) of the card picture at (x, y), opaque (0xF82:0) */
static void card_piece(sh_front *f, int x, int y, int sy, int h)
{
    int r, k;
    for (r = 0; r < h; r++)
        for (k = 0; k < f->card.w; k++) {
            int tx = x + k, ty = y + r;
            if (tx < 0 || tx >= SH_SCR_W || ty < 0 || ty >= SH_SCR_H || sy + r >= f->card.h) continue;
            f->c->scr[(sh_u32)ty * SH_SCR_W + tx] = f->card.pix[(sh_u32)(sy + r) * f->card.w + k];
        }
}

static void menu_draw(sh_front *f)
{
    sh_comp *c = f->c;
    int x1 = f->mx, y1 = f->my, x2 = menu_x2(f), y2 = menu_y2(f), i, n;
    menu_save(f, 0);
    if (f->form == 2) {                   /* plain colour 15 (0x12B85), a cell each */
        for (i = 0; i < f->n; i++) {
            for (n = 0; f->label[i][n]; n++) ;
            sh_comp_print(c, SH_BOX_X + i % (SH_BOX_W / CELL_W) * CELL_W,
                          SH_BOX_Y + i / (SH_BOX_W / CELL_W) * 16, f->label[i], n, 0x0F, -1);
        }
    } else if (f->form) {                 /* the in-game card ([0x63C] = 1), M_DAT pieces */
        /* MEI's card (0xA489) has a 16-line top, and its entries are plain colour 15 */
        int top = f->game == SH_FRONT_RUNAWAY ? 16 : 24;
        if (f->card.pix) {
            card_piece(f, x1 - 16, y1 - top, 0, top);
            for (i = 0; i < f->n; i++) card_piece(f, x1 - 16, y1 + i * 16, top, 16);
            card_piece(f, x1 - 16, y2, top + 16, 16);
        } else
            sh_comp_box(c, x1, y1, x2, y2, 15, 1);
        for (i = 0; i < f->n; i++) {
            for (n = 0; f->label[i][n]; n++) ;
            sh_comp_print(c, x1, y1 + i * 16, f->label[i], n,
                          f->game == SH_FRONT_RUNAWAY ? 0x0F : 0x10, -1);   /* 3SIS: bold, colour 0 */
        }
    } else {                              /* the title's form ([0x63C] = 0) */
        sh_comp_box(c, x1 - 3, y1 - 3, x2 + 3, y2 + 3, 15, 0);
        sh_comp_box(c, x1 - 2, y1 - 2, x2 + 2, y2 + 2, 0, 0);
        sh_comp_box(c, x1 - 1, y1 - 1, x2 + 1, y2 + 1, 15, 0);
        sh_comp_box(c, x1, y1, x2, y2, 0, 1);
        for (i = 0; i < f->n; i++) {
            for (n = 0; f->label[i][n]; n++) ;
            sh_comp_print(c, x1, y1 + i * 16, f->label[i], n, 0x0F, -1);
        }
    }
    f->row = -1;
}

/* The verb menu (0xC6A3): the script's verbs that are on, in order; or the chosen verb's
 * subjects that are on (0xC7F8).  Labels are the option strings (after the ID byte);
 * values the indexes for sh_vm_choose. */
static void menu_from_script(sh_front *f, int subjects)
{
    const sh_vm *vm = f->vm;
    int i, k, cnt = subjects ? vm->sc.nsubj[f->verb] : vm->sc.nverbs;
    f->n = 0;
    for (i = 0; i < cnt && f->n < SH_MENU_MAX; i++) {
        const char *s;
        if (subjects ? !sh_vm_subj_on(vm, f->verb, i) : !sh_vm_verb_on(vm, i)) continue;
        s = sh_script_str(&vm->sc, subjects ? vm->sc.subj[f->verb][i] : vm->sc.verb[i]);
        for (k = 0; k < SH_MENU_CHARS && s[k]; k++) f->label[f->n][k] = s[k];
        f->label[f->n][k] = 0;
        f->value[f->n] = (sh_s16)i;
        f->n++;
    }
    f->mx = GAME_MENU_X; f->my = GAME_MENU_Y;
}

/* Set the menu of kind k up (drawn by ST_MENU_OPEN). */
static void open_menu(sh_front *f, int k)
{
    f->kind = (sh_u8)k;
    f->form = (sh_u8)(k != MK_TITLE && k != MK_TITLE_LOAD && k != MK_INTRO && k != MK_LOOK);
    f->menu_desc = k == MK_TITLE ? SIS_MENU : k == MK_TITLE_LOAD || k == MK_LOAD ? SIS_LOAD_MENU :
                   k == MK_SYSTEM ? SIS_SYS_MENU : k == MK_SAVE ? SIS_SAVE_MENU :
                   k == MK_QUIT ? SIS_QUIT_MENU : 0;
    if (f->game == SH_FRONT_SAKURA) {
        f->menu_desc = k == MK_TITLE ? SAK_MENU : k == MK_TITLE_LOAD || k == MK_LOAD ? SAK_LOAD_MENU :
                       k == MK_SYSTEM ? SAK_SYS_MENU : k == MK_SAVE ? SAK_SAVE_MENU :
                       k == MK_QUIT ? SAK_QUIT_MENU : k == MK_LOOK ? SAK_LOOK_MENU :
                       k == MK_INTRO ? SAK_MENUS + (sh_u16)f->ci_page * 0x8A : 0;
        if (f->form) f->form = 2;
    }
    if (f->game == SH_FRONT_RUNAWAY)      /* J_ADV1's menus, 0x3E bytes lower (MEI 0xBEB5) */
        f->menu_desc = k == MK_TITLE ? RUN_MENU : k == MK_TITLE_LOAD || k == MK_LOAD ? RUN_LOAD_MENU :
                       k == MK_SYSTEM ? RUN_SYS_MENU : k == MK_SAVE ? RUN_SAVE_MENU :
                       k == MK_QUIT ? RUN_QUIT_MENU : 0;
    f->cur_hidden = (sh_u8)(f->game == SH_FRONT_SAKURA);
    if (k == MK_VERB) { f->px = f->vpx; f->py = f->vpy; }      /* set before the menu (0xC770) */
    if (k == MK_SUBJ) { f->px = f->spx; f->py = f->spy; }
}

static void menu_mark(sh_front *f, int row)
{
    if (row == f->row) return;
    if (f->form == 2) {                   /* 0xA47E: the old cell back, the new one lit */
        if (f->row >= 0) grid_invert(f, f->row);
        if (row >= 0) grid_invert(f, row);
        f->row = (sh_s16)row;
        return;
    }
    cursor_hide(f);
    if (f->row >= 0) sh_comp_invert(f->c, f->mx, f->my + f->row * 16, menu_x2(f) - 1, f->my + f->row * 16 + 15);
    if (row >= 0) sh_comp_invert(f->c, f->mx, f->my + row * 16, menu_x2(f) - 1, f->my + row * 16 + 15);
    f->row = (sh_s16)row;
    cursor_show(f, 0);
}

/* The pointer moved: held inside the box (the mouse limits the program sets); the row under
 * it is highlighted. */
static void pointer_to(sh_front *f, int x, int y)
{
    int x2 = menu_x2(f), y2 = menu_y2(f) - 1;
    if (f->form == 2) {                   /* no pointer shows; the cell under it is lit */
        if (x < SH_BOX_X) x = SH_BOX_X;
        if (x > grid_x2(f)) x = grid_x2(f);
        if (y < SH_BOX_Y) y = SH_BOX_Y;
        if (y > grid_y2(f)) y = grid_y2(f);
        f->px = (sh_s16)x; f->py = (sh_s16)y;
        menu_mark(f, grid_cell(f));
        return;
    }
    if (x < f->mx) x = f->mx;
    if (x > x2) x = x2;
    if (y < f->my) y = f->my;
    if (y > y2) y = y2;
    if (x != f->px || y != f->py || !f->cur_on) {
        cursor_hide(f);
        f->px = (sh_s16)x; f->py = (sh_s16)y;
        cursor_show(f, 0);
    }
    menu_mark(f, (f->py - f->my) / 16);
}

/* The arrow keys (0xA89E): the pointer to a row's right edge, wrapping round. */
static void key_row(sh_front *f, const sh_input *in)
{
    int row = (f->py - f->my) / 16;
    if (f->form == 2) {                   /* 0xA15E: by cells, left / right along the rows */
        int cols = SH_BOX_W / CELL_W, col = (f->px - SH_BOX_X) / CELL_W, cx, cy;
        row = (f->py - SH_BOX_Y) / 16;
        if (in->last) col++;
        if (in->first) col--;
        if (in->up) row--;
        if (in->down) row++;
        cx = col * CELL_W + SH_BOX_X;
        if (cx < SH_BOX_X) { col = cols - 1; row--; }
        if (cx >= grid_x2(f)) { col = 0; row++; }
        cy = row * 16 + SH_BOX_Y;
        if (cy < SH_BOX_Y) { col = (f->n - 1) % cols; row = (f->n - 1) / cols; }
        if (cy >= grid_y2(f)) row = 0;
        if (cols * row + col >= f->n) col = row = 0;
        pointer_to(f, (col + 1) * CELL_W + SH_BOX_X - 8, row * 16 + SH_BOX_Y + 8);
        return;
    }
    if (in->up) row--;
    if (in->down) row++;
    if (in->last) row = f->n - 1;
    if (in->first) row = 0;
    if (row < 0) row = f->n - 1;
    if (row >= f->n) row = 0;
    pointer_to(f, menu_x2(f) - 2, f->my + row * 16 + 8);
}

/* ---- Season of the Sakura's petals (doc/petals.md): set-up 0xF461, step 0xEC7D, end
 * 0xF68C.  Each petal keeps the screen under its 16x16 place.  Addresses run on through
 * video memory, so a petal at column 80 shows at the left edge, a line lower. ---- */

static sh_s32 pet_at(int col, int y, int r, int k)
{
    sh_s32 a = ((sh_s32)y + r) * SH_SCR_W + col * 8 + k;
    return a >= 0 && a < (sh_s32)SH_SCR_W * SH_SCR_HX ? a : -1;
}

static void petal_put(sh_front *f, int i, int x, int y, int save)
{
    int r, k, col = x / 8;
    for (r = 0; r < 16; r++)
        for (k = 0; k < 16; k++) {
            sh_s32 a = pet_at(col, y, r, k);
            if (a < 0) continue;
            if (save) f->pet_under[i][r * 16 + k] = f->c->scr[a];
            else f->c->scr[a] = f->pet_under[i][r * 16 + k];
        }
}

static void petal_draw(sh_front *f, int i)
{
    const sh_petal *p = &f->pet.p[i];
    int r, k, fr = sh_petals_frame(p), col = p->x / 8;
    if (!f->petal_pic.pix || fr * 16 + 16 > f->petal_pic.w || f->petal_pic.h < 16) return;
    for (r = 0; r < 16; r++)
        for (k = 0; k < 16; k++) {
            sh_u8 v = f->petal_pic.pix[(sh_u32)r * f->petal_pic.w + fr * 16 + k];
            sh_s32 a = pet_at(col, p->y, r, k);
            if (a >= 0 && v != 15) f->c->scr[a] = v;
        }
}

/* Set-up: only if none are falling; the screen under each is kept, nothing drawn yet. */
static void petals_start(sh_front *f, int limit)
{
    int i;
    f->pet.limit = (sh_s16)limit;
    if (f->pet_on) return;
    f->pet_on = 1;
    sh_petals_init(&f->pet, limit, f->c->rnd);
    for (i = 0; i < SH_PETALS; i++) petal_put(f, i, f->pet.p[i].x, f->pet.p[i].y, 1);
}

/* The idle work: a step once more than 10 ticks have gone by since the last.  All are taken
 * off (in order), all move, the screen under each new place is kept, all are drawn. */
static void petals_idle(sh_front *f, sh_u32 now)
{
    sh_s16 ox[SH_PETALS], oy[SH_PETALS];
    int i;
    if (!f->pet_on || now - f->pet_stamp <= 10) return;
    for (i = 0; i < SH_PETALS; i++) { ox[i] = f->pet.p[i].x; oy[i] = f->pet.p[i].y; }
    sh_petals_step(&f->pet);
    for (i = 0; i < SH_PETALS; i++) petal_put(f, i, ox[i], oy[i], 0);
    for (i = 0; i < SH_PETALS; i++) petal_put(f, i, f->pet.p[i].x, f->pet.p[i].y, 1);
    for (i = 0; i < SH_PETALS; i++) petal_draw(f, i);
    f->pet_stamp = now;
}

static void petals_end(sh_front *f)
{
    int i;
    if (!f->pet_on) return;
    for (i = 0; i < SH_PETALS; i++) petal_put(f, i, f->pet.p[i].x, f->pet.p[i].y, 0);
    f->pet_on = 0;
}

/* T_ADV1 0xE3CD: the palette at level/16 (17 steps), each step's wait (10 or 15 ticks, a
 * click ends it) before it is set. */
static void pal_level(sh_comp *c, sh_u8 pal[16][3], int level)
{
    int i, k;
    for (i = 0; i < 16; i++)
        for (k = 0; k < 3; k++) c->pal[i][k] = (sh_u8)((pal[i][k] * level) >> 4);
}

/* ---- The Three Sisters' Story: start-up and title (J_ADV1 0x98B7) ---- */

void sh_front_init(sh_front *f, sh_comp *c, const sh_u8 *exe, sh_u32 exe_len, sh_u32 ds)
{
    sh_u32 i;
    sh_u8 *z = (sh_u8 *)f;
    for (i = 0; i < sizeof *f; i++) z[i] = 0;
    f->c = c; f->exe = exe; f->exe_len = exe_len; f->ds = ds;
    f->game = (sh_u8)(c->ver == 3 ? SH_FRONT_SAKURA : ds == 0x178F0 ? SH_FRONT_RUNAWAY : SH_FRONT_3SIS);
    if (f->game == SH_FRONT_3SIS) {                     /* 1.0 or 1.1: where "Presented by" is */
        char s[16];
        string_at(f, SIS_PRESENTED_10, s, 12);
        if (!strcmp_n(s, "Presented by", 12)) { f->sis10 = 1; f->dsh = 290; f->dsh_str = 299; }
    }
    f->state = ST_START;
    f->fade_wait = (sh_u8)(f->game == SH_FRONT_RUNAWAY ? 10 : 15);
    open_menu(f, MK_TITLE);
    f->row = -1;
    f->vpx = f->spx = (sh_s16)word_at(f, SIS_PTRS);    /* the remembered pointers' start */
    f->vpy = f->spy = (sh_s16)word_at(f, SIS_PTRS + 2);   /* (DS:0xD38: 496, 24) */
    if (f->game == SH_FRONT_RUNAWAY) {
        f->vpx = (sh_s16)word_at(f, RUN_PTRS);     f->vpy = (sh_s16)word_at(f, RUN_PTRS + 2);
        f->spx = (sh_s16)word_at(f, RUN_PTRS + 4); f->spy = (sh_s16)word_at(f, RUN_PTRS + 6);
    }
    if (c->host.load_pic(c->host.ctx, "MS_CUR", &f->cur) != SH_OK) f->cur.pix = 0;
    if (c->host.load_pic(c->host.ctx, "M_DAT", &f->card) != SH_OK) f->card.pix = 0;
    if (f->game == SH_FRONT_SAKURA) {
        char name[16];
        f->vpx = (sh_s16)word_at(f, SAK_PTRS);     f->vpy = (sh_s16)word_at(f, SAK_PTRS + 2);
        f->spx = (sh_s16)word_at(f, SAK_PTRS + 4); f->spy = (sh_s16)word_at(f, SAK_PTRS + 6);
        string_at(f, SAK_OP_TEXT, f->want, 12);
        string_at(f, SAK_PETALS, name, 12);
        if (c->host.load_pic(c->host.ctx, name, &f->petal_pic) != SH_OK) f->petal_pic.pix = 0;
    }
}

const char *sh_front_file(const sh_front *f) { return f->want[0] ? f->want : 0; }

void sh_front_give_file(sh_front *f, const sh_u8 *data, sh_u32 len)
{
    f->text = data; f->text_len = data ? len : 0;
    f->want[0] = 0;
}

void sh_front_title(sh_front *f)
{
    f->state = f->game == SH_FRONT_SAKURA ? ST_SAK_START :
               f->game == SH_FRONT_RUNAWAY ? ST_RUN_START : ST_START;
    f->until = 0;
    open_menu(f, MK_TITLE);
}

int sh_front_in_menu(const sh_front *f) { return f->state == ST_MENU; }

void sh_front_intro(sh_front *f, const sh_u8 *cdata)
{
    f->cdata = cdata;
    f->ci_page = SAK_CI_FIRST;
    f->until = 0;
    f->state = ST_CI_MENU;
}

void sh_front_ending(sh_front *f, int n, const char *hero)
{
    int i;
    for (i = 0; hero && hero[i] && i < (int)sizeof f->hero - 1; i++) f->hero[i] = hero[i];
    f->hero[i] = 0;
    f->end_n = (sh_u8)n;
    string_at(f, word_at(f, SAK_ENDINGS + 4u * (sh_u32)n + 2), f->want, 12);
    f->text = 0; f->text_len = 0;
    f->until = 0;
    f->state = ST_END_START;
}

void sh_front_game_over(sh_front *f, int how)
{
    int i, k;
    for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->op_pal[i][k] = f->c->pal[i][k];
    f->until = 0;
    f->arg2 = (sh_s16)how;
    if (how == SH_OVER_BLACK) {                  /* J_ADV1 0xD087: 17 steps, each after its wait */
        f->fade_up = 0; f->fade_t = 10; f->level = 0;
        f->fade_next = ST_OVER_CLEAR;
        f->state = ST_FADE16;
        return;
    }
    f->level = 15;                               /* T_ADV1 0xE2E5, J_ADV1 0xCF9F */
    f->state = ST_OVER_WHITE;
}

void sh_front_menu_again(sh_front *f)
{
    if (f->game == SH_FRONT_SAKURA) { f->state = ST_SAK_MENU; return; }   /* 0x99FA */
    open_menu(f, MK_TITLE);
    f->state = ST_MENU_OPEN;
}

void sh_front_choice(sh_front *f, const sh_vm *vm, int new_script)
{
    f->vm = vm;
    f->box_open = vm->box_open;
    if (new_script) {                                  /* 0xC66A (T_ADV1 0xD807) */
        f->vpx = f->spx = GAME_PTR_X;
        f->vpy = f->spy = GAME_PTR_Y;
    }
    sh_front_choice_again(f);
}

void sh_front_choice_again(sh_front *f)
{
    open_menu(f, MK_VERB);
    f->state = ST_MENU_OPEN;
    f->until = 0;
}

void sh_front_free(sh_front *f)
{
    if (f->cur.pix) f->c->host.free_pic(f->c->host.ctx, &f->cur);
    if (f->card.pix) f->c->host.free_pic(f->c->host.ctx, &f->card);
    if (f->petal_pic.pix) f->c->host.free_pic(f->c->host.ctx, &f->petal_pic);
    if (f->ss_img.pix) f->c->host.free_pic(f->c->host.ctx, &f->ss_img);
    if (f->star.pix) f->c->host.free_pic(f->c->host.ctx, &f->star);
    f->ss_img.pix = 0;
    f->star.pix = 0;
    f->cur.pix = 0;
    f->card.pix = 0;
    f->petal_pic.pix = 0;
}

int sh_front_song_file(const sh_front *f, int n, char *out, int max)
{
    sh_u32 table = f->game == SH_FRONT_SAKURA ? 0x196 : f->game == SH_FRONT_RUNAWAY ? 0x188 : SIS_SONGS;
    sh_u16 ptr;
    int k;
    out[0] = 0;
    if (n < 1 || n > 63) return 0;
    ptr = word_at(f, table + 2u * (sh_u32)n);
    if (!ptr || f->ds + ptr >= f->exe_len) return 0;
    k = string_at(f, ptr, out, max);
    /* past the table's end the pointers are the .MID table's */
    if (k < 3 || out[k - 2] != '.' || (out[k - 1] != 'M' && out[k - 1] != 'm')) { out[0] = 0; return 0; }
    return k;
}

static int step(sh_front *f, sh_u32 now, const sh_input *in);

/* Runaway City's slideshow waits (0xCBC4) count from f->stamp, set before the last slide was
 * shown, so a slide's time includes its dissolve; they end when more than n ticks have gone
 * by, early on a button or Ctrl, which cuts the slideshow short. */
static void ss_wait(sh_front *f, sh_u32 n)
{
    f->until = f->stamp + n + 1;
    f->skippable = 1;
    f->skipped = 0;
}

static void ss_free(sh_front *f)
{
    if (f->ss_img.pix) f->c->host.free_pic(f->c->host.ctx, &f->ss_img);
    f->ss_img.pix = 0;
}

/* Cut short (0xD037): the title blacks the screen out and shows its picture at once. */
static int ss_cut(sh_front *f)
{
    ss_free(f);
    f->ss_abort = 1;
    f->state = ST_RUN_TITLE;
    return SH_FE_RUN;
}

static int finish(sh_front *f, int result, int arg, int arg2)
{
    f->result = (sh_s16)result; f->arg = (sh_s16)arg; f->arg2 = (sh_s16)arg2;
    f->state = ST_DONE;
    return SH_FE_DONE;
}

static int reopen(sh_front *f, int k)
{
    open_menu(f, k);
    f->state = ST_MENU_OPEN;
    return SH_FE_RUN;
}

/* A menu has given pick (its value, or -1 for a right click or no row). */
static int menu_picked(sh_front *f, int pick)
{
    if (f->game == SH_FRONT_SAKURA && f->kind == MK_VERB && pick == -1) {
        f->vpx = f->px; f->vpy = f->py;   /* 0xD92D, then the runner's system menu (0xD3F1) */
        return reopen(f, MK_SYSTEM);
    }
    if (f->kind == MK_INTRO) {            /* the jump table (0xE8C0, values -2..14) */
        if (pick == -2) {                 /* NEXT PAGE / FIRST PAGE */
            f->ci_page = (sh_u8)(f->ci_page >= SAK_CI_LAST ? SAK_CI_FIRST : f->ci_page + 1);
            return reopen(f, MK_INTRO);
        }
        if (pick < 1 || pick > 16) return finish(f, SH_INTRO_BACK, 0, 0);
        f->ci_pick = (sh_u8)pick;
        f->state = ST_CI_FADEOUT;
        return SH_FE_RUN;
    }
    if (f->kind == MK_LOOK) {             /* LOOK BACK: the scene; else the page again */
        if (pick == 1) {
            string_at(f, word_at(f, SAK_CI_TABLE + 2 + (sh_u32)f->ci_pick * 4), f->play, 15);
            return finish(f, SH_INTRO_PLAY, f->ci_pick, 0);
        }
        f->state = ST_CI_MENU;
        return SH_FE_RUN;
    }
    if (f->game == SH_FRONT_SAKURA && (f->kind == MK_TITLE || f->kind == MK_TITLE_LOAD)) {
        petals_end(f);                    /* T_ADV1: the petals end first (0x9A4E) */
        if (f->kind == MK_TITLE) {        /* the jump table (0x9A61, values -2..6) */
            if (pick == 1) return reopen(f, MK_TITLE_LOAD);
            if (pick == 6 || pick == -2) return finish(f, pick, 0, 0);
            if (pick == 3) return finish(f, SH_TITLE_INTRO, 0, 0);
            f->state = ST_SAK_MENU;       /* the menu again, with new petals (0x9A1A) */
            return SH_FE_RUN;
        }
        if (pick == -1) { f->state = ST_SAK_MENU; return SH_FE_RUN; }   /* 0x9D0:0x116(-1) */
        return finish(f, SH_TITLE_LOAD, pick, 0);
    }
    switch (f->kind) {
    case MK_TITLE:                        /* the title's jump table (0x9A3C) */
        if (pick == SH_TITLE_CONTINUE) return reopen(f, MK_TITLE_LOAD);
        if (pick == SH_TITLE_NEW || pick == SH_TITLE_END) return finish(f, pick, 0, 0);
        return reopen(f, MK_TITLE);
    case MK_TITLE_LOAD:
        if (pick == -1) return reopen(f, MK_TITLE);
        return finish(f, SH_TITLE_LOAD, pick, 0);
    case MK_VERB:                         /* 0xC790: where the pointer was left is kept */
        f->vpx = f->px; f->vpy = f->py;
        if (pick == -1) return reopen(f, MK_SYSTEM);                 /* 0xCB0F -> 0xC1FE */
        f->verb = (sh_s16)pick;
        return reopen(f, MK_SUBJ);
    case MK_SUBJ:
        f->spx = f->px; f->spy = f->py;
        if (pick == -1) return reopen(f, MK_VERB);
        return finish(f, SH_GM_PICK, f->verb, pick);
    case MK_SYSTEM:                       /* 0xC1FE */
        if (pick == 1) return reopen(f, MK_SAVE);
        if (pick == 2) return reopen(f, MK_LOAD);
        if (pick == 3) return reopen(f, MK_QUIT);
        return reopen(f, MK_VERB);
    case MK_SAVE:                         /* 0xC13A: saved or not, the verbs again */
        if (pick == -1) return reopen(f, MK_VERB);
        return finish(f, SH_GM_SAVE, pick, 0);
    case MK_LOAD:                         /* 0xC19A */
        if (pick == -1) return reopen(f, MK_VERB);
        return finish(f, SH_GM_LOAD, pick, 0);
    case MK_QUIT:                         /* CONTINUE (1) or QUIT GAME (2) */
        if (pick == 2) return finish(f, SH_GM_QUIT, 0, 0);
        return reopen(f, MK_VERB);
    }
    return finish(f, -1, 0, 0);
}

/* ---- Sakura's good endings (T_ADV1 0xF713) ---- */

/* The epilogue's box (0xC84E with [0x52C] set): an outline in colour 8 one pixel outside it,
 * the inside cleared. */
static void end_box(sh_front *f)
{
    sh_comp_box(f->c, SH_BOX_X - 1, SH_BOX_Y - 1, SH_BOX_X + SH_BOX_W, SH_BOX_Y + SH_BOX_H, 8, 0);
    sh_comp_box(f->c, SH_BOX_X, SH_BOX_Y, SH_BOX_X + SH_BOX_W - 1, SH_BOX_Y + SH_BOX_H - 1, 0, 1);
}

/* A piece of text at the box's column tcol, row ty, as the text loop prints it (0xCA96): as
 * many characters as fit, the rest from column 0 of the next row; a shadow (colour 0x10, a
 * line lower), then the text in colour 0x18 ([0x52E] set, 0xCB58). */
static void end_piece(sh_front *f, const char *s, int n)
{
    while (n > 0) {
        int k = 64 - f->tcol;
        if (k > n) k = n;
        if (k > 0 && f->ty < SH_BOX_H / 16) {
            int x = SH_BOX_X + f->tcol * 8, y = SH_BOX_Y + f->ty * 16;
            sh_comp_print(f->c, x + 1, y + 1, s, k, 0x10, -1);
            sh_comp_print(f->c, x, y, s, k, 0x18, -1);
        }
        f->tcol = (sh_s16)(f->tcol + k);
        s += k; n -= k;
        if (f->tcol >= 64) { f->tcol = 0; f->ty++; }
    }
}

/* Print up to the next 01 (the page's end) or 00 (the text's); returns that byte.  %nnn is a
 * name, printed with the text after it (%001 the hero, the only one the epilogues use). */
static sh_u8 end_page(sh_front *f)
{
    char piece[160];
    int n = 0;
    while (f->pos < f->text_len) {
        sh_u8 ch = f->text[f->pos];
        if (ch == '%' && f->pos + 3 < f->text_len) {
            int k, num = (f->text[f->pos + 1] - '0') * 100 + (f->text[f->pos + 2] - '0') * 10 +
                         (f->text[f->pos + 3] - '0');
            if (n) { end_piece(f, piece, n); n = 0; }
            if (num == 1)
                for (k = 0; f->hero[k] && n < (int)sizeof piece; k++) piece[n++] = f->hero[k];
            f->pos += 4;
            continue;
        }
        if (ch >= 0x20) {
            if (n < (int)sizeof piece) piece[n++] = (char)ch;
            f->pos++;
            continue;
        }
        if (n) { end_piece(f, piece, n); n = 0; }
        f->pos++;
        if (ch == 0x0A) { f->tcol = 0; f->ty++; continue; }
        if (ch == 0x01 || ch == 0x00) return ch;
    }
    if (n) end_piece(f, piece, n);
    return 0;
}

/* A row of the credits (0xF97F): a name (type 1) clears its line and is drawn centred on it;
 * a heading (2) clears the 80 lines under the game screen and is drawn on the first; 0 is
 * nothing (among them the rows naming pictures, ED_002.., which the program never shows). */
static void end_row(sh_front *f, int row)
{
    sh_u32 o = SAK_CREDITS + 4u * (sh_u32)row;
    int type = f->ds + o < f->exe_len ? (signed char)f->exe[f->ds + o] : 0, n, y;
    char s[48];
    if (type != 1 && type != 2) return;
    n = string_at(f, word_at(f, o + 2), s, 40);
    y = type == 1 ? END_NAME_Y : END_HEAD_Y;
    sh_comp_box(f->c, 0, y, SH_SCR_W - 1, y + (type == 1 ? 17 : 79), 0, 1);
    sh_comp_print(f->c, 320 - n * 4, y, s, n, 0x28, -1);      /* colour 0xF8, bold to the right */
}

/* The logo's star at step i (x 384 + tcol, line 180 - i): drawn at its exact x, colour 8
 * see-through (0xFF7:0x66C); or taken off, the 7 bytes from its column put back from the
 * logo (0x11DD:0x6). */
static void logo_star(sh_front *f, int tcol, int i, int draw)
{
    int x = 384 + tcol, y = 180 - i, r, k;
    for (r = 0; r < 32 && r < (int)f->star.h; r++) {
        sh_u8 *o;
        if (y + r < 0 || y + r >= SH_SCR_H) continue;
        o = f->c->scr + (sh_u32)(y + r) * SH_SCR_W;
        if (draw) {
            for (k = 0; k < 48 && k < (int)f->star.w; k++) {
                sh_u8 v = f->star.pix[(sh_u32)r * f->star.w + k];
                if (v != 8 && x + k >= 0 && x + k < SH_SCR_W) o[x + k] = v;
            }
        } else {
            int x0 = (x / 8) * 8;
            for (k = x0; k < x0 + 56 && k < SH_SCR_W; k++)
                if (k >= 0) o[k] = f->ss_img.pix[(sh_u32)(y + r) * f->ss_img.w + k];
        }
    }
}

/* ---- Runaway City's ending (MEI 0xDA81) ---- */

/* Borland's rand() * n / 32768, the program's one generator */
static sh_s16 rnd_n(sh_front *f, sh_s32 n)
{
    sh_u32 *s = f->c->rnd;
    *s = *s * 22695477ul + 1ul;
    return (sh_s16)(((sh_s32)((*s >> 16) & 0x7FFF) * n) / 32768L);
}

static int sjis_lead(sh_u8 a) { return (a >= 0x81 && a <= 0x9F) || (a >= 0xE0 && a <= 0xFC); }

/* A plain wait to tick until (0x10BC:0x320 and the row loop's), the snow stepping or not */
static void re_until(sh_front *f, sh_u32 until, int snow)
{
    f->until = until;
    f->skippable = 0; f->skipped = 0; f->no_ctrl = 0;
    f->sn_on = (sh_u8)snow;
}

/* A row's text, or (unless orig_bugs) with JAST's slips mended: full-width letters (Shift-JIS
 * 0x82 0x4F..) as plain ones (quirks.md Q18), "ASISTANT" (Q21). */
static int re_text(sh_front *f, sh_u16 ptr, char *s, int max)
{
    static const char bad[] = "ASISTANT", good[] = "ASSISTANT";
    int n = string_at(f, ptr, s, max), i, k;
    if (f->c->orig_bugs) return n;
    for (i = k = 0; i < n; i++) {
        sh_u8 a = (sh_u8)s[i], b = (sh_u8)(i + 1 < n ? s[i + 1] : 0);
        if (a == 0x82 && b >= 0x60 && b <= 0x79) { s[k++] = (char)('A' + b - 0x60); i++; }
        else if (a == 0x82 && b >= 0x81 && b <= 0x9A) { s[k++] = (char)('a' + b - 0x81); i++; }
        else if (a == 0x82 && b >= 0x4F && b <= 0x58) { s[k++] = (char)('0' + b - 0x4F); i++; }
        else s[k++] = s[i];
    }
    s[k] = 0;
    for (i = 0; bad[i] && s[i] == bad[i]; i++) ;
    if (!bad[i] && !s[i] && max >= 9) {
        for (i = 0; good[i]; i++) s[i] = good[i];
        s[i] = 0;
        k = i;
    }
    return k;
}

/* Video memory as the program addresses it: byte o (80 a line, game line 0 at 0) running on
 * from a line's end into the next; its 8 pixels, or NULL past the screen's end */
static sh_u8 *vbyte(sh_front *f, sh_s32 o)
{
    return o >= 0 && o < (sh_s32)(SH_SCR_W / 8) * SH_SCR_HX ? f->c->scr + o * 8 : 0;
}

/* The 2 bytes by 8 lines at flake k's place: kept (0xFFE:0xA) or put back (0xFDF:0) */
static void flake_keep(sh_front *f, int k, int put)
{
    int r, b, i;
    for (r = 0; r < 8; r++)
        for (b = 0; b < 2; b++) {
            sh_u8 *p = vbyte(f, (sh_s32)(f->sn_y[k] + r) * 80 + f->sn_x[k] / 8 + b);
            sh_u8 *u = f->sn_under[k] + r * 16 + b * 8;
            if (p) for (i = 0; i < 8; i++) { if (put) p[i] = u[i]; else u[i] = p[i]; }
        }
}

/* 0xDEC0: a flake, small or big, in colour 15 at its exact x (write mode 2: each byte read
 * first, so the latches hold the last one as it was) */
static void flake_draw(sh_front *f, int k, int big)
{
    sh_u32 sh = f->ds + word_at(f, RUN_FLAKES + 2u * (sh_u32)big);
    int n = sh < f->exe_len ? f->exe[sh] : 0, r, b, i, s = f->sn_x[k] & 7;
    for (r = 0; r < n && sh + 1 + r < f->exe_len; r++) {
        sh_u8 g = f->exe[sh + 1 + r], m[2];
        m[0] = (sh_u8)(g >> s);
        m[1] = (sh_u8)(g << (8 - s));
        for (b = 0; b < 2; b++) {
            sh_u8 *p = vbyte(f, (sh_s32)(f->sn_y[k] + r) * 80 + f->sn_x[k] / 8 + b);
            if (!p) continue;
            for (i = 0; i < 8; i++) f->c->latch[i] = p[i];
            for (i = 0; i < 8; i++) if (m[b] & (0x80 >> i)) p[i] = 15;
        }
    }
}

/* 0xE80:0x99 in colour 0 across the screen, lines y0-y1 (it reads each byte first) */
static void re_fill(sh_front *f, int y0, int y1)
{
    int i;
    const sh_u8 *p = f->c->scr + (sh_u32)y1 * SH_SCR_W + SH_SCR_W - 8;
    for (i = 0; i < 8; i++) f->c->latch[i] = p[i];
    sh_comp_box(f->c, 0, y0, SH_SCR_W - 1, y1, 0, 1);
}

/* The picture (the program's buffer 0x7DE4) put whole at column 10, line 52 */
static void re_put(sh_front *f)
{
    int y, x;
    if (!f->ss_img.pix) return;
    for (y = 0; y < SH_WIN_H; y++)
        for (x = 0; x < SH_WIN_W; x++)
            f->c->scr[(sh_u32)(RE_PIC_Y + y) * SH_SCR_W + SH_WIN_COL * 8 + x] =
                f->ss_img.pix[(sh_u32)y * f->ss_img.w + x];
}

/* The snow (0xD3E4), the idle work of the ending's waits: once 12 ticks have gone by, the
 * flakes taken off (last first), moved, the screen under each kept, and each drawn.  After a
 * picture change ([0x7DE2]) the place above the headings is cleared (and the picture put
 * back) instead of the flakes being taken off, and they move at once. */
static void snow_idle(sh_front *f, sh_u32 now)
{
    int k;
    if (f->sn_flag) {
        int put = f->sn_flag == 1;
        f->sn_flag = 0;
        re_fill(f, 0, SNOW_BOTTOM + 1);
        if (put) re_put(f);
        else for (k = 0; k < 16 * 8; k++) f->sn_under[SNOW_N - 1][k] = 0;
    } else {
        if (now - f->sn_stamp < SNOW_STEP) return;
        f->sn_stamp = now;
        for (k = SNOW_N - 1; k >= 0; k--) flake_keep(f, k, 1);
    }
    for (k = 0; k < SNOW_N; k++) {
        int x = f->sn_x[k] + f->sn_a[k] / 2 - rnd_n(f, f->sn_a[k]);
        if (x > 640) x = 0;
        if (x < 0) x = 640;
        f->sn_x[k] = (sh_s16)x;
        f->sn_y[k] = (sh_s16)(f->sn_y[k] + f->sn_b[k]);
        if (f->sn_y[k] > SNOW_BOTTOM) { f->sn_y[k] = 0; f->sn_b[k] = (sh_s16)(rnd_n(f, 8) + 2); }
        flake_keep(f, k, 0);
        flake_draw(f, k, f->sn_b[k] <= 2);
    }
}

/* A picture change: out (0xD6BA) or in (0xD8E6), 16 passes, then state next */
static void re_change(sh_front *f, int in, int next)
{
    int i;
    f->re_in = (sh_u8)in;
    f->page = 0;
    for (i = 0; i < 16; i++) f->re_mask[i] = 0;
    f->fade_next = (sh_u8)next;
    f->state = ST_RE_PASS;
}

/* A pass: the palette at level 15..0 (out) or 1..16 (in) sixteenths but colours 14 and 15
 * white; each of the 16 line masks gains a word from the table it hasn't got; every line
 * written through its mask's low byte (the VGA bit mask; 0x1035:0xA), black out, the picture
 * in.  It writes without reading: the pixels a mask leaves out get the latches (quirks.md
 * Q12), kept with orig_bugs, otherwise left as they were. */
static void re_pass(sh_front *f)
{
    sh_comp *c = f->c;
    int i, k, x, tries, level = f->re_in ? f->page + 1 : 15 - f->page;
    for (i = 0; i < 16; i++)
        for (k = 0; k < 3; k++)
            c->pal[i][k] = (sh_u8)(i < 14 ? (f->op_pal[i][k] * level) >> 4 : 15);
    for (i = 0; i < 16; i++)
        for (tries = 0; f->re_mask[i] != 0xFFFF && tries < 10000; tries++) {
            sh_u16 m = word_at(f, (f->re_in ? RUN_MASK_IN : RUN_MASK_OUT) + 2u * (sh_u32)rnd_n(f, 16));
            if (!(f->re_mask[i] & m)) { f->re_mask[i] |= m; break; }
        }
    for (i = 0; i < SH_WIN_H; i++) {
        sh_u8 m = (sh_u8)(f->re_mask[i & 15] & 0xFF);
        sh_u8 *o = c->scr + (sh_u32)(RE_PIC_Y + i) * SH_SCR_W + SH_WIN_COL * 8;
        const sh_u8 *s = f->re_in && f->ss_img.pix ? f->ss_img.pix + (sh_u32)i * f->ss_img.w : 0;
        if (f->re_in && !s) continue;
        for (x = 0; x < SH_WIN_W; x++) {
            if (m & (0x80 >> (x & 7))) o[x] = s ? s[x] : 0;
            else if (c->orig_bugs) o[x] = c->latch[x & 7];
        }
    }
}

/* A heading (0xD335 -> 0x10BC:0xC9) centred on line 370 by its length in bytes, bold, colour
 * 14, at a byte-aligned x.  A double-byte character goes to the kanji drawer (0xEE0:0xC),
 * which shows nothing on DOS. */
static void re_heading(sh_front *f, const char *s, int n)
{
    int i, x = 320 - n * 4;
    for (i = 0; i < n; i++) {
        if (sjis_lead((sh_u8)s[i]) && i + 1 < n) { i++; x += 16; continue; }
        sh_comp_print(f->c, x, RE_HEAD_Y, s + i, 1, 0x1E, -1);
        x += 8;
    }
}

/* A name drawn into its strip, 640 by 18 (the v2 sprite buffer, free now): centred by its
 * length, colour 14, bold to the right at the exact x (0x10BC:0x1AC -> 0xFBA:0x147). */
static void re_name(sh_front *f, const char *s, int n)
{
    sh_u8 *st = f->c->buf[1];
    int i, r, b, x = 320 - n * 4;
    for (i = 0; i < SH_SCR_W * RE_NAME_H; i++) st[i] = 0;
    if (!f->c->font) return;
    for (i = 0; i < n; i++, x += 8) {
        const sh_u8 *g = f->c->font + 16 * (sh_u8)s[i];
        if (sjis_lead((sh_u8)s[i]) && i + 1 < n) { i++; x += 8; continue; }
        for (r = 0; r < 16; r++) {
            sh_u8 bits = (sh_u8)(g[r] | (g[r] >> 1));
            for (b = 0; b < 8; b++)
                if ((bits & (0x80 >> b)) && x + b >= 0 && x + b < SH_SCR_W)
                    st[r * SH_SCR_W + x + b] = 14;
        }
    }
}

static int re_full(const sh_front *f)
{
    int k;
    for (k = 0; k < RE_NAME_H; k++) if (f->re_pos[k] < 80) return 0;
    return 1;
}

/* A step of the name's wipe (0x126F:0xCFA, flags 2) at line 400: each line gets 1-4 more
 * bytes, black first, then the strip's; a tick a step, no idle work. */
static void re_wipe(sh_front *f, int copy)
{
    int k, i;
    for (k = 0; k < RE_NAME_H; k++) {
        int r = rnd_n(f, 4) + 1, p = f->re_pos[k];
        sh_u8 *o = f->c->scr + (sh_u32)(RE_NAME_Y + k) * SH_SCR_W;
        if (!copy) {
            int e = p + r > 80 ? 80 : p + r;
            for (i = 0; i < 8; i++) f->c->latch[i] = o[e * 8 - 8 + i];
            for (i = 0; i < e * 8; i++) o[i] = 0;
            f->re_pos[k] = (sh_s16)e;
        } else {
            int w = p + r > 80 ? 80 - p : r;
            const sh_u8 *s = f->c->buf[1] + (sh_u32)k * SH_SCR_W;
            for (i = p * 8; i < (p + w) * 8; i++) o[i] = s[i];
            f->re_pos[k] = (sh_s16)(p + r > 80 ? 80 : p + r);
        }
    }
}

void sh_front_credits(sh_front *f, int box_open)
{
    f->re_box = (sh_u8)(box_open != 0);
    f->until = 0;
    f->sn_on = 0;
    f->state = ST_RE_START;
}

static void idle(sh_front *f, sh_u32 now)
{
    petals_idle(f, now);
    if (f->sn_on) snow_idle(f, now);
}

/* Steps with no wait between them run in the same call, as the program runs them in the same
 * moment; a press counts once (held Ctrl for each wait). */
int sh_front_run(sh_front *f, sh_u32 now, const sh_input *in)
{
    sh_input held;
    int r, n;
    for (n = 0; n < 64; n++) {
        if (n == 1) {
            sh_s16 k;
            sh_u8 *z = (sh_u8 *)&held;
            for (k = 0; k < (sh_s16)sizeof held; k++) z[k] = 0;
            held.skip = in->skip;
            in = &held;
        }
        /* waits: some end early on a button, a key that stands for one, or Ctrl (0xCF04) */
        if (f->state != ST_MENU && f->state != ST_DONE && (sh_s32)(now - f->until) < 0) {
            if (!f->skippable || !(in->go || in->cancel || (in->skip && !f->no_ctrl))) break;
            f->until = now;
            f->skipped = 1;
        }
        r = step(f, now, in);
        if (r != SH_FE_RUN || f->state == ST_MENU || (sh_s32)(now - f->until) < 0) {
            idle(f, now);                 /* the waits' and the menu's idle work */
            return r;
        }
    }
    idle(f, now);
    return SH_FE_RUN;
}

static int step(sh_front *f, sh_u32 now, const sh_input *in)
{
    sh_comp *c = f->c;
    int i, k;

    switch (f->state) {
    case ST_START:
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) c->pal[i][k] = 0;   /* 0xF2E:0x176 */
        sh_comp_clear(c, 0);                                                /* 0xE27:0x7B */
        c->pal[1][0] = c->pal[1][1] = c->pal[1][2] = 15;                     /* 0xE61:0x195 */
        wait_ticks(f, now, 200, 0);
        f->state = ST_SONG1;
        return SH_FE_RUN;
    case ST_SONG1:
        wait_ticks(f, now, 20, 0);
        f->state = ST_PRESENTED;
        f->arg = 23;
        return SH_FE_SONG;
    case ST_PRESENTED: {
        char s[48];
        int n = string_at(f, SIS_PRESENTED, s, 40);
        sh_comp_print(c, (80 - n) / 2 * 8, 192, s, n, 0x11, 0);
        wait_ticks(f, now, 250, 0);
        f->state = f->sis10 ? ST_THANKS : ST_TITLE;
        return SH_FE_RUN;
    }
    case ST_THANKS: {        /* 1.0 only (0x991F): Sakura Soft's thanks, 4 lines, START1 asked
                                for again (it goes on), up to 1000 ticks or a key */
        char s[96];
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) c->pal[i][k] = 0;
        sh_comp_clear(c, 0);
        for (i = 0; i < 4; i++) {
            int n = string_at(f, word_at(f, SIS_THANKS_10 + 2u * (sh_u32)i), s, 80);
            sh_comp_print(c, (80 - n) / 2 * 8, 0xA6 + i * 17, s, n, 0x11, 0);
        }
        c->pal[1][0] = c->pal[1][1] = c->pal[1][2] = 15;
        wait_ticks(f, now, 1000, 1);
        f->state = ST_TITLE;
        f->arg = 23;
        return SH_FE_SONG;
    }
    case ST_TITLE: {
        char name[16];
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) c->pal[i][k] = 0;
        sh_comp_clear(c, 0);
        string_at(f, SIS_TITLE_PIC, name, 12);
        sh_comp_picture(c, name, 0, 0, f->title_pal);
        /* SANSI has a stray dark stroke left between the JAST USA logo and the corner
         * ornament (x 576-580, y 328-341, colours 3 and 4; quirks.md Q14).  Painted out
         * with the black around it (15) unless orig_bugs.  1.0's SANSI has Sakura Soft's
         * logo there instead, and no stroke. */
        if (!c->orig_bugs && !f->sis10) {
            int x, y;
            for (y = 328; y <= 341; y++)
                for (x = 576; x <= 580; x++) {
                    sh_u8 *p = &c->scr[y * SH_SCR_W + x];
                    if (*p == 3 || *p == 4) *p = 15;
                }
        }
        f->state = ST_TITLE_WHITE;
        f->arg = 24;
        return SH_FE_SONG;
    }
    case ST_TITLE_WHITE:
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) c->pal[i][k] = 15;
        wait_ticks(f, now, 160, 0);
        f->state = ST_FADE;
        f->level = 0;
        return SH_FE_RUN;
    case ST_FADE:                                  /* from white, 16 steps (0xCF0:0x9F) */
        if (f->level > 15) { f->state = ST_MENU_OPEN; return SH_FE_RUN; }
        pal_white(c, f->title_pal, f->level);
        f->level++;
        wait_ticks(f, now, f->fade_wait, 1);
        return SH_FE_RUN;
    case ST_MENU_OPEN:
        if (f->kind == MK_VERB || f->kind == MK_SUBJ) menu_from_script(f, f->kind == MK_SUBJ);
        else menu_read(f, f->menu_desc);
        if (f->game == SH_FRONT_SAKURA && !f->form) {   /* T_ADV1 0xAB0D: the mouse to the box's corner */
            if (f->kind == MK_TITLE_LOAD) {    /* at the title menu's place (0x9A9F) */
                f->mx = (sh_s16)(word_at(f, SAK_MENU + 2) & ~7);
                f->my = (sh_s16)word_at(f, SAK_MENU + 4);
            }
            f->px = f->mx; f->py = f->my;
        }
        if (f->game == SH_FRONT_RUNAWAY && f->kind == MK_TITLE) {   /* MEI 0x9871: each time */
            f->px = f->mx; f->py = f->my;
        }
        if (f->kind == MK_TITLE && !f->n) { f->result = SH_TITLE_NEW; f->state = ST_DONE; return SH_FE_DONE; }
        if (f->kind == MK_SUBJ && !f->n) {               /* no subjects: the verb alone */
            f->result = SH_GM_PICK; f->arg = f->verb; f->arg2 = -1;
            f->state = ST_DONE;
            return SH_FE_DONE;
        }
        if (f->kind == MK_TITLE_LOAD && f->game != SH_FRONT_SAKURA) {   /* the title menu's place
                                                                            (0x9A75; MEI 0x98D8) */
            sh_u32 tm = f->game == SH_FRONT_RUNAWAY ? RUN_MENU : SIS_MENU;
            f->mx = (sh_s16)(word_at(f, tm + 2) & ~7);
            f->my = (sh_s16)word_at(f, tm + 4);
        }
        if (f->form == 2) {                              /* T_ADV1 0xA3C9: outside the rows
                                                            used, the pointer to their corner (the
                                                            limits don't move it, as DOSBox-X shows) */
            menu_draw(f);
            if (f->px < SH_BOX_X || f->px > grid_x2(f) || f->py < SH_BOX_Y || f->py > grid_y2(f)) {
                f->px = SH_BOX_X; f->py = SH_BOX_Y;
            }
            menu_mark(f, grid_cell(f));
            f->state = ST_MENU;
            return SH_FE_RUN;
        }
        if (f->form) f->mw = 16;                         /* the in-game form's width (0xA5B0) */
        menu_draw(f);
        /* the mouse limits (INT 33h) pull the pointer into the box at once; it starts at
         * (0, 0), so the first menu gets it at its top-left corner */
        if (f->px < f->mx) f->px = f->mx;
        if (f->px > menu_x2(f)) f->px = (sh_s16)menu_x2(f);
        if (f->py < f->my) f->py = f->my;
        if (f->py > menu_y2(f) - 1) f->py = (sh_s16)(menu_y2(f) - 1);
        f->cur_on = 0;
        cursor_show(f, 0);
        menu_mark(f, (f->py - f->my) / 16);
        f->state = ST_MENU;
        return SH_FE_RUN;
    case ST_MENU:
        if (in->moved) pointer_to(f, in->x, in->y);
        if (in->up || in->down || in->first || in->last) key_row(f, in);
        if (in->go || in->cancel) {
            int pick = in->go && f->row >= 0 && f->row < f->n ? f->value[f->row] : -1;
            cursor_hide(f);
            menu_save(f, 1);
            return menu_picked(f, pick);
        }
        return SH_FE_RUN;

    /* ---- the prologue (0xCF0:0x40E) ---- */
    case ST_PRO_START:
        pal_fill(c, 0);                              /* 0xF2E:0x7C, a fade with no pauses */
        sh_comp_clear(c, 0);
        c->pal[8][0] = c->pal[8][1] = c->pal[8][2] = 15;   /* 0xE61:0x195: colour 8 white */
        f->state = ST_PRO_PIC;
        f->arg = 1;
        return SH_FE_SONG;
    case ST_PRO_PIC: {
        char name[16];
        string_at(f, SIS_PRO_PIC, name, 12);
        if (sh_comp_load_buffer(c, name, f->pic_pal) != SH_OK) {
            f->result = 0; f->state = ST_DONE; return SH_FE_DONE;
        }
        sh_comp_dissolve(c, PRO_Y, 1, f->pic_pal);
        f->state = ST_PRO_SHOWN;
        return SH_FE_TRANS;
    }
    case ST_PRO_SHOWN:
        wait_ticks(f, now, 300, 0);
        f->state = ST_PRO_DIM;
        f->level = 100;
        return SH_FE_RUN;
    case ST_PRO_DIM:                     /* 0xD13F: to 70%, colour 8 white, 2 ticks a step */
        if (f->level < 70) {
            for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->dim_pal[i][k] = c->pal[i][k];
            wait_ticks(f, now, 100, 0);
            f->state = ST_PRO_PAGE;
            f->page = 0;
            return SH_FE_RUN;
        }
        for (i = 0; i < 16; i++)
            for (k = 0; k < 3; k++) c->pal[i][k] = (sh_u8)(f->pic_pal[i][k] * f->level / 100);
        c->pal[8][0] = c->pal[8][1] = c->pal[8][2] = 15;
        f->level--;
        wait_ticks(f, now, 2, 0);
        return SH_FE_RUN;
    case ST_PRO_PAGE: {                  /* the page's lines centred; "m" an empty line */
        sh_u32 tab = SIS_PRO_PAGES + (sh_u32)f->page * 0x32;
        int n = 0, y;
        char s[84];
        while (n < 25) {
            sh_u32 p = f->ds + word_at(f, tab + (sh_u32)n * 2);
            if (p >= f->exe_len) break;
            if (f->exe[p] == 0x0C || f->exe[p] == 0x07) break;
            n++;
        }
        f->page_end = n < 25 ? f->exe[f->ds + word_at(f, tab + (sh_u32)n * 2)] : 0x07;
        y = (400 - n * PRO_LINE) / 2;
        for (i = 0; i < n; i++, y += PRO_LINE) {
            int len = string_at(f, word_at(f, tab + (sh_u32)i * 2), s, 80);
            if (s[0] == 'm' && len == 1) continue;
            /* quirks.md Q11: the seventh page's eighth line ends a sentence without its full
             * stop; it gets one (and is centred with it) unless orig_bugs */
            if (f->page == 6 && i == 7 && !c->orig_bugs && len > 0 && len < 80 &&
                ((s[len - 1] >= 'a' && s[len - 1] <= 'z') || (s[len - 1] >= 'A' && s[len - 1] <= 'Z'))) {
                s[len++] = '.';
                s[len] = 0;
            }
            sh_comp_print(c, (80 - len) / 2 * 8, y, s, len, 8, -1);
        }
        wait_ticks(f, now, (sh_u32)word_at(f, SIS_PRO_TIMES + (sh_u32)f->page * 2) * 100, 1);
        f->state = ST_PRO_ERASE;
        return SH_FE_RUN;
    }
    case ST_PRO_ERASE:                   /* the picture again over the text */
        sh_comp_dissolve(c, PRO_Y, 0, f->pic_pal);
        f->state = ST_PRO_NEXT;
        return SH_FE_TRANS;
    case ST_PRO_NEXT:
        f->page++;
        if (f->page_end == 0x07 || f->page >= PRO_PAGES_MAX) { f->state = ST_PRO_UNDIM; f->level = 1; }
        else f->state = ST_PRO_PAGE;
        return SH_FE_RUN;
    case ST_PRO_UNDIM:                   /* 0xD1E7: back to the picture, 16 steps of 3 ticks */
        if (f->level > 16) {
            wait_ticks(f, now, 500, 0);
            f->state = ST_PRO_WHITE;
            f->level = 15;
            return SH_FE_RUN;
        }
        for (i = 0; i < 16; i++)
            for (k = 0; k < 3; k++) {
                int d = (f->pic_pal[i][k] - f->dim_pal[i][k]) * f->level;
                c->pal[i][k] = (sh_u8)(f->dim_pal[i][k] + (d >= 0 ? d / 16 : -((15 - d) / 16)));
            }
        f->level++;
        wait_ticks(f, now, 3, 0);
        return SH_FE_RUN;
    case ST_PRO_WHITE:                   /* 0xCF0:0x9F the other way: to white, 16 steps */
        if (f->level < 0) {
            wait_ticks(f, now, 100, 0);
            f->state = ST_PRO_END;
            return SH_FE_RUN;
        }
        pal_white(c, f->pic_pal, f->level);
        f->level--;
        wait_ticks(f, now, 10, 1);
        return SH_FE_RUN;
    case ST_PRO_END:                     /* cleared (white), then the main loop (0x9BB9): */
        sh_comp_clear(c, 0);             /* the palette black, cleared again */
        f->state = ST_PRO_CLEAR;
        return SH_FE_RUN;
    case ST_PRO_CLEAR:
        pal_fill(c, 0);
        sh_comp_clear(c, 0);
        f->result = 0;
        f->state = ST_DONE;
        return SH_FE_DONE;

    /* ---- Season of the Sakura: the main loop's start (0x990F) and the opening (0xE654) ---- */
    case ST_SAK_START:
        f->state = f->op_seen ? ST_SAK_TITLE : ST_OP_START;
        f->op_seen = 1;
        f->arg = SAK_SONG;
        return SH_FE_SONG;
    case ST_OP_START: {
        char name[16];
        int w, h;
        pal_fill(c, 0);                               /* 0x1184:0x7A, from black */
        sh_comp_clear(c, 0);
        string_at(f, SAK_OP_PIC, name, 12);
        if (!f->text || sh_comp_load_packed(c, 1, name, f->op_pal, &w, &h) != SH_OK) {
            f->state = ST_SAK_TITLE;
            return SH_FE_RUN;
        }
        sh_comp_dissolve_at(c, 1, w, h, OP_COL, OP_PIC_Y, 1, f->op_pal);
        f->state = ST_OP_SHOWN;
        return SH_FE_TRANS;
    }
    case ST_OP_SHOWN:
        petals_start(f, PETALS_OPENING);
        f->pos = 0;
        wait_ticks(f, now, 300, 1);
        f->state = ST_OP_BLOCK;
        return SH_FE_RUN;
    case ST_OP_BLOCK:                    /* clear the lines, then type the block (0xE222) */
        if (f->skipped) { f->state = ST_FADE16; f->fade_up = 0; f->level = 0; f->fade_next = ST_OP_DONE; return SH_FE_RUN; }
        sh_comp_box(c, 80, OP_Y, 639, 479, 0, 1);
        f->tcol = OP_COL; f->ty = OP_Y;
        f->state = ST_OP_CHAR;
        return SH_FE_RUN;
    case ST_OP_CHAR: {
        sh_u8 ch = f->pos < f->text_len ? f->text[f->pos] : 0;
        if (f->skipped) { f->state = ST_OP_END; return SH_FE_RUN; }
        if (!ch) { wait_ticks(f, now, 800, 1); f->state = ST_OP_NEXT; return SH_FE_RUN; }
        f->pos++;
        if (ch == 0x0A) { f->tcol = OP_COL; f->ty = (sh_s16)(f->ty + 16); return SH_FE_RUN; }
        sh_comp_print(c, f->tcol * 8, f->ty, (const char *)&ch, 1, 8, -1);
        f->tcol++;
        wait_ticks(f, now, 10, 1);
        return SH_FE_RUN;
    }
    case ST_OP_NEXT:                     /* past the block's two zeros; 3 ends the text */
        if (f->skipped) { f->state = ST_OP_END; return SH_FE_RUN; }
        f->pos += 2;
        f->state = f->pos >= f->text_len || f->text[f->pos] == 3 ? ST_OP_END : ST_OP_BLOCK;
        return SH_FE_RUN;
    case ST_OP_END:
        sh_comp_box(c, 80, OP_Y, 639, 479, 0, 1);
        f->state = ST_FADE16; f->fade_up = 0; f->level = 0; f->fade_next = ST_OP_DONE;
        return SH_FE_RUN;
    case ST_FADE16:                      /* 0xE3CD: 17 steps, each set after its wait */
        if (f->level > 16) { f->state = f->fade_next; return SH_FE_RUN; }
        wait_ticks(f, now, f->fade_t ? f->fade_t : f->fade_up ? 15 : 10, 1);
        f->state = ST_FADE16_SET;
        return SH_FE_RUN;
    case ST_FADE16_SET:
        pal_level(c, f->fade_up ? f->title_pal : f->op_pal, f->fade_up ? f->level : 16 - f->level);
        f->level++;
        f->state = ST_FADE16;
        return SH_FE_RUN;
    case ST_OP_DONE:
        petals_end(f);
        sh_comp_clear(c, 0);
        f->state = ST_SAK_TITLE;
        return SH_FE_RUN;

    /* ---- the title (0x9940) ---- */
    case ST_SAK_TITLE: {
        char name[16];
        pal_fill(c, 0);
        sh_comp_clear(c, 0);
        string_at(f, SAK_TITLE_PIC, name, 12);
        sh_comp_picture(c, name, 0, 0, f->title_pal);
        wait_ticks(f, now, 160, 1);
        f->state = ST_FADE16; f->fade_up = 1; f->level = 0; f->fade_next = ST_SAK_LOGO;
        return SH_FE_RUN;
    }
    case ST_SAK_LOGO: {
        char name[16];
        int w, h;
        string_at(f, SAK_TITLE_LOGO, name, 12);
        f->state = ST_SAK_MENU;
        if (sh_comp_load_packed(c, 1, name, 0, &w, &h) != SH_OK) return SH_FE_RUN;
        sh_comp_dissolve_at(c, 1, w, h, TITLE_LOGO_COL, TITLE_LOGO_Y, 0, f->title_pal);
        return SH_FE_TRANS;
    }
    case ST_SAK_MENU:                    /* 0x99F1 / 0x9A1A: petals, then the menu */
        for (i = 0; i < SH_WIN_W * SH_WIN_H; i++) c->buf[1][i] = 0;
        petals_start(f, PETALS_TITLE);
        open_menu(f, MK_TITLE);
        f->state = ST_MENU_OPEN;
        return SH_FE_RUN;

    /* ---- Sakura's CHARACTER INTRO (0xE80C) ---- */
    case ST_CI_MENU:                     /* the page's menu, over whatever is shown */
        open_menu(f, MK_INTRO);
        f->state = ST_MENU_OPEN;
        return SH_FE_RUN;
    case ST_CI_FADEOUT:                  /* 0xE3CD down from the palette shown, 10 ticks */
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->op_pal[i][k] = c->pal[i][k];
        f->fade_up = 0; f->fade_t = 10; f->level = 0;
        f->fade_next = ST_CI_PIC;
        f->state = ST_FADE16;
        return SH_FE_RUN;
    case ST_CI_PIC: {                    /* OPnn (640x400) drawn black, then faded in */
        char name[16];
        string_at(f, word_at(f, SAK_CI_TABLE + (sh_u32)f->ci_pick * 4), name, 12);
        sh_comp_picture(c, name, 0, 0, f->title_pal);
        f->fade_up = 1; f->fade_t = 10; f->level = 0;
        f->fade_next = ST_CI_SHOWN;
        f->state = ST_FADE16;
        return SH_FE_RUN;
    }
    case ST_CI_SHOWN:                    /* seen: the stamp (0xE90A); then a key (0xC6BC) */
        f->fade_t = 0;
        if (f->cdata && f->cdata[SAK_CI_SEEN + f->ci_pick] == '3') {
            sh_image h;
            char name[16];
            string_at(f, SAK_HANKO, name, 12);
            if (c->host.load_pic(c->host.ctx, name, &h) == SH_OK) {
                sh_u32 y, x;
                for (y = 0; y < h.h && y < SH_SCR_H; y++)        /* colour 8 see-through */
                    for (x = 0; x < h.w && x < SH_SCR_W; x++) {
                        sh_u8 p = h.pix[y * h.w + x];
                        if (p != 8) c->scr[y * SH_SCR_W + x] = p;
                    }
                c->host.free_pic(c->host.ctx, &h);
            }
            f->ci_seen = 1;
        } else
            f->ci_seen = 0;
        f->state = ST_CI_KEYED;
        return SH_FE_KEY;
    case ST_CI_KEYED:
        if (f->ci_seen) { open_menu(f, MK_LOOK); f->state = ST_MENU_OPEN; }
        else f->state = ST_CI_MENU;
        return SH_FE_RUN;

    /* ---- Sakura's good endings (0xF713) ---- */
    case ST_END_START:                   /* 0xE3CD down from the palette shown, 10 ticks */
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->op_pal[i][k] = c->pal[i][k];
        f->fade_up = 0; f->fade_t = 10; f->level = 0;
        f->fade_next = ST_END_PIC;
        f->state = ST_FADE16;
        return SH_FE_RUN;
    case ST_END_PIC: {                   /* cleared, the picture by style 9 with its palette */
        char name[16];
        f->fade_t = 0;
        sh_comp_clear(c, 0);
        f->state = ST_END_OPEN;
        string_at(f, word_at(f, SAK_ENDINGS + 4u * f->end_n), name, 12);
        if (f->ss_img.pix) c->host.free_pic(c->host.ctx, &f->ss_img);
        if (c->host.load_pic(c->host.ctx, name, &f->ss_img) != SH_OK) { f->ss_img.pix = 0; return SH_FE_RUN; }
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->op_pal[i][k] = f->ss_img.pal[i][k];
        sh_comp_dissolve_at_src(c, f->ss_img.pix, f->ss_img.w, f->ss_img.h, END_PIC_COL, 0, 1,
                                f->op_pal);
        return SH_FE_TRANS;
    }
    case ST_END_OPEN:                    /* the epilogue, run by the text loop (0xCC05) */
        f->pos = 0;
        sh_comp_text(c, SH_T_OPEN, 0, 0, 0, 0);
        f->state = ST_END_PAGE;
        return SH_FE_RUN;
    case ST_END_PAGE:
        end_box(f);
        f->tcol = 0; f->ty = 0;
        f->page_end = end_page(f);
        /* the key wait (0xC6BC) with [0x11D0] = 500: no icon; 500 ticks, or a button */
        f->until = now + 500; f->skippable = 1; f->skipped = 0; f->no_ctrl = 1;
        f->state = ST_END_PAGED;
        return SH_FE_RUN;
    case ST_END_PAGED:
        f->no_ctrl = 0;
        if (f->page_end == 0x01) { f->state = ST_END_PAGE; return SH_FE_RUN; }
        sh_comp_text(c, SH_T_CLOSE, 0, 0, 0, 0);       /* the box closed: what was under it */
        wait_ticks(f, now, END_HOLD, 0);
        f->level = 1;
        f->state = ST_END_SLIDE;
        return SH_FE_RUN;
    case ST_END_SLIDE:                   /* the display start a line down (0x107E:0x258) */
        if (f->level > END_SLIDE) {
            if (f->ss_img.pix) c->host.free_pic(c->host.ctx, &f->ss_img);
            f->ss_img.pix = 0;
            petals_start(f, END_PETALS);
            f->page = 0;
            f->state = ST_END_ROLL;
            return SH_FE_RUN;
        }
        c->shake = (sh_u8)f->level++;
        wait_ticks(f, now, 5, 0);
        return SH_FE_RUN;
    case ST_END_ROLL:                    /* a row every 16 steps; each step a wait (0xE182) */
        if (f->page >= END_STEPS) {
            sh_comp_box(c, 0, END_HEAD_Y, SH_SCR_W - 1, END_HEAD_Y + 79, 0, 1);
            for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->op_pal[i][k] = c->pal[i][k];
            f->fade_up = 0; f->fade_t = 10; f->level = 0;
            f->fade_next = ST_END_DONE;
            f->state = ST_FADE16;
            return SH_FE_RUN;
        }
        if (!(f->page & 15)) end_row(f, f->page >> 4);
        f->page++;
        wait_ticks(f, now, 5, 1);
        return SH_FE_RUN;
    case ST_END_DONE:                    /* the petals put back, cleared, the display start
                                            back (0xFC31) */
        f->fade_t = 0;
        petals_end(f);
        sh_comp_clear(c, 0);
        c->shake = 0;
        f->state = ST_LOGO;
        return SH_FE_RUN;

    /* the TIARE logo (0xEAA0), only after a good ending: skipped if a button is down */
    case ST_LOGO: {
        char name[16];
        int run = f->game == SH_FRONT_RUNAWAY;   /* Runaway City's is the same (0xD15F) */
        if (in->go || in->cancel) { f->state = ST_LOGO_END; return SH_FE_RUN; }
        string_at(f, run ? RUN_LOGO : SAK_LOGO, name, 12);
        if (c->host.load_pic(c->host.ctx, name, &f->ss_img) != SH_OK) f->ss_img.pix = 0;
        string_at(f, run ? RUN_LOGO_STAR : SAK_LOGO_STAR, name, 12);
        if (c->host.load_pic(c->host.ctx, name, &f->star) != SH_OK) f->star.pix = 0;
        if (!f->ss_img.pix || !f->star.pix || f->ss_img.w != SH_SCR_W || f->ss_img.h < SH_SCR_H) {
            f->state = ST_LOGO_END;
            return SH_FE_RUN;
        }
        for (i = 0; i < SH_SCR_H; i++)                  /* drawn, its palette (0x1184:0x7A +1:
                                                           17 steps with no pause) */
            for (k = 0; k < SH_SCR_W; k++)
                c->scr[(sh_u32)i * SH_SCR_W + k] = f->ss_img.pix[(sh_u32)i * f->ss_img.w + k];
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) c->pal[i][k] = f->ss_img.pal[i][k];
        f->level = LOGO_FROM;
        f->page = 0;
        f->state = ST_LOGO_FLY;
        return SH_FE_RUN;
    }
    case ST_LOGO_FLY:                    /* the star in, along a parabola (0xEB7F) */
        if (in->go || in->cancel) { f->state = ST_LOGO_END; return SH_FE_RUN; }   /* cut short */
        for (i = 0; i < LOGO_STEPS_TICK && f->level > 0; i++) {
            f->level = (sh_s16)(f->level - 2);
            f->page++;
            if (!(f->page & 1)) continue;               /* drawn into the other screen object */
            if (f->page > 1) logo_star(f, f->tcol, f->ty, 0);   /* the last one taken off */
            f->tcol = (sh_s16)(f->level * f->level / LOGO_CURVE);
            f->ty = f->level;
            logo_star(f, f->tcol, f->ty, 1);
        }
        if (f->level > 0) { wait_ticks(f, now, 1, 0); return SH_FE_RUN; }
        /* sound effect 3 (0x9C1:0xEE): to come with the music.  Then delay(4000): it counts
         * the timer chip's turns as 65536 counts each, but the music driver has sped the chip
         * up, so on DOS it ends in about half a second (quirks.md Q16); 4 s unless orig_bugs */
        wait_ticks(f, now, c->orig_bugs ? LOGO_HOLD_DOS : LOGO_HOLD, 0);
        f->state = ST_LOGO_OUT;
        return SH_FE_RUN;
    case ST_LOGO_OUT:                    /* faded out (0x1184:0x7A -1, no pause) */
        pal_fill(c, 0);
        f->state = ST_LOGO_END;
        return SH_FE_RUN;
    case ST_LOGO_END:
        if (f->ss_img.pix) c->host.free_pic(c->host.ctx, &f->ss_img);
        if (f->star.pix) c->host.free_pic(c->host.ctx, &f->star);
        f->ss_img.pix = 0; f->star.pix = 0;
        f->result = 0;
        f->state = ST_DONE;
        return SH_FE_DONE;

    /* ---- the endings that only fade (sh_front_game_over) ---- */
    case ST_OVER_WHITE:                  /* to white: 16 steps, each set, then its wait */
        if (f->level < 0) {
            pal_white(c, f->op_pal, 0);              /* set once more */
            f->state = ST_OVER_HOLD;
            return SH_FE_RUN;
        }
        pal_white(c, f->op_pal, f->level);
        f->level--;
        wait_ticks(f, now, f->arg2 == SH_OVER_WHITE_LONG ? 15 : 10, 1);
        return SH_FE_RUN;
    case ST_OVER_HOLD:                   /* 3SIS: 300 ticks of white (0xCF65) */
        f->state = ST_OVER_CLEAR;
        if (f->arg2 == SH_OVER_WHITE_LONG) wait_ticks(f, now, 300, 0);
        return SH_FE_RUN;
    case ST_OVER_CLEAR:                  /* cleared, the palette as it is; then the title */
        f->fade_t = 0;
        sh_comp_clear(c, 0);
        f->result = 0;
        f->state = ST_DONE;
        return SH_FE_DONE;

    /* ---- Runaway City: the title (MEI 0x97A1), the slideshow once a session (0xCD38) ---- */
    case ST_RUN_START:
        pal_fill(c, 0);                                   /* 0xF87:0x16F, 0xE80:0x7F */
        sh_comp_clear(c, 0);
        /* The title's flag ([bp-2]) is set only by the slideshow; when the title comes again
         * it holds a leftover on the stack, never 0 (the game's runner call puts the main
         * loop's code segment there), so the title is shown as after a cut-short slideshow:
         * no wait on white (quirks.md Q15, as filmed) */
        f->ss_abort = f->op_seen;
        f->state = f->op_seen ? ST_RUN_TITLE : ST_SS_SONG;
        f->op_seen = 1;                                   /* [0x10C] */
        return SH_FE_RUN;
    case ST_SS_SONG:
        f->state = ST_SS_JAST;
        f->arg = RUN_SONG;
        return SH_FE_SONG;
    case ST_SS_JAST: {                   /* "JAST" in colour 15 while the palette is black */
        char s[16];
        int n = string_at(f, RUN_JAST, s, 12);
        f->stamp = now;
        sh_comp_print(c, (80 - n) / 2 * 8, 192, s, n, 0x1F, 0);
        ss_wait(f, 500);
        f->state = ST_SS_JAST_ON;
        return SH_FE_RUN;
    }
    case ST_SS_JAST_ON:                  /* a palette with only colour 15, white (0xCDC2) */
        if (f->skipped) return ss_cut(f);
        f->stamp = now;
        pal_fill(c, 0);
        c->pal[15][0] = c->pal[15][1] = c->pal[15][2] = 15;
        ss_wait(f, 500);
        f->state = ST_SS_BLACK;
        return SH_FE_RUN;
    case ST_SS_BLACK:
        if (f->skipped) return ss_cut(f);
        f->stamp = now;
        pal_fill(c, 0);
        ss_wait(f, 100);
        f->page = 0;
        f->state = ST_SS_LOAD;
        return SH_FE_RUN;
    case ST_SS_LOAD: {                   /* the slide loaded, then its wait from the last show */
        char name[16];
        if (f->skipped) return ss_cut(f);
        if (f->page == 0) f->stamp = now;
        ss_free(f);
        string_at(f, word_at(f, RUN_SS_NAMES + (sh_u32)f->page * 2), name, 12);
        if (c->host.load_pic(c->host.ctx, name, &f->ss_img) != SH_OK) { f->ss_img.pix = 0; return ss_cut(f); }
        ss_wait(f, word_at(f, RUN_SS_TIMES + (sh_u32)f->page * 2));
        f->state = ST_SS_SHOW;
        return SH_FE_RUN;
    }
    case ST_SS_SHOW: {                   /* 0x126F:0x932: 3 (black first) or 1; OP_012 whole */
        int whole = f->page == RUN_SS_SLIDES - 1;
        int w = whole ? SH_SCR_W : 320, h = whole ? SH_SCR_H : 200;
        if (f->skipped) return ss_cut(f);
        if (f->ss_img.w != w || f->ss_img.h < h) return ss_cut(f);
        f->stamp = now;
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->op_pal[i][k] = f->ss_img.pal[i][k];
        sh_comp_dissolve_src(c, f->ss_img.pix, w, h, whole ? 0 : RUN_SS_COL, whole ? 0 : RUN_SS_Y,
                             f->page == RUN_SS_SLIDES - 2 ? 1 : 3, f->op_pal);
        f->state = ST_SS_NEXT;
        return SH_FE_TRANS;
    }
    case ST_SS_NEXT:
        if (f->page < RUN_SS_SLIDES - 1) { f->page++; f->state = ST_SS_LOAD; return SH_FE_RUN; }
        ss_wait(f, word_at(f, RUN_SS_TIMES + (sh_u32)RUN_SS_SLIDES * 2));
        f->state = ST_SS_LAST;
        return SH_FE_RUN;
    case ST_SS_LAST:
        if (f->skipped) return ss_cut(f);
        f->level = 15;
        f->state = ST_SS_WHITE;
        return SH_FE_RUN;
    case ST_SS_WHITE:                    /* 0xCC53 to white: 16 steps, each a wait of 10 that a
                                            key ends early (the slideshow goes on) */
        if (f->level < 0) {
            ss_free(f);
            f->state = ST_RUN_TITLE;
            return SH_FE_RUN;
        }
        pal_white(c, f->op_pal, f->level);
        f->level--;
        wait_ticks(f, now, 10, 1);
        return SH_FE_RUN;
    case ST_RUN_TITLE: {                 /* OP_013 straight onto the screen, its animations */
        char name[16];
        if (f->ss_abort) { pal_fill(c, 0); sh_comp_clear(c, 0); }
        string_at(f, word_at(f, RUN_SS_NAMES + (RUN_SS_SLIDES) * 2), name, 12);
        sh_comp_picture(c, name, 0, 0, f->title_pal);
        sh_comp_v2_anims(c, name, 1);
        f->level = 0;
        if (f->ss_abort) { f->state = ST_FADE; return SH_FE_RUN; }
        sh_comp_anims_hold(c, 1);        /* the plain wait (0x10BC:0x320) runs no idle work */
        wait_ticks(f, now, 500, 0);
        f->state = ST_RUN_HELD;
        return SH_FE_RUN;
    }
    case ST_RUN_HELD:
        sh_comp_anims_hold(c, 0);
        f->state = ST_FADE;              /* from white (0xCC53, waits of 10) to the menu */
        return SH_FE_RUN;

    /* ---- Runaway City's ending (0xDA81) ---- */
    case ST_RE_START:
        f->state = ST_RE_SET;
        f->arg = RUN_END_SONG;
        return SH_FE_SONG;
    case ST_RE_SET:                      /* black, cleared, the picture buffer's palette black,
                                            the flakes set up (nothing drawn), cleared again */
        pal_fill(c, 0);
        sh_comp_clear(c, 0);
        ss_free(f);
        for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->op_pal[i][k] = 0;
        for (k = 0; k < SNOW_N; k++) {
            f->sn_a[k] = (sh_s16)(rnd_n(f, 5) + 2);
            f->sn_b[k] = (sh_s16)(rnd_n(f, 8) + 1);
            f->sn_x[k] = (sh_s16)(10 + 30 * (k + 1));
            f->sn_y[k] = (sh_s16)(10 + rnd_n(f, f->sn_a[k] * 30));
            for (i = 0; i < 16 * 8; i++) f->sn_under[k][i] = 0;
        }
        sh_comp_clear(c, 0);
        f->sn_flag = 0;
        f->sn_stamp = 0;
        f->re_row = 0;
        f->state = ST_RE_ROW;            /* colour 14 black (0xEBA:0x199): it is already */
        return SH_FE_RUN;
    case ST_RE_ROW: {                    /* the credits table, a row every 25 ticks at least */
        sh_u32 o = RUN_CREDITS + 4u * (sh_u32)f->re_row;
        int type;
        char s[84];
        if (f->re_row >= RUN_ROWS) { re_change(f, 0, ST_RE_DONE); return SH_FE_RUN; }
        f->re_start = now;
        type = f->ds + o < f->exe_len ? f->exe[f->ds + o] : 0;
        f->state = ST_RE_WAIT;
        if (type == 1) {                 /* a name */
            re_name(f, s, re_text(f, word_at(f, o + 2), s, 80));
            for (i = 0; i < 400; i++) rnd_n(f, 4);         /* the wipe's table, not used */
            for (i = 0; i < RE_NAME_H; i++) f->re_pos[i] = 0;
            f->state = ST_RE_BLACK;
        } else if (type == 2)            /* a picture: the old one out first */
            re_change(f, 0, ST_RE_LOAD);
        else if (type == 3) {            /* a heading: colour 14 faded out (0xD372 -1, 7) */
            f->fade_up = 0; f->fade_t = 7; f->level = 0; f->fade_next = ST_RE_HEAD;
            f->state = ST_RE_FADE;
        }
        return SH_FE_RUN;
    }
    case ST_RE_WAIT:                     /* the row's 25 ticks, the snow stepping */
        f->re_row++;
        re_until(f, f->re_start + RE_ROW, 1);
        f->state = ST_RE_ROW;
        return SH_FE_RUN;
    case ST_RE_PASS:
        if (f->page >= 16) {             /* in: put back at the next snow step; out: cleared */
            f->state = f->fade_next;
            f->sn_flag = (sh_u8)(f->re_in ? 1 : 2);
            if (!f->re_in) snow_idle(f, now);
            return SH_FE_RUN;
        }
        re_pass(f);
        f->page++;
        re_until(f, now + RE_PASS, 0);
        f->state = ST_RE_PASSED;
        return SH_FE_RUN;
    case ST_RE_PASSED:                   /* the snow, once a pass */
        snow_idle(f, now);
        f->state = ST_RE_PASS;
        return SH_FE_RUN;
    case ST_RE_LOAD: {                   /* the picture loaded (0x901:0xD); the loader closes
                                            the text box (0xB5F6), putting back what was under
                                            it if it was open: unless orig_bugs, only closed
                                            (quirks.md Q19) */
        char name[16];
        ss_free(f);
        string_at(f, word_at(f, RUN_CREDITS + 4u * (sh_u32)f->re_row + 2), name, 12);
        if (c->host.load_pic(c->host.ctx, name, &f->ss_img) != SH_OK) f->ss_img.pix = 0;
        else if (f->ss_img.w != SH_WIN_W || f->ss_img.h < SH_WIN_H) ss_free(f);
        if (f->ss_img.pix)
            for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) f->op_pal[i][k] = f->ss_img.pal[i][k];
        if (f->re_box) {
            f->re_box = 0;
            if (c->orig_bugs) sh_comp_text(c, SH_T_CLOSE, 0, 0, 0, 0);
        }
        re_change(f, 1, ST_RE_WAIT);
        return SH_FE_RUN;
    }
    case ST_RE_FADE: {                   /* 0xD372: colour 14 grey level by level, 16 steps.  It
                                            times every step from the fade's start, so only the
                                            first waits (quirks.md Q20): each step its own wait
                                            unless orig_bugs */
        int v;
        if (f->level > 15) { f->state = f->fade_next; return SH_FE_RUN; }
        v = f->fade_up ? f->level : 15 - f->level;
        c->pal[14][0] = c->pal[14][1] = c->pal[14][2] = (sh_u8)v;
        if (f->level == 0 || !c->orig_bugs) f->stamp = now;
        f->level++;
        re_until(f, f->stamp + f->fade_t, 1);
        return SH_FE_RUN;
    }
    case ST_RE_HEAD: {                   /* lines 370-400 cleared, the heading, faded in (+1, 5) */
        char s[84];
        int n = re_text(f, word_at(f, RUN_CREDITS + 4u * (sh_u32)f->re_row + 2), s, 80);
        re_fill(f, RE_HEAD_Y, RE_NAME_Y);
        re_heading(f, s, n);
        f->fade_up = 1; f->fade_t = 5; f->level = 0; f->fade_next = ST_RE_WAIT;
        f->state = ST_RE_FADE;
        return SH_FE_RUN;
    }
    case ST_RE_BLACK:                    /* the name's line blacked out, then the name */
        if (re_full(f)) {
            for (i = 0; i < RE_NAME_H; i++) f->re_pos[i] = 0;
            f->state = ST_RE_COPY;
            return SH_FE_RUN;
        }
        re_wipe(f, 0);
        re_until(f, now + 1, 0);
        return SH_FE_RUN;
    case ST_RE_COPY:
        if (re_full(f)) { f->state = ST_RE_WAIT; return SH_FE_RUN; }
        re_wipe(f, 1);
        re_until(f, now + 1, 0);
        return SH_FE_RUN;
    case ST_RE_DONE:                     /* the last picture gone: black, cleared, the music
                                            stopped (0x9A0:0x17), then the logo */
        ss_free(f);
        pal_fill(c, 0);
        sh_comp_clear(c, 0);
        f->sn_on = 0;
        f->fade_t = 0;
        f->state = ST_LOGO;
        f->arg = SH_SONG_STOP;
        return SH_FE_SONG;
    default:
        return SH_FE_DONE;
    }
}

void sh_front_prologue(sh_front *f)
{
    f->state = ST_PRO_START;
    f->until = 0;
}
