#pragma once
#include "binary.h"
#include "../mach/protocol.h"
enum { SAVE_DISABLED=6300, MAX_STATE=128 };

static inline int read_disabled(const uint8_t *p,unsigned n,Policy *policies) {
    Document d;
    if(!open_binary(&d,p,n)) return 0;
    Object root=object(&d,d.root);
    if(dictionary(&d,root,0)) return 1;
    unsigned a,b;
    if(!dictionary(&d,root,2) || !flag(field(&d,root,SERVICE_NAME),&a) ||
       !flag(field(&d,root,SCALE_NAME),&b)) return 0;
    policies[0].disabled=a;
    policies[1].disabled=b;
    return 1;
}

// Write the two opposite disabled flags as a normal binary plist. Object
// zero is the dictionary, followed by the two labels and two booleans.
static inline unsigned encode_disabled(uint8_t *p,unsigned first_disabled) {
    const char *names[]={SERVICE_NAME,SCALE_NAME};
    unsigned offset[5]={8,0,0,0,0},at=8;
    dict_copy(p,"bplist00",8);
    p[at++]=0xd2;
    for(unsigned i=1;i<=4;i++) p[at++]=i;
    for(unsigned i=0;i<2;i++) {
        unsigned n=chars(names[i]);
        if(n<15 || n>24) return 0;
        offset[i+1]=at;
        p[at++]=0x5f; p[at++]=0x10; p[at++]=n;
        dict_copy(p+at,names[i],n);
        at+=n;
    }
    for(unsigned i=0;i<2;i++) {
        offset[i+3]=at;
        p[at++]=8+(i!=first_disabled);
    }
    unsigned table=at;
    for(unsigned i=0;i<5;i++) p[at++]=offset[i];
    for(unsigned i=0;i<32;i++) p[at+i]=0;
    p[at+6]=p[at+7]=1;
    p[at+15]=5;
    p[at+31]=table;
    return at+32;
}
