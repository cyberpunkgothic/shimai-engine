# Season of the Sakura: the falling petals

The opening (and one other scene) has cherry petals drifting across the whole screen, over the
picture and the black border. It is code in T_ADV1.EXE, not script: set-up at code 0xF461
(called with a bottom limit: 380 for the opening at 0xE700, 285 from 0x99F4), the step at
0xEC7D (called from the program's idle loop), the end at 0xF68C. Read from the disassembly
(capstone, 2026-11-26); timing measured in DOSBox-X.

## Pieces

- `SAKURA.GRA`: 320x16, twenty 16x16 frames side by side; white (colour 15) is see-through.
  Frames 0-15 are a petal tumbling; 16-19 a thin edge-on petal.
- The timer runs at 105.1 Hz during the opening. It is the music driver's tempo timer: the PIT
  rate changes with each song (DOSBox-X log: Sakura 61.9 Hz at rest, 105.1 in the opening, 73.8
  for a later song; 3SIS 102.0 / 84.6; Runaway City 108.4), so the game's ticks, and with them
  the petals and the blinking, run at the playing song's tempo rate.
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

Coordinates are on the 640x400 game screen; on DOS that sits 40 lines down a 640x480
display (the opening's picture at (80, 32) of it, (80, 72) on the display; the scene window
during play is at (80, 16), see pictures.md).
