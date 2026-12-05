/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: JAST .GRA (Pi) pictures and their animation records.  See sh_gra.h.
 *
 * The Pi compression, as used here (16 colours):
 *  - Pixels go in pairs.  Each pair is either copied from one of five places, or given
 *    as two new colours.
 *  - The five places, relative to the pair: 0 = the four pixels to the left (the two to
 *    the left when those two are the same colour), 1 = one line up, 2 = two lines up,
 *    3 = one line up and one right, 4 = one line up and one left.  A place code is
 *    followed by a run length, in pairs; a copy overlaps freely.  The first copy, right
 *    after the first pair, is one pair shorter.
 *  - The same place code twice in a row means "new colours" instead: pairs of colours
 *    follow, each pair followed by a 1 bit while more pairs come and a 0 bit after the
 *    last.
 *  - A colour is coded by its position in a move-to-front list belonging to the colour
 *    to its left; the list starts as that colour, then the others counting downwards.
 *  - Before the picture come two lines filled with the first pair's colours.
 * Bits are read most significant first. */
#include "sh_gra.h"

typedef struct {
    const sh_u8 *p, *end;
    sh_u8 cur;
    sh_u8 left;      /* bits still unread in cur */
    sh_u8 over;      /* set once we read past the end */
} bitrd;

static int bit1(bitrd *b)
{
    if (!b->left) {
        if (b->p >= b->end) { b->over = 1; return 0; }
        b->cur = *b->p++;
        b->left = 8;
    }
    b->left--;
    return (b->cur >> b->left) & 1;
}

static sh_u32 bitsn(bitrd *b, int n)
{
    sh_u32 v = 0;
    while (n-- > 0) v = (v << 1) | (sh_u32)bit1(b);
    return v;
}

/* A run length: n 1 bits, a 0, then n more bits; length = 1 with n = 0, else 2^n + them. */
static sh_u32 run_len(bitrd *b)
{
    int n = 0;
    while (bit1(b)) {
        if (++n > 30 || b->over) { b->over = 1; return 0; }
    }
    if (!n) return 1;
    return ((sh_u32)1 << n) | bitsn(b, n);
}

/* A place code: 00 -> 0, 01 -> 1, 10 -> 2, 110 -> 3, 111 -> 4. */
static int place(bitrd *b)
{
    int v = (int)bitsn(b, 2);
    if (v < 3) return v;
    return 3 + bit1(b);
}

/* A colour after `left`, from its move-to-front list. */
static sh_u8 colour(bitrd *b, sh_u8 table[16][16], sh_u8 left)
{
    int idx, i;
    sh_u8 c, *row = table[left];
    if (bit1(b)) idx = bit1(b);                       /* 1x: 0-1 */
    else if (!bit1(b)) idx = 2 + bit1(b);              /* 00x: 2-3 */
    else if (!bit1(b)) idx = 4 + (int)bitsn(b, 2);     /* 010xx: 4-7 */
    else idx = 8 + (int)bitsn(b, 3);                   /* 011xxx: 8-15 */
    c = row[idx];
    for (i = idx; i > 0; i--) row[i] = row[i - 1];
    row[0] = c;
    return c;
}

static sh_u16 be16(const sh_u8 *p) { return (sh_u16)((p[0] << 8) | p[1]); }
static sh_u16 le16(const sh_u8 *p) { return (sh_u16)(p[0] | (p[1] << 8)); }

int sh_gra_info_read(const sh_u8 *file, sh_u32 len, sh_gra_info *info)
{
    sh_u32 p = 2, q;
    int i, c;
    if (len < 2) return SH_ERR_DATA;
    while (p < len && file[p] != 0x1A) p++;           /* the comment (animation records) */
    if (p >= len) return SH_ERR_DATA;
    info->meta_ofs = 2;
    info->meta_len = p - 2;
    q = p + 1;
    while (q < len && file[q] != 0) q++;              /* a second comment, junk */
    if (q + 11 > len) return SH_ERR_DATA;
    /* q: 00, mode, aspect x, aspect y, depth, machine[4], extension length (BE), ... */
    info->depth = file[q + 4];
    if (info->depth == 0xFF) info->depth = 4;
    if (info->depth != 4) return SH_ERR_DATA;         /* JAST pictures are all 16 colours */
    q += 9;
    q += 2 + be16(file + q);
    if (q + 4 > len) return SH_ERR_DATA;
    info->width = be16(file + q);
    info->height = be16(file + q + 2);
    q += 4;
    if (!info->width || !info->height || (info->width & 1)) return SH_ERR_DATA;
    if (q + 48 > len) return SH_ERR_DATA;
    for (i = 0; i < 16; i++)
        for (c = 0; c < 3; c++) {
            sh_u8 v = file[q + i * 3 + c] & 0xF0;     /* PC-98: 4 bits a channel */
            info->palette[i][c] = (sh_u8)(v | (v >> 4));
        }
    info->data_ofs = q + 48;
    return SH_OK;
}

int sh_anim_parse(const sh_u8 *r, sh_anim *a)
{
    int i;
    a->steps = le16(r);
    if (a->steps == 0 || a->steps > SH_ANIM_STEPS) return SH_ERR_DATA;
    for (i = 0; i < SH_ANIM_NAME; i++) {
        char ch = (char)r[2 + i];
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
        a->name[i] = ch;
    }
    a->name[SH_ANIM_NAME] = 0;
    a->img_w = (sh_u16)(le16(r + 38) * 8);
    a->img_h = le16(r + 40);
    a->x = (sh_u16)(le16(r + 42) * 8);
    a->y = le16(r + 44);
    a->w = (sh_u16)(le16(r + 46) * 8);
    a->h = le16(r + 48);
    for (i = 0; i < SH_ANIM_STEPS; i++) {
        a->frame[i] = le16(r + 50 + i * 2);
        a->delay[i] = le16(r + 114 + i * 2);
    }
    if (!a->w || !a->h || !a->name[0]) return SH_ERR_DATA;
    return SH_OK;
}

int sh_gra_anim_count(const sh_u8 *file, const sh_gra_info *info)
{
    (void)file;
    if (!info->meta_len || info->meta_len % (SH_ANIM_REC_SIZE * 2)) return 0;
    return (int)(info->meta_len / (SH_ANIM_REC_SIZE * 2));
}

int sh_gra_anim_get(const sh_u8 *file, const sh_gra_info *info, int i, sh_anim *out)
{
    sh_u8 rec[SH_ANIM_REC_SIZE];
    const sh_u8 *s;
    int k;
    if (i < 0 || i >= sh_gra_anim_count(file, info)) return SH_ERR_DATA;
    s = file + info->meta_ofs + (sh_u32)i * SH_ANIM_REC_SIZE * 2;
    for (k = 0; k < SH_ANIM_REC_SIZE; k++)            /* two top nibbles make a byte */
        rec[k] = (sh_u8)((s[k * 2] & 0xF0) | (s[k * 2 + 1] >> 4));
    return sh_anim_parse(rec, out);
}

static int name_char(sh_u8 c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

int sh_anim_scan(const sh_u8 *exe, sh_u32 len, sh_u32 *ofs, sh_anim *a)
{
    sh_u32 p;
    for (p = *ofs; p + SH_ANIM_REC_SIZE <= len; p++) {
        const sh_u8 *r = exe + p;
        int i, n, frames;
        if (r[1] != 0 || r[0] == 0 || r[0] > SH_ANIM_STEPS) continue;
        for (n = 0; n < SH_ANIM_NAME && name_char(r[2 + n]); n++) { }
        if (n < 2 || n >= SH_ANIM_NAME) continue;
        for (i = n; i < SH_ANIM_NAME && r[2 + i] == 0; i++) { }
        if (i < SH_ANIM_NAME) continue;
        if (sh_anim_parse(r, a) != SH_OK) continue;
        if (a->w > a->img_w || a->h > a->img_h) continue;
        if ((sh_u32)a->x + a->w > 640 || (sh_u32)a->y + a->h > 400) continue;
        frames = (a->img_w / a->w) * (a->img_h / a->h);
        for (i = 0; i < a->steps; i++)
            if (a->frame[i] >= frames || a->delay[i] == 0) break;
        if (i < a->steps) continue;
        *ofs = p;
        return SH_OK;
    }
    return SH_ERR_DATA;
}

sh_u32 sh_gra_work_size(const sh_gra_info *info)
{
    return (sh_u32)info->width * ((sh_u32)info->height + 2);
}

int sh_gra_decode(const sh_u8 *file, sh_u32 len, const sh_gra_info *info,
                  sh_u8 *work, sh_u32 work_len)
{
    sh_u8 table[16][16];
    bitrd b;
    sh_u32 w = info->width, total, pos, n, i;
    sh_s32 ofs[5];
    int prev = -1, pl, first;
    sh_u8 c0, c1;

    total = sh_gra_work_size(info);
    if (work_len < total) return SH_ERR_SPACE;
    for (i = 0; i < 16; i++)
        for (n = 0; n < 16; n++) table[i][n] = (sh_u8)((i - n) & 15);
    b.p = file + info->data_ofs;
    b.end = file + len;
    b.left = 0;
    b.over = 0;
    b.cur = 0;
    ofs[1] = -(sh_s32)w;
    ofs[2] = -2 * (sh_s32)w;
    ofs[3] = -(sh_s32)w + 1;
    ofs[4] = -(sh_s32)w - 1;

    /* The first pair is the picture's first two pixels; the two lines above the picture
     * repeat it, so copies from above the top see those two pixels (the diagonal ones
     * reversed), as the format says. */
    c0 = colour(&b, table, 0);
    c1 = colour(&b, table, c0);
    for (pos = 0; pos <= 2 * w; pos += 2) { work[pos] = c0; work[pos + 1] = c1; }

    pos = 2 * w + 2;
    first = 1;
    while (pos < total) {
        pl = place(&b);
        if (b.over) break;
        if (pl == prev) {                             /* new colours */
            do {
                work[pos] = colour(&b, table, work[pos - 1]);
                work[pos + 1] = colour(&b, table, work[pos]);
                pos += 2;
            } while (pos < total && bit1(&b));
            prev = -1;
        } else {
            sh_s32 o;
            if (pl == 0) o = (work[pos - 1] == work[pos - 2]) ? -2 : -4;
            else o = ofs[pl];
            n = run_len(&b) * 2;
            if (first) { n -= 2; first = 0; }         /* (the first pair already counted) */
            if (b.over) break;
            if (n > total - pos) n = total - pos;
            for (i = 0; i < n; i++, pos++) work[pos] = work[(sh_s32)pos + o];
            prev = pl;
        }
        if (b.over) break;
    }
    /* A damaged file (one copy of 3SIS 1.0's SE_063): the data end before the picture
     * does.  The DOS program reads on past them into memory and draws the whole picture
     * all the same (files.md); here what was decoded stays and the rest is colour 0. */
    if (b.over) {
        for (; pos < total; pos++) work[pos] = 0;
        return SH_ERR_SHORT;
    }
    return SH_OK;
}
