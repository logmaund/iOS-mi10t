// Build the pinned source with this test's private VM and locking adapters.
#include "early_malloc.c"

void (bzero)(void *p,size_t n) {
    volatile unsigned char *q=p;
    while(n--) *q++=0;
}

int arena_empty(void) {
    struct mfm_arena *a=mfm_zone_address();
    return a && a==reservation && !a->mfmh_alloc_count && !a->mfmh_size && !a->mfmh_bump;
}

int arena_last_value(const void *value) {
    struct mfm_arena *a=mfm_zone_address();
    return a && a==reservation && a->mfmh_alloc_count==1 && a->mfmh_size==1 &&
           mfm_alloc_size(value)==MFM_QUANTUM;
}

// Two adjacent holes must coalesce while a later block is still live.
// Split the merged block, check that it was cleared, then drain the arena.
int arena_start(void) {
    mfm_initialize();
    if(!arena_empty() || mfm_alloc(MFM_ALLOC_SIZE_MAX+1)) return 0;
    unsigned char *a=mfm_alloc(512),*b=mfm_alloc(512),*last=mfm_alloc(MFM_ALLOC_SIZE_MAX);
    if(!a || b!=a+512 || !last || mfm_alloc_size(last)!=MFM_ALLOC_SIZE_MAX) return 0;
    for(size_t i=0;i<512;i++) { a[i]=0x11; b[i]=0x22; }
    last[MFM_ALLOC_SIZE_MAX-1]=0x55;
    mfm_free(a);
    mfm_free(b);
    unsigned char *joined=mfm_alloc(1024);
    if(joined!=a || mfm_alloc_size(joined)!=1024) return 0;
    for(unsigned i=0;i<1024;i++) if(joined[i]) return 0;
    mfm_free(joined);
    void *x=mfm_alloc(512), *y=mfm_alloc(512);
    if(x!=a || y!=b || last[MFM_ALLOC_SIZE_MAX-1]!=0x55) return 0;
    mfm_free(y);
    mfm_free(last);
    mfm_free(x);
    return arena_empty();
}
