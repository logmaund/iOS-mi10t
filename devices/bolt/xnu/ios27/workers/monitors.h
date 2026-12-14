// Two process-lifetime objects. The gate protects ownership metadata only.
// A waiter drops the gate before sleeping on the release generation.
typedef struct {
    void *object;
    long owner;
    unsigned gate,depth,entries,generation;
} Monitor;
static Monitor monitors[2];
static unsigned holding,blocked,rejected;
void install_token(unsigned index,void *object) {
    if(index>=2 || !object || monitors[index].object) fail(120);
    monitors[index].object=object;
}
static Monitor *lookup(void *object) {
    for(unsigned i=0;i<2;i++) if(object==monitors[i].object) return monitors+i;
    fail(121);
}
void meet(unsigned step) {
    if(step==1) {
        publish(&holding,1);
        wait_for(&blocked,1);
    } else wait_for(&holding,1);
}
int objc_sync_enter(void *object) {
    if(!object) return 0;
    Monitor *m=lookup(object);
    long id=thread_id();
    for(unsigned i=0;i<2000;i++) {
        lock(&m->gate);
        if(!m->owner || m->owner==id) {
            m->owner=id;
            m->depth++;
            m->entries++;
            unlock(&m->gate);
            return 0;
        }
        unsigned generation=__atomic_load_n(&m->generation,__ATOMIC_RELAXED);
        if(m==monitors && m->depth==2) publish(&blocked,1);
        unlock(&m->gate);
        syscall6(wait_call,compare_wait,(long)&m->generation,generation,5000,0,0);
    }
    fail(122);
}
int objc_sync_exit(void *object) {
    if(!object) return 0;
    Monitor *m=lookup(object);
    long id=thread_id();
    lock(&m->gate);
    if(m->owner!=id || !m->depth) {
        rejected++;
        unlock(&m->gate);
        return -1;
    }
    if(!--m->depth) {
        m->owner=0;
        publish(&m->generation,__atomic_load_n(&m->generation,__ATOMIC_RELAXED)+1);
    }
    unlock(&m->gate);
    return 0;
}
void require_owner(void *object,unsigned depth) {
    Monitor *m=lookup(object);
    lock(&m->gate);
    if(m->owner!=thread_id() || m->depth!=depth) fail(123);
    unlock(&m->gate);
}
