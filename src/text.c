/*
 * text.c
 * Our own small string helpers (see text.h).
 */
#include "text.h"

void text_clear(Text *t)
{
    t->n = 0;
    t->s[0] = '\0';
}

void text_char(Text *t, char c)
{
    if (t->n < TEXT_SIZE - 1) {
        t->s[t->n++] = c;
        t->s[t->n] = '\0';
    }
}

void text_add(Text *t, const char *s)
{
    while (*s)
        text_char(t, *s++);
}

void text_uint(Text *t, unsigned value)
{
    char digits[12];
    int count = 0;

    /* collect the digits backwards, then add them in the right order */
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0);
    while (count > 0)
        text_char(t, digits[--count]);
}

void text_int(Text *t, int value)
{
    if (value < 0) {
        text_char(t, '-');
        text_uint(t, (unsigned)(-value));
    } else {
        text_uint(t, (unsigned)value);
    }
}

void text_hex(Text *t, unsigned value, int digits)
{
    static const char HEX[] = "0123456789ABCDEF";
    int i;

    for (i = digits - 1; i >= 0; i--)
        text_char(t, HEX[(value >> (4 * i)) & 0xF]);
}

void text_bin(Text *t, unsigned value, int bits)
{
    int i;

    for (i = bits - 1; i >= 0; i--)
        text_char(t, ((value >> i) & 1) ? '1' : '0');
}

int text_length(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

int text_equal(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

int text_starts(const char *s, const char *start)
{
    while (*start) {
        if (*s != *start)
            return 0;
        s++;
        start++;
    }
    return 1;
}
