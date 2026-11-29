# SPARTAN-16 Makefile
#
#   make           build the ./spartan program
#   make test      build and run the tests
#   make outputs   save the traces of our programs in output/
#   make report    build the PDF report (needs pdflatex)
#   make zip       make the zip file we submit
#   make clean     remove everything that was built

CC     ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -pedantic -O2

PARTS   = src/text.c src/isa.c src/components.c src/cpu.c src/programs.c src/display.c
HEADERS = src/text.h src/isa.h src/components.h src/cpu.h src/programs.h src/display.h
PDF     = SPARTAN16_CPU_Design_Report.pdf
ZIP     = CMPE220_SPARTAN16.zip

all: spartan

spartan: $(PARTS) src/main.c $(HEADERS)
	$(CC) $(CFLAGS) -o spartan $(PARTS) src/main.c

build:
	mkdir -p build

build/test_spartan: $(PARTS) tests/test_spartan.c $(HEADERS) | build
	$(CC) $(CFLAGS) -Isrc -o build/test_spartan $(PARTS) tests/test_spartan.c

build/gen_report: $(PARTS) report/gen_report.c $(HEADERS) | build
	$(CC) $(CFLAGS) -Isrc -o build/gen_report $(PARTS) report/gen_report.c

# The C tests, then two checks for each program:
#   - the copy in src/programs.c matches what we wrote (programs/add.asm, programs/multiply.c)
#   - the answer is right: 12 for add, and for multiply the same answer as
#     multiply.c built with $(CC)
test: build/test_spartan spartan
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

outputs: spartan
	mkdir -p output
	./spartan run add > output/add_trace.txt
	./spartan run multiply > output/multiply_trace.txt
	./spartan isa > output/isa.txt

# Each report table is printed by gen_report and saved to report/generated/.
# The listings come straight from the source files (LaTeX reads them).
# pdflatex runs twice: the second run fills in the total page count.
REPORT_PARTS = isa_table cond_table formats results add_translate add_ram add_trace mul_translate mul_ram mul_trace

report: build/gen_report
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

# The zip we submit: code, ReadMe, saved outputs and the report.
zip: clean
	rm -f $(ZIP)
	zip -qr $(ZIP) README.md Makefile src programs tests report/report.tex report/team.tex report/gen_report.c output $(PDF)
	@echo "wrote $(ZIP)"

clean:
	rm -rf spartan build report/report.aux report/report.log report/report.out

.PHONY: all test outputs report zip clean
