# Builds, tests and lints each part of MierComputer:
#   make [-j] [all|check|bench|lint|clean]
# The defaults are the checkouts of README.md. Set SIMAVR, TCC and RVE to
# absolute paths. Without RVE, the checkout of the RISC-V emulator library,
# make skips the RISC-V emulator.

SIMAVR ?= $(CURDIR)/../simavr/simavr
TCC ?= $(CURDIR)/../tinycc/miercomputer-tcc
export SIMAVR TCC RVE

RISCV := $(if $(RVE),riscv-emulator)
DIRS := interpreter flasher monitor sdk simulator $(RISCV)
CHECKS := $(patsubst %,check-%,sdk simulator $(RISCV))
BENCHES := $(patsubst %,bench-%,simulator sdk $(RISCV))
LINTS := $(patsubst %,lint-%,monitor sdk simulator $(RISCV))

# One directory at a time, because the directories build parts of each other.
all clean:
	set -e; for d in $(DIRS); do $(MAKE) -C $$d $@; done
	$(if $(RVE),,@echo "SKIP: riscv-emulator (optional). To build it, set RVE to the absolute path of a checkout of https://github.com/atoomnetmarc/RISC-V-emulator")

check: $(CHECKS)

bench: $(BENCHES)

lint: $(LINTS)

$(CHECKS): check-%: all
	$(MAKE) -C $* check

$(BENCHES): bench-%: all
	$(MAKE) -C $* bench

$(LINTS): lint-%: all
	$(MAKE) -C $* lint

.PHONY: all check bench lint clean $(CHECKS) $(BENCHES) $(LINTS)
