#pragma once
typedef struct {
    const char *name,*types;
    uint32_t key,offset,width,access;
} LabIvar;
enum { FieldReadOnly, FieldScalar, FieldStrong };
const LabIvar *lab_find_ivar(uint32_t,const char *);
int lab_valid_ivar(const LabIvar *);
int lab_ivar_test(void);
