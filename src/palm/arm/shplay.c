/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the player, as native ARM code.  This is the desktop player's
 * game loop (src/host/sdl/shimai.c: the title, play, the program's menus, transitions, the
 * clock, saves) and its game folder (src/host/sh_files.c), with the Palm's display and input:
 *
 *   - Memory: one arena from the app (shmem.c).  The block never calls the OS; for the card,
 *     the clock, input, and the display it calls back into the 68k app (ShHostReq).
 *   - The display: the 640x400 game screen at 3/4, 480x300, each output pixel the average of
 *     the area it covers (the developer's choice over sharper ways, 28 November 2026).  Only what changed
 *     is redrawn: the screen is compared with a copy of what was last shown, four lines (three
 *     output lines) at a time.
 *   - Input: the pen is the mouse (moving it with the pen down, choosing as it lifts); the
 *     5-way the arrows (centre = go); one hard button cancels, another held skips (the app
 *     maps them, doc/ports.md).
 *   - Music (shmusic.c): FM, or CD when the saves' shimai.ini says "music=cd" (the desktop's
 *     setting, kept in /SHIMAI/Saves/<game>/), the recordings streamed from the game folder.
 * It plays The Three Sisters' Story from /SHIMAI/3SIS/ on the card; the other two games' parts
 * are carried over from the desktop as they are. */
#include "shplay.h"
#include "shmem.h"
#include "sh_vm.h"
#include "sh_compose.h"
#include "sh_front.h"
#include "sh_gra.h"
#include "shmusic.h"
#include "sh_clean.h"
#include "sh_fix.h"

#if defined(SHARM_DLL)
#define RING_BYTES (SHARM_SOUND_RATE * 2ul)   /* the simulator's ring: a second */
#else
extern shm_arena *shcxx_arena;                /* (shcxx.cpp: operator new's memory) */
long sharmStream(void *user, unsigned long channel, void *buffer, unsigned long frames);
#endif

typedef unsigned long long u64;

#define TIMER_NUM 625000ull           /* the game timer, 1024/10 Hz: tick n at n * 625000 / 64 us */
#define TIMER_DEN 64ull
#define PRESENT_US 40000ull           /* the display is brought up to date at most this often */
#define LAG_US 250000ull              /* the game further behind the clock than this drops the time */
#define SAVE_SIZE 538
#define RESUME_FILE "RESUME.000"      /* in /SHIMAI/Saves/<game>/, beside the DOS saves */
#define MAX_ANIMS 64
#define K_NONE 0
#define K_GO 1
#define K_UP 2
#define K_DOWN 3
#define K_LEFT 4
#define K_RIGHT 5
#define K_BACK 6

typedef struct {
    /* the app */
    const void *emul;
    sh_call68k call68k;
    unsigned long host;
    ShHostReq *req;
    shm_arena mem;
    sh_u8 *strip[SHARM_STRIPS];
    sh_u32 stride;
    u64 autoplay_us;
    int auto_title_end;          /* tests: the title's last entry (END) chosen, not New Game */
    int in_last_done;

    /* the game folder (sh_files) */
    char dir[24];                     /* "3SIS/" */
    int ver;
    const char *id, *title, *program, *first, *frame;
    const sh_u8 *icon_seq;
    int icon_n;
    sh_anim *anims;
    int n_anims;
    sh_u32 data;
    char hero[16], save_prefix[12];

    /* the engine */
    sh_vm vm;
    sh_comp comp;
    sh_front front;
    sh_input in;
    sh_u8 *scr, *bufa, *bufb, *font, *script, *exe, *front_file;
    sh_u32 exe_len, rnd;
    char name[16];
    sh_u8 cdata[100];
    int has_front, front_menus, new_script, first_script;
    sh_s16 state0, pic_entry;
    /* resume: a save (the DOS format) of the last verb menu reached, or of the last save loaded;
       written to RESUME_FILE when the system closes the app, read at the next start */
    sh_u8 resume[SAVE_SIZE];
    int have_resume;

    /* the music (shmusic.c): FM, the game's PMDIBM.COM */
    shmus *mus;
    int mus_on;                       /* the driver is installed and the stream plays */
    sh_u8 *pmd_mem, *song;            /* the driver's memory; the last song's file */
    int song_cur;                     /* the song the program last asked for */
    sh_u8 *ring;                      /* the simulator's ring (sharm_api.h) */
    sh_u32 ring_n;                    /* (tests: samples since the last "music peak" line) */
    int ring_peak;
    /* CD mode (shimai.ini "music=cd"): the decoder (the renderer's) and the recording the game
       streams into its ring from the card */
    shcd *cd;                         /* (allocated the first time CD is chosen, then kept) */
    int cd_on;                        /* CD mode */
    int song_fm;                      /* the song asked for plays in FM (FM mode, or no recording) */
    int mode_req;                     /* the app's menu: 1 FM, 2 CD, taken at the next advance */
    int cd_feed, cd_loops;            /* streaming; the song goes round */
    char cd_path[SH_HOST_STR];        /* the recording, under /SHIMAI/ */
    sh_u32 cd_size, cd_pos, cd_id3;   /* its size, the next byte to read, its ID3v2 tag's end */

    /* the clock: game time and the real one, in microseconds */
    u64 t, lag, last_present;
    u64 known;                        /* the clock as last read (game time: the lag taken off) */
    sh_u32 ticks, tick0, tps;
    int quit, key, clickx, clicky;

    /* the display: what was last shown (the game screen's 400 lines as seen, its palette) */
    sh_u8 *shown;
    sh_u32 shown_pk[16];
    int shown_valid;
    sh_u32 vt[3][256];                /* the scaler's sums by two lines' colours (scale_pal) */
#if defined(SHIMAI_TIMING)
    /* the timing build (tools/palm/timing_build.sh): where the game thread's time goes, in the
       system's ticks (summed: each reading is coarse, the sums are not), logged for each
       transition and every 30 s (tm_log) */
    sh_u32 tm_present, tm_host, tm_card, tm_wait;   /* present() all; its copies to the screen
                                                       (HO_PRESENT); the recording's reads; waits */
    sh_u32 tm_presents, tm_groups, tm_reads;        /* presents; 4-line groups scaled; reads */
    sh_u32 tm_fulls, tm_full;                       /* presents of the whole screen (a palette
                                                       changed: the fades), and their time */
    sh_u32 tm_win;                                  /* the 30 s window's start */
    sh_u32 tm_w[9];                                 /* the counters at its start */
    u64 tm_lag0;                                    /* the lag at its start */
    int tm_songs;                                   /* songs asked for (tm_bench at the 1st, 3rd) */
#endif
} Pl;

/* ---------------------------------------------------------------- small helpers */
static int s_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void s_cpy(char *d, const char *s) { while ((*d++ = *s++) != 0) ; }
static void s_ncpy(char *d, const char *s, int max)     /* at most max - 1, always ended */
{
    int i;
    for (i = 0; i < max - 1 && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}
static void s_cat(char *d, const char *s) { s_cpy(d + s_len(d), s); }
static char up(char c) { return (char)(c >= 'a' && c <= 'z' ? c - 32 : c); }
static int s_eq_ci(const char *a, const char *b)
{
    while (*a && up(*a) == up(*b)) { a++; b++; }
    return up(*a) == up(*b);
}
static int m_eq(const void *a, const void *b, sh_u32 n)
{
    const sh_u8 *x = (const sh_u8 *)a, *y = (const sh_u8 *)b;
    while (n--) if (*x++ != *y++) return 0;
    return 1;
}
static void m_cpy(void *d, const void *s, sh_u32 n)
{
    sh_u8 *x = (sh_u8 *)d;
    const sh_u8 *y = (const sh_u8 *)s;
    while (n--) *x++ = *y++;
}
static void m_set(void *d, int v, sh_u32 n) { sh_u8 *x = (sh_u8 *)d; while (n--) *x++ = (sh_u8)v; }

/* ---------------------------------------------------------------- the app's services */
static ShHostReq *req(Pl *P, unsigned long op)
{
    ShHostReq *r = P->req;
    m_set(r, 0, sizeof *r);
    r->op = op;
    return r;
}

static void host(Pl *P)
{
    unsigned long arg = (unsigned long)P->req;
    arg = (arg >> 24) | ((arg >> 8) & 0xFF00ul) | ((arg << 8) & 0xFF0000ul) | (arg << 24);
    P->call68k(P->emul, P->host, &arg, 4);
}

static void fail(Pl *P, const char *msg)
{
    ShHostReq *r = req(P, HO_ALERT);
    s_ncpy(r->s, msg, SH_HOST_STR);
    host(P);
}

static void log_line(Pl *P, const char *msg)
{
    ShHostReq *r = req(P, HO_LOG);
    s_ncpy(r->s, msg, SH_HOST_STR);
    host(P);
}

static void put_num(char *d, sh_u32 v)
{
    char b[12];
    int n = 0;
    do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    d += s_len(d);
    while (n) *d++ = b[--n];
    *d = 0;
}

#if defined(SHIMAI_TIMING)
/* The system's ticks (HO_CLOCK) */
static sh_u32 clk(Pl *P)
{
    ShHostReq *r = req(P, HO_CLOCK);
    host(P);
    if (!P->tps) { P->tps = r->a[1] ? r->a[1] : 100; P->tick0 = r->a[0]; }
    return r->a[0];
}

static sh_u32 tm_ms(Pl *P, sh_u32 ticks) { return (sh_u32)((u64)ticks * 1000u / P->tps); }

static void tm_add(char *m, const char *label, sh_u32 v) { s_cat(m, label); put_num(m, v); }

static void tm_get(Pl *P, sh_u32 *c)
{
    c[0] = P->tm_present; c[1] = P->tm_host; c[2] = P->tm_card; c[3] = P->tm_wait;
    c[4] = P->tm_presents; c[5] = P->tm_groups; c[6] = P->tm_reads;
    c[7] = P->tm_fulls; c[8] = P->tm_full;
}

/* One line: what the counters did since c0, over real ticks: present (its count, the 4-line
 * groups it scaled), of that the copies to the screen, the recording's reads (their count), the
 * waits, and the rest (the engine, and what the sound thread and the system took). */
static void tm_line(Pl *P, char *m, const sh_u32 *c0, sh_u32 real)
{
    sh_u32 c[9], busy;
    tm_get(P, c);
    busy = (c[0] - c0[0]) + (c[2] - c0[2]) + (c[3] - c0[3]);
    tm_add(m, " real", tm_ms(P, real));             /* (a log line is at most 79 characters) */
    tm_add(m, " pr", tm_ms(P, c[0] - c0[0]));
    tm_add(m, "/", c[4] - c0[4]);
    tm_add(m, "/", c[5] - c0[5]);
    tm_add(m, " cp", tm_ms(P, c[1] - c0[1]));
    tm_add(m, " cd", tm_ms(P, c[2] - c0[2]));
    tm_add(m, "/", c[6] - c0[6]);
    tm_add(m, " w", tm_ms(P, c[3] - c0[3]));
    tm_add(m, " x", tm_ms(P, real > busy ? real - busy : 0));
    log_line(P, m);
}

/* Every 30 s: the window's line */
static void tm_window(Pl *P)
{
    sh_u32 now = clk(P);
    char m[SH_HOST_STR];
    if (!P->tm_win) {
        s_cpy(m, "timing: ms; the clock's ticks a second ");
        put_num(m, P->tps);
        log_line(P, m);
        P->tm_win = now;
        tm_get(P, P->tm_w);
        P->tm_lag0 = P->lag;
        return;
    }
    if (now - P->tm_win < 30 * P->tps) return;
    s_cpy(m, "30s");
    tm_line(P, m, P->tm_w, now - P->tm_win);
    {   /* and the whole-screen presents (count/ms) and the time the game dropped, behind */
        sh_u32 c[9];
        tm_get(P, c);
        s_cpy(m, "30s full ");
        put_num(m, c[7] - P->tm_w[7]);
        tm_add(m, "/", tm_ms(P, c[8] - P->tm_w[8]));
        tm_add(m, " dropped ", (sh_u32)((P->lag - P->tm_lag0) / 1000u));
        log_line(P, m);
    }
    P->tm_win = clk(P);
    tm_get(P, P->tm_w);
    P->tm_lag0 = P->lag;
}
#endif

/* a file under /SHIMAI/: its size, or -1 */
static long f_open(Pl *P, const char *path, int write)
{
    ShHostReq *r = req(P, HO_OPEN);
    s_ncpy(r->s, path, SH_HOST_STR);
    r->a[0] = (unsigned long)write;
    host(P);
    return r->a[0] == 0xFFFFFFFFul ? -1 : (long)r->a[0];
}

static sh_u32 f_read(Pl *P, void *buf, sh_u32 n)
{
    ShHostReq *r = req(P, HO_READ);
    r->a[0] = (unsigned long)buf;
    r->a[1] = n;
    host(P);
    return r->a[0];
}

static sh_u32 f_write(Pl *P, const void *buf, sh_u32 n)
{
    ShHostReq *r = req(P, HO_WRITE);
    r->a[0] = (unsigned long)buf;
    r->a[1] = n;
    host(P);
    return r->a[0];
}

static void f_close(Pl *P) { req(P, HO_CLOSE); host(P); }

/* NAME+EXT in SUB ("GRA/", "OVL/", or "") of the game folder, or beside the program when it
 * isn't in SUB (as sh_files_open; the card's FAT ignores case) */
static long g_open(Pl *P, const char *sub, const char *name, const char *ext)
{
    char path[SH_HOST_STR];
    long n;
    if (s_len(P->dir) + s_len(sub) + s_len(name) + s_len(ext) >= SH_HOST_STR) return -1;
    s_cpy(path, P->dir); s_cat(path, sub); s_cat(path, name); s_cat(path, ext);
    if ((n = f_open(P, path, 0)) >= 0 || !*sub) return n;
    s_cpy(path, P->dir); s_cat(path, name); s_cat(path, ext);
    return f_open(P, path, 0);
}

/* the whole of a file of the game's, in the arena (and a 0 after it), or 0 */
static sh_u8 *g_load(Pl *P, const char *sub, const char *name, const char *ext, sh_u32 *len)
{
    long n = g_open(P, sub, name, ext);
    sh_u8 *d;
    if (n < 0) return 0;
    d = (sh_u8 *)shm_alloc(&P->mem, (sh_u32)n + 1);
    if (d && f_read(P, d, (sh_u32)n) != (sh_u32)n) { shm_free(&P->mem, d); d = 0; }
    f_close(P);
    if (d) { d[n] = 0; *len = (sh_u32)n; }
    return d;
}

static int g_has(Pl *P, const char *name)
{
    if (g_open(P, "", name, "") < 0) return 0;
    f_close(P);
    return 1;
}

/* a file kept with the saves: /SHIMAI/Saves/<game>/<name>; its size or -1 */
static long save_open(Pl *P, const char *name, int write)
{
    char path[SH_HOST_STR];
    s_cpy(path, "Saves/"); s_cat(path, P->id); s_cat(path, "/"); s_cat(path, name);
    return f_open(P, path, write);
}

/* ---------------------------------------------------------------- which game (sh_files.c) */
static const sh_u8 seq_sak[17] = { 0,0,0,0,0,0,0,0,0,0, 1,2,3,4,5,6,7 };
static const sh_u8 seq_sis[18] = { 2,2,3,3,4,4,5,5,0,0,1,1,2,2,6,6,7,7 };

static sh_u32 data_start(const sh_u8 *d, sh_u32 len)
{
    sh_u32 hdr, p;
    if (len < 0x20) return 0;
    hdr = (sh_u32)(d[8] | (d[9] << 8)) * 16;
    p = hdr + (sh_u32)(d[0x16] | (d[0x17] << 8)) * 16 + (sh_u32)(d[0x14] | (d[0x15] << 8));
    if (p + 3 > len || d[p] != 0xBA) return 0;
    return hdr + (sh_u32)(d[p + 1] | (d[p + 2] << 8)) * 16;
}

static void read_program_data(Pl *P, const sh_u8 *d, sh_u32 len, sh_u32 names, sh_u32 save_fmt)
{
    sh_u32 i, p = P->data + names + 16;
    for (i = 0; i < sizeof P->hero - 1 && p + i < len && d[p + i]; i++) P->hero[i] = (char)d[p + i];
    P->hero[i] = 0;
    p = P->data + save_fmt;
    while (p < len && d[p] && d[p] != '\\') p++;
    if (p < len && d[p] == '\\') p++;
    for (i = 0; i < sizeof P->save_prefix - 1 && p + i < len; i++) {
        sh_u8 ch = d[p + i];
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_')) break;
        P->save_prefix[i] = (char)ch;
    }
    P->save_prefix[i] = 0;
}

static int open_game(Pl *P)
{
    sh_u32 sh = 0;
    if (g_has(P, "T_ADV1.EXE")) {
        P->ver = 3; P->id = "Sakura"; P->title = "Season of the Sakura"; P->program = "T_ADV1.EXE";
        P->first = "CS101"; P->frame = "FREFRE"; P->icon_seq = seq_sak; P->icon_n = 17;
    } else if (g_has(P, "J_ADV1.EXE")) {
        P->ver = 2; P->id = "3SIS"; P->title = "The Three Sisters' Story 1.1"; P->program = "J_ADV1.EXE";
        P->first = "SK_101"; P->frame = "FLERIN"; P->icon_seq = seq_sis; P->icon_n = 18;
    } else if (g_has(P, "MEI.EXE")) {
        P->ver = 2; P->id = "Runaway"; P->title = "Runaway City"; P->program = "MEI.EXE";
        P->first = "OP_01"; P->frame = "MEIF"; P->icon_seq = seq_sak; P->icon_n = 17;
    } else
        return SH_ERR_DATA;
    P->exe = g_load(P, "", P->program, "", &P->exe_len);
    if (!P->exe) return SH_ERR_SPACE;
    P->data = data_start(P->exe, P->exe_len);
    if (!P->data) P->data = P->ver == 3 ? 0x18760 : P->id[0] == '3' ? 0x17710 : 0x178F0;
    if (P->id[0] == '3' && P->data + 0x2A9 + 12 <= P->exe_len && m_eq(P->exe + P->data + 0x2A9, "Presented by", 12)) {
        sh = 290;
        P->id = "3SIS-1.0";
        P->title = "The Three Sisters' Story 1.0";
    }
    if (P->ver == 3) read_program_data(P, P->exe, P->exe_len, 0x536, 0x511);
    else if (P->id[0] == '3') read_program_data(P, P->exe, P->exe_len, 0x49A + sh, 0x475 + sh);
    else read_program_data(P, P->exe, P->exe_len, 0x45C, 0x437);
    if (P->ver == 2) {
        sh_u32 ofs = 0;
        P->anims = (sh_anim *)shm_calloc(&P->mem, MAX_ANIMS * sizeof(sh_anim));
        if (!P->anims) return SH_ERR_SPACE;
        while (P->n_anims < MAX_ANIMS && sh_anim_scan(P->exe, P->exe_len, &ofs, &P->anims[P->n_anims]) == SH_OK) {
            P->n_anims++;
            ofs += SH_ANIM_REC_SIZE;
        }
    }
    return SH_OK;
}

/* the compositor's pictures and animation records */
static int h_load_pic(void *ctx, const char *name, sh_image *img)
{
    Pl *P = (Pl *)ctx;
    sh_u32 len, wl;
    sh_u8 *d = g_load(P, "GRA/", name, ".GRA", &len), *work;
    sh_gra_info info;
    int i, k;
    if (!d) return SH_ERR_DATA;
    if (sh_gra_info_read(d, len, &info) != SH_OK) { shm_free(&P->mem, d); return SH_ERR_DATA; }
    wl = sh_gra_work_size(&info);
    work = (sh_u8 *)shm_alloc(&P->mem, wl);
    if (!work) { shm_free(&P->mem, d); return SH_ERR_SPACE; }
    i = sh_gra_decode(d, len, &info, work, wl);        /* SH_ERR_SHORT: shown as far as it goes */
    shm_free(&P->mem, d);
    if (i != SH_OK && i != SH_ERR_SHORT) { shm_free(&P->mem, work); return SH_ERR_DATA; }
    img->w = info.width; img->h = info.height;
    img->pix = (sh_u8 *)shm_alloc(&P->mem, (sh_u32)info.width * info.height);
    if (img->pix) m_cpy(img->pix, work + 2 * info.width, (sh_u32)info.width * info.height);
    for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) img->pal[i][k] = (sh_u8)(info.palette[i][k] >> 4);
    shm_free(&P->mem, work);
    return img->pix ? SH_OK : SH_ERR_SPACE;
}

static void h_free_pic(void *ctx, sh_image *img)
{
    Pl *P = (Pl *)ctx;
    shm_free(&P->mem, img->pix);
    img->pix = 0;
}

static int h_anim_rec(void *ctx, const char *name, sh_anim *out)
{
    Pl *P = (Pl *)ctx;
    int i;
    if (P->ver == 3) {
        sh_u32 len;
        sh_u8 *d = g_load(P, "GRA/", name, ".GRA", &len);
        sh_gra_info info;
        int r = SH_ERR_DATA;
        if (!d) return SH_ERR_DATA;
        if (sh_gra_info_read(d, len, &info) == SH_OK && sh_gra_anim_count(d, &info) > 0)
            r = sh_gra_anim_get(d, &info, 0, out);
        shm_free(&P->mem, d);
        return r;
    }
    for (i = 0; i < P->n_anims; i++)
        if (s_eq_ci(P->anims[i].name, name)) {
            if (g_open(P, "GRA/", name, ".GRA") < 0) return SH_ERR_DATA;   /* the program stops at a missing picture */
            f_close(P);
            *out = P->anims[i];
            return SH_OK;
        }
    return SH_ERR_DATA;
}

/* ---------------------------------------------------------------- the display
 * Four source pixels make three, each way, by the area each output pixel covers (weights
 * 3+1, 2+2, 1+3).  A colour is three 10-bit lanes of one word (red 20-29, green 10-19, blue
 * 0-9), each the VGA DAC's 6-bit value (4 x the palette's 4 bits, as the desktop shows it),
 * so a weighted sum of 16 (at most 960, 968 rounded) never carries into the next lane.
 *
 * Made quicker 4 December 2026 (the TX: 22 ms a whole screen, 45 with FM music; a palette fade
 * redraws it all at each step):
 *   - the two lines' pixels at once: for each of the three line pairs, a table of 256 sums by
 *     the pair's two colours (vt, made again only when the palette changes), indexed by both
 *     lines' four pixels a word at a time;
 *   - the sum turned into big-endian RGB565 (the app's 68k bitmaps) by shifts and masks
 *     (px565) instead of three table lookups.  The same pixels as before: a lane's 6-bit v is
 *     (sum + 8) >> 4, and the old tables' red/blue (v8 >> 3, v8 = v << 2 | v >> 4) is v >> 1,
 *     their green (v8 >> 2) v itself. */
#define SCALE_ROUND 0x00802008ul         /* 8 in each lane: (sum + 8) >> 4 */

/* a rounded sum -> RGB565, its two bytes swapped (big-endian in the ARM's little-endian
 * memory): red (bits 25-29) to 3-7, green's top 3 (17-19) to 0-2, its low 3 (14-16) to 13-15,
 * blue (5-9) to 8-12 */
#define px565(t) ((sh_u16)((((t) >> 1) & 0xE000u) | (((t) << 3) & 0x1F00u) \
                           | (((t) >> 22) & 0xF8u) | (((t) >> 17) & 7u)))

/* vt[k][a << 4 | b]: the line pair k's (weights 3+1, 2+2, 1+3) sum for colours a (upper) and b */
static void scale_pal(Pl *P, const sh_u32 *pk)
{
    static const sh_u8 wa[3] = { 3, 2, 1 }, wb[3] = { 1, 2, 3 };
    int k, a, b;
    for (k = 0; k < 3; k++)
        for (a = 0; a < 16; a++)
            for (b = 0; b < 16; b++)
                P->vt[k][a << 4 | b] = pk[a] * wa[k] + pk[b] * wb[k];
}

static sh_u16 *out_line(Pl *P, int y)
{
    return (sh_u16 *)(P->strip[y / SHARM_STRIP_H] + (sh_u32)(y % SHARM_STRIP_H) * P->stride);
}

/* output lines 3g .. 3g+2 from the shown copy's lines 4g .. 4g+3 (vt made for the palette) */
static void scale_group(Pl *P, int g)
{
    int k, x;
    for (k = 0; k < 3; k++) {
        const sh_u32 *ra = (const sh_u32 *)(P->shown + (sh_u32)(g * 4 + k) * SH_SCR_W);
        const sh_u32 *rb = ra + SH_SCR_W / 4;
        const sh_u32 *vt = P->vt[k];
        sh_u16 *o = out_line(P, g * 3 + k);
        for (x = 0; x < SH_SCR_W / 4; x++) {
            sh_u32 i = ((ra[x] & 0x0F0F0F0Ful) << 4) | (rb[x] & 0x0F0F0F0Ful);
            sh_u32 c0 = vt[i & 255], c1 = vt[(i >> 8) & 255], c2 = vt[(i >> 16) & 255], c3 = vt[i >> 24];
            sh_u32 t0 = c0 * 3 + c1 + SCALE_ROUND, t1 = (c1 + c2) * 2 + SCALE_ROUND;
            sh_u32 t2 = c2 + c3 * 3 + SCALE_ROUND;
            o[0] = px565(t0);
            o[1] = px565(t1);
            o[2] = px565(t2);
            o += 3;
        }
    }
}

static void present_lines(Pl *P, int g0, int g1)        /* groups g0 .. g1 - 1 */
{
    ShHostReq *r;
#if defined(SHIMAI_TIMING)
    sh_u32 t0 = clk(P);
#endif
    r = req(P, HO_PRESENT);
    r->a[0] = (unsigned long)(g0 * 3);
    r->a[1] = (unsigned long)((g1 - g0) * 3);
    host(P);
#if defined(SHIMAI_TIMING)
    P->tm_host += clk(P) - t0;
#endif
}

/* The game screen as the display shows it (its line y is the screen's y + shake, the display
 * start moved down), compared with what was last shown; what changed is scaled and copied. */
static void present(Pl *P)
{
    sh_u32 pk[16];
    int i, g, all, run = -1;
#if defined(SHIMAI_TIMING)
    sh_u32 t0 = clk(P);
#endif
    for (i = 0; i < 16; i++) {
        sh_u32 r = P->comp.pal[i][0] * 4u, gr = P->comp.pal[i][1] * 4u, b = P->comp.pal[i][2] * 4u;
        if (P->comp.white) r = gr = b = 60;
        pk[i] = (r << 20) | (gr << 10) | b;
    }
    all = !P->shown_valid || !m_eq(pk, P->shown_pk, sizeof pk);
    if (all) scale_pal(P, pk);
    for (g = 0; g < SH_SCR_H / 4; g++) {
        int changed = all;
        for (i = 0; i < 4; i++) {
            int sy = g * 4 + i + P->comp.shake;
            sh_u8 *d = P->shown + (sh_u32)(g * 4 + i) * SH_SCR_W;
            if (sy < SH_SCR_HX) {
                const sh_u32 *s = (const sh_u32 *)(P->scr + (sh_u32)sy * SH_SCR_W);
                sh_u32 *w = (sh_u32 *)d;
                int x;
                for (x = 0; x < SH_SCR_W / 4; x++)
                    if (w[x] != s[x]) { w[x] = s[x]; changed = 1; }
            } else {
                int x;
                for (x = 0; x < SH_SCR_W; x++) if (d[x]) { d[x] = 0; changed = 1; }
            }
        }
        if (changed) {
            scale_group(P, g);
#if defined(SHIMAI_TIMING)
            P->tm_groups++;
#endif
            if (run < 0) run = g;
        } else if (run >= 0) {
            present_lines(P, run, g);
            run = -1;
        }
    }
    if (run >= 0) present_lines(P, run, SH_SCR_H / 4);
    m_cpy(P->shown_pk, pk, sizeof pk);
    P->shown_valid = 1;
#if defined(SHIMAI_TIMING)
    {
        sh_u32 d = clk(P) - t0;
        P->tm_present += d;
        P->tm_presents++;
        if (all) { P->tm_fulls++; P->tm_full += d; }
    }
#endif
}

#if defined(SHIMAI_TIMING)
/* The scaler as it was before 4 December 2026 (three 1024-entry tables, pa/pb by bytes), for the
 * benchmark's comparison; tab: 3 x 1024 entries */
static void scale_group_old(Pl *P, int g, const sh_u32 *pk, const sh_u16 *tab)
{
    sh_u32 pa[16], pb[16];
    const sh_u16 *tr = tab, *tg = tab + 1024, *tb = tab + 2048;
    int k, i, x;
    for (k = 0; k < 3; k++) {
        const sh_u8 *ra = P->shown + (sh_u32)(g * 4 + k) * SH_SCR_W, *rb = ra + SH_SCR_W;
        sh_u32 wa = (sh_u32)(3 - k), wb = (sh_u32)(1 + k);
        sh_u16 *o = out_line(P, g * 3 + k);
        if (k == 1) { wa = 2; wb = 2; }
        for (i = 0; i < 16; i++) { pa[i] = pk[i] * wa; pb[i] = pk[i] * wb; }
        for (x = 0; x < SH_SCR_W; x += 4) {
            sh_u32 c0 = pa[ra[x] & 15] + pb[rb[x] & 15];
            sh_u32 c1 = pa[ra[x + 1] & 15] + pb[rb[x + 1] & 15];
            sh_u32 c2 = pa[ra[x + 2] & 15] + pb[rb[x + 2] & 15];
            sh_u32 c3 = pa[ra[x + 3] & 15] + pb[rb[x + 3] & 15];
            sh_u32 o0 = c0 * 3 + c1, o1 = (c1 + c2) * 2, o2 = c2 + c3 * 3;
            o[0] = (sh_u16)(tr[o0 >> 20] | tg[(o0 >> 10) & 1023] | tb[o0 & 1023]);
            o[1] = (sh_u16)(tr[o1 >> 20] | tg[(o1 >> 10) & 1023] | tb[o1 & 1023]);
            o[2] = (sh_u16)(tr[o2 >> 20] | tg[(o2 >> 10) & 1023] | tb[o2 & 1023]);
            o += 3;
        }
    }
}

static sh_u16 tm_swap16(sh_u16 v) { return (sh_u16)((v >> 8) | (v << 8)); }

/* ms a frame of n full-screen scales: the old way (tab) or the new (tab 0) */
static sh_u32 tm_scales(Pl *P, const sh_u32 *pk, int n, const sh_u16 *tab)
{
    sh_u32 t0 = clk(P);
    int i, g;
    for (i = 0; i < n; i++) {
        if (!tab) scale_pal(P, pk);                     /* (as a fade's step does) */
        for (g = 0; g < SH_SCR_H / 4; g++) {
            if (tab) scale_group_old(P, g, pk, tab);
            else scale_group(P, g);
        }
    }
    return tm_ms(P, clk(P) - t0) / (sh_u32)n;
}

/* The benchmark (the timing build, at the 1st and 3rd songs, with the music playing): a whole
 * screen's redraw in ms a frame.  old: the scaler before 4 December 2026; sc: as present() scales
 * now, into the app's bitmaps; buf: the same into a buffer of the arena (all the lines into one
 * strip's room); cp: the copies to the screen (HO_PRESENT).  Also whether the two scalers give
 * the same pixels ("same" / "DIFFER").  The screen shows rubbish meanwhile. */
static void tm_bench(Pl *P)
{
    sh_u32 pk[16], old = 0, sc, buf = 0, cp, t0;
    sh_u8 *keep[SHARM_STRIPS], *b;
    sh_u16 *tab, *a1;
    sh_u32 keep_stride = P->stride;
    char m[SH_HOST_STR];
    int i, x, y, same = -1;
    const int n = 8;
    for (i = 0; i < 16; i++) pk[i] = ((sh_u32)(i * 4) << 20) | ((sh_u32)(60 - i * 4) << 10) | (sh_u32)(i * 2);
    for (y = 0; y < SH_SCR_H; y++)                       /* a dithered picture */
        for (x = 0; x < SH_SCR_W; x++) P->shown[(sh_u32)y * SH_SCR_W + x] = (sh_u8)((x * 7 + y * 13 + (x ^ y)) & 15);
    for (i = 0; i < SHARM_STRIPS; i++) keep[i] = P->strip[i];
    tab = (sh_u16 *)shm_alloc(&P->mem, 3 * 1024 * sizeof(sh_u16));
    a1 = (sh_u16 *)shm_alloc(&P->mem, (sh_u32)SHARM_OUT_W * 2);
    if (tab) {
        for (i = 0; i < 1024; i++) {
            int v = (i + 8) >> 4, v8;
            if (v > 63) v = 63;
            v8 = (v << 2) | (v >> 4);
            tab[i] = tm_swap16((sh_u16)((v8 >> 3) << 11));
            tab[1024 + i] = tm_swap16((sh_u16)((v8 >> 2) << 5));
            tab[2048 + i] = tm_swap16((sh_u16)(v8 >> 3));
        }
        old = tm_scales(P, pk, n, tab);
        if (a1) {                                       /* the same pixels? (every 7th line) */
            same = 1;
            for (y = 0; y < SHARM_OUT_H && same; y += 7) {
                int g = y / 3;
                scale_group_old(P, g, pk, tab);
                m_cpy(a1, out_line(P, y), (sh_u32)SHARM_OUT_W * 2);
                scale_pal(P, pk);
                scale_group(P, g);
                if (!m_eq(a1, out_line(P, y), (sh_u32)SHARM_OUT_W * 2)) same = 0;
            }
        }
    }
    sc = tm_scales(P, pk, n, 0);
    t0 = clk(P);
    for (i = 0; i < n; i++) present_lines(P, 0, SH_SCR_H / 4);
    cp = tm_ms(P, clk(P) - t0) / (sh_u32)n;
    b = (sh_u8 *)shm_alloc(&P->mem, (sh_u32)SHARM_STRIP_H * SHARM_OUT_W * 2);
    if (b) {
        for (i = 0; i < SHARM_STRIPS; i++) P->strip[i] = b;
        P->stride = SHARM_OUT_W * 2;
        buf = tm_scales(P, pk, n, 0);
        shm_free(&P->mem, b);
    }
    shm_free(&P->mem, tab);
    shm_free(&P->mem, a1);
    for (i = 0; i < SHARM_STRIPS; i++) P->strip[i] = keep[i];
    P->stride = keep_stride;
    P->shown_valid = 0;                                   /* (all of it again at the next present) */
    s_cpy(m, "bench old ");
    put_num(m, old);
    tm_add(m, " sc ", sc);
    tm_add(m, " buf ", buf);
    tm_add(m, " cp ", cp);
    s_cat(m, same < 0 ? " (not compared)" : same ? " same" : " DIFFER");
    log_line(P, m);
}
#endif

/* ---------------------------------------------------------------- the simulator's sound
 * No native stream callbacks there: the game renders the music into the ring at each pump,
 * and the app's 68k callback plays it from there (gaps when the game is busy for long: only
 * the handheld's sound counts). */
#if defined(SHARM_DLL)
static void ring_fill(Pl *P)
{
    volatile sh_u32 *h = (volatile sh_u32 *)P->ring;
    sh_u8 *data = P->ring + SHARM_RING_DATA;
    sh_u32 r = h[0], w = h[1];
    sh_u32 used = w >= r ? w - r : RING_BYTES - r + w;
    sh_u32 room = RING_BYTES - 2 - used;
    if (!P->mus_on || room < 4096) return;
    while (room >= 2) {
        sh_u32 n = RING_BYTES - w;
        if (n > room) n = room;
        n &= ~1ul;
        if (!n) break;
        shmus_render(P->mus, (sh_s16 *)(data + w), n / 2);
        {   /* tests: the loudest sample every 10 s in the log, to see that music plays */
            const sh_s16 *s = (const sh_s16 *)(data + w);
            sh_u32 k;
            for (k = 0; k < n / 2; k++) {
                int v = s[k] < 0 ? -s[k] : s[k];
                if (v > P->ring_peak) P->ring_peak = v;
            }
            P->ring_n += n / 2;
            if (P->ring_n >= 10 * SHARM_SOUND_RATE) {
                char msg[40];
                s_cpy(msg, "music peak ");
                put_num(msg, (sh_u32)P->ring_peak);
                log_line(P, msg);
                P->ring_n = 0;
                P->ring_peak = 0;
            }
        }
        w += n;
        if (w == RING_BYTES) w = 0;
        room -= n;
    }
    h[1] = w;
}
#endif

/* ---------------------------------------------------------------- CD mode's streaming
 * The music's own file (HO_MREAD): n bytes at off into buf; the bytes read, and *size the
 * file's size (or 0xFFFFFFFF: none).  path "" closes it. */
static sh_u32 m_read(Pl *P, const char *path, void *buf, sh_u32 n, sh_u32 off, sh_u32 *size)
{
    ShHostReq *r = req(P, HO_MREAD);
    s_ncpy(r->s, path, SH_HOST_STR);
    r->a[0] = (unsigned long)buf;
    r->a[1] = n;
    r->a[2] = off;
    host(P);
    if (size) *size = r->a[1];
    return r->a[0];
}

#define CD_PIECE 16384ul              /* read at a time: half a second of a 256 kbit/s song */

/* At each pump: the recording on into the decoder's ring while there's room for a piece (and
 * only once the renderer has taken the song's command: shcd_start).  At the file's end the pass
 * is marked, and a song that goes round starts again after its tag. */
static void cd_feed(Pl *P)
{
    int pieces;
    if (!P->cd_feed || shmus_busy(P->mus)) return;
    for (pieces = 0; pieces < 2 && P->cd_feed; pieces++) {
        sh_u32 k, want = P->cd_size - P->cd_pos, got;
        sh_u8 *at;
        if (!want) {                                    /* the pass is all in */
            if (!shcd_end(P->cd, !P->cd_loops)) return; /* (no room to say so yet) */
            if (P->cd_loops) P->cd_pos = P->cd_id3;
            else P->cd_feed = 0;
            continue;
        }
        if (shcd_room(P->cd) < (want < CD_PIECE ? want : CD_PIECE)) return;
        at = shcd_space(P->cd, &k);
        if (k > want) k = want;
        if (k > CD_PIECE) k = CD_PIECE;
#if defined(SHIMAI_TIMING)
        {
            sh_u32 t0 = clk(P);
            got = m_read(P, P->cd_path, at, k, P->cd_pos, 0);
            P->tm_card += clk(P) - t0;
            P->tm_reads++;
        }
#else
        got = m_read(P, P->cd_path, at, k, P->cd_pos, 0);
#endif
        if (!got) {                                     /* the card failed: stop feeding */
            log_line(P, "music: the recording couldn't be read");
            P->cd_feed = 0;
            shcd_end(P->cd, 1);
            return;
        }
        shcd_wrote(P->cd, got);
        P->cd_pos += got;
    }
}

/* ---------------------------------------------------------------- input and the clock */
static void pump(Pl *P, sh_u32 wait_ms)
{
    ShHostReq *r;
    sh_u32 f;
    if (P->cd) cd_feed(P);
#if defined(SHARM_DLL)
    if (P->ring) ring_fill(P);
#endif
    r = req(P, HO_PUMP);
    r->a[0] = wait_ms;
    host(P);
    f = r->a[0];
    if (f & HI_QUIT) P->quit = 1;
    if (f & HI_MOVED) { P->in.moved = 1; P->in.x = (sh_s16)r->a[1]; P->in.y = (sh_s16)r->a[2]; }
    if (f & HI_GO) { P->key = K_GO; P->in.go = 1; P->clickx = (int)(sh_s16)r->a[1]; P->clicky = (int)(sh_s16)r->a[2]; }
    if (f & HI_CANCEL) { P->key = K_BACK; P->in.cancel = 1; }
    if (f & HI_UP) { P->key = K_UP; P->in.up = 1; }
    if (f & HI_DOWN) { P->key = K_DOWN; P->in.down = 1; }
    if (f & HI_FIRST) { P->key = K_LEFT; P->in.first = 1; }
    if (f & HI_LAST) { P->key = K_RIGHT; P->in.last = 1; }
    P->in.skip = (f & HI_SKIP) != 0;
    if (f & HI_MUSIC_FM) P->mode_req = 1;
    if (f & HI_MUSIC_CD) P->mode_req = 2;
}

static u64 real_now(Pl *P)
{
    ShHostReq *r = req(P, HO_CLOCK);
    host(P);
    if (!P->tps) { P->tps = r->a[1] ? r->a[1] : 100; P->tick0 = r->a[0]; }
    return (u64)(sh_u32)(r->a[0] - P->tick0) * 1000000ull / P->tps;
}

static u64 tick_time(sh_u32 n) { return (u64)n * TIMER_NUM / TIMER_DEN; }

/* ---------------------------------------------------------------- the music
 * The mode kept with the saves, as the desktop keeps it (/SHIMAI/Saves/<game>/shimai.ini, a
 * line "music=cd"): 1 for CD; 2 for "music=off", no music at all (the Palm's own, not in the
 * menu: for timing the game without it).  Anything else (or no file) is FM: the Palm has no GS
 * or PC-98. */
static int want_mode(Pl *P)
{
    char t[128];
    long n = save_open(P, "shimai.ini", 0);
    int i, k;
    if (n < 0) return 0;
    if (n > (long)sizeof t - 1) n = sizeof t - 1;
    k = (int)f_read(P, t, (sh_u32)n);
    f_close(P);
    t[k] = 0;
    for (i = 0; i + 8 <= k; i++)
        if ((i == 0 || t[i - 1] == '\n') && up(t[i]) == 'M' && up(t[i + 1]) == 'U' && up(t[i + 2]) == 'S'
            && up(t[i + 3]) == 'I' && up(t[i + 4]) == 'C' && t[i + 5] == '=') {
            if (up(t[i + 6]) == 'C' && up(t[i + 7]) == 'D') return 1;
            if (i + 9 <= k && up(t[i + 6]) == 'O' && up(t[i + 7]) == 'F' && up(t[i + 8]) == 'F') return 2;
        }
    return 0;
}

/* The mode kept for the next start (the menu's choice) */
static void save_mode(Pl *P)
{
    const char *t = P->cd_on ? "music=cd\r\n" : "music=fm\r\n";
    if (save_open(P, "shimai.ini", 1) < 0) return;
    f_write(P, t, (sh_u32)s_len(t));
    f_close(P);
}

/* The app's bar: the music's mode */
static void bar(Pl *P)
{
    ShHostReq *r = req(P, HO_BAR);
    r->a[0] = !P->mus_on ? SHARM_MUSIC_NONE : P->cd_on ? SHARM_MUSIC_CD : SHARM_MUSIC_FM;
    host(P);
}

/* CD mode's decoder and its buffers (~180 KB), handed to the renderer; FM stays for the songs
 * with no recording.  0 without the memory (FM, then).  idle: before the stream starts (the FM
 * chip left idle; once it plays, only the renderer changes what it plays). */
static int cd_start(Pl *P, int idle)
{
    shcd *cd = (shcd *)shm_calloc(&P->mem, sizeof(shcd));
    sh_u8 *ring = (sh_u8 *)shm_alloc(&P->mem, SHCD_RING);
    unsigned char *md = (unsigned char *)shm_alloc(&P->mem, MAD_BUFFER_MDLEN);
    mad_fixed_t *ov = (mad_fixed_t *)shm_alloc(&P->mem, 2 * 32 * 18 * sizeof(mad_fixed_t));
    if (!cd || !ring || !md || !ov) {
        shm_free(&P->mem, cd); shm_free(&P->mem, ring); shm_free(&P->mem, md); shm_free(&P->mem, ov);
        log_line(P, "music: no memory for CD, FM instead");
        return 0;
    }
    shcd_init(cd, ring, md, ov);
    P->cd = cd;
    P->mus->cd = cd;
    if (idle) P->mus->playing = SHMUS_OFF;   /* (the FM chip not rendered until a song needs it) */
    return 1;
}

/* CD: the recording of a song of the program's table, as the Memorial Collection names them
 * (the desktop's cd_file): SK_nn.M -> Sosnn.mp3, SS_nn.M -> Sisnn.mp3, MT_nn.M -> Runnn.mp3.
 * 0 for a song with none (3SIS's START1.M and START2.M). */
static int cd_file(Pl *P, const char *song, char *out)
{
    static const char *const from[3] = { "SK_", "SS_", "MT_" };
    static const char *const to[3] = { "Sos", "Sis", "Run" };
    int i;
    for (i = 0; i < 3; i++)
        if (up(song[0]) == from[i][0] && up(song[1]) == from[i][1] && song[2] == '_'
            && song[3] >= '0' && song[3] <= '9' && song[4] >= '0' && song[4] <= '9' && song[5] == '.') {
            char nm[12];
            s_cpy(nm, to[i]);
            nm[3] = song[3]; nm[4] = song[4]; nm[5] = 0;
            s_cat(nm, ".mp3");
            if (s_len(P->dir) + s_len(nm) >= SH_HOST_STR) return 0;
            s_cpy(out, P->dir); s_cat(out, nm);
            return 1;
        }
    return 0;
}

/* The driver installed as the games' batch files start it (the game folder's own PMDIBM.COM:
 * without it the game is silent, as the DOS programs are), then the app's stream opened.  The
 * install times a delay loop: about 23 million instructions, once. */
static void music_start(Pl *P)
{
    sh_u32 len = 0;
    int mode = want_mode(P);
    sh_u8 *com;
    ShHostReq *r;
    if (mode == 2) { log_line(P, "music: off (shimai.ini)"); return; }
    com = g_load(P, "", "PMDIBM.COM", "", &len);
    if (!com) { log_line(P, "music: no PMDIBM.COM, silent"); return; }
#if !defined(SHARM_DLL)
    shcxx_arena = &P->mem;
#endif
    P->mus = (shmus *)shm_calloc(&P->mem, sizeof(shmus));
    P->pmd_mem = (sh_u8 *)shm_alloc(&P->mem, SH_PMD_MEM);
    if (!P->mus || !P->pmd_mem || shmus_init(P->mus, P->pmd_mem, com, len) != SH_OK) {
        log_line(P, "music: the driver didn't start, silent");
        shm_free(&P->mem, com);
        return;
    }
    shm_free(&P->mem, com);                             /* (copied into the driver's memory) */
    if (mode == 1) P->cd_on = cd_start(P, 1);           /* (before the stream: no renderer yet) */
    r = req(P, HO_SOUND_START);
#if defined(SHARM_DLL)
    P->ring = (sh_u8 *)shm_calloc(&P->mem, SHARM_RING_DATA + RING_BYTES);
    if (!P->ring) { log_line(P, "music: no memory for the ring, silent"); return; }
    r->a[2] = (unsigned long)P->ring;
    r->a[3] = RING_BYTES;
#else
    r->a[0] = (unsigned long)sharmStream;
    r->a[1] = (unsigned long)P->mus;
#endif
    host(P);
    if (r->a[0]) {
        char msg[SH_HOST_STR];
        s_cpy(msg, "music: the Sound Manager refused the stream, error ");
        put_num(msg, r->a[0]);
        log_line(P, msg);
        return;
    }
    P->mus_on = 1;
    log_line(P, P->cd_on ? "music: CD" : "music: FM");
}

static void music_end(Pl *P)
{
    if (P->mus_on) { req(P, HO_SOUND_STOP); host(P); }
    P->mus_on = 0;
    if (P->mus) shmus_free(P->mus);
    if (P->cd) m_read(P, "", 0, 0, 0, 0);              /* (the recording closed) */
    P->cd_feed = 0;
}

/* A command for the renderer, once it has taken the last (on the handheld it takes one each
 * buffer, ~46 ms; the simulator's game renders itself).  Dropped if it never does (1 s). */
static int music_send(Pl *P, int cmd, int arg, sh_u8 *song, sh_u32 len)
{
    int tries;
    for (tries = 0; shmus_busy(P->mus) && tries < 100; tries++) {
#if defined(SHARM_DLL)
        shmus_render(P->mus, (sh_s16 *)0, 0);
#else
        pump(P, 10);
#endif
    }
    if (shmus_busy(P->mus)) { log_line(P, "music: the stream stopped taking commands"); return 0; }
    shm_free(&P->mem, P->song);                         /* (taken: the driver has its copy) */
    P->song = song;
    shmus_send(P->mus, cmd, arg, song, len);
    return 1;
}

/* The programs' song call (sh_music_song and the desktop's music_song): 0, 0xFF, or -1 fade
 * out (speed 0x40), SH_SONG_STOP stops at once, the song already asked for goes on, another
 * is loaded (its .M file in the game's folder) and played. */
static void music_song(Pl *P, int n)
{
    char name[20];
    sh_u32 len = 0;
    sh_u8 *d;
    if (!P->mus_on) return;
    if (n == SH_SONG_STOP || n == 0 || n == 0xFF || n == -1) P->cd_feed = 0;
    if (n == SH_SONG_STOP) { music_send(P, SHMUS_STOP, 0, 0, 0); return; }
    if (n == 0 || n == 0xFF || n == -1) { music_send(P, SHMUS_FADE, 0x40, 0, 0); P->song_cur = n; return; }
    if (n == P->song_cur) return;
    P->song_cur = n;
    if (!P->has_front || !sh_front_song_file(&P->front, n, name, 15)) return;
    d = g_load(P, "", name, "", &len);
    if (P->cd_on) {                                     /* CD: the recording, if there is one */
        char path[SH_HOST_STR];
        sh_u8 head[10];
        sh_u32 size = 0xFFFFFFFFul;
        if (cd_file(P, name, path) && m_read(P, path, head, 10, 0, &size) == 10 && size != 0xFFFFFFFFul) {
            P->cd_feed = 0;                             /* (the last song's bytes no more) */
            if (!music_send(P, SHMUS_CD, 0, 0, 0)) { shm_free(&P->mem, d); return; }
            P->cd_loops = d ? sh_pmd_song_loops(d, len) != 0 : 1;   /* repeated as the FM song is */
            shm_free(&P->mem, d);
            s_cpy(P->cd_path, path);
            P->cd_size = size;
            P->cd_id3 = shcd_id3_len(head);
            if (P->cd_id3 > size) P->cd_id3 = size;
            P->cd_pos = P->cd_id3;
            P->cd_feed = 1;                             /* (from the next pump, once it's taken) */
            P->song_fm = 0;
            {
                char msg[SH_HOST_STR];
                s_cpy(msg, "song ");
                s_cat(msg, path + s_len(P->dir));
                s_cat(msg, P->cd_loops ? " (CD)" : " (CD, once)");
                log_line(P, msg);
            }
            return;
        }
        P->cd_feed = 0;                                 /* none: the FM song instead */
    }
    if (d && !music_send(P, SHMUS_PLAY, 0, d, len)) { shm_free(&P->mem, d); return; }
    if (d) {
        P->song_fm = 1;
        char msg[SH_HOST_STR];
        s_cpy(msg, "song ");
        s_cat(msg, name);
        s_cat(msg, " (FM)");
        log_line(P, msg);
    }
}

/* The app's menu chose a mode (cd: 1 CD, 0 FM), kept for the next start too.  The song playing
 * starts again in the new mode, unless it would be played the same way: a song with no
 * recording (3SIS's START1 and START2, the start-up and the title) goes on in FM untouched. */
static void music_switch(Pl *P, int cd)
{
    int n = P->song_cur;
    char name[20], path[SH_HOST_STR];
    if (!P->mus_on) return;
    if (cd && !P->cd && !cd_start(P, 0)) { bar(P); return; }
    if (cd == P->cd_on) { bar(P); return; }
    P->cd_on = cd;
    save_mode(P);
    log_line(P, cd ? "music: CD (menu)" : "music: FM (menu)");
    bar(P);
    if (n == SH_SONG_STOP || n == 0 || n == 0xFF || n == -1) return;   /* nothing playing */
    if (!P->has_front || !sh_front_song_file(&P->front, n, name, 15)) return;
    if (cd) {
        sh_u32 size = 0xFFFFFFFFul;
        sh_u8 head[10];
        if (!cd_file(P, name, path) || m_read(P, path, head, 10, 0, &size) != 10 || size == 0xFFFFFFFFul)
            return;                                     /* no recording: FM as it was */
    } else if (P->song_fm)
        return;                                         /* already FM */
    P->song_cur = SH_SONG_STOP;                         /* (not the song: it's asked for again) */
    music_song(P, n);
}

/* Game time follows the real clock; if it falls more than LAG_US behind (a slow load), the lost
 * time is dropped rather than raced through.  0: the player left.  (The desktop's 0.1 s is too
 * little here: a whole screen's redraw takes ~125 ms on the TX with FM music, and each step of
 * a palette fade is one, so the title's fade from white, 16 steps 146 ms apart, lost a redraw's
 * time at every step: 4.4 s for 2.3.  Behind by a redraw, the game catches up instead.)
 *
 * The app (the clock, events) only when the game has caught up with the clock as last read
 * (P->known): before that the time asked for has passed already.  The transitions come in
 * thousands of steps of tens of microseconds (the DOS copies wait for the beam line by line),
 * and a call to the app is an emulated 68k round trip of about a millisecond on the TX: asking
 * at every step, a 77 ms dissolve took 1.3 s (CD music) to 2.6 s (FM), the music's share of the
 * processor slowing the round trips (the timing build, 4 December 2026). */
static int advance_wait(Pl *P, u64 t1);

static int advance(Pl *P, u64 t1)
{
    if (t1 <= P->known) {
        while (tick_time(P->ticks + 1) <= t1) {
            P->ticks++;
            sh_comp_tick(&P->comp, P->ticks);
            sh_comp_icon_tick(&P->comp, P->ticks);
        }
        if (t1 > P->t) P->t = t1;
        return 1;
    }
#if defined(SHIMAI_TIMING)
    {   /* the time in advance_wait is the game waiting for the clock (pumping, or spinning when
           the waits come in steps under 15 ms), but for its presents and reads */
        sh_u32 w0 = clk(P), p0 = P->tm_present, c0 = P->tm_card;
        int r = advance_wait(P, t1);
        P->tm_wait += (clk(P) - w0) - (P->tm_present - p0) - (P->tm_card - c0);
        return r;
    }
#else
    return advance_wait(P, t1);
#endif
}

static int advance_wait(Pl *P, u64 t1)
{
    for (;;) {
        u64 now, lim;
        pump(P, 0);
        if (P->quit) return 0;
#if defined(SHIMAI_TIMING)
        tm_window(P);
#endif
        if (P->mode_req) {                              /* (here: never inside a music call) */
            int cd = P->mode_req == 2;
            P->mode_req = 0;
            music_switch(P, cd);
        }
        now = real_now(P) - P->lag;
        if (now > P->t + LAG_US) { P->lag += now - P->t; now = P->t; }
        P->known = now;
        lim = now < t1 ? now : t1;
        for (;;) {
            if (tick_time(P->ticks + 1) > lim) break;
            P->ticks++;
            sh_comp_tick(&P->comp, P->ticks);
            sh_comp_icon_tick(&P->comp, P->ticks);
        }
        if (lim > P->t) P->t = lim;
        if (P->t >= t1) return 1;
        if (now >= P->last_present + PRESENT_US || now < P->last_present) {
            present(P);
            P->last_present = now;
        }
        if (t1 > P->t + 15000ull) {                     /* nothing to do for a while: wait */
            pump(P, 10);
            if (P->quit) return 0;
        }
    }
}

static int run_transition(Pl *P)
{
#if defined(SHIMAI_TIMING)
    /* its line, if it took 0.2 s or more: "T<style>", the time it takes on DOS ("d", ms: the game
       time passed, which keeps to the DOS timings), then tm_line's */
    sh_u32 c0[9], r0 = clk(P);
    u64 g0 = P->t;
    int style = P->comp.t.style;
    tm_get(P, c0);
#endif
    while (sh_comp_busy(&P->comp)) {
        sh_s32 v = sh_comp_step(&P->comp);
        if (v == SH_WAIT_TICK) {
            u64 t0 = P->t;
            if (!advance(P, tick_time(P->ticks + 1) + 1)) return 0;
            sh_comp_waited(&P->comp, (sh_u32)(P->t - t0));
        } else if (v > 0 && !advance(P, P->t + (u64)v)) return 0;
    }
#if defined(SHIMAI_TIMING)
    {
        sh_u32 real = clk(P) - r0;
        if (real >= P->tps / 5) {
            char m[SH_HOST_STR];
            s_cpy(m, "T");
            put_num(m, (sh_u32)style);
            tm_add(m, " d", (sh_u32)((P->t - g0) / 1000u));
            tm_line(P, m, c0, real);
        }
    }
#endif
    return 1;
}

static int wait_key(Pl *P)
{
    u64 until = P->t + P->autoplay_us;
    P->key = K_NONE;
    for (;;) {
        if (!advance(P, P->t + 5000ull)) return 0;
        if (P->autoplay_us ? P->t >= until : P->key == K_GO) return 1;
        if (!P->autoplay_us) P->key = K_NONE;
    }
}

/* ---------------------------------------------------------------- saves (the DOS format) */
static void save_name(Pl *P, int slot, char *out)
{
    s_cpy(out, P->save_prefix);
    put_num(out, (sh_u32)slot);
    s_cat(out, ".000");
}

static void cdata_io(Pl *P, int write)
{
    long n = save_open(P, "CDATA.000", write);
    if (n < 0) { if (!write) m_set(P->cdata, 0, sizeof P->cdata); return; }
    if (write) f_write(P, P->cdata, sizeof P->cdata);
    else if (n != (long)sizeof P->cdata || f_read(P, P->cdata, sizeof P->cdata) != sizeof P->cdata)
        m_set(P->cdata, 0, sizeof P->cdata);
    f_close(P);
}

/* a save's bytes from a file in the saves' folder; 1 if it holds one */
static int read_save_file(Pl *P, const char *file, sh_u8 *d)
{
    long n;
    if ((n = save_open(P, file, 0)) < 0) return 0;
    n = n == SAVE_SIZE ? (long)f_read(P, d, SAVE_SIZE) : 0;
    f_close(P);
    return n == SAVE_SIZE && d[512 + 6] != 0;
}

/* the game from a save's bytes (as the DOS program loads one), kept for resuming */
static void load_bytes(Pl *P, const sh_u8 *d)
{
    char name[SH_NAME_LEN];
    int i;
    for (i = 0; i < 11 && i < SH_NAME_LEN - 1 && d[512 + 6 + i] && d[512 + 6 + i] != '.'; i++)
        name[i] = (char)d[512 + 6 + i];
    name[i] = 0;
    sh_vm_init(&P->vm, name, P->rnd);
    s_cpy(P->vm.names[0], P->name);
    for (i = 0; i < 256; i++) P->vm.global[i] = (sh_s16)(d[i * 2] | (d[i * 2 + 1] << 8));
    P->state0 = (sh_s16)(d[512] | (d[513] << 8));
    P->new_script = d[512 + 4] | d[512 + 5];
    P->first_script = 1;
    P->pic_entry = 0;
    if (d != P->resume) m_cpy(P->resume, d, SAVE_SIZE);
    P->have_resume = 1;
}

static int load_save(Pl *P, int slot)
{
    sh_u8 d[SAVE_SIZE];
    char file[24];
    if (!P->save_prefix[0] || slot < 1 || slot > 9) return 0;
    save_name(P, slot, file);
    if (!read_save_file(P, file, d)) return 0;
    load_bytes(P, d);
    return 1;
}

/* a save's bytes for the game as it is now (at a verb menu, as the DOS program saves) */
static void save_bytes(Pl *P, sh_u8 *d)
{
    int i;
    const char *s = P->vm.cur;
    m_set(d, 0, SAVE_SIZE);
    for (i = 0; i < 256; i++) { d[i * 2] = (sh_u8)P->vm.global[i]; d[i * 2 + 1] = (sh_u8)((sh_u16)P->vm.global[i] >> 8); }
    d[512] = (sh_u8)P->state0; d[513] = (sh_u8)((sh_u16)P->state0 >> 8);
    d[514] = (sh_u8)P->pic_entry; d[515] = (sh_u8)((sh_u16)P->pic_entry >> 8);
    for (i = 0; i < 11 && s[i]; i++) d[518 + i] = (sh_u8)s[i];
    {
        int dot = 0, k;
        for (k = 0; s[k]; k++) if (s[k] == '.') dot = 1;
        if (!dot && i + 4 <= 15) m_cpy(d + 518 + i, ".OVL", 4);
    }
}

static int write_save(Pl *P, int slot)
{
    sh_u8 d[SAVE_SIZE];
    char file[24];
    int ok;
    if (!P->save_prefix[0] || slot < 1 || slot > 9) return 0;
    save_bytes(P, d);
    save_name(P, slot, file);
    if (save_open(P, file, 1) < 0) return 0;
    ok = f_write(P, d, SAVE_SIZE) == SAVE_SIZE;
    f_close(P);
    return ok;
}

/* ---------------------------------------------------------------- the game */
static int run_front(Pl *P)
{
    int r;
    m_set(&P->in, 0, sizeof P->in);
    for (;;) {
        r = sh_front_run(&P->front, P->ticks, &P->in);
        P->in.moved = P->in.go = P->in.cancel = P->in.up = P->in.down = P->in.first = P->in.last = 0;
        if (r == SH_FE_DONE) return 1;
        if (r == SH_FE_SONG) { music_song(P, P->front.arg); continue; }
        if (r == SH_FE_TRANS) { if (!run_transition(P)) return 0; continue; }
        if (r == SH_FE_KEY) {
            sh_comp_icon_start(&P->comp);
            if (!wait_key(P)) return 0;
            sh_comp_icon_end(&P->comp);
            continue;
        }
        if (!advance(P, tick_time(P->ticks + 1))) return 0;
    }
}

static int other_ending(Pl *P, int arg)
{
    int how;
    if (!P->has_front) return 2;
    if (P->front.game == SH_FRONT_SAKURA) how = SH_OVER_WHITE;
    else if (P->front.game == SH_FRONT_3SIS) how = arg ? SH_OVER_WHITE_LONG : SH_OVER_BLACK;
    else if (!arg) return 2;
    else how = -1;
    if (how < 0) sh_front_credits(&P->front, P->vm.box_open);
    else sh_front_game_over(&P->front, how);
    return run_front(P) ? 2 : 0;
}

static int good_ending(Pl *P, int n)
{
    const char *want;
    cdata_io(P, 0);
    P->cdata[50 + n] = '3';
    cdata_io(P, 1);
    if (!P->has_front || n > 8) return 2;
    sh_front_ending(&P->front, n, P->name);
    if ((want = sh_front_file(&P->front)) != 0) {
        sh_u32 len = 0;
        shm_free(&P->mem, P->front_file);
        P->front_file = g_load(P, "OVL/", want, "", &len);
        sh_front_give_file(&P->front, P->front_file, P->front_file ? len : 0);
    }
    return run_front(P) ? 2 : 0;
}

/* the program's in-game menus: 1 go on, 0 quit, 2 the game is over */
static int game_menu(Pl *P)
{
    int r;
    u64 since = P->t;
    save_bytes(P, P->resume);                           /* where a resume starts from */
    P->have_resume = 1;
    sh_front_choice(&P->front, &P->vm, P->new_script);
    P->new_script = 0;
    m_set(&P->in, 0, sizeof P->in);
    for (;;) {
        if (P->autoplay_us && sh_front_in_menu(&P->front) && P->t >= since + P->autoplay_us) {
            P->in.go = 1;                                /* tests: the first choice each time */
            since = P->t;
        }
        r = sh_front_run(&P->front, P->ticks, &P->in);
        P->in.moved = P->in.go = P->in.cancel = P->in.up = P->in.down = P->in.first = P->in.last = 0;
        if (r == SH_FE_DONE) {
            since = P->t;
            switch (P->front.result) {
            case SH_GM_PICK:
                if (sh_vm_choose(&P->vm, P->front.arg, P->front.arg2) == SH_OK) return 1;
                break;
            case SH_GM_SAVE:
                write_save(P, P->front.arg);
                break;
            case SH_GM_LOAD:
                if (load_save(P, P->front.arg)) return 1;
                break;
            case SH_GM_QUIT:
                return 2;
            }
            sh_front_choice_again(&P->front);
            continue;
        }
        if (r == SH_FE_SONG) { music_song(P, P->front.arg); continue; }
        if (r != SH_FE_RUN) continue;
        if (!advance(P, tick_time(P->ticks + 1))) return 0;
    }
}

/* 0 quit, 2 the game is over (back to the title) */
static int play(Pl *P)
{
    int ev, i;
    for (;;) {
        ev = sh_vm_run(&P->vm);
        switch (ev) {
        case SH_EV_SCRIPT: {
            sh_u32 len;
            char msg[SH_HOST_STR];
            if (P->first_script) P->first_script = 0;
            else P->new_script = 1;
            shm_free(&P->mem, P->script);
            P->script = g_load(P, "OVL/", P->vm.want, "", &len);
            if (!P->script) {
                s_cpy(msg, "The script "); s_cat(msg, P->vm.want); s_cat(msg, " is missing.");
                fail(P, msg);
                return 0;
            }
            P->vm.fix_text = !P->comp.orig_bugs;               /* typing slips put right (quirks.md Q27) */
            if (P->vm.fix_text) sh_script_fix(P->vm.want, P->script, len);
            if (sh_vm_enter(&P->vm, P->script, len, P->ver) != SH_OK) {
                s_ncpy(msg, P->vm.want, 20); s_cat(msg, ": ");
                s_ncpy(msg + s_len(msg), P->vm.err ? P->vm.err : "can't be read", SH_HOST_STR - 24);
                fail(P, msg);
                return 0;
            }
            break;
        }
        case SH_EV_TEXT:
            sh_comp_text(&P->comp, P->vm.t_op, P->vm.t_col, P->vm.t_row, P->vm.t_str, P->vm.t_len);
            break;
        case SH_EV_WAITKEY:
            sh_comp_icon_start(&P->comp);
            if (!wait_key(P)) return 0;
            sh_comp_icon_end(&P->comp);
            sh_vm_key(&P->vm);
            break;
        case SH_EV_CHOICE:
            if (!P->front_menus) { fail(P, "This game's menus aren't in the Palm version yet."); return 0; }
            i = game_menu(P);
            if (i != 1) return i ? 2 : 0;
            break;
        case SH_EV_GFX: {
            const sh_gfxcmd *g = &P->vm.gfx;
            switch (g->kind) {
            case SH_G_SET: case SH_G_STASH_SAVE: case SH_G_STASH_LOAD:
                sh_comp_v3(&P->comp, g->raw, g->rawlen); break;
            case SH_G_BLACKOUT: sh_comp_blackout(&P->comp, g->style, 0x0A); break;
            case SH_G_ANIM_LOAD: sh_comp_anim(&P->comp, 1, g->slot, g->x, g->y, g->name); break;
            case SH_G_ANIM_SHOW: sh_comp_anim(&P->comp, 3, g->slot, 0, 0, ""); break;
            case SH_G_ANIM_STOP: sh_comp_anim(&P->comp, g->parts ? 5 : 4, 0, 0, 0, ""); break;
            case SH_G_SHOW: case SH_G_FIRST:
                P->pic_entry = g->index;
                sh_comp_v2_show(&P->comp, &P->vm.sc, g->index); break;
            case SH_G_ADD: sh_comp_v2_pending(&P->comp, g->index); break;
            }
            if (!run_transition(P)) return 0;
            break;
        }
        case SH_EV_PAUSE:
            if (!advance(P, P->t + (u64)P->vm.arg * 10 * TIMER_NUM / TIMER_DEN)) return 0;
            break;
        case SH_EV_EFFECT:
            for (i = 0; i < P->vm.arg; i++) {
                if (P->vm.arg2 == SH_FX_FLASH) {
                    sh_comp_flash(&P->comp, 1); if (!advance(P, P->t + 10000ull)) return 0;
                    sh_comp_flash(&P->comp, 0); if (!advance(P, P->t + 10000ull)) return 0;
                } else {
                    P->comp.shake = 16; if (!advance(P, P->t + 10 * TIMER_NUM / TIMER_DEN)) return 0;
                    P->comp.shake = 0;  if (!advance(P, P->t + 10 * TIMER_NUM / TIMER_DEN)) return 0;
                }
            }
            break;
        case SH_EV_SONG:
            music_song(P, P->vm.arg);
            break;
        case SH_EV_ENDING:
            if (P->ver == 3 && P->vm.arg >= 1 && P->vm.arg < 50) return good_ending(P, P->vm.arg);
            return other_ending(P, P->vm.arg);
        case SH_EV_DONE:
            wait_key(P);
            return 0;
        case SH_EV_ERROR:
            fail(P, P->vm.err ? P->vm.err : "The script machine stopped.");
            return 0;
        }
    }
}

/* the program's start-up and title: 1 play, 0 quit */
static int run_title(Pl *P)
{
    int r, go_on = 1, prologue = 0;
    u64 since = P->t;
    sh_front_title(&P->front);
    sh_vm_init(&P->vm, P->first, P->rnd);
    s_cpy(P->vm.names[0], P->name);
    P->state0 = 0; P->new_script = 0; P->first_script = 1; P->pic_entry = 0;
    P->have_resume = 0;                                 /* (at the title: nothing to resume) */
    m_set(&P->in, 0, sizeof P->in);
    for (;;) {
        if (P->autoplay_us && sh_front_in_menu(&P->front) && P->t >= since + P->autoplay_us) {
            if (P->auto_title_end && !P->in_last_done) { P->in.last = 1; P->in_last_done = 1; }
            else P->in.go = 1;                           /* tests: New Game, the first entry (or
                                                            the last, END, as the test asks) */
            since = P->t;
        }
        r = sh_front_run(&P->front, P->ticks, &P->in);
        P->in.moved = P->in.go = P->in.cancel = P->in.up = P->in.down = P->in.first = P->in.last = 0;
        if (r == SH_FE_SONG) {
            music_song(P, P->front.arg);
#if defined(SHIMAI_TIMING)
            if (++P->tm_songs == 1 || P->tm_songs == 3) {   /* (0.5 s in: the song playing) */
                if (!advance(P, P->t + 500000ull)) { go_on = 0; break; }
                tm_bench(P);
            }
#endif
            continue;
        }
        if (r == SH_FE_TRANS) {
            if (!run_transition(P)) { go_on = 0; break; }
            continue;
        }
        if (r == SH_FE_KEY) {
            sh_comp_icon_start(&P->comp);
            if (!wait_key(P)) { go_on = 0; break; }
            sh_comp_icon_end(&P->comp);
            continue;
        }
        if (r == SH_FE_DONE) {
            since = P->t;
            if (prologue) break;
            if (P->front.game == SH_FRONT_SAKURA) {
                if (P->front.result == SH_TITLE_NEW) break;
                if (P->front.result == SH_TITLE_END) { go_on = 0; break; }
                if (P->front.result == SH_TITLE_INTRO) {
                    cdata_io(P, 0);
                    sh_comp_set_icon(&P->comp, "PUSH2", P->icon_seq, P->icon_n);
                    sh_front_intro(&P->front, P->cdata);
                    continue;
                }
                if (P->front.result == SH_INTRO_BACK || P->front.result == SH_INTRO_PLAY) {
                    sh_comp_set_icon(&P->comp, "PUSH", P->icon_seq, P->icon_n);
                    if (P->front.result == SH_INTRO_PLAY) {
                        sh_vm_init(&P->vm, P->front.play, P->rnd);
                        s_cpy(P->vm.names[0], P->name);
                        break;
                    }
                    sh_front_title(&P->front);
                    continue;
                }
                if (P->front.result == SH_TITLE_LOAD && load_save(P, P->front.arg)) break;
                sh_front_menu_again(&P->front);
                continue;
            }
            if (P->front.game == SH_FRONT_RUNAWAY) {
                if (P->front.result == SH_TITLE_NEW) break;
                if (P->front.result == SH_TITLE_END) { go_on = 0; break; }
                if (P->front.result == SH_TITLE_LOAD && load_save(P, P->front.arg)) break;
                sh_front_menu_again(&P->front);
                continue;
            }
            if (P->front.result == SH_TITLE_NEW) {
                sh_front_prologue(&P->front);
                prologue = 1;
                continue;
            }
            if (P->front.result == SH_TITLE_END) { go_on = 0; break; }
            if (P->front.result == SH_TITLE_LOAD && load_save(P, P->front.arg)) break;
            sh_front_menu_again(&P->front);
            continue;
        }
        if (!advance(P, tick_time(P->ticks + 1))) { go_on = 0; break; }
    }
    sh_comp_anims_free(&P->comp);
    return go_on;
}

/* ---------------------------------------------------------------- the folder tidied
 * As the desktop's at start-up (sh_tidy.c, doc/files.md), by the core's lists for the Palm
 * (sh_clean.h): what no game needs and the music the Palm doesn't play deleted, and pictures and
 * scripts at the folder's top (Runaway City's) moved into GRA/ and OVL/, so that every game's
 * folder has the same layout.  The card has no move, so a move is a copy and a delete. */
#define TIDY_MAX  1600           /* entries looked at (Sakura ~760 over three folders) */
#define TIDY_NAME 32
#define TIDY_BUF  4096
typedef struct { sh_u8 where; char name[TIDY_NAME]; } tidy_ent;   /* where: 0 top, 1 GRA, 2 OVL */

static const char *tidy_sub(int where) { return where == 1 ? "GRA" : where == 2 ? "OVL" : ""; }

static void tidy_path(Pl *P, char *path, int where, const char *name)
{
    s_cpy(path, P->dir);                                /* "runaway/" */
    if (where) { s_cat(path, tidy_sub(where)); s_cat(path, "/"); }
    s_cat(path, name);
}

static int tidy_list(Pl *P, tidy_ent *e, int n, int where, sh_u8 *buf)
{
    char path[SH_HOST_STR];
    int first = 1, more = 1;
    s_cpy(path, P->dir);
    if (where) s_cat(path, tidy_sub(where));
    else path[s_len(path) - 1] = 0;                     /* (no closing /) */
    while (more) {
        ShHostReq *r = req(P, HO_LIST);
        sh_u32 used, i = 0;
        s_ncpy(r->s, path, SH_HOST_STR);
        r->a[0] = (unsigned long)buf;
        r->a[1] = TIDY_BUF;
        r->a[2] = (unsigned long)first;
        host(P);
        first = 0;
        used = r->a[0];
        more = r->a[1] == 1 && used;
        while (i < used) {
            sh_u8 flags = buf[i++];
            const char *name = (const char *)buf + i;
            int len = s_len(name);
            i += (sh_u32)len + 1;
            if (!(flags & 1) && len < TIDY_NAME && n < TIDY_MAX) {
                e[n].where = (sh_u8)where;
                s_cpy(e[n].name, name);
                n++;
            }
        }
    }
    return n;
}

static int tidy_delete(Pl *P, const char *path)
{
    ShHostReq *r = req(P, HO_DELETE);
    s_ncpy(r->s, path, SH_HOST_STR);
    host(P);
    return r->a[0] == 0;
}

/* A top-level file into GRA/ or OVL/: copied, the copy read back and compared byte for byte,
 * and only then the original deleted.  A copy that isn't right is deleted again, so the game
 * still finds the original (g_open looks beside the program too): a failed move breaks
 * nothing.  0 if the move failed (*step says where). */
static int tidy_move(Pl *P, const char *from, const char *to, const char **step)
{
    long n = f_open(P, from, 0), m;
    sh_u8 *d, *c = 0;
    int ok;
    *step = "read";
    if (n < 0) return 0;
    d = (sh_u8 *)shm_alloc(&P->mem, (sh_u32)n + 1);
    ok = d && f_read(P, d, (sh_u32)n) == (sh_u32)n;
    f_close(P);
    if (ok) {
        *step = "write";
        if (f_open(P, to, 1) >= 0) {
            ok = f_write(P, d, (sh_u32)n) == (sh_u32)n;
            f_close(P);
        } else
            ok = 0;
    }
    if (ok) {
        *step = "check";
        c = (sh_u8 *)shm_alloc(&P->mem, (sh_u32)n + 1);
        m = f_open(P, to, 0);
        ok = c && m == n && f_read(P, c, (sh_u32)n) == (sh_u32)n && m_eq(c, d, (sh_u32)n);
        f_close(P);
    }
    if (c) shm_free(&P->mem, c);
    if (d) shm_free(&P->mem, d);
    if (!ok) {
        if (*step[0] != 'r') tidy_delete(P, to);       /* (the bad copy) */
        return 0;
    }
    *step = "delete";
    return tidy_delete(P, from);
}

/* a short line in the middle of the black screen (while the card is worked on) */
static void tidy_say(Pl *P, const char *s)
{
    int n = s_len(s);
    m_set(P->comp.pal, 0, sizeof P->comp.pal);
    sh_comp_clear(&P->comp, 0);
    P->comp.pal[15][0] = P->comp.pal[15][1] = P->comp.pal[15][2] = 15;
    sh_comp_print(&P->comp, (80 - n) / 2 * 8, 192, s, n, 15, 0);
    present(P);
}

static void tidy(Pl *P)
{
    tidy_ent *e = (tidy_ent *)shm_alloc(&P->mem, TIDY_MAX * sizeof(tidy_ent));
    sh_u8 *buf = (sh_u8 *)shm_alloc(&P->mem, TIDY_BUF);
    int n = 0, i, w, game, said = 0;
    sh_u32 removed = 0, moved = 0, failed = 0;
    char path[SH_HOST_STR], to[SH_HOST_STR], msg[SH_HOST_STR];
    game = P->ver == 3 ? SH_GAME_SAKURA : P->id[0] == '3' ? SH_GAME_3SIS : SH_GAME_RUNAWAY;
    if (e && buf)
        for (w = 0; w < 3; w++) n = tidy_list(P, e, n, w, buf);
    for (i = 0; i < n; i++) {
        const char *why, *home, *step;
        int v = sh_clean_action(game, SH_FOR_PALM, tidy_sub(e[i].where), e[i].name, &why, &home), ok;
        if (v != SH_CLEAN_REMOVE && v != SH_CLEAN_MOVE) continue;
        if (!said) { tidy_say(P, "Tidying the game's folder..."); said = 1; }
        tidy_path(P, path, e[i].where, e[i].name);
        if (v == SH_CLEAN_MOVE) {
            long there;
            tidy_path(P, to, home[0] == 'G' ? 1 : 2, e[i].name);
            there = f_open(P, to, 0);
            f_close(P);
            if (there > 0) {                            /* already there: a second copy, or not ours
                                                           (an empty one is a failed copy: replaced) */
                long here = f_open(P, path, 0);
                f_close(P);
                if (here != there) continue;
                v = SH_CLEAN_REMOVE;
            }
        }
        step = "delete";
        ok = v == SH_CLEAN_MOVE ? tidy_move(P, path, to, &step) : tidy_delete(P, path);
        if (!ok) {
            failed++;
            s_cpy(msg, v == SH_CLEAN_MOVE ? "tidy: couldn't move " : "tidy: couldn't delete ");
            s_cat(msg, path);
            s_cat(msg, " (");
            s_cat(msg, step);
            s_cat(msg, ")");
            log_line(P, msg);
        } else if (v == SH_CLEAN_MOVE) moved++;
        else removed++;
    }
    if (said || failed) {
        s_cpy(msg, "tidy: ");
        put_num(msg, removed); s_cat(msg, " deleted, ");
        put_num(msg, moved); s_cat(msg, " moved, ");
        put_num(msg, failed); s_cat(msg, " failed, of ");
        put_num(msg, (sh_u32)n);
        log_line(P, msg);
    }
    if (buf) shm_free(&P->mem, buf);
    if (e) shm_free(&P->mem, e);
}

/* ---------------------------------------------------------------- start */
int shp_run(const ShArmRun *run, const void *emul, sh_call68k call68k,
            unsigned long *peak, unsigned long *size)
{
    shm_arena mem;
    Pl *P;
    sh_gfx_host gh;
    int i, rc = SA_OK;
    char msg[SH_HOST_STR];

    shm_init(&mem, (void *)run->arena, run->arena_size);
    P = (Pl *)shm_calloc(&mem, sizeof(Pl));
    if (!P) return SA_ERR_MEMORY;
    P->mem = mem;                                       /* (the arena now lives in P) */
    P->emul = emul;
    P->call68k = call68k;
    P->host = run->host;
    P->req = (ShHostReq *)shm_calloc(&P->mem, sizeof(ShHostReq));
    if (!P->req) return SA_ERR_MEMORY;
    log_line(P, "ARM block running");                  /* (the first call back into the app) */
    for (i = 0; i < SHARM_STRIPS; i++) P->strip[i] = (sh_u8 *)run->strip[i];
    P->stride = run->stride;
    P->autoplay_us = (u64)(run->autoplay_ms & 0x7FFFFFFFul) * 1000ull;
    P->auto_title_end = (run->autoplay_ms >> 31) != 0;
    s_ncpy(P->dir, run->game, 16);
    s_cat(P->dir, "/");
    P->scr = (sh_u8 *)shm_calloc(&P->mem, (sh_u32)SH_SCR_W * SH_SCR_HX);
    P->bufa = (sh_u8 *)shm_calloc(&P->mem, (sh_u32)SH_WIN_W * SH_WIN_H);
    P->bufb = (sh_u8 *)shm_calloc(&P->mem, (sh_u32)SH_WIN_W * SH_WIN_H);
    P->shown = (sh_u8 *)shm_calloc(&P->mem, (sh_u32)SH_SCR_W * SH_SCR_H);
    if (!P->req || !P->scr || !P->bufa || !P->bufb || !P->shown) { rc = SA_ERR_MEMORY; goto out; }
    P->clickx = -1;

    i = open_game(P);
    if (i != SH_OK) {
        s_cpy(msg, i == SH_ERR_SPACE ? "Not enough memory for the game in /SHIMAI/" :
                                       "No game found in /SHIMAI/");
        s_cat(msg, P->dir);
        fail(P, msg);
        rc = i == SH_ERR_SPACE ? SA_ERR_MEMORY : SA_ERR_GAME;
        goto out;
    }
    s_cpy(msg, "game: "); s_cat(msg, P->title); s_cat(msg, ", saves ");
    s_cat(msg, P->save_prefix); s_cat(msg, ", arena ");
    put_num(msg, mem.size / 1024); s_cat(msg, " KB");
    log_line(P, msg);
    s_ncpy(P->name, P->hero[0] ? P->hero : "Hero", sizeof P->name);

    P->rnd = 1;
    gh.ctx = P;
    gh.load_pic = h_load_pic;
    gh.free_pic = h_free_pic;
    gh.anim_rec = h_anim_rec;
    sh_comp_init(&P->comp, P->ver, &gh, P->scr, P->bufa, P->bufb, &P->rnd);
    {
        sh_u32 len;
        P->font = g_load(P, "", "JAST.FNT", "", &len);
        if (P->font && len >= 4096) sh_comp_set_font(&P->comp, P->font);
        sh_comp_set_icon(&P->comp, "PUSH", P->icon_seq, P->icon_n);
    }
    tidy(P);
    sh_vm_init(&P->vm, P->first, P->rnd);
    s_cpy(P->vm.names[0], P->name);
    P->first_script = 1;
    {
        const char *want;
        sh_front_init(&P->front, &P->comp, P->exe, P->exe_len, P->data);
        P->has_front = 1;
        P->front_menus = 1;
        if ((want = sh_front_file(&P->front)) != 0) {
            sh_u32 len = 0;
            P->front_file = g_load(P, "OVL/", want, "", &len);
            sh_front_give_file(&P->front, P->front_file, P->front_file ? len : 0);
        }
    }

    music_start(P);
    bar(P);
    real_now(P);                                        /* the clock starts */
    /* Closed by the system last time (another app, Home): straight back to where it was */
    i = read_save_file(P, RESUME_FILE, P->resume);
    if (i) {
        load_bytes(P, P->resume);
        log_line(P, "resumed");
    }
    for (;;) {
        if (i) i = 0;                                   /* (resuming: the title skipped once) */
        else if (!run_title(P)) break;
        if (P->ver == 2) sh_comp_set_frame(&P->comp, P->frame);
        sh_comp_draw_frame(&P->comp);
        if (play(P) != 2) break;
        sh_comp_anims_free(&P->comp);                   /* the scene's, as the scripts' end does
                                                           (J_ADV1 0xC13:0x8F3 -> 0xCB9:0x33B) */
        music_song(P, 0);                               /* and the music faded out: song 0 (T_ADV1
                                                           0x9BF2, J_ADV1 0x9BEA, MEI 0x99EB) */
    }
    music_end(P);
    /* the resume for the next start: the game as it was if the system closed the app in the
       middle of it; otherwise (the title, the game's own QUIT) an empty file, so it starts anew */
    if (save_open(P, RESUME_FILE, 1) >= 0) {
        if (P->quit && P->have_resume) f_write(P, P->resume, SAVE_SIZE);
        f_close(P);
    }
    sh_front_free(&P->front);
    sh_comp_free(&P->comp);
    s_cpy(msg, P->quit ? "ended: the system asked (another app) - " : "ended: the game's own QUIT - ");
    s_cat(msg, "arena peak ");
    put_num(msg, P->mem.peak / 1024); s_cat(msg, " KB of ");
    put_num(msg, P->mem.size / 1024); s_cat(msg, " KB");
    log_line(P, msg);
out:
    *peak = P->mem.peak;
    *size = P->mem.size;
    return rc;
}
