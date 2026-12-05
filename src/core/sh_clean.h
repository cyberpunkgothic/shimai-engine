/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: which of a game folder's files the engine needs, which are superfluous, and
 * which it doesn't know (doc/files.md).  Shimai Engine plays three games only (Season of the
 * Sakura, The Three Sisters' Story 1.0 and 1.1, Runaway City), so a fixed list per game is
 * enough: the files they use (keep), the files nothing reads (remove: the DOS drivers and
 * start-up files, the installers, Windows' leftovers, pictures nothing shows), and anything else
 * (leave: not ours to judge, such as DOS saves or a read-me).  Only names are judged here; the
 * host walks the folder and deletes (shtool clean). */
#ifndef SH_CLEAN_H
#define SH_CLEAN_H

enum { SH_GAME_NONE = 0, SH_GAME_SAKURA = 1, SH_GAME_3SIS = 2, SH_GAME_RUNAWAY = 4 };
enum { SH_CLEAN_KEEP = 0, SH_CLEAN_REMOVE = 1, SH_CLEAN_LEAVE = 2, SH_CLEAN_MOVE = 3 };
/* what the folder is for: SH_FOR_PALM also removes the music the Palm doesn't play (GS's .MID,
   PC-98's .O and TONES.DTA); FM's .M and CD's .mp3 stay */
enum { SH_FOR_DESKTOP = 1, SH_FOR_PALM = 2 };

/* the game a file in the folder's top level marks (its program), or SH_GAME_NONE */
int sh_clean_game(const char *name);

/* a file's fate: folder is "" for the top level, else the path of the folder it's in ("GRA",
   "OVL", "GRA/OLD"...), names in any case.  *why (if why isn't 0) says why, for the player. */
int sh_clean_judge(int game, int target, const char *folder, const char *name, const char **why);

/* As sh_clean_judge, and a kept picture or script at the top level (Runaway City's are all
   there, 3SIS's MS_CUR.GRA) is SH_CLEAN_MOVE, to *home ("GRA" or "OVL"), so every game's folder
   has the same layout.  (If the folder there already has one of that name, the host keeps that
   one: it removes the top's if the two are the same size, else leaves both.) */
int sh_clean_action(int game, int target, const char *folder, const char *name, const char **why,
                    const char **home);

#endif
