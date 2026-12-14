// Two project threads communicate via monotonic phase numbers.
extern int test_mode(void);
extern int participate(unsigned role);
extern int exercise_threads(ClassRecord *cls);
enum { create_call=360,terminate_call=361,register_call=366,self_id=372,
       wait_call=515,wake_call=516,compare_wait=1,custom_stack=0x01000000 };
static int worker_result;
static long main_id,worker_id;
static unsigned phase[2],done;

static void publish(unsigned *word,unsigned value) {
    __atomic_store_n(word,value,__ATOMIC_RELEASE);
    syscall6(wake_call,compare_wait,(long)word,0,0,0,0);
}
static int await_phase(unsigned *word,unsigned goal) {
    for(unsigned tries=0;tries<2000;tries++) {
        unsigned observed=__atomic_load_n(word,__ATOMIC_ACQUIRE);
        if(observed>=goal) return 1;
        syscall6(wait_call,compare_wait,(long)word,observed,5000,0,0);
    }
    return 0;
}
