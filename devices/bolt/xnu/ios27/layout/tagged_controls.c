// Isolate the project's test ABI from the host Objective-C runtime.
#include <stdio.h>
#define APPLE_MAINQUEUE 1
#define objc_debug_tag60_permutations test_permutation
#define objc_debug_taggedpointer_obfuscator test_obfuscator
#define objc_debug_taggedpointer_mask test_mask
#define _objc_registerTaggedPointerClass test_register
#define class_isMetaClass test_is_meta
#include "libkernel/libs/tagged.c"

static ClassRecord placeholder;
bool lab_class_record(const void *p) { return p==&placeholder; }
bool class_isMetaClass(ClassRecord *cls) { return false; }

int main(void) {
    uint64_t row[4];
    unsigned count=0;
    while(fread(row,sizeof(row),1,stdin)==1) {
        unsigned tag;
        uintptr_t value;
        intptr_t signed_value;
        void *bits=lab_encode_tag(row[0],row[1]);
        if((uintptr_t)bits!=row[2] || !lab_decode_tag(bits,&tag,&value,&signed_value) ||
           tag!=row[0] || value!=row[1] || (uint64_t)signed_value!=row[3]) return 1;
        _objc_registerTaggedPointerClass(tag,&placeholder);
        if(lab_tag_class(bits)!=&placeholder) return 2;
        count++;
    }
    return ferror(stdin) || count!=263*37;
}
