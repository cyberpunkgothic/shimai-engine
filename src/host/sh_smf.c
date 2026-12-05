/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: Standard MIDI Files.  See sh_smf.h. */
#include <string.h>
#include "sh_smf.h"

#define REF_STEP 500                         /* Nuked-SC55's renderer: ns a step */

static sh_u32 be32(const sh_u8 *p) { return ((sh_u32)p[0] << 24) | ((sh_u32)p[1] << 16) | ((sh_u32)p[2] << 8) | p[3]; }

/* A variable-length number at *pos (no further than end); 0 if it runs past the end */
static int vlq(const sh_u8 *d, sh_u32 *pos, sh_u32 end, sh_u32 *v)
{
    int i;
    *v = 0;
    for (i = 0; i < 4 && *pos < end; i++) {
        sh_u8 b = d[(*pos)++];
        *v = (*v << 7) | (b & 0x7F);
        if (!(b & 0x80)) return 1;
    }
    return 0;
}

/* The track's next delta time read: its next event's tick, or the track is done */
static void next_delta(sh_smf *s, sh_smf_track *t)
{
    sh_u32 dt;
    if (t->pos >= t->end || !vlq(s->d, &t->pos, t->end, &dt)) { t->done = 1; return; }
    t->tick += dt;
}

static int start(sh_smf *s)
{
    sh_u32 pos = 14;
    int i;
    s->ntracks = 0;
    while (pos + 8 <= s->len && s->ntracks < SH_SMF_TRACKS) {
        sh_u32 n = be32(s->d + pos + 4);
        if (memcmp(s->d + pos, "MTrk", 4) == 0) {
            sh_smf_track *t = &s->tr[s->ntracks++];
            t->pos = pos + 8;
            t->end = n > s->len - t->pos ? s->len : t->pos + n;
            t->tick = 0; t->rs = 0; t->done = 0; t->seq = 0;
        }
        if (n > s->len - pos - 8) break;
        pos += 8 + n;
    }
    for (i = 0; i < s->ntracks; i++) next_delta(s, &s->tr[i]);
    s->tick = 0;
    s->acc = 0;
    s->ref = 0;
    s->tempo = 500000;                       /* 120 beats a minute until a tempo is given */
    return s->ntracks ? SH_OK : SH_ERR_DATA;
}

void sh_smf_rewind(sh_smf *s) { start(s); }

int sh_smf_open(sh_smf *s, const sh_u8 *data, sh_u32 len)
{
    sh_smf_event ev;
    memset(s, 0, sizeof *s);
    if (!data || len < 14 || memcmp(data, "MThd", 4) != 0 || be32(data + 4) < 6) return SH_ERR_DATA;
    s->d = data;
    s->len = len;
    s->division = (sh_u16)((data[12] << 8) | data[13]);
    if (!s->division || (s->division & 0x8000)) return SH_ERR_DATA;   /* SMPTE time: not used */
    if (start(s) != SH_OK) return SH_ERR_DATA;
    while (sh_smf_next(s, &ev)) {}            /* the length: read through once */
    s->length = s->acc * 1000 / s->division;
    return start(s);
}

uint64_t sh_smf_length(const sh_smf *s) { return s->length; }

int sh_smf_next(sh_smf *s, sh_smf_event *ev)
{
    for (;;) {
        sh_smf_track *t = 0;
        const sh_u8 *d = s->d;
        sh_u8 st;
        sh_u32 n;
        int i;
        for (i = 0; i < s->ntracks; i++)     /* the earliest; on a tie, the first track */
            if (!s->tr[i].done && (!t || s->tr[i].tick < t->tick ||
                                   (s->ref_order && s->tr[i].tick == t->tick && s->tr[i].seq < t->seq)))
                t = &s->tr[i];
        if (!t) return 0;
        t->seq++;
        {                                    /* the renderer's time (ref_ns) */
            uint64_t r = s->ref + 1000 * ((uint64_t)(t->tick - s->tick) * s->tempo / s->division);
            ev->ref_ns = r;
            s->ref = (r + REF_STEP - 1) / REF_STEP * REF_STEP;
        }
        s->acc += (uint64_t)(t->tick - s->tick) * s->tempo;
        s->tick = t->tick;
        if (t->pos >= t->end) { t->done = 1; continue; }
        st = d[t->pos];
        if (st & 0x80) t->pos++;
        else if (t->rs) st = t->rs;          /* running status */
        else { t->done = 1; continue; }
        ev->ns = s->acc * 1000 / s->division;
        ev->status = st;
        if (st == 0xFF) {                    /* meta: tempo and end of track matter */
            sh_u8 type;
            if (t->pos >= t->end) { t->done = 1; continue; }
            type = d[t->pos++];
            if (!vlq(d, &t->pos, t->end, &n) || n > t->end - t->pos) { t->done = 1; continue; }
            if (type == 0x51 && n == 3)
                s->tempo = ((sh_u32)d[t->pos] << 16) | ((sh_u32)d[t->pos + 1] << 8) | d[t->pos + 2];
            t->pos += n;
            if (type == 0x2F) { t->done = 1; continue; }
            next_delta(s, t);
            continue;
        }
        if (st == 0xF0 || st == 0xF7) {      /* system exclusive, or an escape */
            if (!vlq(d, &t->pos, t->end, &n) || n > t->end - t->pos) { t->done = 1; continue; }
            ev->data = d + t->pos;
            ev->len = n;
            t->pos += n;
            next_delta(s, t);
            return 1;
        }
        if (st >= 0xF0) { t->done = 1; continue; }   /* not in a file */
        t->rs = st;
        n = (st & 0xE0) == 0xC0 ? 1 : 2;     /* program change, channel pressure: one byte */
        if (n > t->end - t->pos) { t->done = 1; continue; }
        ev->data = d + t->pos;
        ev->len = n;
        t->pos += n;
        next_delta(s, t);
        return 1;
    }
}
