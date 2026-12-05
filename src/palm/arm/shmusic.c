/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the music.  See shmusic.h. */
#include "shmusic.h"

static void chip_write(void *ctx, sh_u8 reg, sh_u8 val) { sh_opl_write((sh_opl *)ctx, reg, val); }

int shmus_init(shmus *m, sh_u8 *mem, const sh_u8 *com, sh_u32 len)
{
    sh_u8 *z = (sh_u8 *)m;
    sh_u32 i;
    for (i = 0; i < sizeof *m; i++) z[i] = 0;
    if (!mem || !com) return SH_ERR_DATA;
    m->opl = sh_opl_new();
    if (!m->opl) return SH_ERR_DATA;
    m->pmd.chip_ctx = m->opl;
    m->pmd.chip_write = chip_write;
    m->pmd.chip_render = sh_opl_render_cb;
    /* as the games' batch files start it (the desktop's sh_music_init) */
    if (sh_pmd_init(&m->pmd, mem, com, len, " /M8 /V1 /E1 /K") != SH_OK) return SH_ERR_DATA;
    m->step = (sh_u32)((SH_OPL_RATE << 16) / SHMUS_RATE);
    m->step_rem = (sh_u32)((SH_OPL_RATE << 16) % SHMUS_RATE);
    m->playing = SHMUS_FM;
    return SH_OK;
}

void shmus_free(shmus *m)
{
    if (m->opl) sh_opl_free(m->opl);
    m->opl = 0;
}

int shmus_busy(const shmus *m) { return m->req != m->done; }

void shmus_send(shmus *m, int cmd, int arg, const sh_u8 *song, sh_u32 len)
{
    m->cmd = cmd;
    m->arg = arg;
    m->song = song;
    m->song_len = len;
    m->req = m->req + 1;                   /* (last: the renderer may take it from now on) */
}

/* ---------------------------------------------------------------- FM */
/* The chip's next sample, at 3/2 (the desktop's level: DOSBox-X's AdLib, sh_music.c),
 * saturating */
static sh_s16 chip_next(shmus *m)
{
    if (m->chip_pos >= m->chip_have) {
        sh_u32 i;
        sh_pmd_render(&m->pmd, m->chip, SHMUS_CHIP_N);
        for (i = 0; i < SHMUS_CHIP_N; i++) {
            sh_s32 v = ((sh_s32)m->chip[i] * 3) >> 1;
            m->chip[i] = (sh_s16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
        m->chip_have = SHMUS_CHIP_N;
        m->chip_pos = 0;
    }
    return m->chip[m->chip_pos++];
}

static void fm_render(shmus *m, sh_s16 *out, sh_u32 n)
{
    sh_u32 i;
    if (!m->chip_have) { m->cur = chip_next(m); m->next = chip_next(m); }
    /* each output sample between the chip's two on either side of it */
    for (i = 0; i < n; i++) {
        sh_s32 t = (sh_s32)(m->frac >> 1);
        out[i] = (sh_s16)(m->cur + ((((sh_s32)m->next - m->cur) * t) >> 15));
        m->frac += m->step;
        if ((m->rem += m->step_rem) >= SHMUS_RATE) { m->rem -= SHMUS_RATE; m->frac++; }
        while (m->frac >= 0x10000) {
            m->frac -= 0x10000;
            m->cur = m->next;
            m->next = chip_next(m);
        }
    }
}

/* ---------------------------------------------------------------- CD */
/* The recording's next frame, its two channels mixed: 1, 0 at its end, -1 run dry */
static int cd_get(shmus *m, sh_s16 *v)
{
    sh_s16 f[2];
    int r = shcd_frame(m->cd, f);
    if (r > 0) *v = (sh_s16)(((sh_s32)f[0] + f[1]) >> 1);
    return r;
}

/* As fm_render, from the recording.  Run dry (the game is behind with the card), the rest is
 * silence and the next buffer goes on from the same place; at the song's end, it stops. */
static void cd_render(shmus *m, sh_s16 *out, sh_u32 n)
{
    sh_u32 i = 0;
    int r;
    while (m->cd_primed < 2) {             /* the first two frames (dry: on, next time) */
        if ((r = cd_get(m, m->cd_primed ? &m->cd_next : &m->cd_cur)) < 0) goto quiet_keep;
        if (r == 0) goto quiet;
        if (++m->cd_primed == 2) {
            m->cd_step = (sh_u32)((m->cd->rate << 16) / SHMUS_RATE);
            m->cd_step_rem = (sh_u32)((m->cd->rate << 16) % SHMUS_RATE);
            m->cd_frac = m->cd_rem = 0;
        }
    }
    for (; i < n; i++) {
        while (m->cd_frac >= 0x10000) {
            sh_s16 v;
            if ((r = cd_get(m, &v)) < 0) goto quiet_keep;
            if (r == 0) goto quiet;
            m->cd_frac -= 0x10000;
            m->cd_cur = m->cd_next;
            m->cd_next = v;
        }
        out[i] = (sh_s16)(m->cd_cur + ((((sh_s32)m->cd_next - m->cd_cur) * (sh_s32)(m->cd_frac >> 1)) >> 15));
        m->cd_frac += m->cd_step;
        if ((m->cd_rem += m->cd_step_rem) >= SHMUS_RATE) { m->cd_rem -= SHMUS_RATE; m->cd_frac++; }
    }
    return;
quiet:
    m->playing = SHMUS_OFF;                /* (over: shcd has stopped) */
quiet_keep:
    for (; i < n; i++) out[i] = 0;
}

/* ---------------------------------------------------------------- the output */
/* Louder than the desktop: a handheld's speaker needs it, and the Sound preferences' Game
 * Sound (the stream's volume, main.c) can only turn it down.  Measured on 3SIS over 60 s a
 * song: FM (at the desktop's 3/2) means -21 dB, peaks -5 to -10; the recordings mixed to mono
 * -24 dB, peaks -2 to -14.  So FM x2 and CD x2.5: both about -15.5 dB.  The few peaks that would
 * then pass full scale are held to LOUD_LIM by a limiter (the gain cut at once to fit, then
 * back up over ~0.2 s), not clipped. */
#define LOUD_FM  (2ul << 16)
#define LOUD_CD  (5ul << 15)
#define LOUD_LIM 31000

static void loud(shmus *m, sh_s16 *out, sh_u32 n, sh_u32 target)
{
    sh_u32 i, g = m->gain;
    if (!g || g > target) g = target;      /* (the first time, or CD's gain into FM) */
    for (i = 0; i < n; i++) {
        sh_s32 s = out[i];
        sh_s32 v = (s * (sh_s32)(g >> 4)) >> 12;
        if (v > LOUD_LIM || v < -LOUD_LIM) {
            g = ((sh_u32)LOUD_LIM << 16) / (sh_u32)(s < 0 ? -s : s);
            v = s < 0 ? -LOUD_LIM : LOUD_LIM;
        }
        out[i] = (sh_s16)v;
        if (g < target) g += ((target - g) >> 13) + 1;
    }
    m->gain = g;
}

void shmus_render(shmus *m, sh_s16 *out, sh_u32 n)
{
    sh_u32 i;
    if (m->done != m->req) {               /* the game's command */
        int cmd = m->cmd;
        if (cmd == SHMUS_PLAY && m->song) {
            if (m->cd) shcd_stop(m->cd);
            sh_pmd_play(&m->pmd, m->song, m->song_len);
            m->playing = SHMUS_FM;
        } else if (cmd == SHMUS_CD && m->cd) {
            sh_pmd_stop(&m->pmd);
            shcd_start(m->cd);
            m->cd_primed = 0;
            m->playing = SHMUS_CDPLAY;
        } else if (cmd == SHMUS_FADE) {
            if (m->playing == SHMUS_CDPLAY) { shcd_stop(m->cd); m->playing = SHMUS_OFF; }
            else sh_pmd_fade(&m->pmd, m->arg);
        } else if (cmd == SHMUS_STOP) {
            sh_pmd_stop(&m->pmd);
            if (m->playing == SHMUS_CDPLAY) { shcd_stop(m->cd); m->playing = SHMUS_OFF; }
        }
        m->done = m->req;
    }
    if (m->playing == SHMUS_FM) { fm_render(m, out, n); loud(m, out, n, LOUD_FM); }
    else if (m->playing == SHMUS_CDPLAY) { cd_render(m, out, n); loud(m, out, n, LOUD_CD); }
    else for (i = 0; i < n; i++) out[i] = 0;
}
