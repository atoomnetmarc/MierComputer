# Agent Guidelines

## Evidence

- Base every hardware fact in documentation and code on a primary source: a datasheet, a reference manual, or a hardware test.
- Cite the source next to the fact: document number with revision, page, and section title. Example: datasheet 0838H, page 6, "General Purpose Register File".
- Use only Atmel-branded documents, not Microchip-branded revisions. For the AVR instruction set this is 0856L (11/2016). For the AT90S1200 this is 0838H.
- Mark a fact without a source as unverified. Do not design on undocumented behavior.
- Prove calculations with a tool (GCC, Python, avr-as), not by hand.

## Documentation

- `docs/isa.md` is the MierComputer ISA specification. It is the contract between the AVR interpreter and the compiler backend.
- Write in English, in timeless present tense, ASCII only.
