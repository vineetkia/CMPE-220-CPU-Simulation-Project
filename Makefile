# SPARTAN-16 Makefile
#
#   make           build the ./spartan program
#   make test      build and run the tests (both assignments)
#   make outputs   save the runs of our programs in output/
#   make report    build both PDF reports (needs pdflatex)
#   make zip       make the zip file we submit
#   make clean     remove everything that was built
#
# Assignment 1 (CPU design):              ./spartan run add, ./spartan run multiply
# Assignment 2 (program layout, factorial): ./spartan layout

CC     ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -pedantic -O2

PARTS   = src/text.c src/isa.c src/components.c src/cpu.c src/programs.c src/display.c
HEADERS = src/text.h src/isa.h src/components.h src/cpu.h src/programs.h src/display.h

# assignment 2: factorial and the four memory segments
LAYOUT_PARTS   = src/layout.c src/layout_run.c src/layout_show.c
LAYOUT_HEADERS = src/layout.h src/layout_run.h src/layout_show.h

PDF        = CPU_Design_Final_Report.pdf
LAYOUT_PDF = Program_Layout_Execution_Final_Report.pdf
ZIP        = CMPE_220_Final_Project.zip

all: spartan

spartan: $(PARTS) $(LAYOUT_PARTS) src/main.c $(HEADERS) $(LAYOUT_HEADERS)
	$(CC) $(CFLAGS) -o spartan $(PARTS) $(LAYOUT_PARTS) src/main.c

build:
	mkdir -p build

build/test_spartan: $(PARTS) tests/test_spartan.c $(HEADERS) | build
	$(CC) $(CFLAGS) -Isrc -o build/test_spartan $(PARTS) tests/test_spartan.c

build/test_layout: $(PARTS) $(LAYOUT_PARTS) tests/test_layout.c $(HEADERS) $(LAYOUT_HEADERS) | build
	$(CC) $(CFLAGS) -Isrc -o build/test_layout $(PARTS) $(LAYOUT_PARTS) tests/test_layout.c

build/gen_report: $(PARTS) report/gen_report.c $(HEADERS) | build
	$(CC) $(CFLAGS) -Isrc -o build/gen_report $(PARTS) report/gen_report.c

build/gen_layout_report: $(PARTS) $(LAYOUT_PARTS) report/layout/gen_report.c $(HEADERS) $(LAYOUT_HEADERS) | build
	$(CC) $(CFLAGS) -Isrc -o build/gen_layout_report $(PARTS) $(LAYOUT_PARTS) report/layout/gen_report.c

# Assignment 1: the C tests, then two checks for each program:
#   - the copy in src/programs.c matches what we wrote (programs/add.asm, programs/multiply.c)
#   - the answer is right: 12 for add, and for multiply the same answer as
#     multiply.c built with $(CC)
# Assignment 2: the layout tests, then factorial.c built with $(CC) must
# print the same answer as our CPU.
test: build/test_spartan build/test_layout spartan
	@echo "== Assignment 1: CPU design =="
	./build/test_spartan
	@./spartan source add > build/add.copy; \
	  cmp -s build/add.copy programs/add.asm || { echo "FAILED: the copy of programs/add.asm in src/programs.c is different"; exit 1; }; \
	  got=$$(./spartan run add --quiet | sed 's/Program output: //'); \
	  [ "$$got" = "12" ] || { echo "FAILED: add prints $$got, 5 + 7 is 12"; exit 1; }; \
	  echo "add: copy matches programs/add.asm, answer $$got (5 + 7 = 12)"
	@./spartan source multiply > build/multiply.copy; \
	  awk '/\*\//{f=1; next} f' programs/multiply.c | awk 'NF {s=1} s' > build/multiply.file; \
	  cmp -s build/multiply.copy build/multiply.file || { echo "FAILED: the copy of programs/multiply.c in src/programs.c is different"; exit 1; }; \
	  $(CC) -o build/multiply.host programs/multiply.c || exit 1; \
	  want=$$(./build/multiply.host); got=$$(./spartan run multiply --quiet | sed 's/Program output: //'); \
	  [ "$$want" = "$$got" ] || { echo "FAILED: multiply prints $$got, built with $(CC) it prints $$want"; exit 1; }; \
	  echo "multiply: C copy matches programs/multiply.c, answer $$got is the same as with $(CC)"
	@echo ""
	@echo "== Assignment 2: program layout =="
	./build/test_layout
	@$(CC) -o build/factorial.host programs/factorial.c || exit 1; \
	  want=$$(./build/factorial.host); got=$$(./spartan layout --quiet | sed 's/Program output: //'); \
	  [ "$$want" = "$$got" ] || { echo "FAILED: we print $$got, factorial.c built with $(CC) prints $$want"; exit 1; }; \
	  echo "factorial: factorial.c built with $(CC) prints $$want, our CPU prints $$got: same"

outputs: spartan
	mkdir -p output
	./spartan run add > output/add_trace.txt
	./spartan run multiply > output/multiply_trace.txt
	./spartan isa > output/isa.txt
	./spartan layout > output/factorial_layout.txt

# Each report table is printed by gen_report and saved to report/generated/
# (assignment 2: report/layout/generated/). pdflatex runs twice: the second
# run fills in the total page count.
REPORT_PARTS = isa_table cond_table formats results add_translate add_ram add_trace mul_translate mul_ram mul_trace
LAYOUT_REPORT_PARTS = numbers code data load call1 call2 call3 call4 end returns

report: report-cpu report-layout

# Assignment 1. The listings come straight from the source files (LaTeX reads them).
report-cpu: build/gen_report
	mkdir -p report/generated
	for part in $(REPORT_PARTS); do ./build/gen_report $$part > report/generated/$$part.tex || exit 1; done
	awk '/The whole computer/{s=NR} /} CPU;/{e=NR} END{print "\\lstinputlisting[style=csrc, firstline=" s ", lastline=" e ", firstnumber=1]{../src/cpu.h}"}' src/cpu.h > report/generated/cpu_struct.tex
	printf '\\lstinputlisting[style=asmsrc]{../programs/add.asm}\n' > report/generated/add_asm.tex
	n=$$(awk '/\*\//{f=1; next} f && NF {print NR; exit}' programs/multiply.c); \
	  printf '\\lstinputlisting[style=csrc, firstline=%s, firstnumber=1]{../programs/multiply.c}\n' $$n > report/generated/mul_c.tex
	cd report && pdflatex -interaction=nonstopmode -halt-on-error report.tex > /dev/null || (tail -20 report.log; exit 1)
	cd report && pdflatex -interaction=nonstopmode -halt-on-error report.tex > /dev/null || (tail -20 report.log; exit 1)
	mv report/report.pdf $(PDF)
	rm -f report/report.aux report/report.log report/report.out
	@echo "wrote $(PDF)"

# Assignment 2
report-layout: build/gen_layout_report
	mkdir -p report/layout/generated
	for part in $(LAYOUT_REPORT_PARTS); do ./build/gen_layout_report $$part > report/layout/generated/$$part.tex || exit 1; done
	cd report/layout && pdflatex -interaction=nonstopmode -halt-on-error report.tex > /dev/null || (tail -20 report.log; exit 1)
	cd report/layout && pdflatex -interaction=nonstopmode -halt-on-error report.tex > /dev/null || (tail -20 report.log; exit 1)
	mv report/layout/report.pdf $(LAYOUT_PDF)
	rm -f report/layout/report.aux report/layout/report.log report/layout/report.out
	@echo "wrote $(LAYOUT_PDF)"

# The zip we submit: code, ReadMe, saved outputs and both reports.
zip: clean
	rm -f $(ZIP)
	zip -qr $(ZIP) README.md Makefile src programs tests output \
	  report/report.tex report/team.tex report/gen_report.c \
	  report/layout/report.tex report/layout/team.tex report/layout/gen_report.c \
	  $(PDF) $(LAYOUT_PDF)
	@echo "wrote $(ZIP)"

clean:
	rm -rf spartan build report/report.aux report/report.log report/report.out \
	  report/layout/report.aux report/layout/report.log report/layout/report.out

.PHONY: all test outputs report report-cpu report-layout zip clean
