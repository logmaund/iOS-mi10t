// XML subset observed in 24A446. Reject unrecognized markup and entities.
#pragma once
#include "reader.h"
typedef struct { const uint8_t *p,*end; } XML;
static int take(XML *x,const char *s) {
    unsigned n=str_length(s);
    if(x->end-x->p<n || !bytes_equal(x->p,(const uint8_t *)s,n)) return 0;
    x->p+=n;
    return 1;
}
static int space(XML *x) {
    for(;;) {
        while(x->p<x->end && (*x->p==' ' || *x->p=='\n' || *x->p=='\t' || *x->p=='\r')) x->p++;
        if(!take(x,"<!--")) return 1;
        while(!take(x,"-->")) {
            if(x->p==x->end) return 0;
            x->p++;
        }
    }
}
static int number(Node *n,const uint8_t *p,const uint8_t *end) {
    int negative=p<end && *p=='-';
    p+=negative;
    uint64_t v=0,scale=1;
    if(p==end || *p<'0' || *p>'9') return 0;
    int point=0;
    while(p<end) {
        unsigned c=*p++;
        if(n->type=='r' && c=='.' && !point && p<end) { point=1; continue; }
        if(c<'0' || c>'9' || v>(INT64_MAX-(c-'0'))/10 || scale>1000000000) return 0;
        v=10*v+(c-'0');
        if(point) scale*=10;
    }
    if(n->type=='r') {
        union { double real; uint64_t bits; } u;
        u.real=(negative?-(double)v:(double)v)/scale;
        n->value=u.bits;
    } else n->value=negative?0-v:v;
    return 1;
}
static int xml_value(Tree *t,XML *x,unsigned depth,int key) {
    if(depth>MAX_DEPTH || !space(x)) return 0;
    Node *n=reserve(t);
    if(!n) return 0;
    const char *end;
    if(key) {
        if(!take(x,"<key>")) return 0;
        n->type='s'; end="</key>";
    } else if(take(x,"<string>")) { n->type='s'; end="</string>"; }
    else if(take(x,"<integer>")) { n->type='i'; end="</integer>"; }
    else if(take(x,"<real>")) { n->type='r'; end="</real>"; }
    else if(take(x,"<true/>")) { n->type='b'; n->value=1; return 1; }
    else if(take(x,"<false/>")) { n->type='b'; return 1; }
    else {
        if(take(x,"<dict/>")) { n->type='m'; return 1; }
        if(take(x,"<array/>")) { n->type='a'; return 1; }
        if(take(x,"<dict>")) { n->type='m'; end="</dict>"; }
        else if(take(x,"<array>")) { n->type='a'; end="</array>"; }
        else return 0;
        for(;;) {
            if(!space(x)) return 0;
            if(take(x,end)) break;
            Node *k=t->nodes+t->used;
            if(n->type=='m' && (!xml_value(t,x,depth+1,1) || !unique_key(n,k))) return 0;
            if(!xml_value(t,x,depth+1,0)) return 0;
            n->value++;
        }
        n->end=t->nodes+t->used;
        return 1;
    }
    const uint8_t *p=x->p;
    while(x->p<x->end && *x->p!='<') {
        if(!*x->p || *x->p=='&' || *x->p>=128) return 0;
        x->p++;
    }
    const uint8_t *stop=x->p;
    if(!take(x,end)) return 0;
    if(n->type!='s') return number(n,p,stop);
    n->bytes=p;
    n->value=stop-p;
    return 1;
}
static int parse_tree(Tree *t,const uint8_t *p,unsigned size) {
    t->used=0;
    if(size>=8 && bytes_equal(p,(const uint8_t *)"bplist00",8)) {
        Binary b;
        return binary_open(&b,p,size) && expand(t,&b,b.root,0);
    }
    XML x={p,p+size};
    if(!space(&x)) return 0;
    take(&x,"<?xml version=\"1.0\" encoding=\"UTF-8\"?>");
    if(!space(&x)) return 0;
    take(&x,"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">");
    return space(&x) && take(&x,"<plist version=\"1.0\">") && xml_value(t,&x,0,0) &&
           space(&x) && take(&x,"</plist>") && space(&x) && x.p==x.end;
}
