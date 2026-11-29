/*
 * main.c
 * The SPARTAN-16 command line tool.
 *
 * Build it with "make", then:
 *     ./spartan run add            program 1: add two numbers (5 + 7)
 *     ./spartan run multiply       program 2: multiply using only ADD (5 x 3)
 *     ./spartan run add --quiet    just print the answer
 *     ./spartan list               list the programs
 *     ./spartan isa                print the instruction table
 *     ./spartan source add         print the program we wrote first (C or assembly)
 *
 * "run" shows the whole thing:
 *     1. the program we wrote first: add.asm (assembly) or multiply.c (C)
 *     2. our hand translation into assembly (multiply only) and binary
 *     3. RAM after we put the binary in by hand
 *     4. every instruction: the clock ticks for fetch, decode and execute,
 *        then the CPU registers, the ALU and the RAM
 */
#include <stdio.h>

#include "cpu.h"
#include "display.h"
#include "programs.h"

static void usage(void)
{
    int i;

    printf("usage: spartan <command> [options]\n"
           "\n"
           "commands:\n"
           "  run PROGRAM [--quiet]   run a program and show every step\n"
           "  list                    list the programs\n"
           "  isa                     print the instruction table\n"
           "  source PROGRAM          print the program we wrote first (C or assembly)\n"
           "\n"
           "programs:\n");
    for (i = 0; i < PROGRAM_COUNT; i++)
        printf("  %-10s %s\n", PROGRAMS[i].name, PROGRAMS[i].title);
}

/* Accept "add", "add.asm" or "programs/add.asm": keep the part after the last '/'
 * and before the first '.'. */
static const HandProgram *program_from_arg(const char *arg)
{
    char name[32];
    const char *p, *start = arg;
    int n = 0;

    for (p = arg; *p; p++)
        if (*p == '/')
            start = p + 1;
    for (p = start; *p && *p != '.' && n < 31; p++)
        name[n++] = *p;
    name[n] = '\0';
    return find_program(name);
}

static int cmd_run(const HandProgram *prog, int quiet)
{
    static CPU cpu;
    static StepRecord rec;
    int i, result;

    /* power on, then put our hand-made binary into RAM */
    cpu_init(&cpu);
    put_in_ram(&cpu.memory, prog);

    if (!quiet)
        print_program(prog, &cpu);

    /* fetch, decode, execute until HALT */
    while (!cpu.halted) {
        result = cpu_step(&cpu, &prog->names, &rec);
        if (result == CPU_TOO_MANY_STEPS) {
            printf("error: stopped after %d instructions, maybe an endless loop?\n", MAX_STEPS);
            return 1;
        }
        if (!quiet)
            print_step(prog, &rec);
    }

    if (!quiet) {
        printf("==============================================================================\n");
        printf("Halted after %d instructions (%lu clock ticks).\n", cpu.steps, cpu.clock.cycle);
    }
    printf("Program output: ");
    if (cpu.out_port.count == 0)
        printf("(none)");
    for (i = 0; i < cpu.out_port.count; i++)
        printf("%s%u", i ? " " : "", cpu.out_port.values[i]);
    printf("\n");
    return 0;
}

static int cmd_isa(void)
{
    int i;

    printf("%-9s %-6s %-5s %-34s %-40s %s\n", "NAME", "OPCODE", "FMT", "SYNTAX", "WHAT IT DOES", "FLAGS");
    for (i = 0; i < ISA_TABLE_SIZE; i++) {
        const IsaRow *row = &ISA_TABLE[i];
        Text opcode;

        text_clear(&opcode);
        text_bin(&opcode, (unsigned)row->opcode, 4);
        printf("%-9s %-6s %-5s %-34s %-40s %s\n", row->name, opcode.s, row->format, row->syntax,
               row->what, row->flags);
    }
    printf("\nInstruction formats (bit 15 on the left):\n");
    for (i = 0; i < FMT_COUNT; i++) {
        const Field *field;
        printf("  %-3s ", FORMAT_NAMES[i]);
        for (field = FORMATS[i]; field->name; field++)
            printf("%s%s(%d)", field == FORMATS[i] ? "" : " | ", field->name, field->width);
        printf("\n");
    }
    return 0;
}

int main(int argc, char **argv)
{
    const HandProgram *prog = 0;
    const char *target = 0;
    int quiet = 0, i;

    if (argc < 2) {
        usage();
        return 1;
    }
    if (text_equal(argv[1], "isa"))
        return cmd_isa();
    if (text_equal(argv[1], "list")) {
        for (i = 0; i < PROGRAM_COUNT; i++)
            printf("%-10s %s  (%s)\n", PROGRAMS[i].name, PROGRAMS[i].title, PROGRAMS[i].source_file);
        return 0;
    }
    if (!text_equal(argv[1], "run") && !text_equal(argv[1], "source")) {
        usage();
        return 1;
    }

    for (i = 2; i < argc; i++) {
        if (text_equal(argv[i], "-q") || text_equal(argv[i], "--quiet")) {
            quiet = 1;
        } else if (!target) {
            target = argv[i];
        } else {
            printf("error: unexpected argument '%s'\n\n", argv[i]);
            usage();
            return 2;
        }
    }
    if (target)
        prog = program_from_arg(target);
    if (!prog) {
        printf("error: %s needs a program name: add or multiply\n\n", argv[1]);
        usage();
        return 2;
    }

    if (text_equal(argv[1], "source")) {
        for (i = 0; prog->source[i]; i++)
            printf("%s\n", prog->source[i]);
        return 0;
    }
    return cmd_run(prog, quiet);
}
