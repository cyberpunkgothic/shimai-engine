/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
// Shimai Engine: the YM3812 through ymfm.  See sh_opl.h.
#include "sh_opl.h"
#include "ymfm_opl.h"

struct sh_opl {
    ymfm::ymfm_interface intf;      // no timers or IRQs needed: sh_pmd answers the status
    ymfm::ym3812 chip;
    sh_opl() : chip(intf) { chip.reset(); }
};

extern "C" sh_opl *sh_opl_new(void) { return new sh_opl(); }
extern "C" void sh_opl_free(sh_opl *o) { delete o; }
extern "C" void sh_opl_reset(sh_opl *o) { o->chip.reset(); }

extern "C" void sh_opl_write(sh_opl *o, sh_u8 reg, sh_u8 val)
{
    o->chip.write_address(reg);
    o->chip.write_data(val);
}

extern "C" void sh_opl_render(sh_opl *o, sh_s16 *out, sh_u32 n)
{
    ymfm::ym3812::output_data d;
    for (sh_u32 i = 0; i < n; i++) {
        o->chip.generate(&d);
        int32_t v = d.data[0];
        out[i] = (sh_s16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}

extern "C" void sh_opl_render_cb(void *ctx, sh_s16 *out, sh_u32 n)
{
    sh_opl_render((sh_opl *)ctx, out, n);
}
