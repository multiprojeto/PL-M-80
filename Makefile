# Makefile for PL/M-80 Cross Compiler
# f2c-free: all sources compile with gcc -Wall -ansi -pedantic and link with
# no external libraries (no -lf2c, no -lm).
#
# Targets:
#   plm80  - Unified single executable (main.c): Pass 1 + Pass 2, assembly output
#   plm81  - Pass 1 standalone (intermediate code generator)
#   plm82  - Pass 2 standalone (assembly output)
#
# Target selection:
#   make TARGET=SMS  (default) - Sega Master System (Z80) assembly output
#   make TARGET=AVR           - Arduino Uno (ATmega328P) assembly output
#   make TARGET=8080          - Intel 8080 assembly output (alias for SMS)

CC = gcc
CFLAGS = -Wall -ansi -pedantic
OPT = -O2
LDFLAGS =

# Target selection (default: SMS for Sega Master System/Z80)
TARGET ?= SMS

# Map TARGET to appropriate preprocessor flag
ifeq ($(TARGET),AVR)
	CFLAGS += -DTARGET_AVR
else
	# SMS, 8080, and other Z80 targets all use TARGET_8080
	CFLAGS += -DTARGET_8080
endif

# Unified single executable (main.c): Pass 1 then Pass 2 in one program.
plm80: main.c
	$(CC) $(CFLAGS) $(OPT) -o $@ $< $(LDFLAGS)

# Pass 1 standalone generator (from PLM81.FOR, f2c-free)
plm81: plm81.c
	$(CC) $(CFLAGS) $(OPT) -o $@ $< $(LDFLAGS)

# Pass 2 standalone generator (from PLM82.FOR, f2c-free)
plm82: plm82.c
	$(CC) $(CFLAGS) $(OPT) -o $@ $< $(LDFLAGS)

# Object file compilation
%.o: %.c
	$(CC) $(CFLAGS) $(OPT) -c $< -o $@

# Clean up
clean:
	rm -f *.o plm80 plm81 plm82

.PHONY: all clean plm80 plm81 plm82

all: plm80

# Legacy standalone passes (f2c-translated sources; require libf2c to link,
# so they are kept available but not part of the f2c-free default build).
# To build them: make plm81 plm82 LDADD="-lf2c -lm"
