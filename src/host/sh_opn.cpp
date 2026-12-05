/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
// Shimai Engine: the YM2203 / YM2608 through ymfm.  See sh_opn.h.
#include "sh_opn.h"
#include "ymfm_opn.h"

// The chip's clock, counted in its input clocks: the timers and the busy flag run on it
struct opn_intf : ymfm::ymfm_interface {
    int64_t timer[2] = { -1, -1 };     // clocks until each timer expires; -1 stopped
    uint64_t now = 0, busy_end = 0;
    bool irq = false;
    const sh_u8 *rom = nullptr;
    sh_u32 rom_len = 0;
    void ymfm_set_timer(uint32_t t, int32_t clocks) override { if (t < 2) timer[t] = clocks < 0 ? -1 : clocks; }
    // busy after a data write: Yamaha's 83 clocks of the chip's master clock (ymfm counts
    // 32 prescaled cycles, 192 clocks; NAX, which worked on the boards, waits less than that
    // before it checks the chip is there)
    void ymfm_set_busy_end(uint32_t clocks) override { busy_end = now + (clocks > 83 ? 83 : clocks); }
    bool ymfm_is_busy() override { return now < busy_end; }
    void ymfm_update_irq(bool asserted) override { irq = asserted; }
    uint8_t ymfm_external_read(ymfm::access_class type, uint32_t a) override
    {
        return type == ymfm::ACCESS_ADPCM_A && a < rom_len ? rom[a] : 0;
    }
    // the clocks of one output frame go by: the timers count down, and expire in it
    void advance(uint32_t clocks)
    {
        for (int t = 0; t < 2; t++) {
            if (timer[t] < 0) continue;
            timer[t] -= clocks;
            if (timer[t] <= 0) {
                int64_t over = timer[t];
                timer[t] = -1;
                m_engine->engine_timer_expired(t);          // sets it again if it runs on
                if (timer[t] >= 0) timer[t] += over;
            }
        }
        now += clocks;
    }
};

struct sh_opn {
    int type;
    opn_intf intf;
    ymfm::ym2203 *a = nullptr;
    ymfm::ym2608 *b = nullptr;
    uint32_t clocks_per_frame, per_frame;   // input clocks, and the chip's samples, a frame
};

extern "C" sh_opn *sh_opn_new(int type, const sh_u8 *rom, sh_u32 rom_len)
{
    sh_opn *o = new sh_opn();
    o->type = type;
    o->intf.rom = rom; o->intf.rom_len = rom_len;
    if (type == SH_OPN_2608) {
        o->b = new ymfm::ym2608(o->intf);
        o->b->set_fidelity(ymfm::OPN_FIDELITY_MIN);
        o->b->reset();
        o->clocks_per_frame = 144;
        o->per_frame = 144 / (7987200 / o->b->sample_rate(7987200));
    } else {
        o->a = new ymfm::ym2203(o->intf);
        o->a->set_fidelity(ymfm::OPN_FIDELITY_MIN);
        o->a->reset();
        o->clocks_per_frame = 72;
        o->per_frame = 72 / (3993600 / o->a->sample_rate(3993600));
    }
    return o;
}

extern "C" void sh_opn_free(sh_opn *o)
{
    if (!o) return;
    delete o->a;
    delete o->b;
    delete o;
}

extern "C" void sh_opn_write(sh_opn *o, int offset, sh_u8 v)
{
    if (o->b) o->b->write((uint32_t)offset & 3, v);
    else if (offset < 2) o->a->write((uint32_t)offset, v);
}

extern "C" sh_u8 sh_opn_read(sh_opn *o, int offset)
{
    if (o->b) return o->b->read((uint32_t)offset & 3);
    return offset < 2 ? o->a->read((uint32_t)offset) : 0xFF;
}

extern "C" int sh_opn_irq(const sh_opn *o) { return o->intf.irq; }

static sh_s16 clip(int32_t v) { return (sh_s16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }

extern "C" sh_u32 sh_opn_render(sh_opn *o, sh_s16 *out, sh_u32 n)
{
    sh_u32 i, k;
    for (i = 0; i < n; i++) {
        int32_t l = 0, r = 0;
        bool was = o->intf.irq;
        o->intf.advance(o->clocks_per_frame);
        if (o->b) {
            ymfm::ym2608::output_data d;
            for (k = 0; k < o->per_frame; k++) {
                o->b->generate(&d);
                // the 86's balance: the chip's digital output (FM, rhythm, ADPCM, mixed
                // inside the YM2608) against its SSG, an analogue output the board mixes in,
                // measured against DOSBox-X's 86 (NAX 6.26, SK_02.O, third-octave bands: the
                // SSG about 2.8 times quieter than on the 26K), at the level where Season of
                // the Sakura's loudest song (SK_06.O) peaks at about 25,200
                l += d.data[0] * 6 / 5 + d.data[2] * 21 / 160;
                r += d.data[1] * 6 / 5 + d.data[2] * 21 / 160;
            }
        } else {
            ymfm::ym2203::output_data d;
            for (k = 0; k < o->per_frame; k++) {
                o->a->generate(&d);
                // the 26K's balance of FM and SSG, measured against DOSBox-X's (NAX's
                // SS_01.O, fitted over third-octave bands: the FM 2, each SSG channel 21/32),
                // at half DOSBox-X's level, where no song clips (its loudest, SS_06.O, peaks
                // at 25,600)
                l += d.data[0] + (d.data[1] + d.data[2] + d.data[3]) * 21 / 64;
            }
            r = l;
        }
        out[2 * i] = clip(l / (int32_t)o->per_frame);
        out[2 * i + 1] = clip(r / (int32_t)o->per_frame);
        if (!was && o->intf.irq) return i + 1;
    }
    return n;
}
