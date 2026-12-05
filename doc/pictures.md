# Season of the Sakura: how pictures reach the screen (v3, command 13)

Read from T_ADV1.EXE with capstone (26 November 2026). Addresses are code-file offsets (file - 0x1A00);
data addresses are DGROUP offsets. This replaces the guesswork in SuperSakura's notes (its
"gob adoption" stash model): the original is two picture buffers and a copy.

## Two buffers

Both are 480x296, four bit-planes, with a 16-colour palette each.

| | buffer object | planes | palette | used for |
|---|---|---|---|---|
| A | 0x2C1A | 0x2C4E.. | 0x2C1E | the working picture: what a transition puts on screen |
| B | 0x2C62 | 0x2C96.. | 0x2C66 | the background (what SuperSakura calls the stash) |

The scene window on the 640x400 game screen is at column 10 (x = 80), line 16, 480x296.
The screen's own palette is at 0xAC9A (screen object 0xAC96).

## Command 13 (parser at 0xBF59, opcode case 0xCE54)

`13 0F` copies B into A, planes and palette (0xC19D). `13 10` copies A into B (0xC09A).
Otherwise subcommand bytes up to 00; letters, digits, and `_` collect a file name.

| byte | effect |
|---|---|
| 01 | show; load the name first |
| 02 | show; don't load (bit 3) |
| 03 | target A |
| 04 | target B |
| 05, 06 | show; target A |
| 07 / 08 | take / don't take the picture's palette (bit 0) |
| 09 / 0A | colour 8 see-through / opaque (bit 2) |
| 0B, 0C | nothing |
| 0D xx yy | position x = xx * 8, y = yy |
| 0E ss | transition style ss - 0x32 (default 10, i.e. 0x3C) |

Defaults: target A, no palette, opaque, (0, 0), style 10. Later bytes override earlier ones
(`02 05 ... 04` shows B).

**No show** (0xBE7D): decode the file into the target buffer at (x, y), with colour 8
see-through if asked (the decoder keeps the buffer's pixel wherever the picture has colour 8,
and skips pixels past the buffer's right edge). With 07 the picture's palette becomes the
buffer's palette; without, the buffer keeps its palette.

**Show** (0xB8D0): take a copy of the target buffer's object; with 01 decode the file into the
buffer at (0, 0), opaque, its palette going only into the copy. Then by style:

| style | byte | effect |
|---|---|---|
| 0 | 32 | with 07, set the screen palette from the copy; copy the buffer to the window at once (masked copy 11EF:0002 when 09) |
| 1 | 33 | screen palette effect (1184:007A -1), load into the screen object, effect again (+1), mark a pending transition (0x11B4 = 1) |
| 2 | 34 | mark a pending transition only |
| 3 | 35 | nothing |
| 4-11 | 36-3D | transition routine at 145F:0001, 02D5, 0578, 07A1, 0928, 0AA9, 0CF0, 0E99, given the copy, the window, and the flags |

Original bug, fixed in Shimai Engine (quirks.md Q3): style 0's opaque copy uses x where it means y for the line (scripts
always show at 0, 0, so it never shows).

## A script, as the original runs it (CS102)

```
13 04 07 0A "AB_04_1" 00             B <- background, B takes its palette
13 02 05 07 0A 0E 3C 04 00           show B, sweep (style 10), screen palette from B
13 01 05 07 0A 0E 32 "AE_001" 00     A <- event picture, shown at once with its palette
13 0F                                A <- B
13 03 08 09 0D 0F 00 "CT01W" 00      A <- sprite at x 120, colour 8 see-through, palette kept
13 02 05 07 0A 0E 3C 03 00           show A, sweep
```

## Transitions (segment 0x145F)

Each gets (buffer copy, column, line, width in columns, height in lines, flags). Flags: bit 0
= set the screen palette from the copy first, bit 1 = black out instead (fill with colour 0,
the 14-03 form), bit 2 = colour 8 see-through (masked copy 11EF:0002 instead of 11DD:0006).
Pauses are the library's `delay(ms)` (0:7704; see "Timing" below for what they really take).

Grid styles work in cells 1 column (8 px) wide and h/w lines tall (296/60 = 4), so the
window is 60 x 74 cells. "No pause" means as fast as the copies go, which the display's beam
sets (see "Timing").

- **Style 4 (0x36), 145F:0001**: one cell at a time, no pause. First the left column from the
  bottom row up to row 1; then a spiral from the top-left cell: right, down, left, up (table
  DS:0x2124), legs w-1, rows-1, w-2, rows-2, each leg 2 shorter on the next turn, until all
  four lengths are <= 0. Black-out form: the same path filled with black.
- **Style 5 (0x37), 145F:02D5**: two spirals one after the other, each leg 4 shorter on the
  next turn (every other ring). Spiral 1: left column up from row rows-1 (rows-1 cells, no
  pause), then from (0, 0) legs w-1, rows-1, w-3, rows-3 with delay(1) per cell. Spiral 2:
  column 1 up from row rows-1 (rows-2 cells), then from (1, 1) legs w-3, rows-3, w-5, rows-5,
  delay(1) per cell. No black-out form.
- **Style 6 (0x38), 145F:0578**: a box growing from the centre: for i = 1 .. rows/2, copy the
  rectangle 2i columns by 2i cells (clipped to the window) from (w/2-i, h/2-i*4), no pause.
  Black-out form: rings from the outside in (table DS:0x2144), legs shrinking by 2, no pause.
- **Style 7 (0x39), 145F:07A1**: columns from the centre out: k = w/2 down to 0, copy column k
  and column w-1-k, delay(1). Black-out: columns from both edges in, delay(1).
- **Style 8 (0x3A), 145F:0928**: the same with lines: k = h/2 down to 0, lines k and h-1-k,
  delay(1). Black-out: lines from top and bottom in, delay(1).
- **Style 9 (0x3B), 145F:0AA9**: dissolve in 8 passes. Each line uses mask[line mod 8]; each
  pass adds to each of the 8 masks one new random bit (Borland rand: r(8) until the bit is new)
  and copies every line through the VGA bit mask (bit 7 = the leftmost pixel of each 8).
  No pause. Black-out: the same, filling with black.
- **Style 10 (0x3C), 145F:0CF0**: for i = 0 .. h/2-1: copy buffer line 2i to window line 2i,
  and line h-1-2i to h-1-2i; delay(5). Then copy the whole window (filling the lines between).
  Black-out form: the same two lines per step filled with black, delay(1), no final copy.
- **Style 11 (0x3D), 145F:0E99**: ragged wipe from the left. Each line keeps a position; each
  pass, every line advances r(4)+1 columns (clipped to w) and the new part is copied; then wait
  for the next timer tick. Until every line is full. (400 r(4) draws are made and thrown
  away first.) Black-out: the same filling black from the left.

## Timing

Measured (28 November 2026) in DOSBox-X at its 486DX2-66 preset (`cputype=486`, `cycles=fixed
23880`; the Sakura readme's least CPU, "a 486dx 66"), from its own AVI recording (exact frame
times, 59.94 a second), with scenes started from hand-made saves:

- **Copies follow the beam.** Both copy routines (T_ADV1 0x11DD:6, rectangles, and 0x1224:E,
  a line through a bit mask; the same in J_ADV1 and MEI) read port 3DAh before each line and
  wait until bit 0 is set: the display isn't showing (a line's blanking, or the frame's). Then
  the line's four planes are written. So a copy takes about one display line (31.78 us; 640x480
  at 59.94 Hz, 525 lines) a line, whatever the CPU: `SP_001`'s dissolve (2368 lines) takes 82
  ms at 486DX2-66 and 88 ms at half that speed. In the frame's blanking, lines go back to back,
  so a tall copy is faster than a line a line (style 7's 296-line columns: about 25 us a line).
- **Fills to black don't wait** (0xFE3:0x5D, one line a call): CPU only, a couple of
  microseconds a line; a black-out is over within a frame.
- **The model** (`sh_compose.c`): a beam runs through the 525-line frame; each copied line
  waits for the next point the display isn't showing, then takes 9 us of work, each copy call 23
  us more; a fill takes 3 us a call and 1 us a line (and 25 ns a byte). Fitted to the films:

  | Transition (scene) | DOSBox-X | Shimai Engine | Before (fixed cost per byte) |
  |---|---|---|---|
  | style 4, `T_03` (CS301) | 0.60 s | 0.53 s | 0.15 s |
  | style 6 (CS601) | 0.17-0.18 s | 0.17 s | 0.28 s |
  | style 7, `AE_015` (CS405) | 0.49 s | 0.50 s | 0.05 s |
  | style 8, `T_02` (CS201) | 0.17 s | 0.17 s | 0.18 s |
  | style 9 at a place, `SP_001` (opening) | 82 ms | 83 ms | 213 ms |
  | style 14, Runaway City's slide (320x200) | 4-5 frames | 4 frames | 0.11 s and more |

  What's left (up to about 15%) changes with the song playing: the FM music driver's timer
  interrupt takes CPU time from the copies (each OPL write waits on the chip).
- **`delay(n)` (0:7704 -> 0x79B2)** reads the timer chip's counter (mode 3: `NOT` of the
  count, which falls by 2 a clock) and waits n x 2386 of it (1193 if it finds the timer in mode
  2), counting each wrap of the counter as 65536. PMDIBM sets the timer to the song's tempo
  (mode 3, `36h`: 61.9 Hz at rest, 73.8 Hz for song 4...), so the counter wraps every half of
  that period, and the delay ends at the first wrap if it comes before n ms (quirks.md Q25,
  as Q16). With CDM (the CD release) the timer is the BIOS's and the delay is right. Shimai
  Engine waits the full n ms; with `orig_bugs`, the host gives the FM driver's count and the
  delay ends at the wrap: CS102's style 10 (song 4) then takes 31 frames, 28 in DOSBox-X, 46
  with the full 5 ms.
- Style 11 waits for the game's tick after each pass; the host tells the compositor how long
  that was (`sh_comp_waited`), so the beam moves on with it.

## Palette

Palettes are PC-98 style: 16 words G<<8 | R<<4 | B, 4 bits each; the VGA DAC gets 4x each (so
0..60 of 63). 1184:0116 sets the palette; 1184:007A fades in 17 steps (level/16, up or down)
with no pause; flash (opcode 16 n, 1184:0247): n times all white, delay(10), the palette
back, delay(10).

## Other opcodes

- **14** (0C37:0003): 01 n v.. clear those variables (0x2D62); 02 clear all 256 at 0x2F62;
  03 s = black-out with style s (flags 0x0A); 04 s = the same with flags 2 (unused);
  05/07 clear A, 06/08 clear B: planes 0-2 zeroed, then plane 1 set to 0 (05) or 0xFF
  (06-08), plane 3 untouched (they surely meant plane 3; unused by the scripts).
- **17 n** (0E18:0068): wait n*10 timer ticks; keys don't cut it short; the idle work
  (animations, petals) goes on.
- **18 n** (inline): n times: display start 16 lines down (the screen jumps up 16 pixels), wait
  up to 10 ticks (a key ends the wait), back, wait up to 10 ticks.
- Styles 1 and 2 leave a pending redraw (0x11B4); when it is next checked the frame picture
  `FREFRE` is loaded over the whole screen and its palette set.

## Animations (opcode 15, 0B70:0006; engine segment 0x0DD3)

Eight slots of 180 bytes at 0x779E: the 178-byte record (rebuilt from the GRA comment's top
nibbles) plus an id word at +0xB2. Record: +0 steps, +2 name, +0x26 picture width,
+0x28 picture height, +0x2A x (columns), +0x2C y, +0x2E frame width (columns), +0x30 frame
height, +0x32 frame[32], +0x72 delay[32].

- **15 01 id [0D x y] NAME 00**, **15 02 id NAME [0D x y] 00**: load. A name already in a slot
  reuses that slot (picture kept); otherwise the next slot, with the picture decoded into the
  slot's own buffer. x (columns) + 10 and y + 16 are added to the record's position. The id is
  stored; all frame counters go back to 0 and every slot's clock restarts.
- **15 03 v**: slots with id -v get id v (run again). **15 04**: every id becomes -|id|
  (paused). **15 05**: all slots freed.
- Step (0DD3:01FA, from the idle loop): one slot per call, in turn. For slot s at frame
  index f: when (now - stamp) > delay[f] and id > 0: stamp = now, draw frame[f] straight onto
  the screen at (x, y), colour 8 see-through (once any 15 command has run, i.e. always), then
  f = (f + 1) mod steps. Frame k's source: column (k*h div picture height) * w, line
  k*h mod picture height (frames stack downwards, then wrap to the next column).

# 3SIS and Runaway City (v2: J_ADV1.EXE, MEI.EXE)

Same building blocks, different use. Read from J_ADV1 (show 0x9D73, opcode switch 0xBB5B);
MEI's show routine (0x9B66) is the same logic recompiled. The scene window is at column 10,
line **15** (Sakura: 16).

- One working buffer (J_ADV1 0x281E) plus a second (0x2866) used only for merging; the
  picture is composed **on the screen**: a sprite is a full 480x296 picture whose background
  is colour 8, copied over the window with colour 8 see-through.
- The script's picture list: entries of (style, type, name). Type 0x38: flags 4 (see-through
  copy); 0x4E: no flags (keep palette, opaque); any other type: flags 3 (clear the window to
  black first in style 0, and take the picture's palette). A type below 0x20 also makes that
  number the pending sprite (below).
- **06 n** (show list entry n): reload the frame picture if one is pending (0x438); decode the
  entry into the working buffer at (0, 0); load its animations (replacing all: `<name>A0`,
  `A1`, ... from the program's table, until a picture file is missing); then if a sprite is
  pending, decode it into the second buffer, copy it over the working buffer with colour 8
  see-through, add its animations, and clear the pending number. Then by style:
  - 0: [clear the window if flags 2] [palette if flags 1] copy to the window (see-through if
    flags 4).
  - 1: fade out, decode the picture straight onto the whole screen, fade in, mark the frame
    for reloading.
  - 2: the same, but then also the *next* list entry straight onto the screen.
  - 3: also decode the next entry into the second buffer; palette; plain copy.
  - 4-11: palette (4, 5 always; others per flags 1) then the same transitions as Sakura
    (code identical for 5-11; 4 and 5 have no flags, i.e. opaque).
- **11 02 n**: make list entry n the pending sprite (merged into the next 06). Not "add a
  picture now". 11 01 is a leftover debug dump that ends the program; 11 05 fades out and ends.
- **13 n** (3SIS only): flash. **14 n** (3SIS only): wait n*10 ticks, then clear the text box
  and print from its top again (see text.md).

The text box is drawn straight onto the screen, over whatever the pictures left there; see
`doc/text.md` for how it is saved, cleared, and put back.
