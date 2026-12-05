# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE.
# Shimai Engine desktop build for Linux and macOS (GNU make; build.bat is Windows'):
#   build/linux/ or build/macos/: shimai (the player, needs SDL2), shtool, shcon, shrender,
#   shmusic, with the files the player keeps beside it.
# Needs: a C and C++ compiler (GCC 13 or Clang 16, or later: Nuked-SC55 is C++23), SDL2's
# development files (sdl2-config, or pkg-config's sdl2), and ymfm, Nuked-SC55, and minimp3 in third_party/
# (tools/get_deps.sh fetches the same versions as tools\get_*.bat).
#   make            build everything        make clean      remove build/<system>/ and its objects
#   make SDL2_CONFIG=/path/to/sdl2-config   another SDL2

UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
  SYS := macos
else
  SYS := linux
endif
OUT := build/$(SYS)
OBJ := build/obj-$(SYS)

# sdl2-config, or else pkg-config (Homebrew's sdl2 is now sdl2-compat, SDL2 over SDL3)
SDL2_CONFIG ?= $(shell command -v sdl2-config >/dev/null 2>&1 && echo sdl2-config || echo pkg-config sdl2)
SDL_CFLAGS := $(shell $(SDL2_CONFIG) --cflags)
SDL_LIBS := $(shell $(SDL2_CONFIG) --libs)

CC ?= cc
CXX ?= c++
CFLAGS ?= -O2
CXXFLAGS ?= -O2
WARN := -Wall -Wno-unused-function
# each object's headers (.d files), so changing a header rebuilds what uses it
DEP := -MMD -MP
CFLAGS_ALL := $(CFLAGS) $(WARN) -std=gnu99 -Isrc/core $(DEP)
NSC := third_party/nukedsc55/src/backend

CORE := $(addprefix src/core/,sh_gra.c sh_script.c sh_vm.c sh_petals.c sh_compose.c sh_front.c \
	sh_x86.c sh_pmd.c sh_nax.c sh_clean.c sh_fix.c)
YMFM := $(addprefix third_party/ymfm/src/,ymfm_opl.cpp ymfm_opn.cpp ymfm_adpcm.cpp ymfm_misc.cpp \
	ymfm_pcm.cpp ymfm_ssg.cpp)
NSC_SRC := $(wildcard $(NSC)/*.cpp) $(wildcard $(NSC)/decoder2/*.cpp)

core_o = $(patsubst %.c,$(OBJ)/%.o,$(CORE))
host_o = $(OBJ)/src/host/sh_files.o $(OBJ)/src/host/sh_tidy.o
music_o = $(OBJ)/src/host/sh_music.o $(OBJ)/src/host/sh_smf.o $(OBJ)/src/host/sh_mp3.o \
	$(OBJ)/src/host/sh_opl.o $(OBJ)/src/host/sh_opn.o $(OBJ)/src/host/sh_gs.o \
	$(patsubst %.cpp,$(OBJ)/%.o,$(YMFM)) $(patsubst %.cpp,$(OBJ)/%.o,$(NSC_SRC)) \
	$(OBJ)/$(NSC)/sha/sha224-256.o
player_o = $(OBJ)/src/host/sdl/shimai.o $(OBJ)/src/host/sdl/shimai_list.o $(OBJ)/src/host/sdl/shimai_logo.o

PROGRAMS := $(OUT)/shimai $(OUT)/shtool $(OUT)/shcon $(OUT)/shrender $(OUT)/shmusic

all: deps-check $(PROGRAMS) files
	@echo "Built: $(PROGRAMS)"

deps-check:
	@test -f third_party/ymfm/src/ymfm_opl.h || { echo "ymfm missing: run tools/get_deps.sh"; exit 1; }
	@test -f $(NSC)/emu.h || { echo "Nuked-SC55 missing: run tools/get_deps.sh"; exit 1; }
	@test -f third_party/minimp3/minimp3_ex.h || { echo "minimp3 missing: run tools/get_deps.sh"; exit 1; }
	@test -n "$(SDL_LIBS)" || { echo "SDL2 missing: install its development files (sdl2-config or pkg-config sdl2)"; exit 1; }

# ---- the programs ----

$(PROGRAMS): | $(OUT)
$(OUT):
	mkdir -p $@

$(OUT)/shtool: $(OBJ)/src/tools/shtool.o $(core_o) $(OBJ)/src/host/sh_tidy.o
	$(CC) -o $@ $^ -lm
$(OUT)/shcon: $(OBJ)/src/tools/shcon.o $(core_o)
	$(CC) -o $@ $^ -lm
$(OUT)/shrender: $(OBJ)/src/tools/shrender.o $(core_o) $(host_o)
	$(CC) -o $@ $^ -lm
$(OUT)/shmusic: $(OBJ)/src/tools/shmusic.o $(core_o) $(music_o)
	$(CXX) -o $@ $^ -lm -lpthread
$(OUT)/shimai: $(player_o) $(core_o) $(host_o) $(music_o)
	$(CXX) -o $@ $^ $(SDL_LIBS) -lm -lpthread

# the files the player keeps beside it
files: $(OUT)/shimai
	mkdir -p $(OUT)/Logo $(OUT)/NAX $(OUT)/Games $(OUT)/ROMs/SC-55mk2 $(OUT)/ROMs/YM2608
	cp src/host/ROMs-README.txt $(OUT)/ROMs/README.txt
	cp third_party/pmdibm/PMDIBM.COM third_party/jast/JAST.FNT $(OUT)/
	cp third_party/jast/logo/* $(OUT)/Logo/
	cp third_party/nax/NAX406.COM third_party/nax/NAX626.COM $(OUT)/NAX/
	if [ -f MANUAL.txt ]; then cp MANUAL.txt $(OUT)/; fi

# ---- compiling ----

$(OBJ)/src/core/%.o: src/core/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_ALL) -c -o $@ $<
$(OBJ)/src/tools/%.o: src/tools/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_ALL) -Isrc/host -c -o $@ $<
$(OBJ)/src/host/sdl/%.o: src/host/sdl/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_ALL) -Isrc/host $(SDL_CFLAGS) -c -o $@ $<
$(OBJ)/src/host/sh_mp3.o: src/host/sh_mp3.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_ALL) -Ithird_party/minimp3 -c -o $@ $<
$(OBJ)/src/host/%.o: src/host/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_ALL) -c -o $@ $<
$(OBJ)/src/host/sh_gs.o: src/host/sh_gs.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEP) -std=c++2b -Isrc/core -Isrc/host/nukedsc55 -I$(NSC) -c -o $@ $<
$(OBJ)/src/host/%.o: src/host/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEP) -std=c++14 -Isrc/core -Ithird_party/ymfm/src -c -o $@ $<
$(OBJ)/third_party/ymfm/%.o: third_party/ymfm/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEP) -std=c++14 -c -o $@ $<
$(OBJ)/$(NSC)/%.o: $(NSC)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEP) -std=c++2b -Isrc/host/nukedsc55 -I$(NSC) -c -o $@ $<
$(OBJ)/$(NSC)/sha/%.o: $(NSC)/sha/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

-include $(shell find $(OBJ) -name '*.d' 2>/dev/null)

clean:
	rm -rf $(OUT) $(OBJ)

.PHONY: all deps-check files clean
