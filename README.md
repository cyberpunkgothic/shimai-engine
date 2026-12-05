# Shimai Engine

A portable reimplementation of the engine behind JAST USA's English MS-DOS visual novels:
copy a game's files into a folder and Shimai Engine runs it as the original did. (The name
is a nod to The Three Sisters' Story, *San Shimai*.) Shimai Engine is an independent project,
not affiliated with or endorsed by JAST USA. Licence: GNU GPL, version 2 or (at your option)
any later version, see `LICENSE`; the outside parts and their licences, and thanks, are in
`CREDITS.md`.
No game data is part of this project: point Shimai Engine at your own copy of a game's folder.
Only some of the files in it are used; `doc/files.md` lists which, and why the rest
(installers, DOS drivers, launchers, unused pictures) aren't needed. Shimai Engine tidies the
folder when it starts: it deletes those files and gives every game the same layout (see
"Playing").

| Game | Program | Scripts |
|---|---|---|
| The Three Sisters' Story (`3SIS`) | `J_ADV1.EXE` | OVL v2 |
| Runaway City (`runaway`) | `MEI.EXE` | OVL v2 |
| Season of the Sakura (`Sakura`) | `T_ADV1.EXE` | OVL v3 |

The Three Sisters' Story plays in both its releases: 1.1 (the CD) and 1.0 (the earlier
floppy release, with Sakura Soft's thanks at start-up; its saves are kept apart, in
`Saves\3SIS-1.0\`). These three are the only games JAST USA released on this engine.

Targets: Windows, macOS, and Linux (SDL2), the Palm TX (Palm OS 5; also the Tungsten T3 and
T5, and the LifeDrive), and the Amiga 600 (postponed).

**How to play: see the players' manuals,** one for each platform: `MANUAL.md` for the desktop
(the games list, adding games, the controls, saves, the music modes and what each needs, the
command line, and what the messages mean) and `MANUAL-PALM.md` for the Palm (installing,
choosing a game, the controls and the bar, FM and CD music, saves and resume, and the Palm's
messages). `MANUAL.txt` and `MANUAL-PALM.txt` are the same manuals as plain text for the
release zips (ASCII, 78 columns, Windows line endings), made by `tools/manual_txt.py`: run it
again after changing either manual. The build copies `MANUAL.txt` beside `shimai.exe`;
`MANUAL-PALM.txt` goes with `Shimai.prc`, both in the project folder.
The sections below are the short form, for developers.
Written from scratch in C99; format facts come from our own reading of the files, the public
Pi specification, and the format notes published with SuperSakura (no SuperSakura code).

## Why a new engine?

SuperSakura already runs these games, and its format notes helped this project a great deal.
The author chose to write a new engine instead because he wanted something different: a simple
drop-in replacement for the original programs, with no enhancements beyond compatibility and
portability. Shimai Engine plays each game as the DOS original did, and the only things it
adds are the ability to run on modern systems and on other machines. The one exception is
obvious bugs and developer oversights in the originals, which are fixed, among them Season of
the Sakura's key-wait icon, which shipped incomplete. Anything that could have been meant is
kept as it was. Every quirk found, and what was decided about it, is listed in
`doc/quirks.md`.

## Layout

```
src/core/    the engine: plain C99, no platform headers, no globals (Palm rule), explicit widths;
             sh_clean: which of a game folder's files are needed (the same lists everywhere);
             sh_fix: the typing slips in the games' text put right (doc/quirks.md Q27)
src/host/    desktop hosts: sh_files (a game folder), sh_tidy (the folder tidied at start-up),
             sh_music (the music: sh_opl on ymfm for
             FM; sh_smf + sh_gs on Nuked-SC55 for GS; sh_opn on ymfm for PC-98; sh_mp3
             on minimp3 for CD),
             sdl/shimai.c (the player, SDL2), sdl/shimai_list.c (its games list and
             info screen), sdl/shimai_logo.c (the JAST logo at start-up), sdl/skyline.h
             (the list's night skyline); sh_version.h (the version the info screen shows);
             sh_pick.h (the test runs' random choices, the same on every system)
src/palm/    the Palm: app/ (the 68k application: the list of games, the screen, the card, the
             sound stream) and arm/ (the engine and the player as one native ARM block)
src/tools/   desktop command-line tools: shtool (decoders), shcon (scripts), shrender (frames),
             shmusic (a song to WAV)
tools/       get_sdl2.bat: fetches SDL2 (2.32.10, MSVC) into third_party\SDL2; get_ymfm.bat:
             fetches ymfm (one pinned commit) into third_party\ymfm; get_nukedsc55.bat:
             fetches Nuked-SC55 (release 0.7.0) into third_party\nukedsc55; get_minimp3.bat:
             fetches minimp3 (one pinned commit) into third_party\minimp3 (none kept in git);
             get_deps.sh: the same three at the same versions, for Linux and macOS;
             build_pmdibm.bat + shpmdibm.asm: rebuild PMDIBM.COM from KAJA's source (JWasm)
             and check it against the games' copy
third_party/pmdibm/   KAJA's PMDIBM 4.6a source as released, and PMDIBM.COM built from it
                      (his terms: third_party/pmdibm/NOTICE.md)
third_party/nax/      Packen Software's NAX 4.06S23 and NAX III DSP 6.26, as the PC-98
                      releases ship them (their terms: third_party/nax/NOTICE.md)
third_party/jast/     JAST.FNT, and logo/: the PC-98 3SIS's JAST logo and jingle; JAST's,
                      used with JAST's permission (see "Third-party materials")
doc/         format notes
build.bat    desktop build with MSVC (VS 2022 Build Tools) -> build\shimai.exe and the tools
Makefile     desktop build for Linux and macOS (GNU make) -> build/linux/ or build/macos/
tools/palm/  the Palm build (palm_build.sh -> Shimai.prc; doc/ports.md, "The Palm build")
```

## Building

**Windows:** run `tools\get_sdl2.bat`, `get_ymfm.bat`, `get_nukedsc55.bat`, and
`get_minimp3.bat` once, then `build.bat` (VS 2022 Build Tools). Everything lands in `build\`.

**Linux:** install a C and C++ compiler (GCC 13 or later; Nuked-SC55 is C++23), GNU make,
curl, and SDL2's development files, then fetch the other three parts and build:

```
sudo apt install build-essential curl libsdl2-dev     # Debian, Ubuntu (24.04 or later)
sudo dnf install gcc-c++ make curl SDL2-devel         # Fedora
tools/get_deps.sh
make -j8
```

**macOS:** install the Xcode command-line tools (Xcode 15 or later, for the C++23 library
Nuked-SC55 uses: `xcode-select --install`) and Homebrew's SDL2 (now sdl2-compat, SDL2 over
SDL3), then the same two steps:

```
brew install sdl2 pkgconf
tools/get_deps.sh
make -j8
```

`make` puts `shimai`, the tools, and the files the player keeps beside it (`PMDIBM.COM`,
`JAST.FNT`, `Logo/`, `NAX/`, `MANUAL.txt`, and an empty `Games/`) in `build/linux/` or
`build/macos/`; that folder is the whole player, and can be moved anywhere. `make clean`
removes it. SDL2 is found with `sdl2-config`, or else `pkg-config sdl2`;
`make SDL2_CONFIG=/path/to/sdl2-config` builds against another SDL2.

A build made this way is for the machine that made it: it uses the system's SDL2 and needs a
glibc no older than the one it was built against. **The releases** are built differently, so
they run anywhere with nothing installed:

- **macOS:** `Shimai.app`, universal (Apple silicon and Intel), for macOS 11 or later, with
  the official SDL2 release's library inside, signed ad hoc (not notarised). In it, the
  player keeps its files beside the app, in the same folder layout as Windows
  (`src/host/sdl/shimai.c` looks past `Shimai.app/Contents/Resources/`).
  `src/host/macos/` holds its `Info.plist` and icon (Reiko, from `SAKU.ICO`).
- **Linux:** `shimai` with its own SDL2 in `lib/`, both built for glibc 2.28 (2018) with
  C++'s library built in; SDL2 loads X11 or Wayland and PipeWire, PulseAudio, or ALSA only
  when it runs.

Both are cross-built from Linux with Zig (no Apple SDK). The Linux release's frames and
music are identical to the Windows build's; the macOS release, built by the same compiler,
can only be checked on a Mac.

Off Windows there's no folder picker: drag a game's folder onto the window (Insert says so),
or start with `--add FOLDER`. Game files are found whatever their case (`Sos01.mp3`,
`ovl/`), as DOS and Windows find them.

## Playing

```
build\shimai.exe [GAMEDIR] [--music fm|gs|pc98|cd] [--nosound] [--keep-files]
build\shimai.exe [--add FOLDER]
```

Started on its own, Shimai Engine shows its **games list**: the games in the `Games\` folder
beside it, on a screen drawn as a PC-98 intro of the day would be, with the chosen game's art
and logo and a tune from one of the games installed (The Three Sisters' Story's `SS_09`,
Season of the Sakura's `SK_09`, or Runaway City's `MT_07`, picked at random when it starts,
in the music mode chosen for that game). Only the games you have add anything to the screen.
Up / down choose, Enter (or a click on the chosen title) plays, and quitting a game comes back
to the list; **F1** sets that game's music mode; **F2** shows the info screen (the version,
the developer, and the credits, as in `CREDITS.md`); **Insert** adds a game
(choose its folder, or drop the folder on the window; `--add FOLDER` opens the same window);
**Delete** removes one; Esc quits. Adding a game *copies* its folder into `Games\` (the
original is never changed), leaving out the files no game needs, and tidies the copy as below;
removing one deletes that copy only, never its saves. The list's text is the games' own font,
`JAST.FNT`, which comes with Shimai Engine (beside it).

`GAMEDIR` plays that game folder straight away, and Shimai Engine quits with it; so does a
game folder Shimai Engine itself sits in (the way it was first used). The 640x400 game
screen sits on a 640x480 display as on DOS, scaled to the window. The keys are the
originals': Enter, Z, or the left button go on and choose; Esc, X, Insert, or the right button
cancel; the arrow keys move in menus; Ctrl skips the waits that allow it. Alt+Enter switches
full screen. Each game runs its program's own parts: The Three Sisters' Story starts with its
own title and menu, New Game shows its prologue before the story, and its own verb / subject
menus offer the choices; a right click on them opens SAVE / LOAD / QUIT. Saves are the DOS program's
own files (`SSSDATA1.000`..`5`, so DOS saves can be copied in and out), in `Saves\3SIS\`
beside Shimai Engine. Season of the Sakura starts with its own opening (the petals over the
cherry tree, the narration typed in) and title; START GAME goes to the story, LOAD and
CHARACTER INTRO are the program's own, and so are its menus in the text box with SAVE / LOAD /
QUIT (saves `SAKDATA1.000`..`5` in `Saves\Sakura\`). Runaway City starts with its "JAST", its
opening slideshow, and its animated title; New Game goes to the story, with its own menus and
SAVE / LOAD / END (saves `RUNDATA1.000`..`5` in `Saves\Runaway\`). The endings are the
programs' own too. The hero's name is the program's own, as on DOS.
The music is the DOS releases' FM music, played by KAJA's driver: Shimai Engine's own copy,
beside it, so the game's folder needs none (`--nosound` turns the music off). `--music gs`
plays the games' MIDI files on an emulated Roland SC-55mk2 instead; it needs your own copy of
the module's ROMs in `ROMs\SC-55mk2\` beside Shimai Engine (`rom1.bin`, `rom2.bin`,
`rom_sm.bin`, `waverom1.bin`, `waverom2.bin`), and plays FM without them. `--music pc98`
plays the Japanese PC-98 releases' music, with their own driver (NAX, Shimai Engine's copies
beside it) on the board each was written for: it needs the PC-98 release's `TONES.DTA` and
its `.O` songs in the game's folder, under the DOS songs' names (`SK_nn.O`, `SS_nn.O` with
`START1.O` and `START2.O`, `MT_nn.O`), and for Season of the Sakura's drums your own copy of
the YM2608's rhythm ROM, `ROMs\YM2608\ym2608_adpcm_rom.bin` beside Shimai Engine. `--music cd`
plays recordings, as Season of the Sakura's CD version played its CD: the Memorial
Collection's MP3 files in the game's folder (`Sos01.mp3`..., `Sis01.mp3`..., `Run01.mp3`...);
a song with no recording (3SIS's start-up jingles) plays in GS, or FM without the ROMs.
While a game plays, **F1 to F4** change the music (FM, GS, PC-98, CD), the song starting again
in the new mode; the window's title shows the mode, and the choice is kept for that game in
`Saves\<game>\shimai.ini` for its next start (`--music` overrides it for one run).

When it starts, Shimai Engine tidies the game's folder: the files no game needs (installers,
DOS drivers and launchers, Windows' leftovers, unused pictures: `doc/files.md`) are deleted,
and pictures and scripts lying beside the program (Runaway City's) are moved into `GRA\` and
`OVL\`, as the other games have them. What it did is written to `Saves\<game>\tidy.txt`.
Anything it doesn't know (a DOS save, a read-me) is left alone. `--keep-files` leaves the
folder as it is: use it for a folder the DOS program must still run from, since DOS Runaway
City can't find its files in `GRA\` and `OVL\`.

## Playing on the Palm

`Shimai.prc` (version 1.0, by cyberpunkgothic, as its About says) is made for the Palm TX,
Tungsten T3 and T5, and LifeDrive (Palm OS 5, an XScale processor, a 480x320 screen in
landscape; tested on a TX, the others not yet); other handhelds are told what they lack. Put
each
game's folder in `/SHIMAI/` on the card (`/SHIMAI/3SIS/`, `/SHIMAI/Sakura/`, any names). With
more than one, Shimai Engine shows a list of their titles; leaving a
game from its title or its QUIT goes back to the list. The game plays in landscape at 3/4 size
(480x300, each pixel blended from the ones it covers), with a bar beneath: its Menu chooses FM
or CD music and shows About. The stylus is the mouse, the 5-way the arrows (centre: go); of the
hard buttons beyond the 5-way, the nearer cancels and the other, held, skips waits. Music: FM,
and CD from the Memorial Collection's MP3 files in the game's folder; the volume follows the
system's Game Sound setting. Saves (`/SHIMAI/Saves/<game>/`) are the DOS files, so they can be
copied to and from the desktop; when the system closes the app in the middle of a game, it
starts there again next time. The folder is tidied at start-up as on the desktop, and the
music the Palm doesn't play (GS's `.MID`, PC-98's `.O` and `TONES.DTA`) is deleted too; read-only
files (the floppy release's) have their flag cleared first. A log is kept in `/SHIMAI/log.txt`.

The launcher's icon is Season of the Sakura's own Windows icon (Reiko; `src/palm/app/art/SAKU.ICO`,
the one piece of a game's files in this project: see `CREDITS.md`), made into the Palm's sizes
at build time by `tools/palm/palm_icon.py`.

## Status

- **Pictures** (`sh_gra.c`): every .GRA in the three games decodes (793 pictures).
- **Animations**: records read from the pictures (Sakura) or found in the program (3SIS: 40,
  Runaway City: 23).
- **Scripts** (`sh_script.c`, `sh_vm.c`): the machine runs all three games' scripts; random
  play reaches the endings with no errors (`shcon auto`).
- **Sakura's falling petals** (`sh_petals.c`): read from the program; see `doc/petals.md`.
  On screen in the opening and the title, where they fall exactly as on DOS.
- **Pictures on screen** (`sh_compose.c`): the originals' buffers, transitions (all twelve
  styles, with their black-out forms), palettes, and animations, read from the programs; see
  `doc/pictures.md`. Scenes match DOSBox-X captures pixel for pixel.
- **The text box**: `JAST.FNT` text drawn as the programs do (bold, shadowed, 64 columns,
  three lines then a key), when it waits, when it clears, and the key icon; see
  `doc/text.md`. The 3SIS opening matches DOSBox-X pixel for pixel, the whole screen.
- **Game files**: which of a game's files Shimai Engine plays from, and what it doesn't need
  (installers, DOS drivers, launchers, 21 unused pictures); see `doc/files.md`. The folder is
  tidied at start-up by those lists (`sh_clean.c`), on the desktop and the Palm. The Three
  Sisters' Story 1.0 and 1.1 compared file by file there.
- **Desktop player** (`shimai`, SDL2), version 1.0: plays all three games in a window in real
  time, with the original timer; its screen matches `shrender`'s pixel for pixel. Its games
  list adds, removes, and starts the games, sets each one's music mode, and has an info
  screen with the credits (`doc/frontend.md`, "Shimai Engine's own screen"). It starts
  with the PC-98 Three Sisters' Story's JAST logo and jingle.
- **The programs' own parts** (`sh_front.c`, `doc/frontend.md`): The Three Sisters' Story's
  start-up, title, prologue, load menu, verb / subject menus, saves, and endings; Season of the
  Sakura's opening, title, load menu, in-game menus, saves, CHARACTER INTRO, and endings;
  Runaway City's slideshow, title, menus, saves, and ending. Checked against DOSBox-X
  captures pixel for pixel.
- **Music** (`sh_x86.c`, `sh_pmd.c`, `doc/music.md`): the FM music as the DOS programs play
  it. Shimai Engine runs KAJA's driver, `PMDIBM.COM` (its own copy, built from KAJA's
  released source and identical to the games'), unchanged, on a small 8086
  interpreter of its own in an imitation of DOS, and its writes go to an emulated YM3812
  (ymfm). Checked against DOSBox-X: the same writes to the chip, in the same order, and at the
  same rate. **GS** (`sh_smf.c`, `sh_gs.cpp`): the MIDI files on Nuked-SC55's SC-55mk2,
  identical sample for sample to Nuked-SC55's own renderer when set to its timing; looping
  and fading as the FM does. **PC-98** (`sh_nax.c`, `sh_opn.cpp`): the PC-98 releases' own
  driver, NAX, run unchanged in an imitation of a PC-98 on the same interpreter, driving
  ymfm's YM2203 or YM2608; checked against DOSBox-X and a real PC-98's recording. **CD**
  (`sh_mp3.c`): the Memorial Collection's recordings, repeated without a gap, stopped where FM
  fades, as Sakura's CD version does. The mode changes while playing (F1-F4) and is kept per
  game.
- **The originals' bugs** (`doc/quirks.md`): every quirk found is listed with its decision.
  Genuine bugs and oversights are put right, and anything that could be by design is kept;
  `SH_ORIGINAL_BUGS=1` plays them as shipped. That includes 109 typing slips in the three
  games' text (`sh_fix.c`), each release of The Three Sisters' Story getting only its own.
- **Palm** (`src/palm`, `doc/ports.md`), version 1.0: all three games (both releases of 3SIS)
  with FM and CD music, the list of games, the folder tidy, and resume; checked on a Palm TX.
- **Amiga 600** (`doc/ports.md`): postponed (5 December 2026). Measured on an emulated
  A600: pictures and music are to be converted on a PC, and the transitions drawn on bitplanes
  with the blitter (the shared C, already made faster, gives identical frames).

## Tools

```
build\shcon.exe GAMEDIR FIRST VER play      play a game's scripts as text (VER 2 or 3)
build\shcon.exe GAMEDIR FIRST VER auto SEED STEPS [-v]   random play, problems reported
build\shrender.exe GAMEDIR FIRST VER OUTDIR SEED SECONDS [KEYSECS] [FPS] [HZ]
                                            play without a window, writing every frame as BMP
                                            (SH_NAME=... sets the hero's name, %001)
build\shtool.exe gra FILE.GRA [OUT.BMP]     header, animation records, the picture
build\shtool.exe exeanim PROGRAM.EXE        the animation records in a v2 game's program
build\shtool.exe clean GAMEDIR [--palm] [--delete]
                                            what the start-up tidy does to a game's folder
                                            (a list; --delete does it; --palm: as the Palm's)
build\shmusic.exe GAMEDIR SONG.M SECONDS OUT.WAV [LOG]   a song through PMDIBM.COM
                                            (LOG: every write to the chip, in ms)
build\shmusic.exe --replay LOG SECONDS OUT.WAV          a write log played through the chip
build\shmusic.exe --gs ROMDIR GAMEDIR SONG.MID SECONDS OUT.WAV   a MIDI song on the SC-55mk2
build\shmusic.exe --pc98 NAX.COM OPTIONS GAMEDIR SONG.O SECONDS OUT.WAV [LOG]
                                            a PC-98 song through NAX (SH_OPNA=1: the YM2608,
                                            SH_OPNA_ROM=FILE: its rhythm ROM)
build\shmusic.exe --cd FILE.mp3 RATE SECONDS OUT.WAV [ONCE]   a recording as CD mode plays it
```

## Third-party materials

The materials in `third_party/jast/` (`JAST.FNT`, and `logo/`: `KITUNEM2.GRA`, `LOGO.O`, `MARU1.GRA`, `MARU2.GRA`, `MARU3.GRA`, and `TONES.DTA`), `src/palm/app/art/SAKU.ICO` (and the icons made from it: `src/host/macos/Shimai.icns`, and the Palm app's, made by `tools/palm/palm_icon.py`), and `src/host/sdl/skyline.h` (from Runaway City's `OP_012.GRA`) are used in Shimai Engine with JAST’s permission and are excluded from the project’s software license. JAST grants limited, revocable permission to use these materials for the agreed purpose. For permission to reuse or redistribute these materials separately or in a fork, please contact JAST.

## How this was made

This project is a collaboration between its author and an AI: Claude (by Anthropic), working
through Claude Code. The AI wrote most of the code, tools, and documentation under the
author's direction, including the reading of the original programs and file formats. The
author set the goals and made the design decisions: what Shimai Engine is (a plain drop-in
replacement, with no enhancements), which of the originals' bugs and typing slips are put
right and which are kept (`doc/quirks.md`), how the music and the games list should sound and
look. He also judged the results against the original games and tested the builds on the
desktop and the Palm, finding many of the problems himself. Commits made with the AI's help
carry a `Co-Authored-By: Claude` line.
