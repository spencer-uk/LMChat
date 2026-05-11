# All *.c here link into one ELKS binary (headers-only .h excluded).
# GNU make predefines CC=cc; ?= would never override — use := for ia16.
CFLAGS ?= -melks -mcmodel=small -mtune=i8086 -Os -Wall
CC     := ia16-elf-gcc

lmchat: *.c
	$(CC) $(CFLAGS) -o $@ *.c

.PHONY: clean
clean:
	rm -f lmchat *.o
