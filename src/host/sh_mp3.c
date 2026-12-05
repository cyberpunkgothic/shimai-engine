/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: an MP3 file played from memory.  See sh_mp3.h. */
#include <stdlib.h>
#include <string.h>
#define MINIMP3_IMPLEMENTATION
#include "minimp3_ex.h"
#include "sh_mp3.h"

struct sh_mp3 {
    mp3dec_ex_t dec;
    sh_u8 *data;
    sh_u32 skip;                   /* frames before the recording (no header gave them) */
    sh_u32 frames, pos;            /* the recording's length (0: to the file's end); where */
};

sh_mp3 *sh_mp3_open(const sh_u8 *data, sh_u32 len)
{
    sh_mp3 *p = (sh_mp3 *)calloc(1, sizeof *p);
    if (!p || !data || !len || !(p->data = (sh_u8 *)malloc(len))) { free(p); return NULL; }
    memcpy(p->data, data, len);
    if (mp3dec_ex_open_buf(&p->dec, p->data, len, MP3D_SEEK_TO_SAMPLE) != 0
        || !p->dec.info.hz || p->dec.info.channels < 1 || p->dec.info.channels > 2) {
        mp3dec_ex_close(&p->dec);
        free(p->data); free(p);
        return NULL;
    }
    if (!p->dec.start_delay) {     /* no header: the usual delay, and the quiet end */
        uint64_t all = p->dec.samples / (uint64_t)p->dec.info.channels;
        p->skip = SH_MP3_DELAY;
        if (all > SH_MP3_DELAY + SH_MP3_TAIL + 1152) p->frames = (sh_u32)(all - SH_MP3_DELAY - SH_MP3_TAIL);
        mp3dec_ex_seek(&p->dec, (uint64_t)p->skip * (uint64_t)p->dec.info.channels);
    }
    return p;
}

void sh_mp3_free(sh_mp3 *p)
{
    if (!p) return;
    mp3dec_ex_close(&p->dec);
    free(p->data);
    free(p);
}

sh_u32 sh_mp3_rate(const sh_mp3 *p) { return (sh_u32)p->dec.info.hz; }
int sh_mp3_channels(const sh_mp3 *p) { return p->dec.info.channels; }

sh_u32 sh_mp3_read(sh_mp3 *p, sh_s16 *out, sh_u32 n)
{
    size_t got;
    if (p->frames && n > p->frames - p->pos) n = p->frames - p->pos;
    got = mp3dec_ex_read(&p->dec, (mp3d_sample_t *)out, (size_t)n * (size_t)p->dec.info.channels);
    p->pos += (sh_u32)(got / (size_t)p->dec.info.channels);
    return (sh_u32)(got / (size_t)p->dec.info.channels);
}

void sh_mp3_seek(sh_mp3 *p, sh_u32 f)
{
    if (p->frames && f > p->frames) f = p->frames;
    mp3dec_ex_seek(&p->dec, (uint64_t)(f + p->skip) * (uint64_t)p->dec.info.channels);
    p->pos = f;
}
