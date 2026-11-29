/*
 * components.c
 * The code for each hardware part. See components.h for the list of parts.
 */

#include "components.h"

/* ----- registers ----- */

void register_init(Register *r, const char *name, int bits)
{
    r->name = name;
    r->bits = bits;
    r->value = 0;
}

/* Put a value in a register, cut down to the register's size.
 * Example: PC has 8 bits, so loading 0x100 keeps 0x00 (the 9th bit is lost). */
void register_load(Register *r, int value)
{
    /* keep only as many bits as the register has */
    r->value = (unsigned)value & ((1u << r->bits) - 1);
}

/* Read Rn. R0 is wired to zero, so reading it always gives 0. */
int regfile_read(const RegisterFile *rf, int n)
{
    if (n == 0)
        return 0;
    return rf->values[n];
}

/* Write a register. Returns 0 for R0 because R0 can't change. */
int regfile_write(RegisterFile *rf, int n, int value)
{
    if (n == 0)
        return 0;
    rf->values[n] = (uint16_t)(value & WORD_MASK);
    return 1;
}


/* ----- ALU ----- */

/* Do one operation on A and B, set the flags, and return the 16-bit result.
 * We compute in 32 bits first, so we can see if the answer went past 16 bits.
 *
 * Flag examples (all numbers are 16 bits):
 *   ADD 5 + 7       = 12      Z=0 N=0 C=0 V=0  normal case
 *   ADD 0xFFFF + 1  = 0x0000  Z=1 C=1          went past 16 bits, the carry falls off
 *   ADD 0x7FFF + 1  = 0x8000  N=1 V=1          two positives gave a "negative": overflow
 *   SUB 1 - 1       = 0       Z=1              this is how CMP finds "equal"
 *   SUB 3 - 5       = 0xFFFE  N=1 C=1          C = 1 means we had to borrow
 * CMP is a SUB that throws the result away and keeps only the flags. */
unsigned alu_compute(ALU *alu, int op, int a_in, int b_in)
{
    uint32_t a = (uint32_t)a_in & WORD_MASK;
    uint32_t b = (uint32_t)b_in & WORD_MASK;
    uint32_t full, result;
    int carry = 0, overflow = 0;
    const char *name;

    switch (op) {
    case OP_ADD:
    case OP_ADDI:
        name = "ADD";
        full = a + b;
        result = full & WORD_MASK;
        carry = full > WORD_MASK;
        /* overflow: both inputs have the same sign but the result doesn't */
        overflow = ((a ^ result) & (b ^ result) & 0x8000) != 0;
        break;
    case OP_SUB:
    case OP_CMP:
        name = "SUB";
        result = (a - b) & WORD_MASK;
        carry = a < b;      /* we use C as "borrow" for subtraction */
        overflow = ((a ^ b) & (a ^ result) & 0x8000) != 0;
        break;
    case OP_MUL:
        name = "MUL";
        full = a * b;
        result = full & WORD_MASK;
        carry = overflow = full > WORD_MASK;
        break;
    case OP_AND:
        name = "AND";
        result = a & b;
        break;
    default:
        name = "OR";
        result = a | b;
        break;
    }

    alu->flags->z = result == 0;
    alu->flags->n = (result & 0x8000) != 0;
    alu->flags->c = carry;
    alu->flags->v = overflow;

    alu->last.used = 1;
    alu->last.op = name;
    alu->last.a = a;
    alu->last.b = b;
    alu->last.result = result;
    return result;
}


/* ----- buses ----- */

/* Put a value on a bus. Extra bits are cut off, like on real wires:
 * the address bus is 8 bits wide, so it can only carry 0x00 .. 0xFF. */
void bus_put(Bus *bus, int value)
{
    bus->value = (unsigned)value & ((1u << bus->bits) - 1);
}

/* Remember this bus transfer so the trace can print it, like
 * "fetch: MEM READ  addr 0x02 -> data 0x1650". Nothing else uses the log. */
static void log_transfer(SystemBus *bus, BusPhase phase, XferKind kind, unsigned addr, unsigned data)
{
    if (bus->log_count < MAX_TRANSFERS) {
        BusTransfer *t = &bus->log[bus->log_count++];
        t->phase = phase;
        t->kind = kind;
        t->addr = addr;
        t->data = data;
    }
}

/* Connect the bus to RAM and to the output port. All buses start at 0. */
void sysbus_init(SystemBus *bus, Memory *memory, OutputPort *out_port)
{
    bus->address.name = "address";
    bus->address.bits = 8;
    bus->address.value = 0;
    bus->data.name = "data";
    bus->data.bits = 16;
    bus->data.value = 0;
    bus->control = "idle";
    bus->memory = memory;
    bus->out_port = out_port;
    bus->log_count = 0;
}

/* A memory read, in the same order real hardware does it:
 *   1. the CPU puts the address on the address bus
 *   2. the control bus says MEM READ
 *   3. RAM puts that word on the data bus, and the CPU takes it from there
 * Example: reading address 0x40 (n) puts 0x0004 on the data bus. */
unsigned sysbus_read(SystemBus *bus, int addr, BusPhase phase)
{
    bus_put(&bus->address, addr);
    bus->control = "MEM READ";
    bus_put(&bus->data, bus->memory->words[bus->address.value]);
    log_transfer(bus, phase, XFER_READ, bus->address.value, bus->data.value);
    return bus->data.value;
}

/* A memory write: address on the address bus, the value on the data bus,
 * the control bus says MEM WRITE, and RAM stores the value at that address. */
void sysbus_write(SystemBus *bus, int addr, int value, BusPhase phase)
{
    bus_put(&bus->address, addr);
    bus_put(&bus->data, value);
    bus->control = "MEM WRITE";
    bus->memory->words[bus->address.value] = (uint16_t)bus->data.value;
    log_transfer(bus, phase, XFER_WRITE, bus->address.value, bus->data.value);
}

/* OUT: the value goes on the data bus with IO WRITE, and the output port
 * keeps it. main.c prints these at the end as "Program output: ...". */
void sysbus_output(SystemBus *bus, int value, BusPhase phase)
{
    bus_put(&bus->data, value);
    bus->control = "IO WRITE";
    if (bus->out_port->count < MAX_STEPS)
        bus->out_port->values[bus->out_port->count++] = bus->data.value;
    log_transfer(bus, phase, XFER_OUT, 0, bus->data.value);
}


/* ----- clock ----- */

/* One clock tick. Each instruction takes 3: fetch, decode, execute.
 * Example: add runs 6 instructions, so the clock ends at 6 x 3 = 18 ticks. */
unsigned long clock_tick(Clock *clock)
{
    clock->cycle++;
    return clock->cycle;
}


/* ----- control unit ----- */

/* DECODE: the control unit splits the word in IR into its fields
 * (opcode, registers, immediate). See decode() in isa.c for an example. */
Decoded control_decode(unsigned ir_value)
{
    return decode((uint16_t)ir_value);
}

/* Should this branch jump? It only looks at the flags left by the last CMP.
 * "less than" for signed numbers is N != V. Normally V = 0, so it is just
 * "the result of A - B was negative". V fixes the answer when A - B overflowed.
 *
 * Example from factorial: CMP R1, R3 then BGT recurse
 *   k = 4: 4 - 1 = 3  -> Z = 0, N = V = 0 -> not equal, not less -> jump
 *   k = 1: 1 - 1 = 0  -> Z = 1            -> equal              -> no jump */
int control_branch_taken(int cond, const Flags *flags)
{
    int less = flags->n != flags->v;    /* signed "less than" */

    switch (cond) {
    case 0: return 1;                           /* JMP */
    case 1: return flags->z == 1;               /* BEQ */
    case 2: return flags->z == 0;               /* BNE */
    case 3: return less;                        /* BLT */
    case 4: return !less;                       /* BGE */
    case 5: return flags->z == 0 && !less;      /* BGT */
    case 6: return flags->z == 1 || less;       /* BLE */
    default: return 0;
    }
}
