# Builds the examples with miercomputer-tcc, and runs them in simavr:
#   make TCC=<tinycc>/miercomputer-tcc
#   make TCC=<tinycc>/miercomputer-tcc SIMAVR=<simavr>/simavr check
# The tinycc build puts miercomputer-libtcc1.a next to it.

ifndef TCC
$(error Set TCC to the path of a miercomputer-tcc build)
endif

TCC_LIB := $(dir $(TCC))miercomputer-libtcc1.a
OBJDIR := obj
EXAMPLES := hello calc atmel gpio bench
GAMES := ants blocks derelict life maze
SIMULATOR := ../simulator
INTERPRETER := ../interpreter

# check skips the games: they run until a key.
all: $(EXAMPLES:%=$(OBJDIR)/%.bin) $(GAMES:%=$(OBJDIR)/%.bin)

# The EEPROM image from address 0x00800000, from all sources of the example.
# --section-alignment=4 removes the padding to 4 KiB after .text.
.SECONDEXPANSION:
$(OBJDIR)/%.bin: $$(wildcard examples/$$*/*.[ch]) miercomputer.c miercomputer.h $(TCC) $(TCC_LIB)
	@mkdir -p $(OBJDIR)
	$(TCC) -nostdlib -static -Wl,-oformat=binary -Wl,--section-alignment=4 -I. -o $@ $(filter %.c,$^) $(TCC_LIB)

# Runs each example in simavr with examples/<name>/main.in, if it exists, as
# input and compares its output with examples/<name>/main.out. Needs SIMAVR.
check: $(EXAMPLES:%=$(OBJDIR)/%.bin)
	$(MAKE) -C $(INTERPRETER)
	$(MAKE) -C $(SIMULATOR) obj/run
	set -e; for p in $(EXAMPLES); do \
	    in=examples/$$p/main.in; [ -f $$in ] || in=/dev/null; \
	    $(SIMULATOR)/obj/run $(INTERPRETER)/obj/main.elf $(OBJDIR)/$$p.bin < $$in 2>/dev/null | \
	        cmp - examples/$$p/main.out; \
	    echo "OK: $$p"; \
	done

# The speed of the interpreter with the code of miercomputer-tcc. Needs SIMAVR.
bench: $(OBJDIR)/bench.bin
	$(MAKE) -C $(INTERPRETER)
	$(MAKE) -C $(SIMULATOR) obj/bench
	$(SIMULATOR)/obj/bench $(INTERPRETER)/obj/main.elf $<

lint:
	clang-format --style=file:../simulator/.clang-format --dry-run --Werror *.[ch] examples/*/*.[ch]
	clang-tidy --config-file=../simulator/.clang-tidy --quiet --warnings-as-errors='*' *.c examples/*/*.c -- -std=gnu11 -I.

clean:
	rm -rf $(OBJDIR)

.PHONY: all check bench lint clean
