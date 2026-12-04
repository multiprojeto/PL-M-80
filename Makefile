# Makefile for PL/M-80 Cross Compiler
# Builds plm81 (Pass 1) and plm82 (Pass 2) from f2c-free C sources
#
# Targets:
#   plm81  - Pass 1 standalone (intermediate code generator)
#   plm82  - Pass 2 standalone (assembly output)
#
# Target selection:
#   make TARGET=8080 (default) - 8080/Z80 assembly output
#   make TARGET=avr          - AVR (ATmega328P) assembly output

CC = gcc
CFLAGS = -Wall -ansi -pedantic
OPT = -O2
LDFLAGS = -lm

# Target selection
TARGET ?= 8080
ifeq ($(TARGET),avr)
	CFLAGS += -DTARGET_AVR
else
	CFLAGS += -DTARGET_8080
endif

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
	rm -f *.o plm81 plm82

.PHONY: all clean plm81 plm82

all: plm81 plm82
