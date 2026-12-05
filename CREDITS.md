# Credits

Shimai Engine is our own code, licensed under the GNU GPL, version 2 or (at your option) any
later version (`LICENSE`). The outside parts it uses are listed below with their own
licences; it contains no code from the projects thanked here for the knowledge they shared.

Shimai Engine was made as a collaboration between its author and an AI (Claude, by
Anthropic); `README.md` ("How this was made") describes how.

The desktop player's games list shows these credits too, on its info screen (F2), with the
version (`src/host/sh_version.h`); keep the two in step.

## Thanks

- **SuperSakura**, the open-source (GPL-3) reimplementation of these games: its published
  notes on the picture, script, and animation formats were the starting point for our own
  reading of the files. Where our findings differ, `doc/formats.md` says so. Shimai Engine
  is a separate project because its aim is narrower: a plain drop-in replacement for the
  DOS programs, with no enhancements beyond compatibility and portability (see `README.md`).
  It contains no SuperSakura code.
- **The Pi picture format specification** (mooncore.eu, "Pi" by Yanagisawa), which the
  picture decoder follows.
- **JAST USA**, who brought these games to English-speaking players. All games, names and
  trademarks belong to their owners; Shimai Engine ships no game data, and you need your own
  copies of the games to play. Four exceptions: the icon of the Palm app and of the Windows
  player (`shimai.exe`), Season of the Sakura's own Windows icon (`src/palm/app/art/SAKU.ICO`,
  Reiko); the games' font, `JAST.FNT`
  (`third_party/jast/`, the same file in all three games), which the desktop player's games
  list draws its text with and which a game folder without its own falls back to; and the
  PC-98 Three Sisters' Story's JAST logo and its jingle (`third_party/jast/logo/`), which the
  desktop player shows at start-up; and Runaway City's night skyline (part of its `OP_012`,
  baked into the desktop player as `src/host/sdl/skyline.h`), behind the games list. All belong to their owners and are not covered by Shimai
  Engine's licence.

## Third-party materials

The materials in `third_party/jast/` (`JAST.FNT`, and `logo/`: `KITUNEM2.GRA`, `LOGO.O`, `MARU1.GRA`, `MARU2.GRA`, `MARU3.GRA`, and `TONES.DTA`), `src/palm/app/art/SAKU.ICO` (and the icons made from it: `src/host/macos/Shimai.icns`, and the Palm app's, made by `tools/palm/palm_icon.py`), and `src/host/sdl/skyline.h` (from Runaway City's `OP_012.GRA`) are used in Shimai Engine with JAST’s permission and are excluded from the project’s software license. JAST grants limited, revocable permission to use these materials for the agreed purpose. For permission to reuse or redistribute these materials separately or in a fork, please contact JAST.

## Outside parts

- **PMDIBM** 4.6a, the music driver by M. Kajihara (KAJA) that the DOS releases play their FM
  music with. KAJA released its source in 2019, keeping his copyright and letting anyone use
  it freely, and on 4 December 2026 gave his permission for Shimai Engine to include it ("Sure!
  feel free to use :)", <https://x.com/kajaponn/status/2128910943426130103>). It is in `third_party/pmdibm/` as released, with `PMDIBM.COM` assembled from it
  (byte for byte the games' copy); his terms, in Japanese and in English, are in
  `third_party/pmdibm/NOTICE.md`. Shimai Engine runs it, unchanged, as a separate DOS
  program on its own 8086 interpreter; it is not covered by Shimai Engine's licence.
- **NAX** 4.06S23 and NAX III DSP 6.26 by Packen Software, the music drivers the PC-98
  releases play their music with ("Public copy & use free"; 6.26 may also be built into
  software sold for profit without asking). They are in `third_party/nax/` as the releases
  ship them, with their terms in `third_party/nax/NOTICE.md`. Shimai Engine runs them,
  unchanged, as separate DOS programs, in its PC-98 music mode.
- **ymfm** by Aaron Giles (BSD 3-Clause licence), the emulation of the Yamaha YM3812 the FM
  music plays on, and of the YM2203 and YM2608 the PC-98 music plays on. It is fetched at
  build time (`tools\get_ymfm.bat`, one pinned commit), not part of this repository;
  builds that include it carry its licence (`third_party\ymfm\LICENSE`).
- **Nuked-SC55** by nukeykt, in J.C. Moyer's library fork (GNU GPL, version 2 or later), the
  emulation of the Roland SC-55mk2 the GS music plays on. It is fetched at build time
  (`tools\get_nukedsc55.bat`, release 0.7.0), not part of this repository. The SC-55mk2's
  ROMs are Roland's and are not included: you need your own copy.
- **minimp3** by lieff (CC0 1.0: dedicated to the public domain), the MP3 decoder the CD
  music mode plays the Memorial Collection's recordings with. It is fetched at build time
  (`tools\get_minimp3.bat`, one pinned commit), not part of this repository.
- **libmad** 0.15.1b by Underbit Technologies (GNU GPL, version 2 or later), the fixed-point
  MP3 decoder the Palm's CD music plays the recordings with (the Palm has no floating point).
  It is fetched at build time (`tools\get_libmad.bat`, checked against its SHA-256), not part
  of this repository.
- **SDL2** (zlib licence), the desktop player's window, input, and sound; fetched at build
  time (`tools\get_sdl2.bat`), not part of this repository.
- **JWasm** (Sybase Open Watcom Public License), only to rebuild `PMDIBM.COM` from KAJA's
  source (`tools\build_pmdibm.bat` fetches it); not part of this repository or of Shimai
  Engine.
