# Build and test the AT90S1200 platform models against an existing simavr build.
#
# SIMAVR points at the simavr directory of a built simavr tree with the
# at90s1200 core. No simavr source is copied here.

ifndef SIMAVR
$(error Set SIMAVR to the simavr directory of a simavr build with the at90s1200 core)
endif

OBJDIR := obj
LIBDIR := $(SIMAVR)/obj-$(shell $(CC) -dumpmachine)
INCLUDES := -I$(SIMAVR)/sim -I$(SIMAVR)/sim/avr -Imodels

# CFLAGS and LDFLAGS stay free for the user, for example for sanitizers.
CFLAGS ?= -O2 -g
BUILD_CFLAGS := -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter $(INCLUDES)
BUILD_LDFLAGS := -L$(LIBDIR) -Wl,-rpath,$(LIBDIR)
LDLIBS := -lsimavr -lelf -lutil

SOURCES := $(wildcard models/*.c)
HEADERS := $(wildcard models/*.h)
OBJECTS := $(patsubst %.c,$(OBJDIR)/%.o,$(SOURCES))
TEST := $(OBJDIR)/test_models
FIRMWARE_TEST := $(OBJDIR)/test_firmware
RUN := $(OBJDIR)/run
PROFILE := $(OBJDIR)/profile
BENCH := $(OBJDIR)/bench
INTERPRETER := ../interpreter
FLASHER := ../flasher
MONITOR := ../monitor
FIRMWARE := $(OBJDIR)/memory_test.elf $(INTERPRETER)/obj/main.elf $(OBJDIR)/instructions.bin $(OBJDIR)/uart.bin \
            $(OBJDIR)/blinky.bin $(OBJDIR)/hello.bin $(OBJDIR)/echo.bin $(FLASHER)/obj/flasher.elf \
            $(OBJDIR)/raw_eeprom.bin $(OBJDIR)/ldq_eeprom.bin
BENCH_IMAGES := $(OBJDIR)/bench.bin $(OBJDIR)/bench_sram.bin
# The TinyCC tests run when TCC is the path of a miercomputer-tcc build. The
# tinycc build puts miercomputer-libtcc1.a next to it.
TCC_LIB := $(dir $(TCC))miercomputer-libtcc1.a
# Each program has a cycle limit; tcc_lib runs about 2.23 G cycles.
TCC_TESTS := tcc_test tcc_lib tcc_hello
MAX_CYCLES_tcc_test := 100000000
MAX_CYCLES_tcc_lib := 7000000000
MAX_CYCLES_tcc_hello := 2000000
TCC_FIRMWARE := $(if $(TCC),$(OBJDIR)/monitor_test.bin $(MONITOR)/obj/monitor.bin \
                $(foreach p,$(TCC_TESTS),$(OBJDIR)/$p.bin $(OBJDIR)/$p.out $(OBJDIR)/$p.lss))
TCC_ARGS := $(if $(TCC),$(OBJDIR)/monitor_test.bin $(MONITOR)/obj/monitor.bin \
            $(foreach p,$(TCC_TESTS),$(OBJDIR)/$p.bin $(OBJDIR)/$p.out $(MAX_CYCLES_$p)))

all: $(TEST) $(FIRMWARE_TEST) $(RUN) $(PROFILE) $(BENCH) $(BENCH_IMAGES) $(FIRMWARE) $(TCC_FIRMWARE)

$(OBJDIR)/%.o: %.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(BUILD_CFLAGS) $(CFLAGS) -c -o $@ $<

$(TEST): $(OBJECTS) $(OBJDIR)/tests/test_models.o
	$(CC) $(BUILD_LDFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(FIRMWARE_TEST): $(OBJECTS) $(OBJDIR)/tests/test_firmware.o
	$(CC) $(BUILD_LDFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(RUN): $(OBJECTS) $(OBJDIR)/tools/run.o
	$(CC) $(BUILD_LDFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BENCH): $(OBJECTS) $(OBJDIR)/tools/bench.o
	$(CC) $(BUILD_LDFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

# The profiler models the ISA itself and does not use simavr.
$(PROFILE): $(OBJDIR)/tools/profile.o
	$(CC) $(LDFLAGS) -o $@ $^

vpath %.S tests
include $(INTERPRETER)/avr.mk

# The Makefile of each directory knows when its output is out of date.
$(INTERPRETER)/obj/main.elf: FORCE
	$(MAKE) -C $(INTERPRETER)

$(FLASHER)/obj/flasher.elf: FORCE
	$(MAKE) -C $(FLASHER)

$(MONITOR)/obj/boot_loader.bin $(MONITOR)/obj/monitor.bin &: FORCE
	$(MAKE) -C $(MONITOR)

FORCE:

# A MierComputer program: the EEPROM image from address 0x00800000.
$(OBJDIR)/%.bin: tests/%.s tests/miercomputer.inc
	@mkdir -p $(OBJDIR)
	avr-as -I tests -o $(OBJDIR)/$*.o $<
	avr-objcopy -O binary $(OBJDIR)/$*.o $@

# tests/bench.s with its loop in the SRAM.
$(OBJDIR)/bench_sram.bin: tests/bench.s tests/miercomputer.inc
	@mkdir -p $(OBJDIR)
	avr-as --defsym SRAM=1 -I tests -o $(OBJDIR)/bench_sram.o $<
	avr-objcopy -O binary $(OBJDIR)/bench_sram.o $@

# The EEPROM image of a tests/tcc_*.c program from address 0x00800000.
$(OBJDIR)/tcc_%.bin: tests/tcc_%.c $(TCC) $(TCC_LIB)
	@mkdir -p $(OBJDIR)
	$(TCC) -nostdlib -static -Wl,-oformat=binary -o $@ $< $(TCC_LIB)

# tests/tcc_hello.c in the program slot.
$(OBJDIR)/slot_hello.bin: tests/tcc_hello.c $(TCC) $(TCC_LIB)
	@mkdir -p $(OBJDIR)
	$(TCC) -nostdlib -static -Wl,-oformat=binary -Wl,--section-alignment=4 -Wl,-Ttext=0x00804000 -o $@ $< $(TCC_LIB)

# The EEPROM image of the monitor test: boot stage, loader and slot.
$(OBJDIR)/monitor_test.bin: $(MONITOR)/obj/boot_loader.bin $(OBJDIR)/slot_hello.bin
	cp $(MONITOR)/obj/boot_loader.bin $@
	truncate -s 16384 $@
	cat $(OBJDIR)/slot_hello.bin >> $@

# The listing: the source lines with the instructions of the backend.
$(OBJDIR)/tcc_%.lss: tests/tcc_%.c tools/lss.py $(TCC)
	@mkdir -p $(OBJDIR)
	$(TCC) -gdwarf -c -o $(OBJDIR)/tcc_$*.mc.o $<
	python3 tools/lss.py $(OBJDIR)/tcc_$*.mc.o $< > $@

# The expected UART output: the same program from the host compiler.
$(OBJDIR)/tcc_%.out: tests/tcc_%.c
	@mkdir -p $(OBJDIR)
	$(CC) -DHOST -O0 -fwrapv -fno-strict-aliasing -o $(OBJDIR)/tcc_$*_host $<
	$(OBJDIR)/tcc_$*_host > $@

check: $(TEST) $(FIRMWARE_TEST) $(RUN) $(FIRMWARE) $(TCC_FIRMWARE)
	$(TEST)
	$(FIRMWARE_TEST) $(FIRMWARE) $(TCC_ARGS)
	$(if $(TCC),python3 tests/test_send_hex.py $(RUN) $(INTERPRETER)/obj/main.elf $(MONITOR)/obj/boot_loader.bin $(FLASHER)/send_hex.py)
	$(if $(TCC),,@echo "SKIP: TinyCC test, TCC is not set")

# The speed of the interpreter, with the code in the EEPROM and in the SRAM.
bench: $(BENCH) $(BENCH_IMAGES) $(INTERPRETER)/obj/main.elf
	set -e; for i in $(BENCH_IMAGES); do \
	    echo "== $$i"; \
	    $(BENCH) $(INTERPRETER)/obj/main.elf $$i; \
	done

lint:
	clang-format --dry-run --Werror models/*.[ch] tests/*.c tools/*.c
	clang-tidy --quiet --warnings-as-errors='*' models/*.c tests/*.c tools/*.c -- -std=gnu11 -isystem$(SIMAVR)/sim -isystem$(SIMAVR)/sim/avr -Imodels

clean:
	rm -rf $(OBJDIR)

.PHONY: all check bench lint clean FORCE
