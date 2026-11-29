# SPARTAN-16: CMPE 220 CPU Simulator

This repo has both CMPE 220 assignments. Both run on the same CPU simulator, `./spartan`.

| Assignment | What it does | Run it | Report |
|---|---|---|---|
| 1. CPU Design | our own 16-bit CPU running two programs, add and multiply | `./spartan run add`, `./spartan run multiply` | `CPU_Design_Final_Report.pdf` |
| 2. Program Layout & Execution | a recursive C program (factorial) loaded into memory, with the four segments shown at load, at each call and at the end | `./spartan layout` | `Program_Layout_Execution_Final_Report.pdf` |

## Team

| Member | SJSU ID |
|---|---|
| Vineet Kumar | 019140433 |
| Sakshat Nandkumar Patil | 018318287 |
| Aishwarya Madhave | 019129110 |

All three of us contributed equally to both assignments. The tables show the part each person led.

### Assignment 1: CPU Design

| Member | Led |
|---|---|
| Vineet Kumar | The instruction set: opcodes, formats, binary codes and branch conditions (`src/isa.c`). The CPU parts: registers, ALU and flags, buses, RAM, clock, control unit (`src/components.c`). The fetch, decode, execute cycle (`src/cpu.c`). |
| Sakshat Nandkumar Patil | Translated `multiply.c` by hand into our assembly, and turned both programs into binary (`src/programs.c`). The printer that shows the CPU and RAM in binary, hex and ASCII (`src/display.c`). The tests (`tests/test_spartan.c`). |
| Aishwarya Madhave | The two example programs: `programs/add.asm` (written directly in our assembly) and `programs/multiply.c` (written in C). The CPU, bus and RAM diagram. The report and the program that makes its tables (`report/gen_report.c`). |

### Assignment 2: Program Layout & Execution

| Member | Led |
|---|---|
| Vineet Kumar | The four-segment memory layout and the loader that puts the program into RAM and sets SP and PC (`src/layout.c`). Checked that CALL, RET, PUSH, POP and the `[SP+1]` addressing in our CPU work for recursion (`src/cpu.c`). |
| Sakshat Nandkumar Patil | Translated `factorial.c` by hand into our assembly, chose how arguments and answers are passed, and encoded all 20 instructions in binary (`src/layout.c`). The tests (`tests/test_layout.c`). |
| Aishwarya Madhave | Wrote `programs/factorial.c`. The code that runs the program and takes a memory snapshot at each call (`src/layout_run.c`) and the printer for the four segments (`src/layout_show.c`). The diagrams, the report and the program that makes its tables (`report/layout/gen_report.c`). |

# Assignment 1: CPU Design

## About

A 16-bit CPU simulated in C. It runs two example programs:

- Program 1 (`add`) was written directly in our assembly (`programs/add.asm`).
- Program 2 (`multiply`) was written in C (`programs/multiply.c`) and translated by hand into our assembly.

We turned both into binary by hand, put the binary into RAM by hand, and ran it with a clocked fetch, decode, execute cycle.

The code uses no library functions except `printf` / `putchar` for printing.

## Test Instructions

You need a C compiler (`cc`, `gcc` or `clang`). `make` is optional.

**1. Unzip and go into the folder**

```bash
unzip CMPE_220_Final_Project.zip -d spartan16
```
```bash
cd spartan16
```

(Or clone it: `git clone https://github.com/vineetkia/CMPE-220-CPU-Simulation-Project.git` and `cd CMPE-220-CPU-Simulation-Project`.)

**2. Compile**

```bash
make
```

If `make` is not installed, this one command does the same thing:

```bash
cc -o spartan src/text.c src/isa.c src/components.c src/cpu.c src/programs.c src/display.c src/layout.c src/layout_run.c src/layout_show.c src/main.c
```

Either way you get a program called `spartan` in the same folder.

**3. Check the answers**

```bash
./spartan run add --quiet
```

Expected: `Program output: 12` (5 + 7)

```bash
./spartan run multiply --quiet
```

Expected: `Program output: 15` (5 x 3, using only ADD)

**4. See the full simulation**

```bash
./spartan run add
```

```bash
./spartan run multiply
```

The output is long (one block per instruction), so you may want to page through it:

```bash
./spartan run add | less
```

The output shows, in order:

| Section | What it shows |
|---|---|
| STEP 1 | the program we wrote: `add.asm` (assembly) or `multiply.c` (C) |
| STEP 2 | our hand translation: C line (or comment), assembly, binary, hex |
| STEP 3 | RAM after we put the binary in by hand (program starts at 0x00) |
| STEP 4 | every instruction, one by one (see below) |
| last lines | `Halted after N instructions (M clock ticks)` and `Program output: ...` |

Each instruction block (`INSTRUCTION 1`, `INSTRUCTION 2`, ...) shows:

- `tick N FETCH`, `tick N DECODE`, `tick N EXECUTE`: the 3 clock ticks
- the special purpose registers (PC, IR, MAR, MDR, FLAGS) in binary, hex, decimal and ASCII
- the general purpose registers (R0 to R7) in binary, decimal and ASCII
- the ALU (inputs and result)
- RAM: every word in binary, hex and ASCII. `>` = next instruction, `*` = word just written

Program 1 runs 6 instructions (18 clock ticks). Program 2 runs 28 instructions (84 clock ticks).

**5. Optional: run our tests**

```bash
make test
```

This runs the tests for both assignments. For assignment 1, expect `10 tests, 90 checks, 0 failed`, then a check that add prints 12 and that multiply gives the same answer as `multiply.c` built with `cc`. The assignment 2 part is described below.

# Assignment 2: Program Layout & Execution

## About

Our recursive C program, `programs/factorial.c`, works out factorial(4) = 24:

```c
int factorial(int k)
{
    if (k <= 1)
        return 1;
    return k * factorial(k - 1);
}
```

We translated it by hand into the assembly of our CPU from assignment 1 and wrote the binary by hand (`src/layout.c`). A small loader puts it into RAM in four segments, and then the same CPU (`src/cpu.c`) runs it:

```
0xFF  STACK   grows down. One frame per call: the argument k and the return address
0xA0
0x9F  HEAP    grows up. Our program never uses it (no malloc)
0x60
0x5F  DATA    the global variables n and result
0x40
0x3F  TEXT    the 20 instructions
0x00
```

`./spartan layout` prints the four segments after loading, right after every recursive call, and at the end.

## Test Instructions

**1. Unzip (or clone) and compile.** These are the same steps 1 and 2 as for assignment 1. `make` builds one program, `spartan`, which runs both assignments.

**2. Check the answer**

```bash
./spartan layout --quiet
```

Expected: `Program output: 24` (factorial(4) = 4 x 3 x 2 x 1)

**3. See the memory layout at every step**

```bash
./spartan layout
```

(`./spartan run factorial` does the same thing.) The last line should be:

```
Program output: 24   (46 instructions, 4 recursive calls, stack grew down to 0xF8)
```

The output is long, so you may want to page through it:

```bash
./spartan layout | less
```

The output shows, in order:

| Section | What it shows |
|---|---|
| OUR PROGRAM IN BINARY | every instruction: address, binary (with spaces between fields), hex, assembly, comment. Then the two data words |
| MEMORY AFTER LOADING | the four segments before the first instruction runs. PC = 0x00, SP = 0x100 |
| Instructions that ran | one line per instruction between two pictures |
| CALL 1 to CALL 4 | the four segments right after each call: factorial(4), (3), (2), (1) |
| ON THE WAY BACK | what each call returned: 1, 2, 6, 24 |
| END OF THE PROGRAM | the four segments after HALT. `result` is now 24 |

How to read a memory row:

```
   *0xFD  0000000000000011  0003      3  k = 3 (argument)            | frame of factorial(3)
    addr  binary            hex   value  what it is
```

`*` means the word changed since the last picture. `<- SP` is the top of the stack and `<- PC (next)` is the next instruction.

**4. Optional: run our tests**

```bash
make test
```

After the assignment 1 checks, the `Assignment 2: program layout` part should print `4 tests, 376 checks, 0 failed`. Then it checks that `factorial.c` built with `cc` prints the same 24 as our CPU.

# Both assignments

## If something does not work

| Problem | Fix |
|---|---|
| `make: command not found` | Use the one-line `cc` command in step 2. |
| `cc: command not found` | Use `gcc` or `clang` instead of `cc`, same arguments. |
| `permission denied` when running `./spartan` | Run `chmod +x spartan`, then try again. |
| Windows | Use WSL or Git Bash with `gcc`. In Command Prompt build `spartan.exe` with the same command and run `spartan.exe run add`. |
| Output scrolls past too fast | Add `\| less` (press space for the next page, `q` to quit), or open the saved copies in `output/`. |
| `cd: no such file or directory` after testing in a temporary folder | You deleted the folder you were in. Go back with `cd` to the project folder first. |

## All commands

| Command | Shows |
|---|---|
| `./spartan run add` | program 1, every step |
| `./spartan run multiply` | program 2, every step |
| `./spartan run add --quiet` | only the answer |
| `./spartan isa` | the instruction table with binary codes |
| `./spartan list` | the programs |
| `./spartan source add` | the program we wrote (`add.asm`; `multiply` shows `multiply.c`) |
| `./spartan layout` | assignment 2: factorial(4) and the four memory segments, every step that matters |
| `./spartan layout --quiet` | assignment 2: only the answer |
| `make test` | runs the tests for both assignments |
| `make outputs` | saves all runs in `output/` |
| `make report` | rebuilds both PDFs (needs `pdflatex`). `make report-cpu` or `make report-layout` builds just one |
| `make zip` | makes the submission zip |
| `make clean` | removes built files |

## Files

| File | Contents |
|---|---|
| `programs/add.asm` | program 1, written directly in our assembly |
| `programs/multiply.c` | program 2, written in C |
| `programs/factorial.c` | assignment 2: the recursive program, written in C |
| `src/programs.c` | the hand translation of both into binary |
| `src/components.c` | CPU parts: registers, ALU, flags, buses, RAM, clock, control unit |
| `src/cpu.c` | the CPU and the fetch, decode, execute cycle |
| `src/isa.c` | the instruction set and decoding |
| `src/display.c` | prints the CPU and RAM |
| `src/layout.c` | assignment 2: factorial in binary (by hand), the four segments, the loader |
| `src/layout_run.c` | assignment 2: runs factorial and takes a picture of memory at each call |
| `src/layout_show.c` | assignment 2: prints the four segments |
| `src/text.c` | our own string helpers (no string library) |
| `src/main.c` | the command line |
| `tests/test_spartan.c` | assignment 1 tests |
| `tests/test_layout.c` | assignment 2 tests |
| `output/` | saved runs: `add_trace.txt`, `multiply_trace.txt`, `isa.txt` and `factorial_layout.txt` |
| `report/`, `CPU_Design_Final_Report.pdf` | assignment 1 report |
| `report/layout/`, `Program_Layout_Execution_Final_Report.pdf` | assignment 2 report |
