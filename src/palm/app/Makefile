# SPDX-License-Identifier: GPL-2.0-or-later
# Shimai Engine for the Palm: the 68k app (run in WSL; tools/palm/palm_build.sh runs everything
# in order).  Dmitry Grinberg's GCC 9.1 for Palm OS + PilRC 3.3 (palm2000 dev package v3), as
# the SID player.
PALMDEV  ?= $(HOME)/palmdev/palmdev_V3/buildtools
TOOLCHAIN = $(PALMDEV)/toolchain/bin
SDK       = $(PALMDEV)/palm-os-sdk-master/sdk-5r3/include
PILRC     = $(PALMDEV)/pilrc3_3_unofficial/bin/pilrc
CC        = $(TOOLCHAIN)/m68k-none-elf-gcc
OBJCOPY   = $(TOOLCHAIN)/m68k-none-elf-objcopy
OBJDUMP   = $(TOOLCHAIN)/m68k-none-elf-objdump
NM        = $(TOOLCHAIN)/m68k-none-elf-nm

APP      = Shimai
NAME     = Shimai
CREATOR  = ShmE
OUT      = ../../../build/palm/app
RES      = ../../../build/palm/res
# -fcall-used-d2: Palm OS system calls may change d2 (selector traps load it).
OPT     ?= -Os
COMMON   = -Wno-multichar -funsafe-math-optimizations $(OPT) -fcall-used-d2 -m68000 -mno-align-int -mpcrel -fpic -fshort-enums -mshort
WARN     = -Wall -Wno-unused-parameter -Wno-old-style-declaration -Wno-unused-function -Wno-switch
CFLAGS   = $(WARN) $(COMMON) $(EXTRA) -I. -I../arm -ffunction-sections -fdata-sections
LDFLAGS  = $(WARN) $(COMMON) -Wl,--gc-sections -Wl,-T linker.lkr
INCS     = -isystem$(SDK) -isystem$(SDK)/Core -isystem$(SDK)/Core/Hardware -isystem$(SDK)/Core/System \
           -isystem$(SDK)/Core/UI -isystem$(SDK)/Dynamic -isystem$(SDK)/Libraries \
           -isystem$(SDK)/Libraries/PalmOSGlue -isystem$(SDK)/Extensions/ExpansionMgr

$(OUT)/$(APP).prc: $(OUT)/code0001.bin shimai.rcp resource.h $(RES)/core.rcp $(RES)/icon.rcp $(wildcard $(RES)/icon_*.bmp)
	cp $(RES)/armc*.bin resource.h $(OUT)/
	@# the launcher's icon (tools/palm/palm_icon.py made it, from art/SAKU.ICO)
	rm -f $(OUT)/icon_*.bmp
	cp $(RES)/icon_*.bmp $(OUT)/
	cat shimai.rcp $(RES)/core.rcp $(RES)/icon.rcp > $(OUT)/all.rcp
	cd $(OUT) && $(PILRC) -q -ro -o $(APP).prc -creator $(CREATOR) -type appl -name "$(NAME)" all.rcp

$(OUT)/code0001.bin: $(OUT)/main.elf
	@# Palm OS loads the code anywhere: an absolute jsr/jmp into it (as libgcc's helpers do)
	@# would crash.  main.c supplies its own __udivsi3/__umodsi3/__mulsi3.
	@if $(OBJDUMP) -d $< | grep -E "(jsr|jmp) [0-9a-f]{8} <"; then echo "absolute jump in code: see above"; exit 1; fi
	@# Nothing may come from the toolchain's libraries: built with 32-bit int, the app -mshort.
	@$(NM) $(OUT)/main.o | awk '$$2 ~ /[TtW]/ {print $$3}' | sort > $(OUT)/own.syms
	@$(NM) $< | awk '$$2 ~ /[TtW]/ {print $$3}' | sort > $(OUT)/all.syms
	@if comm -23 $(OUT)/all.syms $(OUT)/own.syms | grep .; then echo "library code linked in: see above"; exit 1; fi
	$(OBJCOPY) -O binary $< $@ -j.vec -j.text -j.rodata

$(OUT)/main.elf: $(OUT)/main.o linker.lkr
	$(CC) -o $@ $(LDFLAGS) $(OUT)/main.o

$(OUT)/main.o: main.c resource.h ../arm/sharm_api.h Makefile
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(INCS) -c $< -o $@

clean:
	rm -f $(OUT)/main.o $(OUT)/main.elf $(OUT)/code0001.bin $(OUT)/$(APP).prc

.PHONY: clean
