# Shimai Engine

A portable reimplementation of the engine behind JAST USA's English MS-DOS visual novels:
copy a game's files into a folder and Shimai Engine runs it as the original did. (The name
is a nod to The Three Sisters' Story, *San Shimai*.) Shimai Engine is an independent project,
not affiliated with or endorsed by JAST USA. MIT licence, see `LICENSE`; thanks in `CREDITS.md`.
No game data is part of this project: point Shimai Engine at your own copy of a game's folder.
Only some of the files in it are used; `doc/files.md` lists which, and why the rest
(installers, DOS drivers, launchers, unused pictures) aren't needed.

| Game | Program | Scripts |
|---|---|---|
| The Three Sisters' Story (`3SIS`) | `J_ADV1.EXE` | OVL v2 |
| Runaway City (`runaway`) | `MEI.EXE` | OVL v2 |
| Season of the Sakura (`Sakura`) | `T_ADV1.EXE` | OVL v3 |

Targets: Windows, macOS and Linux (SDL2), the Palm TX (Palm OS 5) and the Amiga 600.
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
src/core/    the engine: plain C99, no platform headers, no globals (Palm rule), explicit widths
src/host/    desktop hosts: sh_files (a game folder), sdl/shimai.c (the player, SDL2)
src/tools/   desktop command-line tools: shtool (decoders), shcon (scripts), shrender (frames)
tools/       get_sdl2.bat: fetches SDL2 (2.32.10, MSVC) into third_party\SDL2 (not kept in git)
doc/         format notes
build.bat    desktop build with MSVC (VS 2022 Build Tools) -> build\shimai.exe and the tools
```

## Playing

```
build\shimai.exe [GAMEDIR] [--name NAME]
```

`GAMEDIR` is the folder of Season of the Sakura, The Three Sisters' Story or Runaway City.
Without it, Shimai Engine looks in its own folder, then the current one. The 640x400 game
screen sits on a 640x480 display as on DOS, scaled to the window. Enter, Space or a click goes
on; Alt+Enter switches full screen. This is an early player: until the programs' own menus are
done, a plain stand-in menu in the text box offers the choices (arrow keys or the mouse,
Enter, Backspace to go back), `--name` sets the hero's name, and there is no music yet.

## Status

- **Pictures** (`sh_gra.c`): every .GRA in the three games decodes (793 pictures).
- **Animations**: records read from the pictures (Sakura) or found in the program (3SIS: 40,
  Runaway City: 23).
- **Scripts** (`sh_script.c`, `sh_vm.c`): the machine runs all three games' scripts; random
  play reaches the endings with no errors (`shcon auto`).
- **Sakura's falling petals** (`sh_petals.c`): read from the program; see `doc/petals.md`.
- **Pictures on screen** (`sh_compose.c`): the originals' buffers, transitions (all twelve
  styles, with their black-out forms), palettes and animations, read from the programs; see
  `doc/pictures.md`. Scenes match DOSBox-X captures pixel for pixel.
- **The text box**: `JAST.FNT` text drawn as the programs do (bold, shadowed, 64 columns,
  three lines then a key), when it waits and when it clears, and the key icon; see
  `doc/text.md`. The 3SIS opening matches DOSBox-X pixel for pixel, the whole screen.
- **Game files**: which of a game's files Shimai Engine plays from, and what it doesn't need
  (installers, DOS drivers, launchers, 21 unused pictures); see `doc/files.md`.
- **Desktop player** (`shimai`, SDL2): plays all three games in a window in real time, with
  the original timer; its screen matches `shrender`'s pixel for pixel.
- Next: the programs' own parts (title menus, openings, name entry, saves, the verb/subject
  menus), checked against the originals in DOSBox-X; then music.

## Tools

```
build\shcon.exe GAMEDIR FIRST VER play      play a game's scripts as text (VER 2 or 3)
build\shcon.exe GAMEDIR FIRST VER auto SEED STEPS [-v]   random play, problems reported
build\shrender.exe GAMEDIR FIRST VER OUTDIR SEED SECONDS [KEYSECS] [FPS] [HZ]
                                            play without a window, writing every frame as BMP
                                            (SH_NAME=... sets the hero's name, %001)
build\shtool.exe gra FILE.GRA [OUT.BMP]     header, animation records, the picture
build\shtool.exe exeanim PROGRAM.EXE        the animation records in a v2 game's program
```
