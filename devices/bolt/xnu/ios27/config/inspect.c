// One reader for the host check and both XNU guests. Only job data enters
// the reader. The guest also tests a separate project worker at a fixed path.
#include "service.h"
#ifdef HOST
#include <stdio.h>
#include <stdlib.h>
static FILE *input;
static void emit(const char *s,unsigned n) { fwrite(s,1,n,stdout); }
static void fail(unsigned code,unsigned index) {
    fprintf(stderr,"parse error %u at record %u\n",code,index);
    exit(1);
}
static void read_bytes(void *p,unsigned n) {
    if(fread(p,1,n,input)!=n) fail(1,0);
}
#else
#include "../mach/guest.h"
static long fd;
static void emit(const char *s,unsigned n) { log_line(s,n); }
static void fail(unsigned code,unsigned index);
static void read_bytes(void *p,unsigned n) {
    uint8_t *dst=p;
    while(n) {
        long got=syscall6(SYS_read,fd,(long)dst,n,0,0,0);
        if(got<=0 || got>n) finish(80);
        dst+=got;
        n-=got;
    }
}
#endif

static void report(const char *title,uint64_t value) {
    char line[96];
    unsigned n=str_length(title);
    for(unsigned i=0;i<n;i++) line[i]=title[i];
    line[n++]=' ';
    unsigned start=n;
    do { line[n++]='0'+value%10; value/=10; } while(value);
    for(unsigned i=0;i<(n-start)/2;i++) {
        char c=line[start+i]; line[start+i]=line[n-i-1]; line[n-i-1]=c;
    }
    line[n++]='\n';
    emit(line,n);
}
#ifndef HOST
static void fail(unsigned code,unsigned index) {
    report("CONFIG failed record",index);
    finish(code);
}
#endif

#include "scenarios.h"
static Tree tree;
static uint8_t buf[3*1024*1024];
static uint64_t hash;
static void mix(unsigned byte) {
    hash=(hash^(uint8_t)byte)*1099511628211ULL;
}
static void value(char type,uint64_t bits,const uint8_t *bytes) {
    mix(type);
    for(unsigned i=0;i<8;i++) mix(bits>>(8*i));
    if(type=='s' || type=='d') for(unsigned i=0;i<bits;i++) mix(bytes[i]);
}
static void fingerprint(Node *n) {
    if(!n) { mix('-'); return; }
    for(Node *v=n;v<n->end;v++) value(v->type,v->value,v->bytes);
}

typedef struct { unsigned services,args,load,conditional,always,keep_map,events; Results runs[CASES]; } Stats;
static void record(Stats *s,unsigned i) {
    ServiceConfig j;
    if(!service_config(&tree,&j)) fail(41,i);
    evaluate(s->runs,&j,i);
    // Compare both the whole typed tree and the actual fields the service
    // manager would see, including the ProgramArguments fallback.
    fingerprint(j.root); fingerprint(j.label); fingerprint(j.program);
    fingerprint(j.args); fingerprint(j.services); fingerprint(j.load);
    fingerprint(j.disabled); fingerprint(j.keep); fingerprint(j.throttle); fingerprint(j.events);
    if(j.services) s->services+=j.services->value;
    if(j.args) s->args+=j.args->value;
    if(j.load && j.load->value) s->load++;
    if(j.disabled && j.disabled->type=='m') s->conditional++;
    if(j.keep && j.keep->type=='m') s->keep_map++;
    if(j.keep && j.keep->type=='b' && j.keep->value) s->always++;
    if(j.events) s->events++;
}
static void summary(Stats *s) {
    report("CONFIG services",s->services);
    report("CONFIG arguments",s->args);
    report("CONFIG run at load",s->load);
    report("CONFIG conditional disabled",s->conditional);
    report("CONFIG keep true",s->always);
    report("CONFIG keep dictionary",s->keep_map);
    report("CONFIG launch events",s->events);
    report("CONFIG digest",hash);
    policy_summary(s->runs);
}
static unsigned word(void) {
    uint32_t n;
    read_bytes(&n,4);
    return n;
}
static unsigned blob(void) {
    unsigned n=word();
    if(!n || n>sizeof(buf)) fail(42,0);
    read_bytes(buf,n);
    return n;
}
static void catalog(void) {
    Binary b;
    Object table;
    unsigned n=blob();
    if(!binary_open(&b,buf,n) || !launch_table(&b,&table)) fail(43,0);
    Stats s={0};
    hash=14695981039346656037ULL;
    for(unsigned i=0;i<table.count;i++) {
        Object path;
        if(!object(&b,child(&b,table,i),&path) || path.type!='s') fail(44,i);
        value('s',path.count,path.p);
        tree.used=0;
        if(!expand(&tree,&b,child(&b,table,table.count+i),0)) fail(45,i);
        record(&s,i);
    }
    report("CONFIG catalog",table.count);
    summary(&s);
}
static void standalone(void) {
    unsigned count=word(),xml=0;
    Stats s={0};
    hash=14695981039346656037ULL;
    for(unsigned i=0;i<count;i++) {
        unsigned n=blob();
        if(buf[0]=='<') xml++;
        if(!parse_tree(&tree,buf,n)) fail(46,i);
        record(&s,i);
    }
    report("CONFIG standalone",count);
    report("CONFIG XML",xml);
    summary(&s);
}
static void controls(void) {
    unsigned count=word();
    for(unsigned i=0;i<count;i++) {
        ServiceConfig job;
        unsigned n=blob();
        if(parse_tree(&tree,buf,n) && service_config(&tree,&job)) fail(47,i);
    }
    report("CONFIG rejected",count);
    unsigned size=blob();
    ServiceConfig j;
    if(!parse_tree(&tree,buf,size) || !service_config(&tree,&j)) fail(48,0);
    Context c={demo,unknown,CLEAN,0};
    if(decide(&j,contexts)!=DEFER || decide(&j,contexts+1)!=BLOCK ||
       decide(&j,contexts+2)!=BLOCK || decide(&j,&c)!=WAIT) fail(49,0);
    c.demanded=1;
    if(decide(&j,&c)!=DEFER) fail(50,0);
    c.path=demo;
    if(decide(&j,&c)!=START) fail(51,0);
    c.path=no;
    if(decide(&j,&c)!=WAIT) fail(52,0);
    c.phase=CRASHED;
    if(decide(&j,&c)!=START) fail(53,0);
    report("CONFIG project decisions",8);
#ifndef HOST
    registry_test(&j);
#endif
}
#ifdef HOST
int main(int argc,char **argv) {
    if(argc!=2 || !(input=fopen(argv[1],"rb"))) return 1;
    catalog(); standalone(); controls();
    return fgetc(input)!=EOF || ferror(input) || fclose(input);
}
#else
__attribute__((noreturn)) void probe(void) {
    fd=syscall6(SYS_open,(long)"/usr/lib/jobs.dat",0,0,0,0,0);
    if(fd<0) finish(81);
    catalog(); standalone(); controls();
    char extra;
    if(syscall6(SYS_read,fd,(long)&extra,1,0,0,0) || syscall6(SYS_close,fd,0,0,0,0,0)) finish(82);
    finish(0);
}
#endif
