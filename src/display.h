/*
 * display.h
 * Prints the program and the machine state. Printing is the only thing we use
 * the C library for (printf).
 */
#ifndef DISPLAY_H
#define DISPLAY_H

#include "cpu.h"
#include "programs.h"

/* Step 1 to 3: the program we wrote (C or assembly), our hand translation, and RAM after we put the binary in. */
void print_program(const HandProgram *prog, const CPU *cpu);

/* After each instruction: the clock ticks, the CPU contents and the RAM. */
void print_step(const HandProgram *prog, const StepRecord *rec);

/* The RAM block as rows of: address, binary, hex, ASCII, what it is.
 * pc marks the next instruction (-1 for none), written marks words that just changed. */
void print_ram(const HandProgram *prog, const uint16_t *mem, int pc, const char *written);

/* ASCII of the two bytes of a word, '.' for bytes that can't be printed. */
void word_ascii(uint16_t word, char out[3]);

/* ASCII of a register value: 1 character for an 8-bit register, 2 for a 16-bit one. */
void value_ascii(unsigned value, int bits, char out[3]);

/* What a RAM word is: the instruction for code, "name = value" for data. */
void text_content(Text *t, const HandProgram *prog, int addr, uint16_t word);

#endif
