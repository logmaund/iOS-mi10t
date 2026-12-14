// Project policy model. The caller supplies facts. Never inspect the host's
// feature flags or filesystem to answer a question about a guest job.
#pragma once
#include "service.h"

enum Truth { NO, YES, UNKNOWN };
enum Phase { COLD, CLEAN, FAILED, CRASHED };
enum Decision { BLOCK, DEFER, WAIT, START, DECISIONS };
typedef enum Truth (*Fact)(const Node *key);
typedef struct { Fact flag,path; enum Phase phase; int demanded; } Context;

static enum Truth conditional(Node *v,const Context *c) {
    while(v && v->type=='m') {
        Node *on=field(v,"#IfFeatureFlagEnabled"),*off=field(v,"#IfFeatureFlagDisabled");
        Node *yes=field(v,"#Then"),*no=field(v,"#Else");
        if(!!on==!!off || !text_node(on?on:off) || !yes || v->value!=2u+!!no) return UNKNOWN;
        enum Truth state=c->flag(on?on:off);
        if(state==UNKNOWN) return UNKNOWN;
        v=(state==YES)==!!on?yes:no;
    }
    if(!v) return NO;
    return v->type=='b'?(v->value?YES:NO):UNKNOWN;
}

static enum Truth keep_alive(Node *v,const Context *c) {
    if(!v || v->type!='m' || field(v,"#Then")) return conditional(v,c);
    Node *gate=field(v,"AfterInitialDemand");
    if(gate && gate->type!='b') return UNKNOWN;
    if(gate && gate->value && !c->demanded) return NO;
    int match=0,unresolved=0;
    for(Node *k=v+1;k<v->end;k=(k+1)->end) {
        Node *x=k+1;
        if(x==gate) continue;
        if(equals(k,"PathState") && x->type=='m') {
            for(Node *path=x+1;path<x->end;path=(path+1)->end) {
                if(!text_node(path) || (path+1)->type!='b') return UNKNOWN;
                enum Truth fact=c->path(path);
                if(fact==UNKNOWN) unresolved=1;
                else if((path+1)->value==(unsigned)fact) match=1;
            }
        } else if(x->type=='b' && (equals(k,"SuccessfulExit") || equals(k,"Crashed"))) {
            enum Phase target=equals(k,"SuccessfulExit")?CLEAN:CRASHED;
            if(c->phase!=COLD && x->value==(unsigned)(c->phase==target)) match=1;
        } else return UNKNOWN;
    }
    return match?YES:unresolved?UNKNOWN:NO;
}

static enum Decision decide(const ServiceConfig *j,const Context *c) {
    enum Truth disabled=conditional(j->disabled,c);
    if(disabled==YES) return BLOCK;
    if(disabled==UNKNOWN) return DEFER;
    for(Node *k=j->root+1;k<j->root->end;k=(k+1)->end) {
        unsigned at=k->value && k->bytes[0]=='_';
        if(k->value>=at+9 && bytes_equal(k->bytes+at,(const uint8_t *)"LimitLoad",9))
            return DEFER;
    }
    if(c->phase==COLD && j->load && j->load->value) return START;
    enum Truth keep=keep_alive(j->keep,c);
    return keep==YES?START:keep==UNKNOWN?DEFER:WAIT;
}
