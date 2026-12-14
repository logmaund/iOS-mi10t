// This fixed entry receives a thread port in x1. It never returns or calls
// a function supplied through a syscall argument. The stack is process-owned.
__attribute__((used,noreturn)) void worker_entry(long memory,long port) {
    (void)memory;
    worker_id=syscall6(self_id,0,0,0,0,0,0);
    worker_result=participate(1);
    publish(&done,1);
    syscall6(terminate_call,0,0,port,0,0,0);
    syscall6(SYS_exit,181,0,0,0,0,0);
    __builtin_unreachable();
}
int launch_worker(void) {
    // Use the compiler's ARM64e function-pointer representation at registration.
    void (*entry)(long,long)=worker_entry;
    main_id=syscall6(self_id,0,0,0,0,0,0);
    if(syscall6(register_call,(long)entry,0,0,0,0,0)<0) { STEP("thread registration failed"); return 0; }
    long stack=syscall6(197,0,81920,3,0x1002,-1,0);
    if(stack<=0 || syscall6(create_call,(long)entry,0,stack+65536,stack+65536,custom_stack,0)<0) {
        STEP("thread creation failed"); return 0;
    }
    return await_phase(&phase[1],1);
}
