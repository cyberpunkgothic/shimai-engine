/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: Standard MIDI Files (format 0 or 1), read as one stream of events in time
 * order, for the GS music (doc/music.md).  Times are kept exactly: the sum of each tick's
 * tempo, so a song of any length has no rounding drift.  The file stays the caller's. */
#ifndef SH_SMF_H
#define SH_SMF_H

#include <stdint.h>
#include "sh_types.h"

#define SH_SMF_TRACKS 32

typedef struct {
    sh_u32 pos, end;              /* the next event's delta time, the track's end */
    sh_u32 tick;                  /* the absolute tick of the next event */
    sh_u8  rs;                    /* running status */
    sh_u8  done;
    sh_u32 seq;                   /* events read from the track (for ref_order) */
} sh_smf_track;

typedef struct {
    const sh_u8 *d;
    sh_u32 len;
    sh_u16 division;              /* ticks a quarter note */
    int    ntracks;
    sh_smf_track tr[SH_SMF_TRACKS];
    sh_u32 tick;                  /* the tick reached */
    uint64_t acc;                 /* the time reached, in microseconds x division */
    sh_u32 tempo;                 /* microseconds a quarter note */
    uint64_t length;              /* the end of the file, in ns */
    uint64_t ref;                 /* for comparisons: Nuked-SC55's renderer's time (below) */
    sh_u8  ref_order;             /* for comparisons: events at the same tick in its renderer's
                                   * order (each track's first, then each one's second...), not
                                   * a track's together in track order; set, then rewind */
} sh_smf;

typedef struct {
    uint64_t ns;                  /* from the start of the file */
    uint64_t ref_ns;              /* for comparisons only: the time Nuked-SC55's renderer gives
                                   * it, each delta in whole microseconds added to the time
                                   * reached, rounded up to the emulator's 500 ns steps (its
                                   * rounding adds up over a song; ns doesn't) */
    sh_u8 status;                 /* a channel message's status, or F0 (system exclusive), or
                                   * F7 (an escape: data sent as it is, no status) */
    const sh_u8 *data;            /* the data bytes, in the file (F0's end with its F7) */
    sh_u32 len;
} sh_smf_event;

/* SH_OK, or SH_ERR_DATA if this isn't a MIDI file Shimai Engine plays (SMPTE time) */
int  sh_smf_open(sh_smf *s, const sh_u8 *data, sh_u32 len);
void sh_smf_rewind(sh_smf *s);
/* The next event to send (meta events are read, not returned); 0 at the end of the file */
int  sh_smf_next(sh_smf *s, sh_smf_event *ev);
/* The time of the end of the file (the last track's end), in ns */
uint64_t sh_smf_length(const sh_smf *s);

#endif
