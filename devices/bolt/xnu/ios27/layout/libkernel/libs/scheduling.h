// Private serial queues share the two existing workers. Queue selection,
// target changes and reference counts are protected by the scheduler lock.
#define SCH_API __attribute__((used,noinline))
enum { sch_background=9,sch_utility=17,sch_default=21,sch_initiated=25,sch_interactive=33 };
typedef struct { unsigned rank; } SchAttr;
static SchAttr sch_attrs[5][16];

SCH_API const SchAttr *dispatch_queue_attr_make_with_qos_class(
        const SchAttr *attr,unsigned qos,int relative) {
    // QoS is the only supported attribute. A second call replaces it.
    (void)attr;
    static const unsigned classes[]={sch_background,sch_utility,sch_default,
                                      sch_initiated,sch_interactive};
    if(relative>0 || relative< -15) return NULL;
    for(unsigned i=0;i<5;i++) if(classes[i]==qos) {
        SchAttr *entry=&sch_attrs[i][-relative];
        lock();
        if(!entry->rank) entry->rank=qos*16+relative;
        unlock();
        return entry;
    }
    return NULL;
}
static bool sch_valid_target(dispatch_queue_t q,dispatch_queue_t target) {
    if(!q || !q->managed || q->immutable || q->active || q->items_head) return false;
    for(dispatch_queue_t p=target;p;p=p->target)
        if(p==q || !p->managed) return false;
    return true;
}
static void sch_drop(dispatch_queue_t q) {
    while(q) {
        CHECK(q->managed && q->base.refs);
        if(--q->base.refs) return;
        CHECK(!q->suspended && !q->active && !q->items_head && !q->items_tail);
        dispatch_queue_t next=q->target;
        *q=(struct dispatch_queue_s){0};
        q=next;
    }
}
static void sch_target(dispatch_queue_t q,dispatch_queue_t target) {
    CHECK(sch_valid_target(q,target));
    if(target) { CHECK(target->base.refs<UINT32_MAX); target->base.refs++; }
    dispatch_queue_t old=q->target;
    q->target=target;
    sch_drop(old);
}
static dispatch_queue_t sch_create(const char *label,const SchAttr *attr,
                                   dispatch_queue_t target,bool immutable) {
    unsigned length=0;
    if(label) while(label[length]) if(++length>=sizeof(lanes[0].label)) return NULL;
    lock();
    dispatch_queue_t q=NULL;
    for(unsigned i=2;i<lane_count;i++) if(!lanes[i].width) {
        q=lanes+i;
        q->base=(struct dispatch_object_s){D_QUEUE,1};
        for(unsigned j=0;j<length;j++) q->label[j]=label[j];
        q->label[length]=0;
        q->width=1;
        q->managed=true;
        q->rank=attr?attr->rank:0;
        sch_target(q,target);
        q->immutable=immutable;
        break;
    }
    unlock();
    return q;
}
SCH_API dispatch_queue_t dispatch_queue_create(const char *label,const void *attr) {
    return sch_create(label,attr,NULL,false);
}
dispatch_queue_t dispatch_queue_create_with_target(const char *,const SchAttr *,dispatch_queue_t)
    __asm__("_dispatch_queue_create_with_target$V2");
SCH_API dispatch_queue_t dispatch_queue_create_with_target(const char *label,const SchAttr *attr,
                                                           dispatch_queue_t target) {
    return sch_create(label,attr,target,true);
}

// Only inspect heads. An item's target chain must be free in its entirety.
// Inherit the nearest explicit QoS. Equal ranks use submission order.
static dispatch_continuation_t sch_pick(dispatch_queue_t *selected) {
    dispatch_queue_t best=NULL;
    unsigned highest=0;
    for(unsigned i=2;i<lane_count;i++) {
        dispatch_queue_t q=lanes+i;
        if(!q->items_head) continue;
        unsigned rank=0;
        bool ready=true;
        for(dispatch_queue_t p=q;p;p=p->target) {
            if(p->active || p->suspended) { ready=false; break; }
            if(!rank) rank=p->rank;
        }
        if(!ready) continue;
        if(!rank || q->items_head->completion) rank=sch_default*16;
        if(!best || rank>highest ||
           (rank==highest && q->items_head->ticket<best->items_head->ticket)) {
            best=q;
            highest=rank;
        }
    }
    if(!best) return NULL;
    dispatch_continuation_t dc=best->items_head;
    os_mpsc_pop_head(os_mpsc(best,items),dc,do_next);
    for(dispatch_queue_t p=best;p;p=p->target) p->active++;
    *selected=best;
    return dc;
}

// A synchronous call borrows its context until the worker retires the
// continuation and releases the target chain. Only the owner can wait.
SCH_API void dispatch_sync_f(dispatch_queue_t q,void *ctx,dispatch_function_t fn) {
    CHECK(q && q->managed && fn && pthread_self()==initial);
    unsigned done=0;
    dispatch_continuation_t dc=_dispatch_continuation_alloc();
    dc->dc_flags=DC_FLAG_CONSUME|DC_FLAG_ALLOCATED;
    dc->dc_func=fn;
    dc->dc_ctxt=ctx;
    dc->completion=&done;
    dx_push(q,dc,0);
    lock();
    while(!done) wait_for(&changed);
    unlock();
}
SCH_API void dispatch_sync(dispatch_queue_t q,dispatch_block_t work) {
    CHECK(work);
    dispatch_sync_f(q,(void *)work,invoke_borrowed);
}
#undef SCH_API
