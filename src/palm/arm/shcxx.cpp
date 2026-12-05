// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
// Shimai Engine for the Palm: what C++ code (ymfm, through src/host/sh_opl.cpp) needs of a
// runtime in the ARM block, which has none: new and delete from the block's arena (shplay.c
// sets shcxx_arena first), and the few calls GCC makes by itself.  Built without exceptions,
// RTTI, or thread-safe statics.  (Not in the simulator's DLL, which has the C runtime.)
#include <stddef.h>
extern "C" {
#include "shmem.h"
shm_arena *shcxx_arena;
}

void *operator new(size_t n) { return shcxx_arena ? shm_alloc(shcxx_arena, (sh_u32)n) : 0; }
void *operator new[](size_t n) { return operator new(n); }
void operator delete(void *p) noexcept { if (shcxx_arena) shm_free(shcxx_arena, p); }
void operator delete[](void *p) noexcept { operator delete(p); }
void operator delete(void *p, size_t) noexcept { operator delete(p); }
void operator delete[](void *p, size_t) noexcept { operator delete(p); }

extern "C" {
void *__dso_handle = 0;
int __aeabi_atexit(void *, void (*)(void *), void *) { return 0; }   // (nothing is ever torn down)
int __cxa_atexit(void (*)(void *), void *, void *) { return 0; }
void __cxa_pure_virtual(void) { for (;;) {} }
}

// what libstdc++'s headers call when a container would throw (never, as the code is used)
namespace std {
void __throw_length_error(const char *) { for (;;) {} }
void __throw_bad_alloc(void) { for (;;) {} }
void __throw_bad_array_new_length(void) { for (;;) {} }
void __throw_out_of_range_fmt(const char *, ...) { for (;;) {} }
void __throw_logic_error(const char *) { for (;;) {} }
}
