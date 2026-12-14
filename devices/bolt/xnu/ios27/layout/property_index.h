// Resolve properties from direct instance lists in the guest. Match both
// the winning method and its entire body before publishing a binding.
#include "libkernel/libs/property_data.h"
LabProperty properties[1024];
W property_count;
static W declarations,grouped,body_count,custom_names,fp_count;
static Q body_digest;

static int identchar(char c,int first) {
    return (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_' ||
           (!first && c>='0' && c<='9');
}
static int identifier(const char **src,char *dst) {
    W n=0;
    while(identchar(**src,!n)) {
        if(n>=123) return 0;
        dst[n++]=*(*src)++;
    }
    dst[n]=0;
    return n!=0;
}
static int parse_property(const char *name,const char *a,char *get,char *set,const char **field) {
    const char *p=name;
    if(!identifier(&p,get) || *p || *a++!='T') return 0;
    char t=*a++;
    if(t!='q' && t!='Q' && t!='d' && t!='B') return 0;
    if(*a++!=',') return 0;
    int ro=(*a=='R');
    if(ro && *++a!=',') return 0;
    if(ro) a++;
    if(*a++!='N' || *a++!=',') return 0;
    if(*a=='G') {
        a++;
        if(!identifier(&a,get) || *a++!=',') return 0;
    }
    if(ro) set[0]=0;
    else if(*a=='S') {
        a++;
        if(!identifier(&a,set) || *a++!=':' || *a++!=',') return 0;
        char *s=set;
        while(*s) s++;
        *s++=':'; *s=0;
    } else {
        set[0]='s'; set[1]='e'; set[2]='t';
        char *s=set+3;
        for(p=name;*p;p++) *s++=*p;
        if(set[3]>='a' && set[3]<='z') set[3]-=32;
        *s++=':'; *s=0;
    }
    if(*a++!='V') return 0;
    *field=a;
    return identifier(&a,(char[128]){0}) && !*a;
}

static int scalar_body(const LabIvar *v,const char *sel,int store,LabMethod *m,Q *va,W *op) {
    DispatchSlot *s=dispatch_slot(v->key,sel);
    if(!s || s->eligible!=1 || !lab_table_find(v->key,sel,m) ||
       m->key!=v->key || !equal(m->source,roots[0])) return 0;
    char t=*v->types;
    char abi[]="v24@0:8Q16",get[]="Q16@0:8";
    abi[7]=get[0]=t;
    if(t=='B') abi[2]='0';
    if(!equal(m->types,store?abi:get)) return 0;
    Q cell=m->table+16+12*m->entry;
    *va=cell+(int32_t)word(dispatch_row(s->ref)+8);
    const U *code=view_at(*va,8);
    if(!code || (*va&3) || word(code+4)!=0xd65f03c0) return 0;
    *op=word(code);
    // Only load/store unsigned immediate relative to x0, followed by ret.
    W base=t=='B'?(store?0x39000002:0x39400000):
           t=='d'?(store?0xfd000000:0xfd400000):(store?0xf9000002:0xf9400000);
    W offset=((*op>>10)&4095)*(t=='B'?1:8);
    return (*op&~(4095U<<10))==base && offset==v->offset && offset>=8;
}
static int property_index(void) {
    body_digest=FNV_SEED;
    Q bytes=(Q)property_end-(Q)property_bodies;
    MUST(bytes && !(bytes%8) && bytes<=sizeof(properties)/sizeof(properties[0])*16);
    for(W i=0;i<method_count;i++) {
        W k=2*(i+1);
        if(!lab_springboard_class(k)) continue;
        const U *obj=view_at(method_addresses[i],40);
        MUST(obj);
        const U *ro=view_at(class_target(obj+32)&~7ULL,72);
        MUST(ro);
        Q address=class_target(ro+64);
        if(!address) continue;
        if(address&1) { grouped++; continue; }
        const U *h=view_at(address,8);
        MUST(h && word(h)==16 && word(h+4) && word(h+4)<=4096);
        W n=word(h+4);
        const U *rows=view_at(address+8,16*n);
        MUST(rows);
        declarations+=n;
        if(!lab_property_eligible(k)) continue;
        for(W j=0;j<n;j++) {
            const U *r=rows+j*16;
            const char *name=field_string(class_target(r),2048);
            const char *a=field_string(class_target(r+8),2048),*field;
            MUST(name && *name && a && *a);
            char get[128],set[128];
            if(!parse_property(name,a,get,set,&field)) continue;
            const LabIvar *v=lab_find_ivar(k,field);
            if(!v || v->key!=k || v->access!=FieldScalar || v->types[0]!=a[1]) continue;
            W matches=0;
            for(W z=0;z<n;z++) {
                const char *other=field_string(class_target(rows+16*z),2048);
                MUST(other);
                matches+=equal(name,other);
            }
            if(matches!=1) continue;
            LabProperty p={.name=name,.attributes=a,.field=v,.first=body_count};
            Q va[2]; W op[2];
            if(!scalar_body(v,get,0,&p.get,va,op) ||
               (*set && !scalar_body(v,set,1,&p.set,va+1,op+1))) continue;
            for(W b=0;b<1+!!*set;b++) {
                MUST(body_count<bytes/8 && property_bodies[2*body_count]==op[b] &&
                     property_bodies[2*body_count+1]==0xd65f03c0);
                Q row[]={k,j,va[b],op[b]};
                body_digest=mix(body_digest,(const U *)row,sizeof(row));
                body_count++;
            }
            int custom=!equal(name,get);
            for(const char *t=a;*t;t++) if(*t==',' && t[1]=='S') custom=1;
            custom_names+=custom;
            fp_count+=a[1]=='d';
            MUST(property_count<1024);
            properties[property_count++]=p;
        }
    }
    return body_count==bytes/8;
}
static void property_report(void) {
    say("LIBKERNEL properties "); say_number(declarations); say(" direct declarations, ");
    say_number(grouped); say(" grouped lists skipped\n");
    say("LIBKERNEL properties "); say_number(property_count); say(" getters ");
    say_number(body_count-property_count); say(" setters digest "); say_number(body_digest); say("\n");
    say("LIBKERNEL properties "); say_number(custom_names); say(" custom selectors ");
    say_number(fp_count); say(" doubles, compiled dot syntax and inheritance\n");
    say("LIBKERNEL properties every body matched, neighboring bytes intact, unsupported sends rejected\n");
}
