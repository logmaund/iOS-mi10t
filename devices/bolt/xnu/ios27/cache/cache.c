// Guest-only probe. Use the existing private, read-only mapping code with
// the cache volume mounted directly as the only extra virtio disk.
#ifndef PAIRED_LAYOUT
#include "../mach/guest.h"
#endif
#include "launch.h"
#define CACHE_ROOT "/mnt/"
#include "../userspace/resolver.c"

void say(const char *s) {
    unsigned n=0;
    while(s[n]) n++;
    if(n) log_line(s,n);
}
void say_number(uint64_t n) {
    char buf[21];
    unsigned i=sizeof(buf);
    do { buf[--i]='0'+n%10; n/=10; } while(n);
    log_line(buf+i,sizeof(buf)-i);
}

enum { IMAGES=4684, BUCKETS=16384 };
typedef struct { const char *name; const U *header; Q base; W length,queued; } Image;
static Image images[IMAGES];
static W buckets[BUCKETS],queue[IMAGES],queued;
static W name_key(const char *s) {
    W hash=2166136261u;
    while(*s) hash=(hash^(U)*s++)*16777619u;
    return hash%BUCKETS;
}
static W slot(const char *s) {
    W i=name_key(s);
    while(buckets[i] && !equal(images[buckets[i]-1].name,s)) i=(i+1)%BUCKETS;
    return i;
}
static int headers(void) {
    const U *table=index_data+word(index_data+448);
    Q h=FNV_SEED,total=0;
    for(W i=0;i<IMAGES;i++) {
        Image *image=images+i;
        const U *entry=table+32*i;
        image->name=str_at(index_data,sizeof(index_data),word(entry+24));
        MUST(image->name);
        W pos=slot(image->name);
        MUST(!buckets[pos]);
        buckets[pos]=i+1;
        image->base=wide(entry);
        const U *p=view_at(image->base,32);
        MUST(p && word(p)==0xfeedfacf && word(p+4)==0x100000c && (word(p+8)&0xffffff)==2);
        MUST((word(p+12)==6 || word(p+12)==7) && word(p+20)<=1024*1024);
        image->length=32+word(p+20);
        image->header=view_at(image->base,image->length);
        MUST(image->header);
        total+=image->length;
        for(const char *s=image->name;*s;s++) h=(h^(U)*s)*1099511628211ULL;
        h*=1099511628211ULL;
        h=mix(h,image->header,image->length);
    }
    say("DSC images 4684 header bytes "); say_number(total);
    say(" digest "); say_number(h); say("\n");
    return 1;
}

static W missing,edges;
static int enqueue(const char *name,int weak) {
    W id=buckets[slot(name)];
    if(!id) {
        MUST(weak);
        missing++;
        return 1;
    }
    if(!images[id-1].queued) {
        MUST(queued<IMAGES);
        queue[queued++]=id-1;
        images[id-1].queued=1;
    }
    return 1;
}

// Inspect the export trie in-place. Only accept a direct definition for
// the launcher's one import. Never compute or call a runtime entry address.
static int framework(const Image *image,Q vm,Q file,Q span,W off,W n,W deps) {
    MUST(vm && off>=file && n && n<=span && off-file<=span-n);
    MUST(vm+(off-file)>=vm);
    libs[1].exports=view_at(vm+(off-file),n);
    MUST(libs[1].exports);
    libs[1].size=n;
    used=2;
    struct route path;
    MUST(provider(1,entry_name,0,&path)==1 && !failure && !path.steps[0]);
    say("DSC SpringBoard dependencies "); say_number(deps);
    say(" export "); say(entry_name); say(" trie digest ");
    say_number(mix(FNV_SEED,libs[1].exports,n)); say("\n");
    return equal(image->name,roots[0]);
}

static int graph(void) {
    for(W i=0;i<sizeof(roots)/sizeof(*roots);i++) MUST(enqueue(roots[i],0));
    hash=FNV_SEED;
    for(W next=0;next<queued;next++) {
        const Image *image=images+queue[next];
        record(image->name);
        const U *h=image->header;
        W at=32,deps=0,off=0,n=0;
        Q vm=0,file=0,span=0;
        for(W i=0;i<word(h+16);i++) {
            MUST(at<=image->length-8);
            const U *p=h+at;
            W cmd=word(p),len=word(p+4);
            MUST(len>=8 && !(len%8) && len<=image->length-at);
            if(cmd==12 || cmd==0x80000018 || cmd==0x8000001f || cmd==0x80000023) {
                MUST(len>=24);
                const char *s=str_at(p,len,word(p+8));
                MUST(s && enqueue(s,cmd==0x80000018));
                edges++; deps++;
            } else if(cmd==25 && len>=72 && dsc_same(p+8,(const U *)"__LINKEDIT",11)) {
                vm=wide(p+24); file=wide(p+40); span=wide(p+48);
            } else if(cmd==0x80000033) {
                MUST(len==16);
                off=word(p+8); n=word(p+12);
            }
            at+=len;
        }
        MUST(at==image->length);
        if(!next) MUST(framework(image,vm,file,span,off,n,deps));
    }
    say("DSC reachable "); say_number(queued); say(" edges "); say_number(edges);
    say(" absent weak "); say_number(missing); say(" order "); say_number(hash); say("\n");
    return 1;
}
#ifndef PAIRED_LAYOUT
__attribute__((noreturn)) void probe(void) {
    if(syscall6(167,(long)"apfs",(long)"/mnt",1,(long)"/dev/rvblk0",0,0)) finish(30);
    say("DSC mounted 24A446 read only\n");
    int ok=index_cache() && map_cache() && headers() && graph();
    unmap_cache();
    if(!ok || failure) {
        say("DSC failed "); say_number(failure); say("\n");
        finish(31);
    }
    say("DSC end\n");
    finish(0);
}
#endif
