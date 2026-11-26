# Game files: what Shimai Engine plays from, and what it leaves out

Shimai Engine needs only part of what is in each game's folder. It plays from the original
folder as it is (and only reads it), so nothing has to be removed. If you want a trimmed copy
with just the files it uses, this layout works for every game:

```
T_ADV1.EXE / J_ADV1.EXE / MEI.EXE   the game's program (Shimai Engine reads its tables)
JAST.FNT                            the font
*.M, *.MID                          the music
GRA\                                the pictures the game uses
OVL\                                the scripts
```

Checked 2026-11-26: for all three games, random play (10 seeds x 20,000 steps) gives exactly
the same run from a trimmed folder as from the original, and 40 s of rendered frames are
identical (Sakura and 3SIS). Sakura's six missing animation pictures (CT02RA0, CT03RA0...)
are missing from the original too (see formats.md).

## Left out: not part of the game

| File | Games | What it is |
|---|---|---|
| `PMDIBM.COM` | all | the PMD music driver for DOS; Shimai Engine plays the music itself |
| `PMP.COM` | 3SIS, Runaway City | a PMD utility to start and stop songs and load sound data; the games don't use it |
| `CDM.COM` | Sakura | a CD-audio driver (KENJI's CDM 4.5b) for Sakura's CD version |
| `FILE.COM`, `MAIN.COM`, `CDATA.000` | all | the floppy installer and its file list (paths on drive a:) |
| `DISK_NO1` | Runaway City | the installer's disk-label marker ("ID") |
| `SAKU-FM.BAT`, `3SIS.BAT`, `Runaway.bat` | all | DOS start-up: load PMDIBM, run the program, unload PMDIBM |
| `RUNAWAY.EXE` | Runaway City | not a program: the same 40-byte batch file as `Runaway.bat`, saved as .EXE (no MZ header, so DOS would run the text as machine code) |
| `MEISUPP.COM`, `MEISUPP2.COM` | Runaway City | exact copies of `MEI.EXE` under other names |
| `*.PIF` | Sakura, Runaway City | Windows 9x shortcut settings from a previous owner (1999, 2003) |
| `AUTORUN.INF`, `SAKU.ICO` | Sakura | the CD's autorun and its icon |
| `Thumbs.db` | Sakura | a Windows thumbnail cache |
| `readme.txt` | Sakura | JAST's read-me (worth keeping, but not needed to play) |
| `DPMI16BI.OVL`, `DPMI32VM.OVL` | Runaway City | DOS extender overlays (1994), not scripts |
| `PAIN.DAT` | 3SIS | an empty marker file. The DOS program looks for `pain.dat` at start-up (findfirst, J_ADV1 code 0x9B11) and quits silently if it is missing, so **the DOS version needs it**; Shimai Engine doesn't |
| `SAKDATAn.nnn`, `SSSDATAn.nnn`, `RUNDATAn.nnn` | all | DOS save files, when present (player data, not game data) |

## Left out: pictures nothing uses

Pictures that no script and no part of the program names. The check reads 3SIS's and Runaway
City's picture lists with the script parser (a type byte such as `P` or `8` is glued to the
front of each name there, and Sakura's style bytes such as `9` likewise), and counts an
animation picture (`NAMEA0`) as used when its base picture is.

All of them were decoded and looked at (2026-11-26); all decode cleanly.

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
- Sakura's MIDI files keep the tune titles they were given ("01 Main Theme.mid"...); the
  program's song table names them SK_01.MID..., so they still need mapping (see formats.md).
