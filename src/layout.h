/*
 * layout.h
 * Our factorial program in binary (encoded by hand), the four memory
 * segments, and the loader that puts the program into RAM.
 *
 * RAM layout (256 words):
 *
 *   0xFF +-----------------+
 *        |  STACK          |  grows down from 0xFF
 *   0xA0 +-----------------+
 *        |  HEAP           |  grows up from 0x60 (our program never uses it)
 *   0x60 +-----------------+
 *        |  DATA           |  global variables n and result
 *   0x40 +-----------------+
 *        |  TEXT           |  the instructions
 *   0x00 +-----------------+
 *
 * Why this order: the code and the globals have a fixed size, so they go at
 * the bottom. The heap and the stack can grow, so they get the free space,
 * and they grow towards each other (heap up, stack down).
 *
 * Why SP starts at 0x100, one past the end of RAM: PUSH first does
 * SP = SP - 1 and then writes, so the first PUSH writes to 0xFF.
 */
#ifndef LAYOUT_H
#define LAYOUT_H

#include "cpu.h"
#include "programs.h"   /* bin() */

#define TEXT_START   0x00
#define TEXT_END     0x3F
#define DATA_START   0x40
#define DATA_END     0x5F
#define HEAP_START   0x60
#define HEAP_END     0x9F
#define STACK_START  0xA0
#define STACK_END    0xFF
#define STACK_TOP    0x100   /* SP starts here, so the first PUSH goes to 0xFF */

/* One instruction as we wrote it: the bits (spaces between fields), the
 * assembly, a short comment, and the C line it came from ("" = same as above). */
typedef struct {
    const char *bits;
    const char *assembly;
    const char *note;
    const char *c_line;
} CodeWord;

/* One global variable: its name, its first value in binary, and its C line. */
typedef struct {
    const char *name;
    const char *bits;
    const char *c_line;
} DataWord;

extern const CodeWord CODE[];
extern const int CODE_COUNT;
extern const DataWord DATA[];
extern const int DATA_COUNT;

/* Addresses with a name: main, factorial, recurse, n, result */
#define ADDR_MAIN       0x00
#define ADDR_FACTORIAL  0x07
#define ADDR_RECURSE    0x0D
#define ADDR_N          0x40
#define ADDR_RESULT     0x41


/* The labels, so the printout can say "CALL factorial" and not "CALL 0x07". */
void make_symbols(SymbolTable *symbols);

/* The loader: text to 0x00, data to 0x40, nothing in the heap,
 * SP = 0x100 and PC = 0x00. */
void load_program(CPU *cpu);

/* "main" or "factorial", for the address of an instruction */
const char *function_at(int addr);

/* "TEXT", "DATA", "HEAP" or "STACK" */
const char *segment_of(int addr);

#endif
