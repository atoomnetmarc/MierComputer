# Builds the emulator with the RISC-V programs for MierComputer, and runs them
# in simavr:
#   make TCC=<tinycc>/miercomputer-tcc RVE=<RISC-V-emulator>
#   make TCC=<tinycc>/miercomputer-tcc RVE=<RISC-V-emulator> SIMAVR=<simavr>/simavr check
# The tinycc build puts miercomputer-libtcc1.a next to it. RVE is the
# checkout of the RISC-V emulator library.

ifndef TCC
$(error Set TCC to the path of a miercomputer-tcc build)
endif
ifndef RVE
$(error Set RVE to the path of a RISC-V emulator library checkout)
endif

TCC_LIB := $(dir $(TCC))miercomputer-libtcc1.a
SDK := ../sdk
SIMULATOR := ../simulator
INTERPRETER := ../interpreter
OBJDIR := obj

RV_CFLAGS := --target=riscv32 -march=rv32im -mabi=ilp32 -mno-relax -O2 -ffreestanding -nostdlib -fuse-ld=lld -DWAIT_PASSES=0

PROGRAMS := hello calc gpio atmel bench

all: $(PROGRAMS:%=$(OBJDIR)/%.bin)

# A program of the MierComputer SDK, as a RV32IM program.
$(OBJDIR)/riscv-%.bin: riscv/crt.S riscv/link.ld $(SDK)/examples/%/main.c $(SDK)/miercomputer.c $(SDK)/miercomputer.h
	@mkdir -p $(OBJDIR)
	clang $(RV_CFLAGS) -Wl,-T,riscv/link.ld -I$(SDK) -o $(OBJDIR)/riscv-$*.elf riscv/crt.S $(SDK)/examples/$*/main.c $(SDK)/miercomputer.c
	llvm-objcopy -O binary $(OBJDIR)/riscv-$*.elf $@

# The bytes of the RISC-V program as a C initializer.
$(OBJDIR)/%/rom.inc: $(OBJDIR)/riscv-%.bin
	@mkdir -p $(@D)
	od -An -v -tx1 $< | sed 's/ \([0-9a-f][0-9a-f]\)/0x\1,/g' > $@

# The EEPROM image from address 0x00800000.
# --section-alignment=4 removes the padding to 4 KiB after .text.
$(OBJDIR)/%.bin: src/main.c $(wildcard include/*.h) $(OBJDIR)/%/rom.inc $(TCC) $(TCC_LIB)
	$(TCC) -nostdlib -nostdinc -static -DRVE_E_M=1 -Wl,-oformat=binary -Wl,--section-alignment=4 -Iinclude -I$(OBJDIR)/$* -I"$(RVE)/include" -o $@ src/main.c $(TCC_LIB)

# Runs each program in simavr with the input of the SDK, if it exists, and
# compares its output with that of the SDK. Needs SIMAVR.
check: $(PROGRAMS:%=$(OBJDIR)/%.bin)
	$(MAKE) -C $(INTERPRETER)
	$(MAKE) -C $(SIMULATOR) obj/run
	set -e; for p in $(PROGRAMS); do \
	    in=$(SDK)/examples/$$p/main.in; [ -f $$in ] || in=/dev/null; \
	    $(SIMULATOR)/obj/run $(INTERPRETER)/obj/main.elf $(OBJDIR)/$$p.bin < $$in 2>/dev/null | \
	        cmp - $(SDK)/examples/$$p/main.out; \
	    echo "OK: $$p"; \
	done

# Counts the RISC-V instructions of the benchmark on the host.
$(OBJDIR)/count: tools/count.c $(wildcard include/*.h) $(OBJDIR)/bench/rom.inc
	$(CC) -O2 -Wall -Wno-psabi -DRVE_E_M=1 -idirafter include -I$(OBJDIR)/bench -I"$(RVE)/include" -o $@ $<

# The speed of the emulator. Needs SIMAVR.
bench: $(OBJDIR)/bench.bin $(OBJDIR)/count
	$(MAKE) -C $(INTERPRETER)
	$(MAKE) -C $(SIMULATOR) obj/bench
	$(SIMULATOR)/obj/bench $(INTERPRETER)/obj/main.elf $< $$($(OBJDIR)/count)

lint: $(OBJDIR)/calc/rom.inc
	clang-format --style=file:$(SIMULATOR)/.clang-format --dry-run --Werror src/*.c tools/*.c include/*.h
	clang-tidy --config-file=$(SIMULATOR)/.clang-tidy --quiet --warnings-as-errors='*' src/*.c -- -m32 -std=gnu11 -DRVE_E_M=1 -nostdinc -Iinclude -I$(OBJDIR)/calc -I"$(RVE)/include"

clean:
	rm -rf $(OBJDIR)

.SECONDARY:
.PHONY: all check bench lint clean
