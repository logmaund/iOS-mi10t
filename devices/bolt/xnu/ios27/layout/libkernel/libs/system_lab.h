#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// Process-private lock words. The low bit is clear while a wake is needed.
typedef struct { uint32_t owner; } LabUnfair;
typedef struct { LabUnfair lock; uint32_t depth; } LabRecursive;
void os_unfair_lock_lock(LabUnfair *);
void os_unfair_lock_lock_with_options(LabUnfair *,uint32_t);
void os_unfair_lock_unlock(LabUnfair *);
bool os_unfair_lock_trylock(LabUnfair *);
void os_unfair_lock_assert_owner(LabUnfair *);
void os_unfair_lock_assert_not_owner(LabUnfair *);
void os_unfair_recursive_lock_lock_with_options(LabRecursive *,uint32_t);
void os_unfair_recursive_lock_unlock(LabRecursive *);

void *malloc(size_t);
void *realloc(void *,size_t);
void free(void *);
void *malloc_type_malloc(size_t,uint64_t);
void *malloc_type_realloc(void *,size_t,uint64_t);
void *malloc_type_calloc(size_t,size_t,uint64_t);
size_t malloc_size(const void *);

void system_begin(void);
void system_worker(unsigned);
void system_release(void);
void run_system_lab(void);
