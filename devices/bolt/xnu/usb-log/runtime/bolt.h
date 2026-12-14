#ifndef BOLT_C_H
#define BOLT_C_H
#include <stddef.h>
#include <stdint.h>
// A single-threaded subset for freestanding Darwin test programs.
extern int errno;
#define O_RDONLY 0
typedef long ssize_t;
int getpid(void);
int getppid(void);
int open(const char *path, int flags, ...);
int close(int fd);
ssize_t read(int fd, void *buffer, size_t count);
ssize_t write(int fd, const void *buffer, size_t count);
int puts(const char *text);
size_t strlen(const char *text);
int strcmp(const char *a, const char *b);
void *memcpy(void *dest, const void *src, size_t size);
void *memset(void *dest, int value, size_t size);
void *malloc(size_t size);
void *calloc(size_t count, size_t size);
void *realloc(void *pointer, size_t size);
void free(void *pointer);
int sysctlbyname(const char *name, void *value, size_t *size, void *newval, size_t newlen);
#endif
