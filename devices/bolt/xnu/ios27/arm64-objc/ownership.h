// Called while both objects still have an owner in the nested pools.
// The executable calls back through its own imported helper stubs.
typedef int (*ProbeRegister)(unsigned,void *,void *);
typedef void *(*AllocateInstance)(ClassRecord *,unsigned long);
enum {
#define RR(index,op,reg) op##_##reg=index,
#include "registers.def"
#undef RR
    register_count
};
static ProbeRegister call_register;
static AllocateInstance app_allocator;

void *allocate_from_app(ClassRecord *cls,unsigned long extra) {
    return app_allocator(cls,extra);
}

static int check_ownership(void) {
    for(unsigned op=0;op<register_count;op++) {
        unsigned add=op<release_x8;
        for(unsigned which=0;which<3;which++) {
            // Use a different valid object in x0 even for the nil case.
            void *target=which<2 ? owners[which].object : 0;
            void *decoy=owners[which==0 ? 1 : 0].object;
            unsigned before0=owners[0].refs,before1=owners[1].refs;
            unsigned r=retains,d=releases;
            if(!add && target) objc_retain(target);
            if(!call_register(op,target,decoy) || invalid || freed ||
               owners[0].refs!=before0+(add && which==0) ||
               owners[1].refs!=before1+(add && which==1) ||
               retains!=r+(target!=0) || releases!=d+(!add && target)) return 0;
            if(add && target) objc_release(target);
            if(invalid || freed || owners[0].refs!=before0 || owners[1].refs!=before1 ||
               releases!=d+(target!=0)) return 0;
        }
    }
    STEP("13 register helpers passed on parent child and nil");
    return 1;
}
