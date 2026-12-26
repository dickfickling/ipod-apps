/* The little of the C library that Doom uses. */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
int errno;
void *ipod_alloc(int n);

/* Only a few things at startup, and strings, are allocated this way, so nothing is given back. */
void *malloc(size_t n) {
    size_t *p = ipod_alloc(n + 8);
    *p = n;
    return p + 2;
}
void *calloc(size_t a, size_t b) { return memset(malloc(a * b), 0, a * b); }
void free(void *p) {}
void *realloc(void *p, size_t n) {
    void *q = malloc(n);
    if (p) {
        size_t had = ((size_t *)p)[-2];
        memcpy(q, p, had < n ? had : n);
    }
    return q;
}
int abs(int n) { return n < 0 ? -n : n; }
int atoi(const char *s) {
    int n = 0, minus = 0;
    while (*s == ' ')
        s++;
    if (*s == '-')
        minus = 1, s++;
    while (*s >= '0' && *s <= '9')
        n = n * 10 + *s++ - '0';
    return minus ? -n : n;
}
int sscanf(const char *s, const char *how, ...) { return 0; }

int toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
int tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isalpha(int c) { return tolower(c) >= 'a' && tolower(c) <= 'z'; }
int isprint(int c) { return c >= 32 && c < 127; }

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}
char *strcpy(char *to, const char *from) { return memcpy(to, from, strlen(from) + 1); }
char *strcat(char *to, const char *from) { strcpy(to + strlen(to), from); return to; }
char *strncpy(char *to, const char *from, size_t n) {
    size_t i = 0;
    for (; i < n && from[i]; i++)
        to[i] = from[i];
    for (; i < n; i++)
        to[i] = 0;
    return to;
}
int strncmp(const char *a, const char *b, size_t n) {
    for (; n; n--, a++, b++)
        if (*a != *b || !*a)
            return (unsigned char)*a - (unsigned char)*b;
    return 0;
}
int strcmp(const char *a, const char *b) { return strncmp(a, b, -1); }
int strncasecmp(const char *a, const char *b, unsigned n) {
    for (; n; n--, a++, b++)
        if (tolower(*a) != tolower(*b) || !*a)
            return tolower((unsigned char)*a) - tolower((unsigned char)*b);
    return 0;
}
int strcasecmp(const char *a, const char *b) { return strncasecmp(a, b, -1); }
char *strchr(const char *s, int c) {
    for (;; s++) {
        if (*s == (char)c)
            return (char *)s;
        if (!*s)
            return 0;
    }
}
char *strrchr(const char *s, int c) {
    char *last = 0;
    while ((s = strchr(s, c))) {
        last = (char *)s;
        if (!*s++)
            break;
    }
    return last;
}
char *strstr(const char *s, const char *what) {
    size_t n = strlen(what);
    for (; *s; s++)
        if (!strncmp(s, what, n))
            return (char *)s;
    return n ? 0 : (char *)s;
}
char *strdup(const char *s) { return strcpy(malloc(strlen(s) + 1), s); }

int vsnprintf(char *out, size_t size, const char *f, va_list a) {
    size_t n = 0;
#define PUT(c) do { if (n + 1 < size) out[n] = (c); n++; } while (0)
    for (; *f; f++) {
        if (*f != '%') {
            PUT(*f);
            continue;
        }
        int width = 0, least = -1, left = 0, zero = 0;
        for (f++; *f == '-' || *f == '0'; f++)
            *f == '-' ? (left = 1) : (zero = 1);
        for (; isdigit(*f); f++)
            width = width * 10 + *f - '0';
        if (*f == '.')
            for (least = 0, f++; isdigit(*f); f++)
                least = least * 10 + *f - '0';
        while (*f == 'l')
            f++;
        char b[12];
        const char *s = b;
        int len = 0, minus = 0;
        if (*f == 's') {
            s = va_arg(a, const char *);
            if (!s)
                s = "";
            while (s[len] && len != least)
                len++;
            zero = 0, least = -1;
        } else if (*f == 'c') {
            b[len++] = va_arg(a, int);
        } else if (*f == '%') {
            b[len++] = '%';
        } else {
            unsigned v = va_arg(a, unsigned), base = *f == 'x' || *f == 'X' || *f == 'p' ? 16 : 10;
            if ((*f == 'd' || *f == 'i') && (int)v < 0)
                minus = 1, v = -v;
            char *p = b + sizeof b;
            do
                *--p = "0123456789abcdef"[v % base];
            while (v /= base);
            s = p;
            len = b + sizeof b - p;
        }
        int zeros = least > len ? least - len : 0;
        if (zero && !left && least < 0 && width > len + minus)
            zeros = width - len - minus;
        int pad = width - len - zeros - minus;
        while (!left && pad-- > 0)
            PUT(' ');
        if (minus)
            PUT('-');
        while (zeros--)
            PUT('0');
        while (len--)
            PUT(*s++);
        while (left && pad-- > 0)
            PUT(' ');
    }
    if (size)
        out[n < size ? n : size - 1] = 0;
    return n;
}
int snprintf(char *out, size_t size, const char *f, ...) {
    va_list a;
    va_start(a, f);
    int n = vsnprintf(out, size, f, a);
    va_end(a);
    return n;
}
