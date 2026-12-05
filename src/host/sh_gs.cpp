// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
// Shimai Engine: the SC-55mk2 on Nuked-SC55.  See sh_gs.h.
#include "sh_gs.h"
#include "emu.h"
#include "rom_io.h"
#include <new>

struct sh_gs {
    Emulator   emu;
    RomsetInfo roms;
    uint64_t   ns;                 // the module's time since power-on
    sh_s16    *out;                // where run() puts frames
    sh_u32     got, max;
};

// The renderer's 16-bit form of a frame (Normalize in Nuked-SC55's audio.h)
static void sample(void *ud, const AudioFrame<int32_t> &f)
{
    sh_gs *g = (sh_gs *)ud;
    AudioFrame<int16_t> o;
    if (!g->out || g->got >= g->max) return;
    Normalize(f, o);
    g->out[g->got * 2] = o.left;
    g->out[g->got * 2 + 1] = o.right;
    g->got++;
}

extern "C" sh_gs *sh_gs_new(const char *romdir)
{
    sh_gs *g = new (std::nothrow) sh_gs();
    RomLocationSet mask{};
    RomLoadStatusSet loaded{};
    RomCompletionStatusSet present{};   // must be given: 0.7.0 writes to it unchecked
    if (!g) return nullptr;
    mask.fill(true);
    SetRomsetFilenames(g->roms, romdir, Romset::MK2, mask);
    if (!IsCompleteRomset(g->roms, Romset::MK2, &present) || !LoadRomset(g->roms, &loaded) ||
        !g->emu.Init({}) || !g->emu.LoadRoms(Romset::MK2, g->roms)) {
        delete g;
        return nullptr;
    }
    g->emu.Reset();
    g->emu.GetPCM().enable_oversampling = true;
    g->emu.SetSampleCallback(sample, g);
    g->ns = 0;
    g->out = nullptr;
    return g;
}

extern "C" void sh_gs_free(sh_gs *g) { delete g; }

extern "C" void sh_gs_boot(sh_gs *g, int renderer)
{
    long n = renderer ? SH_GS_BOOT_STEPS_REF : SH_GS_BOOT_STEPS;
    g->emu.PostSystemReset(EMU_SystemReset::GS_RESET);   // as the renderer, for the mk2's firmware
    for (long i = 0; i < n; i++) g->emu.Step();
    g->ns = 0;
}

extern "C" void sh_gs_midi(sh_gs *g, const sh_u8 *data, sh_u32 n)
{
    g->emu.PostMIDI(std::span<const uint8_t>(data, n));
}

extern "C" sh_u32 sh_gs_run(sh_gs *g, uint64_t until_ns, sh_s16 *out, sh_u32 max)
{
    g->out = out;
    g->got = 0;
    g->max = max;
    while (g->ns < until_ns && g->got < max) {   // a step makes a frame at most
        g->emu.Step();
        g->ns += SH_GS_STEP_NS;
    }
    g->out = nullptr;
    return g->got;
}

extern "C" uint64_t sh_gs_time(const sh_gs *g) { return g->ns; }
