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
 *     ./spartan layout             assignment 2: factorial(4) and the four memory
 *                                  segments at load, at each call and at the end
 *     ./spartan layout --quiet     just print the answer of factorial(4)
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
#include "layout_show.h"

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
           "  layout [--quiet]        program layout: factorial(4) and the four memory segments\n"
           "\n"
           "programs:\n");
    for (i = 0; i < PROGRAM_COUNT; i++)
        printf("  %-10s %s\n", PROGRAMS[i].name, PROGRAMS[i].title);
    printf("  %-10s %s\n", "factorial", "Recursive factorial(4), run with: spartan layout");
}

/* Accept "add", "add.asm" or "programs/add.asm": keep the part after the last '/'
 * and before the first '.'. Example: "programs/add.asm" -> "add". */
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

/* "./spartan run add": the whole assignment 1 flow in one place.
 *   1. cpu_init     power on, everything is 0, PC = 0x00
 *   2. put_in_ram   copy our hand-made binary into RAM
 *   3. cpu_step     fetch, decode, execute, again and again until HALT
 * With --quiet only the last line is printed: "Program output: 12". */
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

/* "./spartan layout": assignment 2. run_program() (layout_run.c) loads
 * factorial into the four segments and runs it on the same CPU, taking a
 * snapshot of memory after loading, after each CALL, and after HALT.
 * Here we just print them in order, with the instructions that ran
 * in between. Snapshots: load, call 1, call 2, call 3, call 4, end. */
static int cmd_layout(int quiet)
{
    static Run run;
    int i, step = 0;
    const Snapshot *prev = 0;

    run_program(&run);
    if (quiet) {
        printf("Program output: %d\n", run.output);
        return 0;
    }

    printf("\nSPARTAN-16: program layout and execution of factorial(4)\n\n");
    show_program();

    for (i = 0; i < run.snap_count; i++) {
        const Snapshot *snap = &run.snaps[i];

        show_steps(&run, step, snap->after_step);
        step = snap->after_step;
        if (snap->kind == SNAP_END)
            show_returns(&run);
        show_snapshot(&run, snap, prev);
        prev = snap;
    }

    printf("Program output: %d   (%d instructions, %d recursive calls, stack grew down to 0x%02X)\n",
           run.output, run.step_count, run.snaps[run.snap_count - 2].call_no, run.deepest_sp);
    return 0;
}

/* "./spartan isa": the instruction table and the field layout of each format. */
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

/* Read the command (argv[1]) and call the matching cmd_ function. */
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
        printf("%-10s %s  (%s)\n", "factorial", "Recursive factorial(4), run with: spartan layout",
               "programs/factorial.c");
        return 0;
    }
    if (text_equal(argv[1], "layout")) {
        if (argc > 3 || (argc == 3 && !text_equal(argv[2], "-q") && !text_equal(argv[2], "--quiet"))) {
            usage();
            return 2;
        }
        return cmd_layout(argc == 3);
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
    /* "run factorial" is the same as "layout" */
    if (!prog && target && text_equal(argv[1], "run")) {
        const char *p, *start = target;
        for (p = target; *p; p++)
            if (*p == '/')
                start = p + 1;
        if (text_equal(start, "factorial") || text_equal(start, "factorial.c"))
            return cmd_layout(quiet);
    }
    if (!prog) {
        printf("error: %s needs a program name: add or multiply (factorial: spartan layout)\n\n", argv[1]);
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
