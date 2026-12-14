#pragma once
// Pointers to the cache are data only. Body indices select private linked text.
typedef struct {
    const char *name,*attributes;
    const LabIvar *field;
    LabMethod get,set;
    uint32_t first;
} LabProperty;
extern const uint32_t property_bodies[],property_end[];
extern LabProperty properties[1024];
extern uint32_t property_count;
int lab_property_eligible(uint32_t);
int lab_property_test(void);
