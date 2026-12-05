# NAX 4.06S23 and NAX III DSP 6.26, by Packen Software

NAX is the PC-98 music driver (with MUAP98) by Packen Software. The three games' PC-98
releases play their music with it: The Three Sisters' Story and Runaway City with NAX
4.06S23 on the PC-9801-26K's YM2203, Season of the Sakura with NAX III DSP 6.26 on the
PC-9801-86's YM2608. Shimai Engine's PC-98 music mode runs it, unchanged, on its own 8086
interpreter, in a small imitation of a PC-98 (`src/core/sh_nax.c`).

**Copyright:** Packen Software (1990-1993, 1990-1995). NAX is not covered by Shimai Engine's
licence (GPL-2.0 or later); it is a separate program, included under Packen Software's own
terms below. Shimai Engine does not link it: it runs it as a DOS program, as an emulator
would.

**Files** (both byte for byte as the games' PC-98 releases ship them, renamed from `NAX.COM`):

- `NAX406.COM`: NAX 4.06S23, from The Three Sisters' Story's (三姉妹物語) PC-98 disks;
  Runaway City's (迷走都市) is identical. SHA-256
  `68aef53504698f8ad34240cd8e179ff2c90e61f7f50209a48ce9f69e6c3c9b6d`.
- `NAX626.COM`: NAX III DSP 6.26, from Season of the Sakura's (櫻の季節) PC-98 disks. SHA-256
  `cb9e30983190e5c3d4a49de0cde81e21a97e4f50d55ee816a56e9b74e98ffae6`.
- `NOTICE.md`: this file.

**Packen Software's terms**, as both programs state them when they start:

> Public copy & use free

NAX III DSP 6.26 adds, in its own text:

> ★この音楽ドライバは無申請でご自由に営利目的販売ソフトウェアに組み込んで使用することができます

(translated: "This music driver may be built into software sold for profit, and used,
freely and without asking permission.")
