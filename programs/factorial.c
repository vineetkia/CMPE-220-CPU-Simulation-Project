/*
 * factorial.c
 * Our recursive program: factorial(4) = 4 x 3 x 2 x 1 = 24.
 * We translated it by hand into our SPARTAN-16 assembly and then into binary.
 * The binary is in src/program.c. You can also build this file with cc.
 */
#include <stdio.h>

int n = 4;          /* data segment, 0x40 */
int result;         /* data segment, 0x41 */

int factorial(int k)
{
    if (k <= 1)
        return 1;
    return k * factorial(k - 1);
}

int main(void)
{
    result = factorial(n);
    printf("%d\n", result);
    return 0;
}
