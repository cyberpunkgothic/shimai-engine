# The ports: Palm TX and Amiga 600

Plans, decisions, and measurements for the two small machines. The Palm TX port is done (all
three games); the Amiga 600 port is postponed (measured and planned, see its section). The
engine (`src/core`) is written to their rules (plain C99, no platform headers, no globals).

## Music: what each machine can play

| Mode | Palm TX | Amiga 600 |
|---|---|---|
| FM | live (measured below) | rendered on a PC, streamed |
| GS | no (too slow, below) | no |
| PC-98 | no (too slow, below; the developer's choice) | no |
| CD | live with libmad (measured below) | no |

Decided 28 November 2026: **FM only** on both, to start with. Later the same day, after the
estimates below, the developer chose **FM and CD** for the Palm and dropped GS and PC-98. On the
Amiga nothing can be made live: the FM mode is KAJA's driver on an x86
interpreter feeding an emulated OPL2, PC-98 the same with an OPN(A), GS an emulated SC-55mk2
(two processors and a sound chip), CD an MP3 decoder; each is far beyond a 7 MHz 68000.

## Palm TX

The TX's processor runs about 190 million ARM instructions a second; counts of executed
instructions under qemu-arm (one instruction per translation block, logged) have predicted it
well before (the SID player for the Palm: within a few per cent of the TX's own speed test).

**FM, measured 28 November 2026.** The FM path (`sh_pmd.c`, `sh_x86.c`, `sh_opl.cpp` with ymfm)
built for ARMv4T with software floating point, as a Palm OS 5 ARM core is built
(`arm-linux-gnueabi`, GCC 13, `-O2`), run under qemu-arm:

- Its output is identical, sample for sample, to the desktop build's (`SK_02`, 5 s).
- Playing costs about 103 million instructions a second of music (`SK_02`) and 107 million
  (`SK_12`, the loudest song): about 55% of the TX. Starting the driver (its install, which
  times a delay loop) costs about 23 million once.
- Still to add: resampling the chip's 49716 Hz to the stream's rate, and the engine itself
  (scripts, pictures, transitions; small next to the music). There is room to make the FM path
  cheaper if needed (ymfm does more than an OPL2 needs).

**How the counts are made (28 November 2026).** Ubuntu's qemu-arm has no plugins, so the count is
qemu's block log (`-d in_asm,exec,nochain`): each executed block's guest address, times its
length from the `in_asm` dump (no disassembler: `OBJD-T` hex, 4 bytes an instruction). This
agrees with the FM figure above (`SK_02`: 102.1 million a second). Cost a second = (count of
a long run - count of a short run) / the difference in seconds, so set-up drops out. Scripts
in `.tmp/armest/` (`build.sh`, `count.sh`, `countbin.sh`, `prof.sh` for a profile by function).

**GS, estimated 28 November 2026: no.** The desktop build plays GS 17 times slower than FM (182 ms
against 10.9 ms a second of music), which makes about 1.7 billion ARM instructions a second, 9
times the TX, plus about 8 billion for the module's power-on. Nuked-SC55 runs the SC-55mk2's
two processors and sound chip at 500 ns steps; it cannot be made to fit. Dropped.

**CD, measured 28 November 2026: live, with libmad.** Cost a second of music:

| Decoder | `Sos02` 44.1 kHz | `Run01` 48 kHz | Share of the TX | Output against minimp3 |
|---|---|---|---|---|
| minimp3 (the desktop's) | 212M | 231M | 112-121% | - |
| libmad 0.15.1b, `FPM_ARM` | 19.1M | 20.7M | 10-11% | max 1, 94 dB |
| libmad, `ASO_IMDCT`, `OPT_SPEED` | 17.5M | 18.9M | 9-10% | max 2, 73 dB |

(`Sos12` and `Sis01` with minimp3: 212M, 219M.) minimp3 works in floating point, a library call
an operation on the TX; libmad is fixed point. Plain `FPM_ARM` is the choice: within 1 of
minimp3 (which is within 1 of ffmpeg). libmad is GPL-2.0 or later, has no writable globals (no
`.data` or `.bss`) and is about 75 KB of code. Still to add: the trim and repeat (`sh_mp3`'s,
small), resampling, and reading the file from the card in pieces (a 2:02 song is 3.9 MB at 256
kbit/s).

**PC-98, measured 28 November 2026: too slow; dropped (the developer's choice).** Cost a second of music (NAX on `sh_x86`,
ymfm's chip, 55466 Hz stereo):

| Song | Chip | Per second | Share of the TX |
|---|---|---|---|
| `SS_01` (3SIS) | YM2203 | 148M | 78% |
| `MT_22` (Runaway City) | YM2203 | 162M | 85% |
| `SK_06` (Sakura) | YM2608 | 166M | 87% |
| `SK_02` (Sakura) | YM2608 | 249M | 131% |

Starting NAX costs 3M or less. A profile by function (`MT_22`, `SK_02`) puts NAX itself at
5-10%; the rest is ymfm. FM clocking and output about 40-50%, the SSG (its `clock`, `output`,
and 2/3 resampler) 25-30%, the YM2608's rhythm (ADPCM-A) 6%, software division (ARMv4T has no
divide instruction; `__udivsi3`, `__divsi3`) 6-9%; the test's own WAV writing 3%. To fit, the
SSG wants a cheaper generator (three square waves and noise, made at the output rate), the
divisions taken out of the per-sample paths, and the FM path made cheaper as for FM mode.

**Decided 28 November 2026 (the developer):**

- **Landscape only**: the 640x400 screen at 3/4, 480x300 on the TX's 480x320, blended to
  16-bit. Portrait would allow only 1/2 (320x200), too small.
- **3SIS first.**
- **Buttons:** the stylus is the mouse, the 5-way the arrows (centre = go). Of the four hard
  buttons, Home is left alone (obviously), and so is the one beside it, so that it isn't
  pressed by mistake; the two on the other side of the 5-way (to its right in portrait,
  beneath it in landscape) are cancel (the one nearer the 5-way) and skip (held; the other).
  Which of them is which is a suggestion, and their key codes are to be read on the TX itself
  with a key test, not assumed from the SDK's names.
- Every screen must be leavable with the 5-way alone and with the stylus alone, and taps need
  a guard against double taps falling through (both lessons from Salvage).

**Which Palms (decided 28 November 2026):** the Palm TX, Tungsten T3 and T5, and LifeDrive: the
handhelds with a 480x320 landscape screen that Palm's own calls (Pen Input Manager 1.1:
`SysSetOrientation`, `StatHide`) can turn and clear. All have XScale processors, so the ARM
block is built for **ARMv5TE**. Left out: the Tapwave Zodiac and Garmin iQue 3600 (200 MHz
ARM920T, ARMv4T: too slow for FM music, which takes 55% of the TX) and Sony's Cliés (their own
screen calls). The app refuses anything that isn't XScale with Pen Input Manager 1.1, and
again if the screen doesn't come out at 240x160 standard coordinates once turned. (Whether
the T3 has version 1.1 is still to be checked: CloudpilotEmu refuses its ROM, "Not a valid
session file or ROM image" (28 November 2026, the Garnet NOR dump; for Palm OS 5 it emulates only the
Tungsten E2 family and rePalm). Only a real T3, or a report from one, will tell.)
Simulators (palmOne's, in PalmDev/simulators; `tests/palm/test_m1a.py --sim NAME`, 28 November 2026):
the **LifeDrive** passes (480x320 landscape, an 8 MB heap with 6.1 MB free after the engine's
1.87 MB, the test card as on the TX); the original **Tungsten T** (2003, Palm OS 5.0, 320x320,
the only model in the "Tungsten T" simulator) is refused with the message, as it should be.
PalmDB has no T3 or T5 simulator (only the Tungsten T's), so the T3 waits for a report from an
owner (the PalmDB Discord, as for the SID player). The T5 runs Palm OS 5.4 as the TX and
LifeDrive do, so it is expected to behave as they do. To make a refusal useful as a report,
the message is to name what is missing (the processor, or the Pen Input Manager's version).

**The Palm build (started 28 November 2026).** The whole engine runs as one block of ARM code; the 68k
app is a thin shell (events, the card, the screen, the sound stream). As in the SID player:

- `src/palm/arm/`: the ARM block (`sharm.c`: its entry, on a 16 KB stack of its own, and the
  Palm-side native work; `sharm_api.h`: its commands; `sharm.ld`). It never calls the OS: the
  app allocates all memory and hands it over. Built by `tools/palm/arm_build.sh` (the xPack
  arm-none-eabi GCC, ARMv5TE for the XScale, soft float, no C library), packed by
  `tools/palm/blob_pack.py` (image + relocation list), split into 'armc' resources by
  `tools/palm/core_rcp.py`. The whole core links into it: 85 KB, 52 relocations.
- `src/palm/app/`: the 68k app (Dmitry's GCC 9.1, PilRC, in WSL). It loads the block, adds its
  address to each listed word, cleans the XScale's data cache, and calls it with PceNativeCall.
- In the simulator the same C is `sharm.dll` (`tools/palm/sim_dll.bat`, MSVC 32-bit).
- `tools/palm/palm_build.sh` builds it all and copies `Shimai.prc` to the project folder.
  `tests/palm/test_game.py [--sim NAME] [--secs N]` runs a test build in the TX simulator (it
  starts itself after a reset when `/SHIMAI/autorun.txt` is on the card, then plays by itself: a
  key every 3 s, the first choice in each menu) and saves screenshots to `build/palm/shots/`.
  (`test_m1a.py` was the memory test, for the block's first interface; it no longer runs.)
- The game's folder goes on the card as `/SHIMAI/3SIS/`.

**Milestone 1a, memory (28 November 2026).** Blocks over 64 KB come from `MemChunkNew` with the
allow-large flag (0x1000), as the SID player's 640 KB arena on the TX. What the engine needs,
allocated and tested (written and read back from ARM code) in the simulator:

| Block | Bytes |
|---|---|
| engine state (sh_comp 38.6 K, sh_front 57.5 K, sh_vm 12.8 K, the scaler's tables) | 115,052 |
| screen 640x480 | 307,200 |
| picture buffers A and B, 480x296 | 142,080 each |
| game program (room for `MEI.EXE`, 258,719) | 262,144 |
| FM driver's memory | 131,072 |
| picture decoding (640x400 + 2 lines) | 257,280 |
| picture file, script file (3SIS's largest: 30,480 and 15,136) | 65,536, 32,768 |
| CD: MP3 ring and libmad | 131,072 |
| display: 5 strips of 480x64 16-bit (under 64 KB each) | 307,200 |
| **in all** | **1,874,284** |

The simulator's dynamic heap is 6 MB (5.9 MB free at the start, 4.0 MB after).

**On the TX (28 November 2026, `/SHIMAI/m1a.txt`):** all of it allocated and tested. The dynamic heap
is 6 MB; free at the start 4.88 MB (largest block 2.32 MB), after 2.98 MB (largest 2.06 MB).
A whole frame: scaling 23 ms (ARM), drawing the five strips 19 ms (`WinDrawBitmap`; the bitmaps
are big-endian, the screen little-endian, so Palm OS converts them; writing straight into the
screen would save most of that). Most updates will be far smaller than a whole frame.
Keys: the four application buttons send `vchrHard1`-`vchrHard4` (0x204-0x207, keyCode the
same, modifiers 0x808), each followed by an event 0x12D; the 5-way's centre sends 0x13D
(keyCode 0x136, modifiers 0x808), then 0x12D, then 0x136. Which button sends which code, and
the directions: still to be read. **Home is one of the four** (the developer pressed it among them):
the test build kept all four from the system and so left no way out but a reset; the next kept
them only on the test card, and they were pressed on the report (and left). The test build now
keeps the four on every screen, logs every key, never clears its log, and has an on-screen
Quit (top right). In the end only the two buttons chosen for cancel and skip will be kept.
The 5-way in landscape (28 November 2026): up chr 0x0B code 0x135, down 0x0C / 0x134, left 0x134 /
0x0B, right 0x135 / 0x0C, centre 0x13D / 0x136 (modifiers 0x808), each followed by 0x12D (the
centre also by 0x136). The four buttons, top to bottom in landscape (the 5-way between the
second and third): 0x207 `vchrHard4`, 0x206 `vchrHard3`, 0x205 `vchrHard2`, 0x204
`vchrHard1`. The first choice (cancel `vchrHard2`, skip `vchrHard1`) was wrong: on the TX
(28 November 2026, milestone 1b) those two are **Home and Calendar**, so the game held them and the two
meant for it went to the system (pressing "cancel" to reach the save menu left the game). Now:
**cancel = `vchrHard3`** (0x206), **skip = `vchrHard4`** (0x207, held); `vchrHard1` and
`vchrHard2` (Calendar and Home) always go to the system.

**The status bar:** in landscape the TX puts it down the right edge, over the frame's last ~20
pixels (the first test cards were cut off there). The app hides it (`StatHide`) while it runs
and shows it again on exit, for the whole 480x320.

**The scaler, decided 28 November 2026:** the area average. The test card's text was "readable, but
not ideal" with it, so two sharper ways were tried on the TX: the outer pixel of each three taken
whole (the middle averaged), and nearest (the third line and column of each four dropped, which
breaks thin letters). The developer found the area average best, blur and all.

**The 3/4 scaler** (`sharm.c`): four pixels make three each way, each output pixel the average
of the area it covers (weights 3+1, 2+2, 1+3); a colour is three 10-bit lanes of one word (the
VGA DAC's 6-bit values), so the weighted sums never carry into each other; the result goes
through tables to big-endian RGB565, as the 68k side's bitmaps hold it. The game's 8x16 font
stays readable at 3/4 in the simulator; the TX decides.

**Milestone 1b, 3SIS without music (28 November 2026).** On the TX: the first build crashed and
reset on the block's first call back into the app (the log stopped before `game:`); the block
now goes back to the system's stack for each call (`sharm_call68k` in sharm.c) and is built
with `-ffixed-r9`, and it runs. Pictures and transitions as expected; the prologue's text
fades over a whole picture are a little slow (each step a whole frame). Saving and loading
work. The whole player
runs in the ARM block (`src/palm/arm/shplay.c`, from the desktop's `shimai.c` and
`sh_files.c`), on its own 64 KB stack, with its memory from one arena the app allocates
(`shmem.c`; up to 2560 KB, at least 1900 KB). It calls the app back (`HO_*` in `sharm_api.h`)
for events, the clock, drawing, the card's files, alerts, and the log. Drawing: a shadow of the
400 shown lines finds what changed; each 4 changed lines make 3, sent at most every 40 ms. The
picture is 480x300, the 20 lines under it black. Files are under `/SHIMAI/`: the game in
`/SHIMAI/3SIS/`, saves in `/SHIMAI/Saves/3SIS/SSSDATA<n>.000` (the DOS format), the log
`/SHIMAI/log.txt`. Music events are ignored for now.
Controls: the stylus is the mouse (lifting it chooses); the 5-way's up/down move in menus,
left/right go to the first/last entry, the centre chooses; `vchrHard3` cancels (on the verb
menu it opens SAVE / LOAD / QUIT, as the right button on DOS), `vchrHard4` held skips.
**Resume:** when the system closes the app in the middle of a game (Home, another app), the
game is written to `/SHIMAI/Saves/<game>/RESUME.000` (the DOS save format: the state at the
last verb menu reached, or the last save loaded, since the DOS saves can only be made there),
and the next start goes straight back to it. At the title, or after the game's own QUIT, the
file is left empty, so the next start shows the title.
Confirmed on the TX (28 November 2026): the buttons as intended, resume works. Skip is the DOS
program's Ctrl (it ends the front end's timed waits: the prologue's fades, logos, endings), not
a text skip; the scenes' key waits never answered it. A Palm-only text skip (fast-forward, or
read text only) was offered and declined.
The TX's key log (every key, 672 of them): the arena's peak is 1606 KB (of ~2530); a held button
repeats with modifier 0x40 (`autoRepeatKeyMask`), so a held cancel gave a cancel each time (now
ignored); the centre also comes with 0x80 (`doubleTapKeyMask`); 0x012D is `vchrResetAutoOff`,
0x0114 `vchrAutoOff` (the sleep timer, five queued once while the game loaded; the system's).

**Milestone 2, FM music (built 28 November 2026, waiting for the TX).** `src/palm/arm/shmusic.c`:
the desktop's FM mode (the game folder's own `PMDIBM.COM` on `sh_x86`, installed with
" /M8 /V1 /E1 /K", driving ymfm's YM3812 through `src/host/sh_opl.cpp`), at the desktop's level
(3/2), resampled from 49716 Hz to 44100 (linear, as the desktop's CD mode), mono 16-bit. On the
handheld Palm OS's sound thread calls the block's native stream callback (`sharmStream`, on its
own 32 KB stack; it never calls the OS), 2048 frames a buffer; in the simulator, which refuses
native callbacks, the game renders into a one-second ring at each pump and the app's 68k
callback plays it. The two threads share only a mailbox (`req`/`done`): the game loads a song's
`.M` file and sends it, and sends nothing else until the renderer has taken it, so only the
sound thread touches the driver once it plays. Songs as the desktop's `music_song`: 0, 0xFF, -1
fade (speed 0x40), `SH_SONG_STOP` stops, the same song goes on. Without `PMDIBM.COM` the game
is silent (logged), as on DOS. ymfm in the block: C++ without exceptions, RTTI, or runtime
(`shcxx.cpp`: new/delete from the arena, stubs), `-DNDEBUG`; only `ymfm_opl.cpp` is linked
(the simulator's DLL also needs `ymfm_adpcm.cpp` and `ymfm_pcm.cpp`: MSVC resolves before
dropping unused code). The block is 108 KB; the driver's memory 128 KB of the arena.
In the simulator (90 s): "music: FM", the music's peaks every 10 s 9,000-14,000, the game where
it was without music. The cost on the TX is the open question: the FM path measured 55% of it
(above), so transitions will be slower while music plays. The app refuses other handhelds than the TX, T3, T5, and LifeDrive, naming what is
missing (Palm OS 5, an XScale, Pen Input Manager 1.1 for landscape; then a 240x160 standard
screen, a card with `/SHIMAI`, and enough memory).
In the TX simulator (8 minutes, autoplay): title, New Game, the prologue's pictures, dissolves,
and text, the house, then the verb menu (LOOK/TALK/ASK/THINK) and the subject menu (YUKI/THE
OKAMURAS), no alerts. Heap 5.9 MB free at the start; arena 2560 KB.
On the TX (4 December 2026): the music plays; the title and prologue a little slower, the scenes
fine. The same day the TX showed a scene's blinking eyes over the title after QUIT GAME (the
desktop too): our players never freed the scene's animations when a game ended, as the DOS
program does (J_ADV1 0xC13:0x8F3 -> 0xCB9:0x33B); fixed in both, confirmed on both.

**Milestone 3, CD music (built 4 December 2026).** Chosen as on the desktop, by the saves'
`shimai.ini` (`/SHIMAI/Saves/<game>/shimai.ini`, a line `music=cd`; anything else, or no file,
is FM). The recordings are the desktop's (`Sisnn.mp3` and so on in the game folder),
decoded by libmad 0.15.1b (`tools/get_libmad.bat`; `FPM_ARM` in the block, `FPM_64BIT` in the
simulator's DLL; its `config.h` by hand in `src/palm/arm/mad/`) in `src/palm/arm/shcd.c`:
- **Streaming:** a song never fits in memory, so the game reads it from the card in 16 KB pieces
  at each pump into a 128 KB ring (4 s at the recordings' 256 kbit/s), through the music's own
  file (`HO_MREAD`: the app keeps it open beside the game's, which the game's loads take
  turns with). The game starts after the ID3v2 tag and marks each pass's end in the ring.
  Only the renderer decodes, on the sound thread; it never allocates (libmad is given its
  buffers; `malloc`/`calloc`/`free` in `sharm.c` only satisfy the linker).
- **As the desktop plays them:** each pass with the encoder's and decoder's delay left out at
  the start (`SH_MP3_DELAY`, 1105 frames) and the near-silence at the end (`SH_MP3_TAIL`, 94),
  so a song goes round without a gap; it goes round if its FM song does
  (`sh_pmd_song_loops`); the two channels mixed and resampled to 44100 Hz, linear. A fade stops
  it dead, as KENJI's `CDM.COM` did. A song with no recording (3SIS's `START1`, `START2`)
  plays in FM; in CD mode the FM chip is idle, not rendered, while a recording plays.
- **Checked on the PC** (`tests/palm/cd_test.sh`, the decoder against the desktop's minimp3,
  two passes of each file, fed in small uneven pieces so that it runs dry thousands of times):
  `Sis01`, `Sis12`, `Sis21`, `Sos01`, `Sos20`, `Run01`, and `Run21`, every one the same number of
  frames as the desktop's, the largest difference 1 (2 in `Run21`).
- **Memory:** the decoder and its buffers ~180 KB of the arena (CD mode only); the block is
  183 KB (libmad ~75 KB).
- **Cost:** about 10-11% of the TX (measured above) while a recording plays, against FM's 55%.
- **The renderer checked on the PC** (shmusic's CD path fed a whole file, against ffmpeg's
  decode at 44100 Hz mono): `Sos20` (44.1 kHz) the same to 78 dB; `Sis09` (48 kHz) in step
  throughout, correlation 0.998-0.999 (linear interpolation against ffmpeg's filter, as the
  desktop's). That check found the resampling step truncated ((48000 << 16) / 44100: 71331 for
  71331.97, a 32-sample drift over the song); both FM and CD now carry the remainder.
- **In the TX simulator:** `music: CD`; the start-up's `START1` and `START2` in FM, then
  `Sis01.mp3`, `Sis09.mp3` and `Sis11.mp3` from the card as the scenes change ("song ..." lines
  in the log, which say which way each song plays); FM mode unchanged.
- **The bar and the menu (SHARM_API 5):** the app's own bar in the 20-pixel strip under the
  picture (the TX's status bar can't be shown there: it only sits on the right edge in
  landscape, which would make the screen narrower than 480), a Menu button, and the music's mode
  (`drawBar`; the game tells the app its mode by `HO_BAR`). The Menu button, or the handheld's
  Menu key, opens the form's menu: Options, with Music: FM, Music: CD and About. While it is
  open the game waits and the music plays on; when it closes the screen is drawn again. A choice
  reaches the game as `HI_MUSIC_FM` or `HI_MUSIC_CD`: the game saves it in `shimai.ini` and
  plays the current song again only if it would now play differently (a song with no recording,
  like the title's `START1` and `START2`, goes on in FM untouched). In the TX simulator
  (`test_game.py --switch`): CD during `START1`/`START2` left them playing; FM at 35 s played
  `SS_01.M` in place of `Sis01.mp3`, CD at 50 s `Sis01.mp3` again; the screenshots show the menu,
  and the picture and bar redrawn after it.
  On the TX (4 December 2026): both modes as intended, no slowdown.
- **Volume:** the stream's volume is the Sound preferences' Game Sound (`sndGameVolume`,
  followed as it changes), which can only turn it down, so the music is louder than the
  desktop's before it (`shmusic.c`, `loud()`): FM x2 on the desktop's 3/2, CD x2.5, both then
  about -15.5 dB mean on 3SIS (measured over 60 s a song: FM -21 dB mean, peaks -5 to -10; the
  recordings mixed to mono -24, peaks -2 to -14). A limiter keeps the few peaks that would pass
  full scale at 31000 (the gain cut at once, back over ~0.2 s), not clipped. Confirmed on the
  TX (4 December 2026), with the shortened About text.
- **Version and About:** the app is **1.0** (`shimai.rcp`, `VERSION ID 1`; the developer's call,
  4 December 2026: it stays 1.0 through the changes before the first commit). About reads
  "Shimai Engine 1.0", "By cyberpunkgothic", the game's folder, the licence, and the music's
  parts (PMDIBM on ymfm, libmad).

**Performance: the timing build (4 December 2026).** On the TX the title and prologue are slower
with music, FM or CD (the developer). `tools/palm/timing_build.sh` makes `Shimai-timing.prc` (the
block with `-DSHIMAI_TIMING`; the simulator's DLL takes `SIM_EXTRA=-DSHIMAI_TIMING`, the block
`ARM_EXTRA`). It logs, in ms of the system's clock (100 ticks a second, summed):
- a line for each transition of 0.2 s or more: `T<style> d<its DOS time> real<what it took>`;
- one every 30 s: `30s real...`;
- each followed by `pr` (present: time/count/4-line groups scaled), `cp` (of that, the copies to
  the screen), `cd` (the recording's reads/count), `w` (waiting for the clock: time in
  `advance()` but for its presents and reads) and `x` (the rest: the engine, and what the
  sound thread and the system take while it runs).
`/SHIMAI/Saves/<game>/shimai.ini` with `music=off` plays with no music at all (any build; not in
the menu, which then can't switch: edit or delete the file), so the same run can be timed off,
in FM and in CD. In the simulator, which renders the music in the game's own pump, the
figures mean nothing.
First TX logs (FM, CD; the prologue): each style-12 dissolve, 77 ms on DOS, took 2.2-2.8 s with
FM and 1.3 s with CD, nearly all inside `advance()`, with 2 presents. The transitions come in
thousands of steps of tens of microseconds (the beam waits), and `advance()` called the app
(events, the clock: an emulated 68k round trip, ~1 ms) at every one; the music's share of the
processor slowed the round trips. Fixed: `advance()` calls the app only once the game has
caught up with the clock as last read (`P->known`). In the simulator no transition takes 0.2 s
any more (before: 260-320 ms each). On the TX (the developer): the prologue's slides now as quick as
on DOS; the fades to and from white still slow, a little smoother with no music. A fade steps
the palette, and each step makes `present()` scale and copy the whole screen (no music ~50 ms;
with music over 200 ms, while the title's steps are ~146 ms apart and the prologue's dim 2
ticks); the title's songs are FM in CD mode too. The timing build now also benchmarks a whole
screen's redraw (`tm_bench`, at the 1st and 3rd songs: as now, 32-bit stores, into the arena,
straight into the display's bitmap (`HO_SCREEN`), the copies, plain writes) and logs the
whole-screen presents and the time dropped every 30 s.
TX benchmark (ms a whole screen; no music / FM): scaling 22 / 42-52, the same into the arena or
straight into the display (memory isn't it: plain writes 1-5); 32-bit stores 27 / 57-63 (worse);
the copies to the screen (`WinCopyRectangle`) 21 / 46-56. The copies convert each pixel: the
strips were big-endian RGB565 (the 68k bitmaps' way), the display is `pixelFormat565LE`. So the
strips' format would have to change, but the 68k side may not touch a bitmap's header (the
simulator stops it with a Fatal Alert), and the header the ARM side gets through the 68k
pointer is a stand-in on the TX too (version 0): tried, given up. Instead the block now draws
straight into the display's own bitmap (`display_setup` in `shplay.c`; `HO_SCREEN`), if the
system shows what is written there: one pixel (bytes 34 12) written at the top left, copied
onto itself and read back by the system (`HO_PIXEL`, `WinGetPixelRGB`): red 2, green 17, blue
20 is little-endian (the TX simulator: yes), else the app's bitmaps as before. Each present
has the app copy the lines onto themselves (`HO_PRESENT` a2 = 1: same format, no conversion),
so the system knows they changed; after a menu or an alert (`HI_REDRAW`) the block asks for
the display's bitmap again and draws it all. API 6.
On the TX (the developer, 4 December 2026): a little less laggy, but a palette fade drawn this way shows as a
blocky wipe from left to right instead of a smooth fade (likely: in landscape the system turns
its landscape screen into the portrait panel itself, and one copy of 300 lines shows as it
goes). The timing build's benchmark then measured those copies onto themselves at 93-105 ms
a whole screen with FM, twice the app's bitmaps' (a whole redraw ~213 ms against ~126): direct
drawing removed (`HO_SCREEN`, `HO_PIXEL`, `HI_REDRAW` gone; API 5 again). The normal build with
the bitmaps and `LAG_US` (the developer): much smoother, but a fade's step still shows as a wipe from
top to bottom (DOS changes the palette at once; here each step is a whole redraw, the copy
~50 ms of the 146 with FM), "like a low-bitrate video".
**The scaler made quicker** (the developer's choice over rendering the music ahead in idle time, which
would delay its changes ~0.15 s): `scale_pal` makes, when the palette changes, a table of 256
sums for each of the three line pairs by both lines' colours, so `scale_group` reads both lines
four pixels a word at a time (one lookup a pixel pair instead of two plus two masks), and turns
each sum into big-endian RGB565 by shifts and masks (`px565`) instead of three table lookups
(the 6 KB of tables gone). The same pixels: `.tmp/scaletest/st.c` compares old and new on 60,000
random lines (white palettes, stray high bits) with no difference, and the timing build's
benchmark compares them on the handheld ("same") and times both ("old", "sc").
On the TX with FM (4 December 2026): old 41-51 ms, new 28-35 (about 30% less), "same"; the copies
unchanged at 41-47. The developer: fades "much better", satisfied. What's left is the system's
copy (big-endian bitmaps converted, which the 68k side can't avoid) and FM's share of the
processor; rendering the music ahead in idle time was offered and not wanted.
Also the game now drops lost time only past 250 ms (`LAG_US`; was 0.1 s, the desktop's): a
whole-screen redraw with FM is ~125 ms, so each of the title fade's 16 steps lost one (the
fade 4.4 s for DOS's 2.3; the TX log's "dropped").

**All the games (4 December 2026).** The block always knew the three programs (`open_game`: Sakura,
3SIS with 1.0 told apart, Runaway City); only the app had "3SIS" fixed. Now a game is any
folder in `/SHIMAI/` (not `Saves`, a name under 16 characters) holding `T_ADV1.EXE`,
`J_ADV1.EXE` or `MEI.EXE` (`scanGames`). With one, it starts; with more, a portrait list before
the screen turns (`ChooseForm`, `chooseGame`): the titles only (4 December 2026, the developer: no folders; The Three
Sisters' Story's releases as 1.0 and 1.1, told apart by `J_ADV1.EXE`'s size), in order
of title; Play/Quit, the 5-way's up/down/centre too; the last one played chosen first (the
app's preferences). About names the folder (`^1`). Runaway City's pictures and scripts are
beside its program, which `g_open` already allowed. In the simulator (`test_game.py --game
Sakura|runaway|3sister`, `--choose N`) each starts and plays its opening with FM: Sakura's
petals and frame, Runaway's opening and city, 3SIS 1.0's notice, title, and prologue (saves
SSSDATA in `Saves/3SIS-1.0/`). Runaway's songs reach the limiter (peak 31000) where the others
stay under; the limiter lowers the gain rather than clipping. TX: confirmed by the developer.

**Back to the list (4 December 2026, the developer).** A game left from its own title (END) or its QUIT
goes back to the list of games, if there is more than one; with one, or when the system closes
the app (Home, another app: `appStopped`), the app ends as before. `backToList` turns the
screen back to portrait, brings the status bar and input area back, and closes what the game
left open; the next game is a new SA_RUN in the same arena. Simulator (`test_game.py --game
3SIS --titlequit 1`: autoplay chooses the title's END, then the list's row 1 after 8 s): 3SIS
left from its title, the list in portrait with 3SIS chosen, then Season of the Sakura started
and played.

**Folder tidy (4 December 2026).** At each start the block tidies the game's folder (doc/files.md,
"The folder tidied at start-up"): HO_LIST and HO_DELETE (SHARM_API 6), a move a verified copy.
Two things the simulator showed: an open that also creates (`vfsModeCreate | vfsModeTruncate`)
leaves an empty file and fails there, so HO_OPEN's writes now make the file first
(`VFSFileCreate`) and then open it (saves had never been written in the simulator's tests);
and `VFSFileSetAttributes` refuses the 0x40 bit the simulator reports, so only hidden, system,
and archive are given back when clearing read-only. TX: confirmed by the developer.

Rules carried over from the Palm projects before: no writable globals (the core keeps all
state in structures), 16-bit `int` in the 68k part, no single allocation over 64 KB from the
68k side (pictures decoded in strips), and the heavy work (music, picture decoding, the
transitions' pixels) in the ARM part.

## Amiga 600

**Music, decided 28 November 2026 (the developer listened to previews of each choice):** FM only,
rendered on a PC by the importer, mono (the OPL2 has one output), 8-bit at 11015 Hz (Paula's
period 322; no difference was audible against 22 kHz), with **block gain**: each 20 ms block is
scaled to fill the 8 bits and played at the Paula volume (1-64) that brings it back down.
Plain 8-bit hiss was audible on louder songs ("like a type I cassette without noise
reduction"); a gain per song left a little; block gain none. About 0.66 MB a minute, about 33
MB for Sakura's music, streamed from the hard disk or a CF card, the same buffer on a left and a
right channel. Still to check in WinUAE: changing the volume exactly as Paula moves to the next
block, with no click (else a gain per song).

**First measurement, 4 December 2026: the engine on the A600's processor.** `src/core` compiles for the
68000 with vbcc 0.9 (`+aos68k -c99 -cpu=68000`) with no changes. Timed on the emulated A600
(WinUAE cycle-exact 68000 at 7 MHz, Kickstart 2.05; Interstellar Salvage's `tools/uae.py`),
the picture path as plain C (vbcc -O2), per picture:

| Picture | Size | Read (hard disk) | Decode (`sh_gra_decode`) | To 4 bitplanes (C) |
|---|---|---|---|---|
| 3SIS SB_031 | 480x296 | 20 ms | 17.2 s | 6.0 s |
| 3SIS SE_050 | 480x296 | 20 ms | 8.1 s | 6.0 s |
| Sakura SAKU_P | 640x400 | 20 ms | 29.2 s | 10.9 s |
| Sakura AE_037 | 480x296 | 40 ms | 9.9 s | 6.0 s |

(DOS on a 486: about 0.35 s a picture.) Decoding costs about 800 cycles a pixel. Assembly might
bring it to roughly 1.5-3 s a picture, still far slower than the originals. The compositor's
work (fades, dissolves, animations) is all on one byte a pixel, so every change of the screen
would need converting to planes as well. So the pictures are best treated like the music:
**converted on a PC by the importer**, into the Amiga's planar form, ready to copy to the
screen, and the effects done on the planes (blitter, copper palette). This is a design decision
for the developer, together with the screen mode and which CPU the A600 has.

**Decided 4 December 2026 (the developer):** pictures converted on the PC; the screen 640x400 interlaced
(hires, 16 colours: the games' palettes fit ECS's 12-bit colour exactly); the A600 is a stock
7 MHz 68000 (the 4 MB fast memory is on a board that sits on the CPU, not an accelerator).

**Second measurement, 4 December 2026: the compositor and the planes.** Pictures already decoded
(raw, a byte a pixel) load in 20-40 ms. The compositor (`sh_compose.c`, plain C, vbcc -O2) on
the 68000, one 480x296 Sakura picture replacing another, its own work only (waits skipped):

| Style | A600 | The original's waits |
|---|---|---|
| 4 | 23.4 s | 0.5 s |
| 5 | 27.5 s | 5.0 s |
| 6 | 75.7 s | 0.15 s |
| 7 | 20.3 s | 0.5 s |
| 8 | 5.3 s | 0.16 s |
| 9 | 35.4 s | 0.08 s |
| 10 | 10.3 s | 0.76 s |
| 11 | 16.8 s | 0.6 s |

Style 8, little more than copying lines, costs about 260 cycles a pixel (a 68000 copies in
about 4): the C works a pixel at a time with 32-bit index sums, which are library calls on a
68000. Converting a byte-a-pixel screen to bitplanes in assembly (four tables of pixel pairs,
interleaved planes; checked pixel for pixel) takes 1.45 s for 640x400 (about 0.8 s for the
480x296 scene), and that is with no screen shown: a 16-colour hires display leaves the
processor and the blitter little of the chip memory's time while the picture is drawn. Style 9
alone converts the scene 8 times. So a byte-a-pixel compositor with a conversion after it
can't come near the originals' speed on this machine.

**The plan chosen (4 December 2026, the developer: a mix of the two):** the transitions' rules stay in the
shared C (`sh_compose.c`), and every pixel goes through a small set of drawing operations
(copy a rectangle through an 8-pixel mask and the see-through colour, fill, the latched line
copy, save and restore a rectangle, glyph rows, invert, an animation frame) that each machine
supplies: byte-a-pixel on the desktop and the Palm, assembly and the blitter on planes on the
A600, with the pictures converted to planes by the importer. Steps: (1) the operations and a C
clean-up, frames identical; (2) the compositor re-timed on the A600; (3) styles 8 and 9 on the
blitter on a real 640x400 interlaced screen, timed; (4) the rest if those are close to DOS.

**Done of step 1 (4 December 2026):** the C clean-up in `sh_compose.c`: each row's start worked out
once instead of a 32-bit multiply a pixel, whole runs copied, the beam model followed line by
line (one division a copy instead of two a line; the timer chip advanced once). Checked
identical: 14 runs of all four game folders (7,000 frames: `shrender` story runs and the
player's start-up, with and without the originals' bugs) and a test driving every style 0-14
with every flag mix in both engine versions, bugs and FM timer on and off, plus drawing at the
screen's edges (1.67 million steps, old and new the same). The Palm build runs it unchanged.
Not done: the drawing operations as a separate layer, and `sh_front.c`'s own drawing (17
places that write the screen directly).

**On hold since 4 December 2026, postponed on 5 December 2026 (the developer).** Pick up at step 1's
rest. The measuring tools are in `.tmp/amiga` (local, not part of the project): `bench*.c`,
`c2p.s` (assembly chunky to interleaved planes, checked), `mkraw.py`, `run2.py` (runs a
program on the emulated A600 through Interstellar Salvage's `tools/uae.py`).
