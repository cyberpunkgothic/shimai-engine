# Season of the Sakura: the falling petals

The opening and the title have cherry petals drifting across the whole screen, over the
picture and the black border. It is code in T_ADV1.EXE, not script: set-up at code 0xF461
(called with a bottom limit: 380 for the opening at 0xE700, 285 for the title from 0x99F4), the step at
0xEC7D (called from the program's idle loop), the end at 0xF68C. Read from the disassembly
(capstone, 26 November 2026); timing measured in DOSBox-X.

## Pieces

- `SAKURA.GRA`: 320x16, twenty 16x16 frames side by side; white (colour 15) is see-through.
  Frames 0-15 are a petal tumbling; 16-19 a thin edge-on petal.
- The game timer runs at 102.4 Hz, always: the real-time clock's periodic interrupt (INT 70h,
  1024 Hz) counts one tick every tenth interrupt (handler T_ADV1 0x13028; 3SIS 0x10B64, Runaway
  City 0x11122 do the same). It does not follow the music: the PIT rates in the DOSBox-X log
  (61.9 Hz at rest, 105.1 in the opening...) are the music driver's own. (Corrected
  26 November 2026; this note first said the game ran at the music's rate.)
- `r(n)` = `rand() * n / 32768` in 32-bit signed arithmetic (Borland `rand`, 0..32767),
  so 0..n-1 for positive n, and towards zero for negative n.

## Twelve petals, each

```
vx, vy        horizontal and vertical step
x, y          position (pixels; drawn at column x/8, so x moves in 8-pixel steps)
f             byte: bits 0-3 tumbling frame, bit 4 = edge-on, bits 5-7 carry junk
```

Set-up, for each petal:
```
vx = r(10) + 5;   vy = r(3) + 4
x  = r(400) + 50; y = r(450 - x)
f  = r(16) + (r(10) == 0 ? 16 : 0)
```

Step, when more than 10 ticks have passed since the last (about 9.5 steps a second), for each
petal in turn (all the random draws in this order):
```
if r(vx) == 0: vx = -vx                   (r of the current vx; may be negative)
x += vx + r(5)
y += vy
c = (r(vy) == 0);  f += c * (r(3) - 1)    (both draws are made whatever c is)
f += (r(vx) == 0) * 16
if x > 624: x -= 616
if x < 8:   x += 640
a = r(2); b = r(2); f += (a * b) * 8
if y > limit - 16:                        (limit: 380 in the opening)
    vx = r(13) + 4; vy = r(6) + 4
    y = r(640 - x) / 2                    (x is kept)
    f = r(16) + (r(10) == 0 ? 16 : 0)
```
Then every petal is taken off at its old place, and drawn again at (x/8 columns, y) with frame
`(f & 0x10) ? (f & 0x13) : (f & 0x0F)`. f is a byte, so additions wrap at 256.

## On the screen

Each petal keeps the 16x16 block of screen under its place (2 bytes by 16 lines, at column
x/8). The set-up (0xF461) only keeps the blocks under the first places; nothing is drawn
until the first step. A step (0xEC7D) puts back all twelve blocks at the old places (petal
0 first), keeps the blocks under all the new places, then draws all twelve (0xFC5:0xDA,
colour 15 see-through). The end (0xF68C) puts the blocks back. The set-up does nothing while
petals are falling (`[0x7E5E]`) but the limit. Blocks are addressed straight through video
memory: a petal at column 80 (x 640-647, for one step after it wraps left) shows at the left
edge a line lower. Petals restart above line `limit - 16`, so with the opening's 380 they
never reach its text at line 384.

The step runs in the program's idle work (0xDF2A), called by the waits (0xE182) and the
menus, once more than 10 ticks have gone by since the last step; the first step after a
set-up comes at once if the last step was long ago.

Checked against DOSBox-X (26 November 2026): with the run's seed, every petal of the opening and
the title is in place, pixel for pixel (frontend.md, "Season of the Sakura").

Coordinates are on the 640x400 game screen; on DOS that sits 40 lines down a 640x480
display (the opening's picture at (80, 32) of it, (80, 72) on the display; the scene window
during play is at (80, 16), see pictures.md).
