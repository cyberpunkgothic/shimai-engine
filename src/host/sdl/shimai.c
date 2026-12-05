/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* shimai: the Shimai Engine player for Windows, macOS, and Linux (SDL2).
 *
 *   shimai [GAMEDIR]
 *   shimai [--add FOLDER]
 *
 * GAMEDIR is a game's folder (an original install, or a trimmed copy: doc/files.md), played
 * straight away; so is a game folder Shimai Engine sits in (or the current one).  Otherwise
 * the games list (shimai_list.c): the games in Games\ beside Shimai Engine, and back to it when
 * a game is quit; --add opens its add-game window for FOLDER.
 *
 * The game screen is 640x400 and sits 40 lines down a 640x480 display, as the DOS programs
 * put it; the window scales that up.  Keys, as the programs read them: Enter, Z, or the left
 * button go on and choose; Esc, X, Insert, or the right button cancel; the arrows move in
 * menus; Ctrl skips the waits that allow it.  Alt+Enter switches full screen.
 *
 * Each game runs its program's own parts (sh_front): start-up, title, openings, menus, name
 * entry, SAVE / LOAD / QUIT, and the endings, with DOS-format saves in Saves/<game>/ beside
 * Shimai Engine.  The hero's name is the program's own.
 *
 * The music (sh_music, doc/music.md) is the DOS programs' FM: KAJA's PMDIBM.COM (our copy,
 * beside the player) run on an emulated YM3812.  --music gs plays the
 * .MID files on an emulated Roland SC-55mk2 instead, from the user's ROMs in ROMs\SC-55mk2\
 * beside the player.  --music pc98 plays the PC-98 releases' music: their NAX (our copies,
 * NAX\NAX406.COM and NAX\NAX626.COM beside the player) on an emulated YM2203,
 * or YM2608 for Season of the Sakura, its drums from the user's ROMs\YM2608\
 * ym2608_adpcm_rom.bin; the songs (.O) and TONES.DTA from the game folder.  --music cd plays
 * recordings, as Season of the Sakura's CD version plays its CD: the Memorial Collection's MP3
 * files in the game folder (SosNN.mp3, SisNN.mp3, RunNN.mp3); a song with none (3SIS's start-up
 * jingles) plays in GS, or FM without the ROMs.  F1 to F4 change the music while
 * the game plays (FM, GS, PC-98, CD), the song starting again; the choice is kept in
 * Saves/<game>/shimai.ini and is the next start's, unless --music gives one.  --nosound leaves
 * the music out.
 *
 * For tests: --autoplay SECONDS [--seed N] [--keysecs S] [--shot FILE.BMP] plays by itself
 * as shrender does (a key S seconds into each wait, random choices, New Game on the title)
 * and saves the game screen when it stops; --menukeys "down go first go" gives the keys for
 * the program's menus instead (down, up, first, last, go, cancel), one every S seconds;
 * --no-title starts with the first script; --shot480 FILE.BMP saves the whole 640x480
 * display; --frames DIR,START,END,FPS saves it at those game times (DIR/tSSSS.mmm.bmp);
 * --turbo runs game time as fast as it can; --musicat SECS:MODE,... changes the music at those
 * game times as F1-F4 do (MODE fm, gs, pc98, or cd).  SH_ORIGINAL_BUGS=1 keeps the originals' bugs
 * (doc/quirks.md), for comparisons.
 *
 * At start-up the game's folder is tidied (sh_tidy, doc/files.md): the files no game needs are
 * deleted, and pictures and scripts at its top level (Runaway City's) moved into GRA\ and OVL\;
 * what was done is added to Saves/<game>/tidy.txt.  --keep-files leaves the folder as it is
 * (the DOS programs can't use a tidied Runaway City). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shimai.h"
#include "../sh_tidy.h"
#include "../../core/sh_clean.h"
#include "../../core/sh_fix.h"
#include "../sh_pick.h"

#define K_NONE 0
#define K_GO   1                /* Enter, Z, the left button */
#define K_UP   2
#define K_DOWN 3
#define K_LEFT 4
#define K_RIGHT 5
#define K_BACK 6

player P;

void fail(const char *msg)
{
    fprintf(stderr, "%s\n", msg);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shimai Engine", msg, P.win);
}

/* ---- the music ---- */

static void SDLCALL audio_cb(void *ud, Uint8 *stream, int len)
{
    (void)ud;
    sh_music_render(&P.music, (sh_s16 *)stream, (sh_u32)len / 2 / (sh_u32)sh_music_channels(&P.music));
}

/* GS: the module's power-on, away from the game (sh_music_boot); then it may play */
static int SDLCALL music_boot(void *ud)
{
    (void)ud;
    sh_music_boot(P.boot_music);
    SDL_LockAudioDevice(P.audio);
    P.boot_music->booted = 1;
    SDL_UnlockAudioDevice(P.audio);
    return 0;
}

/* GS (--music gs): the SC-55mk2 from the user's ROMs in ROMs\SC-55mk2\ beside Shimai Engine;
 * SH_OK, or the music falls back to FM */
static int music_start_gs(sh_music *m)
{
    char dir[sizeof P.base + 32];
    sprintf(dir, "%sROMs/SC-55mk2", P.base);
    if (sh_music_init_gs(m, dir) == SH_OK) return SH_OK;
    sh_music_free(m);
    fprintf(stderr, "GS music: no SC-55mk2 ROMs in %s; playing FM\n", dir);
    return SH_ERR_DATA;
}

/* PC-98: a file of the game's for NAX, by name, kept until four more have been read (NAX
 * opens, reads, and closes each in the call that asks for it) */
static int nax_file(void *ctx, const char *name, const sh_u8 **data, sh_u32 *len)
{
    FILE *f = sh_files_open(&P.game, "", name, "");
    sh_u8 *d = f ? sh_files_load(f, len) : NULL;
    (void)ctx;
    if (!d) return SH_ERR_DATA;
    free(P.nax_file[P.nax_next]);
    P.nax_file[P.nax_next] = d;
    P.nax_next = (P.nax_next + 1) % 4;
    *data = d;
    return SH_OK;
}

/* PC-98 (--music pc98): NAX installed as the PC-98 releases' HD.BAT starts it: Shimai
 * Engine's NAX\NAX406.COM (The Three Sisters' Story, Runaway City: the 26K's YM2203) or
 * NAX\NAX626.COM (Season of the Sakura: the 86's YM2608, with the user's rhythm ROM from
 * ROMs\YM2608\), beside it (third_party/nax).  SH_OK, or the music falls back to FM. */
static int music_start_pc98(void)
{
    int opna = P.game.ver == 3;
    sh_u32 len = 0, rlen = 0;
    FILE *f;
    sh_u8 *com;
    char path[sizeof P.base + 48];
    sprintf(path, "%sNAX/%s", P.base, opna ? "NAX626.COM" : "NAX406.COM");
    f = fopen(path, "rb");
    com = f ? sh_files_load(f, &len) : NULL;
    if (opna) {
        sprintf(path, "%sROMs/YM2608/ym2608_adpcm_rom.bin", P.base);
        f = fopen(path, "rb");
        P.rom = f ? sh_files_load(f, &rlen) : NULL;
        if (!P.rom) fprintf(stderr, "PC-98 music: no %s; the drums are silent\n", path);
    }
    if (com && sh_music_init_pc98(&P.music, com, len, opna ? " -b00 -o28 -f9 -t" : " -b00 -o20 -f9 -t",
                                  opna, P.rom, rlen, nax_file, NULL) == SH_OK) {
        free(com);                                      /* copied into the PC-98's memory */
        return SH_OK;
    }
    free(com);
    sh_music_free(&P.music);
    fprintf(stderr, "PC-98 music: no %sNAX/%s; playing FM\n", P.base, opna ? "NAX626.COM" : "NAX406.COM");
    return SH_ERR_DATA;
}

/* CD: the recording of a song of the program's table: SK_nn.M -> Sosnn.mp3 (Season of the
 * Sakura), SS_nn.M -> Sisnn.mp3 (The Three Sisters' Story), MT_nn.M -> Runnn.mp3 (Runaway
 * City), as the Memorial Collection names them.  0 for a song with none (3SIS's START1.M and
 * START2.M) */
static int music_start_fm(sh_music *m);
static const char *const cd_names[3][2] = { { "SK_", "Sos" }, { "SS_", "Sis" }, { "MT_", "Run" } };

static int cd_file(const char *song, char *out)
{
    int i;
    for (i = 0; i < 3; i++)
        if (!SDL_strncasecmp(song, cd_names[i][0], 3) && song[3] >= '0' && song[3] <= '9'
            && song[4] >= '0' && song[4] <= '9' && song[5] == '.') {
            sprintf(out, "%s%c%c.mp3", cd_names[i][1], song[3], song[4]);
            return 1;
        }
    return 0;
}

/* CD (--music cd): the output at the recordings' own rate (the first one found; another rate is
 * resampled).  SH_OK, or the music falls back to FM (no recordings in the game folder). */
static int music_start_cd(void)
{
    int i, n;
    for (i = 0; i < 3; i++)
        for (n = 1; n <= 40; n++) {
            char name[16];
            sh_u32 len;
            FILE *f;
            sh_u8 *d;
            sh_mp3 *mp3;
            sprintf(name, "%s%02d.mp3", cd_names[i][1], n);
            if ((f = sh_files_open(&P.game, "", name, "")) == NULL) continue;
            d = sh_files_load(f, &len);
            mp3 = d ? sh_mp3_open(d, len) : NULL;
            free(d);
            if (!mp3) continue;
            sh_music_init_cd(&P.music, sh_mp3_rate(mp3));
            sh_mp3_free(mp3);
            /* a song with no recording (3SIS's start-up jingles): GS, or FM without the ROMs */
            if (music_start_gs(&P.alt) == SH_OK || music_start_fm(&P.alt) == SH_OK) P.music.alt = &P.alt;
            return SH_OK;
        }
    fprintf(stderr, "CD music: no recordings (SosNN.mp3, SisNN.mp3, RunNN.mp3) in the game folder; playing FM\n");
    return SH_ERR_DATA;
}

/* FM: PMDIBM installed as the games' batch files start it.  The driver is Shimai Engine's own
 * copy, beside it (built from KAJA's source, byte for byte the games' copy).  Without it the
 * game is silent, as the DOS programs are without PMDIBM. */
static int music_start_fm(sh_music *m)
{
    sh_u32 len = 0;
    FILE *f;
    sh_u8 *com;
    char path[sizeof P.base + 16];
    sprintf(path, "%sPMDIBM.COM", P.base);
    f = fopen(path, "rb");
    com = f ? sh_files_load(f, &len) : NULL;
    if (!com || sh_music_init(m, com, len) != SH_OK) { free(com); return SH_ERR_DATA; }
    free(com);                                          /* copied into the driver's memory */
    return SH_OK;
}

/* The music set up in its mode and the audio output opened at the music's own rate (SDL
 * converts).  Nothing with --nosound or --turbo. */
void music_start(void)
{
    SDL_AudioSpec want, have;
    if (P.turbo || P.nosound) return;
    if (!(P.want == SH_MUSIC_GS && music_start_gs(&P.music) == SH_OK)
        && !(P.want == SH_MUSIC_PC98 && music_start_pc98() == SH_OK)
        && !(P.want == SH_MUSIC_CD && music_start_cd() == SH_OK)
        && music_start_fm(&P.music) != SH_OK) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;
    SDL_zero(want);
    want.freq = (int)sh_music_rate(&P.music);
    want.format = AUDIO_S16SYS;
    want.channels = (Uint8)sh_music_channels(&P.music);
    want.samples = 1024;
    want.callback = audio_cb;
    P.audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!P.audio) return;
    SDL_PauseAudioDevice(P.audio, 0);
    P.boot_music = P.music.mode == SH_MUSIC_GS ? &P.music
                 : P.music.alt && P.alt.mode == SH_MUSIC_GS ? &P.alt : NULL;
    if (P.boot_music) P.boot = SDL_CreateThread(music_boot, "gs boot", NULL);
}

void music_end(void)
{
    int i;
    if (P.boot) SDL_WaitThread(P.boot, NULL);
    P.boot = NULL;
    if (P.audio) SDL_CloseAudioDevice(P.audio);
    P.audio = 0;
    sh_music_free(&P.music);
    sh_music_free(&P.alt);
    free(P.rom);
    P.rom = NULL;
    for (i = 0; i < 4; i++) { free(P.nax_file[i]); P.nax_file[i] = NULL; }
}

/* Song n, its file the table's (.M) given by name ("" for none); in GS mode the .MID of the
 * same name, in PC-98 mode the .O (the PC-98 programs' table names them so). */
void music_song_named(int n, const char *song)
{
    char name[20];
    sh_u32 len;
    FILE *f;
    sh_u8 *d;
    strncpy(name, song, 15);
    name[15] = 0;
    P.song = n == SH_SONG_STOP || n == 0 || n == 0xFF || n == -1 ? 0 : n;
    if (P.audio) SDL_LockAudioDevice(P.audio);
    if (n == SH_SONG_STOP) sh_music_stop(&P.music);
    else if (sh_music_song(&P.music, n) && name[0]) {
        int loops = 1;
        if (P.music.mode == SH_MUSIC_CD) {               /* repeated as the FM song is */
            char cd[16];
            d = NULL;
            len = 0;
            if ((f = sh_files_open(&P.game, "", name, "")) != NULL && (d = sh_files_load(f, &len)) != NULL) {
                loops = sh_pmd_song_loops(d, len) != 0;
                free(d);
            }
            d = NULL;
            if (cd_file(name, cd) && (f = sh_files_open(&P.game, "", cd, "")) != NULL) d = sh_files_load(f, &len);
            if (d || !P.music.alt) sh_music_play_cd(&P.music, d, len, loops);
            else {                                      /* no recording: GS (or FM) instead */
                char other[20];
                strcpy(other, name);
                if (P.alt.mode == SH_MUSIC_GS) strcat(other, "ID");   /* START1.M -> START1.MID */
                P.alt.current = (sh_s16)n;
                if ((f = sh_files_open(&P.game, "", other, "")) != NULL && (d = sh_files_load(f, &len)) != NULL) {
                    if (P.alt.mode == SH_MUSIC_GS) sh_music_play_gs(&P.alt, d, len, loops);
                    else sh_music_play(&P.alt, d, len);
                }
                sh_music_play_cd_alt(&P.music);
            }
            free(d);
        } else if (P.music.mode == SH_MUSIC_PC98) {
            size_t k = strlen(name);
            if (k && name[k - 1] == 'M') name[k - 1] = 'O';     /* SS_01.M -> SS_01.O */
            sh_music_play_pc98(&P.music, name);
        } else if (P.music.mode == SH_MUSIC_GS) {           /* loops as the FM song does */
            if ((f = sh_files_open(&P.game, "", name, "")) != NULL && (d = sh_files_load(f, &len)) != NULL) {
                loops = sh_pmd_song_loops(d, len) != 0;
                free(d);
            }
            strcat(name, "ID");                       /* SK_01.M -> SK_01.MID */
        }
        if (P.music.mode != SH_MUSIC_PC98 && P.music.mode != SH_MUSIC_CD
            && (f = sh_files_open(&P.game, "", name, "")) != NULL && (d = sh_files_load(f, &len)) != NULL) {
            if (P.music.mode == SH_MUSIC_GS) sh_music_play_gs(&P.music, d, len, loops);
            else sh_music_play(&P.music, d, len);
            free(d);
        }
    }
    if (P.audio) SDL_UnlockAudioDevice(P.audio);
}

/* The programs' song call (song n of their table; 0, 0xFF, or -1 fade out), or SH_SONG_STOP */
static void music_song(int n)
{
    char name[20];
    if (n == SH_SONG_STOP || n == 0 || n == 0xFF || n == -1
        || !(P.has_front && sh_front_song_file(&P.front, n, name, 15))) name[0] = 0;
    music_song_named(n, name);
}

/* ---- changing the music while the game plays (F1-F4) ---- */

const char *const mode_names[SH_MUSIC_MODES] = { "fm", "gs", "pc98", "cd" };
const char *const mode_titles[SH_MUSIC_MODES] = { "FM", "GS", "PC-98", "CD" };

int mode_of(const char *v)
{
    int i;
    for (i = 0; i < SH_MUSIC_MODES; i++) if (!SDL_strcasecmp(v, mode_names[i])) return i;
    return -1;
}

/* Settings kept with the saves (Saves/<game>/shimai.ini): "music=gs" */
int settings_get(const sh_files *g, const char *key, char *out, int size)
{
    char line[128];
    size_t k = strlen(key);
    int found = 0;
    FILE *f = sh_files_save_named(g, P.base, "shimai.ini", "rb");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char *e = line + strlen(line);
        while (e > line && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0;
        if (!SDL_strncasecmp(line, key, k) && line[k] == '=') {
            SDL_strlcpy(out, line + k + 1, (size_t)size);
            found = 1;
        }
    }
    fclose(f);
    return found;
}

void settings_set(const sh_files *g, const char *key, const char *value)
{
    static const char *const keys[] = { "music" };
    char v[1][64];
    int i;
    FILE *f;
    for (i = 0; i < 1; i++)
        if (!SDL_strcasecmp(keys[i], key)) SDL_strlcpy(v[i], value, sizeof v[i]);
        else if (!settings_get(g, keys[i], v[i], sizeof v[i])) v[i][0] = 0;
    if ((f = sh_files_save_named(g, P.base, "shimai.ini", "wb")) == NULL) return;
    for (i = 0; i < 1; i++) if (v[i][0]) fprintf(f, "%s=%s\n", keys[i], v[i]);
    fclose(f);
}

/* The music mode kept with the saves: -1 if none */
static int settings_music(void)
{
    char v[16];
    return settings_get(&P.game, "music", v, sizeof v) ? mode_of(v) : -1;
}

static void settings_save(void)
{
    settings_set(&P.game, "music", mode_names[P.want]);
}

static void set_title(void)
{
    char title[128];
    if (!P.win) return;
    if (P.audio) sprintf(title, "%s - Shimai Engine - %s music", P.game.title, mode_titles[P.music.mode]);
    else sprintf(title, "%s - Shimai Engine", P.game.title);
    SDL_SetWindowTitle(P.win, title);
}

/* The music in another mode: the song playing starts again in it (if the mode can't play, FM) */
static void music_change(int mode)
{
    int song = P.song;
    if (P.turbo || P.nosound || (P.audio && P.music.mode == mode && P.want == mode)) return;
    music_end();
    P.want = mode;
    music_start();
    settings_save();
    set_title();
    fprintf(stderr, "music: %s%s\n", P.audio ? mode_titles[P.music.mode] : "none",
            P.audio && P.music.mode != mode ? " (the mode asked for can't play)" : "");
    if (song) music_song(song);
}

/* --musicat: the next change of music, when its time has come */
static void music_at(void)
{
    double at;
    char v[8];
    int k = 0;
    if (!P.musicat || !*P.musicat || sscanf(P.musicat, "%lf:", &at) != 1 || P.t < at) return;
    P.musicat = strchr(P.musicat, ':') + 1;
    while (*P.musicat && *P.musicat != ',' && k < 7) v[k++] = *P.musicat++;
    v[k] = 0;
    if (*P.musicat == ',') P.musicat++;
    if (mode_of(v) >= 0) music_change(mode_of(v));
}

/* ---- the display ---- */

static sh_u8 vga8(sh_u8 c4) { sh_u8 v = (sh_u8)(c4 * 4); return (sh_u8)((v << 2) | (v >> 4)); }

static void to_pixels(void)
{
    Uint32 pal[16];
    int i, y, x;
    for (i = 0; i < 16; i++) {
        sh_u8 r = vga8(P.comp.pal[i][0]), g = vga8(P.comp.pal[i][1]), b = vga8(P.comp.pal[i][2]);
        if (P.comp.white) r = g = b = vga8(15);
        pal[i] = 0xFF000000u | ((Uint32)r << 16) | ((Uint32)g << 8) | b;
    }
    /* Display line y shows the screen's line y - SCR_Y + shake: the display start moved down
     * (a shake, the good endings' credits) brings up the lines under the game screen.  The
     * bands: on DOS they show the screen's colour 0 (quirks.md Q10), kept with orig_bugs;
     * otherwise black.  What is drawn there shows (Sakura's opening writes its text's second
     * line in the band below, the endings their credits). */
    for (y = 0; y < DISP_H; y++) {
        int sy = y - SCR_Y + P.comp.shake, band = y < SCR_Y || y >= SCR_Y + SH_SCR_H;
        Uint32 *d = P.pix + (size_t)y * DISP_W;
        const sh_u8 *s;
        if (sy < 0 || sy >= SH_SCR_HX) {
            Uint32 v = band && !P.comp.orig_bugs ? 0xFF000000u : pal[0];
            for (x = 0; x < SH_SCR_W; x++) d[x] = v;
            continue;
        }
        s = P.scr + (size_t)sy * SH_SCR_W;
        for (x = 0; x < SH_SCR_W; x++)
            d[x] = band && !s[x] && !P.comp.orig_bugs ? 0xFF000000u : pal[s[x] & 15];
    }
}

static void present(void)
{
    to_pixels();
    SDL_UpdateTexture(P.tex, NULL, P.pix, DISP_W * 4);
    SDL_RenderClear(P.ren);
    SDL_RenderCopy(P.ren, P.tex, NULL, NULL);
    SDL_RenderPresent(P.ren);
}

/* The game screen (640x400), or with --shot480 the whole display. */
static void save_shot(const char *path)
{
    SDL_Surface *s;
    to_pixels();
    s = P.shot480 ? SDL_CreateRGBSurfaceWithFormatFrom(P.pix, DISP_W, DISP_H, 32, DISP_W * 4,
                                                       SDL_PIXELFORMAT_ARGB8888) :
        SDL_CreateRGBSurfaceWithFormatFrom(P.pix + SCR_Y * DISP_W, SH_SCR_W, SH_SCR_H, 32, DISP_W * 4,
                                          SDL_PIXELFORMAT_ARGB8888);
    if (s) { SDL_SaveBMP(s, path); SDL_FreeSurface(s); }
}

/* ---- input ---- */

static void pump(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: P.quit = 1; break;
        case SDL_KEYDOWN:
            /* the keys the programs read (J_ADV1 0x112C6): Enter or Z = the left button,
             * Esc, X, or Insert = the right one; no key repeat */
            if (e.key.repeat) break;
            switch (e.key.keysym.sym) {
            case SDLK_RETURN: case SDLK_KP_ENTER:
                if (e.key.keysym.mod & KMOD_ALT) {
                    Uint32 fs = SDL_GetWindowFlags(P.win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(P.win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                } else { P.key = K_GO; P.in.go = 1; }
                break;
            case SDLK_z: P.key = K_GO; P.in.go = 1; break;
            case SDLK_ESCAPE: case SDLK_x: case SDLK_INSERT: P.key = K_BACK; P.in.cancel = 1; break;
            case SDLK_UP: P.key = K_UP; P.in.up = 1; break;
            case SDLK_DOWN: P.key = K_DOWN; P.in.down = 1; break;
            case SDLK_LEFT: P.key = K_LEFT; P.in.first = 1; break;
            case SDLK_RIGHT: P.key = K_RIGHT; P.in.last = 1; break;
            case SDLK_F1: music_change(SH_MUSIC_FM); break;
            case SDLK_F2: music_change(SH_MUSIC_GS); break;
            case SDLK_F3: music_change(SH_MUSIC_PC98); break;
            case SDLK_F4: music_change(SH_MUSIC_CD); break;
            }
            break;
        case SDL_MOUSEMOTION:
            P.in.moved = 1; P.in.x = (sh_s16)e.motion.x; P.in.y = (sh_s16)(e.motion.y - SCR_Y);
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (e.button.button == SDL_BUTTON_LEFT) {
                P.key = K_GO; P.in.go = 1; P.clickx = e.button.x; P.clicky = e.button.y - SCR_Y;
            } else if (e.button.button == SDL_BUTTON_RIGHT) { P.key = K_BACK; P.in.cancel = 1; }
            break;
        }
    }
    P.in.skip = (SDL_GetModState() & KMOD_CTRL) != 0;
}

/* ---- the clock ----
 * Game time follows the real clock.  If the game falls more than 0.1 s behind (a slow load,
 * the window being dragged), the lost time is dropped rather than raced through. */

static double real_now(void) { return (double)(SDL_GetPerformanceCounter() - P.t0) / P.freq; }

/* For tests (--frames): the whole display as it is at game time t, as DIR/tSSSS.mmm.bmp. */
static void dump_frame(double t)
{
    char path[1100];
    int shot480 = P.shot480;
    sprintf(path, "%s/t%08.3f.bmp", P.fdir, t);
    P.shot480 = 1;
    save_shot(path);
    P.shot480 = shot480;
}

static int advance(double t1)
{
    for (;;) {
        double now, lim;
        pump();
        if (P.quit) return 0;
        now = P.turbo ? t1 : real_now();               /* --turbo: no waiting, for tests */
        if (now - P.t > 0.1 && !P.turbo) { P.t0 += (Uint64)((now - P.t) * P.freq); now = P.t; }
        lim = now < t1 ? now : t1;
        for (;;) {
            double nt = (P.ticks + 1) / P.game.hz;
            while (P.fdir[0] && P.fnext <= lim && P.fnext < nt && P.fnext <= P.fend) {
                dump_frame(P.fnext);
                P.fnext += P.fstep;
            }
            if (nt > lim) break;
            P.ticks++;
            sh_comp_tick(&P.comp, P.ticks);
            sh_comp_icon_tick(&P.comp, P.ticks);
        }
        if (lim > P.t) P.t = lim;
        music_at();
        if (P.autoplay && P.t >= P.auto_end) return 0;
        if (P.t >= t1) return 1;
        if (P.turbo) continue;
        present();                      /* waits for the display when vsync is on */
        SDL_Delay(1);
    }
}

static int run_transition(void)
{
    if (P.comp.orig_bugs) {            /* the FM driver's timer count, for delay() (quirks.md Q25) */
        if (P.audio) SDL_LockAudioDevice(P.audio);
        P.comp.pit_count = P.music.on && P.music.mode == SH_MUSIC_FM && P.music.pmd ? P.music.pmd->pit_reload : 0;
        if (P.audio) SDL_UnlockAudioDevice(P.audio);
    }
    while (sh_comp_busy(&P.comp)) {
        sh_s32 v = sh_comp_step(&P.comp);
        if (v == SH_WAIT_TICK) {
            double t0 = P.t;
            if (!advance((P.ticks + 1) / P.game.hz + 1e-9)) return 0;
            sh_comp_waited(&P.comp, (sh_u32)((P.t - t0) * 1e6));
        }
        else if (v > 0 && !advance(P.t + v / 1e6)) return 0;
    }
    return 1;
}

/* Wait for a key (or, playing by itself, keysecs). */
static int wait_key(void)
{
    double until = P.t + P.keysecs;
    P.key = K_NONE;
    for (;;) {
        if (!advance(P.t + 0.005)) return 0;
        if (P.autoplay ? P.t >= until : P.key == K_GO) return 1;
        if (!P.autoplay) P.key = K_NONE;
    }
}

/* Sakura's CDATA.000 (T_ADV1 0x9592): read at start-up, made (all 0) if missing; kept with
 * the saves, as the program keeps it in TMP / TEMP / C:\ with them. */
static void cdata_io(int write)
{
    FILE *f = sh_files_save_named(&P.game, P.base, "CDATA.000", write ? "wb" : "rb");
    if (!f) { if (!write) memset(P.cdata, 0, sizeof P.cdata); return; }
    if (write) fwrite(P.cdata, 1, sizeof P.cdata, f);
    else if (fread(P.cdata, 1, sizeof P.cdata, f) != sizeof P.cdata) memset(P.cdata, 0, sizeof P.cdata);
    fclose(f);
}

/* ---- the stand-in choice menu ----
 * Drawn in the text box with the game's font: 4 columns of 16 characters by 4 lines, the
 * current entry marked with '>'.  To be replaced by each program's own menus. */

#define MENU_MAX 64

typedef struct { int verb, subj; } option;

static int list_options(option *o)
{
    int v, s, n = 0;
    for (v = 0; v < P.vm.sc.nverbs; v++) {
        if (!sh_vm_verb_on(&P.vm, v)) continue;
        if (!P.vm.sc.nsubj[v] && n < MENU_MAX) { o[n].verb = v; o[n].subj = -1; n++; }
        for (s = 0; s < P.vm.sc.nsubj[v]; s++)
            if (sh_vm_subj_on(&P.vm, v, s) && n < MENU_MAX) { o[n].verb = v; o[n].subj = s; n++; }
    }
    return n;
}

static void menu_draw(const sh_u8 *under, const char labels[][17], int n, int cur)
{
    int i, y, first = cur / 16 * 16;
    for (y = 0; y < SH_BOX_H; y++)
        memcpy(P.scr + (size_t)(SH_BOX_Y + y) * SH_SCR_W + SH_BOX_X, under + y * SH_BOX_W, SH_BOX_W);
    for (i = first; i < n && i < first + 16; i++) {
        char cell[17];
        int k = i - first, len;
        sprintf(cell, "%c%-15.15s", i == cur ? '>' : ' ', labels[i]);
        len = (int)strlen(cell);
        sh_comp_text(&P.comp, SH_T_PRINT, (k / 4) * 16, k % 4, cell, len);
    }
}

/* Offer labels[0..n-1]; the index picked, -1 to go back, -2 to quit. */
static int menu(const char labels[][17], int n)
{
    sh_u8 under[SH_BOX_W * SH_BOX_H];
    int y, cur = 0, r = -2;
    for (y = 0; y < SH_BOX_H; y++)
        memcpy(under + y * SH_BOX_W, P.scr + (size_t)(SH_BOX_Y + y) * SH_SCR_W + SH_BOX_X, SH_BOX_W);
    menu_draw(under, labels, n, cur);
    P.key = K_NONE;
    for (;;) {
        int k;
        if (!advance(P.t + 0.005)) break;
        k = P.key; P.key = K_NONE;
        if (k == K_NONE) continue;
        if (k == K_GO && P.clickx >= 0) {             /* a click: only on an entry */
            int c = (P.clickx - SH_BOX_X) / 128, row = (P.clicky - SH_BOX_Y) / 16;
            int in = P.clickx >= SH_BOX_X && P.clicky >= SH_BOX_Y && c <= 3 && row <= 3;
            int i = cur / 16 * 16 + c * 4 + row;
            P.clickx = -1;
            if (!in || i >= n) continue;
            r = i; break;
        }
        if (k == K_GO) { r = cur; break; }
        if (k == K_BACK) { r = -1; break; }
        if (k == K_UP && cur > 0) cur--;
        if (k == K_DOWN && cur < n - 1) cur++;
        if (k == K_LEFT) cur = cur >= 4 ? cur - 4 : 0;
        if (k == K_RIGHT) cur = cur + 4 < n ? cur + 4 : n - 1;
        menu_draw(under, labels, n, cur);
    }
    for (y = 0; y < SH_BOX_H; y++)
        memcpy(P.scr + (size_t)(SH_BOX_Y + y) * SH_SCR_W + SH_BOX_X, under + y * SH_BOX_W, SH_BOX_W);
    return r;
}

static int choose(void)
{
    option o[MENU_MAX], sub[MENU_MAX];
    static char labels[MENU_MAX][17];
    int verbs[MENU_MAX], nv = 0, n = list_options(o), i, j;
    if (!n) { fail("The script offers no choices."); return 0; }
    if (P.autoplay) {                                  /* as shrender picks */
        if (!advance(P.t + P.keysecs)) return 0;
        i = sh_pick(n);
        sh_vm_choose(&P.vm, o[i].verb, o[i].subj);
        return 1;
    }
    for (i = 0; i < n; i++) {                          /* the verbs, once each */
        for (j = 0; j < nv && verbs[j] != o[i].verb; j++) ;
        if (j == nv) verbs[nv++] = o[i].verb;
    }
    for (;;) {
        int v, ns = 0, pick;
        for (i = 0; i < nv; i++) {
            strncpy(labels[i], sh_script_str(&P.vm.sc, P.vm.sc.verb[verbs[i]]), 16);
            labels[i][16] = 0;
        }
        P.clickx = -1;
        pick = menu((const char (*)[17])labels, nv);
        if (pick == -2) return 0;
        if (pick < 0) continue;
        v = verbs[pick];
        for (i = 0; i < n; i++)
            if (o[i].verb == v) sub[ns++] = o[i];
        if (ns == 1 && sub[0].subj < 0) { sh_vm_choose(&P.vm, v, -1); return 1; }
        for (i = 0; i < ns; i++) {
            strncpy(labels[i], sub[i].subj < 0 ? sh_script_str(&P.vm.sc, P.vm.sc.verb[v])
                                               : sh_script_str(&P.vm.sc, P.vm.sc.subj[v][sub[i].subj]), 16);
            labels[i][16] = 0;
        }
        P.clickx = -1;
        pick = menu((const char (*)[17])labels, ns);
        if (pick == -2) return 0;
        if (pick < 0) continue;
        sh_vm_choose(&P.vm, v, sub[pick].subj);
        return 1;
    }
}

/* ---- the game ---- */

static int game_menu(void);

/* Run one of the front end's sequences that needs no menu (an ending) to its SH_FE_DONE:
 * 1 done, 0 quit. */
static int run_front(void)
{
    int r;
    memset(&P.in, 0, sizeof P.in);
    for (;;) {
        r = sh_front_run(&P.front, P.ticks, &P.in);
        P.in.moved = P.in.go = P.in.cancel = P.in.up = P.in.down = P.in.first = P.in.last = 0;
        if (r == SH_FE_DONE) return 1;
        if (r == SH_FE_SONG) { music_song(P.front.arg); continue; }
        if (r == SH_FE_TRANS) { if (!run_transition()) return 0; continue; }
        if (r == SH_FE_KEY) {
            sh_comp_icon_start(&P.comp);
            if (!wait_key()) return 0;
            sh_comp_icon_end(&P.comp);
            continue;
        }
        if (!advance((P.ticks + 1) / P.game.hz)) return 0;
    }
}

/* The other endings (vm.arg: 0 the scripts' 10, 255 a v2 script's 0F), as each program ends
 * them; 2: the title again (the runner's 0x58), 0: quit. */
static int other_ending(int arg)
{
    int how, r;
    if (P.autoplay) fprintf(stderr, "ending %d at %.3f s\n", arg, P.t);
    if (!P.has_front) return 2;
    if (P.front.game == SH_FRONT_SAKURA) how = SH_OVER_WHITE;          /* bad endings, 0xE7EE */
    else if (P.front.game == SH_FRONT_3SIS) how = arg ? SH_OVER_WHITE_LONG : SH_OVER_BLACK;
    else if (!arg) return 2;  /* Runaway City: its game over goes straight to the title (MEI
                                 0xD05C); its ending (0F) is the credits (0xDA81) */
    else how = -1;
    if (how < 0) sh_front_credits(&P.front, P.vm.box_open);
    else sh_front_game_over(&P.front, how);
    SDL_ShowCursor(SDL_DISABLE);
    r = run_front();
    SDL_ShowCursor(SDL_ENABLE);
    return r ? 2 : 0;
}

/* Sakura's good ending n (T_ADV1 0xF713): marked in CDATA.000, then the program's own
 * sequence (sh_front_ending) with the epilogue OVL/ENDINGn.OVL.  2: the title again. */
static int good_ending(int n)
{
    const char *want;
    cdata_io(0);
    P.cdata[50 + n] = '3';
    cdata_io(1);
    if (P.autoplay) fprintf(stderr, "good ending %d at %.3f s\n", n, P.t);
    if (!P.has_front || n > 8) return 2;               /* the program's table has eight */
    sh_front_ending(&P.front, n, P.name);
    if ((want = sh_front_file(&P.front)) != NULL) {
        sh_u32 len = 0;
        FILE *g = sh_files_open(&P.game, "OVL/", want, "");
        free(P.front_file);                            /* the opening's narration: run once */
        P.front_file = g ? sh_files_load(g, &len) : NULL;
        sh_front_give_file(&P.front, P.front_file, P.front_file ? len : 0);
    }
    SDL_ShowCursor(SDL_DISABLE);
    n = run_front();
    SDL_ShowCursor(SDL_ENABLE);
    return n ? 2 : 0;
}

/* 1: the game stopped (quit); 2: the game is over, back to the title */
static int play(void)
{
    int ev, i;
    for (;;) {
        ev = sh_vm_run(&P.vm);
        switch (ev) {
        case SH_EV_SCRIPT: {
            sh_u32 len;
            FILE *f = sh_files_open(&P.game, "OVL/", P.vm.want, "");
            char msg[128];
            if (P.first_script) P.first_script = 0;     /* the game state's +4 (0xCAF9) */
            else P.new_script = 1;
            if (!f) { sprintf(msg, "The script %s is missing.", P.vm.want); fail(msg); return 0; }
            free(P.script);
            P.script = sh_files_load(f, &len);
            P.vm.fix_text = !P.comp.orig_bugs;                 /* typing slips put right (quirks.md Q27) */
            if (P.script && P.vm.fix_text) sh_script_fix(P.vm.want, P.script, len);
            if (!P.script || sh_vm_enter(&P.vm, P.script, len, P.game.ver) != SH_OK) {
                sprintf(msg, "%s: %s", P.vm.want, P.vm.err ? P.vm.err : "can't be read"); fail(msg); return 0;
            }
            break;
        }
        case SH_EV_TEXT:
            sh_comp_text(&P.comp, P.vm.t_op, P.vm.t_col, P.vm.t_row, P.vm.t_str, P.vm.t_len);
            break;
        case SH_EV_WAITKEY:
            sh_comp_icon_start(&P.comp);
            if (!wait_key()) return 0;
            sh_comp_icon_end(&P.comp);
            sh_vm_key(&P.vm);
            break;
        case SH_EV_CHOICE:
            if (P.front_menus && !(P.autoplay && !P.menukeys)) {   /* the program's own menus */
                int r = game_menu();
                if (r != 1) return r ? 2 : 0;
            } else if (!choose()) return 0;
            break;
        case SH_EV_GFX: {
            const sh_gfxcmd *g = &P.vm.gfx;
            switch (g->kind) {
            case SH_G_SET: case SH_G_STASH_SAVE: case SH_G_STASH_LOAD:
                sh_comp_v3(&P.comp, g->raw, g->rawlen); break;
            case SH_G_BLACKOUT: sh_comp_blackout(&P.comp, g->style, 0x0A); break;
            case SH_G_ANIM_LOAD: sh_comp_anim(&P.comp, 1, g->slot, g->x, g->y, g->name); break;
            case SH_G_ANIM_SHOW: sh_comp_anim(&P.comp, 3, g->slot, 0, 0, ""); break;
            case SH_G_ANIM_STOP: sh_comp_anim(&P.comp, g->parts ? 5 : 4, 0, 0, 0, ""); break;
            case SH_G_SHOW: case SH_G_FIRST:
                P.pic_entry = g->index;                  /* the game state's +2 (0xBBE8) */
                sh_comp_v2_show(&P.comp, &P.vm.sc, g->index); break;
            case SH_G_ADD: sh_comp_v2_pending(&P.comp, g->index); break;
            }
            if (!run_transition()) return 0;
            break;
        }
        case SH_EV_PAUSE:
            if (!advance(P.t + P.vm.arg * 10 / P.game.hz)) return 0;
            break;
        case SH_EV_EFFECT:
            for (i = 0; i < P.vm.arg; i++) {
                if (P.vm.arg2 == SH_FX_FLASH) {
                    sh_comp_flash(&P.comp, 1); if (!advance(P.t + 0.010)) return 0;
                    sh_comp_flash(&P.comp, 0); if (!advance(P.t + 0.010)) return 0;
                } else {
                    P.comp.shake = 16; if (!advance(P.t + 10 / P.game.hz)) return 0;
                    P.comp.shake = 0;  if (!advance(P.t + 10 / P.game.hz)) return 0;
                }
            }
            break;
        case SH_EV_SONG:
            music_song(P.vm.arg);
            break;
        case SH_EV_ENDING:
            if (P.game.ver == 3 && P.vm.arg >= 1 && P.vm.arg < 50)    /* Sakura 0F n (0xCDF1): */
                return good_ending(P.vm.arg);          /* then the game is over (0x58) */
            return other_ending(P.vm.arg);
        case SH_EV_DONE:
            wait_key();
            return 0;
        case SH_EV_ERROR:
            fail(P.vm.err ? P.vm.err : "The script machine stopped.");
            return 0;
        }
    }
}

/* A DOS-format save (doc/frontend.md, 538 bytes): the 256 globals, the 22-byte game state
 * (the script's name at +6), two words.  The script starts again from its beginning with
 * those globals, as the program's does.  1 when loaded. */
#define SAVE_SIZE 538
static int load_save(int slot)
{
    sh_u8 d[SAVE_SIZE];
    char name[SH_NAME_LEN];
    FILE *f = sh_files_save(&P.game, P.base, slot, "rb");
    size_t n;
    int i;
    if (!f) return 0;
    n = fread(d, 1, sizeof d, f);
    fclose(f);
    if (n != sizeof d || d[512 + 6] == 0) return 0;
    for (i = 0; i < 11 && i < SH_NAME_LEN - 1 && d[512 + 6 + i] && d[512 + 6 + i] != '.'; i++)
        name[i] = (char)d[512 + 6 + i];
    name[i] = 0;
    sh_vm_init(&P.vm, name, P.rnd);
    strcpy(P.vm.names[0], P.name);
    for (i = 0; i < 256; i++) P.vm.global[i] = (sh_s16)(d[i * 2] | (d[i * 2 + 1] << 8));
    P.state0 = (sh_s16)(d[512] | (d[513] << 8));        /* the game state's first word */
    P.new_script = d[512 + 4] | d[512 + 5];             /* +4: a script entered since a menu */
    P.first_script = 1;
    P.pic_entry = 0;
    return 1;
}

/* Save in slot n as the program does (0xA24:0x6): the globals, the game state (+0, +2 the
 * picture-list entry last shown, +4 cleared by the menu, +6 the script's name), [0x498] (0),
 * [0x25A] (music off: 0). */
static int write_save(int slot)
{
    sh_u8 d[SAVE_SIZE];
    FILE *f;
    int i;
    const char *s = P.vm.cur;
    memset(d, 0, sizeof d);
    for (i = 0; i < 256; i++) { d[i * 2] = (sh_u8)P.vm.global[i]; d[i * 2 + 1] = (sh_u8)((sh_u16)P.vm.global[i] >> 8); }
    d[512] = (sh_u8)P.state0; d[513] = (sh_u8)((sh_u16)P.state0 >> 8);
    d[514] = (sh_u8)P.pic_entry; d[515] = (sh_u8)((sh_u16)P.pic_entry >> 8);
    for (i = 0; i < 11 && s[i]; i++) d[518 + i] = (sh_u8)s[i];
    if (!strchr(s, '.') && i + 4 <= 15) memcpy(d + 518 + i, ".OVL", 4);   /* as the scripts name it */
    f = sh_files_save(&P.game, P.base, slot, "wb");
    if (!f) return 0;
    i = fwrite(d, 1, sizeof d, f) == sizeof d;
    fclose(f);
    return i;
}

/* Playing by itself: the --menukeys for the program's menus, one every keysecs (or "go"). */
static void menu_autokey(double *since)
{
    if (*since < 0) *since = P.t;
    if (P.t - *since >= P.keysecs) {
        const char *k = P.menukeys ? P.menukeys : "go";
        while (*k == ' ') k++;
        if (P.menukeys && !*k) { P.auto_end = P.t; return; }   /* used up: stop (and --shot) */
        if (!*k) k = "go";
        if (!strncmp(k, "down", 4)) P.in.down = 1;
        else if (!strncmp(k, "up", 2)) P.in.up = 1;
        else if (!strncmp(k, "first", 5)) P.in.first = 1;
        else if (!strncmp(k, "last", 4)) P.in.last = 1;
        else if (!strncmp(k, "cancel", 6)) P.in.cancel = 1;
        else P.in.go = 1;
        while (*k && *k != ' ') k++;
        if (P.menukeys) P.menukeys = k;
        *since = P.t;
    }
}

/* 3SIS's in-game menus (sh_front_choice): 1 go on, 0 quit, 2 the game is over (QUIT GAME). */
static int game_menu(void)
{
    double since = -1;
    int r;
    sh_front_choice(&P.front, &P.vm, P.new_script);
    P.new_script = 0;
    SDL_ShowCursor(SDL_DISABLE);
    memset(&P.in, 0, sizeof P.in);
    for (;;) {
        if (P.autoplay && sh_front_in_menu(&P.front)) menu_autokey(&since);
        r = sh_front_run(&P.front, P.ticks, &P.in);
        P.in.moved = P.in.go = P.in.cancel = P.in.up = P.in.down = P.in.first = P.in.last = 0;
        if (r == SH_FE_DONE) {
            since = -1;
            switch (P.front.result) {
            case SH_GM_PICK:
                if (sh_vm_choose(&P.vm, P.front.arg, P.front.arg2) == SH_OK) { r = 1; goto out; }
                break;                                   /* no such choice: the verbs again */
            case SH_GM_SAVE:
                write_save(P.front.arg);
                break;
            case SH_GM_LOAD:
                if (load_save(P.front.arg)) { r = 1; goto out; }
                break;
            case SH_GM_QUIT:
                r = 2; goto out;
            }
            sh_front_choice_again(&P.front);
            continue;
        }
        if (r != SH_FE_RUN) continue;
        if (!advance((P.ticks + 1) / P.game.hz)) { r = 0; goto out; }
    }
out:
    SDL_ShowCursor(SDL_ENABLE);
    return r;
}

/* The program's own start-up and title (sh_front).
 * 1: play the game; 0: quit. */
static int run_title(void)
{
    double menu_since = -1;
    int r, go_on = 1, prologue = 0;
    if (!P.has_front) return 1;                         /* no program read */
    sh_front_title(&P.front);
    sh_vm_init(&P.vm, P.game.first, P.rnd);             /* the title clears the globals */
    strcpy(P.vm.names[0], P.name);
    P.state0 = 0; P.new_script = 0; P.first_script = 1; P.pic_entry = 0;
    SDL_ShowCursor(SDL_DISABLE);                        /* the program draws its own pointer */
    memset(&P.in, 0, sizeof P.in);
    for (;;) {
        if (P.autoplay && sh_front_in_menu(&P.front)) menu_autokey(&menu_since);
        r = sh_front_run(&P.front, P.ticks, &P.in);
        P.in.moved = P.in.go = P.in.cancel = P.in.up = P.in.down = P.in.first = P.in.last = 0;
        if (r == SH_FE_SONG) { music_song(P.front.arg); continue; }
        if (r == SH_FE_TRANS) {
            if (!run_transition()) { go_on = 0; break; }
            continue;
        }
        if (r == SH_FE_KEY) {                            /* T_ADV1 0xC6BC */
            sh_comp_icon_start(&P.comp);
            if (!wait_key()) { go_on = 0; break; }
            sh_comp_icon_end(&P.comp);
            continue;
        }
        if (r == SH_FE_DONE) {
            if (prologue) break;                         /* then SK_101 */
            if (P.front.game == SH_FRONT_SAKURA) {       /* T_ADV1's main loop (0x9BAD) */
                if (P.front.result == SH_TITLE_NEW) break;
                if (P.front.result == SH_TITLE_END) { go_on = 0; break; }
                if (P.front.result == SH_TITLE_INTRO) {  /* CHARACTER INTRO (0xE80C), PUSH2 */
                    cdata_io(0);
                    sh_comp_set_icon(&P.comp, "PUSH2", P.game.icon_seq, P.game.icon_n);
                    sh_front_intro(&P.front, P.cdata);
                    menu_since = -1;
                    continue;
                }
                if (P.front.result == SH_INTRO_BACK || P.front.result == SH_INTRO_PLAY) {
                    sh_comp_set_icon(&P.comp, "PUSH", P.game.icon_seq, P.game.icon_n);
                    if (P.front.result == SH_INTRO_PLAY) {   /* LOOK BACK (0x9B7F) */
                        sh_vm_init(&P.vm, P.front.play, P.rnd);
                        strcpy(P.vm.names[0], P.name);
                        break;
                    }
                    sh_front_title(&P.front);
                    continue;
                }
                if (P.front.result == SH_TITLE_LOAD && load_save(P.front.arg)) break;
                sh_front_menu_again(&P.front);           /* no such save: the menu again */
                menu_since = -1;
                continue;
            }
            if (P.front.game == SH_FRONT_RUNAWAY) {      /* MEI's main loop (0x992E): no prologue */
                if (P.front.result == SH_TITLE_NEW) break;
                if (P.front.result == SH_TITLE_END) { go_on = 0; break; }
                if (P.front.result == SH_TITLE_LOAD && load_save(P.front.arg)) break;
                sh_front_menu_again(&P.front);           /* no such save: the title menu */
                menu_since = -1;
                continue;
            }
            if (P.front.result == SH_TITLE_NEW) {        /* New Game: the prologue first */
                sh_front_prologue(&P.front);
                prologue = 1;
                continue;
            }
            if (P.front.result == SH_TITLE_END) { go_on = 0; break; }
            if (P.front.result == SH_TITLE_LOAD && load_save(P.front.arg)) break;
            sh_front_menu_again(&P.front);               /* no such save: the title menu */
            menu_since = -1;
            continue;
        }
        if (!advance((P.ticks + 1) / P.game.hz)) { go_on = 0; break; }
    }
    sh_comp_anims_free(&P.comp);                        /* the title's (MEI 0x99B8) */
    SDL_ShowCursor(SDL_ENABLE);
    return go_on;
}

/* The game's folder tidied (sh_tidy); what was done in Saves/<game>/tidy.txt */
static void tidy_note(void *ctx, int v, const char *path, const char *why, int failed)
{
    FILE **log = (FILE **)ctx;
    if (v == SH_CLEAN_LEAVE) return;
    if (!*log && (*log = sh_files_save_named(&P.game, P.base, "tidy.txt", "a")) == NULL) return;
    fprintf(*log, "%s %s: %s\n", failed ? (v == SH_CLEAN_MOVE ? "NOT moved" : "NOT removed")
                                        : v == SH_CLEAN_MOVE ? "moved" : "removed", path, why);
}

static void tidy_game(void)
{
    static const char *const own[] = { "PMDIBM.COM", NULL };   /* the player's, beside it */
    char a[1024], b[1024];
    int here = 0;
    FILE *log = NULL;
    sh_tidy_result r;
#ifdef _WIN32
    here = _fullpath(a, P.game.dir, sizeof a) && _fullpath(b, P.base, sizeof b);
#else
    {   /* realpath's own buffer: a given one must hold PATH_MAX (glibc stops the program if not) */
        char *ra = realpath(P.game.dir, NULL), *rb = realpath(P.base, NULL);
        here = ra && rb;
        if (here) { snprintf(a, sizeof a, "%s", ra); snprintf(b, sizeof b, "%s", rb); }
        free(ra); free(rb);
    }
#endif
    if (here) {
        size_t n = strlen(a), m = strlen(b);
        while (n && (a[n - 1] == '/' || a[n - 1] == '\\')) a[--n] = 0;
        while (m && (b[m - 1] == '/' || b[m - 1] == '\\')) b[--m] = 0;
        here = !SDL_strcasecmp(a, b);
    }
    sh_tidy(P.game.dir, SH_FOR_DESKTOP, 1, here ? own : NULL, tidy_note, &log, &r);
    if (log) fclose(log);
}

/* A game's folder in Shimai Engine's own folder, or the current one (the way it was first
 * used: shimai.exe put in a game's folder) */
static int game_here(char *dir, size_t size)
{
    sh_files *g = (sh_files *)malloc(sizeof *g);
    int ok = 0;
    if (!g) return 0;
    if (P.base[0] && sh_files_open_game(g, P.base) == SH_OK) { SDL_strlcpy(dir, P.base, size); ok = 1; }
    else if (sh_files_open_game(g, ".") == SH_OK) { SDL_strlcpy(dir, ".", size); ok = 1; }
    free(g);
    return ok;
}

/* The game's state cleared, for another game (or the same again) */
static void game_reset(void)
{
    memset(&P.game, 0, sizeof P.game);
    memset(&P.vm, 0, sizeof P.vm);
    memset(&P.comp, 0, sizeof P.comp);
    memset(&P.front, 0, sizeof P.front);
    memset(&P.in, 0, sizeof P.in);
    memset(P.cdata, 0, sizeof P.cdata);
    P.font = P.script = P.front_file = P.exe = NULL;
    P.has_front = P.front_menus = 0;
    P.state0 = P.pic_entry = 0;
    P.new_script = P.first_script = 0;
    P.t = 0; P.ticks = 0;
    P.quit = 0; P.key = K_NONE;
    P.song = 0;
}

/* The bundled font (JAST.FNT beside Shimai Engine), for a game folder without its own */
static sh_u8 *own_font(sh_u32 *len)
{
    char path[sizeof P.base + 16];
    FILE *f;
    sprintf(path, "%sJAST.FNT", P.base);
    f = fopen(path, "rb");
    return f ? sh_files_load(f, len) : NULL;
}

int run_game(const char *dir)
{
    sh_gfx_host host;
    sh_u32 len;
    FILE *f;
    game_reset();
    if (sh_files_open_game(&P.game, dir) != SH_OK) {
        fail("No game found in that folder.\n\nShimai Engine plays Season of the Sakura, "
             "The Three Sisters' Story, and Runaway City.");
        return 1;
    }
    strcpy(P.name, P.game.hero[0] ? P.game.hero : "Hero");   /* the program's own %001 */
    if (!P.keep_files) tidy_game();
    P.want = P.music_arg >= 0 ? P.music_arg : settings_music();   /* --music, or the last choice */
    if (P.want < 0) P.want = SH_MUSIC_FM;
    music_start();                                     /* first: GS powers on meanwhile */
    set_title();

    /* the engine */
    P.rnd = P.seed;
    sh_pick_seed(P.seed);
    sh_files_gfx_host(&P.game, &host);
    sh_comp_init(&P.comp, P.game.ver, &host, P.scr, P.bufa, P.bufb, &P.rnd);
    P.comp.orig_bugs = getenv("SH_ORIGINAL_BUGS") != NULL;   /* as the DOS programs, for comparisons */
    f = sh_files_open(&P.game, "", "JAST.FNT", "");
    P.font = f ? sh_files_load(f, &len) : own_font(&len);
    if (P.font && len >= 4096) sh_comp_set_font(&P.comp, P.font);
    sh_comp_set_icon(&P.comp, "PUSH", P.game.icon_seq, P.game.icon_n);
    sh_vm_init(&P.vm, P.game.first, P.rnd);
    strcpy(P.vm.names[0], P.name);                     /* %001 */

    P.first_script = 1;
    f = sh_files_open(&P.game, "", P.game.program, "");  /* the program's own parts */
    if (f && (P.exe = sh_files_load(f, &len)) != NULL) {
        const char *want;
        sh_front_init(&P.front, &P.comp, P.exe, len, P.game.data);
        P.has_front = 1;
        P.front_menus = 1;                              /* every game's own menus */
        if ((want = sh_front_file(&P.front)) != NULL) {   /* Sakura: the narration */
            FILE *g = sh_files_open(&P.game, "OVL/", want, "");
            P.front_file = g ? sh_files_load(g, &len) : NULL;
            sh_front_give_file(&P.front, P.front_file, P.front_file ? len : 0);
        }
    }

    P.freq = (double)SDL_GetPerformanceFrequency();
    P.t0 = SDL_GetPerformanceCounter();
    P.clickx = -1;
    for (;;) {                                          /* QUIT GAME: the start-up again */
        if (!P.no_title && !run_title()) break;
        if (P.game.ver == 2) sh_comp_set_frame(&P.comp, P.game.frame);
        sh_comp_draw_frame(&P.comp);
        if (play() != 2 || P.no_title) break;
        sh_comp_anims_free(&P.comp);                    /* the scene's, as the scripts' end does
                                                           (J_ADV1 0xC13:0x8F3 -> 0xCB9:0x33B) */
        music_song(0);                                  /* and the music faded out: song 0 (T_ADV1
                                                           0x9BF2, J_ADV1 0x9BEA, MEI 0x99EB) */
    }

    if (P.shot) save_shot(P.shot);
    music_end();
    if (P.has_front) sh_front_free(&P.front);
    free(P.exe); free(P.front_file);
    sh_comp_free(&P.comp);
    free(P.script); free(P.font);
    game_reset();
    return !P.quit;
}

int main(int argc, char **argv)
{
    int i;
    const char *dir = NULL;
    char here[1024];

    P.keysecs = 3;
    P.seed = 1;
    P.music_arg = -1;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (a[0] != '-' || a[1] != '-') { if (!dir) dir = a; continue; }
        if (!strcmp(a, "--no-title")) { P.no_title = 1; continue; }
        if (!strcmp(a, "--no-logo")) { P.no_logo = 1; continue; }
        if (!strcmp(a, "--turbo")) { P.turbo = 1; continue; }
        if (!strcmp(a, "--nosound")) { P.nosound = 1; continue; }
        if (!strcmp(a, "--keep-files")) { P.keep_files = 1; continue; }
        if (!v) break;
        i++;
        if (!strcmp(a, "--music")) { P.music_arg = mode_of(v); if (P.music_arg < 0) P.music_arg = SH_MUSIC_FM; }
        else if (!strcmp(a, "--autoplay")) { P.autoplay = 1; P.auto_end = atof(v); }
        else if (!strcmp(a, "--seed")) P.seed = (unsigned)strtoul(v, NULL, 0);
        else if (!strcmp(a, "--keysecs")) P.keysecs = atof(v);
        else if (!strcmp(a, "--shot")) P.shot = v;
        else if (!strcmp(a, "--shot480")) { P.shot = v; P.shot480 = 1; }
        else if (!strcmp(a, "--menukeys")) P.menukeys = v;
        else if (!strcmp(a, "--musicat")) P.musicat = v;
        else if (!strcmp(a, "--add")) P.add_arg = v;
        else if (!strcmp(a, "--frames")) {
            const char *c1 = strchr(v, ',');
            double fps = 0;
            if (c1 && (size_t)(c1 - v) < sizeof P.fdir) {
                memcpy(P.fdir, v, (size_t)(c1 - v));
                if (sscanf(c1 + 1, "%lf,%lf,%lf", &P.fnext, &P.fend, &fps) != 3 || fps <= 0) P.fdir[0] = 0;
                else P.fstep = 1 / fps;
            }
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) { fail(SDL_GetError()); return 1; }
    {
        char *b = SDL_GetBasePath();                     /* saves go beside Shimai Engine */
        if (b) { strncpy(P.base, b, sizeof P.base - 1); SDL_free(b); }
#ifdef __APPLE__
        {   /* in Shimai.app, SDL gives .../Shimai.app/Contents/Resources/: use the app's own
             * folder, so Games, Saves, ROMs, and the bundled files sit beside it, as on Windows */
            static const char tail[] = ".app/Contents/Resources/";
            size_t n = strlen(P.base), t = sizeof tail - 1;
            if (n > t && !strcmp(P.base + n - t, tail)) {
                char *s;
                P.base[n - t] = 0;                            /* .../Shimai */
                if ((s = strrchr(P.base, '/')) != NULL) s[1] = 0;   /* .../ */
            }
        }
#endif
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    {
        SDL_DisplayMode dm;
        int scale = 2;
        if (SDL_GetDesktopDisplayMode(0, &dm) == 0)
            while (scale > 1 && (DISP_W * scale > dm.w - 64 || DISP_H * scale > dm.h - 96)) scale--;
        P.win = SDL_CreateWindow("Shimai Engine", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                 DISP_W * scale, DISP_H * scale, SDL_WINDOW_RESIZABLE);
    }
    if (!P.win) { fail(SDL_GetError()); SDL_Quit(); return 1; }
    P.ren = SDL_CreateRenderer(P.win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!P.ren) P.ren = SDL_CreateRenderer(P.win, -1, 0);
    if (!P.ren) { fail(SDL_GetError()); SDL_Quit(); return 1; }
    SDL_RenderSetLogicalSize(P.ren, DISP_W, DISP_H);
    SDL_SetRenderDrawColor(P.ren, 0, 0, 0, 255);
    P.tex = SDL_CreateTexture(P.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, DISP_W, DISP_H);
    if (!P.tex) { fail(SDL_GetError()); SDL_Quit(); return 1; }

    /* shimai GAMEDIR, or a game beside Shimai Engine: that game, then quit.  Otherwise the games
     * list (Games\ beside Shimai Engine), and back to it after each game. */
    if (dir) run_game(dir);
    else if (game_here(here, sizeof here)) run_game(here);
    else if (P.no_logo || P.add_arg || jast_logo())      /* the JAST logo first, as the PC-98 3SIS */
        while (games_list(here, sizeof here) && run_game(here)) ;

    SDL_DestroyTexture(P.tex); SDL_DestroyRenderer(P.ren); SDL_DestroyWindow(P.win);
    SDL_Quit();
    return 0;
}
