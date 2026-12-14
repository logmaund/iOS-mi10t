// Compile this translation unit with ARC. Keep both aliases observable
// across the checkpoints so we can check the ownership transitions.
#include "classes.h"
extern id class_createInstance(Class cls,unsigned long extra) __attribute__((ns_returns_retained));
extern int checkpoint(unsigned stage);
extern int test_mode(void);

int exercise_objects(Class root,Class child) {
    BoltRoot *a=class_createInstance(root,0);
    BoltChild *b=class_createInstance(child,0);
    if(!a || !b) return 140;
    if([a bias:10]!=10 || [b bias:3]!=3 || [a probe:2]!=12) return 141;
    BoltRoot *alias __attribute__((objc_precise_lifetime))=b;
    if(!checkpoint(1)) return 142;
    if(test_mode()!=2) b=0;
    if(!checkpoint(2)) return 143;
    if([b probe:1]!=0 || [alias bias:1]!=4 || [a probe:0]!=10) return 144;
    a=0;
    if(!checkpoint(3)) return 145;
    int result=[alias probe:-1];
    alias=0;
    if(!checkpoint(4)) return 146;
    return result;
}
