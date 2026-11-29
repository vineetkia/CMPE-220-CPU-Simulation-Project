/*
 * layout_run.c
 * Runs the program one instruction at a time and takes the snapshots.
 */
#include "layout_run.h"

static char tags[MEM_SIZE];     /* what each stack word is right now */

static void take_snapshot(Run *run, const CPU *cpu, int kind)
{
    Snapshot *s = &run->snaps[run->snap_count++];
    int i;

    s->kind = kind;
    s->after_step = run->step_count;
    s->pc = (int)cpu->pc.value;
    s->sp = regfile_read(&cpu->regs, SP);
    for (i = 0; i < NUM_REGS; i++)
        s->regs[i] = (uint16_t)regfile_read(&cpu->regs, i);
    for (i = 0; i < MEM_SIZE; i++) {
        s->mem[i] = cpu->memory.words[i];
        s->tag[i] = tags[i];
    }
    s->call_no = 0;
    s->k = 0;
    if (kind == SNAP_CALL) {
        s->k = s->mem[(s->sp + 1) & ADDR_MASK];
        for (i = 0; i < run->snap_count; i++)
            if (run->snaps[i].kind == SNAP_CALL)
                s->call_no++;
    }
}

void run_program(Run *run)
{
    static CPU cpu;
    int i;

    run->snap_count = 0;
    run->step_count = 0;
    run->return_count = 0;
    run->output = 0;
    for (i = 0; i < MEM_SIZE; i++)
        tags[i] = TAG_NONE;

    make_symbols(&run->symbols);
    load_program(&cpu);
    run->deepest_sp = STACK_TOP;
    take_snapshot(run, &cpu, SNAP_LOAD);

    while (!cpu.halted && run->step_count < MAX_RUN_STEPS) {
        StepRecord *rec = &run->steps[run->step_count];
        Decoded d;
        int sp;

        cpu_step(&cpu, &run->symbols, rec);
        run->step_count++;
        d = decode((uint16_t)rec->ir);
        sp = regfile_read(&cpu.regs, SP);
        if (sp < run->deepest_sp)
            run->deepest_sp = sp;

        if (rec->has_output)
            run->output = (int)rec->output;

        if (d.op == OP_STK && d.mode == 0)          /* PUSH: an argument */
            tags[sp & ADDR_MASK] = TAG_ARG;
        if (d.op == OP_CALL) {                      /* CALL: a return address */
            tags[sp & ADDR_MASK] = TAG_RET;
            take_snapshot(run, &cpu, SNAP_CALL);
        }
        if (d.op == OP_RET && run->return_count < MAX_RETURNS) {
            /* RET popped the return address, so k is now at SP */
            Return *r = &run->returns[run->return_count++];
            r->k = cpu.memory.words[sp & ADDR_MASK];
            r->value = regfile_read(&cpu.regs, 2);
            r->step = run->step_count;
        }
    }
    take_snapshot(run, &cpu, SNAP_END);
}
