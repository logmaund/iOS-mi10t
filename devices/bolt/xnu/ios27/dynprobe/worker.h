#ifdef CLEANUP_TEST
enum { stack_page=16384, stack_bytes=5*stack_page, protect_call=74, no_memory=12 };
static long stack_base;

// Reapply the existing read/write permissions without accessing the bytes.
// Once XNU removes the mapping, the same check must return ENOMEM per page.
static int stack_gone(void) {
    for(unsigned page=0;page<5;page++) {
        long addr=stack_base+page*stack_page;
        for(unsigned tries=0;;tries++) {
            long rc=syscall6(protect_call,addr,stack_page,3,0,0,0);
            if(rc==-no_memory) break;
            if(rc || tries==100) return 0;
            syscall6(wait_call,compare_wait,(long)&done,1,1000,0,0);
        }
    }
    return 1;
}
#endif

// This fixed entry receives a thread port in x1. It never returns or calls
// a function supplied through a syscall argument. The stack is process-owned.
__attribute__((used,noreturn)) void worker_entry(long memory,long port) {
    (void)memory;
    worker_id=syscall6(self_id,0,0,0,0,0,0);
    worker_result=participate(1);
#ifdef CLEANUP_TEST
    worker_result=finish_thread(1,worker_result);
#endif
    publish(&done,1);
#ifdef CLEANUP_TEST
    syscall6(terminate_call,stack_base,stack_bytes,port,0,0,0);
#else
    syscall6(terminate_call,0,0,port,0,0,0);
#endif
    syscall6(SYS_exit,181,0,0,0,0,0);
    __builtin_unreachable();
}
int launch_worker(void) {
    // Use the compiler's ARM64e function-pointer representation at registration.
    void (*entry)(long,long)=worker_entry;
    main_id=syscall6(self_id,0,0,0,0,0,0);
    if(syscall6(register_call,(long)entry,0,0,0,0,0)<0) { STEP("thread registration failed"); return 0; }
    long stack=syscall6(197,0,81920,3,0x1002,-1,0);
#ifdef CLEANUP_TEST
    if(stack<=0 || syscall6(protect_call,stack,stack_bytes,3,0,0,0)) return 0;
    stack_base=stack;
#endif
    if(stack<=0 || syscall6(create_call,(long)entry,0,stack+65536,stack+65536,custom_stack,0)<0) {
        STEP("thread creation failed"); return 0;
    }
    return await_phase(&phase[1],1);
}
