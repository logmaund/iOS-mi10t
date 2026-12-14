#pragma once
#include <sys/queue.h>
#include <errno.h>
#include "../os/tsd.h"
typedef struct LabThread {
    _Alignas(16) void *tsd[512];
    TAILQ_ENTRY(LabThread) tl_plist;
#ifdef LAB_STRINGS
    char error_text[48];
#ifdef LAB_OBJC_RUNTIME
    struct { unsigned depth,used,marks[8]; void *objects[32]; } pools;
#endif
#endif
    uintptr_t signature;
    uint16_t max_tsd_key;
    unsigned introspection;
#ifdef APPLE_THREADS
    struct pthread_join_context_s *tl_join_ctx;
    struct __darwin_pthread_handler_rec *__cleanup_stack;
    uint32_t tl_exit_gate;
    uint16_t cancel_state;
    bool tl_joinable,tl_joiner_cleans_up,tl_has_custom_stack,canceled,wqthread;
    void *tl_exit_value,*freeaddr,*arg;
    uintptr_t stackaddr;
    size_t freesize;
    void *(*fun)(void *);
#ifdef APPLE_SYNC
    uint64_t zone_type;
#endif
#endif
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
