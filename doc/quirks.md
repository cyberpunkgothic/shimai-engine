# Quirks and bugs in the original games

Shimai Engine plays the games as the DOS programs did. The rule for what they got wrong:
**genuine bugs and developer oversights are fixed; anything that could be by design is kept**
until further testing settles it. Every one found is listed here with its decision.
**Pending** means it is reproduced as the original does it until a decision is made.

Fixed bugs can be switched back on for comparisons with the originals
(`sh_comp.orig_bugs`; `SH_ORIGINAL_BUGS=1` for `shrender`).

## In the games

| # | Game | What happens | Visible? | Decision |
|---|---|---|---|---|
| Q1 | Sakura | The key-wait icon is incomplete: its picture strip (`PUSH.GRA`) has the lid but not the cushion and splash 3SIS's has, probably lost in JAST's conversion (formats.md, "key-wait icon") | yes, every key wait | **fixed** (2026-11-26): completed with our own drawing (see below) |
| Q2 | all | Before animating the key icon, the program saves the background to restore afterwards, but divides the column by 8 twice, so it saves a block near the box's left edge and pastes it over the icon's place (formats.md) | rarely: the box is normally cleared or redrawn next | **fixed** (2026-11-26): saves the icon's own place |
| Q3 | Sakura | Transition style 0's opaque copy uses x where it means y (pictures.md) | no: scripts always show at 0, 0 | **fixed** (2026-11-26) |
| Q4 | Sakura | Scripts load animations whose pictures were never shipped (`CT02RA0`, `CT03RA0`, `AE_007GA0`...); nothing is shown (formats.md) | no | nothing to fix: the pictures don't exist |
| Q5 | all | The game timer is the music driver's timer, so animation and petal speed change with each song (Sakura: 61.9 Hz at rest, 105.1 Hz in the opening; petals.md) | yes, subtly | kept, to be tested: may be intended pacing |
| Q6 | all | At the end of a block after `01`, the program waits for a key even if the box is empty (about 0.2% of waits, mostly Sakura's chapter title cards T_01, T_02; text.md) | yes | kept, to be tested: looks intended for the title cards |
| Q7 | Runaway City | In `MT_0101`, choosing IGNORE LECTURE resets the flags (v103, v16) needed to leave, so the scene repeats | yes | **keep: by design** (2026-11-26). The conversation that follows shows the father knows he's being ignored, and the player is left no choice but to listen |
| Q8 | 3SIS | `SK_306` asks for a misspelt script name, `SK_303.OVL",0` (a stray `",0` from JAST's script source), which only works because DOS cuts names to 8.3 (formats.md) | no | **fixed** (2026-11-26): a name now ends at the first character no file name has. SK_303 is the right destination |
| Q9 | 3SIS, Runaway City | Script command `11 01` is a leftover debug dump that ends the program (pictures.md) | never: no script uses it (all 693 scripts checked) | nothing to fix |

## Only in the DOS programs

| # | Game | What happens | Decision |
|---|---|---|---|
| D1 | 3SIS | `J_ADV1.EXE` quits silently at start-up unless the empty file `PAIN.DAT` exists (files.md) | not needed |
| D2 | Runaway City | `MEI.EXE` only looks beside itself, so its files can't be put in `GRA\` and `OVL\` (formats.md) | not needed |
| D3 | Sakura, Runaway City | Freezes fixed by the BaSFTech fan patch (Jastpatch 1.1, 2001): the game could hang during a sliding transition (black or a picture sliding in from the side), on a delay in Sakura, and at Runaway City's start-up, "on some machines". The slide (style 11) waits in a loop for the timer counter to change between steps (T_ADV1 0x155B2, wait at 0x12DDC), so it hangs for good if that counter stops. This is not a different look: patched or not, the slide is the same | **not affected**: Shimai Engine's timer always runs, so it plays the slide as a working original did |
| D4 | all | Saves go to the folder named by `TMP`, else `TEMP`, else `C:\` (T_ADV1 0x9D08). With neither set, and the game folder mounted as drive C: (as in DOSBox), that is the game folder | **a `Saves` folder beside Shimai Engine** (2026-11-26), never `TMP`, `TEMP` or application-data folders; see "Saves" below |

## Q1: the Sakura key icon

Sakura's files hold no complete icon. `PUSH.GRA` is a lid alone (orange and blue) that presses
down about 3 pixels and comes back; `PUSH2.GRA` is the same lid on a white block. The cushion
with the blinking face, and the splash, exist only in 3SIS's `PUSH.GRA`, a different drawing
(a pink lid on a white cushion). Sakura's lid being its own drawing, with its own press
animation, suggests it may have been meant this way.

Fixed (the author's design, 2026-11-26): Sakura's lid, colours and press animation are kept, and
Shimai Engine adds, in its own drawing (no pixels from 3SIS), a white bowl with a face looking
at the viewer under the lid (rows 11-15, where 3SIS's sits; the lid covers it when down), and
a splash above the lid on frame 3, the first fully down, gone on frame 4 (`sakura_icon` in
sh_compose.c). `orig_bugs` keeps the icon as shipped.

## Saves

Saves go in a `Saves` folder in Shimai Engine's own folder (beside the program), one folder
per game, never in `TMP`, `TEMP` or the system's application-data folders:

| System | Folder |
|---|---|
| Windows, macOS, Linux | `<Shimai Engine folder>/Saves/<game>/` |
| Amiga | `PROGDIR:Saves/<game>/` |
| Palm TX | a save database per game (Palm OS has no folders) |

The files keep the DOS names (`SAKDATAn.nnn`, `SSSDATAn.nnn`, `RUNDATAn.nnn`), so saves from
the DOS versions can be copied in if the format turns out to be the same (to be checked when
saves are written).

## Still to confirm

- Sakura `CS801_4` at 0x40B looks like code no script path reaches.
