/*
 * test_layout.c
 * Tests for the factorial program and the memory layout.
 * Run them with:  make test
 */
#include <stdio.h>

#include "layout_run.h"

static int checks = 0, failures = 0;

/* CHECK(something that should be true, message). If it is false we print
 * the file, the line and the message, and count a failure. Example:
 *     CHECK(run.output == 24, "printed %d", run.output);
 * prints "FAIL tests/...: printed 23" if the answer was ever wrong. */
#define CHECK(cond, ...)                                              \
    do {                                                              \
        checks++;                                                     \
        if (!(cond)) {                                                \
            failures++;                                               \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);             \
            printf(__VA_ARGS__);                                      \
            printf("\n");                                             \
        }                                                             \
    } while (0)

static Run run;     /* one run of factorial(4), shared by all the tests */

/* Every word we wrote by hand: 16 bits, and it decodes back to our assembly. */
static void test_binary_matches_assembly(void)
{
    int i;

    for (i = 0; i < CODE_COUNT; i++) {
        Text t;
        int bits = 0;
        const char *p;

        for (p = CODE[i].bits; *p; p++)
            if (*p == '0' || *p == '1')
                bits++;
        CHECK(bits == 16, "word 0x%02X has %d bits", i, bits);
        text_clear(&t);
        text_instruction(&t, bin(CODE[i].bits), &run.symbols);
        CHECK(text_equal(t.s, CODE[i].assembly), "0x%02X decodes to \"%s\", we wrote \"%s\"",
              i, t.s, CODE[i].assembly);
    }
}

/* The loader puts each part in its own segment. */
static void test_loading(void)
{
    const Snapshot *s = &run.snaps[0];
    int i;

    CHECK(s->kind == SNAP_LOAD, "first snapshot is not the load");
    CHECK(s->pc == 0x00, "PC starts at 0x%02X", s->pc);
    CHECK(s->sp == STACK_TOP, "SP starts at 0x%X", s->sp);
    for (i = 0; i < CODE_COUNT; i++)
        CHECK(s->mem[TEXT_START + i] == bin(CODE[i].bits), "text word 0x%02X", i);
    CHECK(s->mem[ADDR_N] == 4 && s->mem[ADDR_RESULT] == 0, "data is %u, %u", s->mem[ADDR_N], s->mem[ADDR_RESULT]);
    for (i = HEAP_START; i <= STACK_END; i++)
        CHECK(s->mem[i] == 0, "0x%02X is not empty after loading", i);
}

/* One snapshot for each call: factorial(4), (3), (2), (1), each with a 2-word frame.
 * So call 1 has k = 4 and SP = 0x100 - 2 = 0xFE, call 2 has k = 3 and
 * SP = 0xFC, and so on. Call 1 returns to main (0x03), the others return
 * into factorial, right after its CALL (0x10). */
static void test_calls(void)
{
    int i, calls = 0;

    for (i = 0; i < run.snap_count; i++) {
        const Snapshot *s = &run.snaps[i];
        if (s->kind != SNAP_CALL)
            continue;
        calls++;
        CHECK(s->k == 5 - calls, "call %d has k = %d", calls, s->k);
        CHECK(s->sp == 0x100 - 2 * calls, "call %d has SP = 0x%02X", calls, s->sp);
        CHECK(s->pc == ADDR_FACTORIAL, "call %d starts at 0x%02X", calls, s->pc);
        CHECK(s->mem[s->sp] == (calls == 1 ? 0x03 : 0x10), "call %d return address 0x%02X", calls, s->mem[s->sp]);
    }
    CHECK(calls == 4, "%d calls, we expected 4", calls);
    CHECK(run.deepest_sp == 0xF8, "stack went down to 0x%02X", run.deepest_sp);
}

/* The answer, and memory at the end. */
static void test_end(void)
{
    const Snapshot *first = &run.snaps[0];
    const Snapshot *end = &run.snaps[run.snap_count - 1];
    int i;

    CHECK(run.output == 24, "printed %d", run.output);
    CHECK(end->kind == SNAP_END, "last snapshot is not the end");
    CHECK(end->mem[ADDR_RESULT] == 24, "result in RAM is %u", end->mem[ADDR_RESULT]);
    CHECK(end->sp == STACK_TOP, "SP ends at 0x%X", end->sp);
    for (i = TEXT_START; i <= TEXT_END; i++)
        CHECK(end->mem[i] == first->mem[i], "text word 0x%02X changed", i);
    for (i = HEAP_START; i <= HEAP_END; i++)
        CHECK(end->mem[i] == 0, "heap word 0x%02X was used", i);
    CHECK(run.return_count == 4 && run.returns[3].value == 24, "returns");
    CHECK(run.step_count == 46, "%d instructions", run.step_count);
}

/* Run factorial once, then every test looks at that same run. */
int main(void)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } tests[] = {
        {"hand-written binary matches assembly", test_binary_matches_assembly},
        {"loader puts the four segments in place", test_loading},
        {"one stack frame per recursive call", test_calls},
        {"answer 24 and memory at the end", test_end},
    };
    int count = (int)(sizeof tests / sizeof tests[0]);
    int i;

    run_program(&run);
    for (i = 0; i < count; i++) {
        int before = failures;
        tests[i].run();
        printf("%-40s %s\n", tests[i].name, failures == before ? "ok" : "FAILED");
    }
    printf("\n%d tests, %d checks, %d failed\n", count, checks, failures);
    return failures ? 1 : 0;
}
