/*
 * cpu.c
 * Connects the parts from components.c and runs the instruction cycle.
 * Every phase takes one tick of the clock:
 *
 *   tick 1  FETCH    MAR <- PC, read memory over the bus into MDR, IR <- MDR, PC <- PC + 1
 *   tick 2  DECODE   the control unit splits IR into opcode, registers and immediate
 *   tick 3  EXECUTE  use the ALU, read/write memory over the bus, update registers
 *
 * cpu_step() runs one instruction and fills in a StepRecord, which is a
 * snapshot of the whole machine after that instruction.
 */
#include "cpu.h"

/* Power on: every register is 0 (so PC = 0x00, where the program starts),
 * RAM is empty and the clock is at 0. We then put the program into RAM by hand
 * (put_in_ram() in programs.c). */
void cpu_init(CPU *cpu)
{
    static const CPU POWER_OFF;     /* all zeros */

    *cpu = POWER_OFF;
    sysbus_init(&cpu->bus, &cpu->memory, &cpu->out_port);
    cpu->alu.flags = &cpu->flags;
    register_init(&cpu->pc, "PC", 8);
    register_init(&cpu->ir, "IR", 16);
    register_init(&cpu->mar, "MAR", 8);
    register_init(&cpu->mdr, "MDR", 16);
}

/* Hex with at least 2 digits, like "0A" or "100". Only used for the printout. */
static void hex2(Text *t, unsigned value)
{
    text_hex(t, value, value > 0xFFF ? 4 : value > 0xFF ? 3 : 2);
}

/* Memory access always goes through MAR, MDR and the system bus, never
 * straight into the memory array. That is how the real CPU works:
 *   read:  MAR <- address, the bus brings the word back, MDR <- word
 *   write: MAR <- address, MDR <- value, the bus carries it to RAM */
static unsigned mem_read(CPU *cpu, int addr, BusPhase phase)
{
    register_load(&cpu->mar, addr);
    register_load(&cpu->mdr, (int)sysbus_read(&cpu->bus, (int)cpu->mar.value, phase));
    return cpu->mdr.value;
}

static void mem_write(CPU *cpu, int addr, int value, StepRecord *rec)
{
    register_load(&cpu->mar, addr);
    register_load(&cpu->mdr, value);
    sysbus_write(&cpu->bus, (int)cpu->mar.value, (int)cpu->mdr.value, PHASE_EXECUTE);
    rec->mem_written[cpu->mar.value] = 1;
}

/* Write a register and mark it as changed, so the printout can highlight it. */
static void set_reg(CPU *cpu, int n, int value, StepRecord *rec)
{
    if (regfile_write(&cpu->regs, n, value))
        rec->reg_written[n] = 1;
}

/* Run the ALU on two registers: ADD, SUB, MUL, AND, OR.
 * Example: ADD R3, R1, R2 with R1 = 5, R2 = 7 -> R3 = 12.
 * The text "R3 <- 5 + 7 = 12" is what the trace shows for this step. */
static void exec_alu(CPU *cpu, const Decoded *d, StepRecord *rec)
{
    static const char SIGNS[] = "?+-x&|";   /* indexed by opcode 1..5 */
    int a = regfile_read(&cpu->regs, d->rs);
    int b = regfile_read(&cpu->regs, d->rt);
    unsigned result = alu_compute(&cpu->alu, d->op, a, b);
    Text *e = &rec->effect;

    set_reg(cpu, d->rd, (int)result, rec);
    /* like "R3 <- 5 + 7 = 12" */
    text_add(e, REG_NAMES[d->rd]);
    text_add(e, " <- ");
    text_int(e, a);
    text_char(e, ' ');
    text_char(e, SIGNS[d->op]);
    text_char(e, ' ');
    text_int(e, b);
    text_add(e, " = ");
    text_uint(e, result);
}

/* LD and ST. There are two ways to give the address:
 *   mode 0, a fixed address:   LD R1, n        -> address 0x40
 *   mode 1, register + offset: LD R1, [SP+1]   -> address SP + 1
 * Mode 1 is what factorial uses to find its argument k on the stack:
 * after CALL, SP points at the return address and k is one word above it. */
static void exec_load_store(CPU *cpu, const Decoded *d, const SymbolTable *symbols, StepRecord *rec)
{
    Text where, label;
    Text *e = &rec->effect;
    int addr;

    /* "M[0x06] (a)" when the address has a name, else just "M[0x06]" */
    text_clear(&where);
    text_clear(&label);
    if (d->mode == 1) {
        addr = (regfile_read(&cpu->regs, d->rb) + d->imm5) & ADDR_MASK;
    } else {
        addr = d->addr8;
        text_address(&label, addr, symbols);
    }
    text_add(&where, "M[0x");
    text_hex(&where, (unsigned)addr, 2);
    text_char(&where, ']');
    if (label.n > 0 && !text_starts(label.s, "0x")) {
        text_add(&where, " (");
        text_add(&where, label.s);
        text_char(&where, ')');
    }

    if (d->op == OP_LD) {
        unsigned value = mem_read(cpu, addr, PHASE_EXECUTE);
        set_reg(cpu, d->rd, (int)value, rec);
        text_add(e, REG_NAMES[d->rd]);          /* "R1 <- M[0x06] (a) = 5" */
        text_add(e, " <- ");
        text_add(e, where.s);
        text_add(e, " = ");
        text_uint(e, value);
    } else {
        int value = regfile_read(&cpu->regs, d->rd);
        mem_write(cpu, addr, value, rec);
        text_add(e, where.s);                   /* "M[0x08] (c) <- R3 = 12" */
        text_add(e, " <- ");
        text_add(e, REG_NAMES[d->rd]);
        text_add(e, " = ");
        text_int(e, value);
    }
}

/* CALL, RET, PUSH and POP all use the stack. R7 is SP. The stack grows
 * down, so PUSH makes SP smaller and POP makes it bigger again.
 *
 *   PUSH R1   SP = SP - 1, then M[SP] = R1      (first move, then write)
 *   POP R1    R1 = M[SP], then SP = SP + 1      (first read, then move)
 *   CALL f    push the return address (PC already points to the next
 *             instruction), then PC = f
 *   RET       pop the return address into PC
 *
 * Example: SP = 0x100, PUSH R1 (R1 = 4)   -> SP = 0xFF, M[0xFF] = 4
 *          then CALL factorial at 0x02     -> SP = 0xFE, M[0xFE] = 0x03
 * 0x03 is where main carries on when factorial does RET. */
static void exec_stack(CPU *cpu, const Decoded *d, StepRecord *rec)
{
    int sp = regfile_read(&cpu->regs, SP);
    Text *e = &rec->effect;

    if (d->op == OP_CALL) {
        sp = (sp - 1) & WORD_MASK;
        set_reg(cpu, SP, sp, rec);
        mem_write(cpu, sp, (int)cpu->pc.value, rec);    /* return address goes on the stack */
        text_add(e, "push return address 0x");
        hex2(e, cpu->pc.value);
        text_add(e, ", PC <- 0x");
        hex2(e, (unsigned)d->addr8);
        register_load(&cpu->pc, d->addr8);
    } else if (d->op == OP_RET) {
        unsigned ret = mem_read(cpu, sp, PHASE_EXECUTE);
        set_reg(cpu, SP, sp + 1, rec);
        register_load(&cpu->pc, (int)ret);
        text_add(e, "pop return address 0x");
        hex2(e, ret);
        text_add(e, ", PC <- 0x");
        hex2(e, ret);
    } else if (d->mode == 0) {      /* PUSH */
        int value;
        sp = (sp - 1) & WORD_MASK;
        set_reg(cpu, SP, sp, rec);
        value = regfile_read(&cpu->regs, d->rd);
        mem_write(cpu, sp, value, rec);
        text_add(e, "SP <- 0x");
        hex2(e, (unsigned)sp);
        text_add(e, ", M[0x");
        hex2(e, (unsigned)sp);
        text_add(e, "] <- ");
        text_add(e, REG_NAMES[d->rd]);
        text_add(e, " = ");
        text_int(e, value);
    } else {                        /* POP */
        unsigned value = mem_read(cpu, sp, PHASE_EXECUTE);
        set_reg(cpu, d->rd, (int)value, rec);
        set_reg(cpu, SP, sp + 1, rec);
        text_add(e, REG_NAMES[d->rd]);
        text_add(e, " <- M[0x");
        hex2(e, (unsigned)sp);
        text_add(e, "] = ");
        text_uint(e, value);
        text_add(e, ", SP <- 0x");
        hex2(e, (unsigned)(sp + 1));
    }
}

/* Run one instruction: fetch, decode, execute, one clock tick each.
 * Afterwards we copy the whole machine into rec, so the printer can show
 * the registers and RAM after this instruction. */
int cpu_step(CPU *cpu, const SymbolTable *symbols, StepRecord *rec)
{
    static const StepRecord EMPTY;      /* all zeros */
    Decoded d;
    Text *e = &rec->effect;
    int pc, i;

    if (cpu->halted)
        return CPU_HALTED;
    if (cpu->steps >= MAX_STEPS)
        return CPU_TOO_MANY_STEPS;

    *rec = EMPTY;
    cpu->bus.log_count = 0;
    cpu->alu.last.used = 0;

    /* 1. FETCH (clock tick 1)
     * Read the word at address PC into IR, then PC = PC + 1.
     * PC moves on now, before we even know what the instruction is,
     * so it already points to the next one. CALL saves exactly this PC.
     * Example: PC = 0x02 -> IR = M[0x02] = 0xC007 (CALL factorial), PC = 0x03 */
    rec->clock[0] = clock_tick(&cpu->clock);
    pc = (int)cpu->pc.value;
    register_load(&cpu->ir, (int)mem_read(cpu, pc, PHASE_FETCH));
    register_load(&cpu->pc, pc + 1);
    /* "MAR <- PC = 02, RAM[02] -> MDR = 1650, IR <- MDR, PC <- 03" */
    text_add(&rec->fetch, "MAR <- PC = ");
    text_hex(&rec->fetch, (unsigned)pc, 2);
    text_add(&rec->fetch, ", RAM[");
    text_hex(&rec->fetch, (unsigned)pc, 2);
    text_add(&rec->fetch, "] -> MDR = ");
    text_hex(&rec->fetch, cpu->mdr.value, 4);
    text_add(&rec->fetch, ", IR <- MDR, PC <- ");
    text_hex(&rec->fetch, cpu->pc.value, 2);

    /* 2. DECODE (clock tick 2)
     * Split IR into its fields. 0xC007 -> opcode 1100 (CALL), addr8 = 0x07 */
    rec->clock[1] = clock_tick(&cpu->clock);
    d = control_decode(cpu->ir.value);
    text_instruction(&rec->text, (uint16_t)cpu->ir.value, symbols);
    text_add(&rec->decode, "IR = ");                /* "IR = 0001 011 001 010 000 -> ADD R3, R1, R2" */
    text_fields(&rec->decode, (uint16_t)cpu->ir.value);
    text_add(&rec->decode, " -> ");
    text_add(&rec->decode, rec->text.s);

    /* 3. EXECUTE (clock tick 3)
     * Do what the opcode says. Each case below is one row of our ISA table. */
    rec->clock[2] = clock_tick(&cpu->clock);
    switch (d.op) {
    case OP_HALT:
        cpu->halted = 1;
        text_add(e, "processor halted");
        break;

    case OP_ADD: case OP_SUB: case OP_MUL: case OP_AND: case OP_OR:
        exec_alu(cpu, &d, rec);
        break;

    case OP_ADDI: {
        int a = regfile_read(&cpu->regs, d.rs);
        unsigned result = alu_compute(&cpu->alu, d.op, a, d.imm6);
        set_reg(cpu, d.rd, (int)result, rec);
        text_add(e, REG_NAMES[d.rd]);               /* "R2 <- 3 + (-1) = 2" */
        text_add(e, " <- ");
        text_int(e, a);
        text_add(e, " + ");
        if (d.imm6 < 0)
            text_char(e, '(');
        text_int(e, d.imm6);
        if (d.imm6 < 0)
            text_char(e, ')');
        text_add(e, " = ");
        text_uint(e, result);
        break;
    }

    case OP_LI:     /* load a small number into a register: LI R3, 1 -> R3 = 1 */
        set_reg(cpu, d.rd, d.imm9, rec);
        text_add(e, REG_NAMES[d.rd]);
        text_add(e, " <- ");
        text_int(e, d.imm9);
        break;

    case OP_LD: case OP_ST:
        exec_load_store(cpu, &d, symbols, rec);
        break;

    case OP_CMP: {
        int a = regfile_read(&cpu->regs, d.rs);
        int b = regfile_read(&cpu->regs, d.rt);
        alu_compute(&cpu->alu, d.op, a, b);     /* only the flags are kept */
        text_add(e, "compare ");
        text_int(e, to_signed16(a));
        text_add(e, " with ");
        text_int(e, to_signed16(b));
        text_add(e, ", set flags");
        break;
    }

    case OP_BR:     /* a jump only changes PC, so the next fetch comes from there */
        if (control_branch_taken(d.cond, &cpu->flags)) {
            register_load(&cpu->pc, d.addr8);
            text_add(e, "PC <- 0x");
            text_hex(e, (unsigned)d.addr8, 2);
            text_add(e, d.cond == 0 ? " (jump)" : " (branch taken)");
        } else {
            text_add(e, "branch not taken");
        }
        break;

    case OP_CALL: case OP_RET: case OP_STK:
        exec_stack(cpu, &d, rec);
        break;

    default: {      /* OP_OUT */
        int value = regfile_read(&cpu->regs, d.rd);
        sysbus_output(&cpu->bus, value, PHASE_EXECUTE);
        rec->has_output = 1;
        rec->output = (unsigned)value;
        text_add(e, "output ");
        text_add(e, REG_NAMES[d.rd]);
        text_add(e, " = ");
        text_int(e, value);
        break;
    }
    }

    cpu->steps++;

    /* take the snapshot: copy registers, flags, buses and all of RAM into rec */
    rec->step = cpu->steps;
    rec->pc = pc;
    rec->ir = cpu->ir.value;
    for (i = 0; i < NUM_REGS; i++)
        rec->regs[i] = cpu->regs.values[i];
    rec->flags = cpu->flags;
    rec->next_pc = (int)cpu->pc.value;
    rec->mar = cpu->mar.value;
    rec->mdr = cpu->mdr.value;
    for (i = 0; i < MEM_SIZE; i++)
        rec->mem[i] = cpu->memory.words[i];
    rec->halted = cpu->halted;
    for (i = 0; i < cpu->bus.log_count; i++)
        rec->bus_log[i] = cpu->bus.log[i];
    rec->bus_count = cpu->bus.log_count;
    rec->alu = cpu->alu.last;
    return CPU_OK;
}

/* Run until HALT. The tests use this when they only need the final answer. */
int cpu_run(CPU *cpu, const SymbolTable *symbols)
{
    StepRecord rec;
    int result;

    while (!cpu->halted) {
        result = cpu_step(cpu, symbols, &rec);
        if (result != CPU_OK)
            return result;
    }
    return CPU_OK;
}
