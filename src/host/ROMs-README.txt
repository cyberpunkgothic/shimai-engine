Shimai Engine: the ROMs folder
==============================

Two of Shimai Engine's music modes play the games' music on emulated sound
hardware, and that hardware needs its own ROMs. They are Roland's and
Yamaha's, so they aren't included: copy your own dumps into the two folders
here, under exactly these names. Without them everything else still works:
the games play in FM, CD, or PC-98 (without Season of the Sakura's drums).

Keep this ROMs folder where it is, beside Shimai Engine (shimai.exe, shimai,
or Shimai.app), and restart Shimai Engine after adding ROMs.


SC-55mk2/   the Roland SC-55mk2, for GS music (the games' MIDI files)
-----------------------------------------------------------------------

  rom1.bin        32 KB    program ROM (R15199858, for the H8/532)
  rom2.bin       512 KB    program ROM (R00233567)
  rom_sm.bin       4 KB    the sub-processor's ROM (R15199880, M37450)
  waverom1.bin     2 MB    wave ROM (R15209359)
  waverom2.bin     1 MB    wave ROM (R15279813)

These are the names the Nuked-SC55 emulator uses. GS mode is offered only
when all five are here. GS emulates the whole module as it plays, which
needs a reasonably fast processor: on low-powered computers the music
stutters, so use FM, PC-98, or CD on those.


YM2608/     the Yamaha YM2608 (OPNA), for PC-98 music
------------------------------------------------------

  ym2608_adpcm_rom.bin   8 KB   the chip's built-in rhythm ROM (drum samples)

Only Season of the Sakura's PC-98 songs use it, for their drums; without it
they play without drums. The Three Sisters' Story and Runaway City don't need
it.


Checking your copies (SHA-256 of the known good dumps)
------------------------------------------------------

  rom1.bin
      8a1eb33c7599b746c0c50283e4349a1bb1773b5c0ec0e9661219bf6c067d2042
  rom2.bin
      a4c9fd821059054c7e7681d61f49ce6f42ed2fe407a7ec1ba0dfdc9722582ce0
  rom_sm.bin
      b0b5f865a403f7308b4be8d0ed3ba2ed1c22db881b8a8326769dea222f6431d8
  waverom1.bin
      c6429e21b9b3a02fbd68ef0b2053668433bee0bccd537a71841bc70b8874243b
  waverom2.bin
      5b753f6cef4cfc7fcafe1430fecbb94a739b874e55356246a46abe24097ee491
  ym2608_adpcm_rom.bin
      53afd0fa9c62eda3e2be939e23f3adf48a2af8ad37bb1640261726c5d5adeba8

MANUAL.txt ("Music") says more about each music mode and what it needs.
