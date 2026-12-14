void lab_blocks_begin(void);
void lab_submit(dispatch_queue_t,void *,int);
void lab_race(dispatch_queue_t,dispatch_once_t *,unsigned);
static struct receiver { unsigned refs,calls; } *receiver;
static unsigned submitted,retains,releases,finalized,disposed;
static dispatch_once_t token;
static unsigned initializations,published,observed;
static LabThread *observers[2];

// During submission the caller owns the receiver and workers stop at the
// gate. After publication only the serial queue accesses it.
void receiver_retain(const void *p) {
    CHECK(p==receiver && receiver->refs && pthread_self()==initial);
    receiver->refs++;
    retains++;
}
void receiver_release(const void *p) {
    CHECK(p==receiver && receiver->refs);
    releases++;
    if(!--receiver->refs) {
        CHECK(receiver->calls==2 && pthread_self()!=initial);
        finalized++;
        mfm_free(receiver);
        receiver=NULL;
    }
}
#ifdef APPLE_MAINQUEUE
static unsigned main_running;
#endif
void block_disposed(const void *p) {
#ifdef APPLE_MAINQUEUE
    CHECK(p && (pthread_self()!=initial || main_running));
#else
    CHECK(p && pthread_self()!=initial);
#endif
    __atomic_add_fetch(&disposed,1,__ATOMIC_RELAXED);
}
void lab_gate(void) {
    CHECK(pthread_self()!=initial && await_phase(&submitted,1));
}
// Implement precisely the compiler's add: message stub. x1 is reserved.
void deliver(void *,void *,int) __asm__("_objc_msgSend$add:");
void deliver(void *p,void *unused,int value) {
    CHECK(receiver && p==receiver && receiver->calls<2);
    CHECK(receiver->refs==2-receiver->calls && value==41+(int)receiver->calls);
    receiver->calls++;
}

void lab_initialize(unsigned i) {
    CHECK(i<2 && pthread_self()!=initial);
    CHECK(__atomic_add_fetch(&initializations,1,__ATOMIC_RELAXED)==1);
    CHECK(await_phase(&once_waiter,1));
    published=100+i;
}
void lab_observe(unsigned i) {
    // Pair with the gate's release even on the relaxed waiter exit.
    CHECK(__atomic_load_n(&token,__ATOMIC_ACQUIRE)==DLOCK_ONCE_DONE);
    CHECK(i<2 && (published==100 || published==101));
    lock();
    CHECK(!observers[i] && pthread_self()!=initial);
    observers[i]=pthread_self();
    observed|=1u<<i;
    unlock();
}
static void unexpected_once(void *unused) { stop(__LINE__); }

static void run_blocks(void) {
    lab_blocks_begin();
    receiver=mfm_alloc(sizeof(*receiver));
    CHECK(receiver && !receiver->calls);
    receiver->refs=1;
    lab_submit(serial_q,receiver,40);
    CHECK(retains==2 && receiver->refs==3 && !receiver->calls);
    receiver_release(receiver);
    publish(&submitted,1);
    lock();
    while(retired<34) wait_for(&changed);
    CHECK(retired==34 && !receiver && finalized==1 && releases==3 && disposed==2);
    unlock();
    for(unsigned i=0;i<2;i++) lab_race(parallel_q,&token,i);
    lock();
    while(retired<36) wait_for(&changed);
    CHECK(retired==36 && disposed==4 && observed==3 && observers[0]!=observers[1]);
    CHECK(initializations==1 && once_waiter && token==DLOCK_ONCE_DONE);
    unlock();
    dispatch_once_f(&token,NULL,unexpected_once);
}
