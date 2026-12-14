#pragma once
#include <stddef.h>
#include <stdint.h>

// Define and exercise these symbols directly even when the SDK has
// installed function-like macros for ordinary application calls.
#undef memcpy
#undef memmove
#undef memset
#undef strcpy
#undef strncpy
#undef strlcpy
#undef strlcat
#undef strnlen
#undef strlen

void *memcpy(void *,const void *,size_t);
void *memmove(void *,const void *,size_t);
void *memset(void *,int,size_t);
int memcmp(const void *,const void *,size_t);
void *memchr(const void *,int,size_t);
char *strchr(const char *,int);
char *strrchr(const char *,int);
size_t strlen(const char *);
size_t strnlen(const char *,size_t);
int strcmp(const char *,const char *);
int strncmp(const char *,const char *,size_t);
char *strcpy(char *,const char *);
char *strncpy(char *,const char *,size_t);
size_t strlcpy(char *,const char *,size_t);
size_t strlcat(char *,const char *,size_t);
size_t __strlcpy_chk(char *,const char *,size_t,size_t);
char *strstr(const char *,const char *);
char *strnstr(const char *,const char *,size_t);
char *strsep(char **,const char *);
char *strdup(const char *);
char *strndup(const char *,size_t);
long strtol(const char *,char **,int);
long long strtoll(const char *,char **,int);
char *strerror(int);
int *__error(void);
char *lab_error_buffer(void);
