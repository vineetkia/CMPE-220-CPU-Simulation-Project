/*
 * test_spartan.c
 * Tests for the CPU simulator and our two programs (binary written by hand).
 * Run them with:  make test
 * Like the simulator, the tests only use the C library for printing.
 */
#include <stdio.h>

#include "cpu.h"
#include "display.h"
#include "programs.h"

static int checks = 0, failures = 0;

/* CHECK(something that should be true, message). If it is false we print
 * the file, the line and the message, and count a failure. Example:
 *     CHECK(run.output == 24, "printed %d", run.output);
 * prints "FAIL tests/...: printed 23" if the answer was ever wrong. */
#define CHECK(cond, ...)                                              \
    do {                                                              \
        checks++;                                                     \
        if (!(cond)) {                                                \
            failures++;                                               \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);             \
            printf(__VA_ARGS__);                                      \
            printf("\n");                                             \
        }                                                             \
    } while (0)

/* Put some words into RAM by hand and run them until HALT. */
static void run_words(CPU *cpu, const char *const *bits, int count)
{
    int i;

    cpu_init(cpu);
    for (i = 0; i < count; i++)
        cpu->memory.words[i] = bin(bits[i]);
    cpu_run(cpu, 0);
}

/* Load one of our two programs into RAM and run it until HALT. */
static void run_program(CPU *cpu, const char *name)
{
    const HandProgram *prog = find_program(name);

    cpu_init(cpu);
    put_in_ram(&cpu->memory, prog);
    cpu_run(cpu, &prog->names);
}

/* ----- our two programs ----- */

/* add must print 12, store 12 in c (0x08), and take 6 instructions. */
static void test_add_program(void)
{
    static CPU cpu;
    run_program(&cpu, "add");
    CHECK(cpu.out_port.count == 1 && cpu.out_port.values[0] == 12, "add printed %u", cpu.out_port.values[0]);
    CHECK(cpu.memory.words[0x08] == 12, "c in RAM is %u", cpu.memory.words[0x08]);
    CHECK(cpu.steps == 6, "add took %d instructions", cpu.steps);
}

/* multiply must print 15 (5 + 5 + 5), using only ADD. */
static void test_multiply_program(void)
{
    static CPU cpu;
    const HandProgram *prog = find_program("multiply");
    int i, uses_mul = 0;

    run_program(&cpu, "multiply");
    CHECK(cpu.out_port.count == 1 && cpu.out_port.values[0] == 15, "multiply printed %u", cpu.out_port.values[0]);
    CHECK(cpu.memory.words[0x0E] == 15 && cpu.memory.words[0x0D] == 0, "result/b in RAM are wrong");
    CHECK(cpu.steps == 28, "multiply took %d instructions", cpu.steps);

    /* the point of this program: it must not use the MUL instruction */
    for (i = 0; i < prog->code_count; i++)
        if ((bin(prog->words[i].bits) >> 12) == OP_MUL)
            uses_mul = 1;
    CHECK(!uses_mul, "multiply uses the MUL instruction");
}

/* Our hand-written binary must decode back to the assembly we wrote next to it. */
static void test_hand_encoding(void)
{
    int p, i;

    for (p = 0; p < PROGRAM_COUNT; p++) {
        const HandProgram *prog = &PROGRAMS[p];
        for (i = 0; i < prog->code_count; i++) {
            const char *bits = prog->words[i].bits;
            const char *c;
            int digits = 0;
            Text text;

            for (c = bits; *c; c++)
                if (*c == '0' || *c == '1')
                    digits++;
            CHECK(digits == 16, "%s word %d has %d bits", prog->name, i, digits);
            text_clear(&text);
            text_instruction(&text, bin(bits), &prog->names);
            CHECK(text_equal(text.s, prog->words[i].assembly), "%s 0x%02X: binary %s decodes to '%s', table says '%s'",
                  prog->name, i, bits, text.s, prog->words[i].assembly);
        }
    }
}

/* ----- the CPU parts ----- */

/* 3 ticks per instruction: add (6 instructions) = 18 ticks, and the
 * second instruction uses ticks 4, 5 and 6. */
static void test_clock(void)
{
    static CPU cpu;
    static StepRecord rec;

    run_program(&cpu, "add");
    CHECK(cpu.clock.cycle == 18, "6 instructions took %lu ticks, should be 18", cpu.clock.cycle);

    cpu_init(&cpu);
    put_in_ram(&cpu.memory, find_program("add"));
    cpu_step(&cpu, 0, &rec);
    cpu_step(&cpu, 0, &rec);
    CHECK(rec.clock[0] == 4 && rec.clock[1] == 5 && rec.clock[2] == 6,
          "instruction 2 ticks are %lu %lu %lu", rec.clock[0], rec.clock[1], rec.clock[2]);
}

/* The flag examples from alu_compute() in components.c. */
static void test_alu_and_flags(void)
{
    Flags flags = {0, 0, 0, 0};
    ALU alu;

    alu.flags = &flags;
    CHECK(alu_compute(&alu, OP_ADD, 0xFFFF, 1) == 0 && flags.z == 1 && flags.c == 1, "0xFFFF + 1");
    CHECK(alu_compute(&alu, OP_SUB, 3, 5) == 0xFFFE && flags.n == 1 && flags.c == 1, "3 - 5");
    CHECK(alu_compute(&alu, OP_ADD, 0x7FFF, 1) == 0x8000 && flags.v == 1, "0x7FFF + 1");
    CHECK(alu_compute(&alu, OP_MUL, 300, 300) == ((300 * 300) & 0xFFFF) && flags.c == 1, "300 x 300");
}

/* Memory is only reached through MAR, MDR and the bus: a store must show
 * up as a MEM WRITE on the bus, with MAR = the address and MDR = the value. */
static void test_fetch_uses_mar_mdr_and_bus(void)
{
    static const char *const words[] = {
        "0111 001 000000101",       /* LI R1, 5 */
        "1001 001 0 00100000",      /* ST R1, 0x20 */
        "0000 000000000000",        /* HALT */
    };
    static CPU cpu;
    static StepRecord rec;
    int i;

    cpu_init(&cpu);
    for (i = 0; i < 3; i++)
        cpu.memory.words[i] = bin(words[i]);
    cpu_step(&cpu, 0, &rec);
    cpu_step(&cpu, 0, &rec);   /* ST R1, 0x20 */

    CHECK(rec.bus_count == 2, "ST made %d bus transfers", rec.bus_count);
    CHECK(rec.bus_log[0].phase == PHASE_FETCH && rec.bus_log[0].kind == XFER_READ &&
          rec.bus_log[0].addr == 1 && rec.bus_log[0].data == bin(words[1]), "fetch transfer is wrong");
    CHECK(rec.bus_log[1].phase == PHASE_EXECUTE && rec.bus_log[1].kind == XFER_WRITE &&
          rec.bus_log[1].addr == 0x20 && rec.bus_log[1].data == 5, "store transfer is wrong");
    CHECK(rec.mar == 0x20 && rec.mdr == 5, "MAR=%X MDR=%X", rec.mar, rec.mdr);
    CHECK(text_equal(cpu.bus.control, "MEM WRITE"), "control bus says %s", cpu.bus.control);
    CHECK(cpu.memory.words[0x20] == 5, "memory not written");
}

/* LI R0, 5 must not change R0, and CMP 3 with 5 must set N (negative) and C (borrow). */
static void test_r0_stays_zero(void)
{
    static const char *const words[] = {
        "0111 000 000000101",       /* LI R0, 5 */
        "0111 001 000000011",       /* LI R1, 3 */
        "0111 010 000000101",       /* LI R2, 5 */
        "1010 000 001 010 000",     /* CMP R1, R2 */
        "0000 000000000000",        /* HALT */
    };
    static CPU cpu;
    run_words(&cpu, words, 5);
    CHECK(regfile_read(&cpu.regs, 0) == 0, "R0 changed");
    CHECK(cpu.flags.n == 1 && cpu.flags.z == 0 && cpu.flags.c == 1, "flags after 3 - 5");
}

/* Every branch condition with 4 pairs of numbers, negatives too.
 * We build a tiny program for each case: if the branch jumps, it skips
 * the HALT at 0x04 and sets R3 = 1. So R3 = 1 means "the branch was taken". */
static void test_branches(void)
{
    /* for each pair a, b: which of BEQ BNE BLT BGE BGT BLE (conditions 1..6) jump */
    static const struct { int a, b; int taken[7]; } cases[] = {
        { 3,  5, {0, 0, 1, 1, 0, 0, 1}},
        { 5,  5, {0, 1, 0, 0, 1, 0, 1}},
        {-2,  1, {0, 0, 1, 1, 0, 0, 1}},
        { 7, -4, {0, 0, 1, 0, 1, 1, 0}},
    };
    static CPU cpu;
    int i, cond;

    for (i = 0; i < 4; i++) {
        for (cond = 1; cond <= 6; cond++) {
            Text li1, li2, branch;
            const char *words[7];

            /* LI R1, a / LI R2, b / CMP R1, R2 / Bcc 0x05 / HALT / LI R3, 1 / HALT */
            text_clear(&li1);
            text_add(&li1, "0111 001 ");
            text_bin(&li1, (unsigned)cases[i].a, 9);
            text_clear(&li2);
            text_add(&li2, "0111 010 ");
            text_bin(&li2, (unsigned)cases[i].b, 9);
            text_clear(&branch);
            text_add(&branch, "1011 ");
            text_bin(&branch, (unsigned)cond, 4);
            text_add(&branch, " 00000101");
            words[0] = li1.s;
            words[1] = li2.s;
            words[2] = "1010 000 001 010 000";
            words[3] = branch.s;
            words[4] = "0000 000000000000";
            words[5] = "0111 011 000000001";
            words[6] = "0000 000000000000";
            run_words(&cpu, words, 7);
            CHECK((regfile_read(&cpu.regs, 3) == 1) == cases[i].taken[cond],
                  "%d %s %d", cases[i].a, cond_name(cond), cases[i].b);
        }
    }
}

/* PUSH 11, CALL a function, RET back, POP: we must get 11 back and SP
 * must end where it started (0x40). This is the same pattern factorial uses. */
static void test_stack(void)
{
    static const char *const words[] = {
        "0111 111 001000000",       /* 0x00 LI SP, 0x40 */
        "0111 001 000001011",       /* 0x01 LI R1, 11 */
        "1110 001 0 00000000",      /* 0x02 PUSH R1 */
        "1100 0000 00000110",       /* 0x03 CALL 0x06 */
        "1110 010 1 00000000",      /* 0x04 POP R2 */
        "0000 000000000000",        /* 0x05 HALT */
        "0111 001 000000000",       /* 0x06 LI R1, 0 */
        "1101 000000000000",        /* 0x07 RET */
    };
    static CPU cpu;
    run_words(&cpu, words, 8);
    CHECK(regfile_read(&cpu.regs, 2) == 11, "POP gave %d", regfile_read(&cpu.regs, 2));
    CHECK(regfile_read(&cpu.regs, SP) == 0x40, "SP ended at %X", regfile_read(&cpu.regs, SP));
}

/* Our own string helpers: binary, hex and ASCII must come out right. */
static void test_text_binary_and_ascii(void)
{
    char ascii[3];
    Text t;

    word_ascii(0x4869, ascii);          /* "Hi" */
    CHECK(text_equal(ascii, "Hi"), "0x4869 shows as %s", ascii);
    word_ascii(0x8206, ascii);
    CHECK(text_equal(ascii, ".."), "0x8206 shows as %s", ascii);
    value_ascii(0x41, 8, ascii);        /* 8-bit register: one character */
    CHECK(text_equal(ascii, "A"), "8-bit 0x41 shows as %s", ascii);
    value_ascii(0x4142, 16, ascii);     /* 16-bit register: two characters */
    CHECK(text_equal(ascii, "AB"), "16-bit 0x4142 shows as %s", ascii);
    CHECK(bin("0111 001 000000101") == 0x7205, "bin() is wrong");

    text_clear(&t);
    text_bin(&t, 0x8206, 16);
    CHECK(text_equal(t.s, "1000001000000110"), "text_bin gave %s", t.s);
    text_clear(&t);
    text_int(&t, -12);
    text_char(&t, ' ');
    text_hex(&t, 0x1650, 4);
    CHECK(text_equal(t.s, "-12 1650"), "text_int/text_hex gave %s", t.s);
}

/* Run every test, print "ok" or "FAILED" for each, then the totals. */
int main(void)
{
    static const struct { const char *name; void (*run)(void); } tests[] = {
        {"program 1: add two numbers", test_add_program},
        {"program 2: multiply using only ADD", test_multiply_program},
        {"hand-written binary matches assembly", test_hand_encoding},
        {"clock: 3 ticks per instruction", test_clock},
        {"ALU and flags", test_alu_and_flags},
        {"fetch uses MAR, MDR and the bus", test_fetch_uses_mar_mdr_and_bus},
        {"R0 stays zero", test_r0_stays_zero},
        {"branches", test_branches},
        {"stack", test_stack},
        {"text, binary and ASCII helpers", test_text_binary_and_ascii},
    };
    int count = (int)(sizeof tests / sizeof tests[0]);
    int i;

    for (i = 0; i < count; i++) {
        int before = failures;
        tests[i].run();
        printf("%-40s %s\n", tests[i].name, failures == before ? "ok" : "FAILED");
    }
    printf("\n%d tests, %d checks, %d failed\n", count, checks, failures);
    return failures ? 1 : 0;
}
