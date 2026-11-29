/*
 * layout_run.h
 * Runs the factorial program and keeps a picture of memory (a snapshot)
 * after loading, right after every CALL to factorial, and at the end.
 * "spartan layout" prints these, gen_report.c turns them into the report, and the
 * tests check them.
 */
#ifndef LAYOUT_RUN_H
#define LAYOUT_RUN_H

#include "layout.h"

#define MAX_SNAPS     12
#define MAX_RUN_STEPS 100
#define MAX_RETURNS   10

/* What a stack word is, so we can say it in the printout. */
enum { TAG_NONE, TAG_ARG, TAG_RET };

enum { SNAP_LOAD, SNAP_CALL, SNAP_END };

typedef struct {
    int kind;                   /* SNAP_LOAD, SNAP_CALL or SNAP_END */
    int call_no;                /* 1 for the first call to factorial ... */
    int k;                      /* the argument of that call */
    int after_step;             /* how many instructions ran before this picture */
    int pc, sp;
    uint16_t regs[NUM_REGS];
    uint16_t mem[MEM_SIZE];
    char tag[MEM_SIZE];
} Snapshot;

/* One return from factorial: factorial(k) gave value */
typedef struct {
    int k, value, step;
} Return;

typedef struct {
    Snapshot snaps[MAX_SNAPS];
    int snap_count;
    StepRecord steps[MAX_RUN_STEPS];
    int step_count;
    Return returns[MAX_RETURNS];
    int return_count;
    int output;
    int deepest_sp;             /* lowest SP seen, to show how far the stack grew */
    SymbolTable symbols;
} Run;

void run_program(Run *run);

#endif
