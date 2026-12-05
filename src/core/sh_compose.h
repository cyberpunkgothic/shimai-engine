/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the picture compositor, as T_ADV1.EXE (v3) and J_ADV1/MEI.EXE (v2) do it.
 * See doc/pictures.md for where every rule comes from.
 *
 * Everything is in colour indices: a 640x400 screen (with 80 lines under it, SH_SCR_HX in
 * all: the DOS display shows the first 40, where Sakura's opening writes, and a display slide
 * brings up the rest, where its good endings' credits go), and two 480x296 picture buffers
 * (v3: A = the working picture, B = the background; v2: the working buffer and the one
 * a pending sprite is decoded into).  Palettes are PC-98 style, 4 bits a component; the
 * host shows component c as the VGA DAC would: v = 4c, 8-bit (v << 2) | (v >> 4).
 *
 * Transitions take time, so they run as a state machine: after a command, while
 * sh_comp_busy(), call sh_comp_step() and wait what it returns before calling again:
 *   > 0           that many microseconds (the original's delay() plus the time of its copies)
 *   SH_WAIT_TICK  until the next game timer tick
 *   SH_DONE       finished
 * The host loads pictures (the core never touches files) through sh_gfx_host. */
#ifndef SH_COMPOSE_H
#define SH_COMPOSE_H

#include "sh_types.h"
#include "sh_gra.h"
#include "sh_script.h"

#define SH_SCR_W   640
#define SH_SCR_H   400
#define SH_SCR_HX  480             /* the screen buffer's lines: the game's 400 and 80 below (the
                                      band under the screen, the endings' credits) */
#define SH_WIN_W   480
#define SH_WIN_H   296
#define SH_WIN_COL 10              /* the scene window: column 10 (x 80) */
#define SH_SLOTS   8               /* animation slots */

/* The text box (the same in all three programs) and what is saved from under it: from one
 * column left of it to one right, one line above to two below. */
#define SH_BOX_X   64
#define SH_BOX_Y   328
#define SH_BOX_W   512
#define SH_BOX_H   64
#define SH_SAVE_X  (SH_BOX_X - 8)
#define SH_SAVE_Y  (SH_BOX_Y - 1)
#define SH_SAVE_W  (SH_BOX_W + 16)
#define SH_SAVE_H  (SH_BOX_H + 3)
#define SH_ICON_STEP 5             /* timer ticks between key icon frames */

#define SH_WAIT_TICK (-1L)
#define SH_DONE      0L

typedef struct {
    sh_u16 w, h;
    sh_u8 *pix;                    /* w * h colour indices */
    sh_u8  pal[16][3];             /* 0-15 per component */
} sh_image;

/* The host's side: decode NAME (no extension; any case) into img.  pix must stay valid
 * until free_pic.  Return SH_OK, or anything else if there is no such picture. */
typedef struct {
    void *ctx;
    int  (*load_pic)(void *ctx, const char *name, sh_image *img);
    void (*free_pic)(void *ctx, sh_image *img);
    /* The animation record for NAME: v3 the first record in NAME.GRA's comment, v2 the
     * record of that name in the program's table.  SH_OK, or anything else for none. */
    int  (*anim_rec)(void *ctx, const char *name, sh_anim *out);
} sh_gfx_host;

typedef struct {
    sh_anim  a;
    sh_image pic;
    sh_s16   id;                   /* v3: > 0 running, < 0 paused; v2: always 1 */
    sh_u16   f;                    /* the next step */
    sh_u32   stamp;                /* tick of the last frame drawn */
    sh_u8    used;
} sh_slot;

typedef struct {
    /* where we are in a transition (all of a style's loop variables) */
    sh_s16 pc;
    sh_u8  style, flags;           /* flags: 1 palette, 2 black-out, 4 colour 8 see-through */
    sh_u8  buf;                    /* which buffer is shown: 0 = A, 1 = B */
    sh_u8  pal[16][3];             /* the palette the show part sets (flags 1) */
    sh_s16 i, k, n, d, cx, cy, bx, by, a1, a2, a3;
    sh_s16 seg[4];
    sh_s16 rcol, ry, rstride, rh;  /* style 9 at a place (sh_comp_dissolve_at), style 14 */
    const sh_u8 *src;              /* style 14: the caller's picture */
    sh_u8  mask[8];
    sh_s16 pos[SH_WIN_H];
} sh_trans;

typedef struct {
    int ver;                       /* 2 or 3 */
    sh_gfx_host host;
    sh_u8 *scr;                    /* SH_SCR_W * SH_SCR_HX */
    sh_u8 *buf[2];                 /* SH_WIN_W * SH_WIN_H each */
    sh_u8  bpal[2][16][3];         /* the buffers' palettes */
    sh_u8  pal[16][3];             /* the screen's palette */
    sh_u8  white;                  /* flash: show every colour as white */
    sh_u8  shake;                  /* display start moved down this many lines */
    sh_s16 win_y;                  /* 16 (v3) or 15 (v2) */
    sh_u8  frame_pending;          /* reload the frame picture (styles 1 and 2) */
    char   frame_name[16];         /* FREFRE (Sakura) */
    sh_slot slot[SH_SLOTS];
    sh_u8  nslots, masked_anims;
    sh_s16 pending;                /* v2: list entry to merge into the next shown picture, or 0 */
    sh_trans t;
    sh_u8  latch[8];               /* the VGA latches: the last 8 pixels the text drawer
                                      read (sh_comp_print); see sh_comp_dissolve */
    sh_u32 *rnd;                   /* the program's one Borland rand() state */
    sh_u32 now;                    /* the game timer, in ticks */

    /* the text box */
    const sh_u8 *font;             /* JAST.FNT: 256 characters, 8x16, a byte a line */
    sh_u8  boxsave[SH_SAVE_W * SH_SAVE_H];
    /* the key icon */
    sh_image icon;                 /* PUSH: a strip of 16x16 frames */
    sh_u8  iseq[24], niseq, istep;
    sh_u8  icon_on;
    sh_u32 istamp;
    sh_u8  isave[16 * 16];
    /* 0 (the default after sh_comp_init): the original programs' plain bugs are fixed
     * (doc/quirks.md Q1, Q2, Q3).  1: they are kept, for comparing with the DOS originals.
     * Set it before sh_comp_set_icon. */
    sh_u8  orig_bugs;
    /* The transitions' timing (doc/pictures.md "Timing"): where the display's beam is in its
     * frame and the time spent not yet handed back, in nanoseconds; where the timer chip's
     * counter is in its half period; and the count the music driver has set it to (0: the
     * BIOS's 65536, which the original's delay() handles; set by the host from the FM
     * driver, used only with orig_bugs: quirks.md Q25). */
    sh_u32 beam_ns, due_ns, pit_ns;
    sh_u16 pit_count;
} sh_comp;

/* scr and the two buffers are the host's memory; rnd is shared with the rest of the game. */
void sh_comp_init(sh_comp *c, int ver, const sh_gfx_host *host, sh_u8 *scr, sh_u8 *buf_a,
                  sh_u8 *buf_b, sh_u32 *rnd);

/* v3 command 13: the bytes after the 13 (for 0F / 10 just that byte). */
void sh_comp_v3(sh_comp *c, const sh_u8 *bytes, sh_u32 len);
/* v3 14-03 / 14-04: black the window out with transition byte style. */
void sh_comp_blackout(sh_comp *c, sh_u8 style, sh_u8 flags);
/* v3 command 15: sub 1-5, id, x columns / y lines (from 0D), the picture name. */
void sh_comp_anim(sh_comp *c, int sub, int id, int x, int y, const char *name);

/* v2 06 n: show entry n of the script's picture list.  v2 11-02 n: make entry n the sprite
 * merged into the next picture shown. */
void sh_comp_v2_show(sh_comp *c, const sh_script *sc, int n);
void sh_comp_v2_pending(sh_comp *c, int n);
/* Start NAME's animations as MEI 0xC86:0x8 does outside the scenes (Runaway City's title,
 * OP_013): opaque, drawn whole ([0xDA8] = 0); the scenes' are see-through.  hold stops them
 * from stepping (1) and lets them go on (0); free ends them (0xCB8B). */
void sh_comp_v2_anims(sh_comp *c, const char *pic, int opaque);
void sh_comp_anims_hold(sh_comp *c, int hold);
void sh_comp_anims_free(sh_comp *c);

/* Transitions in progress. */
int    sh_comp_busy(const sh_comp *c);
sh_s32 sh_comp_step(sh_comp *c);
/* After waiting for a tick (SH_WAIT_TICK): how long that was, so the display's beam and the
 * timer chip move on with it. */
void   sh_comp_waited(sh_comp *c, sh_u32 us);

/* Flash: on or off (the host times it: n times 10 ms white, 10 ms back). */
void sh_comp_flash(sh_comp *c, int on);

/* Idle work, once per game timer tick: the animations. */
void sh_comp_tick(sh_comp *c, sh_u32 now);

/* The frame picture around the scene window (FREFRE, FLERIN, MEIF): set its name, and
 * draw it over the whole screen with its palette (the front end does when play starts). */
void sh_comp_set_frame(sh_comp *c, const char *name);
void sh_comp_draw_frame(sh_comp *c);

/* The text box.  font: the 4096 bytes of JAST.FNT (kept by the host).  op is a SH_T_*
 * from the machine's SH_EV_TEXT; for SH_T_PRINT, n characters of s at column col, row row. */
void sh_comp_set_font(sh_comp *c, const sh_u8 *font);
void sh_comp_text(sh_comp *c, int op, int col, int row, const char *s, int n);

/* The key icon: the picture (PUSH) and the program's frame sequence; then, while the
 * machine waits for a key: start, tick (with sh_comp_tick's), and end when the key comes. */
int  sh_comp_set_icon(sh_comp *c, const char *name, const sh_u8 *seq, int n);
void sh_comp_icon_start(sh_comp *c);
void sh_comp_icon_tick(sh_comp *c, sh_u32 now);
void sh_comp_icon_end(sh_comp *c);

/* Drawing for the programs' own screens (title, menus; doc/frontend.md).  Coordinates are
 * pixels on the 640x400 screen, ends included.  print: colour bit 0x10 = bold (each glyph
 * line ORed with itself a pixel left, as the text box), 0x20 = bold the other way (a pixel
 * right, within the glyph's byte, at the exact x: Sakura's credits, T_ADV1 0x12AB:0x1B8),
 * bits 0-3 the colour; bg >= 0 fills each 8x16 cell first.  invert XORs the colours with
 * 15, as the menus highlight.  picture draws NAME at (x, y) (x to a multiple of 8) and gives its
 * palette, without setting it. */
void sh_comp_clear(sh_comp *c, int col);
void sh_comp_box(sh_comp *c, int x0, int y0, int x1, int y1, int col, int filled);
void sh_comp_invert(sh_comp *c, int x0, int y0, int x1, int y1);
void sh_comp_print(sh_comp *c, int x, int y, const char *s, int n, int colour, int bg);
int  sh_comp_picture(sh_comp *c, const char *name, int x, int y, sh_u8 pal_out[16][3]);

/* The Three Sisters' Story's prologue picture.  load_buffer decodes NAME (480x296) into
 * buffer A and gives its palette.  dissolve shows buffer A at column 10, line y, as J_ADV1
 * 0x1218:0x92E does: 8 passes through four line masks, each gaining a random bit a pass; the
 * pixels a mask leaves out get the VGA latches (latch), as on DOS.  flags 1: pal is set
 * first.  Run it with sh_comp_busy / sh_comp_step like any transition. */
int  sh_comp_load_buffer(sh_comp *c, const char *name, sh_u8 pal_out[16][3]);
void sh_comp_dissolve(sh_comp *c, int y, int flags, sh_u8 pal[16][3]);

/* Season of the Sakura's own screens: load_packed decodes NAME (at most 480x296 pixels in
 * all, a multiple of 8 wide) into buffer b packed, w pixels a line, and gives its size and
 * palette.  dissolve_at shows it at column col, line y by style 9 (T_ADV1 0x145F:0xAA9),
 * flags 1: pal set first.  Run it like any transition. */
int  sh_comp_load_packed(sh_comp *c, int b, const char *name, sh_u8 pal_out[16][3], int *w, int *h);
void sh_comp_dissolve_at(sh_comp *c, int b, int w, int h, int col, int y, int flags, sh_u8 pal[16][3]);
/* The same from a picture the caller keeps until the transition ends (src, w x h): Sakura's
 * good-ending pictures, 464x400, larger than the buffers. */
void sh_comp_dissolve_at_src(sh_comp *c, const sh_u8 *src, int w, int h, int col, int y, int flags,
                             sh_u8 pal[16][3]);

/* Runaway City's opening slideshow (MEI 0x126F:0x932): src, a w x h picture the caller keeps
 * until the transition ends, shown at column col, line y in 8 passes through eight line
 * masks.  flags 2: the place blacked out the same way first; flags 1: pal set before the
 * picture.  Run it like any transition. */
void sh_comp_dissolve_src(sh_comp *c, const sh_u8 *src, int w, int h, int col, int y, int flags,
                          sh_u8 pal[16][3]);

/* Free the animation pictures. */
void sh_comp_free(sh_comp *c);

#endif
