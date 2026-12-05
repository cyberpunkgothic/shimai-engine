/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* shimai: the JAST logo at start-up, as the PC-98 release of The Three Sisters' Story shows it
 * before its title (J_ADV1.EXE of the PC-98 disks, code 0x7059; the DOS releases replaced it
 * with their "Presented by" screen).
 *
 * The original, read from its code and checked against DOSBox-X's PC-98:
 *   - KITUNEM2 (the fox girl and "JAST", the letters' dots left black) is put on both pages and
 *     faded in from black: 17 palette steps (level 0 to 16, each colour's 4 bits times
 *     level / 16), one a frame.
 *   - LOGO.O starts (NAX), and three balls (MARU1, MARU2, MARU3: 32x25, 24x23, 24x20, colour 8
 *     clear: their background) fly in from the top right for 181 frames, one step a frame (56.42 Hz, measured:
 *     56.3), landing in the dots of the J, the A, and the T.  Step t = 0..180:
 *        MARU1: u = 180 - t*127/180, x = (u-53)^2/53 + 308, y = 188 - u
 *        MARU2:                      x = (180-t)^2/127 + 354, y = t + 8
 *        MARU3: u = 180 - t*151/180, x = (u-29)^2/153 + 459, y = 188 - u
 *     (integer division, as the 16-bit code does).
 *   - It holds until 720 of the program's 100 Hz ticks (7.2 s) after LOGO.O started, then
 *     fades out the same way.  A key or a click at any point fades out at once.
 *   (In DOSBox-X the hold never ends: the program's 100 Hz count doesn't run there, perhaps
 *   because NAX takes the timer; the jingle itself is 7.3 s long, which the 7.2 s fits.)
 * The files are JAST's, from the PC-98 disks, in Logo\ beside Shimai Engine
 * (third_party/jast/logo): KITUNEM2.GRA, MARU1-3.GRA, LOGO.O, TONES.DTA.  Without the pictures
 * there is no logo; without NAX, or with --nosound, it plays silent. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shimai.h"
#include "../../core/sh_gra.h"

#define LW 640
#define LH 400
#define VSYNC 56.4247           /* the PC-98's 400-line display, frames a second */
#define FADE_STEPS 17
#define ANIM_STEPS 181
#define HOLD_SECS 7.2           /* 720 ticks of 100 Hz after LOGO.O starts */

typedef struct { sh_u8 *px; int w, h; sh_u8 pal[16][3]; } pic;

static int pic_load(const char *dir, const char *name, pic *p)
{
    char path[1200];
    FILE *f;
    sh_u32 len, n;
    sh_u8 *d, *work;
    sh_gra_info in;
    p->px = NULL;
    sprintf(path, "%s%s", dir, name);
    if ((f = fopen(path, "rb")) == NULL || (d = sh_files_load(f, &len)) == NULL) return 0;
    if (sh_gra_info_read(d, len, &in) == SH_OK && (work = (sh_u8 *)malloc(n = sh_gra_work_size(&in))) != NULL) {
        if (sh_gra_decode(d, len, &in, work, n) == SH_OK && (p->px = (sh_u8 *)malloc((size_t)in.width * in.height)) != NULL) {
            memcpy(p->px, work + 2 * in.width, (size_t)in.width * in.height);
            p->w = in.width;
            p->h = in.height;
            memcpy(p->pal, in.palette, sizeof in.palette);
        }
        free(work);
    }
    free(d);
    return p->px != NULL;
}

/* a ball at (x, y), at most w x h of its picture, colour 8 (its background) clear */
static void sprite(sh_u8 *scr, const pic *s, int w, int h, int x, int y)
{
    int i, j;
    if (w > s->w) w = s->w;
    if (h > s->h) h = s->h;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            int c = s->px[j * s->w + i], sx = x + i, sy = y + j;
            if (c != 8 && sx >= 0 && sx < LW && sy >= 0 && sy < LH) scr[sy * LW + sx] = (sh_u8)c;
        }
}

/* the screen at animation step t (-1: before the balls) */
static void compose(sh_u8 *scr, const pic *bg, const pic *m, int t)
{
    int u;
    memset(scr, 0, LW * LH);
    for (u = 0; u < LH && u < bg->h; u++) memcpy(scr + u * LW, bg->px + u * bg->w, bg->w < LW ? bg->w : LW);
    if (t < 0) return;
    u = 180 - t * 127 / 180;
    sprite(scr, &m[0], 32, 25, (u - 53) * (u - 53) / 53 + 308, 188 - u);
    sprite(scr, &m[1], 24, 23, (180 - t) * (180 - t) / 127 + 46 + 308, t + 8);
    u = 180 - t * 151 / 180;
    sprite(scr, &m[2], 24, 20, (u - 29) * (u - 29) / 153 + 151 + 308, 188 - u);
}

static void show(const sh_u8 *scr, const sh_u8 pal[16][3], int level)
{
    Uint32 c[16];
    int i, x, y;
    for (i = 0; i < 16; i++) {                          /* the PC-98's 4 bits a colour */
        int r = (pal[i][0] >> 4) * level >> 4, g = (pal[i][1] >> 4) * level >> 4, b = (pal[i][2] >> 4) * level >> 4;
        c[i] = 0xFF000000u | ((Uint32)(r * 17) << 16) | ((Uint32)(g * 17) << 8) | (Uint32)(b * 17);
    }
    for (y = 0; y < DISP_H; y++) {
        Uint32 *d = P.pix + (size_t)y * DISP_W;
        if (y < SCR_Y || y >= SCR_Y + LH) { for (x = 0; x < DISP_W; x++) d[x] = 0xFF000000u; continue; }
        for (x = 0; x < LW; x++) d[x] = c[scr[(y - SCR_Y) * LW + x] & 15];
    }
    SDL_UpdateTexture(P.tex, NULL, P.pix, DISP_W * 4);
    SDL_RenderClear(P.ren);
    SDL_RenderCopy(P.ren, P.tex, NULL, NULL);
    SDL_RenderPresent(P.ren);
}

/* --frames DIR,START,END,FPS (tests): the display saved at those times of the logo */
static void save_frames(double secs)
{
    while (P.fdir[0] && P.fstep > 0 && secs >= P.fnext && P.fnext <= P.fend) {
        char path[1100];
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(P.pix, DISP_W, DISP_H, 32, DISP_W * 4, SDL_PIXELFORMAT_ARGB8888);
        sprintf(path, "%s/logo_%07.3f.bmp", P.fdir, P.fnext);
        if (s) { SDL_SaveBMP(s, path); SDL_FreeSurface(s); }
        P.fnext += P.fstep;
    }
}

int jast_logo(void)
{
    char dir[sizeof P.base + 16];
    pic bg = { 0 }, m[3] = { { 0 } };
    sh_u8 *scr = (sh_u8 *)malloc(LW * LH);
    Uint64 t0 = SDL_GetPerformanceCounter();
    double freq = (double)SDL_GetPerformanceFrequency(), music_at = -1, out_at = -1;
    int ok, level = 0, out_from = 16, playing = 0, done = 0, quit = 0, i, want = P.want;
    sh_files keep = P.game;                              /* NAX reads its files from Logo, beside Shimai Engine */
    sprintf(dir, "%sLogo/", P.base);
    ok = scr && pic_load(dir, "KITUNEM2.GRA", &bg);
    for (i = 0; i < 3; i++) {
        char n[16];
        sprintf(n, "MARU%d.GRA", i + 1);
        if (!pic_load(dir, n, &m[i])) ok = 0;
    }
    if (ok && bg.h >= LH && bg.w >= 64 && !getenv("SH_ORIGINAL_BUGS"))   /* quirks.md Q26: the stray */
        for (i = 0; i < 64; i++)                         /* dots on the last line cleared */
            if (bg.px[(LH - 1) * bg.w + i] == 9) bg.px[(LH - 1) * bg.w + i] = 0;
    if (!ok) {
        fprintf(stderr, "JAST logo: no %sKITUNEM2.GRA and MARU1-3.GRA; skipped\n", dir);
        free(scr);
        return 1;
    }
    while (!done) {
        double secs = (double)(SDL_GetPerformanceCounter() - t0) / freq;
        int f = (int)(secs * VSYNC), t = -1;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) { quit = 1; done = 1; }
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                if ((e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) && (e.key.keysym.mod & KMOD_ALT)) {
                    Uint32 fs = SDL_GetWindowFlags(P.win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(P.win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                } else if (e.key.keysym.sym != SDLK_LALT && e.key.keysym.sym != SDLK_RALT && out_at < 0) {
                    out_at = secs; out_from = level;
                }
            } else if (e.type == SDL_MOUSEBUTTONDOWN && out_at < 0) { out_at = secs; out_from = level; }
        }
        if (quit) break;
        if (P.fdir[0] && secs > P.fend) { quit = 1; break; }     /* tests: --frames ends the run */
        if (f < FADE_STEPS) level = f;                    /* the fade in, then the balls */
        else {
            level = 16;
            if (music_at < 0) {
                music_at = secs;
                if (!P.nosound && !P.turbo) {
                    memset(&P.game, 0, sizeof P.game);
                    strcpy(P.game.dir, dir);
                    P.game.dir[strlen(P.game.dir) - 1] = 0;   /* (no separator at the end) */
                    P.game.ver = 2;                          /* NAX 4.06 on the 26K's YM2203 */
                    P.want = SH_MUSIC_PC98;
                    music_start();
                    if (P.audio && P.music.mode == SH_MUSIC_PC98) { music_song_named(1, "LOGO.O"); playing = 1; }
                    else music_end();                     /* no NAX: silent, not FM */
                }
            }
            t = f - FADE_STEPS;
            if (t > ANIM_STEPS - 1) t = ANIM_STEPS - 1;
            if (out_at < 0 && secs - music_at >= HOLD_SECS) { out_at = secs; out_from = 16; }
        }
        if (out_at >= 0) {                                /* the fade out, from where it was */
            int k = (int)((secs - out_at) * VSYNC);
            level = out_from - k;
            if (level <= 0) { level = 0; done = 1; }
        }
        compose(scr, &bg, m, t);
        show(scr, bg.pal, level);
        save_frames(secs);
    }
    if (playing) music_end();
    P.game = keep;
    P.want = want;
    free(bg.px);
    for (i = 0; i < 3; i++) free(m[i].px);
    free(scr);
    return !quit;
}
