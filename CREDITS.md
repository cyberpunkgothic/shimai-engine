# Credits

Shimai Engine is written from scratch. It contains no code from any of the projects below;
they are thanked here for the knowledge they shared.

- **SuperSakura**, the open-source (GPL-3) reimplementation of these games: its published
  notes on the picture, script and animation formats were the starting point for our own
  reading of the files. Where our findings differ, `doc/formats.md` says so. Shimai Engine
  is a separate project because its aim is narrower: a plain drop-in replacement for the
  DOS programs, with no enhancements beyond compatibility and portability (see `README.md`).
- **The Pi picture format specification** (mooncore.eu, "Pi" by Yanagisawa), which the
  picture decoder follows.
- **JAST USA**, who brought these games to English-speaking players. All games, names and
  trademarks belong to their owners; Shimai Engine ships no game data, and you need your own
  copies of the games to play.

Built with **SDL2** (zlib licence) on the desktop; SDL2 is fetched at build time, not part of
this repository.
