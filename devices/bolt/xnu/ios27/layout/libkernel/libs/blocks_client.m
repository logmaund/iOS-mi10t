// MRC forces object ownership through the runtime's registered RR callbacks.
@protocol Receiver
- (void)add:(int)value;
@end
struct dispatch_queue_s;
typedef struct dispatch_queue_s *dispatch_queue_t;
typedef void (^dispatch_block_t)(void);
extern void dispatch_async(dispatch_queue_t,dispatch_block_t);
extern void dispatch_once(unsigned long *,dispatch_block_t);
extern void lab_gate(void);
extern void lab_initialize(unsigned);
extern void lab_observe(unsigned);

__attribute__((noinline))
void lab_submit(dispatch_queue_t queue,id<Receiver> target,int seed) {
    __block int counter=seed;
    dispatch_async(queue,^{ lab_gate(); [target add:++counter]; });
    dispatch_async(queue,^{ lab_gate(); [target add:++counter]; });
}

void lab_race(dispatch_queue_t queue,unsigned long *token,unsigned index) {
    dispatch_async(queue,^{
        dispatch_once(token,^{ lab_initialize(index); });
        lab_observe(index);
    });
}
