/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* libmad's config.h (its configure script's, by hand) for the Palm's ARM block, the
 * simulator's DLL, and the PC test (tests/palm/cd_test.c).  The fixed-point code is chosen on
 * the command line: FPM_ARM on the handheld, FPM_64BIT elsewhere. */
#define SIZEOF_INT 4
#if defined(__SIZEOF_LONG__)
# define SIZEOF_LONG __SIZEOF_LONG__
#else
# define SIZEOF_LONG 4
#endif
#define SIZEOF_LONG_LONG 8
#define HAVE_ASSERT_H 1
#define HAVE_LIMITS_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
