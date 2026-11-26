/* Shimai Engine: the picture compositor, as T_ADV1.EXE (v3) and J_ADV1/MEI.EXE (v2) do it.
 * See doc/pictures.md for where every rule comes from.
 *
 * Everything is in colour indices: a 640x400 screen, and two 480x296 picture buffers
 * (v3: A = the working picture, B = the background; v2: the working buffer and the one
 * a pending sprite is decoded into).  Palettes are PC-98 style, 4 bits a component; the
 * host shows component c as the VGA DAC would: v = 4c, 8-bit (v << 2) | (v >> 4).
 *
 * Transitions take time, so they run as a state machine: after a command, while
 * sh_comp_busy(), call sh_comp_step() and wait what it returns before calling again:
 *   > 0           that many microseconds (the original's delay() plus the cost of its copies)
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
    sh_u8  mask[8];
    sh_s16 pos[SH_WIN_H];
} sh_trans;

typedef struct {
    int ver;                       /* 2 or 3 */
    sh_gfx_host host;
    sh_u8 *scr;                    /* SH_SCR_W * SH_SCR_H */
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

/* Transitions in progress. */
int    sh_comp_busy(const sh_comp *c);
sh_s32 sh_comp_step(sh_comp *c);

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

/* Free the animation pictures. */
void sh_comp_free(sh_comp *c);

#endif
