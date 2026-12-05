/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: JAST .GRA pictures.
 *
 * A .GRA file is a Pi picture (the PC-98 format by Yanagisawa) whose two-byte "Pi"
 * signature is usually blanked to 00 00.  Between the signature and the 0x1A byte that
 * ends Pi's comment, the OVL v3 games (Season of the Sakura) keep the picture's
 * animation records, written with only the top nibble of each byte used so that no byte
 * can be 0x1A.  The OVL v2 games (Three Sisters' Story, Runaway City) keep the same
 * records inside the game's program instead (see sh_anim_scan_exe).
 *
 * An animated picture holds all of its frames in one image, one frame below the other
 * (column by column if there are more than fit), and a record says where on the screen
 * the frames go, which frame to show in turn, and for how many ticks (about 80 a second). */
#ifndef SH_GRA_H
#define SH_GRA_H

#include "sh_types.h"

#define SH_ANIM_STEPS    32
#define SH_ANIM_NAME     36
#define SH_ANIM_REC_SIZE 178

typedef struct {
    sh_u16 steps;                  /* how many entries of frame[] / delay[] are used */
    char   name[SH_ANIM_NAME + 1]; /* the picture holding the frames, no ".GRA", lower case */
    sh_u16 img_w, img_h;           /* the whole frame picture, in pixels */
    sh_u16 x, y;                   /* where the frames go on the screen, in pixels */
    sh_u16 w, h;                   /* one frame, in pixels */
    sh_u16 frame[SH_ANIM_STEPS];   /* the frame shown at each step */
    sh_u16 delay[SH_ANIM_STEPS];   /* ticks to wait before showing that step's frame */
} sh_anim;

typedef struct {
    sh_u16 width, height;
    sh_u8  depth;                  /* bits per pixel: 4 for every JAST picture */
    sh_u8  palette[16][3];         /* 0-255 per channel (PC-98: 4 bits, low nibble = high) */
    sh_u32 data_ofs;               /* where the compressed pixels start */
    sh_u32 meta_ofs, meta_len;     /* the comment (animation records in OVL v3 games) */
} sh_gra_info;

/* Read the header.  Returns SH_OK or SH_ERR_DATA. */
int sh_gra_info_read(const sh_u8 *file, sh_u32 len, sh_gra_info *info);

/* How many animation records the comment holds (OVL v3 pictures), and record i of them.
 * meta_len must be a whole number of records; others give 0. */
int sh_gra_anim_count(const sh_u8 *file, const sh_gra_info *info);
int sh_gra_anim_get(const sh_u8 *file, const sh_gra_info *info, int i, sh_anim *out);

/* A 178-byte record as stored whole-byte (in the OVL v2 programs) or rebuilt from nibbles. */
int sh_anim_parse(const sh_u8 *rec, sh_anim *out);

/* OVL v2 games keep their records whole-byte in the program (J_ADV1.EXE, MEI.EXE...).
 * Find the next plausible record at or after *ofs: on success *ofs is its offset and the
 * record is in out; returns SH_ERR_DATA when there are no more.  A record counts when its
 * step count is 1-32, its name is letters, digits, and '_' then zeros, its frames fit in its
 * picture and on a 640x400 screen, and every step names a frame the picture holds. */
int sh_anim_scan(const sh_u8 *exe, sh_u32 len, sh_u32 *ofs, sh_anim *out);

/* Bytes of work space the decoder needs: one byte a pixel plus two lines above the picture. */
sh_u32 sh_gra_work_size(const sh_gra_info *info);

/* Decode the pixels.  work must hold sh_gra_work_size() bytes; on return the picture's
 * colour indices (0-15, one a byte, rows top to bottom) start at work + 2 * width.
 * Returns SH_OK, SH_ERR_DATA (the stream ends early or is corrupt) or SH_ERR_SPACE. */
int sh_gra_decode(const sh_u8 *file, sh_u32 len, const sh_gra_info *info,
                  sh_u8 *work, sh_u32 work_len);

#endif
