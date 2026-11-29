/*
 * layout.c
 * programs/factorial.c, translated by hand into our assembly and then into
 * binary. Nothing here is made by a tool: we looked up each opcode in our
 * ISA table and wrote the bits ourselves.
 *
 * How we call a function (our calling convention):
 *   - the caller PUSHes the argument k, then does CALL
 *   - CALL pushes the return address, so the callee finds k at [SP+1]
 *   - the answer comes back in R2
 *   - after the call, the caller POPs the argument off again
 * So every call to factorial has a 2-word stack frame: k and the return address.
 */
#include "layout.h"

/* TEXT segment, loaded at 0x00 */
const CodeWord CODE[] = {
    /* main */
    { "1000 001 0 01000000",  "LD R1, n",          "R1 = n",                  "result = factorial(n);" },  /* 0x00 */
    { "1110 001 0 00000000",  "PUSH R1",           "pass n on the stack",     "" },                        /* 0x01 */
    { "1100 0000 00000111",   "CALL factorial",    "R2 = factorial(n)",       "" },                        /* 0x02 */
    { "1110 001 1 00000000",  "POP R1",            "take n off the stack",    "" },                        /* 0x03 */
    { "1001 010 0 01000001",  "ST R2, result",     "result = R2",             "" },                        /* 0x04 */
    { "1111 010 0 00000000",  "OUT R2",            "print result",            "printf(\"%d\\n\", result);" }, /* 0x05 */
    { "0000 000000000000",    "HALT",              "end of the program",      "return 0;" },               /* 0x06 */
    /* factorial (k is at [SP+1], the return address at [SP]) */
    { "1000 001 1 111 00001", "LD R1, [SP+1]",     "R1 = k",                  "int factorial(int k)" },    /* 0x07 */
    { "0111 011 000000001",   "LI R3, 1",          "R3 = 1",                  "if (k <= 1)" },             /* 0x08 */
    { "1010 000 001 011 000", "CMP R1, R3",        "compare k with 1",        "" },                        /* 0x09 */
    { "1011 0101 00001101",   "BGT recurse",       "k > 1: go to recurse",    "" },                        /* 0x0A */
    { "0111 010 000000001",   "LI R2, 1",          "answer = 1",              "return 1;" },               /* 0x0B */
    { "1101 000000000000",    "RET",               "go back to the caller",   "" },                        /* 0x0C */
    { "0110 001 001 111111",  "ADDI R1, R1, -1",   "R1 = k - 1",              "return k * factorial(k - 1);" }, /* 0x0D recurse */
    { "1110 001 0 00000000",  "PUSH R1",           "pass k - 1 on the stack", "" },                        /* 0x0E */
    { "1100 0000 00000111",   "CALL factorial",    "R2 = factorial(k - 1)",   "" },                        /* 0x0F */
    { "1110 001 1 00000000",  "POP R1",            "take k - 1 off the stack","" },                        /* 0x10 */
    { "1000 001 1 111 00001", "LD R1, [SP+1]",     "R1 = k again",            "" },                        /* 0x11 */
    { "0011 010 001 010 000", "MUL R2, R1, R2",    "answer = k * R2",         "" },                        /* 0x12 */
    { "1101 000000000000",    "RET",               "go back to the caller",   "" },                        /* 0x13 */
};
const int CODE_COUNT = (int)(sizeof CODE / sizeof CODE[0]);

/* DATA segment, loaded at 0x40 */
const DataWord DATA[] = {
    { "n",      "0000000000000100", "int n = 4;" },     /* 0x40 */
    { "result", "0000000000000000", "int result;" },    /* 0x41 */
};
const int DATA_COUNT = (int)(sizeof DATA / sizeof DATA[0]);

