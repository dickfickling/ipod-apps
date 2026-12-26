#pragma once
#include <stddef.h>
#include <stdarg.h>
typedef struct FILE FILE;
#define stdout ((FILE *)0)
#define stderr ((FILE *)0)
#define printf(...) ((void)0)
#define fprintf(...) ((void)0)
#define vfprintf(...) ((void)0)
#define puts(s) ((void)0)
#define putchar(c) ((void)0)
#define fflush(f) ((void)0)
enum { SEEK_SET, SEEK_CUR, SEEK_END };
FILE *fopen(const char *, const char *);
size_t fread(void *, size_t, size_t, FILE *);
size_t fwrite(const void *, size_t, size_t, FILE *);
int fseek(FILE *, long, int);
long ftell(FILE *);
int fclose(FILE *);
int remove(const char *);
int rename(const char *, const char *);
int vsnprintf(char *, size_t, const char *, va_list);
int snprintf(char *, size_t, const char *, ...);
int sscanf(const char *, const char *, ...);
