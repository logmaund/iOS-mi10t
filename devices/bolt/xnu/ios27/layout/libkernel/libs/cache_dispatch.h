#pragma once
// Keys 2*i and 2*i+1 denote the instance and metaclass tables of class i.
// Cache addresses stay numeric. They are never callable function pointers.
typedef struct {
    const char *selector,*types,*owner,*source;
    uint64_t table;
    uint32_t entry,key;
} LabMethod;
uint32_t lab_table_count(void);
uint32_t lab_table_key(const char *);
uint32_t lab_table_parent(uint32_t);
const char *lab_table_name(uint32_t);
int lab_table_find(uint32_t,const char *,LabMethod *);
#ifdef LAB_TRAIT_LOOKUP
uint64_t lab_method_address(uint32_t,const char *);
const void *lab_cache_header(uint64_t);
#endif
int lab_dispatch_test(void);
