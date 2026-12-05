# File formats (as found so far)

## Pictures: .GRA

Pi pictures (16 colours). Byte order big-endian in the header.

- 2 bytes signature ("Pi", or 00 00 in JAST's files)
- comment up to a 0x1A byte. Season of the Sakura keeps animation records here (below).
- more junk up to the first 00 byte, which is the start of the header:
  00, mode, aspect x, aspect y, depth (4), machine id (4 chars, "JAST"),
  extension length (2) and extension, width (2), height (2), palette 16 x RGB (top nibble counts)
- the compressed pixels.

Decompression (`src/core/sh_gra.c`): pixels in pairs; a stream of copies (5 places: 4 back,
or 2 back if the last two are equal; 1 up; 2 up; up and 1 right; up and 1 left; run length in
pairs, Elias-gamma style) and literal colours (move-to-front list per preceding colour, codes
1x / 00x / 010xx / 011xxx). The same place code twice ends a run of copies; literal pairs are
followed by a continue bit. The first pair is literal, and the first copy after it is one pair
shorter. Checked: every one of the 793 pictures in the three games decodes and uses its data up.

Sizes: full screen 640x400; scene window 480x296; character cut-outs on a flat key colour.

## Animation records (178 bytes, little-endian)

```
0    u16       steps (1-32)
2    char[36]  frame picture name, zero padded
38   u16       frame picture width / 8
40   u16       frame picture height
42   u16       x / 8
44   u16       y
46   u16       frame width / 8
48   u16       frame height
50   u16[32]   frame shown at each step
114  u16[32]   ticks before that step (about 80 ticks a second)
```

Frames are stacked top to bottom in the frame picture (then further columns).

- OVL v3 (Sakura): in the picture's comment, each byte stored as two bytes' top nibbles.
  Position relative to the picture.
- OVL v2 (3SIS, Runaway City): whole bytes in the program (`sh_anim_scan` finds them:
  J_ADV1.EXE from 0x15B40, MEI.EXE from 0x162B0). Position on the 640x400 screen; these games
  show the scene picture at (80, 15).

Typical eye animation: frames 0,1,2,0,1,2 with delays 5,300,5,5,10,5 (blink, a long open
stare, a quick double blink).

## Scripts: .OVL

Header, bytecode, and commands as in SuperSakura's `jast-ovl.md`, with these corrections found
by disassembling every script and running them all (`shcon auto`):

- `12 04/05 v s`: hide/show subject: the **verb comes first**, then the subject (both 1-based).
  (The notes have them the other way round; Sakura CS209_2 loops for ever that way.)
- `0B 0B/0C n dest src...`: AND/OR: **n counts dest too** (n-1 sources). One byte shorter
  than the notes say; the extra byte threw Sakura CS507_1 into the middle of a picture command.
- `00` inside code reached by `0B 38` / `0B 39` (call, case-call) **returns from the call**
  (Sakura CSC01_*: case-call targets end in 00, not 03).
- `13 ... 0D xx yy`: picture position x = xx * 8, y = yy (Sakura sprites: 0D 1E 00 -> 240, as
  the animation loaded right after at 240,0).
- Script names are cut to 8.3 as DOS does: 3SIS SK_306 asks for `SK_303.OVL",0`.
- Some Sakura scripts have no header (bytecode from byte 0); OP_01 is the opening narration:
  lines of text separated by 00, run by the program itself.
- Runaway's DPMI*.OVL are programs, not scripts.
- Sakura scripts load animations whose pictures don't exist (CT02RA0, CT03RA0, AE_007GA0...):
  show nothing.

Commands used (all three games): text, 00, 01, 0A, 04, 0B (01-09, 0A, 0B, 0C, 14, 32-39),
0C, 10, 12; v2: 06, 07, 09, 0F, 11-02, 13, 14; v3: 03, 06, 08, 0F, 13, 14-01/03, 15, 16, 17, 18.
No immediate multiple-choice commands (0B 46-4B). `19` (in the notes as "clear the text") is
in no script, and both programs' text loops skip it (doc/text.md).

Random play (`shcon auto`, 60 seeds each): Sakura reaches good endings 1, 3, 4, 6, and 8, and bad
endings; Runaway City its bad ending (MT_9906); 3SIS its game over (GOVER). No errors.

## What the programs hold

- the first script: Sakura `CS101.OVL`, 3SIS `SK_101.OVL`, Runaway City `OP_01.OVL`
- the song table, .M and .MID names in order (song numbers in scripts index it, 1-based):
  Sakura SK_01-SK_33; 3SIS SS_01-SS_16, SS_18, SS_20-SS_22, START1, START2;
  Runaway City MT_01-MT_07, MT_09-MT_22. So the MIDI files must be named like SK_05.MID.
- the title menu, save/load menus (five slots; files SAKDATAn.nnn, SSSDATA..., RUNDATA...),
  3SIS's prologue text, Runaway City's opening slideshow (OP_001-OP_013), Sakura's falling petals
- where files are looked for: T_ADV1 and J_ADV1 have the folder names `gra\` and `ovl\` (and
  `.\`, `B:`); MEI.EXE has none and opens every picture and script beside itself. So Runaway
  City's files cannot be moved into GRA\ and OVL\ for the original: tried in DOSBox-X
  (26 November 2026), MEI.EXE quits to DOS within a second, while the flat folder plays. Shimai Engine
  looks in GRA\ / OVL\ first and then beside the program, so it runs either layout (random
  play and 600 rendered frames identical for both).
- saves go to the folder `TMP` names, else `TEMP`, else `C:\` (T_ADV1 0x9D08; quirks.md D4): `%s\SAKDATA%1d.%03d`,
  `SSSDATA...`, `RUNDATA...`.
- J_ADV1 (3SIS) checks at start-up that `pain.dat` exists and quits silently if it doesn't;
  it also loads `ms_cur` (MS_CUR.GRA, the mouse cursor). Which files are needed at all:
  `doc/files.md`.
- `%001` in text is the hero's name.
- the text box (place, font, waits, the key icon's frame sequence): see `doc/text.md`. The
  font is `JAST.FNT`, the same file in all three games.

On DOS the games use a 640x480 display with the 640x400 game screen 40 lines down. The scene
window is at (80, 16) of the game screen in Sakura, (80, 15) in 3SIS and Runaway City (display
(80, 56)); the frame picture around it is FREFRE (Sakura), FLERIN (3SIS), MEIF (Runaway City).

## Music

- .M: PMD, mode byte 02 (the OPL version driven by PMDIBM.COM).
- .MID: Roland GS versions (3SIS, Runaway City), never played by the DOS programs. Sakura has
  none; MIDI files converted from its PC-98 songs must be named SK_01.MID... (the song-number
  to title list is in music.md).
- More, with the PC-98 originals' NAX and Recomposer files: `music.md`.

## The key-wait icon: PUSH.GRA

While the game waits for a key, a 16x16 icon animates at the bottom right of the text box
(at column (box x + box w - 16) / 8, line box y + box h - 16). `PUSH.GRA` is a 128x16 strip
of eight 16x16 frames, loaded once at start-up into a buffer (data 0x147 = "push") and copied
to the screen whole (all 16 lines, every colour, no see-through colour). One step every 5
timer ticks (T_ADV1 0xC83F; a cycle of 3SIS's icon takes 0.88 s in DOSBox-X, 18 x 5 ticks at
102 Hz), through a per-game sequence copied out of the program's data:

| Game | sequence (frame numbers) | where |
|---|---|---|
| Sakura | 0 x10, 1 2 3 4 5 6 7 (17 steps) | T_ADV1 data 0x11BE, draw at code 0xC789 |
| 3SIS | 2 2 3 3 4 4 5 5 0 0 1 1 2 2 6 6 7 7 (18 steps) | J_ADV1 data 0xCA6, draw at code 0xB71A |
| Runaway City | as Sakura (17 steps) | MEI data 0xD00, copied at code 0x94D4 |

The pictures differ per game. Sakura's is a lid alone that presses down and comes back
(nothing below it: the lower lines are colour 0). 3SIS's is a lid over a white cushion with a
face that blinks, and frame 6 drops the lid onto it with a splash. Runaway City's is a figure
with falling drops. Checked in DOSBox-X (26 November 2026): Sakura draws exactly its strip, and 3SIS
draws the cushion and the splash.
Sakura's icon is incomplete in the original too (confirmed in DOSBox 0.74 by the developer): its strip
lacks the cushion and splash that 3SIS has, probably lost in JAST's conversion. Shimai Engine
completes it with its own drawing (quirks.md Q1).

Sakura also has `PUSH2.GRA` (the same lid on white), swapped into the same buffer by one
routine (code 0xE80C) and swapped back when it ends.

Original bug, fixed in Shimai Engine (quirks.md Q2): before animating, the program saves the 16x16 background to put back when
the key comes, but divides the column by 8 twice, so it saves the block at about column x/64
(near the box's left edge) and pastes that over the icon's place. It normally doesn't show,
because the box is cleared or redrawn next.
