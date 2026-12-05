/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the CD music's recordings.  See shcd.h. */
#include "shcd.h"

static void mcpy(void *d, const void *s, sh_u32 n)
{
    sh_u8 *x = (sh_u8 *)d;
    const sh_u8 *y = (const sh_u8 *)s;
    while (n--) *x++ = *y++;
}

static void mset(void *d, sh_u32 n) { sh_u8 *x = (sh_u8 *)d; while (n--) *x++ = 0; }

/* libmad's decoder from scratch, with the caller's buffers (it would allocate them itself:
   not on the Sound Manager's thread) */
static void decoder_reset(shcd *c)
{
    mad_stream_init(&c->st);
    mad_frame_init(&c->fr);
    mad_synth_init(&c->sy);
    c->st.main_data = (unsigned char (*)[MAD_BUFFER_MDLEN])c->main_data;
    mset(c->overlap, 2 * 32 * 18 * sizeof(mad_fixed_t));
    c->fr.overlap = (mad_fixed_t (*)[2][32][18])c->overlap;
    c->draining = 0;
    c->pcm_pos = c->pcm_n = 0;
    c->skip = SHCD_DELAY;
}

void shcd_init(shcd *c, sh_u8 *ring, unsigned char *main_data, mad_fixed_t *overlap)
{
    mset(c, sizeof *c);
    c->ring = ring;
    c->main_data = main_data;
    c->overlap = overlap;
    decoder_reset(c);
}

/* ---------------------------------------------------------------- the game's side */
sh_u32 shcd_id3_len(const sh_u8 *h)
{
    if (h[0] != 'I' || h[1] != 'D' || h[2] != '3' || (h[6] | h[7] | h[8] | h[9]) & 0x80) return 0;
    return 10 + (((sh_u32)h[6] << 21) | ((sh_u32)h[7] << 14) | ((sh_u32)h[8] << 7) | h[9])
              + (h[5] & 0x10 ? 10 : 0);         /* (a footer, ID3v2.4) */
}

sh_u32 shcd_room(const shcd *c) { return SHCD_RING - (c->wr - c->rd); }

void shcd_put(shcd *c, const sh_u8 *d, sh_u32 n)
{
    sh_u32 w = c->wr;
    while (n) {
        sh_u32 at = w % SHCD_RING, k = SHCD_RING - at;
        if (k > n) k = n;
        mcpy(c->ring + at, d, k);
        d += k; n -= k; w += k;
    }
    c->wr = w;                              /* (last: the bytes are there first) */
}

sh_u8 *shcd_space(shcd *c, sh_u32 *n)
{
    sh_u32 at = c->wr % SHCD_RING, k = SHCD_RING - at, room = shcd_room(c);
    *n = k < room ? k : room;
    return c->ring + at;
}

void shcd_wrote(shcd *c, sh_u32 n) { c->wr = c->wr + n; }

int shcd_end(shcd *c, int last)
{
    sh_u32 t = c->end_tail;
    if (t - c->end_head >= SHCD_ENDS) return 0;
    c->end_at[t % SHCD_ENDS] = c->wr;
    c->end_last[t % SHCD_ENDS] = (sh_u8)(last != 0);
    c->end_tail = t + 1;
    return 1;
}

/* ---------------------------------------------------------------- the renderer's side */
void shcd_start(shcd *c)
{
    c->rd = c->wr;
    c->end_head = c->end_tail;
    decoder_reset(c);
    c->rate = 0;
    c->playing = 1;
}

void shcd_stop(shcd *c) { c->playing = 0; }

/* More of the file for the decoder: what it hasn't used yet kept, then as much as the ring has
   up to the pass's end; at the end, the guard (zeros) after it so its last frame decodes.
   0 if nothing new came. */
static int fill(shcd *c)
{
    sh_u32 keep = 0, lim, n, i;
    if (c->st.buffer && c->st.next_frame) {
        keep = (sh_u32)(c->st.bufend - c->st.next_frame);
        for (i = 0; i < keep; i++) c->in[i] = c->st.next_frame[i];
    }
    lim = c->end_head != c->end_tail ? c->end_at[c->end_head % SHCD_ENDS] - c->rd : c->wr - c->rd;
    n = SHCD_IN - keep;
    if (n > lim) n = lim;
    for (i = 0; i < n; i++) c->in[keep + i] = c->ring[(c->rd + i) % SHCD_RING];
    c->rd += n;
    if (c->end_head != c->end_tail && c->rd == c->end_at[c->end_head % SHCD_ENDS]) {
        mset(c->in + keep + n, MAD_BUFFER_GUARD);
        c->draining = 1;
        mad_stream_buffer(&c->st, c->in, keep + n + MAD_BUFFER_GUARD);
        return 1;
    }
    mad_stream_buffer(&c->st, c->in, keep + n);     /* (even with nothing new: what's kept moved) */
    return n != 0;
}

static sh_s16 scale(mad_fixed_t s)
{
    s += 1L << (MAD_F_FRACBITS - 16);           /* (rounded, as the measurements' madtest) */
    if (s >= MAD_F_ONE) s = MAD_F_ONE - 1;
    else if (s < -MAD_F_ONE) s = -MAD_F_ONE;
    return (sh_s16)(s >> (MAD_F_FRACBITS + 1 - 16));
}

/* One more frame of the file decoded onto the pending ones.  1, 0 at the song's end, -1 dry. */
static int decode(shcd *c)
{
    for (;;) {
        if (mad_frame_decode(&c->fr, &c->st) == 0) {
            sh_u32 i, n, k;
            const mad_fixed_t *l, *r;
            mad_synth_frame(&c->sy, &c->fr);
            if (!c->rate) c->rate = c->sy.pcm.samplerate;
            n = c->sy.pcm.length;
            l = c->sy.pcm.samples[0];
            r = c->sy.pcm.samples[c->sy.pcm.channels > 1];
            if (c->pcm_pos) {                   /* the pending ones to the front */
                for (i = 0; i < (c->pcm_n - c->pcm_pos) * 2; i++) c->pcm[i] = c->pcm[c->pcm_pos * 2 + i];
                c->pcm_n -= c->pcm_pos;
                c->pcm_pos = 0;
            }
            k = c->skip < n ? c->skip : n;      /* the pass's start left out */
            c->skip -= k;
            for (i = k; i < n; i++) {
                c->pcm[c->pcm_n * 2] = scale(l[i]);
                c->pcm[c->pcm_n * 2 + 1] = scale(r[i]);
                c->pcm_n++;
            }
            return 1;
        }
        if (MAD_RECOVERABLE(c->st.error)) continue;
        if (c->draining) {                      /* the pass is over: its last frames left out */
            int last = c->end_last[c->end_head % SHCD_ENDS];
            c->end_head = c->end_head + 1;
            decoder_reset(c);
            if (last) { c->playing = 0; return 0; }
            continue;
        }
        if (!fill(c)) return -1;
    }
}

int shcd_frame(shcd *c, sh_s16 *f)
{
    if (!c->playing) return 0;
    while (c->pcm_n - c->pcm_pos <= SHCD_TAIL) {   /* the last SHCD_TAIL of a pass are held */
        int r = decode(c);
        if (r <= 0) return r;
    }
    f[0] = c->pcm[c->pcm_pos * 2];
    f[1] = c->pcm[c->pcm_pos * 2 + 1];
    c->pcm_pos++;
    return 1;
}
