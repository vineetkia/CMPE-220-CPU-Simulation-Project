# SPARTAN-16: CMPE 220 CPU Simulator

## Team

All three of us contributed equally to this project. The table shows the part each person led.

| Member | Led |
|---|---|
| Vineet Kumar | The instruction set: opcodes, formats, binary codes and branch conditions (`src/isa.c`). The CPU parts: registers, ALU and flags, buses, RAM, clock, control unit (`src/components.c`). The fetch, decode, execute cycle (`src/cpu.c`). |
| Sakshat Nandkumar Patil | Translated `multiply.c` by hand into our assembly, and turned both programs into binary (`src/programs.c`). The printer that shows the CPU and RAM in binary, hex and ASCII (`src/display.c`). The tests (`tests/test_spartan.c`). |
| Aishwarya Madhave | The two example programs: `programs/add.asm` (written directly in our assembly) and `programs/multiply.c` (written in C). The CPU, bus and RAM diagram. The report and the program that makes its tables (`report/gen_report.c`). |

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
unzip CMPE220_SPARTAN16.zip -d spartan16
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
cc -o spartan src/text.c src/isa.c src/components.c src/cpu.c src/programs.c src/display.c src/main.c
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

Expected last line of the C tests: `10 tests, 90 checks, 0 failed`. It then checks that add prints 12 and that multiply gives the same answer as `multiply.c` built with `cc`.

## If something does not work

| Problem | Fix |
|---|---|
| `make: command not found` | Use the one-line `cc` command in step 2. |
| `cc: command not found` | Use `gcc` or `clang` instead of `cc`, same arguments. |
| `permission denied` when running `./spartan` | Run `chmod +x spartan`, then try again. |
| Windows | Use WSL or Git Bash with `gcc`. In Command Prompt build `spartan.exe` with the same command and run `spartan.exe run add`. |
| Output scrolls past too fast | Add `\| less` (press space for the next page, `q` to quit), or open the saved copies in `output/`. |

## All commands

| Command | Shows |
|---|---|
| `./spartan run add` | program 1, every step |
| `./spartan run multiply` | program 2, every step |
| `./spartan run add --quiet` | only the answer |
| `./spartan isa` | the instruction table with binary codes |
| `./spartan list` | the programs |
| `./spartan source add` | the program we wrote (`add.asm`; `multiply` shows `multiply.c`) |
| `make test` | runs the tests |
| `make outputs` | saves both runs in `output/` |
| `make report` | rebuilds the PDF (needs `pdflatex`) |
| `make zip` | makes the submission zip |
| `make clean` | removes built files |

## Files

| File | Contents |
|---|---|
| `programs/add.asm` | program 1, written directly in our assembly |
| `programs/multiply.c` | program 2, written in C |
| `src/programs.c` | the hand translation of both into binary |
| `src/components.c` | CPU parts: registers, ALU, flags, buses, RAM, clock, control unit |
| `src/cpu.c` | the CPU and the fetch, decode, execute cycle |
| `src/isa.c` | the instruction set and decoding |
| `src/display.c` | prints the CPU and RAM |
| `src/text.c` | our own string helpers (no string library) |
| `src/main.c` | the command line |
| `tests/test_spartan.c` | tests |
| `output/` | saved runs of both programs (same as steps 3 and 4 above) |
| `report/`, `SPARTAN16_CPU_Design_Report.pdf` | the report |
