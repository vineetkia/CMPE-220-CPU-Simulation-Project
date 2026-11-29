/*
 * layout_show.c
 * Prints the program and the four memory segments.
 *
 * Every memory row looks like this:
 *     0x40  0000000000000100  0004      4  n
 *     addr  binary            hex   value  what it is
 * A "*" in front of the address means the word changed since the last picture.
 */
#include <stdio.h>
#include "layout_show.h"

/* A line of 72 '=' characters, to separate the sections. */
static void line(char c)
{
    int i;
    for (i = 0; i < 72; i++)
        putchar(c);
    putchar('\n');
}

static const char *bits16(unsigned value, Text *t)
{
    text_clear(t);
    text_bin(t, value, 16);
    return t->s;
}

/* SP in hex. It needs 3 digits when the stack is empty: 0x100. */
static const char *sp_text(int sp, Text *t)
{
    text_clear(t);
    text_add(t, "0x");
    text_hex(t, (unsigned)sp, sp > 0xFF ? 3 : 2);
    return t->s;
}

/* One memory row: "*0xFD  0000000000000011  0003      3  k = 3 (argument)" */
static void row(int addr, unsigned word, int changed, const char *what, const char *after)
{
    Text b;
    printf("   %c0x%02X  %s  %04X  %5d  %s%s\n", changed ? '*' : ' ', addr,
           bits16(word, &b), word, to_signed16((int)word), what, after);
}

/* 1 if this word is different from the last picture, so we mark it with "*". */
static int changed(const Snapshot *snap, const Snapshot *prev, int addr)
{
    return prev && prev->mem[addr] != snap->mem[addr];
}

/* The executable before it is loaded: every instruction with its binary
 * (spaces between the fields), hex, assembly and a comment, then the data. */
void show_program(void)
{
    int i;
    Text t;

    line('=');
    printf(" OUR PROGRAM IN BINARY (factorial.c, translated and encoded by hand)\n");
    line('=');
    printf("  TEXT (instructions)\n");
    printf("    addr  binary (fields)        hex   assembly          comment\n");
    for (i = 0; i < CODE_COUNT; i++) {
        if (i == ADDR_MAIN)
            printf("  main:\n");
        if (i == ADDR_FACTORIAL)
            printf("  factorial:\n");
        if (i == ADDR_RECURSE)
            printf("  recurse:\n");
        text_clear(&t);
        text_fields(&t, bin(CODE[i].bits));
        printf("    0x%02X  %-21s  %04X  %-16s  %s\n", TEXT_START + i, t.s,
               bin(CODE[i].bits), CODE[i].assembly, CODE[i].note);
    }
    printf("\n  DATA (global variables)\n");
    printf("    addr  binary                 hex   name\n");
    for (i = 0; i < DATA_COUNT; i++)
        printf("    0x%02X  %-21s  %04X  %s\n", DATA_START + i, DATA[i].bits,
               bin(DATA[i].bits), DATA[i].name);
    printf("\n");
}

/* Is addr the top word of a stack frame? A frame is 2 words: k, and right
 * below it the return address that CALL pushed. If yes, return k, else -1.
 * Example, call 2: 0xFD holds k = 3 and 0xFC its return address -> 3. */
int frame_k(const Snapshot *snap, int addr)
{
    /* a frame is the argument k with the return address right below it */
    if (snap->tag[addr] == TAG_ARG && addr > 0 && snap->tag[addr - 1] == TAG_RET
        && addr - 1 >= snap->sp)
        return snap->mem[addr];
    return -1;
}

/* The "what it is" text for a stack word, like "k = 3 (argument)" or
 * "return to 0x10 in factorial". Words below SP were already popped, so
 * at the end we write "popped (was k = 3)": still in RAM, but not in use. */
void stack_note(Text *t, const Snapshot *snap, int addr)
{
    if (addr < snap->sp)
        text_add(t, "popped (was ");
    if (snap->tag[addr] == TAG_ARG) {
        text_add(t, "k = ");
        text_int(t, snap->mem[addr]);
        if (addr >= snap->sp)
            text_add(t, " (argument)");
    } else if (snap->tag[addr] == TAG_RET) {
        text_add(t, "return to 0x");
        text_hex(t, snap->mem[addr], 2);
        text_add(t, " in ");
        text_add(t, function_at(snap->mem[addr]));
    }
    if (addr < snap->sp)
        text_char(t, ')');
}

/* Lowest stack address that holds something, used or already popped. */
static int lowest_written(const Snapshot *snap)
{
    int addr, low = snap->sp;

    for (addr = STACK_START; addr <= STACK_END; addr++)
        if (snap->tag[addr] != TAG_NONE && addr < low)
            low = addr;
    return low;
}

/* The stack, top of RAM first (0xFF), down to the lowest word ever used.
 * Each frame gets a "| frame of factorial(k)" marker on the right. */
static void show_stack(const Snapshot *snap, const Snapshot *prev)
{
    int addr, low = lowest_written(snap);
    Text s;

    printf("  STACK  0x%02X-0x%02X, grows down              SP = %s\n",
           STACK_START, STACK_END, sp_text(snap->sp, &s));
    if (low > STACK_END) {
        printf("    empty (SP is above the top of RAM, so the first PUSH goes to 0xFF)\n");
        return;
    }
    if (snap->sp > STACK_END)
        printf("    empty again (SP = 0x100). The old words below are still in RAM,\n"
               "    but they are no longer part of the stack.\n");
    printf("    addr  binary            hex   value  what it is\n");
    for (addr = STACK_END; addr >= low; addr--) {
        Text what;
        int k = frame_k(snap, addr);

        text_clear(&what);
        stack_note(&what, snap, addr);
        if (k >= 0) {
            while (what.n < 28)
                text_char(&what, ' ');
            text_add(&what, "| frame of factorial(");
            text_int(&what, k);
            text_char(&what, ')');
        } else if (addr + 1 <= STACK_END && frame_k(snap, addr + 1) >= 0) {
            while (what.n < 28)
                text_char(&what, ' ');
            text_char(&what, '|');
        }
        row(addr, snap->mem[addr], changed(snap, prev, addr), what.s, addr == snap->sp ? "  <- SP" : "");
    }
    printf("    0x%02X-0x%02X free\n", STACK_START, low - 1);
}

/* The heap is only used by malloc, and factorial never calls malloc. */
static void show_heap(void)
{
    printf("  HEAP   0x%02X-0x%02X, grows up\n", HEAP_START, HEAP_END);
    printf("    empty (our program never asks for heap memory, there is no malloc)\n");
}

/* The global variables: n at 0x40 and result at 0x41. */
static void show_data(const Snapshot *snap, const Snapshot *prev)
{
    int i;

    printf("  DATA   0x%02X-0x%02X\n", DATA_START, DATA_END);
    printf("    addr  binary            hex   value  what it is\n");
    for (i = 0; i < DATA_COUNT; i++)
        row(DATA_START + i, snap->mem[DATA_START + i], changed(snap, prev, DATA_START + i), DATA[i].name, "");
    printf("    0x%02X-0x%02X free\n", DATA_START + DATA_COUNT, DATA_END);
}

/* The code. It is the same in every picture, because a program never
 * writes over its own instructions. "<- PC (next)" marks what runs next. */
static void show_text(const Run *run, const Snapshot *snap, const Snapshot *prev)
{
    int i;
    Text b, t;

    printf("  TEXT   0x%02X-0x%02X%s\n", TEXT_START, TEXT_END,
           prev ? "  (never changes while the program runs)" : "");
    printf("    addr  binary            hex   instruction\n");
    for (i = 0; i < CODE_COUNT; i++) {
        int addr = TEXT_START + i;
        int mark;
        text_clear(&t);
        text_instruction(&t, snap->mem[addr], &run->symbols);
        mark = addr == snap->pc && snap->kind != SNAP_END;
        if (mark)
            while (t.n < 16)
                text_char(&t, ' ');
        printf("   %c0x%02X  %s  %04X  %s%s\n", changed(snap, prev, addr) ? '*' : ' ',
               addr, bits16(snap->mem[addr], &b), snap->mem[addr], t.s,
               mark ? "  <- PC (next)" : "");
    }
    printf("    0x%02X-0x%02X free\n", TEXT_START + CODE_COUNT, TEXT_END);
}

/* One full memory picture: a title, PC, SP and R1..R3, then the four
 * segments from the top of RAM down: stack, heap, data, text. */
void show_snapshot(const Run *run, const Snapshot *snap, const Snapshot *prev)
{
    Text s;

    line('=');
    if (snap->kind == SNAP_LOAD)
        printf(" MEMORY AFTER LOADING (before the first instruction runs)\n");
    else if (snap->kind == SNAP_CALL)
        printf(" CALL %d: factorial(%d)   memory right after the CALL\n", snap->call_no, snap->k);
    else
        printf(" END OF THE PROGRAM (after HALT)\n");
    line('=');
    printf("  PC = 0x%02X%s   SP = %s   R1 = %d   R2 = %d   R3 = %d\n\n", snap->pc,
           /* fetch moved PC past HALT (0x06), so PC ends at 0x07 */
           snap->kind == SNAP_END ? " (one past HALT at 0x06)" : "",
           sp_text(snap->sp, &s), to_signed16(snap->regs[1]), to_signed16(snap->regs[2]),
           to_signed16(snap->regs[3]));
    show_stack(snap, prev);
    printf("\n");
    show_heap();
    printf("\n");
    show_data(snap, prev);
    printf("\n");
    show_text(run, snap, prev);
    printf("\n");
}

/* The instructions that ran between two pictures, one line each, like
 * "  9  0x0E  PUSH R1   SP <- 0xFD, M[0xFD] <- R1 = 3". */
void show_steps(const Run *run, int from, int to)
{
    int i;

    if (from >= to)
        return;
    printf("  Instructions that ran:\n");
    printf("    step  addr  instruction       what happened\n");
    for (i = from; i < to; i++) {
        const StepRecord *r = &run->steps[i];
        printf("    %4d  0x%02X  %-16s  %s\n", i + 1, r->pc, r->text.s, r->effect.s);
    }
    printf("\n");
}

/* The way back up: the deepest call returns first.
 * factorial(1) = 1, then 2 x 1 = 2, then 3 x 2 = 6, then 4 x 6 = 24. */
void show_returns(const Run *run)
{
    int i;

    line('=');
    printf(" ON THE WAY BACK (each RET, the answer is in R2)\n");
    line('=');
    for (i = 0; i < run->return_count; i++) {
        const Return *r = &run->returns[i];
        if (r->k == 1)
            printf("  factorial(1) returns 1\n");
        else
            printf("  factorial(%d) returns %d x factorial(%d) = %d x %d = %d\n", r->k, r->k,
                   r->k - 1, r->k, run->returns[i - 1].value, r->value);
    }
    printf("\n");
}
