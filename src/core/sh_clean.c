/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: a game folder's files sorted into keep, remove, and leave (sh_clean.h).  The
 * lists come from the three games as released (doc/files.md, checked 26 November 2026 and 4 December 2026:
 * every game plays the same from a folder holding only the kept files). */
#include "sh_clean.h"

#define ALL (SH_GAME_SAKURA | SH_GAME_3SIS | SH_GAME_RUNAWAY)
#define SAK SH_GAME_SAKURA
#define SIS SH_GAME_3SIS
#define RUN SH_GAME_RUNAWAY

/* where a file may be: the top level, GRA, OVL (other folders: left alone) */
#define W_TOP 1
#define W_GRA 2
#define W_OVL 4
#define W_ANY (W_TOP | W_GRA | W_OVL)

#define T_ALL (SH_FOR_DESKTOP | SH_FOR_PALM)
#define T_PALM SH_FOR_PALM

typedef struct {
    const char *pattern;     /* any case; '#' a digit, '?' any character, '*' any run */
    unsigned char games, where, targets, verdict;
    const char *why;
} rule;

/* the first that fits decides */
static const rule rules[] = {
    /* not part of the game (the Palm runs the folder's PMDIBM.COM: it has no copy of its own) */
    { "PMDIBM.COM", ALL, W_TOP, T_PALM, SH_CLEAN_KEEP, "the FM music driver (the Palm's FM runs it)" },
    { "PMDIBM.COM", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "the DOS music driver (Shimai Engine brings its own)" },
    { "PMP.COM", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "a DOS music utility the games don't use" },
    { "CDM.COM", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "the DOS CD-audio driver" },
    { "FILE.COM", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "the floppy installer" },
    { "MAIN.COM", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "the floppy installer" },
    { "CDATA.###", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "the floppy installer's file list" },
    { "DISK_NO#", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "the floppy installer's disk label" },
    { "*.BAT", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "DOS start-up batch file" },
    { "*.PIF", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "Windows 9x shortcut settings" },
    { "AUTORUN.INF", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "the CD's autorun" },
    { "*.ICO", ALL, W_TOP, T_ALL, SH_CLEAN_REMOVE, "the CD's autorun icon" },
    { "THUMBS.DB", ALL, W_ANY, T_ALL, SH_CLEAN_REMOVE, "Windows' thumbnail cache" },
    { "DESKTOP.INI", ALL, W_ANY, T_ALL, SH_CLEAN_REMOVE, "Windows' folder settings" },
    { ".DS_STORE", ALL, W_ANY, T_ALL, SH_CLEAN_REMOVE, "macOS' folder settings" },
    { "DPMI*.OVL", ALL, W_TOP | W_OVL, T_ALL, SH_CLEAN_REMOVE, "a DOS extender overlay, not a script" },
    { "PAIN.DAT", SIS, W_TOP, T_ALL, SH_CLEAN_REMOVE, "a marker only the DOS program checks for" },
    { "MEISUPP*.COM", RUN, W_TOP, T_ALL, SH_CLEAN_REMOVE, "a copy of MEI.EXE under another name" },
    { "RUNAWAY.EXE", RUN, W_TOP, T_ALL, SH_CLEAN_REMOVE, "not a program: Runaway.bat saved as .EXE" },
    /* the player's, not the game's */
    { "SAKDATA#.###", SAK, W_TOP, T_ALL, SH_CLEAN_LEAVE, "a DOS save (copy it to Saves\\Sakura\\ to load it)" },
    { "SSSDATA#.###", SIS, W_TOP, T_ALL, SH_CLEAN_LEAVE, "a DOS save (copy it to Saves\\3SIS\\ to load it)" },
    { "RUNDATA#.###", RUN, W_TOP, T_ALL, SH_CLEAN_LEAVE, "a DOS save (copy it to Saves\\Runaway\\ to load it)" },
    { "README*", ALL, W_TOP, T_ALL, SH_CLEAN_LEAVE, "a read-me (not needed to play)" },
    /* pictures nothing shows (doc/files.md "pictures nothing uses") */
    { "AB_02_1.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "AB_03_2.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "AB_04_2.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "AB_06_1.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "AB_07_1.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "AB_13_1.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "AB_13_2.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "AB_33.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "CT04C.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "CT06S.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "TB_000.GRA", SAK, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "KITUNEM.GRA", SIS | RUN, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "PUSH2.GRA", SIS | RUN, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "MEIF.GRA", SIS, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows (Runaway City's frame)" },
    { "TB_008.GRA", SIS, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "MB04_2.GRA", RUN, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "MB08_2.GRA", RUN, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "MB16_2.GRA", RUN, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    { "MB20.GRA", RUN, W_TOP | W_GRA, T_ALL, SH_CLEAN_REMOVE, "a picture nothing shows" },
    /* music the Palm doesn't play (it has FM and CD) */
    { "*.MID", ALL, W_TOP, T_PALM, SH_CLEAN_REMOVE, "GS music (not on the Palm)" },
    { "*.O", ALL, W_TOP, T_PALM, SH_CLEAN_REMOVE, "PC-98 music (not on the Palm)" },
    { "TONES.DTA", ALL, W_TOP, T_PALM, SH_CLEAN_REMOVE, "PC-98 music's voices (not on the Palm)" },
    /* the game */
    { "T_ADV1.EXE", SAK, W_TOP, T_ALL, SH_CLEAN_KEEP, "the game's program (its tables are read)" },
    { "J_ADV1.EXE", SIS, W_TOP, T_ALL, SH_CLEAN_KEEP, "the game's program (its tables are read)" },
    { "MEI.EXE", RUN, W_TOP, T_ALL, SH_CLEAN_KEEP, "the game's program (its tables are read)" },
    { "JAST.FNT", ALL, W_TOP, T_ALL, SH_CLEAN_KEEP, "the font" },
    { "*.GRA", ALL, W_TOP | W_GRA, T_ALL, SH_CLEAN_KEEP, "a picture" },
    { "*.OVL", ALL, W_TOP | W_OVL, T_ALL, SH_CLEAN_KEEP, "a script" },
    { "SK_##.M", SAK, W_TOP, T_ALL, SH_CLEAN_KEEP, "FM music" },
    { "SS_##.M", SIS, W_TOP, T_ALL, SH_CLEAN_KEEP, "FM music" },
    { "START#.M", SIS, W_TOP, T_ALL, SH_CLEAN_KEEP, "FM music" },
    { "MT_##.M", RUN, W_TOP, T_ALL, SH_CLEAN_KEEP, "FM music" },
    { "SK_##.MID", SAK, W_TOP, T_ALL, SH_CLEAN_KEEP, "GS music" },
    { "SS_##.MID", SIS, W_TOP, T_ALL, SH_CLEAN_KEEP, "GS music" },
    { "START#.MID", SIS, W_TOP, T_ALL, SH_CLEAN_KEEP, "GS music" },
    { "MT_##.MID", RUN, W_TOP, T_ALL, SH_CLEAN_KEEP, "GS music" },
    { "SK_##.O", SAK, W_TOP, T_ALL, SH_CLEAN_KEEP, "PC-98 music" },
    { "SS_##.O", SIS, W_TOP, T_ALL, SH_CLEAN_KEEP, "PC-98 music" },
    { "START#.O", SIS, W_TOP, T_ALL, SH_CLEAN_KEEP, "PC-98 music" },
    { "MT_##.O", RUN, W_TOP, T_ALL, SH_CLEAN_KEEP, "PC-98 music" },
    { "TONES.DTA", ALL, W_TOP, T_ALL, SH_CLEAN_KEEP, "PC-98 music's voices" },
    { "SOS##.MP3", SAK, W_TOP, T_ALL, SH_CLEAN_KEEP, "CD music" },
    { "SIS##.MP3", SIS, W_TOP, T_ALL, SH_CLEAN_KEEP, "CD music" },
    { "RUN##.MP3", RUN, W_TOP, T_ALL, SH_CLEAN_KEEP, "CD music" },
};

static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

static int fits(const char *p, const char *s)
{
    for (; *p; p++, s++) {
        if (*p == '*') {
            for (;; s++) {
                if (fits(p + 1, s)) return 1;
                if (!*s) return 0;
            }
        }
        if (!*s) return 0;
        if (*p == '#' ? !(*s >= '0' && *s <= '9') : *p != '?' && up(*p) != up(*s)) return 0;
    }
    return !*s;
}

int sh_clean_game(const char *name)
{
    if (fits("T_ADV1.EXE", name)) return SH_GAME_SAKURA;
    if (fits("J_ADV1.EXE", name)) return SH_GAME_3SIS;
    if (fits("MEI.EXE", name)) return SH_GAME_RUNAWAY;
    return SH_GAME_NONE;
}

int sh_clean_judge(int game, int target, const char *folder, const char *name, const char **why)
{
    unsigned i;
    int where = !folder || !*folder ? W_TOP : fits("GRA", folder) ? W_GRA : fits("OVL", folder) ? W_OVL : 0;
    if (!where) {
        if (why) *why = "in a folder Shimai Engine doesn't read";
        return SH_CLEAN_LEAVE;
    }
    for (i = 0; i < sizeof rules / sizeof rules[0]; i++) {
        const rule *r = &rules[i];
        if ((r->games & game) && (r->where & where) && (r->targets & target) && fits(r->pattern, name)) {
            if (why) *why = r->why;
            return r->verdict;
        }
    }
    if (why) *why = "not a file of this game's that Shimai Engine knows";
    return SH_CLEAN_LEAVE;
}

int sh_clean_action(int game, int target, const char *folder, const char *name, const char **why,
                    const char **home)
{
    int v = sh_clean_judge(game, target, folder, name, why);
    if (home) *home = 0;
    if (v != SH_CLEAN_KEEP || (folder && *folder)) return v;
    if (fits("*.GRA", name)) { if (home) *home = "GRA"; }
    else if (fits("*.OVL", name)) { if (home) *home = "OVL"; }
    else return v;
    if (why) *why = fits("*.GRA", name) ? "a picture: into GRA" : "a script: into OVL";
    return SH_CLEAN_MOVE;
}
