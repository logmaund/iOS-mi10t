// Single-threaded interpreter only. Ask XNU for a fresh, inaccessible
// reservation and place files only inside it. Gaps and end guards stay inert.
#ifdef EXEC_REUSE
#include "reuse.h"
static Snapshot snapshot;
#endif
static Q window,window_size,lowest,span;
static W gaps;
static int reserve_layout(void) {
    MUST(!window && region_count==103);
    lowest=regions[0].addr;
    Q top=lowest;
    for(W i=0;i<region_count;i++) {
        struct region *r=regions+i;
        MUST(!((r->addr|r->size|r->offset)%PAGE_BYTES) && r->addr>=top &&
             r->size && r->addr+r->size>r->addr);
        if(r->addr!=top) gaps++;
        top=r->addr+r->size;
    }
    span=top-lowest;
    MUST(lowest==LAYOUT_LOW && span==LAYOUT_SPAN && gaps==LAYOUT_GAPS);
    window_size=span+2*PAGE_BYTES;
    enum { anon_private=0x1002 };
    Q hint=0;
#ifdef EXEC_REUSE
    // A hint only. Never replace a mapping outside our own reservation.
    hint=CACHE_HINT-PAGE_BYTES;
#endif
    long p=syscall6(197,hint,window_size,0,anon_private,-1,0);
    MUST(!hint || (Q)p==hint);
    MUST(p>0 && !(p%PAGE_BYTES) && (Q)p+window_size>(Q)p);
    window=p;
    return 1;
}
static Q destination(Q addr,Q size) {
    if(!window || !size || addr<lowest || size>span || addr-lowest>span-size) return 0;
    return window+PAGE_BYTES+(addr-lowest);
}
static int release_layout(void) {
    if(!window) return 0;
    MUST(!syscall6(73,window,window_size,0,0,0,0));
    window=0;
    for(W i=0;i<region_count;i++) regions[i].view=0;
    return 1;
}
