// The two tokens have process lifetime. Clang emits the sync calls and the
// unlocks on both return paths. The client never sends a class message.
#include "jobs.h"
__attribute__((objc_root_class))
@interface LockToken { Class isa; }
@end
@implementation LockToken
@end
unsigned long _objc_empty_cache[2];
extern struct objc_class token_type __asm__("_OBJC_CLASS_$_LockToken");
static struct { Class isa; } tokens[2];
static unsigned total;
extern void install_token(unsigned index,id object);
extern void require_owner(id object,unsigned depth);
extern void meet(unsigned step);
extern int objc_sync_exit(id object);
extern void fail(int code) __attribute__((noreturn));

void prepare_tokens(void) {
    for(unsigned i=0;i<2;i++) {
        tokens[i].isa=(Class)&token_type;
        install_token(i,(id)&tokens[i]);
    }
}
static int contested(id token) {
    @synchronized(token) {
        @synchronized(token) {
            require_owner(token,2);
            meet(1);
            return 7;
        }
    }
}
void perform_job(unsigned lane,unsigned number,unsigned first) {
    id primary=(id)&tokens[0],secondary=(id)&tokens[1];
    if(number==1) {
        if(lane==first) {
            if(contested(primary)!=7) fail(101);
        } else {
            meet(2);
            @synchronized(secondary) {
                require_owner(secondary,1);
                if(objc_sync_exit(primary)!=-1) fail(102);
            }
            @synchronized(primary) { require_owner(primary,1); }
        }
    }
    for(unsigned i=0;i<increments;i++) {
        @synchronized(primary) {
            require_owner(primary,1);
            unsigned old=total;
            @synchronized(primary) {
                require_owner(primary,2);
#ifdef DROP_UPDATE
                if(first || lane || number!=3 || i) total=old+1;
#else
                total=old+1;
#endif
            }
            require_owner(primary,1);
        }
    }
}
unsigned read_total(void) { return total; }
