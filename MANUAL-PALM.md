# Shimai Engine for the Palm

Shimai Engine 1.0 for Palm OS 5 · 4 December 2026 · by cyberpunkgothic

Shimai Engine plays JAST USA's three English MS-DOS visual novels on a Palm handheld. It does
what the original DOS programs did, nothing more: the same pictures, text, menus, music, and
saves. You bring your own copies of the games.

| Game | Releases it plays |
|---|---|
| Season of the Sakura | the CD release |
| The Three Sisters' Story | 1.1 (the CD release) and 1.0 (the floppy release) |
| Runaway City | the floppy release |

These three are the only games JAST USA released on this engine. Shimai Engine is an
independent project, not affiliated with or endorsed by JAST USA. For Windows, see the
desktop manual, `MANUAL.md`.

Contents: [Getting started](#getting-started) · [Playing a game](#playing-a-game) ·
[Music](#music) · [Saves and resume](#saves-and-resume) · [The folder tidy](#the-folder-tidy) ·
[Messages and problems](#messages-and-problems) · [Credits and licence](#credits-and-licence)

## Getting started

### What you need

- **A Palm TX, Tungsten T3 or T5, or LifeDrive** (Palm OS 5, an XScale processor, and a
  screen that turns to landscape). It has been tested on a TX. Other handhelds are told what
  they lack.
- **A memory card** with room for the games, and for their CD music if you want it.
- **Your own copy of a game:** its folder as installed for DOS, or as it is on the CD. Only
  the game's own files are used.
- **For CD music (optional):** the Memorial Collection's MP3 files. See [Music](#music).

### Installing

1. Install `Shimai.prc` on the handheld, as you would any other application.
2. On the memory card, make a folder `/SHIMAI/`, and copy each game's folder into it, under
   any name (`/SHIMAI/3SIS/`, `/SHIMAI/Sakura/`, `/SHIMAI/Runaway/`, ...). A card reader on
   a computer is the quickest way.
3. Start **Shimai** from the launcher.

The Palm's Shimai Engine has no games list on its own screen: the games are the folders in
`/SHIMAI/`, and adding or removing one is copying or deleting its folder.

### Choosing a game

With one game on the card, it starts straight away. With more than one, a list comes up with
each game's title and folder; the last one played is chosen first. Tap a game and **Play**,
or **Quit**. Leaving a game from its own title brings the list back.

## Playing a game

The game plays in landscape at three-quarter size (480x300, each pixel blended from the ones
it covers), with a bar beneath it. Each game starts as it did on DOS: The Three Sisters' Story
with "Presented by" and its title, Season of the Sakura with its opening of petals falling
over the cherry tree, and Runaway City with "JAST", its opening slideshow, and its animated
title. Every screen, menu, and ending is the game's own.

### Controls

| Control | What it does |
|---|---|
| stylus | the mouse: tap to go on and to choose |
| 5-way | the arrow keys; its centre goes on and chooses |
| the nearer of the two buttons past the 5-way | cancel; open the game's menu (SAVE / LOAD / QUIT) |
| the other button (hold) | skip the waits that allow it |
| Home, Calendar | the system's own: they leave the game (see [Saves and resume](#saves-and-resume)) |

### The bar

The bar under the picture shows the music mode. Tap it (or its **Menu** button) for the menu:

- **Music: FM** and **Music: CD** change the music (see [Music](#music)).
- **About Shimai Engine** shows the version, the developer, the game's folder, the licence,
  and the music's credits.

### Each game's menus

- **The Three Sisters' Story:** the title offers New Game (the prologue, then the story),
  Continue game (load a save), and Game End. In the story, the verb and subject menus give
  the choices; the cancel button opens SAVE / LOAD / QUIT.
- **Season of the Sakura:** the title offers START GAME, LOAD, CHARACTER INTRO, and QUIT. In
  the story, the menus sit in the text box, with SAVE / LOAD / QUIT among them.
- **Runaway City:** the title offers New Game, Continue (LOAD 1-5), and Game end. In the
  story, the menus come on the game's own card, with SAVE / LOAD / END.

The hero's name is the game's own, as on DOS. A few bugs and developer oversights in the
original programs are fixed; anything that could have been meant is kept as it was.

## Music

| Mode | What you hear | What it needs |
|---|---|---|
| **FM** | the DOS releases' music, as an AdLib or Sound Blaster played it, by KAJA's own driver | nothing: always there |
| **CD** | the Memorial Collection's recordings | the Memorial Collection's MP3 files in the game's folder |

Choose the mode from the bar's menu: the song starts again in the new mode, and the choice is
kept for that game. A song with no recording plays in FM. The volume follows the system's
**Game Sound** setting (in Prefs, under Sounds & Alerts).

**CD:** copy the Memorial Collection's MP3 files into the game's folder under their own names
(`Sos01.mp3`..., `Sis01.mp3`..., `Run01.mp3`...). The Three Sisters' Story's two start-up
jingles have no recordings, so they play in FM.

The desktop's other modes, GS (a Roland SC-55mk2) and PC-98, need more than the Palm's
processor can give, so the Palm has FM and CD only. A game whose mode was set to GS or PC-98
on Windows plays FM on the Palm.

## Saves and resume

Each game has five save slots. Saves go in `/SHIMAI/Saves/<game>/` on the card, as the DOS
program's own files, so they can be copied to and from DOS and the Windows Shimai Engine:

| Game | Folder in `/SHIMAI/Saves/` | Files |
|---|---|---|
| The Three Sisters' Story 1.1 | `3SIS/` | `SSSDATA1.000` to `SSSDATA5.000` |
| The Three Sisters' Story 1.0 | `3SIS-1.0/` | `SSSDATA1.000` to `SSSDATA5.000` |
| Season of the Sakura | `Sakura/` | `SAKDATA1.000` to `SAKDATA5.000` |
| Runaway City | `Runaway/` | `RUNDATA1.000` to `RUNDATA5.000` |

The music mode is kept beside them in `shimai.ini`, as on Windows.

**Resume:** a Palm app can be closed at any moment, by Home, Calendar, or another app.
When that happens in the middle of a game, Shimai Engine notes where you were
(`RESUME.000`, beside the saves), and starts there again next time. The game's own saves are
still the safe way to keep your place.

## The folder tidy

Each time a game starts, Shimai Engine tidies its folder on the card:

- it deletes the files no game needs: installers, DOS drivers and launchers, Windows'
  leftovers, pictures no script uses, and the music the Palm can't play (`.MID`, `.O`, and
  `TONES.DTA`);
- it moves pictures and scripts lying beside the program into `GRA\` and `OVL\`, as the other
  games have them (this only happens to Runaway City).

Read-only files (the floppy release's) have that flag cleared first. Anything it doesn't
know, such as a DOS save or a read-me, is left alone. This saves room on the card, but the
DOS programs can't run from a tidied folder, so keep your original copy elsewhere.

**A log** of what Shimai Engine did is kept in `/SHIMAI/log.txt`. Send it
with any problem you report.

## Messages and problems

| Message | What to do |
|---|---|
| **Shimai Engine needs a Palm TX, Tungsten T3 or T5, or LifeDrive** | the handheld lacks what the message names (Palm OS 5, an XScale processor, or a screen that turns to landscape) |
| **No /SHIMAI folder on a card** | make the folder `/SHIMAI/` on the card, and put a game's folder in it |
| **No game in /SHIMAI/ on the card** | none of the folders in `/SHIMAI/` holds one of the three games' programs (`T_ADV1.EXE`, `J_ADV1.EXE`, `MEI.EXE`): check you copied the folder the game was installed in |
| **Not enough memory** | close other apps, or soft-reset the handheld, and start again |
| **The script ... is missing** | the game's folder is incomplete: copy it to the card again |
| **The program is damaged**, or **the wrong version** | install `Shimai.prc` again |

- **No sound:** check the system's Game Sound setting.
- **CD music plays FM:** the MP3 files are missing, or not in the game's own folder.
- **A game won't run in DOSBox any more:** it was tidied; use your original copy.

## Credits and licence

Shimai Engine is by cyberpunkgothic, licensed under the GNU GPL, version 2 or (at your
option) any later version (`LICENSE`). On the Palm it uses KAJA's PMDIBM, the music driver
for FM, played on Aaron Giles's ymfm, and Underbit's libmad for the CD music; `CREDITS.md`
gives their licences. With thanks to SuperSakura, for its notes on the files, to
Yanagisawa, for the Pi picture format, and to JAST USA, for the games.

The games, their names, and their art belong to their owners.

**Third-party materials:** the materials in Shimai Engine's icon (Reiko, from Season of the
Sakura's `SAKU.ICO`) are used in Shimai Engine with JAST’s permission and are excluded from the
project’s software license. JAST grants limited, revocable permission to use these materials
for the agreed purpose. For permission to reuse or redistribute these materials separately or
in a fork, please contact JAST.

Shimai Engine was made as a collaboration between its author and an AI (Claude, by
Anthropic); its README describes how.
