/*
 * gen_report.c
 * Prints the tables and traces for our report, one part at a time. The
 * Makefile saves each part into report/generated/, then runs pdflatex.
 *
 *     ./build/gen_report isa_table > report/generated/isa_table.tex
 *
 * Parts: isa_table, cond_table, formats, results, and for each program
 * (add, mul): _translate, _ram, _trace, like "add_trace".
 *
 * Because the tables come straight from the simulator, the PDF always shows
 * what the code really does. Like the simulator, this only uses printing.
 */
#include <stdio.h>

#include "cpu.h"
#include "display.h"
#include "programs.h"

#define LARROW "$\\leftarrow$"

/* ===================================================================== */
/* Printing helpers                                                       */
/* ===================================================================== */

/* Print text with the special LaTeX characters escaped. */
static void print_tex(const char *s)
{
    for (; *s; s++) {
        switch (*s) {
        case '\\': printf("\\textbackslash{}"); break;
        case '&':  printf("\\&"); break;
        case '%':  printf("\\%%"); break;
        case '$':  printf("\\$"); break;
        case '#':  printf("\\#"); break;
        case '_':  printf("\\_"); break;
        case '{':  printf("\\{"); break;
        case '}':  printf("\\}"); break;
        case '~':  printf("\\textasciitilde{}"); break;
        case '^':  printf("\\textasciicircum{}"); break;
        default:   putchar(*s); break;
        }
    }
}

static int is_digit(char c)
{
    return c >= '0' && c <= '9';
}

/* Like print_tex(), but "<-" and "->" become real arrows and "3 x 2" gets a times sign. */
static void print_arrows(const char *s)
{
    char last = 0;

    for (; *s; s++) {
        if (s[0] == '<' && s[1] == '-') {
            printf(LARROW);
            s++;
        } else if (s[0] == '-' && s[1] == '>') {
            printf("$\\rightarrow$");
            s++;
        } else if (text_starts(s, " x ") && is_digit(last) && is_digit(s[3])) {
            printf(" $\\times$ ");
            s += 2;
        } else {
            char one[2];
            one[0] = *s;
            one[1] = '\0';
            print_tex(one);
        }
        last = *s;
    }
}

static void print_bits(unsigned value, int n)
{
    int i;
    for (i = n - 1; i >= 0; i--)
        putchar(((value >> i) & 1) ? '1' : '0');
}

/* A value's ASCII in square brackets, like "[.P]". */
static void print_ascii(unsigned value, int bits)
{
    char ascii[3];

    value_ascii(value, bits, ascii);
    putchar('[');
    print_tex(ascii);
    putchar(']');
}

/* ===================================================================== */
/* Instruction set tables                                                 */
/* ===================================================================== */

static const struct {
    const char *name, *pattern, *format, *what, *flags;
} ENCODING[] = {
    {"HALT", "0000 0000 0000 0000", "N", "stop the CPU", "none"},
    {"ADD", "0001 ddd sss ttt 000", "R", "rd " LARROW " rs + rt", "Z N C V"},
    {"SUB", "0010 ddd sss ttt 000", "R", "rd " LARROW " rs $-$ rt", "Z N C V"},
    {"MUL", "0011 ddd sss ttt 000", "R", "rd " LARROW " rs $\\times$ rt", "Z N C V"},
    {"AND", "0100 ddd sss ttt 000", "R", "rd " LARROW " rs AND rt", "Z N"},
    {"OR", "0101 ddd sss ttt 000", "R", "rd " LARROW " rs OR rt", "Z N"},
    {"ADDI", "0110 ddd sss iiiiii", "I", "rd " LARROW " rs + imm6", "Z N C V"},
    {"LI", "0111 ddd iiiiiiiii", "L", "rd " LARROW " imm9", "none"},
    {"LD", "1000 rrr 0 aaaaaaaa", "M", "r " LARROW " RAM[addr8]", "none"},
    {"LD", "1000 rrr 1 bbb iiiii", "MX", "r " LARROW " RAM[rb+imm5]", "none"},
    {"ST", "1001 rrr 0 aaaaaaaa", "M", "RAM[addr8] " LARROW " r", "none"},
    {"ST", "1001 rrr 1 bbb iiiii", "MX", "RAM[rb+imm5] " LARROW " r", "none"},
    {"CMP", "1010 000 sss ttt 000", "R", "flags from rs $-$ rt", "Z N C V"},
    {"Bcc", "1011 cccc aaaaaaaa", "B", "if cond is true: PC " LARROW " addr8", "none"},
    {"CALL", "1100 0000 aaaaaaaa", "B", "push PC, then PC " LARROW " addr8", "none"},
    {"RET", "1101 0000 0000 0000", "N", "pop PC from the stack", "none"},
    {"PUSH", "1110 rrr 0 0000 0000", "S", "SP " LARROW " SP$-$1, RAM[SP] " LARROW " r", "none"},
    {"POP", "1110 rrr 1 0000 0000", "S", "r " LARROW " RAM[SP], SP " LARROW " SP+1", "none"},
    {"OUT", "1111 rrr 0 0000 0000", "S", "print r", "none"},
};

static void isa_table(void)
{
    int i;

    for (i = 0; i < (int)(sizeof ENCODING / sizeof ENCODING[0]); i++)
        printf("\\texttt{%.4s} & \\texttt{%s} & %s & \\texttt{\\textbf{%.4s} %s} & %s & %s\\\\\n",
               ENCODING[i].pattern, ENCODING[i].name, ENCODING[i].format, ENCODING[i].pattern,
               ENCODING[i].pattern + 5, ENCODING[i].what, ENCODING[i].flags);
}

static void cond_table(void)
{
    static const struct { const char *when, *c_op; } conds[] = {
        {"always", "none"}, {"Z = 1", "=="}, {"Z = 0", "!="}, {"N $\\ne$ V", "<"},
        {"N = V", ">="}, {"Z = 0 and N = V", ">"}, {"Z = 1 or N $\\ne$ V", "<="},
    };
    int i;

    for (i = 0; i < 7; i++) {
        printf("\\texttt{");
        print_bits((unsigned)i, 4);
        printf("} & \\texttt{%s} & %s & \\texttt{", cond_name(i), conds[i].when);
        print_tex(conds[i].c_op);
        printf("}\\\\\n");
    }
}

/* Draw every instruction format with TikZ. Each bit is 0.62 cm wide. */
static void formats(void)
{
    static const char *const names[FMT_COUNT] = {
        "R (ALU, CMP)", "I (ADDI)", "L (LI)", "M (LD/ST address)", "MX (LD/ST [rb+imm5])",
        "B (Bcc, CALL)", "S (PUSH/POP/OUT)", "N (HALT, RET)"
    };
    const double scale = 0.62;
    double y = 0;
    int b, i;

    for (b = 0; b < 16; b++)
        printf("\\node[font=\\tiny\\ttfamily, text=dim] at (%.3f, -0.3) {%d};\n", (15 - b + 0.5) * scale, b);
    for (i = 0; i < FMT_COUNT; i++) {
        const Field *field;
        double x = 0.0;

        y -= 0.85;
        printf("\\node[anchor=east, font=\\footnotesize\\sffamily] at (-0.2, %.2f) {", y);
        print_tex(names[i]);
        printf("};\n");
        for (field = FORMATS[i]; field->name; field++) {
            double w = field->width * scale;
            const char *fill = "fld";
            const char *c;
            int all_zero = 1;

            for (c = field->name; *c; c++)
                if (*c != '0')
                    all_zero = 0;
            if (text_equal(field->name, "op"))
                fill = "opc";
            else if (all_zero || text_starts(field->name, "m="))
                fill = "fixed";
            printf("\\draw[fill=%s] (%.3f,%.2f) rectangle (%.3f,%.2f);\n", fill, x, y - 0.32, x + w, y + 0.32);
            printf("\\node[font=\\scriptsize\\ttfamily] at (%.3f,%.2f) {", x + w / 2, y);
            if (all_zero && field->width > 4)
                printf("unused (0)");
            else
                print_tex(field->name);
            printf("};\n");
            x += w;
        }
    }
}

/* ===================================================================== */
/* One program: hand translation, RAM, trace                              */
/* ===================================================================== */

/* Address, C line, our assembly, our binary, hex. */
static void translation_table(const HandProgram *prog)
{
    int addr;

    for (addr = 0; addr < prog->word_count; addr++) {
        const ProgramWord *w = &prog->words[addr];
        uint16_t word = bin(w->bits);
        Text fields;

        text_clear(&fields);
        if (addr < prog->code_count)
            text_fields(&fields, word);
        else
            text_bin(&fields, word, 16);
        printf("%s\\texttt{%02X} & \\texttt{", addr < prog->code_count ? "" : "\\rowcolor{datac}", addr);
        print_tex(w->c_line);
        printf("} & \\texttt{");
        print_tex(w->assembly);
        printf("} & \\texttt{%s} & \\texttt{%04X}\\\\\n", fields.s, word);
    }
}

/* RAM rows: address, binary, hex, ASCII, what it is. pc and written add the colors. */
static void ram_rows(const HandProgram *prog, const uint16_t *mem, int pc, const char *written)
{
    int addr;

    for (addr = 0; addr < prog->word_count; addr++) {
        const char *start = "", *close = "";
        char ascii[3];
        Text content;

        word_ascii(mem[addr], ascii);
        text_clear(&content);
        text_content(&content, prog, addr, mem[addr]);
        if (written && written[addr]) {
            printf("\\rowcolor{wrt}");
            start = "\\textcolor{white}{\\textbf{";
            close = "}}";
        } else if (addr == pc) {
            printf("\\rowcolor{pcc}");
        } else if (addr >= prog->code_count) {
            printf("\\rowcolor{datac}");
        }
        printf("%s%02X%s & %s", start, addr, close, start);
        print_bits(mem[addr], 16);
        printf("%s & %s%04X%s & %s", close, start, mem[addr], close, start);
        print_tex(ascii);
        printf("%s & %s", close, start);
        print_tex(content.s);
        printf("%s\\\\\n", close);
    }
}

static void ram_table(const HandProgram *prog)
{
    static CPU cpu;

    cpu_init(&cpu);
    put_in_ram(&cpu.memory, prog);
    ram_rows(prog, cpu.memory.words, 0, 0);
}

/* One general purpose register: name, binary, decimal, [ASCII]. Red if it just changed. */
static void print_gpr(const StepRecord *rec, int r)
{
    if (rec->reg_written[r])
        printf("\\textcolor{wrt}{\\textbf{");
    printf("%s ", REG_NAMES[r]);
    print_bits(rec->regs[r], 16);
    printf(" %u ", rec->regs[r]);
    print_ascii(rec->regs[r], 16);
    if (rec->reg_written[r])
        printf("}}");
}

/* One box of the trace: the clock ticks, the CPU and the RAM after one instruction. */
static void step_box(const HandProgram *prog, const StepRecord *rec)
{
    Text fields;
    int i;

    printf("\\begin{tcolorbox}[stepbox, title={Instruction %d \\hfill ticks %lu to %lu \\quad ",
           rec->step, rec->clock[0], rec->clock[2]);
    print_tex(rec->text.s);
    printf("}]\n");

    /* the three clock ticks */
    printf("\\textcolor{dim}{tick %lu} \\textbf{F} MAR" LARROW "%02X, MDR" LARROW "RAM[%02X]=%04X, IR"
           LARROW "MDR, PC" LARROW "%02X\\\\\n", rec->clock[0], rec->pc, rec->pc, rec->ir, (rec->pc + 1) & 0xFF);
    text_clear(&fields);
    text_fields(&fields, (uint16_t)rec->ir);
    printf("\\textcolor{dim}{tick %lu} \\textbf{D} %s = ", rec->clock[1], fields.s);
    print_tex(rec->text.s);
    printf("\\\\\n\\textcolor{dim}{tick %lu} \\textbf{E} ", rec->clock[2]);
    print_arrows(rec->effect.s);
    if (rec->has_output)
        printf(" \\hfill \\colorbox{outc}{\\textbf{OUTPUT: %u}}", rec->output);
    printf("\\\\[2pt]\n");

    /* special purpose registers */
    printf("\\textcolor{dim}{special purpose registers (binary [ASCII])}\\\\\n");
    printf("PC~~");
    print_bits((unsigned)rec->next_pc, 8);
    putchar(' ');
    print_ascii((unsigned)rec->next_pc, 8);
    printf(" \\hfill IR~~");
    print_bits(rec->ir, 16);
    putchar(' ');
    print_ascii(rec->ir, 16);
    printf("\\\\\nMAR ");
    print_bits(rec->mar, 8);
    putchar(' ');
    print_ascii(rec->mar, 8);
    printf(" \\hfill MDR ");
    print_bits(rec->mdr, 16);
    putchar(' ');
    print_ascii(rec->mdr, 16);
    printf("\\\\\nFLAGS Z=%d N=%d C=%d V=%d\\\\[2pt]\n", rec->flags.z, rec->flags.n, rec->flags.c, rec->flags.v);

    /* general purpose registers, changed ones in red */
    printf("\\textcolor{dim}{general purpose registers (binary, decimal [ASCII])}\\\\\n");
    for (i = 0; i < 4; i++) {
        print_gpr(rec, i);
        printf(" \\hfill ");
        print_gpr(rec, i + 4);
        printf("\\\\\n");
    }

    /* the ALU */
    if (rec->alu.used) {
        const char *sign = text_equal(rec->alu.op, "ADD") ? "+" :
                           text_equal(rec->alu.op, "SUB") ? "$-$" :
                           text_equal(rec->alu.op, "MUL") ? "$\\times$" : rec->alu.op;
        printf("\\textcolor{dim}{ALU} %s: %d %s %d = %u ", rec->alu.op, to_signed16((int)rec->alu.a), sign,
               to_signed16((int)rec->alu.b), rec->alu.result);
        print_ascii(rec->alu.result, 16);
        printf(" \\hfill ");
        print_bits(rec->alu.result, 16);
        printf("\\\\[2pt]\n");
    } else {
        printf("\\textcolor{dim}{ALU not used}\\\\[2pt]\n");
    }

    /* the RAM */
    printf("{\\setlength{\\tabcolsep}{2pt}\\begin{tabular}{@{}lllll@{}}\n");
    printf("\\textcolor{dim}{addr} & \\textcolor{dim}{binary} & \\textcolor{dim}{hex} & "
           "\\textcolor{dim}{ascii} & \\textcolor{dim}{content}\\\\\n");
    ram_rows(prog, rec->mem, rec->halted ? -1 : rec->next_pc, rec->mem_written);
    printf("\\end{tabular}}\n\\end{tcolorbox}");
}

/* All the boxes of one program, two side by side. */
static void trace(const HandProgram *prog)
{
    static CPU cpu;
    static StepRecord rec;
    int i = 0;

    cpu_init(&cpu);
    put_in_ram(&cpu.memory, prog);
    while (!cpu.halted && cpu_step(&cpu, &prog->names, &rec) == CPU_OK) {
        printf(i % 2 == 0 ? "\\noindent" : "\\hfill");
        step_box(prog, &rec);
        if (i % 2 == 1)
            printf("\\par\\vspace{3pt}\n");
        i++;
    }
    if (i % 2 == 1)
        printf("\\par\\vspace{3pt}\n");
}

/* \addSteps, \addTicks, \addOut, \addWords and the same for mul. */
static void results(void)
{
    static const char *const keys[2] = { "add", "mul" };
    static CPU cpu;
    int p;

    for (p = 0; p < 2; p++) {
        const HandProgram *prog = &PROGRAMS[p];
        cpu_init(&cpu);
        put_in_ram(&cpu.memory, prog);
        cpu_run(&cpu, &prog->names);
        printf("\\newcommand{\\%sSteps}{%d}\\newcommand{\\%sTicks}{%lu}\\newcommand{\\%sOut}{%u}"
               "\\newcommand{\\%sWords}{%d}\n", keys[p], cpu.steps, keys[p], cpu.clock.cycle, keys[p],
               cpu.out_port.count ? cpu.out_port.values[0] : 0, keys[p], prog->word_count);
    }
}

int main(int argc, char **argv)
{
    const char *part = argc > 1 ? argv[1] : "";
    const HandProgram *prog = 0;

    if (text_starts(part, "add_"))
        prog = find_program("add");
    else if (text_starts(part, "mul_"))
        prog = find_program("multiply");

    if (text_equal(part, "isa_table"))
        isa_table();
    else if (text_equal(part, "cond_table"))
        cond_table();
    else if (text_equal(part, "formats"))
        formats();
    else if (text_equal(part, "results"))
        results();
    else if (prog && text_equal(part + 4, "translate"))
        translation_table(prog);
    else if (prog && text_equal(part + 4, "ram"))
        ram_table(prog);
    else if (prog && text_equal(part + 4, "trace"))
        trace(prog);
    else {
        printf("usage: gen_report PART\n"
               "parts: isa_table cond_table formats results\n"
               "       add_translate add_ram add_trace mul_translate mul_ram mul_trace\n");
        return 1;
    }
    return 0;
}
