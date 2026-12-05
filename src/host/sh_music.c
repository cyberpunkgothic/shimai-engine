/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the music.  See sh_music.h. */
#include <stdlib.h>
#include <string.h>
#include "sh_music.h"

/* The levels, measured over 100 s of every song of the three games (28 November 2026): the CD
 * recordings' mean RMS is -21.5 dBFS.  FM: the chip's output scaled to the level DOSBox-X
 * plays the AdLib at (its default mixer, both its OPL emulators), 3/2: mean -21.6, the
 * CD's, loudest peak -1.8 (SK_12).  GS: the SC-55mk2's own output is -27.2, the quietest,
 * so it is raised (the developer's request) by 7/4: mean -22.4, as much as its loudest peak
 * allows (SK_30, -4.9 before, -0.03 after).  Both saturate rather than wrap.  PC-98 and CD
 * already peak near full scale and are as they were. */
#define GAIN_NUM 3
#define GAIN_DEN 2
#define GS_GAIN_NUM 7
#define GS_GAIN_DEN 4

static void gain(sh_s16 *out, sh_u32 n, sh_s32 num, sh_s32 den)
{
    sh_u32 i;
    for (i = 0; i < n; i++) {
        sh_s32 v = (sh_s32)out[i] * num / den;
        out[i] = (sh_s16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}

/* GS: the fade-out the games ask for (speed 0x40) as PMD does it (PMDL.ASM "fadeout": every
 * 8th tick of its fixed "timer A", whatever the tempo): four steps, each about 9 dB down,
 * silent at the fourth.  Measured on PMDIBM's FM fade (music.md): the first step 150 ms
 * after the call, then one every 142.7 ms; levels from the carriers' attenuation and the
 * output's loudness (0.35, 0.13, 0.05), as gains in 1/256. */
#define FADE_FIRST_FRAMES ((sh_u32)(0.150 * SH_GS_RATE))
#define FADE_STEP_FRAMES  ((sh_u32)(0.1427 * SH_GS_RATE))
static const sh_u16 fade_gain[5] = { 256, 90, 33, 12, 0 };

/* The fade's step at a time since it was asked for: 0 (full) to 4 (silent) */
static sh_u32 fade_step(sh_u32 frames)
{
    if (frames < FADE_FIRST_FRAMES) return 0;
    frames = 1 + (frames - FADE_FIRST_FRAMES) / FADE_STEP_FRAMES;
    return frames > 4 ? 4 : frames;
}

static void chip_write(void *ctx, sh_u8 reg, sh_u8 val)
{
    sh_opl_write((sh_opl *)ctx, reg, val);
}

int sh_music_init(sh_music *m, const sh_u8 *com, sh_u32 len)
{
    memset(m, 0, sizeof *m);
    m->mode = SH_MUSIC_FM;
    m->booted = 1;
    m->pmd = (sh_pmd *)calloc(1, sizeof *m->pmd);
    m->mem = (sh_u8 *)malloc(SH_PMD_MEM);
    m->opl = sh_opl_new();
    if (!m->pmd || !m->mem || !m->opl || !com) return SH_ERR_DATA;
    m->pmd->chip_ctx = m->opl;
    m->pmd->chip_write = chip_write;
    m->pmd->chip_render = sh_opl_render_cb;
    if (sh_pmd_init(m->pmd, m->mem, com, len, " /M8 /V1 /E1 /K") != SH_OK) return SH_ERR_DATA;
    m->on = 1;
    return SH_OK;
}

int sh_music_init_gs(sh_music *m, const char *romdir)
{
    memset(m, 0, sizeof *m);
    m->mode = SH_MUSIC_GS;
    m->gs = sh_gs_new(romdir);
    if (!m->gs) return SH_ERR_DATA;
    m->on = 1;
    return SH_OK;
}

/* PC-98: NAX's chip and files, through m */
static void nax_write(void *c, int off, sh_u8 v) { sh_opn_write(((sh_music *)c)->opn, off, v); }
static sh_u8 nax_read(void *c, int off) { return sh_opn_read(((sh_music *)c)->opn, off); }
static sh_u32 nax_render(void *c, sh_s16 *out, sh_u32 n) { return sh_opn_render(((sh_music *)c)->opn, out, n); }
static int nax_irq(void *c) { return sh_opn_irq(((sh_music *)c)->opn); }
static int nax_file(void *c, const char *name, const sh_u8 **d, sh_u32 *len)
{
    sh_music *m = (sh_music *)c;
    return m->file ? m->file(m->file_ctx, name, d, len) : SH_ERR_DATA;
}

int sh_music_init_pc98(sh_music *m, const sh_u8 *com, sh_u32 len, const char *opts, int opna,
                       const sh_u8 *rom, sh_u32 rom_len,
                       int (*file)(void *ctx, const char *name, const sh_u8 **data, sh_u32 *len),
                       void *ctx)
{
    memset(m, 0, sizeof *m);
    m->mode = SH_MUSIC_PC98;
    m->booted = 1;
    m->file = file;
    m->file_ctx = ctx;
    m->nax = (sh_nax *)calloc(1, sizeof *m->nax);
    m->nax_mem = (sh_u8 *)malloc(SH_NAX_MEM);
    m->opn = sh_opn_new(opna ? SH_OPN_2608 : SH_OPN_2203, rom, rom_len);
    if (!m->nax || !m->nax_mem || !m->opn || !com) return SH_ERR_DATA;
    m->nax->ctx = m;
    m->nax->chip_write = nax_write;
    m->nax->chip_read = nax_read;
    m->nax->chip_render = nax_render;
    m->nax->chip_irq = nax_irq;
    m->nax->file = nax_file;
    m->nax->opna = (sh_u8)(opna != 0);
    if (sh_nax_init(m->nax, m->nax_mem, com, len, opts) != SH_OK) return SH_ERR_DATA;
    m->on = 1;
    return SH_OK;
}

int sh_music_init_cd(sh_music *m, sh_u32 rate)
{
    memset(m, 0, sizeof *m);
    m->mode = SH_MUSIC_CD;
    m->booted = 1;
    m->cd_rate = rate ? rate : 44100;
    m->on = 1;
    return SH_OK;
}

void sh_music_boot(sh_music *m)
{
    if (m->mode == SH_MUSIC_GS && m->gs) sh_gs_boot(m->gs, m->ref_timing);
}

void sh_music_free(sh_music *m)
{
    if (m->opl) sh_opl_free(m->opl);
    if (m->gs) sh_gs_free(m->gs);
    if (m->opn) sh_opn_free(m->opn);
    free(m->nax);
    free(m->nax_mem);
    free(m->pmd);
    free(m->mem);
    free(m->mid);
    sh_mp3_free(m->mp3);
    memset(m, 0, sizeof *m);
}

int sh_music_song(sh_music *m, int n)
{
    if (n == 0 || n == 0xFF || n == -1) {
        if (m->on) {
            if (m->mode == SH_MUSIC_FM) sh_pmd_fade(m->pmd, 0x40);
            else if (m->mode == SH_MUSIC_PC98) sh_nax_fade(m->nax);
            else if (m->mode == SH_MUSIC_CD && m->on_alt) sh_music_song(m->alt, n);
            else if (m->mode == SH_MUSIC_CD) m->playing = 0;          /* CDM: stopped */
            else if (m->playing && !m->fading) { m->fading = 1; m->fade_frames = 0; }
        }
        m->current = (sh_s16)n;
        return 0;
    }
    if (n == m->current) return 0;
    m->current = (sh_s16)n;
    return m->on;
}

void sh_music_play(sh_music *m, const sh_u8 *data, sh_u32 len)
{
    if (!m->on || !data) return;
    if (m->mode == SH_MUSIC_FM) { sh_pmd_play(m->pmd, data, len); return; }
    sh_music_play_gs(m, data, len, 1);
}

void sh_music_play_gs(sh_music *m, const sh_u8 *data, sh_u32 len, int loops)
{
    if (!m->on || !data || m->mode != SH_MUSIC_GS) return;
    m->loops = (sh_u8)(loops != 0);
    free(m->mid);
    m->mid = (sh_u8 *)malloc(len ? len : 1);
    if (!m->mid) return;
    memcpy(m->mid, data, len);
    if (sh_smf_open(&m->smf, m->mid, len) != SH_OK) { free(m->mid); m->mid = 0; return; }
    if (m->ref_timing) { m->smf.ref_order = 1; sh_smf_rewind(&m->smf); }
    m->start = 1;                  /* begun by the next render, on the module's time */
}

void sh_music_play_pc98(sh_music *m, const char *name)
{
    if (m->on && name && m->mode == SH_MUSIC_PC98) sh_nax_play(m->nax, name);
}

void sh_music_play_cd(sh_music *m, const sh_u8 *mp3, sh_u32 len, int loops)
{
    if (!m->on || m->mode != SH_MUSIC_CD) return;
    sh_mp3_free(m->mp3);
    m->mp3 = mp3 ? sh_mp3_open(mp3, len) : NULL;
    m->playing = m->mp3 != NULL;
    m->on_alt = 0;
    m->loops = (sh_u8)(loops != 0);
    m->cd_have = m->cd_pos = 0;
    m->frac = 0;
    if (m->mp3) m->step = (sh_u32)(((uint64_t)sh_mp3_rate(m->mp3) << 16) / m->cd_rate);
    m->start = 1;                  /* its first two frames are read by the next render */
}

void sh_music_play_cd_alt(sh_music *m)
{
    if (!m->on || m->mode != SH_MUSIC_CD || !m->alt) return;
    sh_mp3_free(m->mp3);
    m->mp3 = NULL;
    m->on_alt = 1;
    m->playing = 1;                /* alt plays on (its song's end and its fade are its own) */
    m->cd_have = m->cd_pos = 0;
    m->frac = 0;
    m->step = (sh_u32)(((uint64_t)sh_music_rate(m->alt) << 16) / m->cd_rate);
    m->start = 1;
}

void sh_music_stop(sh_music *m)
{
    if (!m->on) return;
    if (m->mode == SH_MUSIC_CD && m->on_alt) { sh_music_stop(m->alt); return; }
    if (m->mode == SH_MUSIC_CD) { m->playing = 0; return; }
    if (m->mode == SH_MUSIC_FM) sh_pmd_stop(m->pmd);
    else if (m->mode == SH_MUSIC_PC98) sh_nax_stop(m->nax);
    else m->stop = 1;
}

sh_u32 sh_music_rate(const sh_music *m)
{
    return m->mode == SH_MUSIC_GS ? SH_GS_RATE : m->mode == SH_MUSIC_PC98 ? SH_NAX_RATE
         : m->mode == SH_MUSIC_CD ? m->cd_rate : SH_OPL_RATE;
}
int sh_music_channels(const sh_music *m) { return m->mode == SH_MUSIC_FM ? 1 : 2; }

/* Every note on every channel silenced at once (a sequencer's stop): All Sound Off, then
 * Reset All Controllers */
static void gs_silence(sh_music *m)
{
    int c;
    for (c = 0; c < 16; c++) {
        sh_u8 a[3], b[3];
        a[0] = (sh_u8)(0xB0 | c); a[1] = 120; a[2] = 0;
        b[0] = (sh_u8)(0xB0 | c); b[1] = 121; b[2] = 0;
        sh_gs_midi(m->gs, a, 3);
        sh_gs_midi(m->gs, b, 3);
    }
}

static void gs_send(sh_music *m, const sh_smf_event *e)
{
    sh_u8 b[3];
    if (e->status == 0xF0) {
        b[0] = 0xF0;
        sh_gs_midi(m->gs, b, 1);
        sh_gs_midi(m->gs, e->data, e->len);
    } else if (e->status == 0xF7) {
        sh_gs_midi(m->gs, e->data, e->len);
    } else {
        b[0] = e->status;
        b[1] = e->data[0];
        b[2] = e->len > 1 ? e->data[1] : 0;
        sh_gs_midi(m->gs, b, 1 + e->len);
    }
}

#define EV_NS(m) ((m)->ref_timing ? (m)->ev.ref_ns : (m)->ev.ns)

static void gs_render(sh_music *m, sh_s16 *out, sh_u32 n)
{
    sh_u32 done = 0, i;
    if (m->stop) {
        m->stop = 0;
        if (m->playing) gs_silence(m);
        m->playing = 0; m->fading = 0;
    }
    if (m->start) {
        m->start = 0;
        if (m->playing) gs_silence(m);
        m->playing = 1; m->fading = 0;
        m->base = sh_gs_time(m->gs);
        m->have_ev = (sh_u8)sh_smf_next(&m->smf, &m->ev);
    }
    while (done < n) {
        uint64_t until = (uint64_t)-1;
        while (m->playing && m->have_ev && m->base + EV_NS(m) <= sh_gs_time(m->gs)) {
            gs_send(m, &m->ev);
            m->have_ev = (sh_u8)sh_smf_next(&m->smf, &m->ev);
        }
        if (m->playing && !m->have_ev && !m->loops) m->playing = 0;   /* played once: over */
        if (m->playing && !m->have_ev) {      /* the end: round again from the start */
            m->base += sh_smf_length(&m->smf);
            sh_smf_rewind(&m->smf);
            m->have_ev = (sh_u8)sh_smf_next(&m->smf, &m->ev);
            if (!m->have_ev || !sh_smf_length(&m->smf)) m->playing = 0;   /* nothing to play */
            continue;
        }
        if (m->playing && m->have_ev) until = m->base + EV_NS(m);
        done += sh_gs_run(m->gs, until, out + done * 2, n - done);
    }
    if (m->fading) {                          /* PMD's steps, at their times */
        for (i = 0; i < n; i++) {
            sh_u16 g = fade_gain[fade_step(m->fade_frames)];
            out[i * 2] = (sh_s16)(out[i * 2] * (sh_s32)g / 256);
            out[i * 2 + 1] = (sh_s16)(out[i * 2 + 1] * (sh_s32)g / 256);
            if (m->fade_frames < 0xFFFFFFF0u) m->fade_frames++;
        }
        if (fade_step(m->fade_frames) == 4 && m->playing) {
            gs_silence(m);                    /* faded out: the song is over */
            m->playing = 0;
            m->fading = 2;                    /* stays silent until the next song */
        }
    }
}

/* CD: the recording's next frame (or alt's), as stereo; 0 at its end (if it doesn't go round
 * again) */
static int cd_frame(sh_music *m, sh_s16 *f)
{
    sh_u32 ch = m->on_alt ? (sh_u32)sh_music_channels(m->alt) : (sh_u32)sh_mp3_channels(m->mp3);
    if (m->on_alt && m->cd_pos >= m->cd_have) {   /* alt: never ends */
        sh_music_render(m->alt, m->cd_buf, 1024);
        m->cd_pos = 0;
        m->cd_have = 1024;
    }
    if (m->cd_pos >= m->cd_have) {
        m->cd_pos = 0;
        m->cd_have = sh_mp3_read(m->mp3, m->cd_buf, 1152);
        if (!m->cd_have && m->loops) {        /* the end: the track again (CDM's repeat) */
            sh_mp3_seek(m->mp3, 0);
            m->cd_have = sh_mp3_read(m->mp3, m->cd_buf, 1152);
        }
        if (!m->cd_have) return 0;
    }
    f[0] = m->cd_buf[m->cd_pos * ch];
    f[1] = m->cd_buf[m->cd_pos * ch + ch - 1];
    m->cd_pos++;
    return 1;
}

/* CD: the recording at the output's rate, each output frame between the recording's two
 * frames on either side of it (at its own rate, exactly its frames) */
static void cd_render(sh_music *m, sh_s16 *out, sh_u32 n)
{
    sh_u32 i;
    if (m->start) {
        m->start = 0;
        if (m->playing && !cd_frame(m, m->cur)) m->playing = 0;
        if (m->playing && !cd_frame(m, m->next)) m->next[0] = m->next[1] = 0;
    }
    for (i = 0; i < n; i++) {
        sh_s32 t = (sh_s32)(m->frac >> 1);
        if (!m->playing) { out[i * 2] = out[i * 2 + 1] = 0; continue; }
        out[i * 2] = (sh_s16)(m->cur[0] + ((((sh_s32)m->next[0] - m->cur[0]) * t) >> 15));
        out[i * 2 + 1] = (sh_s16)(m->cur[1] + ((((sh_s32)m->next[1] - m->cur[1]) * t) >> 15));
        m->frac += m->step;
        while (m->frac >= 0x10000 && m->playing) {
            m->frac -= 0x10000;
            m->cur[0] = m->next[0]; m->cur[1] = m->next[1];
            if (!cd_frame(m, m->next)) m->playing = 0;    /* played once: over */
        }
    }
}

void sh_music_render(sh_music *m, sh_s16 *out, sh_u32 n)
{
    sh_u32 i;
    if (!m->on || (m->mode == SH_MUSIC_GS && !m->booted)) {
        for (i = 0; i < n * (sh_u32)sh_music_channels(m); i++) out[i] = 0;
        return;
    }
    if (m->mode == SH_MUSIC_GS) { gs_render(m, out, n); gain(out, n * 2, GS_GAIN_NUM, GS_GAIN_DEN); return; }
    if (m->mode == SH_MUSIC_PC98) { sh_nax_render(m->nax, out, n); return; }
    if (m->mode == SH_MUSIC_CD) { cd_render(m, out, n); return; }
    sh_pmd_render(m->pmd, out, n);
    gain(out, n, GAIN_NUM, GAIN_DEN);
}
