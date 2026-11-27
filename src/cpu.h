/*
 * cpu.h
 * The SPARTAN-16 CPU. It connects the parts from components.h and runs the
 * instruction cycle (fetch, decode, execute), one clock tick per phase.
 */
#ifndef CPU_H
#define CPU_H

#include "components.h"

/* Everything about the machine after one instruction ran.
 * The trace printer and the report are built from these. */
typedef struct {
    int step;                   /* 1 for the first instruction, 2 for the next ... */
    unsigned long clock[3];     /* the clock tick of the fetch, decode and execute */
    Text fetch;                 /* what the fetch did */
    Text decode;                /* what the decode found */
    Text effect;                /* what the execute did, like "R3 <- 5 + 7 = 12" */
    int pc;                     /* address the instruction came from */
    unsigned ir;
    Text text;                  /* the instruction as text, like "ADD R3, R1, R2" */
    uint16_t regs[NUM_REGS];
    Flags flags;
    int next_pc;
    unsigned mar, mdr;
    uint16_t mem[MEM_SIZE];
    char mem_written[MEM_SIZE]; /* 1 for each word this instruction wrote */
    char reg_written[NUM_REGS]; /* 1 for each register this instruction wrote */
    int has_output;
    unsigned output;
    int halted;
    BusTransfer bus_log[MAX_TRANSFERS];
    int bus_count;
    AluRecord alu;
} StepRecord;

/* The whole computer. */
typedef struct {
    /* special purpose registers */
    Register pc, ir, mar, mdr;
    Flags flags;
    /* general purpose registers R0..R7 */
    RegisterFile regs;
    /* the rest of the CPU */
    ALU alu;
    Clock clock;
    /* outside the CPU, connected by the system bus */
    SystemBus bus;
    Memory memory;
    OutputPort out_port;

    int halted;
    int steps;
} CPU;

/* What cpu_step() and cpu_run() return */
#define CPU_OK              0
#define CPU_HALTED          1   /* the CPU already ran HALT */
#define CPU_TOO_MANY_STEPS  2   /* stopped after MAX_STEPS, maybe an endless loop */

/* Power on: all registers 0, RAM empty, clock at 0. */
void cpu_init(CPU *cpu);

/* Run one instruction (fetch, decode, execute = 3 clock ticks). */
int cpu_step(CPU *cpu, const SymbolTable *symbols, StepRecord *rec);

/* Run until HALT without keeping the records. */
int cpu_run(CPU *cpu, const SymbolTable *symbols);

#endif
