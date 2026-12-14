// The interpreter cannot relocate initial function pointers. Register all
// three hooks before submitting work, using libclosure's own RR2 interface.
#include "Block_private.h"
#include <stdlib.h>
#include <string.h>
#include <tuple>
#include <utility>
extern "C" void *mfm_alloc(size_t);
extern "C" void mfm_free(void *);
extern "C" void receiver_retain(const void *);
extern "C" void receiver_release(const void *);
extern "C" void block_disposed(const void *);
static void (*_Block_retain_object)(const void *);
static void (*_Block_release_object)(const void *);
static void (*_Block_destructInstance)(const void *);
extern "C" void abort(void) { __builtin_trap(); }

static void *lab_move(void *dest,const void *src,size_t n) {
    auto d=static_cast<volatile unsigned char *>(dest);
    auto s=static_cast<const volatile unsigned char *>(src);
    if((uintptr_t)d<(uintptr_t)s) {
        for(size_t i=0;i<n;i++) d[i]=s[i];
    } else {
        while(n) { --n; d[n]=s[n]; }
    }
    return dest;
}
#define malloc mfm_alloc
#define free mfm_free
#define memmove lab_move
#include "runtime.cpp.inc"

extern "C" void lab_blocks_begin(void) {
    Block_callbacks_RR rr;
    rr.size=sizeof(rr);
    rr.retain=receiver_retain;
    rr.release=receiver_release;
    rr.destructInstance=block_disposed;
    _Block_use_RR2(&rr);
}
