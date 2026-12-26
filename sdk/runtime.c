/* What the compiler expects to exist: division (the CPU has none) and memory helpers. */
typedef unsigned int u32;
typedef unsigned long long u64;

__attribute__((used)) u64 divide_both(u32 n, u32 d) {   /* quotient low, remainder high */
    u32 q = 0, r = 0;
    if (!d)
        return 0;
    for (int i = 31; i >= 0; i--) {
        r = r << 1 | (n >> i & 1);
        if (r >= d) {
            r -= d;
            q |= 1u << i;
        }
    }
    return (u64)r << 32 | q;
}
u64 __aeabi_uidivmod(u32 n, u32 d) { return divide_both(n, d); }
u32 __aeabi_uidiv(u32 n, u32 d) { return (u32)divide_both(n, d); }
u64 __aeabi_idivmod(int n, int d) {
    u64 x = divide_both(n < 0 ? -(u32)n : n, d < 0 ? -(u32)d : d);
    u32 q = (u32)x, r = x >> 32;
    if ((n < 0) != (d < 0))
        q = -q;
    if (n < 0)
        r = -r;
    return (u64)r << 32 | q;
}
int __aeabi_idiv(int n, int d) { return (int)__aeabi_idivmod(n, d); }

void *memcpy(void *to, const void *from, u32 n) {
    char *a = to;
    const char *b = from;
    if (!(((u32)a | (u32)b) & 3))
        for (; n >= 4; n -= 4, a += 4, b += 4)
            *(u32 *)a = *(const u32 *)b;
    while (n--)
        *a++ = *b++;
    return to;
}
void *memmove(void *to, const void *from, u32 n) {
    char *a = to;
    const char *b = from;
    if (a <= b)
        return memcpy(to, from, n);
    while (n--)
        a[n] = b[n];
    return to;
}
void *memset(void *to, int c, u32 n) {
    char *a = to;
    for (; n && (u32)a & 3; n--)
        *a++ = c;
    for (; n >= 4; n -= 4, a += 4)
        *(u32 *)a = (c & 255) * 0x01010101u;
    while (n--)
        *a++ = c;
    return to;
}
int memcmp(const void *x, const void *y, u32 n) {
    const unsigned char *a = x, *b = y;
    for (; n--; a++, b++)
        if (*a != *b)
            return *a - *b;
    return 0;
}
void __aeabi_memcpy(void *a, const void *b, u32 n) { memcpy(a, b, n); }
void __aeabi_memcpy4(void *a, const void *b, u32 n) { memcpy(a, b, n); }
void __aeabi_memcpy8(void *a, const void *b, u32 n) { memcpy(a, b, n); }
void __aeabi_memmove(void *a, const void *b, u32 n) { memmove(a, b, n); }
void __aeabi_memmove4(void *a, const void *b, u32 n) { memmove(a, b, n); }
void __aeabi_memset(void *a, u32 n, int c) { memset(a, c, n); }
void __aeabi_memset4(void *a, u32 n, int c) { memset(a, c, n); }
void __aeabi_memset8(void *a, u32 n, int c) { memset(a, c, n); }
void __aeabi_memclr(void *a, u32 n) { memset(a, 0, n); }
void __aeabi_memclr4(void *a, u32 n) { memset(a, 0, n); }
void __aeabi_memclr8(void *a, u32 n) { memset(a, 0, n); }

const void *ipod;   /* the interface; the system fills it in before start() */
