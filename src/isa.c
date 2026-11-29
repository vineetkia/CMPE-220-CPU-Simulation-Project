/*
 * isa.c
 * Everything about the instruction set lives here: register names, opcodes,
 * instruction formats, and the code that splits a 16-bit instruction word
 * into its fields (decoding). The CPU, the trace printer and the report use it.
 *
 * We turned our programs into binary by hand (see programs.c), so there
 * is no assembler: this file only goes from binary to fields, never back.
 */
#include "isa.h"

const char *const REG_NAMES[NUM_REGS] = { "R0", "R1", "R2", "R3", "R4", "R5", "R6", "SP" };

/* Branch condition codes go in bits 11..8 of a branch. The position in this
 * list is the code. For signed compares we look at N and V together, so it
 * still works on overflow. */
static const char *const COND_NAMES[] = {
    "JMP",  /* always */
    "BEQ",  /* Z = 1 */
    "BNE",  /* Z = 0 */
    "BLT",  /* N != V */
    "BGE",  /* N == V */
    "BGT",  /* Z = 0 and N == V */
    "BLE",  /* Z = 1 or N != V */
};
#define NUM_CONDS 7

/* The position in this list is the opcode. OP_BR and OP_STK have more than
 * one name, so decoded_mnemonic() handles those two by itself. */
static const char *const OP_NAMES[16] = {
    "HALT", "ADD", "SUB", "MUL", "AND", "OR", "ADDI", "LI",
    "LD", "ST", "CMP", "B", "CALL", "RET", "PUSH", "OUT"
};

/* Instruction formats: each one is a list of fields, starting from bit 15. */
static const Field F_R[]  = { {"op", 4}, {"rd", 3}, {"rs", 3}, {"rt", 3}, {"000", 3}, {0, 0} };
static const Field F_I[]  = { {"op", 4}, {"rd", 3}, {"rs", 3}, {"imm6", 6}, {0, 0} };
static const Field F_L[]  = { {"op", 4}, {"rd", 3}, {"imm9", 9}, {0, 0} };
static const Field F_M[]  = { {"op", 4}, {"r", 3}, {"m=0", 1}, {"addr8", 8}, {0, 0} };
static const Field F_MX[] = { {"op", 4}, {"r", 3}, {"m=1", 1}, {"rb", 3}, {"imm5", 5}, {0, 0} };
static const Field F_B[]  = { {"op", 4}, {"cond", 4}, {"addr8", 8}, {0, 0} };
static const Field F_S[]  = { {"op", 4}, {"r", 3}, {"s", 1}, {"00000000", 8}, {0, 0} };
static const Field F_N[]  = { {"op", 4}, {"000000000000", 12}, {0, 0} };

const char *const FORMAT_NAMES[FMT_COUNT] = { "R", "I", "L", "M", "MX", "B", "S", "N" };
const Field *const FORMATS[FMT_COUNT] = { F_R, F_I, F_L, F_M, F_MX, F_B, F_S, F_N };

const IsaRow ISA_TABLE[] = {
    {"HALT", OP_HALT, "N", "HALT", "stop the CPU", "-"},
    {"ADD", OP_ADD, "R", "ADD rd, rs, rt", "rd = rs + rt", "ZNCV"},
    {"SUB", OP_SUB, "R", "SUB rd, rs, rt", "rd = rs - rt", "ZNCV"},
    {"MUL", OP_MUL, "R", "MUL rd, rs, rt", "rd = rs * rt (low 16 bits)", "ZNCV"},
    {"AND", OP_AND, "R", "AND rd, rs, rt", "rd = rs & rt", "ZN"},
    {"OR", OP_OR, "R", "OR rd, rs, rt", "rd = rs | rt", "ZN"},
    {"ADDI", OP_ADDI, "I", "ADDI rd, rs, imm6", "rd = rs + imm6", "ZNCV"},
    {"LI", OP_LI, "L", "LI rd, imm9", "rd = imm9", "-"},
    {"LD", OP_LD, "M/MX", "LD r, addr | LD r, [rb+imm5]", "r = M[address]", "-"},
    {"ST", OP_ST, "M/MX", "ST r, addr | ST r, [rb+imm5]", "M[address] = r", "-"},
    {"CMP", OP_CMP, "R", "CMP rs, rt", "set flags from rs - rt", "ZNCV"},
    {"Bcc", OP_BR, "B", "JMP|BEQ|BNE|BLT|BGE|BGT|BLE addr", "if condition: PC = addr", "-"},
    {"CALL", OP_CALL, "B", "CALL addr", "push PC, then PC = addr", "-"},
    {"RET", OP_RET, "N", "RET", "pop PC from the stack", "-"},
    {"PUSH/POP", OP_STK, "S", "PUSH r | POP r", "put r on / take r off the stack", "-"},
    {"OUT", OP_OUT, "S", "OUT r", "print r", "-"},
};
const int ISA_TABLE_SIZE = sizeof(ISA_TABLE) / sizeof(ISA_TABLE[0]);


/* Read the low `bits` bits of value as a signed (two's complement) number.
 * Small fields like imm6 can be negative. If the top bit of the field is 1,
 * the number is negative, so we subtract 2^bits.
 * Example: ADDI R1, R1, -1 stores imm6 = 111111 (63).
 *          The top bit is 1, so 63 - 64 = -1.
 * Example: imm6 = 000011 (3). The top bit is 0, so it stays 3. */
int sign_extend(int value, int bits)
{
    value &= (1 << bits) - 1;
    if (value & (1 << (bits - 1)))
        value -= 1 << bits;
    return value;
}

/* A whole 16-bit word as a signed number: 0xFFFF -> -1, 0x0005 -> 5. */
int to_signed16(int value)
{
    return sign_extend(value, 16);
}

/* ----- splitting an instruction word back into fields ----- */

/* Cut a 16-bit word into its fields with shifts and masks.
 * ">> 12" moves bits 15..12 down to the bottom, "& 0xF" keeps 4 of them.
 *
 * Worked example, LD R1, [SP+1] = 0x83E1 = 1000 001 1 111 00001
 *   op   = bits 15..12 = 1000 = 8      -> LD
 *   rd   = bits 11..9  = 001  = 1      -> R1 (the register we load into)
 *   mode = bit  8      = 1             -> address is [register + offset]
 *   rb   = bits 7..5   = 111  = 7      -> SP
 *   imm5 = bits 4..0   = 00001 = 1     -> offset +1
 * So the CPU reads memory at SP + 1 into R1. */
Decoded decode(uint16_t word)
{
    Decoded d;
    d.word = word;
    d.op   = (word >> 12) & 0xF;
    d.rd   = (word >> 9) & 0x7;
    d.rs   = (word >> 6) & 0x7;
    d.rt   = (word >> 3) & 0x7;
    d.imm6 = sign_extend(word, 6);
    d.imm9 = sign_extend(word, 9);
    d.mode = (word >> 8) & 0x1;
    d.addr8 = word & 0xFF;
    d.rb   = (word >> 5) & 0x7;
    d.imm5 = sign_extend(word, 5);
    d.cond = (word >> 8) & 0xF;
    return d;
}

/* Which format an instruction uses, from its opcode. LD and ST have two
 * formats, so for them we also look at the mode bit:
 * LD R1, n (mode 0, M format) vs LD R1, [SP+1] (mode 1, MX format). */
Format decoded_format(const Decoded *d)
{
    switch (d->op) {
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_AND: case OP_OR: case OP_CMP:
        return FMT_R;
    case OP_ADDI:
        return FMT_I;
    case OP_LI:
        return FMT_L;
    case OP_LD: case OP_ST:
        return d->mode ? FMT_MX : FMT_M;
    case OP_BR: case OP_CALL:
        return FMT_B;
    case OP_STK: case OP_OUT:
        return FMT_S;
    default:
        return FMT_N;
    }
}

/* 0 -> "JMP", 5 -> "BGT". Anything we did not define -> "?". */
const char *cond_name(int cond)
{
    return (cond >= 0 && cond < NUM_CONDS) ? COND_NAMES[cond] : "?";
}

/* The instruction name, like "ADD" or "BNE". */
const char *mnemonic_of(const Decoded *d)
{
    if (d->op == OP_BR)
        return d->cond < NUM_CONDS ? COND_NAMES[d->cond] : "B?";
    if (d->op == OP_STK)
        return d->mode ? "POP" : "PUSH";
    return OP_NAMES[d->op];
}

/* An address by its name if it has one (like "a"), else in hex (like "0x06"). */
void text_address(Text *t, int addr, const SymbolTable *symbols)
{
    int i;

    if (symbols) {
        for (i = 0; i < symbols->count; i++) {
            if (symbols->items[i].value == addr) {
                text_add(t, symbols->items[i].name);
                return;
            }
        }
    }
    text_add(t, "0x");
    text_hex(t, (unsigned)addr, 2);
}

/* Adds "R1" or "R1, " (when comma is 1). Used by text_instruction below. */
static void reg(Text *t, int r, int comma)
{
    text_add(t, REG_NAMES[r]);
    if (comma)
        text_add(t, ", ");
}

/* Turn a 16-bit word back into assembly text, like "MUL R1, R1, R2".
 * This is the opposite of what we did by hand: we wrote the bits, and this
 * reads them back so the printout can show what each word means.
 * The tests use it to check our hand-written bits match the assembly we meant.
 * Example: 0xB50D -> op 1011 (branch), cond 0101 (BGT), addr8 0x0D
 *          -> "BGT recurse" (the name comes from the symbol table). */
void text_instruction(Text *t, uint16_t word, const SymbolTable *symbols)
{
    Decoded d = decode(word);

    text_add(t, mnemonic_of(&d));
    switch (decoded_format(&d)) {
    case FMT_R:
        text_char(t, ' ');
        if (d.op != OP_CMP)
            reg(t, d.rd, 1);
        reg(t, d.rs, 1);
        reg(t, d.rt, 0);
        break;
    case FMT_I:
        text_char(t, ' ');
        reg(t, d.rd, 1);
        reg(t, d.rs, 1);
        text_int(t, d.imm6);
        break;
    case FMT_L:
        text_char(t, ' ');
        reg(t, d.rd, 1);
        text_int(t, d.imm9);
        break;
    case FMT_M:
        text_char(t, ' ');
        reg(t, d.rd, 1);
        text_address(t, d.addr8, symbols);
        break;
    case FMT_MX:
        text_char(t, ' ');
        reg(t, d.rd, 1);
        text_char(t, '[');
        reg(t, d.rb, 0);
        if (d.imm5 > 0)
            text_char(t, '+');
        if (d.imm5 != 0)
            text_int(t, d.imm5);
        text_char(t, ']');
        break;
    case FMT_B:
        text_char(t, ' ');
        text_address(t, d.addr8, symbols);
        break;
    case FMT_S:
        text_char(t, ' ');
        reg(t, d.rd, 0);
        break;
    default:            /* HALT or RET have no operands */
        break;
    }
}

/* The word in binary with a space between fields, like "0011 001 001 010 000".
 * It walks through the field list of the word's format from bit 15 down,
 * printing each field's bits and then a space. */
void text_fields(Text *t, uint16_t word)
{
    Decoded d = decode(word);
    const Field *field = FORMATS[decoded_format(&d)];
    int pos = 16;

    for (; field->name; field++) {
        if (pos < 16)
            text_char(t, ' ');
        pos -= field->width;
        text_bin(t, (unsigned)(word >> pos), field->width);
    }
}
