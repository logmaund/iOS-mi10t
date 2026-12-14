// Schema-specific reader for the project XML launch plists. Parse complete
// files into temporary records before starting any of the guest programs.
#pragma once
#include <stdint.h>

typedef struct {
    char label[48],program[32],service[24];
    unsigned at_load,keep_alive,disabled;
} Job;
typedef struct { const char *p,*end; } XML;

static int identical(const char *a,const char *b) {
    while(*a && *a==*b) { a++; b++; }
    return *a==*b;
}
static void spaces(XML *x) {
    while(x->p<x->end && (*x->p==' ' || *x->p=='\t' || *x->p=='\r' || *x->p=='\n')) x->p++;
}
static int take(XML *x,const char *literal) {
    spaces(x);
    const char *at=x->p;
    while(*literal) if(at==x->end || *at++!=*literal++) return 0;
    x->p=at;
    return 1;
}

// Only the ASCII identifiers and absolute paths used by our fixtures.
static int atom(XML *x,int key,char *out,unsigned cap) {
    if(!take(x,key?"<key>":"<string>")) return 0;
    unsigned n=0;
    while(x->p<x->end && *x->p!='<') {
        char c=*x->p++;
        if(n+1>=cap || !((c>='a' && c<='z') || (c>='A' && c<='Z') ||
           (c>='0' && c<='9') || c=='.' || c=='-' || c=='_' || c=='/')) return 0;
        out[n++]=c;
    }
    out[n]=0;
    return n && take(x,key?"</key>":"</string>");
}
static int boolean(XML *x,unsigned *b) {
    if(take(x,"<true/>")) *b=1;
    else if(take(x,"<false/>")) *b=0;
    else return 0;
    return 1;
}
static int parse_job(const char *bytes,unsigned size,Job *j) {
    XML x={bytes,bytes+size};
    take(&x,"<?xml version=\"1.0\" encoding=\"UTF-8\"?>");
    take(&x,"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">");
    if(!take(&x,"<plist version=\"1.0\">") || !take(&x,"<dict>")) return 0;
    j->at_load=j->keep_alive=j->disabled=0;
    unsigned seen=0;
    while(!take(&x,"</dict>")) {
        char key[32];
        unsigned field;
        if(!atom(&x,1,key,sizeof(key))) return 0;
        if(identical(key,"Label")) {
            field=1;
            if(!atom(&x,0,j->label,sizeof(j->label))) return 0;
        } else if(identical(key,"ProgramArguments")) {
            field=2;
            if(!take(&x,"<array>") || !atom(&x,0,j->program,sizeof(j->program)) ||
               !take(&x,"</array>")) return 0;
        } else if(identical(key,"MachServices")) {
            field=4;
            if(!take(&x,"<dict>") || !atom(&x,1,j->service,sizeof(j->service)) ||
               !take(&x,"<true/>") || !take(&x,"</dict>")) return 0;
        } else if(identical(key,"RunAtLoad")) {
            field=8;
            if(!boolean(&x,&j->at_load)) return 0;
        } else if(identical(key,"KeepAlive")) {
            field=16;
            if(!boolean(&x,&j->keep_alive)) return 0;
        } else if(identical(key,"Disabled")) {
            field=32;
            if(!boolean(&x,&j->disabled)) return 0;
        } else return 0;
        if(seen&field) return 0;
        seen|=field;
    }
    if((seen&7)!=7 || !take(&x,"</plist>")) return 0;
    spaces(&x);
    return x.p==x.end && (identical(j->program,"/bin/worker") || identical(j->program,"/bin/scale"));
}
static int distinct(const Job *a,const Job *b) {
    return !identical(a->label,b->label) && !identical(a->service,b->service);
}
