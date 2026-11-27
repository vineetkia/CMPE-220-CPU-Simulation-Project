/*
 * text.h
 * Our own small string helpers, so the project does not need the C string
 * library. Text is a fixed-size buffer that we add pieces to.
 */
#ifndef TEXT_H
#define TEXT_H

#define TEXT_SIZE 160

typedef struct {
    char s[TEXT_SIZE];  /* always ends with '\0' */
    int n;              /* how many characters are in s */
} Text;

void text_clear(Text *t);
void text_char(Text *t, char c);
void text_add(Text *t, const char *s);
void text_int(Text *t, int value);                     /* -12 */
void text_uint(Text *t, unsigned value);               /* 12 */
void text_hex(Text *t, unsigned value, int digits);    /* hex digits, like "0C" */
void text_bin(Text *t, unsigned value, int bits);      /* binary, like "00001100" */

/* Plain string checks */
int text_length(const char *s);
int text_equal(const char *a, const char *b);
int text_starts(const char *s, const char *start);

#endif
