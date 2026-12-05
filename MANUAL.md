# Shimai Engine manual

Shimai Engine 1.0 for Windows, macOS, and Linux · 5 December 2026 · by cyberpunkgothic

Shimai Engine plays JAST USA's three English MS-DOS visual novels on modern computers. It does
what the original DOS programs did, nothing more: the same pictures, text, menus, music, and
saves. You bring your own copies of the games.

| Game | Releases it plays |
|---|---|
| Season of the Sakura | the CD release |
| The Three Sisters' Story | 1.1 (the CD release) and 1.0 (the floppy release) |
| Runaway City | the floppy release |

These three are the only games JAST USA released on this engine. Shimai Engine is an
independent project, not affiliated with or endorsed by JAST USA. It also runs on Palm
handhelds: see the Palm manual, `MANUAL-PALM.md`.

Contents: [Getting started](#getting-started) · [The games list](#the-games-list) ·
[Playing a game](#playing-a-game) · [Music](#music) · [The folder tidy](#the-folder-tidy) ·
[The command line](#the-command-line) · [Messages and problems](#messages-and-problems) ·
[Credits and licence](#credits-and-licence)

## Getting started

### What you need

- **Windows** (64-bit), **macOS**, or **Linux**. This manual is written for Windows; see
  [On macOS and Linux](#on-macos-and-linux) for what's different there.
- **Your own copy of a game:** its folder as installed for DOS, or as it is on the CD. Only
  the game's own files are used; nothing else needs installing.
- **For the other music modes (optional):** the Roland SC-55mk2's ROMs for GS music, the
  PC-98 release's music files for PC-98 music, or the Memorial Collection's MP3 files for CD
  music. See [Music](#music).

### Shimai Engine's folder

Keep these together in one folder, wherever you like:

| In the folder | What it is |
|---|---|
| `shimai.exe` | Shimai Engine |
| `SDL2.dll` | the window, keys, and sound library it needs |
| `JAST.FNT` | the games' font, which the games list writes with |
| `Logo\` | the JAST logo and jingle Shimai Engine starts with |
| `PMDIBM.COM` | KAJA's music driver, for FM music |
| `NAX\` | Packen Software's music drivers, for PC-98 music |
| `Games\` | your games, one folder each (made for you) |
| `Saves\` | your saves and settings, one folder per game (made for you) |
| `ROMs\` | for your own ROMs, if you have them: `SC-55mk2\` and `YM2608\`, empty to start with, and a `README.txt` saying what goes in each (see [Music](#music)) |

### First start

1. Start `shimai.exe`. After the JAST logo, the games list comes up, empty the first time.
2. Press **Insert** and choose a game's folder, or drag the folder onto the window.
3. Check what the "A new game has been found" window says, choose the music, and choose
   **ADD GAME**. Shimai Engine copies the game into `Games\`; your original folder is never
   changed.
4. Press **Enter** to play.

### On macOS and Linux

Everything works as on Windows, with these differences:

- **macOS** (11 or later, Apple silicon or Intel): the program is `Shimai.app`, with SDL2
  inside it. Keep it in Shimai Engine's folder with the other files; double-click it to start.
  A copy that came by download or AirDrop is stopped the first time: open **System Settings >
  Privacy & Security** and choose **Open Anyway**. On a Mac keyboard, **F1** and **F2** may
  need **fn** held down.
- **Linux** (x86-64, glibc 2.28 or later: Debian 10, Ubuntu 20.04, Fedora 29, or later): the
  program is `shimai`, with SDL2 in `lib/` beside it; nothing needs installing. Start it with
  `./shimai` in a terminal in its folder (or double-click it, in file managers that run
  programs). If it was copied from a FAT32 USB stick, mark it as a program first:
  `chmod +x shimai`.
- Folder names in this manual are written `Games\`; on these systems they're `Games/`.
- There's no folder picker: **Insert** (or **A**, for keyboards without Insert, such as a
  Mac's) says to drag the game's folder onto the window. `--add FOLDER` works too.
- A game's file names can be any mix of capitals and small letters, as on Windows.

## The games list

Shimai Engine starts with the animated JAST logo of the PC-98 release of The Three Sisters'
Story, and its jingle, as that game began; the DOS releases replaced it with their "Presented
by" screen. It lasts about eight seconds; any key or click ends it.

The list shows every game in `Games\`, in alphabetical order, on a screen in the style of a
PC-98 intro: Runaway City's city at night, the chosen game's art and logo, falling petals,
and a scrolling line of the keys at the bottom. A tune from one of your games plays behind it
(The Three Sisters' Story's `SS_09`, Season of the Sakura's `SK_09`, or Runaway City's
`MT_07`), picked at random each time Shimai Engine starts and played in that game's music
mode. Apart from the city, which is always there, only the games you have add anything to
the screen.

| Key | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End, mouse wheel | choose a game |
| Enter or Z, a click on the chosen game, a double click | play it |
| F1 or O | the game's options (its music mode) |
| F2 or I | the info screen: the version, the developer, and the credits |
| Insert or A | add a game |
| Delete | remove the chosen game |
| Esc or X | quit Shimai Engine |
| Alt+Enter | full screen, or back to a window |

In the list's windows, Up, Down, and Tab move between the choices, Left and Right change a
setting or pick a button, Enter does it, and Esc closes the window. The mouse works too.

### Adding a game

Press **Insert** (or **A**) and choose the game's folder, drag the folder onto the window, or
start Shimai Engine with `--add FOLDER`. Shimai Engine checks that the folder holds one of the
three games and shows what it will do:

- **Game** and **From:** the game it found, and where.
- **Into:** its new folder in `Games\` (the folder's own name, with a number added if that
  name is taken).
- **Copy:** how many files and megabytes it copies, and how many files no game needs it
  leaves out (installers, DOS drivers, launchers, unused pictures).
- **Tidy:** for Runaway City, the pictures and scripts it moves into `GRA\` and `OVL\` once
  copied, the way the other two games keep them.
- **Music:** the music mode the game starts in. The modes the folder can't play are greyed
  out.
- **Saves:** where the game's saves will go.

Choose **ADD GAME** to copy it, or **CANCEL**. The copy shows its progress, and the new game
is chosen in the list when it's done. Both releases of The Three Sisters' Story can be in the
list together; they keep their saves apart. A folder that's already in `Games\` can't be
added again.

You can also copy a game's folder into `Games\` yourself: it's in the list the next time
Shimai Engine starts, and tidied the first time it's played.

### Removing a game

Press **Delete** and choose **REMOVE**. This deletes the game's copy in `Games\` and nothing
else: its saves stay in `Saves\`, and the folder you first added it from is untouched.
**CANCEL** is chosen at first, so pressing Enter by mistake removes nothing.

### Options

**F1** (or **O**) opens the chosen game's options: the music mode it starts in. Left and Right
change it, and **OK** keeps it. The same setting changes when you switch music while playing
(see [Music](#music)).

### The info screen

**F2** (or **I**) shows Shimai Engine's version and build date, its developer
(cyberpunkgothic), its licence, and the credits for the games and the outside parts it uses.
Up, Down, and the mouse wheel scroll it; Enter or Esc closes it.

## Playing a game

Each game starts as it did on DOS: The Three Sisters' Story with "Presented by" and its
title, Season of the Sakura with its opening of petals falling over the cherry tree, and
Runaway City with "JAST", its opening slideshow, and its animated title. Every screen, menu,
and ending is the game's own.

### Controls

The keys are the original programs':

| Key | What it does |
|---|---|
| Enter, Z, or the left mouse button | go on; choose |
| Esc, X, Insert, or the right mouse button | cancel; open the game's menu (SAVE / LOAD / QUIT) |
| arrow keys, or the mouse | move in menus |
| Ctrl (hold) | skip the waits that allow it |
| F1, F2, F3, F4 | music: FM, GS, PC-98, CD |
| Alt+Enter | full screen, or back to a window |

The game screen is 640x400 on a 640x480 display, as on DOS, scaled to fit the window.

### Each game's menus

- **The Three Sisters' Story:** the title offers New Game (the prologue, then the story),
  Continue game (load a save), and Game End. In the story, the verb and subject menus give
  the choices; a right click opens SAVE / LOAD / QUIT.
- **Season of the Sakura:** the title offers START GAME, LOAD, CHARACTER INTRO, and QUIT. In
  the story, the menus sit in the text box, with SAVE / LOAD / QUIT among them.
- **Runaway City:** the title offers New Game, Continue (LOAD 1-5), and Game end. In the
  story, the menus come on the game's own card, with SAVE / LOAD / END.

The hero's name is the game's own, as on DOS.

### Saves

Each game has five save slots. Saves go in `Saves\<game>\` beside Shimai Engine, as the DOS
program's own files, so saves can be copied to and from DOS and the Palm:

| Game | Folder | Files |
|---|---|---|
| The Three Sisters' Story 1.1 | `Saves\3SIS\` | `SSSDATA1.000` to `SSSDATA5.000` |
| The Three Sisters' Story 1.0 | `Saves\3SIS-1.0\` | `SSSDATA1.000` to `SSSDATA5.000` |
| Season of the Sakura | `Saves\Sakura\` | `SAKDATA1.000` to `SAKDATA5.000` |
| Runaway City | `Saves\Runaway\` | `RUNDATA1.000` to `RUNDATA5.000` |

The two releases of The Three Sisters' Story keep their saves apart because their scripts
differ. Removing a game from the list never deletes its saves.

### Leaving a game

Choosing Game End (or QUIT) on the game's own title brings you back to the games list; a game
over, an ending, or QUIT in the story first go back to the title, as on DOS. Closing the
window quits Shimai Engine straight away, as switching off the PC did; save first.

### What's different from DOS

Nothing you'd choose to notice. A few bugs and developer oversights in the original programs
are fixed (for example Season of the Sakura's key-wait icon, which shipped incomplete, and
the TIARE logo that flashed by too fast with FM music); anything that could have been meant
is kept as it was. Each one is listed, with what was decided, in `doc/quirks.md`.

## Music

The games came with music in several forms, and Shimai Engine can play each of them. Every
mode is the real thing, played by the original drivers or an emulation of the original
hardware.

| Mode | What you hear | What it needs |
|---|---|---|
| **FM** | the DOS releases' music, as an AdLib or Sound Blaster played it | nothing: always there |
| **GS** | the games' MIDI files on a Roland SC-55mk2 | your own copy of the SC-55mk2's ROMs |
| **PC-98** | the Japanese PC-98 releases' music, on the sound board each was written for | the PC-98 release's music files in the game's folder |
| **CD** | the Memorial Collection's recordings, as Season of the Sakura's CD version played its CD | the Memorial Collection's MP3 files in the game's folder |

To change it while playing, press **F1** (FM), **F2** (GS), **F3** (PC-98), or **F4** (CD):
the song starts again in the new mode, and the window's title shows which mode is playing.
The choice is kept for that game and used next time. In the games list, **F1** sets it too.
A mode whose files are missing plays FM instead.

**GS:** put the SC-55mk2's ROMs (`rom1.bin`, `rom2.bin`, `rom_sm.bin`, `waverom1.bin`, and
`waverom2.bin`) in `ROMs\SC-55mk2\` beside Shimai Engine. They are Roland's and aren't
included. GS emulates the whole module as it plays, which needs a reasonably fast processor:
on low-powered computers (netbooks and small Celeron or Pentium machines, for example) the
music stutters. Use FM, PC-98, or CD on those.

**PC-98:** copy the PC-98 release's `TONES.DTA` and its `.O` songs into the game's folder,
under the DOS songs' names: `SK_nn.O` (Season of the Sakura), `SS_nn.O` with `START1.O` and
`START2.O` (The Three Sisters' Story), or `MT_nn.O` (Runaway City). For Season of the
Sakura's drums, put your own copy of the YM2608's rhythm ROM in
`ROMs\YM2608\ym2608_adpcm_rom.bin`; without it, the songs play without drums.

**CD:** copy the Memorial Collection's MP3 files into the game's folder under their own
names (`Sos01.mp3`..., `Sis01.mp3`..., `Run01.mp3`...). The Three Sisters' Story's two
start-up jingles have no recordings, so they play in GS (or FM without the ROMs).

The same song can sound quite different from one mode to another: each was arranged
separately. Season of the Sakura's beach song, for one, is a different arrangement in FM and
on the CD.

## The folder tidy

Each time a game starts, Shimai Engine tidies the game's folder in `Games\`:

- it deletes the files no game needs: installers, DOS drivers and launchers, Windows'
  leftovers, and pictures no script uses (`doc/files.md` lists them all, with the reasons);
- it moves pictures and scripts lying beside the program into `GRA\` and `OVL\`, as the
  other games have them (this only happens to Runaway City).

Anything it doesn't know, such as a DOS save or a read-me, is left alone. What it did is
written to `Saves\<game>\tidy.txt`. Games added through the list are tidied as they're
copied, so there's nothing left to do.

The DOS programs can't run from a tidied folder (DOS Runaway City can't find its files in
`GRA\` and `OVL\`), so keep your original folder for DOSBox. To play a folder with Shimai
Engine without tidying it, use `--keep-files`.

## The command line

```
shimai.exe [GAMEDIR] [--music fm|gs|pc98|cd] [--nosound] [--keep-files]
shimai.exe [--add FOLDER]
```

| Option | What it does |
|---|---|
| `GAMEDIR` | play that game folder straight away, without the list; Shimai Engine quits with the game |
| `--music MODE` | the music mode for this run only (`fm`, `gs`, `pc98`, or `cd`) |
| `--nosound` | no music |
| `--keep-files` | leave the game's folder untidied |
| `--add FOLDER` | open the list's "A new game has been found" window for that folder |

If `shimai.exe` sits inside a game's folder, it plays that game straight away, the way
Shimai Engine was first used.

## Messages and problems

| Message | What to do |
|---|---|
| **That isn't a folder** | choose or drop the game's folder itself, not a file in it |
| **No game in that folder** | the folder has none of the three games' programs (`T_ADV1.EXE`, `J_ADV1.EXE`, `MEI.EXE`): check you chose the folder the game was installed in |
| **Already in the list** | the folder is already in `Games\`: it's in the list |
| **The game couldn't be copied** | the reason is shown, often a full disk; nothing was added |
| **Not all of it was removed** | some files in the game's folder couldn't be deleted (open in another program?); delete what's left of the folder in `Games\` by hand |
| **JAST.FNT is missing** | put `JAST.FNT` back beside `shimai.exe` |

- **A music mode is greyed out, or plays FM:** its files are missing; see [Music](#music).
- **Season of the Sakura has no drums in PC-98 mode:** the YM2608's rhythm ROM is missing.
- **A game won't run in DOSBox any more:** it was tidied; use your original folder, or
  `--keep-files` for a folder DOS must still run from.

## Credits and licence

Shimai Engine is by cyberpunkgothic, licensed under the GNU GPL, version 2 or (at your
option) any later version (`LICENSE`). The info screen (**F2**) and `CREDITS.md` list the
outside parts it uses, with their licences: KAJA's PMDIBM, Packen Software's NAX, Aaron
Giles's ymfm, Nuked-SC55 (nukeykt and J.C. Moyer), minimp3 (lieff), and SDL2. With thanks
to SuperSakura, for its notes on the files, to Yanagisawa, for the Pi picture format, and to
JAST USA, for the games.

The games, their names, and their art belong to their owners.

**Third-party materials:** the materials in `JAST.FNT`, `Logo\` (`KITUNEM2.GRA`, `LOGO.O`,
`MARU1.GRA`, `MARU2.GRA`, `MARU3.GRA`, and `TONES.DTA`), Shimai Engine's icon (Reiko, from
Season of the Sakura's `SAKU.ICO`), and the night skyline behind the games list (from Runaway
City's `OP_012.GRA`) are used in Shimai Engine with JAST’s permission and are excluded from the
project’s software license. JAST grants limited, revocable permission to use these materials
for the agreed purpose. For permission to reuse or redistribute these materials separately or
in a fork, please contact JAST.

Shimai Engine was made as a collaboration between its author and an AI (Claude, by
Anthropic); its README describes how.
