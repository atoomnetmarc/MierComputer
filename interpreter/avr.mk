# Builds AT90S1200 firmware from a .S file. The Makefile that includes this
# file sets OBJDIR and INTERPRETER, the path of this directory. The listing
# shows each source line above its instructions.
$(OBJDIR)/%.elf: %.S $(wildcard $(INTERPRETER)/*/*.S $(INTERPRETER)/*/*.inc)
	@mkdir -p $(OBJDIR)
	avr-gcc -mmcu=at90s1200 -c -Wa,-g -I $(INTERPRETER) -o $(OBJDIR)/$*.o $<
	avr-ld -m avr1 -X -o $@ $(OBJDIR)/$*.o
	avr-objdump -S $@ > $(OBJDIR)/$*.lss
