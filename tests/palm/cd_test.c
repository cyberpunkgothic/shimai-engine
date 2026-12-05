/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* The Palm's CD decoder (src/palm/arm/shcd.c, libmad) on the PC, against the desktop's
 * (src/host/sh_mp3.c, minimp3):
 *
 *     cd_test FILE.mp3 [PASSES]
 *
 * Feeds the file to shcd's ring as the Palm's game does (its ID3v2 tag left out, uneven
 * pieces, pauses so the ring runs dry, each pass's end marked) for PASSES passes (default 2),
 * takes every frame, and compares them with the desktop's recording played PASSES times:
 * the same number of frames, and the largest difference (libmad and minimp3 round
 * differently: within a few).  Built and run by tests/palm/cd_test.sh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shcd.h"
#include "sh_mp3.h"

int main(int argc, char **argv)
{
    FILE *f;
    long len;
    sh_u8 *file;
    int passes = argc > 2 ? atoi(argv[2]) : 2, pass = 0, done_feeding = 0, maxd = 0, r;
    sh_u32 id3, pos, ref_n = 0, got = 0, dry = 0, i;
    sh_s16 *ref, fr[2];
    static shcd c;
    static sh_u8 ring[SHCD_RING];
    static unsigned char md[MAD_BUFFER_MDLEN];
    static mad_fixed_t ov[2 * 32 * 18];
    sh_mp3 *m;
    if (argc < 2 || !(f = fopen(argv[1], "rb"))) { fprintf(stderr, "usage: cd_test FILE.mp3 [PASSES]\n"); return 2; }
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    file = malloc(len); fread(file, 1, len, f); fclose(f);

    /* the desktop's: the recording, PASSES times */
    m = sh_mp3_open(file, (sh_u32)len);
    if (!m) { fprintf(stderr, "not MP3\n"); return 2; }
    {                                       /* (its length first, for the buffer) */
        static sh_s16 tmp[1152 * 2];
        sh_u32 k, one = 0;
        sh_mp3_seek(m, 0);
        while ((k = sh_mp3_read(m, tmp, 1152)) != 0) one += k;
        ref = malloc(sizeof(sh_s16) * 2 * ((size_t)one * passes + 1152));
    }
    for (pass = 0; pass < passes; pass++) {
        sh_u32 k;
        sh_mp3_seek(m, 0);
        while ((k = sh_mp3_read(m, ref + ref_n * 2, 1152)) != 0) {
            if (sh_mp3_channels(m) == 1)
                for (i = k; i-- > 0;) ref[(ref_n + i) * 2] = ref[(ref_n + i) * 2 + 1] = ref[ref_n * 2 + i];
            ref_n += k;
        }
    }

    /* the Palm's */
    shcd_init(&c, ring, md, ov);
    shcd_start(&c);
    id3 = shcd_id3_len(file);
    pos = id3;
    pass = 0;
    srand(1);
    for (;;) {
        /* the game: now and then, an uneven piece (or none: the ring runs dry) */
        if (!done_feeding && rand() % 4) {
            sh_u32 n = 1 + (sh_u32)(rand() % 700), room = shcd_room(&c);   /* (at times less
                                                                   than the renderer takes) */
            if (n > room) n = room;
            if (n > (sh_u32)len - pos) n = (sh_u32)len - pos;
            shcd_put(&c, file + pos, n);
            pos += n;
            if (pos == (sh_u32)len && shcd_end(&c, pass == passes - 1)) {
                if (++pass == passes) done_feeding = 1;
                else pos = id3;
            }
        }
        /* the renderer: a buffer's worth */
        for (i = 0; i < 700; i++) {
            r = shcd_frame(&c, fr);
            if (r < 0) { dry++; break; }
            if (r == 0) break;
            if (got < ref_n) {
                int d0 = abs(fr[0] - ref[got * 2]), d1 = abs(fr[1] - ref[got * 2 + 1]);
                if (d0 > maxd) maxd = d0;
                if (d1 > maxd) maxd = d1;
            }
            got++;
        }
        if (r == 0) break;
    }
    printf("%s: %u passes, rate %u: %u frames (the desktop's %u), largest difference %d, ran dry %u times\n",
           argv[1], passes, c.rate, got, ref_n, maxd, dry);
    return got == ref_n && maxd <= 4 ? 0 : 1;
}
