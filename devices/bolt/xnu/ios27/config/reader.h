// Bounded, read-only views of a single job. A view expires when the tree
// is reused or its input bytes are released. No fields authorize execution.
#pragma once
#include <stdint.h>

enum { MAX_NODES=2048, MAX_DEPTH=32 };
typedef struct Node {
    struct Node *end;              // next sibling in preorder
    const uint8_t *bytes;          // borrowed ASCII string or data
    uint64_t value;                // scalar bits, byte length or element count
    char type;                     // s b i r d a m (string bool int real data array map)
} Node;
typedef struct { Node nodes[MAX_NODES]; unsigned used; } Tree;

static int bytes_equal(const uint8_t *a,const uint8_t *b,unsigned n) {
    for(unsigned i=0;i<n;i++) if(a[i]!=b[i]) return 0;
    return 1;
}
static unsigned str_length(const char *s) {
    unsigned n=0;
    while(s[n]) n++;
    return n;
}
static int equals(const Node *n,const char *s) {
    return n && n->type=='s' && n->value==str_length(s) &&
           bytes_equal(n->bytes,(const uint8_t *)s,n->value);
}
static Node *field(Node *dict,const char *key) {
    if(dict && dict->type=='m')
        for(Node *k=dict+1;k<dict->end;k=(k+1)->end)
            if(equals(k,key)) return k+1;
    return 0;
}
static Node *reserve(Tree *t) {
    if(t->used==MAX_NODES) return 0;
    Node *n=&t->nodes[t->used++];
    n->end=n+1;
    n->bytes=0;
    n->value=0;
    return n;
}
static int unique_key(Node *dict,Node *key) {
    if(key->type!='s') return 0;
    for(Node *k=dict+1;k<key;k=(k+1)->end)
        if(k->value==key->value && bytes_equal(k->bytes,key->bytes,k->value)) return 0;
    return 1;
}

// Only expand the selected jobs. Other catalog sections can be large and
// never need to become nodes. Widths and extended counts are big-endian.
typedef struct {
    const uint8_t *bytes,*offsets;
    unsigned count,root,ow,rw;
} Binary;
typedef struct { const uint8_t *p; unsigned count; char type; } Object;
static uint64_t be(const uint8_t *p,unsigned width) {
    uint64_t v=0;
    for(unsigned i=0;i<width;i++) v=v*256+p[i];
    return v;
}
static int width(unsigned n) { return n==1 || n==2 || n==4 || n==8; }
static int binary_open(Binary *b,const uint8_t *p,unsigned size) {
    if(size<42 || !bytes_equal(p,(const uint8_t *)"bplist00",8)) return 0;
    const uint8_t *tail=p+size-32;
    b->ow=tail[6]; b->rw=tail[7];
    uint64_t count=be(tail+8,8),root=be(tail+16,8),at=be(tail+24,8);
    if(!width(b->ow) || !width(b->rw) || !count || count>1000000 || root>=count ||
       at<9 || at>size-32 || count*b->ow!=size-32-at) return 0;
    b->count=count; b->root=root; b->bytes=p; b->offsets=p+at;
    uint64_t prev=0;
    for(unsigned i=0;i<count;i++) {
        uint64_t pos=be(b->offsets+i*b->ow,b->ow);
        if(pos>=at || (i?pos<=prev:pos!=8)) return 0;
        prev=pos;
    }
    return 1;
}
static int object(const Binary *b,uint64_t ref,Object *o) {
    if(ref>=b->count) return 0;
    const uint8_t *slot=b->offsets+ref*b->ow;
    const uint8_t *p=b->bytes+be(slot,b->ow);
    const uint8_t *end=ref+1==b->count?b->offsets:b->bytes+be(slot+b->ow,b->ow);
    unsigned tag=*p++,kind=tag>>4;
    uint64_t n=tag&15,unit=1;
    if(tag==8 || tag==9) {
        o->type='b'; o->count=tag-8; o->p=0;
        return p==end;
    }
    if((kind==1 && n<=3) || tag==0x23) {
        o->type=kind==1?'i':'r'; n=1u<<n;
    } else {
        switch(kind) {
        case 4: o->type='d'; break;
        case 5: o->type='s'; break;
        case 10: o->type='a'; unit=b->rw; break;
        case 13: o->type='m'; unit=2*b->rw; break;
        default: return 0;
        }
        if(n==15) {
            if(p==end || *p<0x10 || *p>0x13) return 0;
            unsigned w=1u<<(*p++&15);
            if(end-p<w) return 0;
            n=be(p,w); p+=w;
        }
    }
    if(n>0xffffffffu || n*unit!=(uint64_t)(end-p)) return 0;
    o->count=n; o->p=p;
    return 1;
}
static uint64_t child(const Binary *b,Object o,unsigned i) {
    return be(o.p+i*b->rw,b->rw);
}
static int expand(Tree *t,const Binary *b,uint64_t ref,unsigned depth) {
    Object o;
    if(depth>MAX_DEPTH || !object(b,ref,&o)) return 0;
    Node *n=reserve(t);
    if(!n) return 0;
    n->type=o.type;
    n->value=o.count;
    if(o.type=='s' || o.type=='d') n->bytes=o.p;
    if(o.type=='i' || o.type=='r') n->value=be(o.p,o.count);
    if(o.type=='a' || o.type=='m') {
        unsigned values=o.type=='m'?o.count:0;
        for(unsigned i=0;i<o.count;i++) {
            Node *key=t->nodes+t->used;
            if(values && (!expand(t,b,child(b,o,i),depth+1) || !unique_key(n,key))) return 0;
            if(!expand(t,b,child(b,o,values+i),depth+1)) return 0;
        }
        n->end=t->nodes+t->used;
    }
    return 1;
}
static int launch_table(const Binary *b,Object *table) {
    Object root;
    if(!object(b,b->root,&root) || root.type!='m') return 0;
    unsigned found=0;
    for(unsigned i=0;i<root.count;i++) {
        Object k;
        if(!object(b,child(b,root,i),&k) || k.type!='s') return 0;
        if(k.count==13 && bytes_equal(k.p,(const uint8_t *)"LaunchDaemons",13)) {
            if(++found>1 || !object(b,child(b,root,root.count+i),table) || table->type!='m')
                return 0;
        }
    }
    return found==1;
}
