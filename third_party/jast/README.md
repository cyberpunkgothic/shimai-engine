# JAST.FNT

The font of JAST's DOS visual novels: 256 characters of 8x16, one byte a row (4096 bytes),
the PC-98's character set (so 0x5C is a yen sign). The same file ships with Season of the
Sakura, The Three Sisters' Story (1.0 and 1.1) and Runaway City.

The desktop player's games list draws its text with it (putting a western backslash in place
of the yen sign), and a game folder without its own `JAST.FNT` falls back to this copy.

It is JAST's, used with JAST's permission (see "Third-party materials" below).

# logo/

The JAST logo that the PC-98 release of The Three Sisters' Story shows before its title (the
DOS releases replaced it with their "Presented by" screen), from the PC-98 disks (`J_ADV1`):

| File | What it is |
|---|---|
| `KITUNEM2.GRA` | the fox girl and "JAST", 640x400, the letters' dots left black |
| `MARU1.GRA`, `MARU2.GRA`, `MARU3.GRA` | the three balls that land in them (colour 8 clear) |
| `LOGO.O` | its jingle, for NAX 4.06 on the PC-9801-26K's YM2203 |
| `TONES.DTA` | the FM voices NAX loads with it (the same file in all three PC-98 games) |

The desktop player shows it at start-up, before the games list (`src/host/sdl/shimai_logo.c`);
the build copies these files to `Logo\` beside `shimai.exe`.

# Third-party materials

The materials in `third_party/jast/` (`JAST.FNT`, and `logo/`: `KITUNEM2.GRA`, `LOGO.O`, `MARU1.GRA`, `MARU2.GRA`, `MARU3.GRA`, and `TONES.DTA`), `src/palm/app/art/SAKU.ICO` (and the icons made from it: `src/host/macos/Shimai.icns`, and the Palm app's, made by `tools/palm/palm_icon.py`), and `src/host/sdl/skyline.h` (from Runaway City's `OP_012.GRA`) are used in Shimai Engine with JAST’s permission and are excluded from the project’s software license. JAST grants limited, revocable permission to use these materials for the agreed purpose. For permission to reuse or redistribute these materials separately or in a fork, please contact JAST.
