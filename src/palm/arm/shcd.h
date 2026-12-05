/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the CD music's recordings (the desktop's sh_mp3.c), decoded by
 * libmad (fixed point; tools\get_libmad.bat) as they stream from the card.
 *
 * A song (an MP3 file, up to ~4 MB) never fits in memory whole, so the game reads it from the
 * card into a ring (shcd_room, shcd_put; the ID3v2 tag at the front already left out), and the
 * renderer decodes from the ring (shcd_frame).  Each pass through the file is the recording
 * as the desktop plays it: the first SH_MP3_DELAY frames (the encoder's and decoder's delay)
 * and the last SH_MP3_TAIL (a near-silence) left out, so that a song made to repeat goes round
 * without a gap.  The game marks where each pass ends (shcd_end: the file's end, and whether
 * another pass follows), and puts the next pass straight after it.
 *
 * Threads: the game writes the ring and the ends (wr, ends' tail); the renderer reads (rd,
 * ends' head).  shcd_start (the renderer's, when it takes the game's command) begins a new
 * song at the game's write position.  Neither allocates: the decoder's buffers are the
 * caller's (shcd_init). */
#ifndef SHCD_H
#define SHCD_H

#include "sh_types.h"
#include "config.h"                /* (src/palm/arm/mad: first, or fixed.h takes mad_fixed_t
                                      as long, 8 bytes on a 64-bit PC, unlike libmad's int) */
#include "fixed.h"                 /* (libmad's own headers: third_party/libmad) */
#include "bit.h"
#include "stream.h"
#include "frame.h"
#include "synth.h"

#define SHCD_RING   (128ul * 1024)  /* 4 s at 256 kbit/s, the recordings' rate (a power of 2:
                                       the counts wrap round with it) */
#define SHCD_IN     8192ul           /* the decoder's input at a time */
#define SHCD_ENDS   4
#define SHCD_DELAY  1105             /* (sh_mp3.h's SH_MP3_DELAY and SH_MP3_TAIL) */
#define SHCD_TAIL   94

typedef struct {
    /* the ring: byte counts ever written and read (they wrap round together) */
    sh_u8 *ring;
    volatile sh_u32 wr, rd;
    /* the passes' ends, as write counts: the game adds at tail, the renderer takes at head */
    volatile sh_u32 end_at[SHCD_ENDS];
    volatile sh_u8 end_last[SHCD_ENDS];  /* no pass follows it */
    volatile sh_u32 end_head, end_tail;

    /* the renderer's */
    struct mad_stream st;
    struct mad_frame fr;
    struct mad_synth sy;
    unsigned char *main_data;            /* MAD_BUFFER_MDLEN bytes, the caller's */
    mad_fixed_t *overlap;                /* 2 * 32 * 18, the caller's */
    sh_u8 in[SHCD_IN + MAD_BUFFER_GUARD];
    int draining;                        /* the pass's last bytes are in (and the guard) */
    sh_s16 pcm[(1152 * 2 + SHCD_TAIL) * 2];  /* decoded frames, stereo, not yet taken */
    sh_u32 pcm_pos, pcm_n;
    sh_u32 skip;                         /* frames still to leave out at the pass's start */
    sh_u32 rate;                         /* the recording's (0 until its first frame) */
    int playing;
} shcd;

/* The game, once: buffers of MAD_BUFFER_MDLEN bytes and 2 * 32 * 18 mad_fixed_t, and the ring
 * of SHCD_RING bytes */
void   shcd_init(shcd *c, sh_u8 *ring, unsigned char *main_data, mad_fixed_t *overlap);
/* The game: the bytes of an ID3v2 tag at the file's front (its first 10 bytes), or 0 */
sh_u32 shcd_id3_len(const sh_u8 *head);
/* The game: room in the ring; n bytes of the file into it */
sh_u32 shcd_room(const shcd *c);
void   shcd_put(shcd *c, const sh_u8 *d, sh_u32 n);
/* The game, reading straight into the ring: where the next bytes go and how many fit there in
 * one piece (*n, at most the room), then shcd_wrote with how many went in */
sh_u8 *shcd_space(shcd *c, sh_u32 *n);
void   shcd_wrote(shcd *c, sh_u32 n);
/* The game: the pass ends here (the file's end); last: none follows.  0 if there's no room to
 * say so yet (try again later). */
int    shcd_end(shcd *c, int last);

/* The renderer: a new song, from the game's write position; stopped */
void   shcd_start(shcd *c);
void   shcd_stop(shcd *c);
/* The renderer: the next frame (stereo) into f.  1, 0 at the song's end (it stops), or -1 if
 * the ring has run dry (the game is behind: try again next time) */
int    shcd_frame(shcd *c, sh_s16 *f);

#endif
