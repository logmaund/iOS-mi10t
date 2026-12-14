#pragma once
#include "objc_runtime.h"

extern uintptr_t objc_debug_taggedpointer_mask,objc_debug_taggedpointer_obfuscator;
extern uint8_t objc_debug_tag60_permutations[8];
void _objc_registerTaggedPointerClass(unsigned,ClassRecord *);
bool lab_tag_register(unsigned,ClassRecord *);
bool lab_is_tagged(const void *);
ClassRecord *lab_tag_class(const void *);
void *lab_encode_tag(unsigned,uintptr_t);
bool lab_decode_tag(const void *,unsigned *,uintptr_t *,intptr_t *);
void run_tagged(void);
