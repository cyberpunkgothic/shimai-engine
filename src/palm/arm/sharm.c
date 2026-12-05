/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the ARM block's entry (see sharm_api.h).  The player itself is
 * shplay.c. */
#include "sharm_api.h"
#include "shplay.h"
#include "shmusic.h"

#if !defined(SHARM_DLL)
/* ---------------------------------------------------------------- what the C library would give
 * GCC calls these itself (struct copies, clearing); nothing else of a C library is used. */
__attribute__((optimize("no-tree-loop-distribute-patterns")))
void *memset(void *dst, int c, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    while (n--) *d++ = (unsigned char)c;
    return dst;
}

__attribute__((optimize("no-tree-loop-distribute-patterns")))
void *memcpy(void *dst, const void *src, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    while (n--) *d++ = *s++;
    return dst;
}

__attribute__((optimize("no-tree-loop-distribute-patterns")))
void *memmove(void *dst, const void *src, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    if (d < s) while (n--) *d++ = *s++;
    else { d += n; s += n; while (n--) *--d = *--s; }
    return dst;
}

/* libmad allocates its buffers only when it hasn't been given them, and shcd.c always gives
 * them (no allocating on the Sound Manager's thread): these only satisfy the linker. */
void *malloc(unsigned long n) { (void)n; return 0; }
void *calloc(unsigned long n, unsigned long k) { (void)n; (void)k; return 0; }
void free(void *p) { (void)p; }

/* ---------------------------------------------------------------- the block's own stack
 * The stack Palm OS gives native code is small (the SID player's core crashed the Tungsten E2
 * on it), so the entry moves onto one of its own first: save sp, switch, call, switch back.
 * (As the SID player's sidcore.cpp.)  64 KB: the whole player runs on it.  It is in the bss,
 * which the loader zeroes. */
#define SHARM_STACK 65536
unsigned long long sharm_stack[SHARM_STACK / 8];          /* (8-byte aligned) */
/* The calls back into the 68k app (call68KFuncP) go through sharm_call68k, which goes back to
 * the system's stack first: the 68k app and the OS it calls run on whatever stack the call is
 * made on, and the first test on the TX crashed (and reset) on the first call back made from
 * the block's own.  The system's stack pointer at the entry, and the real call68KFuncP. */
void *sharm_os_sp, *sharm_os_call68k;
unsigned long sharmMain(const void *emul, void *user, void *call68k);
unsigned long sharm_call68k(const void *emul, unsigned long fn, const void *args, unsigned long size);
__asm__(
    "	.section .entry,\"ax\",%progbits\n"
    "	.global sharmEntry\n"
    "	.type sharmEntry, %function\n"
    "sharmEntry:\n"
    "	push	{r4, lr}\n"
    "	mov	r4, sp\n"
    "	ldr	ip, 2f\n"
    "	str	sp, [ip]\n"                /* sharm_os_sp */
    "	ldr	ip, 1f\n"
    "	add	sp, ip, #65536\n"          /* (SHARM_STACK) its top */
    "	bl	sharmMain\n"
    "	mov	sp, r4\n"
    "	pop	{r4, lr}\n"
    "	bx	lr\n"
    "	.global sharm_call68k\n"
    "	.type sharm_call68k, %function\n"
    "sharm_call68k:\n"                 /* (r0-r3 passed on as they are) */
    "	push	{r4, lr}\n"
    "	mov	r4, sp\n"
    "	ldr	ip, 2f\n"
    "	ldr	sp, [ip]\n"                /* below the entry's frame on the system's stack */
    "	ldr	ip, 3f\n"
    "	ldr	ip, [ip]\n"
    "	blx	ip\n"
    "	mov	sp, r4\n"
    "	pop	{r4, lr}\n"
    "	bx	lr\n"
    "1:	.word	sharm_stack\n"
    "2:	.word	sharm_os_sp\n"
    "3:	.word	sharm_os_call68k\n"
    "	.previous\n");

/* ---------------------------------------------------------------- the music's stream callback
 * SndStreamCreate(..., armNative = true) calls this from the Sound Manager's thread for each
 * buffer, while the game runs on in the app's: its own stack (32 KB) too.  Arguments native.
 * It never calls back into the app or the OS. */
#define SHARM_SSTACK 32768
unsigned long long sharm_sstack[SHARM_SSTACK / 8];
long sharmStreamMain(void *user, unsigned long channel, void *buffer, unsigned long frames)
{
    (void)channel;
    shmus_render((shmus *)user, (sh_s16 *)buffer, frames);
    return 0;
}
__asm__(
    "	.text\n"
    "	.global sharmStream\n"
    "	.type sharmStream, %function\n"
    "sharmStream:\n"                   /* (r0-r3 passed on as they are) */
    "	push	{r4, lr}\n"
    "	mov	r4, sp\n"
    "	ldr	ip, 1f\n"
    "	add	sp, ip, #32768\n"          /* (SHARM_SSTACK) its top */
    "	bl	sharmStreamMain\n"
    "	mov	sp, r4\n"
    "	pop	{r4, lr}\n"
    "	bx	lr\n"
    "1:	.word	sharm_sstack\n");
#endif

#if defined(SHARM_DLL)
__declspec(dllexport) unsigned long sharmEntry(const void *emul, void *user, void *call68k)
#else
unsigned long sharmMain(const void *emul, void *user, void *call68k)
#endif
{
    ShArmCall *call = (ShArmCall *)user;
    unsigned long *a = call->a;
    call->result = SA_OK;
    switch (call->cmd) {
    case SA_INFO:
        a[0] = SHARM_API;
        break;
    case SA_RUN: {
        unsigned long peak = 0, size = 0;
        if (!a[0] || !call68k) { call->result = SA_ERR_ARGS; break; }
#if !defined(SHARM_DLL)
        sharm_os_call68k = call68k;
        call68k = (void *)sharm_call68k;
#endif
        call->result = (unsigned long)shp_run((const ShArmRun *)a[0], emul, (sh_call68k)call68k,
                                              &peak, &size);
        a[0] = peak;
        a[1] = size;
        break;
    }
    default:
        call->result = SA_ERR_COMMAND;
    }
    return call->result;
}
