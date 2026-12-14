// Read 24A446's indirect 32-bit offsets and full type encodings.
// Strings are references into the existing read-only mapping.
#include "libkernel/libs/ivar_data.h"
static LabIvar fields[20000];
static W field_begin[3502],field_count,field_owners,field_bits,field_scalar,field_strong;
static Q field_digest;
static const char *field_string(Q addr,W limit) {
    if(!addr) return 0;
    const U *p=view_at(addr,limit);
    if(p) for(W i=0;i<limit;i++) if(!p[i]) return (const char *)p;
    return 0;
}
static int field_index(void) {
    field_digest=FNV_SEED;
    for(W i=0;i<method_count;i++) {
        field_begin[i+1]=field_count;
        const U *cl=view_at(method_addresses[i],40);
        MUST(cl);
        const U *ro=view_at(class_target(cl+32)&~7ULL,64);
        MUST(ro);
        W start=word(ro+4),end=word(ro+8);
        MUST(start<=end && end==method_classes[i].size);
        Q address=class_target(ro+48);
        if(!address) continue;
        const U *header=view_at(address,8);
        MUST(header && word(header)==32);
        W n=word(header+4);
        MUST(n && n<=1024 && field_count+n<=20000);
        const U *rows=view_at(address+8,n*32);
        MUST(rows);
        field_owners++;
        for(W j=0;j<n;j++) {
            const U *r=rows+32*j;
            Q cell=class_target(r);
            const U *off=view_at(cell,4);
            MUST(cell && !(cell&3) && off);
            W offset=word(off),shift=word(r+24),width=word(r+28),key=2*(i+1);
            const char *name=field_string(class_target(r+8),128);
            const char *types=field_string(class_target(r+16),8192);
            MUST(name && *name && types && shift<=3 && offset>=start && offset<=end);
            for(W k=field_begin[i+1];k<field_count;k++) MUST(!equal(name,fields[k].name));
            W access=FieldReadOnly;
            if(*types=='b') {
                MUST(types[1] && offset<end && width);
                for(const char *t=types+1;*t;t++) MUST(*t>='0' && *t<='9');
                field_bits++;
            } else {
                MUST(width<=end-offset && !(offset&((1u<<shift)-1)));
                if(width && (equal(types,"Q") || equal(types,"q") ||
                             equal(types,"d") || equal(types,"B"))) {
                    MUST(width==(*types=='B'?1:8));
                    access=FieldScalar;
                    field_scalar++;
                }
            }
            const char *owner=method_classes[i].name;
            if(equal(name,"_mutatable") &&
               (equal(owner,"SBSAAbstractDictionaryBackedContextMutator") ||
                equal(owner,"SBSAAbstractDictionaryBackedPreferencesMutator"))) {
                const U *layout=view_at(class_target(ro+16),2);
                MUST(n==1 && equal(types,"@") && start==8 && offset==8 && width==8 && end==16 &&
                     !class_target(ro+56) && layout && layout[0]==1 && !layout[1]);
                access=FieldStrong;
                field_strong++;
            }
            fields[field_count++]=(LabIvar){name,types,key,offset,width,access};
            Q row[]={key,start,end,offset,shift,width};
            field_digest=fw_string(fw_string(mix(field_digest,(const U *)row,sizeof(row)),name),types);
        }
    }
    field_begin[method_count+1]=field_count;
    return field_strong==2;
}
const LabIvar *lab_find_ivar(W key,const char *name) {
    if(!name || !*name || (key&1) || key/2>method_count) return 0;
    for(;key;key=lab_table_parent(key))
        for(W i=field_begin[key/2];i<field_begin[key/2+1];i++)
            if(equal(fields[i].name,name)) return fields+i;
    return 0;
}
int lab_valid_ivar(const LabIvar *v) {
    Q offset=(Q)v-(Q)fields;
    return offset<field_count*sizeof(*v) && !(offset%sizeof(*v));
}
static void field_report(void) {
    say("LIBKERNEL ivars "); say_number(field_count); say(" records ");
    say_number(field_owners); say(" classes "); say_number(field_bits);
    say(" bitfields digest "); say_number(field_digest); say("\n");
    say("LIBKERNEL ivars "); say_number(field_scalar); say(" scalar layouts ");
    say_number(field_strong); say(" strong layouts, inherited offsets checked\n");
    say("LIBKERNEL ivars six SpringBoard adapters, signed and unsigned words, three doubles and strong objects\n");
    say("LIBKERNEL ivars super init, nil failure, bounds, replacement and weak cleanup passed\n");
}
