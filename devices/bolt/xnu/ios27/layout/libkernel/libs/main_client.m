// ARC owns the captured target. The main thread owns the peer until the
// worker finishes, then drops it before running the first UI callback.
@protocol Counter
- (int)transform:(int)value;
- (int)adjust:(int)value;
@end
typedef struct dispatch_queue_s *Queue;
extern void dispatch_async(Queue,void (^)(void));
extern void wait_for_pump(unsigned);
extern void finish_pump(void);
extern void record_event(unsigned,int);

void submit_events(Queue worker,Queue mainQueue,id<Counter> target,id<Counter> peer,int seed) {
    __weak id<Counter> observer=peer;
    dispatch_async(worker,^{
        wait_for_pump(1);
        int first=[target transform:seed];
        int second=[observer transform:seed];
        record_event(0,first+second);
        dispatch_async(mainQueue,^{
            int result=[target adjust:first];
            record_event(1,result+[observer transform:seed]);
            __weak id<Counter> last=target;
            dispatch_async(mainQueue,^{
                record_event(3,[last adjust:result]);
                dispatch_async(worker,^{
                    wait_for_pump(2);
                    dispatch_async(mainQueue,^{
                        record_event(4,seed);
                        finish_pump();
                    });
                });
            });
        });
        dispatch_async(mainQueue,^{ record_event(2,second); });
    });
}
