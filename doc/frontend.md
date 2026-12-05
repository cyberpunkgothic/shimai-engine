# The programs' own parts: start-up, title, menus

What each program does outside the scripts, read from the programs and checked against
DOSBox-X. Times are in game timer ticks (102.4 Hz, see
petals.md) unless marked.

## What each game does on its own (no keys)

| Game | Start-up |
|---|---|
| Sakura | straight into the opening: petals over the cherry tree, the narration typed beneath |
| 3SIS | "Presented by (C)JAST", then the title `SANSI` with a menu: New Game / Continue game / Game End (version 1.0, the floppy release: Sakura Soft's thanks between the two) |
| Runaway City | a small "JAST", the opening slideshow (OP_001-OP_012), then the title `OP_013`, animated, with a menu: New Game / Continue / Game end |

## The Three Sisters' Story (J_ADV1.EXE)

Start-up, code 0x98B7:

1. Screen palette all black (0xF2E:0x176), the screen cleared to colour 0 (0xE27:0x7B),
   colour 1 set to white (0xE61:0x195, a VGA BIOS palette call).
2. Wait 200 ticks (0x105F:0x328, not cut short by keys); song 23; wait 20.
3. "Presented by (C)JAST" (DS:0x17E) centred: x = (80 - length) / 2 * 8 = 240, y = 192,
   colour 0x11 (bit 0x10 bold, colour 1) on background 0 (0x105F:0xD1). Wait 250.
4. Palette black, screen cleared, `SANSI` (640x400) drawn; song 24; palette all white
   (every component 15); wait 160.
5. Fade from white to SANSI's palette (0xCF0:0x9F): 16 steps, level 0..15, each component
   c * level / 15 + (15 - level), each step followed by a wait of 15 that a key or click
   ends early (0xCF04). That wait ends only when *more* than its ticks have gone by (16
   ticks), where the plain waits (0x105F:0x328, 0xCF65) end when they have; the DOSBox-X
   frame times rule out 15 (each step 0.152-0.164 s).
6. The title menu (0xA52:0x7DF) from the description at DS:0x648: 3 entries, box at
   (256, 296); New Game -> 6, Continue game -> 1, Game End -> -2. The result picks one of
   nine actions (jump table at code 0x9999).

Checked in DOSBox-X: the text shows 2.5 s (250 ticks at 102.4 Hz); the menu comes 887
ticks after the start.

The bands above and below the game screen: the screen clear fills the whole 640x480 display
with colour 0, and the title's palette has white as colour 0, so on DOS the bands are light
grey around the title (quirks.md Q10).

### Version 1.0 (the floppy release)

The first release's `J_ADV1.EXE` (138256 bytes, 23 October 1996) is the same program as the
CD's 1.1 (138080 bytes, 11 June 1997) built a little differently. Compared instruction by
instruction, the only change in what it does is the start-up (1.0 code 0x985A):

- After "Presented by" (DS:0x2A9 in 1.0) and its wait of 250 (code 0x991F): palette black,
  screen cleared, four lines centred as "Presented by" is, at y = 166 + 17 * line, colour
  0x11, from four near pointers at DS:0x10E: Sakura Soft's thanks ("Thank you for
  supporting Sakura Soft by purchasing this game." / "We depend on your support in order
  to continue to bring quality titles to you." / "For more information about upcoming
  titles, or to download free images," / "see our homepage at www.sakurasoft.com or leave
  email to info@sakurasoft.com."). Colour 1 white, song 23 again (it goes on: the song
  call doesn't restart the song playing), then a wait of 1000 that a key or click ends
  early (0xCF04 in 1.1, 0xCEF:0xE in 1.0). Then the title as in 1.1.
- No `pain.dat` check (1.1's 0x9B0B and the library routine at 0x754 it uses).

1.0's data are 1.1's 290 bytes on (its data segment starts at 0x176A0 in the file, 1.1's
at 0x17710), but for the strings before them: "Presented by" and "SANSI" 299 bytes on, and
the thank-you table. Every address Shimai Engine reads was checked by its contents (the
menus, the prologue's pages and times, the song table, the pointers' start, the key
icon's sequence, the hero's name, and the save name): the same in both. Its `SANSI` has
Sakura Soft's logo where 1.1's has JAST USA's and "V1.1", and no stray stroke (Q14).
Shimai Engine tells the two apart by where "Presented by" stands.

Checked in DOSBox-X (27 November 2026): the start-up from "Presented by" to the title menu, 81
frames, every one identical to Shimai Engine's, the whole 640x480 display (with
`SH_ORIGINAL_BUGS=1` for the bands); the thanks last 9.75 s.

The menu (0xA52:0x7DF) is drawn by 0xA526, run by 0xA9B3, and put back by 0xA84D:

- Description (DS:0x648): count, x, y, then (0x0A on) per entry a far pointer to its text,
  its value, and a type (0 text; 1 and 2 picture entries, used elsewhere). The box is as wide
  as the longest entry (16 characters in the in-game form, flag [0x63C]).
- Title form: outlines at 3, 2, and 1 pixels out in colours 15, 0, 15, the inside filled
  with 0, the entries in colour 0x0F (plain, not bold), one per 16 lines. In SANSI's palette
  0 is white and 15 black: a white box with a black frame and black text.
- Run: the mouse is held inside the box (INT 33h limits: x from the box's left to its right
  edge, y over its rows), which pulls a pointer outside it to the nearest point inside at
  once (the program's own "outside: to the top-left corner" check after it never fires).
  The pointer starts at (0, 0), so the title menu gets it at the corner; the load menu,
  narrower, keeps the row the pointer was on (seen in DOSBox-X). The row under it is highlighted by XORing the row with 15. The
  arrow keys (0xA89E) move the pointer, not the highlight: up / down a row (wrapping round),
  left / right to the first / last row, always to (right edge - 2, row middle). Left button
  = choose (the entry's value), right button = -1 (the title then offers its menu again).
- Keys (keyboard hook J_ADV1 0x112C6, INT 15h AH=4Fh): Enter and Z count as the left button,
  Esc, X, and Insert as the right one (0x10DD4); also Ctrl, Shift, PgUp, PgDn. No Space. The
  fade's waits (0xCF04) end early on either button or while Ctrl is held.
- Pointer: drawn by the program (0x10C6:0x41F), a 32x32 picture from MS_CUR.GRA (four of
  them side by side, colour 8 see-through) at the pointer's exact x and y, clipped at line
  400; the screen under it is saved 5 bytes (40 pixels) wide from column x / 8, 32 lines
  (0x10C6:0x472). The menus use picture 0 (0x10C6:0x4C9). It is taken off the screen around
  every change (0x10C6:0x322 / 0x2FB).
- The mouse poll (0x10CFC) also reads the keyboard: while an arrow key is held the pointer
  moves 1 pixel a poll (10 with Shift), and the program sets the mouse there. In a menu, an
  arrow press first jumps to the row (0xA89E), then the pointer drifts by however many polls
  the key stays down: in DOSBox-X's typed keys, 1 line for down, 2 pixels for left. The
  polls are as fast as the program loops, so the rate depends on the machine: **not yet in
  Shimai Engine** (the row jumps are).

Strings for the in-game system menu are in the same place: SAVE / LOAD / QUIT, LOAD 1-5,
SAVE 1-5, Settings, FM / MIDI, CONTINUE, QUIT GAME, STATS, MOVE MODE (DS:0xC0E-0xCA0), and
three leftovers, "TENSHITACHI NO GOGO 2/3/4" (DS:0xBCC), from the earlier JAST engine.

In Shimai Engine: `src/core/sh_front.c`, which reads the texts, the title picture's name and
the menu's description from the program. Checked against DOSBox-X (26 November 2026): the
"Presented by" screen, a frame in the middle of the fade, and the menu with its highlight and
pointer are identical, pixel for pixel; so are all sixteen fade steps, and the times, keys,
and menu values agree with the program's. Approved 26 November 2026 (the fade's steps then
lengthened from 15 to 16 ticks, see above).

### The title's actions and the main loop

The title menu's value + 2 indexes a jump table (code 0x9999, segment base 0x9120):

| Value | Entry | Action |
|---|---|---|
| -2 (Game End) | 0x9A4E | `exit(0)` |
| -1, 0, 3, 4, 5 | 0x9A58 / 0x9A5D | the menu again (a right click gives -1) |
| 1 (Continue game) | 0x9A41 | the load menu (DS:0x7E6, at the title menu's place); its choice is loaded (0xA24:0x114); if that fails, the title menu again |
| 2 | 0x9A48 | 0x9808 (no title entry has this value) |
| 6 (New Game) | 0x9AB2 | return -1 |

The main loop (0x9B4D): with no game going (`[0x3188]` = 0) it puts `SK_101.OVL` (DS:0x1A2)
as the script to start, sets `[0x63C]` = 0 (title-style menus), runs the title, and sets
`[0x63C]` = 1. If the title gave anything but a save slot 0-4, the **prologue**
(0xCF0:0x40E) runs. Then: frame to be redrawn (`[0x438]` = 1), the palette faded to black
(0xF2E:0x7C, no pauses, so at once), the screen cleared, the scripts run (0xC13:0x92D), and
song 0. When the scripts end with no game going, back to the title; otherwise `exit(0)`.

### The prologue (0xCF0:0x40E)

All of it read from the program: the picture `SP_001` (DS:0x1917), the pages (DS:0xD78:
25 near pointers each, 0x32 bytes a page), each page's time (DS:0xF9E, words, in 100
ticks: 18, 10, 15, 10, 10, 15, 20, 15, 15, 15, 15).

1. Palette to black (at once), screen cleared, song 1, colour 8 set to white.
2. `SP_001` (480x296) into a buffer and shown at column 10, line 52, by J_ADV1's own
   dissolve (0x1218:0x92E) with its palette: 8 passes through four line masks (line mod
   4; Sakura's and the scene dissolve use eight), each gaining a random bit a pass
   (Borland `rand() * 8 / 32768`, until the bit is new), no pause. Each line is copied
   (0xFD8:0xA) after waiting for the display to be blanked, in VGA write mode 0 through the
   bit mask without reading the screen first: the pixels left out get the VGA latches
   (quirks.md Q12).
3. Wait 300 ticks. Dim (0xD13F): for p = 100 down to 70, each component c * p / 100,
   colour 8 white (for the text), wait 2 ticks. Wait 100.
4. Each page: its lines counted up to one starting 0x0C (next page) or 0x07 (the last),
   a line `m` being an empty one; the first line at y = (400 - lines * 17) / 2, 17 lines
   apart, each centred: x = (80 - length) / 2 * 8, colour 8 on nothing (0x105F:0xD1). Wait
   the page's time * 100 ticks, ended early by a key or click (0xCF04), then the picture
   again over the text, the same dissolve without the palette.
5. Back to the picture's palette (0xD1E7): 16 steps, l = 1..16, each component
   dim + (pic - dim) * l / 16, wait 3 ticks. (Colour 8 goes from white down: the program's
   signed product and unsigned shift put the stray bits outside the 4-bit fields, so it
   rounds down like the others.)
6. Wait 500. Fade to white (0xCF0:0x9F, level 15 down to 0), 16 steps of a wait of 10
   (0xCF04). Wait 100. Screen cleared (white). The main loop then blacks the palette.

The text drawer (0x11F5:0x123) reads each 8 pixels before writing them (VGA write mode 2),
which is what leaves the latches holding the last character's bottom row.

Checked against DOSBox-X (26 November 2026): every screen in the
capture (the picture, the dimming, all eleven pages, the brightening, the fade to white,
the white, and the black) has an identical one in Shimai Engine, pixel for pixel; the two
caught in the middle of a page's dissolve show exactly the predicted latches (the 8 pixels
under the last character's bottom row). Times agree within the capture's half second
(page 0 to the fade to white: 160.1 s, DOS 160.5 +- 0.5).

### Continue game: the load menu and the save files

The load menu (DS:0x7E6): LOAD 1 .. LOAD 5, values 1-5, drawn in the title's form but moved
to the title menu's place (x, y copied from DS:0x64A / 0x64C over its own 496, 24, which the
in-game menus use). A right click gives -1: back to the title menu (not redrawn).

Loading (0xA24:0x114, slot n): the folder is `getenv("TMP")`, else `getenv("TEMP")`, else
`c:` (DS:0x458), a trailing `\` dropped; the name `%s\SSSDATA%1d.%03d` (DS:0x475) with the
slot and the word `[0x498]`, which nothing in the program changes but a load, so always
`SSSDATAn.000`. If the file can't be opened: -1, and the title menu again. Otherwise it is
read (0xE93:0x711) straight into four blocks, listed by 0xA485, with no header:

| Bytes | Address | What |
|---|---|---|
| 512 | 0x2AB6 | the 256 global variables (Shimai Engine's `global`; 0x2CB6 is `local`, not saved) |
| 22 | 0x3188 | the game state: +0 a game is going (non-zero), +2 the picture-list entry last shown (opcode 06 sets it before showing), +4, +6 the script's name (`SK_nnn.OVL`, 11 bytes), the rest still to read |
| 2 | 0x498 | the extension number (0) |
| 2 | 0x25A | music off (0: on) |

538 bytes in all. The title then returns 0, so the main loop skips the prologue and runs the
scripts from the saved state (0xC13:0x92D).

The runner (0xC13:0x92D) sets +2 to 0 and runs the script named at +6 (or, with no name,
`EB%03d.ovl` of the word at +0, DS:0xD40) through 0xC2E6: the script loaded, the locals
(0x2CB6) cleared, list entry +2 (so the first) shown, the script run from its start. Then by
what the script returned: 1 sets +0; 5 a new script name; both set +2 = 0, +4 = 1 and run
again; 3 returns; 0x58 clears +0 and returns (the game is over: back to the title); anything
else is the verb/subject menu (0xC655), whose right click opens the system menu (0xC1FE:
SAVE / LOAD / QUIT at 496, 24, DS:0x75C; SAVE 1-5 DS:0x870 written by 0xA24:0x6; LOAD
0xA24:0x114; QUIT asks CONTINUE / QUIT GAME, DS:0xA0E). The state copied to 0x3188 after
every step is what a save holds, so **a load starts the saved script again from its
beginning** with the saved globals.

The hero's name is not in a save: `%nnn` in text is the 16-byte entry nnn of a table in the
program (J_ADV1 DS:0x49A, so `%001` is "Koichi" at 0x4AA; MEI DS:0x45C "Heero"; T_ADV1
DS:0x536 "Shuji", replaced by the name entry), which nothing in 3SIS changes.

In Shimai Engine: the load menu in `sh_front`, the save read in the player (`load_save`),
from `Saves/3SIS/SSSDATAn.000` beside Shimai Engine; the hero's name read from the program
in every game. Checked against DOSBox-X (26 November 2026,
a save made by hand for SK_102 and loaded by the original from
`TMP`): the load menu and the loaded scene are identical, pixel for pixel, but for the
pointer's held-key drift (above); a slot with no save gives the title menu again.

### The in-game menus

When the script waits for a choice, the runner's default case (0xCB0F) runs the verb menu
(0xC655):

- If the game state's +4 is set (a script entered since the last menu), both remembered
  pointer places become (615, 32) and +4 is cleared. They start at (496, 24) (DS:0xD38) and
  last the whole session.
- The verb menu: the script's verbs whose entry word hasn't the top bit set (those turned
  off), in order, each the option string after its ID byte; at (496, 24). The pointer is
  set to the verb menu's remembered place first, and where it is when the menu closes is
  remembered (0xC790).
- A verb: its subjects that are on (0xC7F8, the list ends with 0xFFFF), the same way, with
  their own remembered place. None: the verb alone. A right click goes back to the verbs.
- The pair is looked up in the script's choice records; none matches: the verbs again.
- A right click on the verbs: the system menu (0xC1FE), SAVE / LOAD / QUIT (DS:0x75C).
  SAVE: SAVE 1-5 (DS:0x870), written by 0xA24:0x6, then the verbs again (no restart).
  LOAD: LOAD 1-5 (DS:0x7E6, at its own place, 496, 24): a load starts the saved script;
  a failed one or a right click, the verbs again. QUIT: CONTINUE / QUIT GAME (DS:0xA0E);
  QUIT GAME ends the game (0x58): back to the whole start-up if the state's +0 is 0 (as in
  normal play), out to DOS if an ending has set it. A right click anywhere: the verbs.
  Whenever the game returns to the main loop that way (QUIT GAME, a game over), the main loop
  asks for song 0, a fade out (PMD INT 60h AH=2, speed 0x40), before the start-up or title
  comes again: T_ADV1 0x9BF2, J_ADV1 0x9BEA, MEI 0x99EB. Both players do the same (fixed
  4 December 2026: before, Runaway City's title, which starts no song of its own after a game,
  kept the game's music playing).
- Picture entries (an option string starting below 0x20: 1 or 2, then a tile number, drawn
  from two sheets the script names, 0xABC7) exist in the program; no script in 3SIS or
  Runaway City uses them, so Shimai Engine leaves them out.

All of these menus are in the in-game form ([0x63C] = 1): 16 characters wide whatever the
entries, drawn from `M_DAT` (160x56: the top 24 lines, a row 16, the bottom 16) put
opaque at (x - 16, y - 24), a row piece per entry, the bottom after them (0xF82:0); the
entries bold in colour 0 (black on the card's white); the highlight the row XORed with 15,
as in the title. The screen under the card is saved first and put back after.

The pointer is drawn without clipping at the right edge, so near it the part past column
639 shows at the left of the next line (quirks.md Q13).

In Shimai Engine: `sh_front_choice` (3SIS), the save written by the player in the DOS
layout. Checked against DOSBox-X (26 November 2026): the verb menu, the
system menu, and the scene after saving are identical, pixel for pixel (with `orig_bugs`,
for Q13), and the SAVE 2 file Shimai Engine writes is byte for byte the one the original
wrote at the same point. A pick goes on in the story as in the script.

Still to do here: the arrow keys' drift (above), the system menu's other forms (STATS /
MOVE MODE, DS:0xA98, and Settings / FM / MIDI) if anything reaches them. (Settings can't be
reached, and its MIDI choice does nothing: music.md.)

### The endings

The text loop (0xBAAB, jump table at CS:0x10EF) sends `0F` to 0xD55A and `10` to 0xD585, and
both then return 0x58: the runner clears the game state's first word and returns, and the
main loop (0x9B4D), finding it 0, runs the start-up and title again. There are no credits.

- `0F`, the endings (`SK_737`, `SK_738`, `SK_743`): fade to white (0xCF9F: 16 steps, level 15
  down to 0, c x level / 15 + 15 - level; each set, then a wait of 15 ticks a button ends
  early; set once more), a wait of 300 ticks (0xCF65, no key ends it), the screen cleared.
- `10`, the game over (`GOVER`): fade to black (0xD087: 17 steps, level 16 down to 0,
  c x level / 16, each after a wait of 10 ticks a button ends early), the screen cleared.

`SK_737` has more text after its `0F`, which nothing reaches. Checked against DOSBox-X
(27 November 2026, a save starting `GOVER`, and a copy of it ending in `0F`): both fades and the
wait identical, pixel for pixel, but for the bands (quirks.md Q10), then the start-up.

In Shimai Engine: `sh_front_game_over` (`SH_OVER_WHITE_LONG`, `SH_OVER_BLACK`).

## Season of the Sakura (T_ADV1.EXE)

The program seeds Borland `rand()` with the clock at start-up (`srand(time(NULL))`, code
0x12AC2), so where the petals fall differs from run to run; the dissolves draw from the
same `rand()`. Data segment 0x18760, code 0x1A00; offsets below are in the code image.

### The main loop's start (0x990F)

The globals cleared, song 10 (0x9C58 plays a song only if it isn't the one playing). The
opening runs once a session (`[0x10C]`); then the title.

### The opening (0xE654)

1. Palette black (0x1184:0x7A), screen cleared, song 10.
2. `SP_001` (DS:0x1341, 480x296) into a buffer of its own and shown at column 10, line 32 by
   style 9 (0x145F:0xAA9, pictures.md) with its palette (flags 1).
3. The narration `OVL\OP_01.OVL` (DS:0x1348) read whole; the petals set up with bottom limit
   380 (petals.md). Wait 300 ticks (0xE182, ended early by a click, Enter, or Ctrl: then to
   step 6 without clearing).
4. Each block of the narration: lines 384-479 cleared (0x1072:0x93: x 80-639, colour 0);
   typed (0xE222) from column 10, line 384, a character in colour 8 (plain, 0x143B:0x129)
   then a wait of 10 ticks (0xE182); a line feed (0x0A) back to column 10, 16 lines down, no
   wait. A block ends at 0; wait 800; the next block starts two bytes on (past the two 0s);
   3 ends the text. A click during the typing or the wait: to step 5.
5. Lines 384-479 cleared again.
6. Fade out (0xE3CD): 17 steps, level 16 down to 0, each component `c * level >> 4`, each
   step's wait of 10 ticks (0xE182; a click ends only that wait) before it is set. The
   petals put back (0xF68C), the screen cleared.

The waits (0xE182) end when more than their ticks have gone by, as 3SIS's skippable ones.
The opening's text sits at lines 384-415 of the game screen, so its second line is in the
band under the 640x400 game screen: the DOS program draws on the whole 640x480 display.
Shimai Engine's screen keeps those 40 lines (`SH_SCR_HX`) and the player shows them there.

### The title (0x9940)

1. Palette black, screen cleared, `saku_p` (DS:0x17E, 640x400) drawn at (0, 0) with the
   palette still black. Wait 160 (0xE182).
2. Fade in (0xE3CD): 17 steps, level 0 to 16, a wait of 15 ticks before each.
3. `saku_t` (DS:0x185, 496x72, the name) by style 9 at column 8, line 112, no palette.
4. The petals set up with bottom limit 285 (0x99F1; called three times, only the first sets
   them up), song 10, the menu (DS:0x6DE): START GAME 6, LOAD 1, CHARACTER INTRO 3, QUIT -2,
   box at (256, 296), in the title form (as 3SIS's: outlines 15, 0, 15, colour 0 inside,
   entries in colour 15; in `saku_p`'s palette a black box with pale blue text). The menu
   (0xAC4E) puts the mouse at the box's top-left corner (0x1312:0x257) each time, so the
   first row is lit; no pointer shows. The arrow keys as 3SIS's (0xA956).
5. On a choice the petals are put back (0xF68C), then by the jump table (0x9A61): 6 ends the
   title (the game starts); 1 the load menu (DS:0x87C, at the title menu's place); 3 returns
   -2 (CHARACTER INTRO: the main loop runs `cdata.000`'s menu, 0xE80C, then the title
   again); -2 exits to DOS; anything else (a right click) the menu again with new petals
   (0x9A1A).

Checked against DOSBox-X (26 November 2026, a 200 s capture with no keys; the run's
seed, 696, found from the petals in one frame): every one of the 396 frames, the opening, its
second text line under the game screen, the fade, the title, its fade, the name's dissolve,
and the menu with the petals over it, is identical in Shimai Engine, pixel for pixel, but for
the 49 that DOSBox-X caught in the middle of a petal step (each pixel of those is the frame
before or after it). Times agree within 0.04 s through the opening; the title comes 0.35 s
later on DOS, the time the program takes to decode `saku_p`, which Shimai Engine doesn't
spend.

In Shimai Engine: `sh_front` (`ST_SAK_*`, `ST_OP_*`), the petals drawn by `sh_front` from
`sh_petals`.

There is no name entry: nothing in T_ADV1 writes the name table, so `%001` is always "Shuji"
(DS:0x546), and a save doesn't hold it.

### Saves and the load menu

The main loop (0x9AF6) and the script runner (0xDBFA) are J_ADV1's, with the game state at
DS:0x3494. A save (0x9D08, read by 0x9E16; the block list set up at 0x9F47) is 538 bytes,
with no header:

| Bytes | Address | What |
|---|---|---|
| 512 | 0x2D62 | the 256 globals |
| 22 | 0x3494 | the game state (as 3SIS's: +0 a game is going, +6 the script's name) |
| 2 | 0x534 | the extension number: nothing sets it, so it is always 0 |
| 2 | 0x242 | music off |

The file is `%s\SAKDATA%1d.%03d` (DS:0x511): the slot, then the extension number, so
`SAKDATA1.000`..`5`. As 3SIS's, a load starts the saved script again from its beginning with
the saved globals. The title's LOAD (DS:0x87C, at the title menu's place) loads, or offers
the title menu again if the slot is empty.

All `.000` files are kept where the saves are: the program's path builder (0x115C1) puts
`.gra` files in `gra\`, `.ovl` in `ovl\`, and `.000` in `TMP`, else `TEMP`, else `C:\`.

### The in-game menus

When the script waits for a choice, the runner's default case runs the verb menu (0xD7F2),
J_ADV1's in all but its form:

- The remembered pointers start at (496, 24) (DS:0x1224, 0x1228), become (615, 32) after a
  new script, and are kept when a menu closes.
- A right click on the verbs returns -1, and the runner opens the system menu (0xD3F1):
  SAVE / LOAD / QUIT (DS:0x7F2). SAVE: SAVE 1-5 (DS:0x906), then the verbs again. LOAD: LOAD
  1-5 (DS:0x87C), a load starts the saved script; cancelled or an empty slot, the verbs again.
  QUIT: CONTINUE / QUIT (DS:0xAA4); QUIT ends the game (0x58).
- **The form** (draw 0x9FE8, run 0xA2F9, put back 0xA13E): the menus are drawn in the text
  box, whatever place their description gives. The box is cleared (0xC93B: if it is closed, it
  opens, keeping what is under it), and the entries are put four to a row in cells of 128 x 16
  from (64, 328), plain colour 15 (0x12B85). No pointer shows. The cell under the mouse is lit
  by XORing it with 15, an empty cell after the last entry as well. A click on an empty cell
  gives -1, as a right click does. The mouse is held to the rows used: the whole width, or
  only the cells used when they fit on one row. If it is outside them when the menu opens,
  it goes to their top-left corner (0xA3C9). In DOSBox-X the limits alone don't move it.
- The arrow keys (0xA15E) move by cells: left and right along the row, wrapping to the row
  before or after; up from the top row goes to the last entry; down from the last row goes to
  the first row; a cell past the entries goes to the first. The mouse is then put at the
  cell's right end - 8, its middle line.
- Putting the menu back clears the box again, which leaves it open.

Checked against DOSBox-X (26 November 2026): the first verb menu, the arrow keys, the system menu
with the pointer kept from the verbs, CONTINUE / QUIT, and SAVE 1-5 are identical, pixel for
pixel, on the whole screen. The scene's animation goes on under the menus. The
`SAKDATA1.000` that Shimai Engine wrote at CS101's first menu is byte for byte the one the
original wrote at the same point.

### CHARACTER INTRO (0xE80C)

1. `cdata.000` (100 bytes) is read; made at start-up, all 0, if missing (0x9592). The key
   icon becomes `push2` until the end.
2. The character pages, menus 9-12 (DS:0x6DE + n x 0x8A), in the title form at (256, 296),
   the mouse at the box's corner. Their values are 1-14 for the characters, and -2 for NEXT
   PAGE / FIRST PAGE, which goes to the next page (12 wraps to 9). A right click leaves, back
   to the title.
3. A character n: fade out (0xE3CD, 10 ticks a step), the picture `OPnn` (640 x 400; the
   table at DS:0x125C + 4n holds the picture and the scene's script) drawn, fade in. If byte
   50 + n of `cdata.000` is '3', the stamp `hanko` is drawn over it (colour 8 see-through).
   Then a key wait with the icon at the box's corner (0xC6BC).
4. If stamped: LOOK BACK / DON'T LOOK BACK (DS:0x768). LOOK BACK returns n, and the main loop
   plays that scene's script (`CSC03_A`.., 0x9B73); the scene goes on to her good ending, which
   ends the game and goes back to the title. Otherwise, or not stamped, the page's menu again
   over the picture.

The scripts' `0F n` (good ending n, 0xCDF1) writes '3' at byte 50 + n (0xF713), plays the
ending (below) and ends the game. The `CDATA.000` in each game's folder is never read: it
holds a leftover list of file names, and the program reads its own from where the saves
are. Filmed in DOSBox-X (26 November 2026): MIO SUZUKI's picture, no stamp (nothing reached yet),
the key wait, then the page again.

In Shimai Engine: `sh_front_choice` in form 2, and `sh_front_intro`. The player keeps
`SAKDATAn.000` and `CDATA.000` in `Saves/Sakura/`.

### The good endings (`0F n`, 0xF713)

After the mark in `cdata.000` (the 100 bytes read again, byte 50 + n set to '3', written):

1. The text box closed (0xCA48); fade out (0xE3CD, 10 ticks a step); the screen cleared.
2. Her picture, `AE_19x` from the table at DS:0x1396 + 4n (464 x 400), at column 11, line 0,
   by style 9 with its palette (0x145F:0xAA9, as the opening's `SP_001`).
3. The epilogue, `OVL\ENDINGn.OVL` (the table's second word), read whole and run by the text
   loop (0xCC05) with the box set to (64, 328, 512, 64) and [0x52C], [0x52E] set: the box
   opens with an outline in colour 8 one pixel outside it and its inside cleared (0xC84E),
   the text is colour 0x18 over a 0x10 shadow (0xCB58), and the key wait ([0x11D0] = 500)
   shows no icon and ends after 500 ticks or on a button (0xC71D). The files are plain text:
   01 ends a page, 0A a line, `%001` the hero, 00 the text (with its own wait). The box is
   then closed (what was under it put back).
4. A wait of 400 ticks (0x12AB:0x32C, no key ends it); then the display start moves down a
   line at a time (0x107E:0x258, the CRT controller's start address), 29 lines, 5 ticks
   apart: the whole display slides up, bringing up the 80 lines under the game screen.
5. The petals (bottom limit 390, 0xF946) and the credits: 5440 steps (0x1540), each a wait
   of 5 ticks (0xE182: ends when more than 5 have gone by, so 6; a button ends it early, its
   value unused); every 16 steps the next row of the table at DS:0x13BA (a type byte, a near
   pointer to a string). Type 2, a heading: lines 400-479 cleared (0x145F:0xE99 with 2: a
   fill), the string drawn centred (x = 320 - 4 x its length) on line 400. Type 1, a name:
   lines 425-442 cleared, the string drawn centred on line 425. The strings are drawn into a
   buffer (0x12AB:0x1B8) in colour 0xF8, each glyph line ORed with itself a pixel to the
   right (the bit pushed out of the byte lost) and at the exact x, unlike the text box's
   text; then copied to the screen a plane at a time. Type 0 is nothing: among those are the
   rows naming `ED_002`-`ED_016`, pictures the program never shows (Sakura has none). The
   table's 279 rows run out before the 340 the steps reach; the rest are 0.
6. Lines 400-479 cleared; fade out (0xE3CD, 10 ticks); the petals put back; cleared; the
   display start back to 0; the music stopped (0x9C1:0x1D).
7. The TIARE logo (0xEAA0, only called here). Skipped if a button is down. `TIARE_S`
   (640 x 400) drawn and its palette set (0x1184:0x7A, 17 steps with no pause); the star
   `TIARE_P` (48 x 32, colour 8 see-through) flies in, i from 179 down by 2 to -1, to
   (384 + i x i / 147, 180 - i): each step it is taken off where it was (the 7 bytes from its
   column put back from the logo) and drawn at its exact x, into the screen and another
   screen object in turn (0x12AB:0x2EB), so the screen gets steps 1, 3 .. 91 and the star
   lands at (384, 181). The steps have no wait (about 0.3 s in DOSBox-X); a key or a button
   ends the logo there. Then sound effect 3 (0x9C1:0xEE), a `delay(4000)` (0x7704; Shimai Engine holds the 4 s, quirks.md
   Q16) and the palette faded out (0x1184:0x7A -1, no pause).
8. The game is over (0x58): the title again (not the opening).

Checked against DOSBox-X (27 November 2026, Shoko's ending, `CSE_D_4` with its first command
changed to song 33 and `0F 4` in a copy, so the load starts it): the fade, the epilogue's
pages, the box closing, and each step of the slide are identical, pixel for pixel, to the
whole 640 x 480 display; every credit row's two lines are identical (the petals differ: the
program seeds `rand()` from the clock); the landed star is identical. The pages come every
500 ticks (4.9 s) on both; the credit rows came 0.94 to 1.07 s apart in DOSBox-X, whose
speed varies, where 6 ticks a step gives 0.9375. `CDATA.000` got byte 54 set.

The bad endings (`10`, 0xCE0C, 0xE7EE): fade to white (0xE2E5: 16 steps, level 15 down to
0, each component c x level / 15 + 15 - level; each step set, then a wait of 10 ticks a
button ends early; set once more), the screen cleared (white, the palette left so), and the
game is over: the title again. Checked against DOSBox-X (27 November 2026, the same copy with `10`
first): identical, pixel for pixel, but for the bands (quirks.md Q10), through the title.

In Shimai Engine: `sh_front_ending` (steps 1-8; the player marks `CDATA.000` and gives it
the epilogue) and `sh_front_game_over(SH_OVER_WHITE)`.

## Runaway City (MEI.EXE)

Data segment at 0x178F0 in the file, code at 0x1600; offsets below are in the code image.
MEI.EXE is built like J_ADV1: the same menu, the same title actions, and the same main loop,
but no prologue, and a slideshow before its title.

### The main loop and the title (0x97A1)

The main loop (0x992E) is J_ADV1's: with no game going it puts `OP_01.OVL` (DS:0x17E) as the
script to start and runs the title; New Game (6) returns -1 and the scripts start (there is
no prologue); after the title the animations are freed (0xC86:0x32B). The title:

1. The globals cleared, the palette black (0xF87:0x16F), the screen cleared (0xE80:0x7F).
2. The slideshow, once a session (`[0x10C]`). It returns 1 if a key or click cut it short;
   then the palette is blacked and the screen cleared again.
3. `OP_013` (the 13th name in the slideshow's table, DS:0xE1E; 640x400) decoded straight
   onto the screen at (0, 0) without its palette (0x901D with the screen's descriptor,
   DS:0xA7D4); its animations started (0xC86:0x8, `OP_013A0`: five 376x76 frames over the
   name "逃走都市", 12 ticks each, in a loop), opaque (`[0xDA8]` = 0; the scenes' are
   see-through).
4. If the slideshow ran to its end: a wait of 500 ticks from before the picture was loaded
   (0x10BC:0x320, keys don't end it). This wait does no idle work, so the animation doesn't
   step during it.
5. Fade from white to `OP_013`'s palette (0xCC53, as J_ADV1's 0xCF0:0x9F): 16 steps, level
   0..15, each component `c * level / 15 + (15 - level)`, each step followed by a wait of 10
   ticks that a key or click ends early (it ends when *more* than 10 have gone by: 11). The
   animation steps during these waits and the menu.
6. The menu (DS:0x60A): New Game 6, Continue 1, Game end -2, box at (256, 296), in the title
   form; the mouse is put at the box's top-left corner each time the menu is offered (0x9871),
   so the first row is lit and the pointer (MS_CUR) shows there. The values go through a jump
   table like J_ADV1's (code 0x991D): -2 exits, 1 the load menu (DS:0x7A8, LOAD 1-5, moved to
   the title menu's place; a right click or a failed load: the title menu again), 6 starts
   the game, anything else the menu again. Value 2 would open the Settings / FM / MIDI menu
   (0x96F6, DS:0x946); no entry has it.

The title's "cut short" flag (`[bp-2]`) is only set by the slideshow: when the title runs again
in the same session (after a game is over), it holds whatever the stack held. That slot is
written by the main loop's calls in between (the runner's far call puts the main loop's code
segment there), so it is never 0: the title comes as after a cut-short slideshow, the screen
black and cleared, the picture, and the fade from white at once, with no 500-tick wait.
Filmed in DOSBox-X (27 November 2026) after a full slideshow and a game over (0.2 s of white, then
the fade), and after the ending; Shimai Engine does the same (quirks.md Q15).

### The slideshow (0xCD38)

1. Song 21 (`MT_21`, the opening theme).
2. "JAST" (DS:0x142E) at x = (80 - 4) / 2 * 8 = 304, y = 192, bold colour 15 (0x10BC:0xC9),
   with the palette still black. Wait 500 ticks.
3. A palette that is all black but colour 15, white (a picture descriptor zeroed but for
   colour 15; 0xF87:0x75 steps 17 levels with no pauses, so at once): "JAST" appears.
   Wait 500.
4. The palette black again (0xF87:0x75 down). Wait 100.
5. The slides `OP_001`-`OP_010` (names at DS:0xE06), each 320x200: loaded, then a wait of
   its time from the moment the last slide's show started (so the dissolve and the loading
   count), then shown at column 20, line 100 (a 40-column, 200-line buffer centred) by
   0x126F:0x932 with flags 3. Then `OP_011` the same with flags 1, then `OP_012` (640x400)
   with flags 3 at (0, 0).
6. A wait of 850 from `OP_012`'s show, then a fade to white (0xCC53 the other way: 16 steps,
   level 15..0, waits of 10 that a key ends early without cutting the slideshow).

The times (DS:0xDCE, words, in ticks) are 100 for `OP_001`, 680 for each of `OP_002`-`OP_010`,
600 for `OP_011`, 680 for `OP_012`, then 850. A second row (100, 680..., 600, 600, 800) is used
when `[0x234]` is set, the MIDI setting, which the DOS program never sets (music.md).

Every wait of steps 2-6 but the fade's is 0xCBC4: it ends when more than its ticks have gone
by (counted from a time taken before), early on a button, Enter / Z / Esc / X, or while Ctrl
is held; then the slideshow is cut short and the title shown at once.

0x126F:0x932 (picture, column, line, width in columns, lines, flags), the same routine as
J_ADV1's 0x1218:0x92E but with eight line masks, not four:

- flags 2: the place blacked out in 8 passes through eight line masks (line mod 8), each
  gaining a random bit a pass (Borland `rand() * 8 / 32768` into the bits 1, 2, 4, ... 0x80 at
  DS:0x214E, until the bit is new), each line filled with colour 0 through its mask
  (0xE80:0x99, VGA write mode 2, reading each byte first);
- flags 1: the picture's palette set (0xF87:0x111);
- then the picture in 8 passes the same way, each line copied (0x1035:0xA) in write mode 0
  without reading the screen, so the pixels a mask leaves out get the VGA latches
  (quirks.md Q12), as in 3SIS's prologue.

Checked against DOSBox-X (26 November 2026, a 110 s capture with no keys, and one with Enter
pressed during `OP_004`): of the 217 frames of the first, 214 are identical in Shimai Engine,
pixel for pixel: "JAST", every slide, the fade to white, the title fading in with its
animation, and the menu with its pointer and highlight. The other three are one DOS caught
before its screen was first cleared and two caught in the middle of a slide's black-out. The
times agree within the capture's half second, but for the dissolves' own length (CPU-bound:
since 28 November 2026 timed as in DOSBox-X at its 486DX2-66 preset: pictures.md, "Timing").
Cut short, the title and its fade match too, the animation's steps at the same ticks; DOS
spends 0.4 s decoding `OP_013` and its animation strip before the fade starts, which Shimai
Engine doesn't (on the slideshow's own path that time falls inside the 500-tick wait).

In Shimai Engine: `sh_front` (`ST_RUN_*`, `ST_SS_*`) with the dissolve as the compositor's
style 14 (`sh_comp_dissolve_src`).

### The ending (0xDA81)

A script's `0F` (only `MT_1120` has it) calls 0xDA81 from the runner (0xB9AE); its `10`, the
game over, goes straight back to the title (0xD05C). The ending can't be cut short.

1. Song 16. A picture buffer of 480x296 (0x7DE4), its palette zeroed; the palette black and
   the screen cleared (all 480 lines).
2. Sixteen snowflakes set up, nothing drawn: flake k at x = 40 + 30k, y = 10 + `rand() * (A *
   30) / 32768`, with a sideways speed A = `rand() * 5 / 32768` + 2 and a fall B = `rand() * 8
   / 32768` + 1 (Borland `rand()`, the order as written). Each keeps the 2 bytes by 8 lines
   under it. The screen cleared again; colour 14 black (0xEBA:0x199).
3. The credits table (DS:0x148E): 340 rows of a type byte and a near pointer. Each row starts
   at a tick and does its work; then it waits until 25 ticks from its start have gone by
   (none if the work took longer), the snow stepping meanwhile:
   - **0**: nothing (most rows).
   - **2, a picture** (`ED_002`-`ED_014`): the old one out (0xD6BA), the new one loaded into
     the buffer (0x901:0xD), then in (0xD8E6), at column 10, line 52.
   - **3, a heading**: colour 14 faded out (0xD372, -1, 7 ticks), lines 370-400 cleared
     (0xE80:0x99), the heading drawn on line 370 (0xD335: 0x10BC:0xC9, colour 0xFE: bold, colour
     14, at x = 320 - 4 x its length in bytes, to the byte), colour 14 faded in (+1, 5 ticks).
   - **1, a name**: drawn into a 640x18 strip (0x10BC:0x1AC: colour 14, bold to the right at
     the exact x, 320 - 4 x its length), then wiped in at line 400, in the band under the game
     screen, by 0x126F:0xCFA with flags 2: each of the 18 lines gains 1-4 bytes a step
     (`rand() * 4 / 32768` + 1), black first until every line is black, then the strip's the
     same way; a tick a step, with no snow. The routine first fills a table of 400 such
     numbers it never uses.
4. After the last row the picture goes out; the screen black and cleared, the music stopped,
   and the TIARE logo (0xD15F, the same as Sakura's 0xEAA0, with `TIARE_S` and `TIARE_P`; its
   `delay(4000)` lasts about half a second on DOS, quirks.md Q16). Then the title (0x58).

The rows: `ED_002` (0), DIRECTOR (6, in full-width letters, quirks.md Q18), PROFESSOR
COMPRESSION (10), `ED_003` (20), ... `ED_014` (307), PLANNING (308), JAST (312). Headings and
names are both colour 14, so a heading's fade takes the name under it with it.

**The heading fade (0xD372)**: 16 steps setting colour 14 to grey level x 0x111 (15 to 0, or 0
to 15), each followed by a wait with the snow. The waits are timed from the fade's start, so
only the first step waits and the other 15 follow at once (quirks.md Q20).

**The picture changes**, 16 passes each, CPU-bound (about a tick a pass, by the roll's length
in DOSBox-X):

- **Out (0xD6BA, flags 3)**: pass p sets colours 0-13 to the buffer's palette x (15 - p) / 16
  and 14-15 to white; each of 16 line masks (line mod 16) gains a word from the table at
  DS:0x144E (the bits 1..0x8000) that it hasn't got, picked by `rand() * 16 / 32768`, again
  until a new one; every line is written black through its mask's low byte, the VGA bit
  mask (0x1035:0xA, write mode 0 without reading, so the pixels left out get the latches,
  quirks.md Q12); one snow step. Then the snow's flag is set to 2 and the snow runs once.
- **In (0xD8E6, flags 3)**: the same with the table at DS:0x146E, the palette at (p + 1) / 16,
  and the picture's lines. Then the flag is set to 1 (no snow step).

The masks' high bytes are never used, so a line may gain nothing in a pass.

**The snow (0xD3E4)**, the idle work: with the flag at 0, it steps once 12 ticks have gone by
since the last: the flakes taken off, the last first, by putting back what each kept; then
each in turn moves (x by A / 2 - `rand() * A / 32768`; past 640 to 0, below 0 to 640; y by B;
past 368 to 0 with a new B of `rand() * 8 / 32768` + 2), keeps the 16x8 under its new place
(0xFFE:0xA) and is drawn (0xDEC0): colour 15 through write mode 2, at the exact x, small (2
lines, `00011000`) while B > 2, big (4 lines, a diamond) when B <= 2 (DS:0x1BEE). Video memory
runs on from a line's end, so a flake at x 640 shows at the left edge a line lower. With the
flag at 1 or 2 it clears lines 0-369 instead of taking the flakes off, puts the whole picture
back (1) or zeroes flake 15's kept block (2, which changes nothing: it is kept again before
being put back), and the flakes move at once.

The first picture's loader closes the script's text box, still open, putting back what was
under it (quirks.md Q19).

Checked against DOSBox-X (27 November 2026, a 2-frames-a-second capture of the whole ending, with
`orig_bugs`): every frame not caught in a picture change or the star's flight matches, pixel
for pixel on the whole 640x480 display, but for the snowflakes, which fall differently (the
random numbers aren't the same): the pictures, every heading and name (each heading appearing
and going in one step, Q20), the text box's leftover (Q19), the missing DIRECTOR (Q18), and the
landed star. The ending lasts 94.4 s to the logo, against 94.5 s on DOS. After it, DOS's title
didn't wait on white (quirks.md Q15).

In Shimai Engine: `sh_front_credits` (`ST_RE_*`), then the logo states shared with Sakura.

### Saves and the in-game menus

These are J_ADV1's, with the data moved:

- **Saves:** `%s\RUNDATA%1d.%03d` (DS:0x437), 538 bytes. The blocks are set up at 0xA27x:
  the globals (0x2D5C, 512 bytes), the game state (0x342E, 22), the extension number (0x45A, 2)
  and music off (0x234, 2). Continue's LOAD 1-5 (DS:0x7A8) loads, or shows the title menu
  again for an empty slot.
- **Menus:** the verb menu (0xC331), with the remembered pointers at DS:0xD8E-0xD94 (496, 24;
  (615, 32) after a new script). The system menu (0xBEB5): SAVE / LOAD / END (DS:0x71E), SAVE
  1-5 (DS:0x832), LOAD 1-5 (DS:0x7A8), and CONTINUE / QUIT (DS:0x9D0) for END.
- **The card** (draw 0xA313, in-game form `[0x5FE]`) differs from 3SIS's:
  - `M_DAT` is 160 x 48: a top of 16 lines, a row of 16, and a bottom of 16, put at
    (x - 16, y - 16).
  - The entries are plain colour 15 (`0x10BC:0xC9` with 0x0F), white on the dark card, not
    3SIS's bold colour 0.

Checked against DOSBox-X (27 November 2026): the first verb menu, a verb's subject menu, and the
system menu are identical, pixel for pixel, on the whole screen (with `orig_bugs` for the
pointer's wrap at the right edge, Q13, which is in Runaway City too).

In Shimai Engine: `sh_front_choice` in form 1 with MEI's card; saves in `Saves/Runaway/`.

## Shimai Engine's own screen: the desktop games list

Not part of any game: the desktop player's first screen when it isn't given a game
(`src/host/sdl/shimai_list.c`; how to use it is in `MANUAL.md`). It is drawn as a PC-98
intro of the day: 640x400 in the 640x480 display, 16 colours, ordered (Bayer 4x4) dither.
Eleven colours are chosen once a scan by median cut from the parts that never change (sky,
skyline, strip, heading, panel), so the background stays the same whichever game is chosen;
the other five are fixed (black, violet, pink, gold, white). The heading's letters are the
games' font at 3 x 3, each as wide as its own strokes with the same gap between every two,
and 姉妹 ("sisters") drawn by hand. Its text is `JAST.FNT`, which ships with Shimai Engine
(`third_party/jast/`), with 0x5C drawn as a backslash for paths.

Each game adds its own pieces, only from the folders installed, drawn in their own pictures'
colours over the dither:

| Game | Art in the diamond | Logo |
|---|---|---|
| Sakura | `SAKU_P` (300, 0, 232 x 232): the girls of the title | `SAKU_T`: its six lettered tiles only |
| 3SIS | `SE_003` (0, 0, 180 x 180), smoothed to 232: Emi, the second scene | `SANSI`'s lettering (80, 95, 510 x 207), the gold corners left out |
| Runaway City | `OP_011` (44, 0, 232 x 200): the city, sketched | `OP_013`'s logo inside its red outline, animated with `OP_013A0`'s frames by the program's own record |

Runaway City's `OP_012` also gives the night skyline behind everything (rows 40-249, darkened
and tinted). It is baked into the program (`src/host/sdl/skyline.h`, made by
`tools/bake_skyline.py` with the player's own decoder), so it shows whether or not Runaway
City is installed (the developer's call, 4 December 2026). Logos are shrunk by averaging, each pixel then put back to one of the colours
the logo itself uses.

`SAKU_T` (496 x 72) is cut from the title with the picture between and around its tiles,
which lines up with `SAKU_P` on the title (column 8, line 112, above). The list finds the
tiles by their borders (runs of one colour, as long as the picture is high, on its top and
bottom rows: six tiles of 72, every 83 pixels), shrinks each one's inside on its own and draws
its 1-pixel border round it at full sharpness (shrinking the whole tile lost the right and
bottom sides, 4 December 2026), and places them as
on the title: 44-pixel tiles every 51 pixels, the tile-to-gap proportion kept on a
whole-pixel stride.
