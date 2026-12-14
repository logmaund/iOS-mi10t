#pragma once
#include "policy.h"

static enum Truth yes(const Node *k) { (void)k; return YES; }
static enum Truth no(const Node *k) { (void)k; return NO; }
static enum Truth unknown(const Node *k) { (void)k; return UNKNOWN; }
static enum Truth demo(const Node *k) {
    if(equals(k,"Demo/Active") || equals(k,"/demo/ready")) return YES;
    if(equals(k,"Demo/Paused")) return NO;
    return UNKNOWN;
}
static const Context contexts[]={
    {unknown,unknown,COLD,0},{no,unknown,COLD,0},{yes,unknown,COLD,0},
    {unknown,unknown,CLEAN,1},{unknown,unknown,FAILED,1},{unknown,unknown,CRASHED,1}
};
static const char *titles[]={"cold","flags off","flags on","clean","failed","crashed"};
#define CASES (sizeof(contexts)/sizeof(*contexts))
typedef struct { unsigned counts[DECISIONS]; uint64_t digest; } Results;

static void evaluate(Results *runs,ServiceConfig *job,unsigned index) {
    for(unsigned i=0;i<CASES;i++) {
        Results *s=runs+i;
        enum Decision d=decide(job,contexts+i);
        if(!index) s->digest=14695981039346656037ULL;
        s->digest=(s->digest^d)*1099511628211ULL;
        s->counts[d]++;
    }
}
static void policy_summary(Results *runs) {
    for(unsigned i=0;i<CASES;i++) {
        char line[72]="CONFIG policy ";
        unsigned n=str_length(line);
        for(const char *p=titles[i];*p;p++) line[n++]=*p;
        for(unsigned j=0;j<DECISIONS;j++) {
            unsigned count=runs[i].counts[j],start=++n;
            line[n-1]=' ';
            do { line[n++]='0'+count%10; count/=10; } while(count);
            for(unsigned k=0;k<(n-start)/2;k++) {
                char c=line[start+k]; line[start+k]=line[n-k-1]; line[n-k-1]=c;
            }
        }
        line[n]=0;
        report(line,runs[i].digest);
    }
}
#ifndef HOST
#include "registration.h"
#endif
