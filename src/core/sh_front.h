/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the programs' own screens outside the scripts: start-up, title, menus
 * (doc/frontend.md).  So far: The Three Sisters' Story's start-up, title, prologue, load
 * menu, and in-game menus (verb / subject, and the system menu: SAVE / LOAD / QUIT); Season
 * of the Sakura's opening (the petals, the narration typed in) and title with its menu;
 * Runaway City's "JAST", opening slideshow, title with its menu, and ending; the endings of
 * all three.
 *
 * A state machine like the compositor's transitions.  The host calls sh_front_run() at least
 * once per game timer tick with the input since the last call, and acts on what it returns:
 *   SH_FE_RUN   nothing to do; call again
 *   SH_FE_SONG  play song f->arg (1-based, as the scripts number them), then call again
 *   SH_FE_DONE  finished: f->result says what was chosen (SH_TITLE_*, SH_GM_*)
 *   SH_FE_TRANS a compositor transition has started: run it (sh_comp_step, timed as the
 *               scenes' are), then call again
 * The menus are run as the programs run them: a software mouse pointer (MS_CUR) held inside
 * the menu box, the row under it highlighted, the arrow keys moving the pointer to a row.
 * Texts, the menu's layout, and its values are read from the game's program or the script,
 * not built in. */
#ifndef SH_FRONT_H
#define SH_FRONT_H

#include "sh_compose.h"
#include "sh_vm.h"
#include "sh_petals.h"

enum { SH_FE_RUN = 0, SH_FE_SONG, SH_FE_DONE, SH_FE_TRANS, SH_FE_KEY };
#define SH_SONG_STOP (-2)          /* SH_FE_SONG's arg: stop the music at once (INT 60h AH=1) */
/*   SH_FE_KEY   wait for a key or click with the key icon (T_ADV1 0xC6BC), then call again */

/* The 3SIS title menu's values (J_ADV1 DS:0x648) */
#define SH_TITLE_NEW       6
#define SH_TITLE_CONTINUE  1
#define SH_TITLE_END       (-2)
/* Continue game, then a slot in the load menu (DS:0x7E6): load save f->arg (1-5); if it
 * can't be, sh_front_menu_again offers the title menu again, as the program does */
#define SH_TITLE_LOAD      100
/* Sakura's title (T_ADV1 DS:0x6DE) gives 6 (START GAME), -2 (QUIT), its load menu
 * SH_TITLE_LOAD, and CHARACTER INTRO: */
#define SH_TITLE_INTRO     101
/* CHARACTER INTRO's results (sh_front_intro): back to the title, or LOOK BACK: play the
 * character's scene, script f->play, from its start (then the title again) */
#define SH_INTRO_BACK      300
#define SH_INTRO_PLAY      301

/* Which game's program (from sh_front_init) */
enum { SH_FRONT_3SIS, SH_FRONT_SAKURA, SH_FRONT_RUNAWAY };

/* The in-game menus' results (sh_front_choice) */
#define SH_GM_PICK  200        /* verb f->arg, subject f->arg2 (-1: the verb alone): give it to
                                  sh_vm_choose; if that finds no choice, sh_front_choice_again */
#define SH_GM_SAVE  201        /* save in slot f->arg (1-5), then sh_front_choice_again */
#define SH_GM_LOAD  202        /* load slot f->arg; if it can't be, sh_front_choice_again */
#define SH_GM_QUIT  203        /* QUIT GAME: the game is over (to the title, or out to DOS
                                  once an ending has set the game state's first word) */
/* What the player did since the last call.  The keys are those the programs read (their
 * keyboard hook, J_ADV1 0x112C6): go = left button, Enter, or Z; cancel = right button, Esc,
 * X, or Insert; up / down = the arrow keys; first / last = left / right arrow. */
typedef struct {
    sh_s16 x, y;               /* the mouse on the 640x400 screen, when moved */
    sh_u8  moved;
    sh_u8  go, cancel, up, down, first, last;
    sh_u8  skip;               /* Ctrl held: waits that allow it end at once */
} sh_input;

#define SH_MENU_MAX   16
#define SH_MENU_CHARS 20
/* the screen under a menu: the title form (up to 20 characters + 7 by 16 rows + 7) or the
 * in-game card (160 by 16 rows + 40) */
#define SH_MENU_SAVE  (168 * (SH_MENU_MAX * 16 + 40))

typedef struct {
    sh_comp *c;
    const sh_u8 *exe;          /* the game's program (kept by the host) */
    sh_u32 exe_len, ds;        /* its data segment's start in the file */
    sh_u8  game;               /* SH_FRONT_* */
    sh_u8  sis10;              /* The Three Sisters' Story 1.0 (the floppy release's J_ADV1) */
    sh_u16 dsh, dsh_str;       /* 3SIS 1.0: its data lie 290 bytes on from 1.1's (the two
                                  start-up strings 299), DS addresses below being 1.1's */
    sh_s16 state;
    sh_u32 until;              /* the tick the current wait ends */
    sh_u8  skippable;
    sh_u8  skipped;            /* the last skippable wait was ended by a key or click */
    sh_s16 level;
    sh_u8  title_pal[16][3];
    sh_s16 arg, arg2, result;

    /* the prologue */
    sh_u8  pic_pal[16][3], dim_pal[16][3];
    sh_s16 page;
    sh_u8  page_end;           /* the byte that ended the page: 0x0C, or 0x07 the last */

    /* the menu */
    sh_u8  kind;               /* which menu (sh_front.c's MK_*) */
    sh_u8  form;               /* 0 the title's box, 1 the in-game card (M_DAT), 2 Sakura's
                                  in-game menus: in the text box, four 128-pixel cells a row */
    sh_u8  box_open;           /* Sakura: the text box is open (its clear, 0xC93B, puts back
                                  what was under it; closed, it opens and keeps that) */
    sh_u16 menu_desc;          /* its description in the data segment, when it has one */
    sh_u8  n;
    char   label[SH_MENU_MAX][SH_MENU_CHARS + 1];
    sh_s16 value[SH_MENU_MAX];
    sh_s16 mx, my, mw;         /* box: x, y (pixels), width in characters */
    sh_s16 row;                /* the highlighted row, or -1 */
    sh_s16 px, py;             /* the pointer */
    sh_s16 sx, sy, sw, sh;     /* the saved part of the screen */
    sh_u8  under[SH_MENU_SAVE];

    /* the in-game menus */
    const sh_vm *vm;
    sh_s16 verb;               /* the verb picked, for its subjects */
    sh_s16 vpx, vpy, spx, spy; /* where the pointer was left in the verb and subject menus */
    sh_image card;             /* M_DAT: the card's top (24 lines), row (16) and bottom (16) */

    /* Sakura's opening (T_ADV1 0xE654) and title (0x990F) */
    char   want[16];           /* a file the host is to give (sh_front_file) */
    const sh_u8 *text;         /* OP_01.OVL: the narration, kept by the host */
    sh_u32 text_len, pos;
    sh_s16 tcol, ty;           /* where the next character goes */
    sh_u8  op_seen;            /* the opening runs once a session ([0x10C]) */
    sh_u8  fade_up, fade_next;
    sh_u8  fade_t;             /* the fade's waits (0: 15 up, 10 down) */
    /* CHARACTER INTRO (0xE80C) */
    const sh_u8 *cdata;        /* cdata.000's 100 bytes (kept by the host) */
    sh_u8  ci_page, ci_pick, ci_seen;
    char   play[16];           /* LOOK BACK: the scene's script */
    /* the good endings (0xF713) */
    char   hero[16];           /* the name %001 stands for in the epilogue */
    sh_u8  end_n;
    sh_u8  no_ctrl;            /* the wait running isn't ended by Ctrl (the epilogue's pages) */
    sh_image star;             /* the TIARE logo's star (TIARE_P) */
    sh_u8  op_pal[16][3];
    /* the petals (0xF461 set-up, 0xEC7D step, 0xF68C end): the screen under each kept */
    sh_petals pet;
    sh_image petal_pic;        /* SAKURA: twenty 16x16 frames, colour 15 see-through */
    sh_u8  pet_on;
    sh_u32 pet_stamp;          /* the tick of the last step */
    sh_u8  pet_under[SH_PETALS][16 * 16];

    /* Runaway City's ending (MEI 0xDA81): the rows, the line masks of the picture changes,
     * the name's wipe, and the snow (0xD3E4), each flake keeping the 16x8 under it */
    sh_s16 re_row;
    sh_u32 re_start;           /* the tick the row started */
    sh_u8  re_box;             /* the text box was still open when the ending began */
    sh_u8  re_in;              /* the picture change running: 0 out, 1 in */
    sh_u16 re_mask[16];
    sh_s16 re_pos[18];
    sh_s16 sn_x[16], sn_y[16], sn_a[16], sn_b[16];
    sh_u32 sn_stamp;           /* [0x7DDE]: the last step */
    sh_u8  sn_flag;            /* [0x7DE2]: 1 the picture to be put back, 2 its place cleared */
    sh_u8  sn_on;              /* the wait running steps the snow */
    sh_u8  sn_under[16][16 * 8];

    /* Runaway City's opening slideshow (MEI 0xCD38) and title (0x97A1) */
    sh_image ss_img;           /* the slide being shown (kept while its dissolve runs) */
    sh_u32 stamp;              /* the tick the slideshow's next wait counts from */
    sh_u8  ss_abort;           /* the slideshow was cut short by a key or click */
    sh_u8  fade_wait;          /* the fade from white's waits: 15 ticks (3SIS), 10 (Runaway) */

    /* the pointer's picture (MS_CUR: four 32x32 cursors, colour 8 see-through) */
    sh_image cur;
    sh_u8  cur_on;
    sh_u8  cur_hidden;         /* Sakura's title menus show no pointer */
    sh_s16 cx, cy;
    sh_u8  cur_under[40 * 32];
} sh_front;

/* exe: the game's program file; ds: where its data segment starts in it (J_ADV1.EXE:
 * 0x17710, 1.0's 0x176A0, T_ADV1.EXE: 0x18760).  Which 3SIS build it is, is told by where
 * its "Presented by" stands.  The compositor must have its font set. */
void sh_front_init(sh_front *f, sh_comp *c, const sh_u8 *exe, sh_u32 exe_len, sh_u32 ds);
/* A file the front end needs from the game's folder (Sakura: the opening's narration,
 * OVL/OP_01.OVL), or NULL; the host loads it and gives it (kept until sh_front_free). */
const char *sh_front_file(const sh_front *f);
void sh_front_give_file(sh_front *f, const sh_u8 *data, sh_u32 len);
int  sh_front_run(sh_front *f, sh_u32 now, const sh_input *in);
void sh_front_title(sh_front *f);                  /* the start-up and title from the start */
int  sh_front_in_menu(const sh_front *f);          /* a menu is waiting for a choice */
void sh_front_menu_again(sh_front *f);             /* after SH_FE_DONE: offer the menu again */
/* Sakura's CHARACTER INTRO (after SH_TITLE_INTRO): the character pages over the title; a pick
 * shows the character, stamped if their good ending has been reached (cdata.000 byte 50 + n
 * is '3').  The host uses PUSH2 as the key icon meanwhile, as the program does. */
void sh_front_intro(sh_front *f, const sh_u8 *cdata);
/* Sakura's good ending n (1-8, the scripts' 0F n, T_ADV1 0xF713; the host marks cdata.000
 * first): a fade out, her picture, the epilogue (OVL/ENDINGn.OVL, asked for through
 * sh_front_file), the credits under the picture with the petals, a fade out, the TIARE
 * logo, then SH_FE_DONE: the title again.  hero: the name %001 stands for. */
void sh_front_ending(sh_front *f, int n, const char *hero);
/* Runaway City's ending (its scripts' 0F, MEI 0xDA81): the credits, pictures ED_002-ED_014
 * coming and going through line masks, headings and names under them, with snow falling;
 * then the TIARE logo and SH_FE_DONE: the title again.  box_open: the script's text box is
 * still open (the program puts back what was under it at the first picture; quirks.md Q19). */
void sh_front_credits(sh_front *f, int box_open);
/* The endings that only fade, then SH_FE_DONE (the title again; the screen is cleared, the
 * palette left as the fade left it): */
enum {
    SH_OVER_WHITE,             /* Sakura's bad endings (10, T_ADV1 0xE2E5): to white, 16 steps
                                  of 10 ticks */
    SH_OVER_WHITE_LONG,        /* 3SIS's endings (0F, J_ADV1 0xD55A): to white, 16 steps of 15
                                  ticks, then 300 ticks */
    SH_OVER_BLACK              /* 3SIS's game over (10, 0xD585): to black, 17 steps of 10 */
};
void sh_front_game_over(sh_front *f, int how);
/* After the title's New Game: the prologue (J_ADV1 0xCF0:0x40E), pages of text over SP_001,
 * all read from the program; run with sh_front_run until SH_FE_DONE, then play SK_101. */
void sh_front_prologue(sh_front *f);
/* The script waits for a choice (J_ADV1 0xC655): the verb menu, then the verb's subjects;
 * a right click on the verbs opens the system menu.  new_script: a script has been entered
 * since the last menu (the game state's +4), which puts the pointer back at the menus'
 * right.  The vm must stay as it is until SH_FE_DONE. */
void sh_front_choice(sh_front *f, const sh_vm *vm, int new_script);
void sh_front_choice_again(sh_front *f);           /* the verb menu again */
void sh_front_free(sh_front *f);
/* Song n's .M file, from the program's song table (T_ADV1 DS:0x196, J_ADV1 DS:0x1AE, MEI
 * DS:0x188: a near pointer per song, from 1): the name's length, or 0 if there is none. */
int  sh_front_song_file(const sh_front *f, int n, char *out, int max);

#endif
