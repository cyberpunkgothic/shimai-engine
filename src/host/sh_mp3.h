/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: an MP3 file played from memory, for the CD music mode (doc/music.md).  The
 * decoder is minimp3 (lieff, CC0), fetched by tools\get_minimp3.bat.
 *
 * A file's frames are the recording's own: the encoder's and the decoder's delay before it are
 * left out, so that a recording made to repeat goes round without a gap.  A file that says how
 * long its delay and padding are (a LAME / Xing header) is trimmed by those.  The Memorial
 * Collection's files say nothing: their music starts after the usual delay of an MP3 encoder
 * (576 frames) and decoder (529), SH_MP3_DELAY, and ends SH_MP3_TAIL frames before the file's
 * end, where it drops to a near-silence (measured, doc/music.md). */
#ifndef SH_MP3_H
#define SH_MP3_H

#include "sh_types.h"

#define SH_MP3_DELAY 1105
#define SH_MP3_TAIL  94

typedef struct sh_mp3 sh_mp3;

/* The file (copied), or NULL if it isn't MP3 */
sh_mp3 *sh_mp3_open(const sh_u8 *data, sh_u32 len);
void    sh_mp3_free(sh_mp3 *p);
sh_u32  sh_mp3_rate(const sh_mp3 *p);
int     sh_mp3_channels(const sh_mp3 *p);
/* Up to n frames into out (interleaved, the file's channels); the frames read, 0 at the end */
sh_u32  sh_mp3_read(sh_mp3 *p, sh_s16 *out, sh_u32 n);
/* Back to frame f */
void    sh_mp3_seek(sh_mp3 *p, sh_u32 f);

#endif
