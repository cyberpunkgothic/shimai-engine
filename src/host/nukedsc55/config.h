/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: Nuked-SC55's build settings, which its CMake build writes from
 * src/backend/config.h.in; build.bat builds the emulator without CMake, so they are given
 * here (release 0.7.0, the new instruction decoder on, no ASIO). */
#pragma once

#define NUKED_ENABLE_ASIO     0
#define NUKED_ENABLE_DECODER2 1

#define NUKED_VERSION "0.7.0"
#define NUKED_SOURCE  "Shimai Engine"

#define NUKED_VERSION_MAJOR 0
#define NUKED_VERSION_MINOR 7
#define NUKED_VERSION_PATCH 0

#include <cstdio>

void Cfg_WriteVersionInfo(FILE* file);
