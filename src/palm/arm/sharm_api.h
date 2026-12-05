/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the ARM block ("sharm"), the engine and the player's loop as
 * native ARM code.
 *
 * Loading (the 68k app, src/palm/app/main.c; file layout below, made by tools/palm/blob_pack.py):
 * copy the image to an 8-byte aligned block, zero the bss after it, add the block's address to
 * every 32-bit word the relocation table lists, then call block + entry offset through
 * PceNativeCall(entry, call).  In the Palm OS Simulator (x86) the same code is a Windows DLL:
 * PceNativeCall("sharm.dll\0sharmEntry", call).
 *
 * `call` points to an ShArmCall, every field little-endian (the 68k side byte-swaps).  The ARM
 * side never calls the OS itself: the app hands over its memory, and for the card, the clock,
 * input, and the display the block calls back into the app (call68KFuncP, the third argument
 * of every native call) with an ShHostReq.
 *
 *   SA_INFO  -> a0 = SHARM_API
 *   SA_RUN   a0 = an ShArmRun: plays the game until the player leaves it (or it fails: an
 *            HO_ALERT says why first).  Returns a0 = the arena's peak use, a1 = its size.
 */
#ifndef SHARM_API_H
#define SHARM_API_H

#define SHARM_MAGIC 0x4D524853UL   /* 'SHRM' read as a little-endian word */
#define SHARM_VERSION 1            /* the packed file's layout */
#define SHARM_API 6                /* the commands (1: milestone 1a's test card; 2: no music;
                                      3: no HO_MREAD; 4: no bar; 5: no HO_LIST/HO_DELETE) */

#define SHARM_OUT_W 480            /* the 640x400 game screen at 3/4 */
#define SHARM_OUT_H 300
#define SHARM_STRIPS 5             /* the app's display bitmaps: 480 x 64 lines each (the last 44) */
#define SHARM_STRIP_H 64

enum { SA_INFO = 1, SA_RUN = 2 };
enum { SA_OK = 0, SA_ERR_COMMAND = 1, SA_ERR_ARGS = 2, SA_ERR_MEMORY = 3, SA_ERR_GAME = 4 };

typedef struct {
    unsigned long cmd;
    unsigned long result;
    unsigned long a[8];
} ShArmCall;

/* SA_RUN's settings (little-endian words) */
typedef struct {
    unsigned long arena, arena_size;     /* all the block's memory (at least ~1.9 MB) */
    unsigned long strip[SHARM_STRIPS];   /* the display bitmaps' pixels: RGB565, big-endian */
    unsigned long stride;                /* their bytes a line */
    unsigned long host;                  /* the app's 68k function for ShHostReq (call68KFuncP) */
    unsigned long autoplay_ms;           /* tests: a key every this many ms, choices made (0: off);
                                            bit 31: leave by the title's last entry, not New Game */
    char game[16];                       /* the game's folder under /SHIMAI/: "3SIS" */
} ShArmRun;

/* What the block asks of the app: call68KFuncP(emul, host, &arg, 4) with arg = the request's
 * address (big-endian, as 68k arguments are); words little-endian, as everything here. */
enum {
    HO_PUMP = 1,     /* a0 = ms the app may wait for an event (0: none).  The input since the
                        last pump: a0 = HI_* flags, a1, a2 = the pen on the 640x400 screen */
    HO_CLOCK = 2,    /* -> a0 = the system's ticks, a1 = ticks a second */
    HO_PRESENT = 3,  /* a0 = first output line, a1 = lines: copy them from the bitmaps to the screen */
    HO_OPEN = 4,     /* s = a path under /SHIMAI/ ("3SIS/GRA/X.GRA"), a0 = 0 read, 1 write
                        (made, emptied; its folders made) -> a0 = its size, or 0xFFFFFFFF */
    HO_READ = 5,     /* a0 = buffer, a1 = bytes, from the open file -> a0 = bytes read */
    HO_WRITE = 6,    /* a0 = buffer, a1 = bytes, to the open file -> a0 = bytes written */
    HO_CLOSE = 7,
    HO_ALERT = 8,    /* s = a message for the player (an error) */
    HO_LOG = 9,      /* s = a line for /SHIMAI/log.txt */
    HO_SOUND_START = 10, /* the music's output: a stream at SHARM_SOUND_RATE, 16-bit mono
                        little-endian, SHARM_SOUND_FRAMES a buffer.  On the handheld a0 = the
                        block's native callback (SndStreamCreate's armNative), a1 = its
                        userData.  In the simulator (no native callbacks) a0 = 0 and a2 = a
                        ring the game fills, a3 its bytes (SHARM_RING_*), read by the app's own
                        callback.  -> a0 = 0, or the Sound Manager's error */
    HO_SOUND_STOP = 11,  /* the stream stopped and deleted (before the block frees its memory) */
    HO_MREAD = 12,   /* the music's own file, beside the one HO_OPEN opens (the CD music streams
                        from the card while the game loads its files): s = a path under
                        /SHIMAI/ (opened if it isn't the one open; "" closes it), a0 = buffer,
                        a1 = bytes, a2 = offset -> a0 = bytes read, a1 = the file's size, or
                        a1 = 0xFFFFFFFF if there's no such file */
    HO_BAR = 13,     /* the bar under the picture (the app's: its Menu, and the music's mode):
                        a0 = SHARM_MUSIC_* now playing */
    HO_LIST = 14,    /* a folder's entries (the game's folder tidied): s = its path under /SHIMAI/
                        ("runaway", "runaway/GRA"), a0 = buffer, a1 = its bytes, a2 = 1 to start
                        (then 0 to go on) -> a0 = bytes filled: each entry a flags byte (1: a
                        folder) then its name and a 0; a1 = 1 if there are more */
    HO_DELETE = 15   /* s = a file's path under /SHIMAI/: deleted (made writable first if it was
                        read-only) -> a0 = 0, or the error */
};

enum { SHARM_MUSIC_NONE = 0, SHARM_MUSIC_FM = 1, SHARM_MUSIC_CD = 2 };

#define SHARM_SOUND_RATE 44100
#define SHARM_SOUND_FRAMES 2048
/* The simulator's ring: word 0 the read position (the app's), word 1 the write position (the
 * block's), both byte offsets from SHARM_RING_DATA, little-endian; read == write is empty, so
 * the writer always leaves 2 bytes free. */
#define SHARM_RING_DATA 8

enum { HI_GO = 1, HI_CANCEL = 2, HI_UP = 4, HI_DOWN = 8, HI_FIRST = 16, HI_LAST = 32,
       HI_MOVED = 64, HI_SKIP = 128, HI_QUIT = 256,
       HI_MUSIC_FM = 512, HI_MUSIC_CD = 1024 };     /* (the app's menu: the music's mode) */

#define SH_HOST_STR 80
typedef struct {
    unsigned long op;
    unsigned long a[4];
    char s[SH_HOST_STR];
} ShHostReq;

/* The packed file (build/palm/sharm.bin), all words little-endian:
 *   0 magic   4 version   8 image bytes   12 bss bytes (zeroed after the image)
 *  16 entry offset   20 relocation count n   24 the image, then n words: offsets in the
 *  image of the 32-bit words to add the base address to */

#endif
