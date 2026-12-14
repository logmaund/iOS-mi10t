// ARM64 split layout, with repeatable project parameters shared by both
// profiles. These constants belong to this interpreter only.
#include "tagged.h"
uintptr_t objc_debug_taggedpointer_mask=1ULL<<63;
uintptr_t objc_debug_taggedpointer_obfuscator=0x25b354cc3717fa80ULL;
uint8_t objc_debug_tag60_permutations[8]={4,6,0,3,1,2,5,7};
static ClassRecord *classes[264];

bool lab_is_tagged(const void *p) {
    return ((uintptr_t)p & objc_debug_taggedpointer_mask)!=0;
}
bool lab_tag_register(unsigned tag,ClassRecord *cls) {
    if(tag==7 || tag>=264 || !cls || !lab_class_record(cls) || class_isMetaClass(cls))
        return false;
    ClassRecord *prior=NULL;
    return __atomic_compare_exchange_n(&classes[tag],&prior,cls,false,__ATOMIC_RELEASE,
                                       __ATOMIC_RELAXED) || prior==cls;
}
void _objc_registerTaggedPointerClass(unsigned tag,ClassRecord *cls) {
    if(!lab_tag_register(tag,cls)) __builtin_trap();
}
static uintptr_t transform(uintptr_t bits) {
    // The top half of the extended slot range has a stable representation.
    if((bits&((1ULL<<62)|7))==((1ULL<<62)|7)) return bits;
    return bits^objc_debug_taggedpointer_obfuscator;
}
void *lab_encode_tag(unsigned tag,uintptr_t payload) {
    if(tag==7 || tag>=264 || payload>>(tag<7?60:52)) return NULL;
    uintptr_t bits=objc_debug_taggedpointer_mask|(payload<<3);
    if(tag<7) bits|=objc_debug_tag60_permutations[tag];
    else bits|=((uintptr_t)(tag-8)<<55)|7;
    return (void *)transform(bits);
}
bool lab_decode_tag(const void *p,unsigned *tag,uintptr_t *value,intptr_t *signed_value) {
    if(!lab_is_tagged(p)) return false;
    uintptr_t bits=transform((uintptr_t)p);
    unsigned slot=bits&7,width;
    if(slot==7) {
        *tag=8+((bits>>55)&255);
        width=52;
    } else {
        unsigned i=0;
        while(i<7 && objc_debug_tag60_permutations[i]!=slot) i++;
        if(i==7) return false;
        *tag=i;
        width=60;
    }
    uintptr_t sign=1ULL<<(width-1);
    *value=(bits>>3)&(2*sign-1);
    *signed_value=(intptr_t)(*value^sign)-(intptr_t)sign;
    return true;
}
ClassRecord *lab_tag_class(const void *p) {
    unsigned tag;
    uintptr_t value;
    intptr_t signed_value;
    if(!lab_decode_tag(p,&tag,&value,&signed_value)) return NULL;
    return __atomic_load_n(&classes[tag],__ATOMIC_ACQUIRE);
}
