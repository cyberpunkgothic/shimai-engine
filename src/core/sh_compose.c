/* Shimai Engine: the picture compositor.  See sh_compose.h and doc/pictures.md. */
#include "sh_compose.h"
#include "sh_vm.h"

/* What a copy costs on the original (a 486 with ISA VGA): a fixed part per call, which
 * includes the wait for the display-enable bit, and a part per byte column per line
 * (four planes).  To be tuned against DOSBox captures; only the "no pause" parts of the
 * transitions depend on it. */
#define COST_CALL 30L
#define COST_UNIT 1L
#define MS        1000L

/* ---- small helpers ---- */

static sh_s16 rr(sh_comp *c, sh_s32 n)
{
    sh_u32 *s = c->rnd;
    *s = *s * 22695477ul + 1ul;
    return (sh_s16)(((sh_s32)((*s >> 16) & 0x7FFF) * n) / 32768L);
}

static void copy_bytes(void *dst, const void *src, sh_u32 n)
{
    sh_u8 *d = (sh_u8 *)dst;
    const sh_u8 *s = (const sh_u8 *)src;
    while (n--) *d++ = *s++;
}

static int dir_x(int d) { return d == 0 ? 1 : d == 2 ? -1 : 0; }   /* right, down, left, up */
static int dir_y(int d) { return d == 1 ? 1 : d == 3 ? -1 : 0; }

static int is_name_char(sh_u8 ch)
{
    return (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
           ch == '_';
}

/* Buffer b to the screen: wc byte columns by h lines, from (scol, sy) in the buffer to
 * (dcol, dy) on the screen; only the pixels of each 8 whose bit is in bitmask (bit 7 = the
 * leftmost); colour 8 left out when see. */
static sh_s32 put(sh_comp *c, int b, int dcol, int dy, int scol, int sy, int wc, int h,
                  sh_u8 bitmask, int see)
{
    const sh_u8 *src = c->buf[b];
    int r, k, bit;
    for (r = 0; r < h; r++) {
        int ys = sy + r, yd = dy + r;
        if (ys < 0 || ys >= SH_WIN_H || yd < 0 || yd >= SH_SCR_H) continue;
        for (k = 0; k < wc; k++) {
            int xs = (scol + k) * 8, xd = (dcol + k) * 8;
            if (xs < 0 || xs >= SH_WIN_W || xd < 0 || xd >= SH_SCR_W) continue;
            for (bit = 0; bit < 8; bit++) {
                sh_u8 p;
                if (!(bitmask & (0x80 >> bit))) continue;
                p = src[(sh_u32)ys * SH_WIN_W + xs + bit];
                if (see && p == 8) continue;
                c->scr[(sh_u32)yd * SH_SCR_W + xd + bit] = p;
            }
        }
    }
    return COST_CALL + (sh_s32)wc * h * COST_UNIT;
}

/* Black (colour 0) from (x0, y0) to (x1, y1) inclusive, pixels, through bitmask. */
static sh_s32 fill(sh_comp *c, int x0, int y0, int x1, int y1, sh_u8 bitmask)
{
    int x, y;
    for (y = y0; y <= y1; y++) {
        if (y < 0 || y >= SH_SCR_H) continue;
        for (x = x0; x <= x1; x++)
            if (x >= 0 && x < SH_SCR_W && (bitmask & (0x80 >> (x & 7))))
                c->scr[(sh_u32)y * SH_SCR_W + x] = 0;
    }
    return COST_CALL + (sh_s32)((x1 - x0 + 8) / 8) * (y1 - y0 + 1) * COST_UNIT;
}

/* Decode NAME over buffer b (or the screen when b < 0) at (x, y); colour 8 left out when
 * see.  The picture's palette goes to pal_out.  Pixels past the right or bottom edge are
 * dropped.  Returns SH_OK or an error if there is no such picture. */
static int load_into(sh_comp *c, int b, const char *name, int x, int y, int see,
                     sh_u8 pal_out[16][3])
{
    sh_image img;
    sh_u8 *dst = b < 0 ? c->scr : c->buf[b];
    int dw = b < 0 ? SH_SCR_W : SH_WIN_W, dh = b < 0 ? SH_SCR_H : SH_WIN_H;
    int r, k;
    if (!name || !name[0] || c->host.load_pic(c->host.ctx, name, &img) != SH_OK) return SH_ERR_DATA;
    x &= ~7;                                       /* the decoder starts at byte x / 8 */
    for (r = 0; r < img.h; r++) {
        int ty = y + r;
        if (ty < 0 || ty >= dh) continue;
        for (k = 0; k < img.w; k++) {
            int tx = x + k;
            sh_u8 p = img.pix[(sh_u32)r * img.w + k];
            if (tx < 0 || tx >= dw || (see && p == 8)) continue;
            dst[(sh_u32)ty * dw + tx] = p;
        }
    }
    if (pal_out) copy_bytes(pal_out, img.pal, sizeof img.pal);
    c->host.free_pic(c->host.ctx, &img);
    return SH_OK;
}

static void set_pal(sh_comp *c, sh_u8 pal[16][3]) { copy_bytes(c->pal, pal, sizeof c->pal); }

static void set_black(sh_comp *c)
{
    int i;
    for (i = 0; i < 16; i++) c->pal[i][0] = c->pal[i][1] = c->pal[i][2] = 0;
}

/* ---- transitions (segment 0x145F in T_ADV1, 0x1218 in J_ADV1) ----
 * Each has a black-out part (flags 2) and a show part.  Sakura stops after the black-out;
 * the v2 programs go on to show, so there flags 2 means "black first". */

#define BEGIN    switch (t->pc) { case 0:
#define YIELD(v) do { t->pc = __LINE__; return (v); case __LINE__:; } while (0)
#define END      } t->pc = -1; return SH_DONE;
#define STOP_IF_V3 if (c->ver != 2) { t->pc = -1; return SH_DONE; }
#define SHOW_PAL   if (t->flags & 1) set_pal(c, t->pal)

#define COL0   SH_WIN_COL
#define W      (SH_WIN_W / 8)
#define H      SH_WIN_H
#define CH     (H / W)                 /* a cell: 1 column by 4 lines */
#define ROWS   (H / CH)
#define SEE    (t->flags & 4)
#define BLACK  (t->flags & 2)
#define V2     (c->ver == 2)

static int any_seg(const sh_trans *t)
{
    return t->seg[0] > 0 || t->seg[1] > 0 || t->seg[2] > 0 || t->seg[3] > 0;
}

static sh_s32 black_cell(sh_comp *c, int cx, int cy)
{
    return fill(c, (COL0 + cx) * 8, c->win_y + cy, (COL0 + cx + 1) * 8 - 1, c->win_y + cy + CH - 1, 0xFF);
}

static sh_s32 copy_cell(sh_comp *c, sh_trans *t, int cx, int cy)
{
    return put(c, t->buf, COL0 + cx, c->win_y + cy, cx, cy, 1, CH, 0xFF, 0);
}

static sh_s32 black_line(sh_comp *c, int y, sh_u8 m)
{
    return fill(c, COL0 * 8, c->win_y + y, (COL0 + W) * 8 - 1, c->win_y + y, m);
}

/* style 4 (0x36): the left column up, then a spiral in from the top-left, a cell a step,
 * no pause.  Always opaque. */
static sh_s32 style4(sh_comp *c, sh_trans *t)
{
    sh_s32 v;
    BEGIN
    if (!BLACK) SHOW_PAL;
    t->seg[0] = W - 1; t->seg[1] = ROWS - 1; t->seg[2] = W - 2; t->seg[3] = ROWS - 2;
    t->cx = 0; t->cy = (sh_s16)((t->seg[3] + 1) * CH);
    for (t->i = 0; t->i < t->seg[3] + 1; t->i++) {
        v = BLACK ? black_cell(c, t->cx, t->cy) : copy_cell(c, t, t->cx, t->cy);
        t->cy = (sh_s16)(t->cy - CH);
        YIELD(v);
    }
    t->cx = t->cy = 0; t->d = 0;
    while (any_seg(t)) {
        for (t->i = 0; t->i < t->seg[t->d]; t->i++) {
            v = BLACK ? black_cell(c, t->cx, t->cy) : copy_cell(c, t, t->cx, t->cy);
            t->cx = (sh_s16)(t->cx + dir_x(t->d));
            t->cy = (sh_s16)(t->cy + dir_y(t->d) * CH);
            YIELD(v);
        }
        t->seg[t->d] = (sh_s16)(t->seg[t->d] - 2);
        t->d = (sh_s16)((t->d + 1) & 3);
    }
    END
}

/* style 5 (0x37): two spirals of every other ring, delay(1) a cell.  Ignores the flags:
 * no palette, no black-out, opaque. */
static sh_s32 style5(sh_comp *c, sh_trans *t)
{
    sh_s32 v;
    BEGIN
    for (t->k = 0; t->k < 2; t->k++) {
        t->seg[0] = (sh_s16)(W - 1 - 2 * t->k); t->seg[1] = (sh_s16)(ROWS - 1 - 2 * t->k);
        t->seg[2] = (sh_s16)(W - 3 - 2 * t->k); t->seg[3] = (sh_s16)(ROWS - 3 - 2 * t->k);
        t->cx = t->k; t->cy = (sh_s16)((ROWS - 1) * CH);
        t->n = (sh_s16)(t->k ? ROWS - 2 : ROWS - 1);
        for (t->i = 0; t->i < t->n; t->i++) {
            v = copy_cell(c, t, t->cx, t->cy);
            t->cy = (sh_s16)(t->cy - CH);
            YIELD(v);
        }
        t->cx = t->k; t->cy = (sh_s16)(t->k * CH); t->d = 0;
        while (any_seg(t)) {
            for (t->i = 0; t->i < t->seg[t->d]; t->i++) {
                v = copy_cell(c, t, t->cx, t->cy);
                t->cx = (sh_s16)(t->cx + dir_x(t->d));
                t->cy = (sh_s16)(t->cy + dir_y(t->d) * CH);
                YIELD(v + 1 * MS);
            }
            t->seg[t->d] = (sh_s16)(t->seg[t->d] - 4);
            t->d = (sh_s16)((t->d + 1) & 3);
        }
    }
    END
}

/* style 6 (0x38): a box growing from the centre, no pause; black-out: rings from the
 * outside in */
static sh_s32 style6(sh_comp *c, sh_trans *t)
{
    sh_s32 v;
    BEGIN
    if (BLACK) {
        t->seg[0] = W - 1; t->seg[1] = ROWS - 1; t->seg[2] = W - 1; t->seg[3] = ROWS - 1;
        t->d = 0; t->bx = t->by = t->cx = t->cy = 0;
        while (any_seg(t)) {
            for (t->i = 0; t->i < t->seg[t->d]; t->i++) {
                v = black_cell(c, t->cx, t->cy);
                t->cx = (sh_s16)(t->cx + dir_x(t->d));
                t->cy = (sh_s16)(t->cy + dir_y(t->d) * CH);
                YIELD(v);
            }
            t->seg[t->d] = (sh_s16)(t->seg[t->d] - 2);
            if (++t->d > 3) {
                t->d = 0; t->bx++; t->by = (sh_s16)(t->by + CH);
                t->cx = t->bx; t->cy = t->by;
            }
        }
        STOP_IF_V3
    }
    SHOW_PAL;
    t->cx = W / 2 - 1; t->cy = H / 2 - CH;
    for (t->i = 1; t->i <= ROWS / 2; t->i++) {
        int ww = t->i * 2, hh = CH * t->i * 2;
        if (ww > W) ww = W;
        if (hh > H) hh = H;
        v = put(c, t->buf, COL0 + t->cx, c->win_y + t->cy, t->cx, t->cy, ww, hh, 0xFF, SEE);
        t->cx--; t->cy = (sh_s16)(t->cy - CH);
        if (t->cx < 0) t->cx = 0;
        if (t->cy < 0) t->cy = 0;
        YIELD(v);
    }
    END
}

/* style 7 (0x39): columns from the centre out, delay(1); black-out: from the edges in */
static sh_s32 style7(sh_comp *c, sh_trans *t)
{
    sh_s32 v;
    BEGIN
    if (BLACK) {
        for (t->i = 0; t->i < W / 2; t->i++) {
            v = fill(c, (COL0 + t->i) * 8, c->win_y, (COL0 + t->i + 1) * 8 - 1, c->win_y + H - 1, 0xFF);
            v += fill(c, (COL0 + W - 1 - t->i) * 8, c->win_y, (COL0 + W - t->i) * 8 - 1, c->win_y + H - 1, 0xFF);
            YIELD(v + 1 * MS);
        }
        STOP_IF_V3
    }
    SHOW_PAL;
    for (t->k = W / 2; t->k >= 0; t->k--) {
        v = put(c, t->buf, COL0 + t->k, c->win_y, t->k, 0, 1, H, 0xFF, SEE);
        v += put(c, t->buf, COL0 + W - t->k - 1, c->win_y, W - t->k - 1, 0, 1, H, 0xFF, SEE);
        YIELD(v + 1 * MS);
    }
    END
}

/* style 8 (0x3A): lines from the middle out, delay(1); black-out: from top and bottom in */
static sh_s32 style8(sh_comp *c, sh_trans *t)
{
    sh_s32 v;
    BEGIN
    if (BLACK) {
        for (t->i = 0; t->i < H / 2; t->i++) {
            v = black_line(c, t->i, 0xFF) + black_line(c, H - 1 - t->i, 0xFF);
            YIELD(v + 1 * MS);
        }
        STOP_IF_V3
    }
    SHOW_PAL;
    for (t->k = H / 2; t->k >= 0; t->k--) {
        v = put(c, t->buf, COL0, c->win_y + t->k, 0, t->k, W, 1, 0xFF, SEE);
        v += put(c, t->buf, COL0, c->win_y + H - t->k - 1, 0, H - t->k - 1, W, 1, 0xFF, SEE);
        YIELD(v + 1 * MS);
    }
    END
}

/* the 8 masks of style 9: each gets one new random bit */
static void more_bits(sh_comp *c, sh_trans *t)
{
    int j;
    for (j = 0; j < 8; j++) {
        while (t->mask[j] != 0xFF) {
            sh_u8 b = (sh_u8)(1 << rr(c, 8));
            if (!(t->mask[j] & b)) { t->mask[j] |= b; break; }
        }
    }
}

/* style 9 (0x3B): dissolve in 8 passes through per-line bit masks, no pause */
static sh_s32 style9(sh_comp *c, sh_trans *t)
{
    sh_s32 v;
    int j;
    BEGIN
    if (BLACK) {
        for (j = 0; j < 8; j++) t->mask[j] = 0;
        for (t->k = 0; t->k < 8; t->k++) {
            more_bits(c, t);
            for (t->i = 0; t->i < H; t->i++) {
                v = black_line(c, t->i, t->mask[t->i % 8]);
                YIELD(v);
            }
        }
        STOP_IF_V3
    }
    SHOW_PAL;
    for (j = 0; j < 8; j++) t->mask[j] = 0;
    for (t->k = 0; t->k < 8; t->k++) {
        more_bits(c, t);
        for (t->i = 0; t->i < H; t->i++) {
            v = put(c, t->buf, COL0, c->win_y + t->i, 0, t->i, W, 1, t->mask[t->i % 8], SEE);
            YIELD(v);
        }
    }
    END
}

/* style 10 (0x3C): every other line from the top and the bottom at once, delay(5), then
 * the rest at once.  Black-out: Sakura delay(1) a pair; v2 no pause, then delay(5). */
static sh_s32 style10(sh_comp *c, sh_trans *t)
{
    sh_s32 v;
    BEGIN
    if (BLACK) {
        for (t->i = 0; t->i < H / 2; t->i++) {
            v = black_line(c, 2 * t->i, 0xFF) + black_line(c, H - 1 - 2 * t->i, 0xFF);
            YIELD(v + (V2 ? 0 : 1 * MS));
        }
        STOP_IF_V3
        YIELD(5 * MS);
    }
    SHOW_PAL;
    for (t->i = 0; t->i < H / 2; t->i++) {
        v = put(c, t->buf, COL0, c->win_y + 2 * t->i, 0, 2 * t->i, W, 1, 0xFF, SEE);
        v += put(c, t->buf, COL0, c->win_y + H - 1 - 2 * t->i, 0, H - 1 - 2 * t->i, W, 1, 0xFF, SEE);
        YIELD(v + 5 * MS);
    }
    v = put(c, t->buf, COL0, c->win_y, 0, 0, W, H, 0xFF, SEE);
    YIELD(v);
    END
}

/* style 11 (0x3D): ragged wipe from the left, a pass per timer tick */
static sh_s32 style11(sh_comp *c, sh_trans *t)
{
    sh_s32 v;
    int j;
    BEGIN
    for (j = 0; j < 400; j++) (void)rr(c, 4);      /* drawn and thrown away by the original */
    if (BLACK) {
        for (j = 0; j < H; j++) t->pos[j] = 0;
        do {
            for (t->i = 0; t->i < H; t->i++) {
                int e = t->pos[t->i] + rr(c, 4) + 1;
                if (e > W) e = W;
                v = fill(c, COL0 * 8, c->win_y + t->i, (COL0 + e) * 8 - 1, c->win_y + t->i, 0xFF);
                t->pos[t->i] = (sh_s16)e;
                YIELD(v);
            }
            for (t->n = 0, j = 0; j < H; j++) if (t->pos[j] >= W) t->n++;
            YIELD(SH_WAIT_TICK);
        } while (t->n < H);
        STOP_IF_V3
    }
    SHOW_PAL;
    for (j = 0; j < H; j++) t->pos[j] = 0;
    do {
        for (t->i = 0; t->i < H; t->i++) {
            int step = rr(c, 4) + 1, p = t->pos[t->i];
            int n = p + step > W ? W - p : step;
            t->pos[t->i] = (sh_s16)(p + step > W ? W : p + step);
            if (n > 0) {
                v = put(c, t->buf, COL0 + p, c->win_y + t->i, p, t->i, n, 1, 0xFF, SEE);
                YIELD(v);
            }
        }
        for (t->n = 0, j = 0; j < H; j++) if (t->pos[j] >= W) t->n++;
        YIELD(SH_WAIT_TICK);
    } while (t->n < H);
    END
}

static void start(sh_comp *c, int style, int flags, int b, sh_u8 pal[16][3])
{
    sh_trans *t = &c->t;
    t->pc = 0; t->style = (sh_u8)style; t->flags = (sh_u8)flags; t->buf = (sh_u8)b;
    copy_bytes(t->pal, pal, sizeof t->pal);
}

int sh_comp_busy(const sh_comp *c) { return c->t.pc >= 0; }

sh_s32 sh_comp_step(sh_comp *c)
{
    sh_trans *t = &c->t;
    if (t->pc < 0) return SH_DONE;
    switch (t->style) {
    case 4:  return style4(c, t);
    case 5:  return style5(c, t);
    case 6:  return style6(c, t);
    case 7:  return style7(c, t);
    case 8:  return style8(c, t);
    case 9:  return style9(c, t);
    case 10: return style10(c, t);
    case 11: return style11(c, t);
    }
    t->pc = -1;
    return SH_DONE;
}

/* ---- set-up ---- */

void sh_comp_init(sh_comp *c, int ver, const sh_gfx_host *host, sh_u8 *scr, sh_u8 *buf_a,
                  sh_u8 *buf_b, sh_u32 *rnd)
{
    sh_u32 i;
    sh_u8 *z = (sh_u8 *)c;
    for (i = 0; i < sizeof *c; i++) z[i] = 0;
    c->ver = ver;
    c->host = *host;
    c->scr = scr; c->buf[0] = buf_a; c->buf[1] = buf_b;
    c->rnd = rnd;
    c->win_y = (sh_s16)(ver == 2 ? 15 : 16);
    c->t.pc = -1;
    for (i = 0; i < (sh_u32)SH_SCR_W * SH_SCR_H; i++) scr[i] = 0;
    for (i = 0; i < (sh_u32)SH_WIN_W * SH_WIN_H; i++) buf_a[i] = buf_b[i] = 0;
    copy_bytes(c->frame_name, ver == 3 ? "FREFRE" : "", 7);
}

/* styles 1 and 2 leave the frame picture to be put back (Sakura 0xB896, J_ADV1 0x9CA6) */
static void frame_reload(sh_comp *c)
{
    sh_u8 pal[16][3];
    if (!c->frame_pending) return;
    if (c->frame_name[0] && load_into(c, -1, c->frame_name, 0, 0, 0, pal) == SH_OK) set_pal(c, pal);
    c->frame_pending = 0;
}

void sh_comp_set_frame(sh_comp *c, const char *name)
{
    int i;
    for (i = 0; name[i] && i < (int)sizeof c->frame_name - 1; i++) c->frame_name[i] = name[i];
    c->frame_name[i] = 0;
}

void sh_comp_draw_frame(sh_comp *c)
{
    c->frame_pending = 1;
    frame_reload(c);
}

/* ---- v3 (Sakura) ---- */

/* The show part of command 13 (0xB8D0) and of 14-03 (flags 0x0A). */
static void v3_show(sh_comp *c, int b, int style, int flags, int x, int y, sh_u8 pal[16][3],
                    const char *name)
{
    switch (style) {
    case 0:
        if (flags & 2) { fill(c, x * 8 + 80, y + c->win_y, 559 - x * 8, c->win_y + H - 1 - y, 0xFF); break; }
        if (flags & 1) set_pal(c, pal);
        if (flags & 4) put(c, b, COL0 + x, c->win_y + y, 0, 0, W - x, H - y, 0xFF, 1);
        else put(c, b, COL0 + x, c->win_y + (c->orig_bugs ? x : y), 0, 0, W - x, H - y, 0xFF, 0);
        /* (quirks.md Q3: the original uses x for y here) */
        break;
    case 1:                       /* fade out, the picture straight onto the screen, fade in */
        set_black(c);
        if (name && load_into(c, -1, name, 0, 0, 0, pal) == SH_OK) set_pal(c, pal);
        c->frame_pending = 1;
        break;
    case 2: c->frame_pending = 1; break;
    case 3: break;
    default:
        if (style >= 4 && style <= 11) start(c, style, flags, b, pal);
    }
}

void sh_comp_v3(sh_comp *c, const sh_u8 *s, sh_u32 len)
{
    char name[40];
    sh_u8 pal[16][3];
    int n = 0, showit = 0, noload = 0, target = 0, takepal = 0, see = 0;
    int x = 0, y = 0, style = 10;
    sh_u32 q = 0;
    frame_reload(c);
    name[0] = 0;
    while (q < len && s[q]) {
        sh_u8 ch = s[q];
        if (is_name_char(ch)) {
            n = 0;
            while (q < len && is_name_char(s[q])) { if (n < 39) name[n++] = (char)s[q]; q++; }
            name[n] = 0;
            continue;
        }
        q++;
        switch (ch) {
        case 0x01: showit = 1; noload = 0; break;
        case 0x02: showit = 1; noload = 1; break;
        case 0x03: target = 0; break;
        case 0x04: target = 1; break;
        case 0x05: case 0x06: showit = 1; target = 0; break;
        case 0x07: takepal = 1; break;
        case 0x08: takepal = 0; break;
        case 0x09: see = 1; break;
        case 0x0A: see = 0; break;
        case 0x0D: if (q + 1 < len) { x = s[q]; y = s[q + 1]; } q += 2; break;   /* x in columns */
        case 0x0E: if (q < len) style = (sh_u8)(s[q] - 0x32); q++; break;
        case 0x0F:                                   /* A <- B */
            copy_bytes(c->buf[0], c->buf[1], (sh_u32)SH_WIN_W * SH_WIN_H);
            copy_bytes(c->bpal[0], c->bpal[1], sizeof c->bpal[0]);
            return;
        case 0x10:                                   /* B <- A */
            copy_bytes(c->buf[1], c->buf[0], (sh_u32)SH_WIN_W * SH_WIN_H);
            copy_bytes(c->bpal[1], c->bpal[0], sizeof c->bpal[0]);
            return;
        default: break;                              /* 0B, 0C, 11..: nothing */
        }
    }
    if (!showit) {
        if (load_into(c, target, name, x * 8, y, see, pal) == SH_OK && takepal)
            copy_bytes(c->bpal[target], pal, sizeof pal);
        return;
    }
    copy_bytes(pal, c->bpal[target], sizeof pal);
    if (!noload && style != 1) load_into(c, target, name, 0, 0, 0, pal);
    v3_show(c, target, style, (takepal ? 1 : 0) | (see ? 4 : 0) | (noload ? 8 : 0), x, y, pal,
            noload ? 0 : name);
}

void sh_comp_blackout(sh_comp *c, sh_u8 style, sh_u8 flags)
{
    sh_u8 pal[16][3];
    frame_reload(c);
    copy_bytes(pal, c->bpal[0], sizeof pal);
    v3_show(c, 0, (sh_u8)(style - 0x32), flags, 0, 0, pal, 0);
}

/* ---- animations ---- */

static void slots_free(sh_comp *c)
{
    int i;
    for (i = 0; i < SH_SLOTS; i++)
        if (c->slot[i].used) { c->host.free_pic(c->host.ctx, &c->slot[i].pic); c->slot[i].used = 0; }
    c->nslots = 0;
}

void sh_comp_free(sh_comp *c)
{
    slots_free(c);
    if (c->icon.pix) { c->host.free_pic(c->host.ctx, &c->icon); c->icon.pix = 0; }
}

static int names_equal(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'a' && x <= 'z') x = (char)(x - 32);
        if (y >= 'a' && y <= 'z') y = (char)(y - 32);
        if (x != y) return 0;
        if (!x) return 1;
    }
}

/* Load NAME's animation into a slot: the one already holding that picture, or the next
 * (Sakura 0xDD32, J_ADV1 0xCB95).  dx, dy are added to the record's position. */
static int slot_load(sh_comp *c, const char *name, int id, int dx, int dy)
{
    sh_anim a;
    int i, s = -1;
    if (c->host.anim_rec(c->host.ctx, name, &a) != SH_OK) return SH_ERR_DATA;
    for (i = 0; i < c->nslots; i++) if (names_equal(c->slot[i].a.name, a.name)) { s = i; break; }
    if (s < 0) {
        if (c->nslots >= SH_SLOTS) return SH_ERR_SPACE;
        s = c->nslots;
        if (c->host.load_pic(c->host.ctx, a.name, &c->slot[s].pic) != SH_OK) return SH_ERR_DATA;
        c->slot[s].used = 1;
        c->nslots++;
    }
    a.x = (sh_u16)(a.x + dx);
    a.y = (sh_u16)(a.y + dy);
    c->slot[s].a = a;
    c->slot[s].id = (sh_s16)id;
    for (i = 0; i < c->nslots; i++) c->slot[i].f = 0;
    c->slot[s].stamp = c->now;
    return SH_OK;
}

void sh_comp_anim(sh_comp *c, int sub, int id, int x, int y, const char *name)
{
    int i;
    c->masked_anims = 1;
    switch (sub) {
    case 1: case 2: slot_load(c, name, id, x + SH_WIN_COL * 8, y + c->win_y); break;
    case 3:
        for (i = 0; i < c->nslots; i++) if (c->slot[i].id == -id) c->slot[i].id = (sh_s16)id;
        break;
    case 4:
        for (i = 0; i < c->nslots; i++) if (c->slot[i].id > 0) c->slot[i].id = (sh_s16)-c->slot[i].id;
        break;
    case 5: slots_free(c); break;
    }
}

void sh_comp_tick(sh_comp *c, sh_u32 now)
{
    int s;
    c->now = now;
    for (s = 0; s < c->nslots; s++) {
        sh_slot *sl = &c->slot[s];
        const sh_anim *a = &sl->a;
        int k, sx, sy, r, i;
        if (!a->steps || !a->img_h || sl->id <= 0) continue;
        if ((sh_s32)(now - sl->stamp) <= (sh_s32)a->delay[sl->f]) continue;
        sl->stamp = now;
        k = a->frame[sl->f];
        sx = (int)(((sh_u32)k * a->h / a->img_h) * a->w);
        sy = (int)(((sh_u32)k * a->h) % a->img_h);
        for (r = 0; r < a->h; r++) {
            int yd = a->y + r, ys = sy + r;
            if (yd >= SH_SCR_H || ys >= sl->pic.h) continue;
            for (i = 0; i < a->w; i++) {
                int xd = a->x + i, xs = sx + i;
                sh_u8 p;
                if (xd >= SH_SCR_W || xs >= sl->pic.w) continue;
                p = sl->pic.pix[(sh_u32)ys * sl->pic.w + xs];
                if (c->masked_anims && p == 8) continue;
                c->scr[(sh_u32)yd * SH_SCR_W + xd] = p;
            }
        }
        if (++sl->f >= a->steps) sl->f = 0;
    }
}

/* ---- v2 (3SIS, Runaway City) ---- */

static const char *entry_name(const sh_script *sc, int n)
{
    if (n < 0 || n >= sc->ngfx) return 0;
    return (const char *)sc->d + sc->gfx[n].name;
}

/* <pic>A0, A1, ... until one is missing */
static void v2_anims(sh_comp *c, const char *pic, int append)
{
    char nm[40];
    int k, n;
    if (!append) slots_free(c);
    c->masked_anims = 1;
    for (k = 0; k < 8; k++) {
        for (n = 0; pic[n] && n < 36; n++) nm[n] = pic[n];
        nm[n++] = 'A'; nm[n++] = (char)('0' + k); nm[n] = 0;
        if (slot_load(c, nm, 1, 0, 0) != SH_OK) break;
    }
}

void sh_comp_v2_pending(sh_comp *c, int n) { c->pending = (sh_s16)n; }

void sh_comp_v2_show(sh_comp *c, const sh_script *sc, int n)
{
    const char *name = entry_name(sc, n);
    sh_u8 pal[16][3];
    int style, type, flags = 0;
    if (!name) return;
    style = sc->gfx[n].transition;
    type = sc->gfx[n].type;
    frame_reload(c);
    if (type == 0x38) flags = 4;
    else if (type != 0x4E) flags = 3;
    copy_bytes(pal, c->bpal[0], sizeof pal);
    v2_anims(c, name, 0);
    if (type < 0x20) c->pending = (sh_s16)type;
    if (style == 1 || style == 2) {               /* straight onto the screen, at (0, 0) */
        set_black(c);
        if (load_into(c, -1, name, 0, 0, 0, pal) == SH_OK) set_pal(c, pal);
        if (style == 2) load_into(c, -1, entry_name(sc, n + 1), 0, 0, 1, 0);
        c->frame_pending = 1;
        return;
    }
    load_into(c, 0, name, 0, 0, 0, pal);
    copy_bytes(c->bpal[0], pal, sizeof pal);
    if (style == 3) load_into(c, 1, entry_name(sc, n + 1), 0, 0, 0, 0);
    if (c->pending && style != 3) {                /* merge the pending sprite (0x9CE0) */
        const char *pn = entry_name(sc, c->pending);
        if (pn && load_into(c, 1, pn, 0, 0, 0, 0) == SH_OK) {
            sh_u32 p;
            for (p = 0; p < (sh_u32)SH_WIN_W * SH_WIN_H; p++)
                if (c->buf[1][p] != 8) c->buf[0][p] = c->buf[1][p];
            v2_anims(c, pn, 1);
        }
        c->pending = 0;
    }
    switch (style) {
    case 0:
        if (flags & 2) fill(c, COL0 * 8, c->win_y, (COL0 + W) * 8 - 1, c->win_y + H - 1, 0xFF);
        if (flags & 1) set_pal(c, pal);
        put(c, 0, COL0, c->win_y, 0, 0, W, H, 0xFF, flags & 4);
        break;
    case 3: set_pal(c, pal); put(c, 0, COL0, c->win_y, 0, 0, W, H, 0xFF, 0); break;
    case 4: set_pal(c, pal); start(c, 4, 0, 0, pal); break;
    case 5: start(c, 5, 0, 0, pal); break;
    default: if (style <= 11) start(c, style, flags, 0, pal);
    }
}

void sh_comp_flash(sh_comp *c, int on) { c->white = (sh_u8)on; }

/* ---- the text box (doc/text.md) ---- */

void sh_comp_set_font(sh_comp *c, const sh_u8 *font) { c->font = font; }

static void box_save(sh_comp *c)
{
    int y;
    for (y = 0; y < SH_SAVE_H; y++)
        copy_bytes(c->boxsave + y * SH_SAVE_W, c->scr + (SH_SAVE_Y + y) * SH_SCR_W + SH_SAVE_X, SH_SAVE_W);
}

static void box_restore(sh_comp *c)
{
    int y;
    for (y = 0; y < SH_SAVE_H; y++)
        copy_bytes(c->scr + (SH_SAVE_Y + y) * SH_SCR_W + SH_SAVE_X, c->boxsave + y * SH_SAVE_W, SH_SAVE_W);
}

/* T_ADV1 0x144D9 with colour bit 0x10: each glyph line ORed with itself one pixel left
 * (bold), drawn in colour col where its bits are set, at a byte-aligned x. */
static void glyphs(sh_comp *c, int x, int y, const char *s, int n, sh_u8 col)
{
    int i, r, b;
    x &= ~7;
    for (i = 0; i < n; i++, x += 8) {
        const sh_u8 *g = c->font + 16 * (sh_u8)s[i];
        if (x + 8 > SH_SCR_W) break;
        for (r = 0; r < 16; r++) {
            sh_u8 bits = (sh_u8)(g[r] | (g[r] << 1));
            sh_u8 *o;
            if (y + r < 0 || y + r >= SH_SCR_H) continue;
            o = c->scr + (y + r) * SH_SCR_W + x;
            for (b = 0; b < 8; b++) if (bits & (0x80 >> b)) o[b] = col;
        }
    }
}

void sh_comp_text(sh_comp *c, int op, int col, int row, const char *s, int n)
{
    switch (op) {
    case SH_T_OPEN:  box_save(c); break;
    case SH_T_CLEAR:
    case SH_T_CLOSE: box_restore(c); break;
    case SH_T_PRINT: {
        int x = SH_BOX_X + col * 8, y = SH_BOX_Y + row * 16;
        if (!c->font) break;
        glyphs(c, x + 1, y + 1, s, n, 0);    /* the shadow (0xCB42), then the text */
        glyphs(c, x, y, s, n, 15);
        break;
    }
    }
}

/* ---- the key icon (T_ADV1 0xC6BC, doc/formats.md) ---- */

#define ICON_X ((SH_BOX_X + SH_BOX_W - 16) & ~7)
#define ICON_Y (SH_BOX_Y + SH_BOX_H - 16)
/* Where the icon's background is saved from.  The original divides by 8 twice (quirks.md
 * Q2), so it saves a block near the box's left edge; fixed, it saves the icon's own place. */
#define ISAVE_X(c) ((c)->orig_bugs ? (((SH_BOX_X + SH_BOX_W - 16) / 8) / 8) * 8 : ICON_X)

/* Sakura's key icon is a lid with nothing under it (quirks.md Q1).  Complete it the way
 * 3SIS's icon is built, in our own drawing: a white bowl with a face looking out under the
 * lid (rows 11-15), and a splash above the lid on frame 3, the first fully down.  The lid
 * itself, its colours and its animation stay as shipped.  Rows are 16-bit masks, bit 15 =
 * the leftmost pixel (no static tables: the Palm build has no globals). */
static void sakura_icon(sh_comp *c)
{
    const sh_u16 bowl[5] = { 0x0FF0, 0x3FFC, 0x67E6, 0x7E7E, 0x3FFC };
    const sh_u16 splash[7] = { 0x0240, 0x2004, 0x0990, 0x4002, 0x1248, 0x8001, 0x2424 };
    sh_u8 *p = c->icon.pix;
    int w = c->icon.w, f, x, y, top, bot;
    for (y = 11; y < 16; y++)                    /* only a strip with nothing under the lid */
        for (x = 0; x < 16; x++) if (p[y * w + x]) return;
    for (f = 0; f < 8; f++) {
        top = -1; bot = -1;                      /* the lid's rows in this frame */
        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++)
                if (p[y * w + f * 16 + x]) { if (top < 0) top = y; bot = y; }
        for (y = 0; y < 5; y++) {
            if (11 + y >= top && 11 + y <= bot) continue;    /* the lid covers it */
            for (x = 0; x < 16; x++)
                if (bowl[y] & (0x8000u >> x)) p[(11 + y) * w + f * 16 + x] = 15;
        }
        if (f == 3)
            for (y = 0; y < 7; y++)
                for (x = 0; x < 16; x++)
                    if ((splash[y] & (0x8000u >> x)) && !p[(3 + y) * w + f * 16 + x])
                        p[(3 + y) * w + f * 16 + x] = 15;
    }
}

int sh_comp_set_icon(sh_comp *c, const char *name, const sh_u8 *seq, int n)
{
    int i, r;
    if (n > (int)sizeof c->iseq) n = (int)sizeof c->iseq;
    for (i = 0; i < n; i++) c->iseq[i] = seq[i];
    c->niseq = (sh_u8)n;
    if (c->icon.pix) { c->host.free_pic(c->host.ctx, &c->icon); c->icon.pix = 0; }
    r = c->host.load_pic(c->host.ctx, name, &c->icon);
    if (r == SH_OK && c->ver == 3 && !c->orig_bugs && c->icon.w >= 128 && c->icon.h >= 16)
        sakura_icon(c);
    return r;
}

static void icon_draw(sh_comp *c)
{
    int f, sx, y;
    if (!c->niseq) return;
    if (++c->istep >= c->niseq) c->istep = 0;
    if (!c->icon.pix) return;
    f = c->iseq[c->istep];
    sx = f * 16;
    if (sx + 16 > c->icon.w || c->icon.h < 16) return;
    for (y = 0; y < 16; y++)
        copy_bytes(c->scr + (ICON_Y + y) * SH_SCR_W + ICON_X, c->icon.pix + y * c->icon.w + sx, 16);
}

void sh_comp_icon_start(sh_comp *c)
{
    int y;
    for (y = 0; y < 16; y++)
        copy_bytes(c->isave + y * 16, c->scr + (ICON_Y + y) * SH_SCR_W + ISAVE_X(c), 16);
    c->icon_on = 1;
    c->istamp = c->now;
    icon_draw(c);
}

void sh_comp_icon_tick(sh_comp *c, sh_u32 now)
{
    if (!c->icon_on) return;
    if (now - c->istamp >= SH_ICON_STEP) {
        c->istamp = now;
        icon_draw(c);
    }
}

void sh_comp_icon_end(sh_comp *c)
{
    int y;
    if (!c->icon_on) return;
    for (y = 0; y < 16; y++)                  /* (put back where the icon was) */
        copy_bytes(c->scr + (ICON_Y + y) * SH_SCR_W + ICON_X, c->isave + y * 16, 16);
    c->icon_on = 0;
}
