# Builds the flasher firmware obj/flasher.elf for the AT90S1200.

OBJDIR := obj
INTERPRETER := ../interpreter

all: $(OBJDIR)/flasher.elf

include $(INTERPRETER)/avr.mk

clean:
	rm -rf $(OBJDIR)

.PHONY: all clean
