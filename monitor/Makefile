# Builds the boot stage, the loader and the monitor with miercomputer-tcc:
#   make TCC=<tinycc>/miercomputer-tcc
# The tinycc build puts miercomputer-libtcc1.a next to it.

ifndef TCC
$(error Set TCC to the path of a miercomputer-tcc build)
endif

TCC_LIB := $(dir $(TCC))miercomputer-libtcc1.a
OBJDIR := obj
SDK := ../sdk
TCC_LINK := $(TCC) -nostdlib -static -Wl,-oformat=binary -Wl,--section-alignment=4 -I$(SDK)

all: $(OBJDIR)/boot_loader.bin $(OBJDIR)/monitor.bin

# The loader runs from SRAM at LOADER_RAM, the monitor at MONITOR_RAM: the
# addresses of layout.h.
$(OBJDIR)/loader.bin: loader.c command.c command.h layout.h $(SDK)/miercomputer.c $(SDK)/miercomputer.h $(TCC) $(TCC_LIB)
	@mkdir -p $(OBJDIR)
	$(TCC_LINK) -Wl,-Ttext=0x0001C000 -o $@ $< command.c $(SDK)/miercomputer.c $(TCC_LIB)

$(OBJDIR)/monitor.bin: monitor.c command.c command.h $(SDK)/miercomputer.c $(SDK)/miercomputer.h $(TCC) $(TCC_LIB)
	@mkdir -p $(OBJDIR)
	$(TCC_LINK) -Wl,-Ttext=0x00018000 -o $@ $< command.c $(SDK)/miercomputer.c $(TCC_LIB)

# The boot stage copies LOADER_SIZE bytes of the loader to SRAM.
$(OBJDIR)/boot.bin: boot.c layout.h $(SDK)/miercomputer.h $(OBJDIR)/loader.bin
	$(TCC_LINK) -DLOADER_SIZE=$$(stat -c %s $(OBJDIR)/loader.bin) -o $@ $< $(TCC_LIB)

# The EEPROM image of the boot stage and the loader from 0x00800000. The
# loader leaves 4 KiB below the stack top 0x0001FEFC for its stack.
$(OBJDIR)/boot_loader.bin: $(OBJDIR)/boot.bin $(OBJDIR)/loader.bin
	test $$(stat -c %s $(OBJDIR)/boot.bin) -le 4096
	test $$(stat -c %s $(OBJDIR)/loader.bin) -le 12028
	cp $(OBJDIR)/boot.bin $@
	truncate -s 4096 $@
	cat $(OBJDIR)/loader.bin >> $@

# The loader and the monitor are MierComputer code: -m32 gives them 32-bit int and pointers.
lint:
	clang-format --style=file:../simulator/.clang-format --dry-run --Werror *.[ch]
	clang-tidy --config-file=../simulator/.clang-tidy --quiet --warnings-as-errors='*' *.c -- -std=gnu11 -m32 -I$(SDK) -DLOADER_SIZE=1

clean:
	rm -rf $(OBJDIR)

.PHONY: all lint clean
