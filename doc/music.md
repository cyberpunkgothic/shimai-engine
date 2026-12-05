# Music

What the three games' music files are, which programs play them, and what Shimai Engine does
with them. Read from the DOS and PC-98 programs and files (26 November 2026). All four modes are
done, FM, GS, and PC-98 (27 November 2026), and CD (28 November 2026), in their sections below, with how
the mode is chosen and changed; the plan is at the end.

## The DOS releases

| | Season of the Sakura | 3SIS | Runaway City |
|---|---|---|---|
| FM music | `SK_01.M`-`SK_33.M` | `SS_01.M`-`SS_22.M` (no 17, 19), `START1.M`, `START2.M` | `MT_01.M`-`MT_22.M` (no 08) |
| MIDI files | none (add SK_nn.MID) | `.MID` for each song but START1 / START2 (add them) | `.MID` for each song |
| Driver | `PMDIBM.COM` | `PMDIBM.COM` | `PMDIBM.COM` |
| Other | CD audio (`CDM.COM`, "CD SOUND") | | |

- **`.M`:** KAJA's PMD, compiled for PMDIBM 4.6a, the IBM PC version that drives the OPL
  (YM3812). The format byte is 2 (OPL), and instruments are 2-operator OPL voices (a number
  and 9 bytes each). PMDIBM converts nothing: data made for another chip gets one built-in
  default voice.
- **Song tables:** each program holds a table of `.M` names and one of `.MID` names, in song
  order (formats.md). Scripts give the song number, 1-based.
- **The DOS programs never play MIDI.** Only the `.M` table is read (3SIS code 0x9C64, Sakura
  0x9C8E, MEI.EXE 0x9A62); nothing reads the `.MID` tables (3SIS DS:0x1FE, Sakura 0x1E6,
  MEI.EXE 0x1D8). 3SIS's system menu has a Settings / FM / MIDI page (DS:0x984, handler
  0x9808), but nothing reaches it, and its MIDI choice does nothing. FM turns the music back
  on if it was off.
- **Sakura's `SK_01.M` is a copy of `SK_20.M`**, byte for byte: in FM, song 1 (Seia's theme)
  plays as song 20. Every other version of song 1 is its own (quirks.md Q24). A new FM
  arrangement of it, made as the others were, can take its place ("Seia's theme in FM").
- **The `.MID` files** are Roland GS: a GS reset, then GS reverb and chorus settings, General
  MIDI program numbers, drums on channel 10, and no bank selects, so they also play on a
  plain GM synth. They were written with "CVS Ver5.03" and still carry the Japanese song
  titles.

## The PC-98 originals

The Japanese PC-98 releases (Sakura no Kisetsu, San Shimai, Meisou Toshi) came on 2HD floppies
with an installer that copies every disk's game folder (`T_ADV1`, `J_ADV1`, `MEI`) to the hard
disk. The game is started by `HD.BAT` (Runaway City: `MEI_HD.BAT`): the mouse driver, then
`nax -b00 -o20 -f9 -t` (Sakura: `-o28`), the program, then `nax -r`. Japanese DOS/V releases
followed (Meisou Toshi 1 February 1996, San Shimai 29 February 1996), and the English DOS versions come
from those. The boxes say "FM音源 / MIDI(GS)音源 対応": FM or GS MIDI.

### FM: NAX

The FM driver is NAX, Packen Software's driver for the Muap98 music system, not PMD. Songs are
`.O` files; `TONES.DTA` (6400 bytes) holds the FM voices.

| | Sakura | 3SIS, Runaway City |
|---|---|---|
| Driver | NAX III DSP 6.26 (c)1990-95 | NAX 4.06S23 (c)1990-93 |
| `.O` header | 0x2A bytes, 17 channel pointers | 0x26 bytes, 16 channel pointers |
| Channels used | FM 1-3, SSG 1-3, FM 4-6, rhythm | FM 1-3, SSG 1-3 |
| Chip | YM2608 (OPNA, the 86 board) | YM2203 (OPN, the 26K board) |

Sakura's channel order is FM 1-3, SSG 1-3, FM 4-6, rhythm, then unused channels. FM 4-6 carry
music in all 33 songs and the rhythm channel in 32, so on a 26K board those parts would be
missing. The channel types are certain from the note values: FM channels hold block / F-number
words, SSG channels PSG periods (`01 1B` = 283 = A4 at the 1.9968 MHz PSG clock). The
YM2608's rhythm sounds are samples in the chip's own ROM.

### MIDI: Recomposer

The `.SC5` files are Recomposer song files (RCM-PC98 V2.0, COME ON MUSIC). The PC-98 programs
drive the MPU-PC98 MIDI interface themselves (ports 0xE0D0 / 0xE0D2). The layout, as read
from these files:

- **Header:** "RCM-PC98V2.0(C)COME ON MUSIC" at 0; title, 64 bytes, at 0x20; timebase at 0x1C0
  (high byte at 0x1E7); tempo at 0x1C1; time signature at 0x1C2/3; track count at 0x1E6
  (0 means 18). The tracks start at 0x586.
- **Track:** a 44-byte header: size (16-bit, header included), track number, rhythm flag,
  MIDI channel (0xFF = off), key shift, step shift, mute flag, 36-byte name. Then 4-byte
  events: command, step, gate, velocity.
- **Events:** below 0x80 a note (step to the next event, gate = length). EB controller, EC
  program, EE pitch bend, E7 tempo (the header tempo x value / 64, in whole BPM), DF / DD / DE
  a Roland exclusive (device and model; address; last address byte and data, sent with
  its checksum), F9 / F8 a loop (F8's step = the count, 0 = endless), FC same measure, FD end
  of measure, FE end of track.
- A note whose length runs past the next start of the same key is held on (a tie). The same
  key struck twice at once on one channel sounds once, as long as the longer.

**The DOS `.MID` files are the PC-98 `.SC5` songs.** Compared event by event, every note
(time, key, velocity, length), program, and controller matches in 40 of the 41 songs the two
releases share. The only differences are that the MIDI files give tempo changes in whole BPM
(91.5 becomes 91) and play a doubled note once. The exception is Runaway City's opening
theme `MT_21`: the DOS file leaves out 7 bars (ticks 9084-10428 at 48 per beat; new music, not
a repeat), drops one held note, and starts channel 1 louder (volume 45, not 33). 3SIS's PC-98
`START1.SC5` / `START2.SC5` (its start-up jingles, "Fantasia" and "Windchime") have no DOS
`.MID`; `START1.MID` and `START2.MID` converted from them must be added to the game folder
for GS mode (27 November 2026, our own converter: it gives exactly the events of all 20 DOS
`.MID` files from their `.SC5`, played once, as the DOS files are; the jingles have no
loops).

Sakura's DOS release has no MIDI files, but its program's `.MID` table names `SK_01.MID` to
`SK_33.MID`, and the scripts play all 33 songs, 5 and 27 among them. MIDI versions converted
from the PC-98 `.SC5` files must be named that way. Each song's Japanese title, from its
`.SC5`, and the titles some English sets give them:

| Song | Title | | Song | Title |
|---|---|---|---|---|
| SK_01 | 吉田 星愛のテーマ, Seia's Theme | | SK_18 | 新藤 清美のテーマ, Kiyomi's Theme |
| SK_02 | 海の曲, Seaside Camp | | SK_19 | 鈴木 美緒のテーマ, Mio's Theme |
| SK_03 | 花見, Sensei's Party | | SK_20 | 危機, Tense Music |
| SK_04 | 主人公の自宅, Shuji's Theme | | SK_21 | 林間学校, Summer Camp |
| SK_05 | バレンタインデー (Valentine's Day) | | SK_22 | 部活動説明会, Battle of Women |
| SK_06 | 学校, Kotobuki Prep School | | SK_23 | 部活動説明会の後, Beauty of Sakura |
| SK_07 | 雛菊 亜希のテーマ, Aki's Theme | | SK_24 | 学園祭, School Festivals |
| SK_08 | フォークダンス, School Dance | | SK_25 | 崖のシーン（瑠璃救出）, Shuji to the Rescue! |
| SK_09 | 夕焼けのシーン, At the Sea Shore | | SK_26 | 正月, The Hot Springs |
| SK_10 | メインテーマ, Main Theme | | SK_27 | 誕生会のシーン (the birthday party) |
| SK_11 | 一年を振り返るシーン, White Day | | SK_28 | バッドエンド, Bad Ending |
| SK_12 | クリスマス, Decisions decisions | | SK_29 | 沢村 鈴子のテーマ, Reiko's Theme |
| SK_13 | 告白シーン, Love Theme | | SK_30 | 西野 祥子のテーマ, Shoko's Theme |
| SK_14 | 体育祭, The Desert Eagle | | SK_31 | 白水 瑠璃のテーマ, Ruri's Theme |
| SK_15 | 謝るシーン, Heartbroken | | SK_32 | 小林 今日子のテーマ, Sakura Viewing Party |
| SK_16 | 中野 恵依美のテーマ, Meimi's Theme | | SK_33 | エンディング, Good Ending |
| SK_17 | 街の曲, Free days from school | | | |

Some converters write a Roland checksum of 0x80 when the sum is a multiple of 128; the right
value is 0x00, and a GS module ignores a message with a bad checksum.

## FM in Shimai Engine

The DOS games are started by a batch file (`SAKU-FM.BAT`, `3SIS.BAT`, `Runaway.bat`) that runs
`PMDIBM /M8 /V1 /E1 /K`, the game, then `PMDIBM /r`. PMDIBM stays resident; the programs talk
to it through INT 60h, all three with the same library code (MEI 0x1116, J_ADV1 0x10BA,
T_ADV1 0x1306):

| Call | INT 60h | What for |
|---|---|---|
| play | AH=6 (DS:DX = the music buffer), the `.M` file copied there, then AH=0 | a song |
| fade | AH=2, AL=0x40 | song 0, 0xFF, or -1 |
| stop | AH=1 | after Runaway City's ending (0x9A0:0x17) |

The song call (MEI 0x9A2C, J_ADV1 0x9C2C, T_ADV1 0x9C58) is the same in all three: song 0,
0xFF, or -1 fades out; the song last asked for goes on (it is not started again); any other
is looked up in the song table (T_ADV1 DS:0x196, J_ADV1 DS:0x1AE, MEI DS:0x188, a near pointer
per song from 1), loaded, and played, unless the music is off (`[0x25A]` in J_ADV1; Sakura's
`[0x242]` sends it to the CD instead). The sound-effect calls (the TIARE logo's effect 3:
T_ADV1 0x9CFE, MEI 0x9A9A; J_ADV1 0x9C9C) are empty functions in all three DOS programs: no
effects play on DOS.

**The driver.** All three games ship the same `PMDIBM.COM` (10468 bytes, SHA-256
`18680fcf…806a8a`). KAJA released its source, PMDIBM 4.6a, with PMD's on 25 December 2019, keeping
his copyright and letting anyone use it freely; it is in `third_party/pmdibm/` as released
(his terms: `NOTICE.md` there). He assembled with SLR Systems' OPTASM, no longer sold;
`tools\build_pmdibm.bat` assembles it with JWasm through `tools\shpmdibm.asm`, which
bridges the four places the two assemblers differ (a label named `option`; quoted texts
given with EQU; OPTASM's `jc dword ptr` = `jnc` over a far `jmp`; OPTASM's accumulator form
of `add ax,3`), and checks the result: byte for byte the games' copy. Shimai Engine plays
its own copy (beside the player), so a game folder needs none (files.md); a `PMDIBM.COM` in
the game folder is not used (the developer's choice, 27 November 2026). Nothing in it had to be changed
or fixed.

**How Shimai Engine plays it.** It runs `PMDIBM.COM`, unchanged:

- `sh_x86`: an 8086 / 80186 interpreter (real mode, no FPU), our own.
- `sh_pmd`: an imitation of a PC and of DOS as far as an installing TSR needs: the interrupt
  table, a PSP with the batch file's options, the INT 21h functions it calls (print, free
  memory, get / set vector, stay resident), the timer chip (channel 0's count), the interrupt
  controller's mask, and the AdLib's ports 388h / 389h. The chip's status register answers
  detection (the timers' flags).
- Install: PMDIBM times a delay loop against the timer interrupt (0x20F5: the timer set to 10
  kHz, the interrupts counted over 100000 `LOOP`s) to space its writes to the chip, so the
  imitation runs the timer during install too, at a CPU speed of 8 instructions a timer
  clock. A newly written count starts its period at once, as on the PC.
- Then the game's calls go to INT 60h, and IRQ 0 (PMD's timer handler) runs at the rate PMD
  has set the timer to: its base 61.94 Hz (count 19264), then each song's tempo (MT_21:
  11008, 108.39 Hz).
- The chip is ymfm's YM3812 (`sh_opl`, a C wrapper), at its own rate, 49716 Hz: 24 timer
  clocks a sample, so the interrupts fall exactly in place among the samples.
- **The writes take time.** Inside an interrupt, PMD waits between writes (its delay loop), and
  the chip plays on meanwhile. Shimai Engine counts the instructions PMD runs in the interrupt
  and renders the chip up to each write's moment before making it. Without this, every write
  of one interrupt lands on the same sample, and a key-off followed by a key-on (PMD's way of
  striking a note again) is never seen by the chip: the note isn't struck again but fades.
  `MT_21`'s quiet opening, a note struck again every 222 ms, was silent until this was done.
- The level is raised by 3/2, to DOSBox-X's (its default mixer plays the AdLib at that level,
  with either of its OPL emulators). Measured over 100 s of every song of the three games
  (28 November 2026), that is the CD recordings' level: a mean RMS of -21.6 dBFS against their
  -21.5, the loudest peak -1.8 dBFS (`SK_12`).

**Checked against DOSBox-X (27 November 2026)**, with `MT_21` (Runaway City's opening theme), its
raw OPL capture (Capture > Record FM (OPL) output) and its WAV:

- The writes: from the first note on, every write that changes a register is the same as
  DOSBox-X's, in the same order: 2477 of 2477 in the 43 s captured.
- The timer: the same counts (19264, then 11008).
- The sound: the loudness over time matches DOSBox-X's at 0.89 (DOSBox-X's two emulators match
  each other at 0.97); the spectra match about as well as DOSBox-X's two emulators match each
  other. The capture's timestamps (whole milliseconds) put ours 0.19% fast, but with the same
  timer counts that can only be the capture's clock.
- Every song of the three games (33 + 22 + 21) plays through without an unknown instruction,
  each at its own tempo, the loudest peaks well inside the 16-bit range.

**Tools:** `shmusic GAMEDIR SONG.M SECONDS OUT.WAV [LOG]` plays a song to a WAV (LOG: every
write, with its time); `shmusic --replay LOG SECONDS OUT.WAV` plays a write log (ours, or a
DOSBox-X capture converted) through the chip.

## GS in Shimai Engine

`--music gs` plays the `.MID` files on an emulated **Roland SC-55mk2** (firmware 1.01), from
the user's own ROMs in `ROMs\SC-55mk2\` beside Shimai Engine; without them the music is FM.
The DOS programs never play MIDI (above), so there is no DOS behaviour to copy; GS mode plays
the songs as the FM mode does, at the same calls:

- **The module:** Nuked-SC55 (nukeykt; J.C. Moyer's library fork, release 0.7.0, fetched by
  `tools\get_nukedsc55.bat`), which runs the SC-55mk2's two processors and its sound chip from
  the ROMs. `sh_gs` is a small C wrapper. Power-on: a GS reset, as Nuked-SC55's own renderer
  does, then 5 s of the module's time (0.65 s of work here), on a thread of its own started
  before the window and the game's files, so it is done by the first song: Sakura's opening
  song sounds 0.14 s after its FM one, which is the MIDI file's own lead-in, and 3SIS's
  jingle as its FM one. The module's firmware takes 4.7 s of its own time to power on,
  whatever is sent (a song sent sooner comes out at 4.8 s). The renderer runs 12 s; only
  the renderer comparison below does that (`SH_GS_REFTIMING=1`). Any warm-up past 4.7 s
  plays the same music; the samples differ only by where the module's free-running cycles
  (its vibrato and the like) stand when a song starts, as 7 s and 12 s differ from each
  other. Stereo at the module's 66207 Hz, 16-bit as the renderer writes it; it runs about
  7 times faster than real time.
- **The songs:** `sh_smf` reads the Standard MIDI File (format 0 or 1) as one stream of
  events in time order. Times are exact (the sum of each tick's tempo), so nothing drifts
  over a song; events at the same tick go a track at a time, in track order, as a sequencer
  plays a format 1 file. Each event goes to the module at the emulator step its time falls
  on (500 ns steps).
- **Song n** is the program's table entry with `.MID` for `.M` (`SK_01.M` -> `SK_01.MID`).
  A new song first silences the old (All Sound Off and Reset All Controllers on all 16
  channels); each file then begins with its own GS reset and settings.
- **Looping as FM does:** every MIDI file is built to loop from its start (a setup bar, the
  first note 12 ticks in, the end on a bar line; no loop markers), and it does, setup bar
  included, unless PMD plays the song once. Whether PMD loops a song is read from its `.M`
  (`sh_pmd_song_loops`: a part with an "L" command loops; the walk follows PMDL.ASM's
  command table, every command's length read from its handler). Rendering all 76 FM songs
  for 10 minutes agreed: 73 loop; 3SIS's `START1`, `START2`, and Runaway City's `MT_21` (the
  opening theme) play once, and so `MT_21.MID` plays once.
- **The fade-out** (song 0, 0xFF, or -1) copies PMD's, measured on its FM fade: PMD steps it
  every 8 ticks of its fixed "timer A" (not the song's tempo), so the steps fall the same in
  every song: the first 150 ms after the call, then every 142.7 ms; each about 9 dB down
  (the carriers' attenuation rises by 10 to 15 steps of 0.75 dB; the output's loudness falls
  to 0.35, 0.13, 0.05); silent at the fourth, 0.58 s after the call. GS mode scales its output
  by 90, 33, and 12 / 256 at those times, then silences the module.
- **No `.MID` for a song**: silent in GS mode. (The DOS release of 3SIS has none for its
  start-up jingles `START1` and `START2`; converted from the PC-98 files, above, they play.)

**Checked (27 November 2026):** with Runaway City's opening theme, Shimai Engine's GS output is
identical, sample for sample over all 114 s, to Nuked-SC55's own MIDI renderer (its 0.7.0
release, and the same renderer built with MSVC, which matches the release exactly) when
Shimai Engine is set to that renderer's event times and order and its 12 s power-on
(`SH_GS_REFTIMING=1`, for tests; checked again with the 5 s power-on in place). Every MIDI message, its time, and its order were compared too: all 4734 identical.
The renderer differs from Shimai Engine's own playing only in two details, both rounding or
ordering rather than music: it rounds each delta to whole microseconds and adds it to the
emulator's step-rounded time (the error adds up over a song), and at one tick it takes each
track's first event, then each track's second (from its sort by each event's place in its
own track). Every MIDI file of the three games plays (74, and the two converted jingles).

**Tools:** `shmusic --gs ROMDIR GAMEDIR SONG.MID SECONDS OUT.WAV` plays a song as the player
does (`SH_FADE=SECS` fades it; `SH_GS_REFTIMING=1` uses the renderer's times, order and
power-on).

## PC-98 in Shimai Engine

`--music pc98` plays the PC-98 releases' music: their `.O` songs, with NAX's sound, on the
board each was written for. Without NAX (below) the music is FM.

**The files.** The game folder needs the PC-98 release's `TONES.DTA` (the FM voices; the same
6400 bytes in all three games) and its `.O` songs under the DOS songs' names (`SK_nn.O`,
`SS_nn.O`, `MT_nn.O`; the PC-98 disks name them so, but for 3SIS and Runaway City). 3SIS also
needs `START1.O` and `START2.O`, its start-up jingles, from the PC-98 disks. The PC-98 3SIS
has one more, `LOGO.O`: the jingle of its animated JAST logo (a fox-girl and bouncing balls,
`KITUNEM2`, `MARU1`-`MARU3`), which plays before `START1`. The DOS release replaced that logo
with its "Presented by" screen, so Shimai Engine, which plays the DOS programs' calls, never
asks for it.

**The driver.** NAX by Packen Software, as the PC-98 releases ship it: NAX 4.06S23 for The
Three Sisters' Story and Runaway City (the PC-9801-26K's YM2203), NAX III DSP 6.26 for Season
of the Sakura (the PC-9801-86's YM2608). Both say "Public copy & use free", and 6.26 also that
it may be built into software sold for profit without asking; Shimai Engine ships them
unchanged in `third_party/nax/` (`NAX406.COM`, `NAX626.COM`; `NOTICE.md` there) and the build
puts them in `NAX\` beside the player (the developer's choice, 27 November 2026; a `NAX.COM` in the game
folder is not used). Sakura's drums are samples in the YM2608's own 8 KB ROM: the user's copy,
`ROMs\YM2608\ym2608_adpcm_rom.bin` beside Shimai Engine (Sakura plays without drums if it is
missing). There is no open reimplementation of NAX; as with PMDIBM, the program itself is run:

- `sh_nax`: an imitation of a PC-98 and of DOS as far as NAX needs, on `sh_x86`. 128 KB of
  memory, the interrupt table, a PSP with `HD.BAT`'s options (`-b00 -o20 -f9 -t`, Sakura
  `-o28`), the DOS functions it calls (print, drive, and folder: `C:\`, vectors, open / read /
  seek / close a file, free memory, stay resident), the board's ports (188h / 18Ah, and
  18Ch / 18Eh for the YM2608's second half), the I/O wait port 5Fh, and the two interrupt
  controllers' masks (02h, 0Ah). Every other port reads FFh, so NAX finds no other board.
- NAX takes the timer A interrupt of the chip (vector 0Bh here) and runs on it, at the song's
  tempo; the game's calls go to INT 60h.
- **Time:** the chip plays on while NAX works. The interpreter's count is its clock: 72
  instructions an output frame (4 a microsecond, a 386 PC-98 of the time), each port access
  4 more and each I/O wait 2 more; before every access the frames due are made. This matters
  at install: NAX writes to the chip and checks at once that the busy flag has cleared, or
  decides there is no board and plays nothing. The busy flag lasts Yamaha's 83 master clocks
  (ymfm counts 192, longer than NAX waits).
- **Stopping:** NAX stops a song (and ends a fade) by masking its own interrupt line in the
  interrupt controller (NAX 4.06 0x7B2: port 0Ah); the chip's timer runs on, unheard. The
  imitation keeps the masks, and a request made while masked waits for the unmask, as on the
  PC-98's 8259s. Without this, a song went on at full volume after its fade.
- The chip is ymfm's YM2203 or YM2608 (`sh_opn`, a C wrapper), with its own timers, interrupt
  line, and busy flag, at 55466 Hz (3993600 / 72 = 7987200 / 144), stereo.

| Call | NAX (INT 60h) | When |
|---|---|---|
| play | AH=0Ah, DS:DX = the file's name (NAX reads it) | a song: the table's `.M` name with `.O` |
| fade | AH=3 (at `-f9`'s speed) | song 0, 0xFF, or -1 |
| stop | AH=1 (stops, then resets the chip) | after Runaway City's ending |

These are the PC-98 programs' calls (3SIS's J_ADV1, 0x3779); the song call around them (the
song already playing goes on) is the DOS programs', as in the other modes. In NAX 4.06's
table, AH=2 is a plain stop and AH=3 the fade.

**The mix.** The board decides one balance: the chip's FM (a DAC) against its SSG square
waves (an analogue output), each board its own. Both were fitted over third-octave bands
against DOSBox-X's recordings (27 November 2026):

- **26K (YM2203):** FM twice as loud as each of the three SSG channels' 21/32, fitted on
  `SS_01`. Then checked against a real PC-98 (a capture through the line out, Runaway City,
  `MT_22`): every band from 32 Hz to 8 kHz within about 1 dB of ours, so the line out is
  unfiltered. Played at half DOSBox-X's level, where no song clips (its loudest, `SS_06`,
  peaks at 25600; at DOSBox-X's level 11 of 3SIS's songs clip).
- **86 (YM2608):** the chip's digital output (FM, rhythm, ADPCM, mixed inside the YM2608)
  6/5, the SSG 21/160, fitted on `SK_02`: the SSG about 2.8 times quieter against the FM than
  on the 26K. DOSBox-X has no rhythm samples (its drums are silent), so only the SSG balance
  comes from it; the drums' level is the chip's own (ymfm). Sakura's loudest, `SK_06`, peaks
  at 25200.

**Checked (27 November 2026):**

- Against DOSBox-X's 26K: `SS_01`'s loudness over time at 0.96, pitch and tempo the same; the
  start-up jingles `START1` and `START2` at 0.998 and 0.968 (DOSBox-X plays 0.3% sharp, its
  chip clock); `MT_22`'s tempo the same on the 26K and the 86. Against its 86: `SK_02`'s tempo
  within 0.05 s over 30 s.
- The fade: about 5.7 s from the call to NAX's stop at `-f9`, then the notes' release, then
  silence, as DOSBox-X's (5.6 s).
- Every song plays without an unknown instruction: 3SIS 20 + 2 jingles, Runaway City 21,
  Sakura 33 (29 of them with drums); none clips.
- A real PC-98 (a YouTube capture, Runaway City): its `MT_22` plays 7.0% faster than ours
  and DOSBox-X's, but its pitch is only 0.57% higher; the rest, 1.0638, is 60 / 56.42 Hz,
  the video retimed from the PC-98's frame rate to 60 frames a second keeping the pitch.

**`SS_01`'s hum** is in the song: a low F held under all of it, on SSG 2 (43.7 Hz) and FM 1
(87.3 Hz, with odd overtones up past 1 kHz); the DOS FM arrangement has it too, more softly
(quirks.md Q23). A real PC-98's line out plays it as we do.

**DOSBox-X as the reference**, for PC-98 recordings: its 26K plays only with `pc-98 fm board
io port=188` and `irq=3` (the automatic choice is silent); an `oplmode` forced in `[sblaster]`
silences the FM board; and with its MIDI interface on (the default), the PC-98 games play their
`.SC5` MIDI songs to the system's synth, which its WAV recording leaves out: `[midi]
mpu401=none` for FM.

**Tools:** `shmusic --pc98 NAX.COM OPTIONS GAMEDIR SONG.O SECONDS OUT.WAV [LOG]` plays a song
as the player does (`SH_OPNA=1`: the YM2608, `SH_OPNA_ROM=FILE` its rhythm ROM; `SH_FADE=SECS`
fades it; LOG: every write, with its time).

## CD in Shimai Engine

`--music cd` plays recordings: the Memorial Collection's MP3 files in the game folder,
`SosNN.mp3` (Season of the Sakura), `SisNN.mp3` (The Three Sisters' Story), `RunNN.mp3`
(Runaway City). Without them the music is FM.

**What the original did.** Season of the Sakura's CD release could play its music from the
CD's audio tracks: `SAKU-CD` started KENJI's CD music driver, `CDM.COM` (CDM 4.5b), which
stays resident on INT 60h with the signature "CDmika", and the program sends its songs there
instead of to PMDIBM (`[0x242]` set; the song call T_ADV1 0x9C58):

| Call | CDM (INT 60h) | What it does (CDM.COM) |
|---|---|---|
| play | AH=2, AL=0, CH=DH=song+1, BX=0xFFFF | 0x9A4: plays tracks CH..DH, AL times (0: for ever): track song+1, repeated |
| fade | AH=4 (T_ADV1 0x9C2D) | 0xA1D: the drive's "stop audio" (device request 0x85): the music stops at once |

So song n is the CD's track n+1 (track 1 holds the data), played over and over, and where FM
fades out the CD stops dead. The program also has a FM SOUND / CD SOUND menu (0x9860,
DS:0x1055), but, as 3SIS's Settings page, no menu entry leads to it (the title menu's jump
table, 0x9A61), so the choice was the batch file's.

**The files.** The Memorial Collection's MP3s, numbered as the songs: `Sos01`-`Sos33`
(Sakura's CD tracks 2-34: 2:02 each, ending in a fade as the CD's do; 44.1 kHz), `Sis01`-`Sis22`
(no 17, 19, as the songs) and `Run01`-`Run22` (no 08) at 48 kHz, each one turn of its song,
made to repeat. Checked (28 November 2026) by their notes (chroma over 40 s against our FM and
PC-98 renders): every file is its song: Sakura 33 of 33, Runaway City 21 of 21, 3SIS 20 of
20 (`Sis02` close to `SS_06`, a similar song). That is how `SK_01.M` was found to be a copy of
`SK_20.M` (Q24): `Sos01` matches the PC-98 `SK_01.O` (0.94), not the DOS FM song.

**How Shimai Engine plays them.**

- A song's file comes from its name in the program's table: `SK_nn.M` -> `Sosnn.mp3`,
  `SS_nn.M` -> `Sisnn.mp3`, `MT_nn.M` -> `Runnn.mp3`. A song with none (3SIS's start-up
  jingles `START1` and `START2`) plays in GS mode instead (its `.MID`, on the SC-55mk2,
  resampled into the CD output), or in FM without the ROMs (the developer's choice, 28 November 2026).
  The SC-55mk2 powers on with the CD mode, so the first jingle comes as in GS mode.
- It repeats as CDM repeats a track, except a song PMD plays once (Runaway City's opening
  theme, read from its `.M` as in GS mode); fade (0, 0xFF, -1) and stop stop it at once, as
  the CD did.
- The decoder is minimp3 (lieff, CC0; `tools\get_minimp3.bat`, one pinned commit), in
  `sh_mp3`; its output equals ffmpeg's within 1 (16-bit).
- **Without a gap.** An MP3 starts with the encoder's and decoder's delay, and a file that
  says nothing about it (no LAME / Xing header, as these) would repeat with a gap. In all 41
  looping files the first note comes 1101-1105 frames in (the usual 576 + 529), and the music
  drops to a near-silence 86-94 frames before the file's end (37 of 41; the other 4 end
  quietly anyway). So the first 1105 and last 94 frames are left out (`SH_MP3_DELAY`,
  `SH_MP3_TAIL`), and the end runs into the start without a break. A file with a header is
  trimmed by what it says.
- The output is the recordings' own rate (the first file found; another rate is resampled),
  stereo, at their own level.

**Tools:** `shmusic --cd FILE.mp3 RATE SECONDS OUT.WAV [ONCE]` (RATE 0: the file's own;
`SH_FADE=SECS` asks for the fade, which stops it).

## Seia's theme in FM (song 1)

Since the DOS release's `SK_01.M` is a copy of `SK_20.M` (Q24), Sakura's FM music has no
Seia's theme. A new `SK_01.M` was made (28 November 2026) from the PC-98 `SK_01.SC5` (the same
notes as `SK_01.MID`), following the way the DOS arranger, T.Nakaigawa (named in every
song's memo, in all three games), converted the others, read from his 32 songs against their
`.SC5` files:

- **Mechanical, from the sequencer data:** FM time is the RCP's less its 12 set-up ticks; a
  note lasts its gate, the rest of its step is a rest (`q0`); the RCP's endless loop is `L`
  at the start of every part; notes longer than 255 clocks are tied; tempo is the timer value
  (`T`), one step above MC's own `t` conversion at most (T200 for 77 BPM: one turn 37.29 s
  against the MIDI's 37.40 s).
- **One track a part, chords split** lowest note first over three parts, detuned 0, +3, -4
  (as his `SK_07`). Velocity is ignored and each part has one volume (V114-122, from the
  track's CC7), as in his songs.
- **His own voices:** every voice number means the same 9 OPL bytes in all his Sakura songs,
  so his bank was rebuilt from them, with the octave he writes each voice in (pitch-exact,
  measured). Song 1 is harpsichord, strings, and a string bass line; no song of his has a
  harpsichord, so the melody voice was chosen by comparing renders with the SC-55mk2's: his
  piano voice, @50, came closest. Strings: his string pad @60 (chords) and @57 (the bass
  line).
- **Compiled by KAJA's MC 4.5d (IBMPC)**, the compiler in `third_party/pmdibm` (its memo
  format shows the DOS songs were made with it), assembled with JWasm. Checked: MML written
  back from all 33 DOS songs recompiles with it, 12 byte for byte, the other 21 differing only
  where MC joins two tied notes of the same pitch into one.
- Its six parts loop together at 2304 clocks, its level is the middle of the other 32 songs'
  (RMS about 2000 over 40 s), and PMDIBM plays it with no unknown instruction.

The file is derived from the game's music, so like the converted MIDI files it is not part
of this project: it goes in the game folder in place of `SK_01.M`.

## The modes' levels

Measured (28 November 2026) over 100 s of every song of the three games, as the player plays them,
mean RMS in dBFS: CD (the Memorial Collection's recordings) -21.5, FM -21.6, PC-98 -19.6
(already at half DOSBox-X's level so that no song clips), and the SC-55mk2's own output
-27.2, the quietest by about 6 dB. At the developer's request GS is raised by 7/4 (+4.9 dB) to
-22.4: as much as its loudest peak allows (`SK_30`, -4.9 dBFS before, -0.03 after), with
saturation in case a song goes louder past 100 s. The others already peak near full scale
and are as they were; louder still would need a limiter, which would change the sound.

## Choosing and changing the mode

The game starts in the mode last chosen for it, kept with its saves in
`Saves\<game>\shimai.ini` (`music=fm`, `gs`, `pc98`, or `cd`), else FM; `--music` picks one for
that run without keeping it. The desktop's games list sets the same choice before a game
starts: when the game is added, and in its options (F1).

While the game plays, F1 to F4 change it: FM, GS, PC-98, CD, as the Memorial Collection lets
its music be changed. The song playing starts again from its beginning in the new mode (GS
after its module's warm-up, about 0.8 s); a song faded out stays silent. A mode that can't play
(no ROMs, no files) gives FM. The window's title says which mode is playing, and the choice is
kept. For tests, `--musicat SECS:MODE,...` changes the mode at those game times as the keys
do.

## Plan: four music modes

- **FM (done, 27 November 2026):** the DOS `.M` files played by KAJA's PMDIBM.COM, run as it is,
  on ymfm's YM3812 (above).
- **GS (done, 27 November 2026, above):** the `.MID` files on an emulated Roland GS sound module, as heard at the time,
  rendered by Shimai Engine itself, not sent to the system's MIDI output (which a software
  synth may have taken over). The module: the **Roland SC-55mk2** (firmware 1.01). The 74
  files send only the GS reset and Roland's reverb / chorus settings, and Sakura's pick some
  of the GS variation sounds (bank select 1-32); nothing needs a later module (SC-88). The
  emulator: **Nuked-SC55** (nukeykt; GPL-2.0 or later), which runs the module's own two
  processors and its sound chip from the ROMs; this is why Shimai Engine became GPL-2.0 or
  later (27 November 2026). The ROMs are the user's own, in `ROMs\SC-55mk2\` beside Shimai Engine,
  named as Nuked-SC55 names them: `rom1.bin` (R15199858, H8/532), `rom2.bin` (R00233567),
  `rom_sm.bin` (R15199880, M37450), `waverom1.bin` (R15209359), `waverom2.bin` (R15279813);
  the user's set matches the known dumps' SHA-256. GS mode is offered only when they are
  there.
- **PC-98 (done, 27 November 2026, above):** the PC-98 `.O` files played by the releases' own NAX,
  run as it is, on ymfm's YM2203 (3SIS, Runaway City) or YM2608 (Sakura, its drums from the
  user's rhythm ROM).
- **CD (done, 28 November 2026, above):** the Memorial Collection's MP3 files, as Sakura's CD
  version plays its tracks, decoded by minimp3.
- **Changing the mode (done, 28 November 2026, above):** F1-F4 while playing, kept per game.

The games list offers a game the modes its folder can play: FM always; GS with its `.MID`
files and the user's SC-55mk2 ROMs; PC-98 with its `.O` files; CD with its recordings. The
list's own tune (`SS_09`, `SK_09`, or `MT_07`, one of the installed games', picked at random
at start-up) plays in that game's mode. A song can differ a lot from mode to mode: `SK_09`
(FM) and `Sos09.mp3` (CD) are the same song, Sakura's beach song, in two arrangements.
