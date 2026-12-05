/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* shmusic: play a game's FM song through PMDIBM.COM (sh_pmd) and write it to a WAV, for
 * checking the music against DOSBox-X.  The driver is the copy beside shmusic, as the player
 * uses, or else the game folder's.
 *    shmusic GAMEDIR SONG.M SECONDS OUT.WAV [LOG]
 * LOG: every write to the chip, a line each: the time in ms, the register, the value.
 * SH_FADE=SECS (environment): the games' fade-out (speed 0x40) asked for at SECS.
 *    shmusic --gs ROMDIR GAMEDIR SONG.MID SECONDS OUT.WAV
 * the GS music instead: the song on the SC-55mk2 (ROMs in ROMDIR), stereo, looping as the
 * song's .M does.  SH_GS_REFTIMING=1: the events at the times Nuked-SC55's own renderer
 * gives them, for comparing with it sample for sample.
 *    shmusic --cd FILE.mp3 RATE SECONDS OUT.WAV [ONCE]
 * the CD music: the recording, repeated (ONCE: 1, played once), stereo at RATE (0: its own).
 * SH_FADE=SECS: the games' fade (in CD mode the music stops). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh_pmd.h"
#include "sh_opl.h"
#include "sh_music.h"
#include "sh_nax.h"
#include "sh_opn.h"

static sh_u8 *load(const char *dir, const char *name, sh_u32 *len)
{
    char path[1024];
    FILE *f;
    sh_u8 *b;
    long n;
    if (dir) snprintf(path, sizeof path, "%s/%s", dir, name);
    else snprintf(path, sizeof path, "%s", name);
    f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "%s: can't open\n", path); return NULL; }
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = (sh_u8 *)malloc((size_t)n + 1);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    *len = (sh_u32)n;
    return b;
}

static long writes;
static sh_u32 rendered;              /* samples so far: the time of each write */
static FILE *wlog;                   /* LOG: a line a write, ms reg val */
static void count_write(void *ctx, sh_u8 reg, sh_u8 val)
{
    writes++;
    if (wlog) fprintf(wlog, "%.3f %02X %02X\n", rendered * 1000.0 / SH_OPL_RATE, reg, val);
    sh_opl_write((sh_opl *)ctx, reg, val);
}

static void render_cb(void *ctx, sh_s16 *out, sh_u32 n)
{
    rendered += n;
    sh_opl_render_cb(ctx, out, n);
}

static void put32(FILE *f, sh_u32 v) { fputc((int)(v & 255), f); fputc((int)((v >> 8) & 255), f); fputc((int)((v >> 16) & 255), f); fputc((int)(v >> 24), f); }
static void put16(FILE *f, sh_u16 v) { fputc(v & 255, f); fputc(v >> 8, f); }

/* n frames of ch channels (16-bit, interleaved) at rate */
static int write_wav_as(const char *path, const sh_s16 *pcm, sh_u32 n, sh_u32 rate, int ch)
{
    sh_u32 i;
    FILE *w = fopen(path, "wb");
    if (!w) return 1;
    fwrite("RIFF", 1, 4, w); put32(w, 36 + n * 2 * ch); fwrite("WAVEfmt ", 1, 8, w);
    put32(w, 16); put16(w, 1); put16(w, (sh_u16)ch); put32(w, rate); put32(w, rate * 2 * ch);
    put16(w, (sh_u16)(2 * ch)); put16(w, 16); fwrite("data", 1, 4, w); put32(w, n * 2 * ch);
    for (i = 0; i < n * (sh_u32)ch; i++) put16(w, (sh_u16)pcm[i]);
    fclose(w);
    return 0;
}

static int write_wav(const char *path, const sh_s16 *pcm, sh_u32 n)
{
    return write_wav_as(path, pcm, n, SH_OPL_RATE, 1);
}

/* --gs ROMDIR GAMEDIR SONG.MID SECONDS OUT.WAV: the GS music as the player plays it (sh_music
 * in GS mode: the SC-55mk2 powered on, the song started, looping), stereo at SH_GS_RATE.
 * SH_FADE=SECS as for FM. */
static int gs(const char *romdir, const char *gamedir, const char *song, double secs, const char *out)
{
    static sh_music m;
    sh_u32 len, n = (sh_u32)(secs * SH_GS_RATE), at = n, done = 0;
    sh_u8 *mid = load(gamedir, song, &len);
    sh_s16 *pcm = (sh_s16 *)calloc((size_t)n * 2 + 2, 2);
    const char *fs = getenv("SH_FADE");
    if (!mid || !pcm) return 1;
    if (sh_music_init_gs(&m, romdir) != SH_OK) { fprintf(stderr, "%s: no SC-55mk2 ROMs\n", romdir); return 1; }
    m.ref_timing = getenv("SH_GS_REFTIMING") != NULL;   /* and the renderer's 12 s power-on */
    sh_music_boot(&m);
    m.booted = 1;
    {                                       /* loops as the song's .M does, if it's there */
        char mname[256];
        sh_u32 mlen;
        sh_u8 *mf;
        int loops = 1;
        snprintf(mname, sizeof mname, "%s", song);
        if (strlen(mname) > 2) mname[strlen(mname) - 2] = 0;   /* SONG.MID -> SONG.M */
        mf = load(gamedir, mname, &mlen);
        if (mf) { loops = sh_pmd_song_loops(mf, mlen); free(mf); }
        fprintf(stderr, "gs: %s loops %d\n", mname, loops);
        sh_music_play_gs(&m, mid, len, loops != 0);
    }
    if (fs && atof(fs) * SH_GS_RATE < n) at = (sh_u32)(atof(fs) * SH_GS_RATE);
    while (done < n) {                      /* in blocks, as the audio output asks */
        sh_u32 k = n - done < 1024 ? n - done : 1024;
        if (done < at && done + k > at) k = at - done;
        if (done == at) sh_music_song(&m, 0);
        sh_music_render(&m, pcm + done * 2, k);
        done += k;
    }
    fprintf(stderr, "gs: %lu frames at %u Hz\n", (unsigned long)n, SH_GS_RATE);
    sh_music_free(&m);
    return write_wav_as(out, pcm, n, SH_GS_RATE, 2);
}

/* --pc98 NAX.COM "OPTIONS" GAMEDIR SONG.O SECONDS OUT.WAV [LOG]: the PC-98 music, the song
 * through NAX (sh_nax) on the YM2203, or the YM2608 with SH_OPNA=1 (its rhythm ROM from the
 * file SH_OPNA_ROM names, if any); stereo at SH_NAX_RATE.  LOG: every write to the chip, a
 * line each: the time in ms, the board port (0-3), the value.  SH_FADE=SECS: the fade. */
static const char *pc98_dir;
static sh_opn *pc98_chip;
static FILE *pc98_log;
static sh_u32 pc98_frames;
static sh_u8 *pc98_files[8];
static int pc98_file(void *ctx, const char *name, const sh_u8 **d, sh_u32 *len)
{
    static int k;
    sh_u8 *b;
    (void)ctx;
    b = load(pc98_dir, name, len);
    if (!b) return SH_ERR_DATA;
    free(pc98_files[k & 7]);                /* kept for a while: NAX reads them in calls */
    pc98_files[k++ & 7] = b;
    *d = b;
    return SH_OK;
}
static void pc98_write(void *ctx, int off, sh_u8 v)
{
    (void)ctx;
    if (pc98_log) fprintf(pc98_log, "%.3f %d %02X\n", pc98_frames * 1000.0 / SH_NAX_RATE, off, v);
    sh_opn_write(pc98_chip, off, v);
}
static sh_u8 pc98_read(void *ctx, int off)
{
    sh_u8 v = sh_opn_read(pc98_chip, off);
    (void)ctx;
    if (pc98_log && getenv("SH_NAX_READS")) fprintf(pc98_log, "%.3f %d -> %02X\n", pc98_frames * 1000.0 / SH_NAX_RATE, off, v);
    return v;
}
static sh_u32 pc98_render(void *ctx, sh_s16 *out, sh_u32 n)
{
    sh_u32 m = sh_opn_render(pc98_chip, out, n);
    (void)ctx;
    pc98_frames += m;
    return m;
}
static int pc98_irq(void *ctx) { (void)ctx; return sh_opn_irq(pc98_chip); }

static int pc98(char **a, int argc)
{
    static sh_nax nx;
    sh_u32 clen, rlen = 0, n = (sh_u32)(atof(a[5]) * SH_NAX_RATE), at = n, done = 0;
    sh_u8 *com = load(NULL, a[1], &clen), *mem = (sh_u8 *)malloc(SH_NAX_MEM), *rom = NULL;
    sh_s16 *pcm = (sh_s16 *)calloc((size_t)n * 2 + 2, 2);
    const char *fs = getenv("SH_FADE"), *rp = getenv("SH_OPNA_ROM");
    int opna = getenv("SH_OPNA") != NULL, r;
    if (!com || !mem || !pcm) return 1;
    if (opna && rp) rom = load(NULL, rp, &rlen);
    pc98_dir = a[3];
    pc98_chip = sh_opn_new(opna ? SH_OPN_2608 : SH_OPN_2203, rom, rlen);
    if (argc > 7) pc98_log = fopen(a[7], "w");
    nx.chip_write = pc98_write; nx.chip_read = pc98_read; nx.chip_render = pc98_render;
    nx.chip_irq = pc98_irq; nx.file = pc98_file; nx.opna = (sh_u8)opna;
    r = sh_nax_init(&nx, mem, com, clen, a[2]);
    fprintf(stderr, "install: %s, %ld steps, unknown DOS fn %02X, bad %d at %04X:%04X, timer vector %02X\n",
            r == SH_OK ? "resident" : "FAILED", nx.steps, nx.unknown, nx.cpu.bad, nx.cpu.s[SH_CS], nx.cpu.ip, nx.vector);
    if (r != SH_OK) return 1;
    sh_nax_play(&nx, a[4]);
    fprintf(stderr, "play %s: bad %d, unknown DOS fn %02X, %ld instructions, %lu frames, at %04X:%04X stop %d\n",
            a[4], nx.cpu.bad, nx.unknown, nx.steps, (unsigned long)nx.call_frames, nx.cpu.s[SH_CS], nx.cpu.ip, nx.cpu.stop);
    if (fs && atof(fs) * SH_NAX_RATE < n) at = (sh_u32)(atof(fs) * SH_NAX_RATE);
    nx.steps = 0;
    while (done < n) {                      /* in blocks, as the audio output asks */
        sh_u32 k = n - done < 1024 ? n - done : 1024;
        if (done < at && done + k > at) k = at - done;
        if (done == at) sh_nax_fade(&nx);
        sh_nax_render(&nx, pcm + done * 2, k);
        done += k;
    }
    fprintf(stderr, "render: %lu frames at %lu Hz, %ld instructions, bad %d\n", (unsigned long)n,
            (unsigned long)SH_NAX_RATE, nx.steps, nx.cpu.bad);
    if (pc98_log) fclose(pc98_log);
    sh_opn_free(pc98_chip);
    return write_wav_as(a[6], pcm, n, SH_NAX_RATE, 2);
}

static int cd(const char *file, sh_u32 rate, double secs, const char *out, int once)
{
    sh_music m;
    sh_u32 len, n, done = 0, at = 0xFFFFFFFFu;
    sh_u8 *d = load(NULL, file, &len);
    sh_s16 *pcm;
    sh_mp3 *probe = d ? sh_mp3_open(d, len) : NULL;
    const char *fs = getenv("SH_FADE");
    if (!probe) { fprintf(stderr, "%s: not MP3\n", file); return 1; }
    if (!rate) rate = sh_mp3_rate(probe);
    sh_mp3_free(probe);
    sh_music_init_cd(&m, rate);
    m.current = -2;
    sh_music_play_cd(&m, d, len, !once);
    free(d);
    n = (sh_u32)(secs * rate);
    pcm = (sh_s16 *)calloc(n ? n * 2 : 2, 2);
    if (!pcm) return 1;
    if (fs) at = (sh_u32)(atof(fs) * rate);
    while (done < n) {
        sh_u32 k = n - done > 1024 ? 1024 : n - done;
        if (done < at && done + k > at) k = at - done;
        if (done == at) sh_music_song(&m, 0);
        sh_music_render(&m, pcm + done * 2, k);
        done += k;
    }
    sh_music_free(&m);
    return write_wav_as(out, pcm, n, rate, 2);
}

/* --replay LOG SECONDS OUT.WAV: the writes of a log (ms reg val, as LOG above, or converted
 * from a DOSBox-X capture) played through the chip, for telling the driver from the chip */
static int replay(const char *log, double secs, const char *out)
{
    sh_opl *opl = sh_opl_new();
    sh_u32 n = (sh_u32)(secs * SH_OPL_RATE), done = 0;
    sh_s16 *pcm = (sh_s16 *)calloc(n ? n : 1, 2);
    FILE *f = fopen(log, "r");
    double t;
    unsigned r, v;
    if (!f || !pcm) return 1;
    while (fscanf(f, "%lf %x %x", &t, &r, &v) == 3) {
        sh_u32 at = (sh_u32)(t * SH_OPL_RATE / 1000.0);
        if (at > n) at = n;
        if (at > done) { sh_opl_render(opl, pcm + done, at - done); done = at; }
        sh_opl_write(opl, (sh_u8)r, (sh_u8)v);
    }
    fclose(f);
    if (done < n) sh_opl_render(opl, pcm + done, n - done);
    return write_wav(out, pcm, n);
}

int main(int argc, char **argv)
{
    sh_pmd *p;
    sh_opl *opl;
    sh_u8 *com, *song, *mem;
    sh_u32 clen, slen, n;
    sh_s16 *pcm;

    int r;
    if (argc == 5 && !strcmp(argv[1], "--replay")) return replay(argv[2], atof(argv[3]), argv[4]);
    if (argc == 7 && !strcmp(argv[1], "--gs")) return gs(argv[2], argv[3], argv[4], atof(argv[5]), argv[6]);
    if ((argc == 8 || argc == 9) && !strcmp(argv[1], "--pc98")) return pc98(argv + 1, argc - 1);
    if ((argc == 6 || argc == 7) && !strcmp(argv[1], "--cd"))
        return cd(argv[2], (sh_u32)strtoul(argv[3], NULL, 0), atof(argv[4]), argv[5], argc == 7 && atoi(argv[6]));
    if (argc != 5 && argc != 6) { fprintf(stderr, "usage: shmusic GAMEDIR SONG.M SECONDS OUT.WAV [LOG]\n"); return 1; }
    if (argc == 6) wlog = fopen(argv[5], "w");
    {                                       /* the copy beside shmusic, else the game's */
        char dir[1024];
        char *s1, *s2;
        FILE *t;
        snprintf(dir, sizeof dir, "%s", argv[0]);
        s1 = strrchr(dir, '\\'); s2 = strrchr(dir, '/');
        if (s2 > s1) s1 = s2;
        if (s1) *s1 = 0; else strcpy(dir, ".");
        snprintf(dir + strlen(dir), sizeof dir - strlen(dir), "/PMDIBM.COM");
        t = fopen(dir, "rb");
        if (t) { fclose(t); com = load(NULL, dir, &clen); }
        else com = load(argv[1], "PMDIBM.COM", &clen);
    }
    song = load(argv[1], argv[2], &slen);
    if (!com || !song) return 1;
    p = (sh_pmd *)calloc(1, sizeof *p);
    mem = (sh_u8 *)malloc(SH_PMD_MEM);
    opl = sh_opl_new();
    p->chip_ctx = opl;
    p->chip_write = count_write;
    p->chip_render = render_cb;
    r = sh_pmd_init(p, mem, com, clen, " /M8 /V1 /E1 /K");
    fprintf(stderr, "install: %s, %ld steps, unknown DOS fn %02X, bad %d at %04X:%04X, timer %u, mask %02X, %ld chip writes\n",
            r == SH_OK ? "resident" : "FAILED", p->steps, p->unknown, p->cpu.bad, p->cpu.s[SH_CS], p->cpu.ip,
            p->pit_reload, p->pic_mask, writes);
    fprintf(stderr, "INT 8 -> %04X:%04X, INT 60h -> %04X:%04X\n", sh_x86_rw(&p->cpu, 0x22), sh_x86_rw(&p->cpu, 0x20),
            sh_x86_rw(&p->cpu, 0x182), sh_x86_rw(&p->cpu, 0x180));
    if (r != SH_OK) return 1;
    writes = 0;
    fprintf(stderr, "song: loops %d\n", sh_pmd_song_loops(song, slen));
    sh_pmd_play(p, song, slen);
    fprintf(stderr, "play: bad %d, timer %u (%.1f Hz), %ld chip writes\n", p->cpu.bad, p->pit_reload,
            (double)SH_PIT_HZ / (p->pit_reload ? p->pit_reload : 65536), writes);
    n = (sh_u32)(atof(argv[3]) * SH_OPL_RATE);
    pcm = (sh_s16 *)malloc(n * 2);
    writes = 0; p->steps = 0;
    {                                       /* SH_FADE=SECS: the games' fade-out (0x40) then */
        const char *fs = getenv("SH_FADE");
        sh_u32 at = fs ? (sh_u32)(atof(fs) * SH_OPL_RATE) : n;
        if (at > n) at = n;
        sh_pmd_render(p, pcm, at);
        if (at < n) { sh_pmd_fade(p, 0x40); sh_pmd_render(p, pcm + at, n - at); }
    }
    fprintf(stderr, "render: %lu samples, %ld chip writes, %ld instructions, bad %d at %04X:%04X, timer %u (%.4f Hz)\n",
            (unsigned long)n, writes, p->steps, p->cpu.bad, p->cpu.s[SH_CS], p->cpu.ip, p->pit_reload,
            (double)SH_PIT_HZ / (p->pit_reload ? p->pit_reload : 65536));
    r = write_wav(argv[4], pcm, n);
    sh_opl_free(opl);
    return r;
}
