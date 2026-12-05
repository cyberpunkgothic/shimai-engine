/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* shimai: the player's state, shared by the game (shimai.c) and the games list (shimai_list.c). */
#ifndef SHIMAI_H
#define SHIMAI_H

#include <SDL.h>
#include "../../core/sh_vm.h"
#include "../../core/sh_compose.h"
#include "../../core/sh_front.h"
#include "../sh_files.h"
#include "../sh_music.h"

#define DISP_W 640
#define DISP_H 480
#define SCR_Y  40               /* the game screen's first line on the display */

typedef struct {
    sh_files game;
    sh_vm    vm;
    sh_comp  comp;
    sh_front front;
    sh_input in;                 /* input since the front end last looked */
    sh_u8    scr[SH_SCR_W * SH_SCR_HX], bufa[SH_WIN_W * SH_WIN_H], bufb[SH_WIN_W * SH_WIN_H];
    sh_u8   *font, *script;
    sh_u32   rnd;
    char     name[16];
    char     base[1024];         /* Shimai Engine's folder, for Saves/ */
    sh_u8    cdata[100];         /* Sakura's CDATA.000: the good endings reached */

    SDL_Window   *win;
    SDL_Renderer *ren;
    SDL_Texture  *tex;
    Uint32   pix[DISP_W * DISP_H];

    double   t;                  /* game time, seconds */
    sh_u32   ticks;              /* game timer ticks */
    Uint64   t0;                 /* the real clock at game time 0 */
    double   freq;
    int      quit, key, clickx, clicky;

    int      autoplay, no_title;
    int      no_logo;            /* --no-logo: no JAST logo before the games list (tests) */
    double   auto_end, keysecs;
    const char *shot;
    int      shot480;            /* --shot480: the shot is the whole 640x480 display */
    int      turbo;              /* --turbo: game time runs as fast as it can (tests) */
    char     fdir[1024];         /* --frames DIR,START,END,FPS: the display saved at those times */
    double   fnext, fend, fstep;
    const char *menukeys;        /* autoplay: keys for the program's menus, one every keysecs */
    const char *musicat;         /* --musicat SECS:MODE,...: changes of music still to come */
    int      music_arg;          /* --music, or -1 */
    int      keep_files;         /* --keep-files */
    unsigned seed;               /* --seed */
    const char *add_arg;         /* --add DIR: the games list opens with that folder to add */

    /* the program's own parts (3SIS; Sakura's opening and title) */
    int      has_front, front_menus;   /* front_menus: its in-game menus too (3SIS) */
    sh_u8   *front_file;
    sh_u8   *exe;                /* the game's program, for sh_front */
    sh_s16   state0, pic_entry;  /* the game state's +0 and +2, for saves */
    int      new_script, first_script;

    /* the music (sh_music): FM, KAJA's PMDIBM.COM on an emulated YM3812; or GS (--music gs),
     * the .MID files on an emulated SC-55mk2; or PC-98 (--music pc98), NAX on a YM2203 or
     * YM2608 */
    sh_music music;
    sh_music alt;                /* CD: the mode a song with no recording plays in (GS, else FM) */
    sh_music *boot_music;        /* GS: the module powering on (music or alt) */
    SDL_AudioDeviceID audio;
    SDL_Thread *boot;            /* GS: the module's power-on */
    int      nosound;            /* --nosound (and --turbo): no audio output */
    int      want;               /* the mode asked for: SH_MUSIC_FM, _GS, _PC98, or _CD */
    int      song;               /* the song playing (asked for, not faded out), for a change of mode */
    sh_u8   *rom;                /* PC-98: the YM2608's rhythm samples */
    sh_u8   *nax_file[4];        /* PC-98: the files NAX read last (TONES.DTA, songs) */
    int      nax_next;
} player;

extern player P;

extern const char *const mode_names[SH_MUSIC_MODES];
extern const char *const mode_titles[SH_MUSIC_MODES];

void fail(const char *msg);
/* the music of P.game in mode P.want (falling back as the game does), and its end */
void music_start(void);
void music_end(void);
/* song n of the program's table, by its file name (the .M; the mode's own file is found) */
void music_song_named(int n, const char *name);
/* Saves/<game>/shimai.ini: one key's value ("music"); 0 if none */
int  settings_get(const sh_files *g, const char *key, char *out, int size);
void settings_set(const sh_files *g, const char *key, const char *value);
int  mode_of(const char *v);
/* a game's folder played, then back: 0 the window was closed (quit), 1 the game ended */
int  run_game(const char *dir);

/* the games list (shimai_list.c): 0 quit, 1 play the folder put in dir */
int  games_list(char *dir, size_t size);
/* the PC-98's JAST logo and jingle, before the games list (shimai_logo.c); 0: the window was closed */
int  jast_logo(void);

#endif
