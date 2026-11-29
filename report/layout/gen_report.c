/*
 * gen_report.c
 * Prints the tables and memory pictures for our report, one part at a time.
 * The Makefile saves each part into report/layout/generated/, then runs pdflatex.
 * Everything comes from a real run of the program, so the report always
 * matches what "./spartan layout" prints.
 *
 *   ./build/gen_layout_report numbers   the numbers used in the text (\runOut ...)
 *   ./build/gen_layout_report code      the text segment table (our binary)
 *   ./build/gen_layout_report data      the data segment table
 *   ./build/gen_layout_report load      memory after loading
 *   ./build/gen_layout_report call1     memory right after call 1 (call2 ... call4)
 *   ./build/gen_layout_report end       memory after HALT
 *   ./build/gen_layout_report returns   the values on the way back
 */
#include <stdio.h>
#include "layout_show.h"

static Run run;

/* ----- small helpers ----- */

/* Print text so LaTeX shows it as it is. */
static void tex(const char *s)
{
    for (; *s; s++) {
        switch (*s) {
        case '\\': printf("\\textbackslash{}"); break;
        case '%': case '_': case '&': case '#': case '{': case '}': case '$':
            printf("\\%c", *s);
            break;
        default: putchar(*s);
        }
    }
}

static void bits16(unsigned value)
{
    Text t;
    text_clear(&t);
    text_bin(&t, value, 16);
    printf("%s", t.s);
}

static int changed(const Snapshot *snap, const Snapshot *prev, int addr)
{
    return prev && prev->mem[addr] != snap->mem[addr];
}

/* "0x41" in red when the word changed since the last picture */
static void addr_cell(int addr, int is_changed)
{
    if (is_changed)
        printf("\\chg{0x%02X}", addr);
    else
        printf("0x%02X", addr);
}

static void value_cell(unsigned word, int is_changed)
{
    if (is_changed)
        printf("\\chg{%d}", to_signed16((int)word));
    else
        printf("%d", to_signed16((int)word));
}

/* ----- numbers used in the text ----- */

static void part_numbers(void)
{
    int calls = 0, i;

    for (i = 0; i < run.snap_count; i++)
        if (run.snaps[i].kind == SNAP_CALL)
            calls++;
    printf("\\newcommand{\\runOut}{%d}\n", run.output);
    printf("\\newcommand{\\runSteps}{%d}\n", run.step_count);
    printf("\\newcommand{\\runCalls}{%d}\n", calls);
    printf("\\newcommand{\\runDeepest}{0x%02X}\n", run.deepest_sp);
    printf("\\newcommand{\\codeWords}{%d}\n", CODE_COUNT);
}

/* ----- our binary ----- */

static void part_code(void)
{
    int i;

    for (i = 0; i < CODE_COUNT; i++) {
        Text t;
        uint16_t word = bin(CODE[i].bits);

        if (i == ADDR_MAIN || i == ADDR_FACTORIAL || i == ADDR_RECURSE)
            printf("\\midrule\n\\multicolumn{6}{@{}l}{\\textbf{%s:}}\\\\\n",
                   i == ADDR_MAIN ? "main" : i == ADDR_FACTORIAL ? "factorial" : "recurse");
        text_clear(&t);
        text_fields(&t, word);
        printf("0x%02X & %s & %04X & ", TEXT_START + i, t.s, word);
        tex(CODE[i].assembly);
        printf(" & {\\rmfamily ");
        tex(CODE[i].note);
        printf("} & ");
        tex(CODE[i].c_line);
        printf("\\\\\n");
    }
}

static void part_data(void)
{
    int i;

    for (i = 0; i < DATA_COUNT; i++) {
        uint16_t word = bin(DATA[i].bits);
        printf("0x%02X & %s & %04X & %d & %s & ", DATA_START + i, DATA[i].bits, word, word, DATA[i].name);
        tex(DATA[i].c_line);
        printf("\\\\\n");
    }
}

/* ----- one picture of memory: the four segments ----- */

static void seg_stack(const Snapshot *snap, const Snapshot *prev)
{
    int addr, low = snap->sp;

    for (addr = STACK_START; addr <= STACK_END; addr++)
        if (snap->tag[addr] != TAG_NONE && addr < low)
            low = addr;

    printf("\\begin{tcolorbox}[segbox, colback=stackc!35, title={STACK\\hfill 0x%02X to 0x%02X, grows down \\quad SP = 0x%02X}]\n",
           STACK_START, STACK_END, snap->sp);
    if (low > STACK_END) {
        printf("{\\rmfamily empty: SP = 0x100, so the first PUSH will go to 0xFF}\n\\end{tcolorbox}\n");
        return;
    }
    if (snap->sp > STACK_END)
        printf("{\\rmfamily empty again (SP = 0x100). The old words are still in RAM but are no longer on the stack.}\\\\[2pt]\n");
    printf("\\begin{tabular}{@{}l l r l l@{}}\n");
    printf("\\textbf{addr} & \\textbf{binary} & \\textbf{val} & \\textbf{what it is} & \\\\\n");
    for (addr = STACK_END; addr >= low; addr--) {
        Text what;
        int k = frame_k(snap, addr);
        int k_below = addr + 1 <= STACK_END ? frame_k(snap, addr + 1) : -1;

        text_clear(&what);
        stack_note(&what, snap, addr);
        if (addr < snap->sp)
            printf("\\rowcolor{white}\\textcolor{dim}{");
        else if (k >= 0)
            printf("\\rowcolor{fr%d}", k > 4 ? 4 : k);
        else if (k_below >= 0)
            printf("\\rowcolor{fr%d}", k_below > 4 ? 4 : k_below);
        if (addr < snap->sp) {
            printf("0x%02X} & \\textcolor{dim}{", addr);
            bits16(snap->mem[addr]);
            printf("} & \\textcolor{dim}{%d} & \\textcolor{dim}{\\textit{%s}} & \\\\\n", snap->mem[addr], what.s);
            continue;
        }
        addr_cell(addr, changed(snap, prev, addr));
        printf(" & ");
        bits16(snap->mem[addr]);
        printf(" & ");
        value_cell(snap->mem[addr], changed(snap, prev, addr));
        printf(" & %s & ", what.s);
        if (k >= 0)
            printf("\\textbf{factorial(%d)}", k);
        if (addr == snap->sp)
            printf("$\\leftarrow$ \\textbf{SP}");
        printf("\\\\\n");
    }
    printf("\\multicolumn{5}{@{}l}{\\textcolor{dim}{0x%02X to 0x%02X free}}\\\\\n", STACK_START, low - 1);
    printf("\\end{tabular}\n\\end{tcolorbox}\n");
}

static void seg_heap(void)
{
    printf("\\begin{tcolorbox}[segbox, colback=heapc!35, title={HEAP\\hfill 0x%02X to 0x%02X, grows up}]\n", HEAP_START, HEAP_END);
    printf("{\\rmfamily empty: our program never asks for heap memory (no malloc)}\n\\end{tcolorbox}\n");
}

static void seg_data(const Snapshot *snap, const Snapshot *prev)
{
    int i;

    printf("\\begin{tcolorbox}[segbox, colback=datac!45, title={DATA\\hfill 0x%02X to 0x%02X}]\n", DATA_START, DATA_END);
    printf("\\begin{tabular}{@{}l l r l@{}}\n");
    printf("\\textbf{addr} & \\textbf{binary} & \\textbf{val} & \\textbf{name}\\\\\n");
    for (i = 0; i < DATA_COUNT; i++) {
        int addr = DATA_START + i;
        addr_cell(addr, changed(snap, prev, addr));
        printf(" & ");
        bits16(snap->mem[addr]);
        printf(" & ");
        value_cell(snap->mem[addr], changed(snap, prev, addr));
        printf(" & %s\\\\\n", DATA[i].name);
    }
    printf("\\multicolumn{4}{@{}l}{\\textcolor{dim}{0x%02X to 0x%02X free}}\\\\\n", DATA_START + DATA_COUNT, DATA_END);
    printf("\\end{tabular}\n\\end{tcolorbox}\n");
}

static void seg_text(const Snapshot *snap)
{
    int i;

    printf("\\begin{tcolorbox}[segbox, colback=textc, title={TEXT\\hfill 0x%02X to 0x%02X}]\n", TEXT_START, TEXT_END);
    printf("\\begin{tabular}{@{}l l l@{}}\n");
    printf("\\textbf{addr} & \\textbf{binary} & \\textbf{instruction}\\\\\n");
    for (i = 0; i < CODE_COUNT; i++) {
        int addr = TEXT_START + i;
        Text t;

        text_clear(&t);
        text_instruction(&t, snap->mem[addr], &run.symbols);
        if (addr == snap->pc && snap->kind != SNAP_END)
            printf("\\rowcolor{pcc}");
        printf("0x%02X & ", addr);
        bits16(snap->mem[addr]);
        printf(" & ");
        tex(t.s);
        if (addr == snap->pc && snap->kind != SNAP_END)
            printf(" $\\leftarrow$ \\textbf{PC}");
        printf("\\\\\n");
    }
    printf("\\multicolumn{3}{@{}l}{\\textcolor{dim}{0x%02X to 0x%02X free}}\\\\\n", TEXT_START + CODE_COUNT, TEXT_END);
    printf("\\end{tabular}\n\\end{tcolorbox}\n");
}

static void picture(const Snapshot *snap, const Snapshot *prev)
{
    printf("\\noindent\\begin{minipage}[t]{0.435\\textwidth}\\vspace{0pt}\n");
    seg_text(snap);
    printf("\\end{minipage}\\hfill\n\\begin{minipage}[t]{0.555\\textwidth}\\vspace{0pt}\n");
    seg_stack(snap, prev);
    seg_heap();
    seg_data(snap, prev);
    printf("\\end{minipage}\n");
}

static const Snapshot *find(int kind, int call_no)
{
    int i;
    for (i = 0; i < run.snap_count; i++)
        if (run.snaps[i].kind == kind && run.snaps[i].call_no == call_no)
            return &run.snaps[i];
    return 0;
}

static const Snapshot *before(const Snapshot *snap)
{
    return snap > run.snaps ? snap - 1 : 0;
}

/* ----- the values on the way back ----- */

static void part_returns(void)
{
    int i;

    printf("\\begin{tikzpicture}[ret/.style={draw=frame, fill=fr4, rounded corners=2pt, minimum height=1.05cm, "
           "text width=2.1cm, align=center, font=\\small\\sffamily}, >={Stealth[length=2mm]}]\n");
    for (i = 0; i < run.return_count; i++) {
        const Return *r = &run.returns[i];
        printf("\\node[ret, fill=fr%d] (r%d) at (%d*3.7, 0) {\\textbf{factorial(%d)}\\\\", r->k > 4 ? 4 : r->k, i, i, r->k);
        if (r->k == 1)
            printf("k = 1, so return 1");
        else
            printf("%d $\\times$ %d = \\textbf{%d}", r->k, run.returns[i - 1].value, r->value);
        printf("};\n");
        if (i > 0)
            printf("\\draw[->, thick, frame] (r%d) -- node[above, font=\\scriptsize\\ttfamily] {R2 = %d} (r%d);\n",
                   i - 1, run.returns[i - 1].value, i);
    }
    printf("\\node[ret, fill=datac] (m) at (%d*3.7, 0) {\\textbf{main}\\\\result = %d};\n", run.return_count, run.output);
    printf("\\draw[->, thick, frame] (r%d) -- node[above, font=\\scriptsize\\ttfamily] {R2 = %d} (m);\n",
           run.return_count - 1, run.output);
    printf("\\end{tikzpicture}\n");
}

int main(int argc, char **argv)
{
    const char *part = argc > 1 ? argv[1] : "";
    const Snapshot *s;

    run_program(&run);

    if (text_equal(part, "numbers"))
        part_numbers();
    else if (text_equal(part, "code"))
        part_code();
    else if (text_equal(part, "data"))
        part_data();
    else if (text_equal(part, "returns"))
        part_returns();
    else if (text_equal(part, "load") && (s = find(SNAP_LOAD, 0)) != 0)
        picture(s, 0);
    else if (text_equal(part, "end") && (s = find(SNAP_END, 0)) != 0)
        picture(s, before(s));
    else if (text_starts(part, "call") && part[4] >= '1' && part[4] <= '9'
             && (s = find(SNAP_CALL, part[4] - '0')) != 0)
        picture(s, before(s));
    else {
        printf("unknown part: %s\n", part);
        return 1;
    }
    return 0;
}
