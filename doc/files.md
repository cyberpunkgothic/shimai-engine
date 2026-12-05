# Game files: what Shimai Engine plays from, and what it leaves out

Shimai Engine needs only part of what is in each game's folder. It plays from the original
folder as it is (and only reads it), so nothing has to be removed. If you want a trimmed copy
with just the files it uses, this layout works for every game:

```
T_ADV1.EXE / J_ADV1.EXE / MEI.EXE   the game's program (Shimai Engine reads its tables)
JAST.FNT                            the font
*.M, *.MID                          the music (FM, GS)
*.O, TONES.DTA                      the PC-98 music, if added (PC-98 mode)
Sos*.mp3, Sis*.mp3, Run*.mp3        the Memorial Collection's recordings, if added (CD mode)
GRA\                                the pictures the game uses
OVL\                                the scripts
```

## The folder tidied at start-up

Every time it starts, Shimai Engine tidies the game's folder (Windows: `src/host/sh_tidy.c`,
before the window opens; Palm: in the ARM block, with "Tidying the game's folder..." on the
screen while it works). The files no game needs (the tables below) are deleted, and pictures
and scripts at the folder's top level are moved into `GRA\` and `OVL\`, so Runaway City's
folder takes the other games' layout (its 197 pictures and 196 scripts; 3SIS's `MS_CUR.GRA`
too). On the Palm the music it can't play goes as well (GS's `.MID`, PC-98's `.O` and
`TONES.DTA`); its `PMDIBM.COM` stays, since the Palm's FM runs the folder's copy (Windows
brings its own). Once tidied, a start finds nothing to do.

- Windows writes what it did to `Saves\<game>\tidy.txt`; the Palm puts a summary line in
  `/SHIMAI/log.txt` ("tidy: 63 deleted, 393 moved, 0 failed, of 480").
- `shimai --keep-files` leaves the folder alone. Use it for a folder the DOS program also has
  to run from: the DOS `MEI.EXE` can't find its files in `GRA\` and `OVL\` (below).
- When Shimai Engine itself is in the game's folder, its own `PMDIBM.COM` is never deleted.
- Read-only files (the floppy releases') are made writable, then deleted.
- A file already in `GRA\` or `OVL\` under the same name: the top's copy is deleted if the two
  are the same size, else both are left. An empty one there (a failed copy) is replaced.
- The Palm can't move a file between folders, so a move is a copy, read back and compared byte
  for byte, and only then the original deleted; a copy that isn't right is deleted again and
  the original left where it is (the engine finds it there too), so a failed move breaks
  nothing.

Checked 4 December 2026: Windows, a copy of Runaway City tidied by the player, then 90 s of rendered
frames and the player's own autoplay screenshot the same as from the original folder, and a
second start doing nothing. Palm (simulator), a fresh Runaway City folder with every file
read-only: 63 deleted, 393 moved, none failed; all 393 moved files the same as the originals;
the game plays.

## Cleaning a folder by hand: `shtool clean`

```
shtool clean GAMEDIR              list what the tidy would do, and why
shtool clean GAMEDIR --delete     do it
shtool clean GAMEDIR --palm ...   as the Palm's tidy: also the music the Palm doesn't play
```

Shimai Engine plays only these three games, so the cleaner works from fixed lists, one set per
game (`src/core/sh_clean.c`, shared by every host): the files the game uses are kept, the
ones in the tables below are removed, and anything it doesn't know is left alone and listed: a
DOS save (`SAKDATA1.000`...: copy it to `Saves\<game>\` to load it), a read-me, a file in a
folder other than `GRA\` and `OVL\`, another game's file.

Checked 4 December 2026 on copies of all four folders (Sakura, 3SIS 1.1 and 1.0, Runaway City): the
lists give what the usage scan below gives, and 90 s of rendered frames (shrender, seed 7)
are the same from each cleaned copy as from the original. Sakura for the Palm: 657 files kept,
91 removed.

Checked 26 November 2026: for all three games, random play (10 seeds x 20,000 steps) gives exactly
the same run from a trimmed folder as from the original, and 40 s of rendered frames are
identical (Sakura and 3SIS). Sakura's six missing animation pictures (CT02RA0, CT03RA0...)
are missing from the original too (see formats.md).

## The Three Sisters' Story: two releases

Shimai Engine plays both: version 1.1, the CD release (`J_ADV1.EXE` of 11 June 1997, "V1.1"
on its title), and version 1.0, the earlier floppy release (23 October 1996, Sakura Soft's logo
on its title and its thanks at start-up; frontend.md). It tells them apart by the program,
and keeps 1.0's saves apart, in `Saves\3SIS-1.0\`, since a save holds a place in a script
and 44 of 1.0's scripts differ from 1.1's. Compared file by file (27 November 2026): 497 the same,
1.1 lacking none of 1.0's and adding `PAIN.DAT`; the differences are the program, two
pictures (`SANSI`, the title; `SE_063`, below) and 44 scripts, where 1.1 corrects the
translation's spelling and wording, as its read-me says.

The releases Shimai Engine was checked against: Season of the Sakura's CD release, The Three
Sisters' Story's CD (1.1) and floppy (1.0) releases, and Runaway City's floppy release.

One copy of 1.0 tested had a damaged `SE_063.GRA` (one byte longer than 1.1's, and from byte
9577 on not a picture any decoder can read: the lower third shows noise), the same picture
in 1.1 and on the PC-98 being whole. The DOS program draws it all the same: its decoder
reads the damaged data as it comes, and past the file's end into whatever memory follows.
Shimai Engine does likewise (a picture whose data end first is shown, the rest colour 0;
`shtool` calls it damaged). Checked in DOSBox-X (27 November 2026, a scratch copy showing it as
the title): the whole 640x480 display identical but for 109 pixels of the picture's last
row, where the DOS program drew from past the file. The damage came with age (the owner
remembers the picture whole); 1.1's copy, the same picture whole, replaced it.

## Left out: not part of the game

| File | Games | What it is |
|---|---|---|
| `PMDIBM.COM` | all | KAJA's PMD music driver for DOS. Shimai Engine brings its own copy, built from KAJA's released source and byte for byte this one (music.md); the game's is not used |
| `PMP.COM` | 3SIS, Runaway City | a PMD utility to start and stop songs and load sound data; the games don't use it |
| `CDM.COM` | Sakura | a CD-audio driver (KENJI's CDM 4.5b) for Sakura's CD version |
| `FILE.COM`, `MAIN.COM`, `CDATA.000` | all | the floppy installer and its file list (paths on drive a:). Sakura's DOS program won't start without `FILE.COM`, its check for the game disk (quirks.md D5), so a tidied Sakura folder is for Shimai Engine only. Sakura's program keeps a `CDATA.000` of its own (the good endings reached) where the saves go, never this one (frontend.md) |
| `DISK_NO1` | Runaway City | the installer's disk-label marker ("ID") |
| `SAKU-FM.BAT`, `3SIS.BAT`, `Runaway.bat` | all | DOS start-up: load PMDIBM, run the program, unload PMDIBM |
| `RUNAWAY.EXE` | Runaway City | not a program: the same 40-byte batch file as `Runaway.bat`, saved as .EXE (no MZ header, so DOS would run the text as machine code) |
| `MEISUPP.COM`, `MEISUPP2.COM` | Runaway City | exact copies of `MEI.EXE` under other names |
| `*.PIF` | Sakura, Runaway City | Windows 9x shortcut settings from a previous owner (1999, 2003) |
| `AUTORUN.INF`, `SAKU.ICO` | Sakura | the CD's autorun and its icon |
| `Thumbs.db` | Sakura | a Windows thumbnail cache |
| `readme.txt` | Sakura | JAST's read-me (worth keeping, but not needed to play) |
| `DPMI16BI.OVL`, `DPMI32VM.OVL` | Runaway City | DOS extender overlays (1994), not scripts |
| `PAIN.DAT` | 3SIS | an empty marker file. The DOS program looks for `pain.dat` at start-up (findfirst, J_ADV1 code 0x9B11) and quits silently if it is missing, so **the DOS version needs it**; Shimai Engine doesn't. Version 1.0 (the floppy release) has no such check and no such file |
| `SAKDATAn.nnn`, `SSSDATAn.nnn`, `RUNDATAn.nnn` | all | DOS save files, when present (player data, not game data) |

## Left out: pictures nothing uses

Pictures that no script and no part of the program names. The check reads 3SIS's and Runaway
City's picture lists with the script parser (a type byte such as `P` or `8` is glued to the
front of each name there, and Sakura's style bytes such as `9` likewise), and counts an
animation picture (`NAMEA0`) as used when its base picture is.

All of them were decoded and looked at (26 November 2026); all decode cleanly.

| Game | Picture | Size | What it is |
|---|---|---|---|
| Sakura | AB_02_1 | 480x296 | a bedroom by day |
| | AB_03_2 | 480x296 | a station street at dusk |
| | AB_04_2 | 480x296 | a stone wall and a utility pole |
| | AB_06_1 | 480x296 | a river with a railway bridge |
| | AB_07_1 | 480x296 | cherry trees along a riverside path, benches |
| | AB_13_1, AB_13_2 | 480x296 | two near-identical versions of a school entrance |
| | AB_33 | 480x296 | a girl's bedroom at night |
| | CT04C, CT06S | 480x296 | character pictures on the see-through blue |
| | TB_000 | 480x296 | one flat colour (black) |
| 3SIS | KITUNEM | 640x400 | a JAST logo with a fox girl |
| | MEIF | 640x400 | Runaway City's frame picture |
| | PUSH2 | 640x400 | a key-icon strip (as Sakura's PUSH2), drawn at the top left |
| | TB_008 | 480x296 | one flat colour (light green) |
| Runaway City | KITUNEM, PUSH2 | 640x400 | as in 3SIS |
| | MB04_2 | 480x296 | a station platform at night |
| | MB08_2 | 480x296 | shop fronts at night |
| | MB16_2 | 480x296 | an alley by a love hotel at night |
| | MB20 | 480x296 | a house at night |

`TB_000` and `TB_008` are in the installer's file list: probably the installer's own
backgrounds. `KITUNEM` isn't shown at start-up either (DOSBox-X: Runaway City goes from DOS
straight to its title). Sakura's `PUSH2` *is* used (T_ADV1 0xE80C) and is kept.

## Trimmed folders the DOS program couldn't use

- 3SIS's `MS_CUR.GRA` (the mouse cursor) sits beside the program in the original folder; the
  trimmed layout puts it in `GRA\` with the others, where Shimai Engine looks first.
- Runaway City's pictures and scripts go into `GRA\` and `OVL\`. The DOS `MEI.EXE` can't use
  that layout (it only looks beside itself; see formats.md), so keep the original folder for
  DOSBox.
- Sakura's DOS release has no MIDI files. MIDI files added to it must have the names the
  program's song table gives, SK_01.MID to SK_33.MID; music.md lists which song is which.
  Likewise 3SIS's release has no MIDI files for its start-up jingles: START1.MID and
  START2.MID, converted from the PC-98 release's START1.SC5 and START2.SC5 (music.md).
- PC-98 mode plays files only the PC-98 releases have: their `TONES.DTA` and their `.O`
  songs, under the DOS songs' names (SK_nn.O, SS_nn.O, MT_nn.O), and for 3SIS also START1.O
  and START2.O. Their driver, NAX, is Shimai Engine's own copy (music.md); a NAX.COM in the
  game folder is not used.
- Sakura's `SK_01.M` is a copy of `SK_20.M` in the DOS release (quirks.md Q24); a new FM
  arrangement of song 1 can replace it (music.md, "Seia's theme in FM").
- CD mode plays the Memorial Collection's MP3 files, added to the game folder under its
  names: Sos01.mp3-Sos33.mp3 (Sakura), Sis01.mp3-Sis22.mp3 (3SIS, the songs' numbers),
  Run01.mp3-Run22.mp3 (Runaway City, no 08). `CDM.COM`, the DOS CD driver, is not used.
