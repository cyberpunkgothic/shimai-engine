# The text box

How T_ADV1.EXE (Season of the Sakura), J_ADV1.EXE (3SIS) and MEI.EXE (Runaway City) print
script text. All three do it the same way; addresses are T_ADV1 code-file offsets (code base
0x1A00) unless marked. Checked against DOSBox-X: Shimai Engine's screen matches the original pixel
for pixel (3SIS opening, whole 640x400 screen; Sakura CS101, text and shadow).

## The box

x 64, y 328, 512 x 64 pixels on the 640x400 game screen (display line 368 on the 480-line
DOS display), set at T_ADV1 0xD6F2 (J_ADV1 0x9D90, MEI 0x9B81): 64 columns of 8x16
characters, 4 rows. The key icon sits in the bottom right corner of the fourth row.

Opening the box (0xC84E) saves what is under it, from one column left of it to one right and
one line above to two below (528 x 67 pixels). Clearing it (0xC93B) and closing it (0xCA48)
put that back. In the games themselves the box is plain: nothing else is drawn, the black
area of the frame picture is what shows. (A second style, a colour-8 outline with a
checkerboard black fill and grey text, is used only by the program's own sequences.)

## Characters

`JAST.FNT` (the same 4096 bytes in all three games) is 256 characters of 8x16, one byte a
line, high bit on the left. The glyph routine (0x144D9) draws at a byte-aligned x, so text
always starts on a column. With colour bit 0x10 the character is made bold: each line is
ORed with itself shifted one pixel left (the leftmost bit is lost). Text is drawn twice
(0xCB42): bold colour 0 at (x+1, y+1), which lands one line lower in the same column, then
bold colour 15 at (x, y). Only set bits are written; the rest of the cell is left alone.

## Printing (the program's text loop, 0xCC05; J_ADV1 0xBAAB, MEI 0xB79C)

Bytes from 0x20 up, except `%`, are gathered and printed as one piece when a command byte
(below 0x20) or `%` comes. Printing (0xCA96): if the box is closed it opens; then as many
characters as fit on the line are drawn at once (no typing effect); when the 64th column is
passed the next line starts at column 0, mid-word (the scripts break their lines
themselves). After each piece, once the row reaches 3 (box height / 16 - 1), the program
waits for a key, clears the box, and goes back to the top.

| byte | v3 (Sakura) | v2 (3SIS, Runaway City) |
|---|---|---|
| 01 | wait, clear, top | same |
| 03 | return (the loop ends: no wait, the box stays open) | (unused) |
| 08 | wait | - |
| 09 | nothing | wait, then a new line |
| 0A | new line (column 0, next row; no check for a full box) | same |
| 14 n | - | pause n x 10 ticks, then clear, top |
| 17 n | pause n x 10 ticks | - |
| 19 | nothing (no script uses it) | nothing |
| %nnn | the name, printed with the text after it | same |

At 00 the loop ends: it **always** waits for a key, even if nothing was printed since the
last wait (0xCFFD), and closes the box. Commands handled outside the loop (02-05: jumps,
returns, a new script; 0F, 10: endings) leave it by a jump straight to the function's end
(0xD013), so they don't wait and the box stays open. Checked in DOSBox-X: 3SIS SK_101's
`'Yes?', 01, 04 SK_102` goes on to SK_102's text after one key, with no wait on an empty box.
Empty waits do happen at 00 after a 01, about 0.2% of waits in random play: mostly a chapter
title card (Sakura T_01, T_02) held until a key. Checked in DOSBox-X: Sakura's `CS201` holds
its card `T_02`, the box empty and the key icon going, until a key (quirks.md Q6).

A block starts with the box cleared and printing at the top: a script's main code (0xD07C)
and a choice's code (0xD75B). A call (0B 38 / 0B 39, 0xB5CF / 0xB63E) runs the loop again
printing from the top **without** clearing; its 00 waits and closes the box, and the caller
goes on from where it was.

## The key icon (0xC6BC)

See formats.md. It steps every 5 timer ticks (0xC83F), through the program's sequence
(Sakura and Runaway City 17 steps: 0 ten times, then 1-7; 3SIS 18 steps). The step counter
lives on between waits, and moves before the first frame is drawn.
