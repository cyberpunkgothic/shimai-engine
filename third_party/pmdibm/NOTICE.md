# PMDIBM 4.6a, by M. Kajihara (KAJA)

PMDIBM is the IBM PC (AdLib / Sound Blaster, YM3812) version of PMD, the music driver by
M. Kajihara (KAJA, 梶原正裕). The three games' DOS releases play their FM music with it, and
Shimai Engine runs it, unchanged, on its own 8086 interpreter (`src/core/sh_pmd.c`).

**Copyright:** M. Kajihara (KAJA). PMDIBM is not covered by Shimai Engine's licence (GPL-2.0
or later); it is a separate program, included under KAJA's own terms below. Shimai Engine
does not link it: it runs it as a DOS program, as an emulator would.

**Source:** KAJA's site, <http://www5.airnet.ne.jp/kajapon/tool.html>, "PMDIBM/PMDL v4.6a
Source" (`dat/pmdibm46a_s.zip`), released with the source of PMD, MC and PMP on 2019-12-25.
Every file here is as in that archive, byte for byte, except these, which are not KAJA's:

- `readme_2019.txt`: KAJA's readme from the same release (`dat/PMD_MC_PMP_source.zip`),
  byte for byte (Shift JIS).
- `PMDIBM.COM`: assembled from this source by `tools\build_pmdibm.bat` with JWasm and
  `tools\shpmdibm.asm` (KAJA used SLR Systems' OPTASM). It is byte for byte the
  `PMDIBM.COM` the three games ship (SHA-256
  `18680fcf9a1ff80e1abec1676ac68d814f588dfc71798baa4fa4c34c4d806a8a`).
- `NOTICE.md`: this file.

**KAJA's terms** (`readme_2019.txt`, translated):

> To mark 30 years since I started developing PMD in 1989, I am releasing the full source of
> PMD (the driver), MC (the compiler) and PMP (the player), which has been requested
> especially often from abroad.
>
> I used SLR Systems' "OPTASM" to assemble it. […]
>
> I do not give up my copyright on the source, but you are free to use it as you like. In
> fact, if anyone has an idea for reusing something this old now, please do use it.
>
> — 2019/12/25, M. Kajihara (KAJA)

The original:

> ソースについての著作権は放棄しませんが、ご自由に使って頂いて構いません。
> むしろこんな古いものを今何か再利用するアイデアがあるようでしたら、
> ぜひ利用してやってください。

**KAJA's permission for Shimai Engine** (on X,
<https://x.com/kajaponn/status/2128910943426130103>). Shimai Engine's developer asked, on
27 November 2026:

> Hi KAJA-san! I'm making a free, open-source (GPL) engine that runs JAST USA's DOS visual
> novels on modern PCs. May I please include PMDIBM.COM, built unchanged from your released
> v4.6a source, with your copyright notice? Thank you.

KAJA (梶原正裕 / KAJA, @kajaponn) replied, on 4 December 2026:

> Sure! feel free to use :)
