/*
 * programs.c
 * Our two example programs, turned into binary by hand.
 *
 * Program 1 (add) was written directly in our assembly (programs/add.asm).
 * Program 2 (multiply) was written in C (programs/multiply.c), and we
 * translated the C into our assembly by hand.
 *
 * Then, for both, we turned every assembly line into 16 bits, using the
 * instruction table and the formats in isa.c (opcode first, then the register
 * and address fields).
 *
 * The tables below are the result. There is no assembler and no loader:
 * put_in_ram() just copies the binary we typed into RAM, word 0 at address 0x00.
 * Address 0x00 is also where PC starts, so that is where the program begins.
 */
#include "programs.h"

/* A copy of what we wrote first, so the simulator can show it without reading
 * files. "make test" checks these match programs/add.asm and programs/multiply.c
 * (the C copy leaves out the comment block at the top). */
static const char *const ADD_ASM_SOURCE[] = {
    "; add.asm",
    "; Program 1: add two numbers (5 + 7 = 12).",
    "; Written directly in our SPARTAN-16 assembly, with no C first.",
    "; We turned it into binary by hand. The binary is in src/programs.c.",
    "",
    "        LD   R1, a          ; R1 = a",
    "        LD   R2, b          ; R2 = b",
    "        ADD  R3, R1, R2     ; R3 = R1 + R2",
    "        ST   R3, c          ; c = R3",
    "        OUT  R3             ; print R3",
    "        HALT                ; stop",
    "",
    "a:      5                   ; data",
    "b:      7",
    "c:      0",
    0
};

static const char *const MULTIPLY_C_SOURCE[] = {
    "#include <stdio.h>",
    "",
    "int a = 5;",
    "int b = 3;",
    "int result = 0;",
    "",
    "int main(void)",
    "{",
    "    while (b > 0) {",
    "        result = result + a;",
    "        b = b - 1;",
    "    }",
    "    printf(\"%d\\n\", result);",
    "    return 0;",
    "}",
    0
};

/*
 * Program 1: add two numbers, written directly in our assembly (programs/add.asm).
 *
 *     c = a + b           with a = 5, b = 7
 *
 * How we encoded "LD R1, a" (a is at address 0x06):
 *     LD = opcode 1000, format M:  op | r | m | addr8
 *     1000 | 001 (R1) | 0 (fixed address) | 00000110 (0x06)
 */
static const ProgramWord ADD_WORDS[] = {
    /*  binary (by hand)        assembly (we wrote)  comment from add.asm      */
    { "1000 001 0 00000110",   "LD R1, a",          "R1 = a" },              /* 0x00 */
    { "1000 010 0 00000111",   "LD R2, b",          "R2 = b" },              /* 0x01 */
    { "0001 011 001 010 000",  "ADD R3, R1, R2",    "R3 = R1 + R2" },        /* 0x02 */
    { "1001 011 0 00001000",   "ST R3, c",          "c = R3" },              /* 0x03 */
    { "1111 011 0 00000000",   "OUT R3",            "print R3" },            /* 0x04 */
    { "0000 000000000000",     "HALT",              "stop" },                /* 0x05 */
    { "0000000000000101",      "a = 5",             "data" },                /* 0x06 */
    { "0000000000000111",      "b = 7",             "" },                    /* 0x07 */
    { "0000000000000000",      "c = 0",             "" },                    /* 0x08 */
};

/*
 * Program 2: multiply two numbers using only addition, written in C
 * (programs/multiply.c) and translated into our assembly by hand.
 *
 *     while (b > 0) { result = result + a; b = b - 1; }      with a = 5, b = 3
 *
 * How the C turned into assembly:
 *   - variables a, b, result live in memory (0x0C, 0x0D, 0x0E)
 *   - in the loop we keep them in registers: R1 = a, R2 = b, R3 = result
 *   - "while (b > 0)" became CMP R2, R0 (R0 is always 0) and BLE done,
 *     so we leave the loop when b <= 0, the opposite of the C condition
 *   - the closing "}" became JMP loop, back to the CMP
 * The loop runs 3 times: result = 5, 10, 15, and b = 2, 1, 0.
 *
 * How we encoded "BLE done" (done is address 0x0A):
 *     BLE = opcode 1011 with condition 0110, format B:  op | cond | addr8
 *     1011 | 0110 | 00001010 (0x0A)
 */
static const ProgramWord MULTIPLY_WORDS[] = {
    /*  binary (by hand)        assembly (by hand)   C line                         */
    { "1000 001 0 00001100",   "LD R1, a",          "/* get a and b */" },        /* 0x00 */
    { "1000 010 0 00001101",   "LD R2, b",          "" },                         /* 0x01 */
    { "0111 011 000000000",    "LI R3, 0",          "result = 0;" },              /* 0x02 */
    { "1010 000 010 000 000",  "CMP R2, R0",        "while (b > 0) {" },          /* 0x03 loop */
    { "1011 0110 00001010",    "BLE done",          "" },                         /* 0x04 */
    { "0001 011 011 001 000",  "ADD R3, R3, R1",    "result = result + a;" },     /* 0x05 */
    { "1001 011 0 00001110",   "ST R3, result",     "" },                         /* 0x06 */
    { "0110 010 010 111111",   "ADDI R2, R2, -1",   "b = b - 1;" },               /* 0x07 */
    { "1001 010 0 00001101",   "ST R2, b",          "" },                         /* 0x08 */
    { "1011 0000 00000011",    "JMP loop",          "}" },                        /* 0x09 */
    { "1111 011 0 00000000",   "OUT R3",            "printf(\"%d\\n\", result);" }, /* 0x0A done */
    { "0000 000000000000",     "HALT",              "return 0;" },                /* 0x0B */
    { "0000000000000101",      "a = 5",             "int a = 5;" },               /* 0x0C */
    { "0000000000000011",      "b = 3",             "int b = 3;" },               /* 0x0D */
    { "0000000000000000",      "result = 0",        "int result = 0;" },          /* 0x0E */
};

/* The list of programs that "./spartan run" knows. In each entry:
 * name, title, the file we wrote, 1 if it was written in C, its source,
 * its words, how many words, how many of them are instructions (the rest
 * is data), and the names of addresses for the printout. */
const HandProgram PROGRAMS[] = {
    {
        "add", "Add two numbers", "programs/add.asm", 0, ADD_ASM_SOURCE,
        ADD_WORDS, sizeof ADD_WORDS / sizeof ADD_WORDS[0], 6,
        { { {"a", 0x06}, {"b", 0x07}, {"c", 0x08} }, 3 },
    },
    {
        "multiply", "Multiply two numbers using only ADD", "programs/multiply.c", 1, MULTIPLY_C_SOURCE,
        MULTIPLY_WORDS, sizeof MULTIPLY_WORDS / sizeof MULTIPLY_WORDS[0], 12,
        { { {"loop", 0x03}, {"done", 0x0A}, {"a", 0x0C}, {"b", 0x0D}, {"result", 0x0E} }, 5 },
    },
};
const int PROGRAM_COUNT = sizeof PROGRAMS / sizeof PROGRAMS[0];

/* "multiply" -> the multiply entry above. NULL if there is no such program. */
const HandProgram *find_program(const char *name)
{
    int i;
    for (i = 0; i < PROGRAM_COUNT; i++)
        if (text_equal(PROGRAMS[i].name, name))
            return &PROGRAMS[i];
    return 0;
}

/* "0111 001 000000101" -> 0x7205. Spaces are only there to make the fields readable.
 * Each '0' or '1' shifts the value left by one bit and adds that bit:
 * "101" -> 1 -> 10 -> 101 = 5. */
uint16_t bin(const char *bits)
{
    unsigned value = 0;

    for (; *bits; bits++) {
        if (*bits == '0' || *bits == '1')
            value = (value << 1) | (unsigned)(*bits - '0');
    }
    return (uint16_t)(value & WORD_MASK);
}

/* Put the program into RAM by hand: word 0 goes to address 0x00, word 1 to
 * 0x01 ... The data words come right after the code (add: a = 5 at 0x06).
 * PC starts at 0x00, so the first fetch gets the first instruction. */
void put_in_ram(Memory *ram, const HandProgram *program)
{
    int addr;

    for (addr = 0; addr < program->word_count && addr < MEM_SIZE; addr++)
        ram->words[addr] = bin(program->words[addr].bits);
}
