/*
 * display.c
 * Prints the program and the machine state.
 *
 * How to read the RAM dump:
 *     >   the next instruction (the word PC points to)
 *     *   a word the last instruction wrote
 *   Every word is shown in binary, in hex, and as two ASCII characters
 *   (one per byte, '.' when the byte is not a printable character).
 *   The CPU registers and the ALU are shown the same way: binary, number and ASCII.
 *
 * In the register list, * after a register means the last instruction changed it.
 */
#include <stdio.h>

#include "display.h"

/* A line of '=' and then a title, to split the output into steps. */
static void heading(const char *title)
{
    int i;

    for (i = 0; i < 78; i++)
        putchar('=');
    printf("\n%s\n", title);
}

/* n bits of value in binary, like "00000101". */
static const char *bits_of(unsigned value, int n, Text *t)
{
    text_clear(t);
    text_bin(t, value, n);
    return t->s;
}

/* A printable byte stays as it is, anything else becomes '.'.
 * Printable ASCII is 0x20 (space) to 0x7E (~). Example: 0x41 -> 'A', 0x05 -> '.' */
static char printable(unsigned byte)
{
    return (byte >= 0x20 && byte < 0x7F) ? (char)byte : '.';
}

/* A 16-bit word is two bytes, so it shows as two ASCII characters.
 * Example: 0x4142 -> "AB".  0x0005 -> ".." (neither byte is printable). */
void word_ascii(uint16_t word, char out[3])
{
    out[0] = printable((word >> 8) & 0xFF);
    out[1] = printable(word & 0xFF);
    out[2] = '\0';
}

void value_ascii(unsigned value, int bits, char out[3])
{
    if (bits <= 8) {
        out[0] = printable(value & 0xFF);
        out[1] = '\0';
    } else {
        word_ascii((uint16_t)value, out);
    }
}

/* The last column of the RAM dump. Code words are turned back into assembly
 * (0x1650 -> "ADD R3, R1, R2"), data words show their name ("a = 5"). */
void text_content(Text *t, const HandProgram *prog, int addr, uint16_t word)
{
    int i;

    if (addr < prog->code_count) {
        text_instruction(t, word, &prog->names);
        return;
    }
    for (i = 0; i < prog->names.count; i++) {
        if (prog->names.items[i].value == addr) {
            text_add(t, prog->names.items[i].name);     /* "a = 5" */
            text_add(t, " = ");
            text_uint(t, word);
            return;
        }
    }
    text_add(t, "data = ");
    text_uint(t, word);
}

/* One row per RAM word, for example:
 *    >  0x02  0001011001010000  1650  .P     ADD R3, R1, R2
 * mark, address, binary, hex, ASCII, what the word means. */
void print_ram(const HandProgram *prog, const uint16_t *mem, int pc, const char *written)
{
    int addr;

    printf("     ADDR  BINARY            HEX   ASCII  CONTENT\n");
    for (addr = 0; addr < prog->word_count; addr++) {
        Text bits, content;
        char ascii[3];
        const char *mark = (written && written[addr]) ? "*" : (addr == pc ? ">" : " ");

        text_clear(&content);
        text_content(&content, prog, addr, mem[addr]);
        word_ascii(mem[addr], ascii);
        printf("  %s  0x%02X  %s  %04X  %s     %s\n", mark, addr, bits_of(mem[addr], 16, &bits),
               mem[addr], ascii, content.s);
    }
}

/* Steps 1 to 3 of the output: the program we wrote, our hand translation
 * (line by line, with the binary split into fields), and RAM before we start. */
void print_program(const HandProgram *prog, const CPU *cpu)
{
    int addr, line;

    printf("==============================================================================\n");
    printf("PROGRAM: %s  (%s)\n", prog->name, prog->title);

    if (prog->from_c) {
        heading("STEP 1: THE C PROGRAM");
    } else {
        heading("STEP 1: THE PROGRAM, WRITTEN DIRECTLY IN OUR ASSEMBLY");
    }
    for (line = 0; prog->source[line]; line++)
        printf("    %s\n", prog->source[line]);

    if (prog->from_c) {
        heading("STEP 2: TRANSLATED BY HAND INTO OUR ASSEMBLY, THEN INTO BINARY");
        printf("  ADDR  C LINE                      ASSEMBLY          BINARY (fields)        HEX\n");
    } else {
        heading("STEP 2: OUR ASSEMBLY TURNED INTO BINARY BY HAND");
        printf("  ADDR  COMMENT                     ASSEMBLY          BINARY (fields)        HEX\n");
    }
    for (addr = 0; addr < prog->word_count; addr++) {
        const ProgramWord *w = &prog->words[addr];
        uint16_t word = bin(w->bits);
        Text fields;

        text_clear(&fields);
        if (addr < prog->code_count)
            text_fields(&fields, word);
        else
            text_bin(&fields, word, 16);
        printf("  0x%02X  %-27s %-17s %-22s %04X\n", addr, w->note, w->assembly, fields.s, word);
    }

    heading("STEP 3: THE BINARY PUT INTO RAM BY HAND (the program starts at 0x00, PC = 00)");
    print_ram(prog, cpu->memory.words, (int)cpu->pc.value, 0);

    heading("STEP 4: RUN IT (each instruction = fetch, decode, execute = 3 clock ticks)");
}

/* One special purpose register: binary, hex, decimal, ASCII. */
static void print_register(const char *name, unsigned value, int bits)
{
    Text b, hex;
    char ascii[3];

    text_clear(&hex);
    text_add(&hex, "0x");
    text_hex(&hex, value, bits / 4);
    value_ascii(value, bits, ascii);
    printf("    %-5s %-16s  %-6s  %-7u  %s\n", name, bits_of(value, bits, &b), hex.s, value, ascii);
}

/* Step 4, once per instruction: the 3 clock ticks (what fetch, decode and
 * execute did), then the registers, flags, ALU, and the whole RAM block.
 * Everything comes from rec, the snapshot cpu_step() took. */
void print_step(const HandProgram *prog, const StepRecord *rec)
{
    Text b1, b2, b3;
    char a1[3], a2[3], a3[3];
    int i;

    printf("==============================================================================\n");
    printf("INSTRUCTION %d   (clock ticks %lu to %lu)   %s\n",
           rec->step, rec->clock[0], rec->clock[2], rec->text.s);
    printf("  tick %-3lu FETCH    %s\n", rec->clock[0], rec->fetch.s);
    printf("  tick %-3lu DECODE   %s\n", rec->clock[1], rec->decode.s);
    printf("  tick %-3lu EXECUTE  %s\n", rec->clock[2], rec->effect.s);
    if (rec->has_output)
        printf("  OUTPUT   %u\n", rec->output);

    /* the CPU: special purpose registers */
    printf("\n  CPU special purpose registers\n");
    printf("    %-5s %-16s  %-6s  %-7s  %s\n", "", "binary", "hex", "decimal", "ASCII");
    print_register("PC", (unsigned)rec->next_pc, 8);
    print_register("IR", rec->ir, 16);
    print_register("MAR", rec->mar, 8);
    print_register("MDR", rec->mdr, 16);
    printf("    FLAGS  Z=%d N=%d C=%d V=%d\n", rec->flags.z, rec->flags.n, rec->flags.c, rec->flags.v);

    /* general purpose registers, two per line */
    printf("  CPU general purpose registers (binary, decimal, ASCII)\n");
    for (i = 0; i < 4; i++) {
        value_ascii(rec->regs[i], 16, a1);
        value_ascii(rec->regs[i + 4], 16, a2);
        printf("    %-2s = %s (%5u) %s%s    %-2s = %s (%5u) %s%s\n",
               REG_NAMES[i], bits_of(rec->regs[i], 16, &b1), rec->regs[i], a1, rec->reg_written[i] ? " *" : "  ",
               REG_NAMES[i + 4], bits_of(rec->regs[i + 4], 16, &b2), rec->regs[i + 4], a2,
               rec->reg_written[i + 4] ? " *" : "");
    }

    /* the ALU */
    printf("  CPU ALU (binary, decimal, ASCII)\n");
    if (rec->alu.used) {
        value_ascii(rec->alu.a, 16, a1);
        value_ascii(rec->alu.b, 16, a2);
        value_ascii(rec->alu.result, 16, a3);
        printf("    %s  A = %s (%u) %s   B = %s (%u) %s\n         result = %s (%u) %s\n", rec->alu.op,
               bits_of(rec->alu.a, 16, &b1), rec->alu.a, a1, bits_of(rec->alu.b, 16, &b2), rec->alu.b, a2,
               bits_of(rec->alu.result, 16, &b3), rec->alu.result, a3);
    } else {
        printf("    not used by this instruction\n");
    }

    /* the RAM */
    printf("\n  RAM (> next instruction, * just written)\n");
    print_ram(prog, rec->mem, rec->halted ? -1 : rec->next_pc, rec->mem_written);
}
