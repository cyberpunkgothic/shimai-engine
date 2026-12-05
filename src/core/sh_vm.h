/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: the script machine.
 *
 * sh_vm_run() executes bytecode until something needs the host, and returns what:
 *   SH_EV_TEXT     the text box: vm->t_op says what (SH_T_*); draw it, then run on
 *   SH_EV_WAITKEY  wait for a key with the key icon going (SH_EV_TEXT says what is on show)
 *   SH_EV_CHOICE   offer the visible verbs/subjects (sh_vm_verb_on / sh_vm_subj_on), then
 *                  sh_vm_choose()
 *   SH_EV_SCRIPT   load the script named vm->want (sh_vm_enter() with its bytes); when
 *                  vm->resume is set it is a return to a script we left, not a new one
 *   SH_EV_PAUSE    wait vm->arg x 10 game timer ticks (keys don't cut it short)
 *   SH_EV_SONG     play song vm->arg (1-based into the game's song table; 0 / 255: stop)
 *   SH_EV_GFX      a picture command: vm->gfx says what (see sh_gfxcmd)
 *   SH_EV_EFFECT   vm->arg2 = SH_FX_FLASH / SH_FX_SHAKE, vm->arg = how many / how strong
 *   SH_EV_ENDING   vm->arg = good ending number, 0 = bad ending, 255 = v2 ending / menu
 *   SH_EV_DONE     the last script returned: back to the title
 *   SH_EV_ERROR    vm->err says why
 * The machine itself never draws, plays, or loads anything: it keeps the text box, the
 * variables, the menus, and the script stack, so the same core drives every platform. */
#ifndef SH_VM_H
#define SH_VM_H

#include "sh_script.h"

/* The text box, as all three programs keep it: 64 columns; lines go on until the third is
 * passed, then the program waits for a key and starts again at the top (no scrolling).
 * Lines wrap at the 64th column, mid-word (the scripts break their lines themselves). */
#define SH_BOX_COLS   64
#define SH_BOX_FULL   3         /* box height / 16 - 1 */
#define SH_TEXT_LINES 6         /* rows kept in vm->text (newlines can go past the box) */
#define SH_CHUNK      256
#define SH_STACK      8         /* scripts we can return to (older ones are dropped) */
#define SH_CALLS      8         /* calls within a script */
#define SH_NAMES      4

enum {
    SH_EV_WAITKEY = 1, SH_EV_CHOICE, SH_EV_SCRIPT, SH_EV_PAUSE, SH_EV_SONG, SH_EV_GFX,
    SH_EV_EFFECT, SH_EV_ENDING, SH_EV_DONE, SH_EV_ERROR, SH_EV_TEXT
};
enum { SH_FX_FLASH = 1, SH_FX_SHAKE };
/* SH_EV_TEXT operations, as the programs do them on the screen */
enum {
    SH_T_OPEN = 1,     /* save what is under the box (it opens) */
    SH_T_PRINT,        /* draw t_len characters of t_str at column t_col, row t_row */
    SH_T_CLEAR,        /* put back what was under the box (it stays open) */
    SH_T_CLOSE         /* put back what was under the box (it closes) */
};

/* Picture commands. */
enum {
    SH_G_SET = 1,      /* v3 13-xx...00: the fields below say what */
    SH_G_STASH_SAVE,   /* v3 13-10 */
    SH_G_STASH_LOAD,   /* v3 13-0F: back to the stashed picture at the next transition */
    SH_G_BLACKOUT,     /* v3 14-03 style */
    SH_G_ANIM_LOAD,    /* v3 15-01/02 slot name [x y] */
    SH_G_ANIM_SHOW,    /* v3 15-03 slot */
    SH_G_ANIM_STOP,    /* v3 15-04 (15-05: clear too) */
    SH_G_SHOW,         /* v2 06-xx: picture xx of the list, transition now; sprites go next time */
    SH_G_ADD,          /* v2 11-02-xx: picture xx is merged into the next one shown */
    SH_G_FIRST         /* v2: a new script draws its first listed picture */
};
/* SH_G_SET parts */
#define SH_GS_OVERLAY    0x0001
#define SH_GS_TRANSITION 0x0002
#define SH_GS_SPRITE     0x0004
#define SH_GS_BG         0x0008
#define SH_GS_TRANSP     0x0010   /* colour 8 see-through */
#define SH_GS_OPAQUE     0x0020
#define SH_GS_X          0x0040
#define SH_GS_STYLE      0x0080
#define SH_GS_ANIMFRAME  0x0100   /* 13-11: the first frame of the picture's A0 animation */
#define SH_GS_NAME       0x0200

typedef struct {
    sh_u8  kind;
    sh_u16 parts;              /* SH_GS_* for SH_G_SET; 1 = also clear the slots for ANIM_STOP */
    char   name[SH_NAME_LEN];
    sh_u16 x, y;               /* pixels */
    sh_u8  style;              /* transition style */
    sh_u8  slot;
    sh_u8  screen;             /* ANIM_LOAD: x, y are on the screen, not in the scene window */
    sh_u8  type;               /* v2: the list entry's type */
    sh_u8  index;              /* v2: the list entry */
    const sh_u8 *raw;          /* v3 13: the bytes after the 13, for sh_comp_v3 */
    sh_u32 rawlen;
} sh_gfxcmd;

typedef struct {
    char   name[SH_NAME_LEN];
    sh_u16 pc;
    sh_s16 local[256];
    sh_u8  verb_off[SH_MAX_VERBS];
    sh_u8  subj_off[SH_MAX_VERBS][SH_MAX_SUBJ];
    sh_u16 ret[SH_CALLS];
    sh_u8  ret_row[SH_CALLS], ret_col[SH_CALLS];
    sh_u8  nret;
} sh_frame;

typedef struct {
    /* the current script */
    sh_script sc;
    char   cur[SH_NAME_LEN];
    sh_u32 pc;
    sh_u16 ret[SH_CALLS];
    sh_u8  ret_row[SH_CALLS], ret_col[SH_CALLS];   /* a call prints from the top again */
    sh_u8  nret;
    sh_s16 local[256];
    sh_u8  verb_off[SH_MAX_VERBS];
    sh_u8  subj_off[SH_MAX_VERBS][SH_MAX_SUBJ];
    sh_u8  in_choice;          /* running the code of a choice (00 -> back to the menu) */
    sh_u8  first_pic;          /* v2: a new script's first listed picture is still to draw */

    sh_s16 global[256];
    char   names[SH_NAMES][16];  /* %001.. : the hero's name etc. */

    /* scripts to return to */
    sh_frame stack[SH_STACK];
    sh_u8  depth;

    /* the text box */
    char   text[SH_TEXT_LINES][SH_BOX_COLS + 1];  /* what is in it, for text-only hosts */
    sh_u8  row, col;
    sh_u8  box_open;
    sh_u8  need_clear;         /* a block starts: clear the box first */
    sh_u8  step;               /* where a command of several events is */
    sh_u8  tstate;             /* printing: 1 the box is full (wait), 2 then clear it */
    char   chunk[SH_CHUNK];    /* text being printed (names put in) */
    sh_u16 chunk_len, chunk_pos;
    sh_u8  fix_text;           /* the host's: put right typing slips in the text (sh_fix.h) */
    sh_u8  t_op, t_col, t_row, t_len;   /* SH_EV_TEXT */
    const char *t_str;

    /* results for the host */
    char   want[SH_NAME_LEN];
    sh_u8  resume;
    sh_s16 arg, arg2;
    sh_gfxcmd gfx;
    const char *err;
    sh_u32 rnd;
} sh_vm;

void sh_vm_init(sh_vm *vm, const char *first_script, sh_u32 seed);
int  sh_vm_run(sh_vm *vm);
int  sh_vm_enter(sh_vm *vm, const sh_u8 *data, sh_u32 len, int ver_hint);
void sh_vm_key(sh_vm *vm);
int  sh_vm_verb_on(const sh_vm *vm, int verb);
int  sh_vm_subj_on(const sh_vm *vm, int verb, int subj);
int  sh_vm_choose(sh_vm *vm, int verb, int subj);   /* subj -1: a verb without subjects */

#endif
