#pragma once
#include <sys/queue.h>
#include <errno.h>
#include "../os/tsd.h"
typedef struct LabThread {
    _Alignas(16) void *tsd[512];
    TAILQ_ENTRY(LabThread) tl_plist;
    uintptr_t signature;
    uint16_t max_tsd_key;
    unsigned introspection;
} LabThread;
void lab_list_init(void);
void lab_attach(LabThread *);
void lab_detach(LabThread *);
void _pthread_key_global_init(const char **);
void _pthread_tsd_cleanup(LabThread *);
int pthread_key_create(pthread_key_t *,void (*)(void *));
int pthread_key_delete(pthread_key_t);
int pthread_setspecific(pthread_key_t,const void *);
void *pthread_getspecific(pthread_key_t);
LabThread *pthread_self(void);
LabThread *_pthread_self(void);
#ifndef LAB_MALLOC
void mfm_initialize(void);
void *mfm_alloc(size_t);
void mfm_free(void *);
size_t mfm_alloc_size(const void *);
bool mfm_claimed_address(void *);
void *mfm_zone_address(void);
#endif
