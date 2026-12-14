// Read-only 24A446 metadata resolver, shared by the Mac test and the static XNU test init.
// No executable mappings, fixup writes, pointer signing, or calls into any Apple image.
#ifdef LOCAL_AUDIT
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#define SYSTEM ""
#define CACHE_ROOT ""
static void say(const char *s) { fputs(s,stdout); }
static void say_number(uint64_t x) { printf("%llu",(unsigned long long)x); }
#else
#include "init.h"
#define SYSTEM "/mnt/"
#ifndef CACHE_ROOT
#define CACHE_ROOT "/cache/"
#endif
#endif
#define CACHE CACHE_ROOT "System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64e"
typedef uint8_t U;
typedef uint32_t W;
typedef uint64_t Q;
#define MUST(test) do { if(!(test)) { if(!failure) failure=__LINE__; return 0; } } while(0)
static int failure;
static W word(const U *p) {
    return (W)p[0] | (W)p[1]<<8 | (W)p[2]<<16 | (W)p[3]<<24;
}
static Q wide(const U *p) { return word(p) | (Q)word(p+4)<<32; }
static int dsc_same(const U *p,const U *q,W n) {
    for(W i=0;i<n;i++) if(p[i]!=q[i]) return 0;
    return 1;
}
static int equal(const char *p,const char *q) {
    while(*p && *p==*q) { p++; q++; }
    return *p==*q;
}
static const char *str_at(const U *p,W n,W off) {
    for(W i=off;i<n && i-off<4096;i++) if(!p[i]) return (const char *)p+off;
    return 0;
}
static int fetch(const char *path,Q pos,U *buf,W n) {
    MUST(pos<((Q)1<<32) && n>0);
#ifdef LOCAL_AUDIT
    int fd=open(path,O_RDONLY);
    MUST(fd>=0);
    long count=pread(fd,buf,n,(off_t)pos);
    close(fd);
    MUST(count==n);
#else
    long fd=syscall6(SYS_open,(long)path,0,0,0,0,0);
    MUST(fd>=0);
    W done=0;
    if(!pos || syscall6(199,fd,pos,0,0,0,0)==(long)pos) {
        while(done<n) {
            long count=syscall6(SYS_read,fd,(long)(buf+done),n-done,0,0,0);
            if(count<=0 || count>n-done) break;
            done+=count;
        }
    }
    syscall6(SYS_close,fd,0,0,0,0,0);
    if(done!=n) { say("DSC short read "); say(path); say("\n"); }
    MUST(done==n);
#endif
    return 1;
}

struct region { Q addr,size,offset; unsigned file; const U *view; };
static struct region regions[128];
static W region_count;
static char files[78][160];
static U index_data[786432], head[16384], commands[16384], trie_pool[2097152], fixups[32768];
static W pool_used;
static int index_cache(void) {
    static const U key[]={0xd6,0x9e,0x15,0x93,0x66,0xbe,0x36,0xe7,0xbb,0xfd,0xe4,0x64,0x31,0xd3,0xd4,0x5b};
    MUST(fetch(CACHE,0,index_data,sizeof(index_data)));
    W start=word(index_data+392);
    MUST(dsc_same(index_data+88,key,16) && word(index_data+396)==77 && start<=sizeof(index_data)-77*56);
    MUST(word(index_data+452)==4684 && word(index_data+448)<=sizeof(index_data)-4684*32);
    for(W i=0;i<78;i++) {
        const U *e=i ? index_data+start+(i-1)*56 : 0;
        const char *suffix=e ? str_at(e,56,24) : "";
        MUST(suffix && (!i || suffix[0]=='.'));
        W len=sizeof(CACHE)-1;
        MUST(len+32<sizeof(files[i]));
        for(W j=0;j<len;j++) files[i][j]=CACHE[j];
        while(*suffix) {
            char c=*suffix++;
            MUST(c=='.' || (c>='0' && c<='9') || (c>='a' && c<='z'));
            files[i][len++]=c;
        }
        files[i][len]=0;
        MUST(fetch(files[i],0,head,sizeof(head)));
        MUST(dsc_same(head,(const U *)"dyld_v1  arm64e",16) && (!i || dsc_same(head+88,e,16)));
        W off=word(head+312),n=word(head+316);
        MUST(n && n<=128-region_count && off<=sizeof(head)-56*n);
        for(W k=0;k<n;k++) {
            const U *m=head+off+56*k;
            struct region *r=&regions[region_count++];
            r->addr=wide(m); r->size=wide(m+8); r->offset=wide(m+16); r->file=i;
            MUST(r->size && r->addr+r->size>r->addr && r->offset<((Q)1<<32));
            for(W j=0;j+1<region_count;j++)
                MUST(regions[j].addr+regions[j].size<=r->addr || r->addr+r->size<=regions[j].addr);
        }
    }
    MUST(region_count==103);
    return 1;
}
// Never request the cache's preferred addresses or original permissions.
// Ask for read-only file views and translate unslid addresses ourselves.
#define PAGE_BYTES 16384
#define FNV_SEED 14695981039346656037ULL
static Q mix(Q h,const U *data,Q n) {
    for(Q j=0;j<n;j++) h=(h^data[j])*1099511628211ULL;
    return h;
}
#ifdef PAIRED_LAYOUT
#include "../layout/span.h"
#endif
static int map_region(struct region *r) {
    const char *path=files[r->file];
    Q end=r->offset+r->size;
    MUST(!((r->addr|r->offset|r->size)%(Q)PAGE_BYTES) && end>r->offset && end<=((Q)1<<32));
#ifdef LOCAL_AUDIT
    int fd=open(path,O_RDONLY);
    MUST(fd>=0);
    struct stat st;
    void *ptr=MAP_FAILED;
    if(!fstat(fd,&st) && st.st_size>=(off_t)end)
        ptr=mmap(0,r->size,PROT_READ,MAP_PRIVATE,fd,r->offset);
    close(fd);
    MUST(ptr!=MAP_FAILED);
    r->view=ptr;
#else
    enum { dsc_fstat64=339, dsc_mmap=197, rd=1, private_map=2 };
    Q target=0;
#ifdef EXEC_REUSE
    int flags=1; // MAP_SHARED, read only
#else
    int flags=private_map;
#endif
#ifdef PAIRED_LAYOUT
    target=destination(r->addr,r->size);
    MUST(target);
    flags|=0x10; // MAP_FIXED, within the private reservation only
#endif
    long fd=syscall6(SYS_open,(long)path,0,0,0,0,0);
    MUST(fd>=0);
    struct stat64_head st;
    long ptr=-1;
    if(!syscall6(dsc_fstat64,fd,(long)&st,0,0,0,0) && st.size>=(long)end)
        ptr=syscall6(dsc_mmap,target,r->size,rd,flags,fd,r->offset);
    syscall6(SYS_close,fd,0,0,0,0,0);
    if(ptr<=0) { say("DSC mmap failed file "); say_number(r->file); say(" error "); say_number(-ptr); say("\n"); }
    MUST(ptr>0 && (!target || (Q)ptr==target));
#ifdef EXEC_REUSE
    MUST(r-regions<REGION_COUNT);
    snapshot.maps[r-regions]=(Backing){(Q)ptr,r->size,r->offset,st.ino,(W)st.dev,r->file};
#endif
    r->view=(const U *)ptr;
#endif
    return 1;
}
static int map_cache(void) {
    Q checksum=FNV_SEED,total=0;
    W samples=0;
    for(W i=0;i<region_count;i++) MUST(map_region(regions+i));
    for(W i=0;i<region_count;i++) {
        struct region *r=regions+i;
        Q count=r->size/PAGE_BYTES, pages[]={0,count/2,count-1};
        total+=r->size;
        checksum=mix(checksum,(const U *)&r->addr,8);
        checksum=mix(checksum,(const U *)&r->size,8);
        checksum=mix(checksum,(const U *)&r->offset,8);
        for(W j=0;j<3;j++) {
            if(j && pages[j]==pages[j-1]) continue;
            Q off=pages[j]*PAGE_BYTES;
            MUST(fetch(files[r->file],r->offset+off,head,PAGE_BYTES));
            MUST(dsc_same(head,r->view+off,PAGE_BYTES));
            checksum=mix(checksum,r->view+off,PAGE_BYTES);
            samples++;
        }
    }
#ifdef EXEC_REUSE
    say("DSC shared bytes ");
#else
    say("DSC private bytes ");
#endif
    say_number(total); say(" pages "); say_number(samples);
    say(" digest "); say_number(checksum); say("\n");
    return 1;
}
static void unmap_cache(void) {
    W count=0;
    for(W i=0;i<region_count;i++) {
        struct region *r=regions+i;
        if(!r->view) continue;
#ifdef LOCAL_AUDIT
        long status=munmap((void *)r->view,r->size);
#else
        long status=syscall6(73,(long)r->view,r->size,0,0,0,0);
#endif
        if(status && !failure) failure=__LINE__;
        if(!status) count++;
        r->view=0;
    }
    say("DSC unmapped "); say_number(count); say("\n");
}
static const U *view_at(Q addr,Q n) {
    for(W i=0;i<region_count;i++) {
        const struct region *r=regions+i;
        if(r->view && addr>=r->addr && n<=r->size && addr-r->addr<=r->size-n)
            return r->view+(addr-r->addr);
    }
    return 0;
}
static int read_vm(Q addr,U *buf,W n) {
    const U *data=view_at(addr,n);
    MUST(data);
    for(W i=0;i<n;i++) buf[i]=data[i];
    return 1;
}

struct library {
    const char *name;
    Q address;
    int dep[48];
    W mode[48],count;
    const U *exports;
    W size;
};
static struct library libs[80];
static W used=1,weak_missing;
static int find_lib(const char *path) {
    for(W i=1;i<used;i++) if(equal(libs[i].name,path)) return i;
    const U *table=index_data+word(index_data+448);
    for(W i=0;i<4684;i++) {
        const U *entry=table+32*i;
        const char *name=str_at(index_data,sizeof(index_data),word(entry+24));
        MUST(name);
        if(equal(name,path)) {
            MUST(used<80);
            libs[used].name=name;
            libs[used].address=wide(entry);
            return used++;
        }
    }
    return 0;
}
// Count the kinds of sites without modifying any page. This profile has
// a single chain per nonempty 16 KiB page and format 12 in both files.
struct binding { W index,auth; };
static struct binding bindings[1024];
static W bound;
static W half(const U *p) { return (W)p[0] | (W)p[1]<<8; }
static int sites(const char *path,W size) {
    W start=word(fixups+4),limit=word(fixups+8),counts[4]={0,0,0,0};
    MUST(limit<=size && limit>=4 && start<=limit-4);
    W segments=word(fixups+start);
    MUST(segments<128 && start+4+4*segments<=limit);
    for(W i=0;i<segments;i++) {
        W rel=word(fixups+start+4+4*i);
        if(!rel) continue;
        MUST(rel<=limit-start && limit-start-rel>=22);
        const U *s=fixups+start+rel;
        W n=half(s+20);
        MUST(half(s+4)==sizeof(head) && half(s+6)==12 && word(s)>=22+2*n && word(s)<=limit-start-rel);
        for(W page=0;page<n;page++) {
            W off=half(s+22+page*2);
            if(off==65535) continue;
            MUST(wide(s+8)<((Q)1<<32) && fetch(path,wide(s+8)+page*sizeof(head),head,sizeof(head)));
            for(;;) {
                MUST(off<=sizeof(head)-8 && !(off&7));
                Q entry=wide(head+off);
                counts[entry>>62]++;
                if((entry>>62)&1) {
                    W index=entry&0xffffff;
                    MUST(index<word(fixups+16) && bound<1024);
                    bindings[bound++]=(struct binding){index,entry>>63};
                }
                W delta=(entry>>51)&2047;
                if(!delta) break;
                off+=8*delta;
            }
        }
    }
    say("DSC sites "); say(path);
    for(W i=0;i<4;i++) { say(" "); say_number(counts[i]); }
    say("\n");
    return 1;
}
// For this profile initializers are offsets, never already-bound pointers.
// Count non-lazy Objective-C lists separately. Do not interpret their pointers.
static W init_images,init_count,objc_classes,objc_categories;
static Q init_hash=FNV_SEED;
static int startup_sections(Q base,const U *b,W n) {
    Q text=0,text_size=0,table=0,bytes=0;
    const U *cmd=b+32;
    init_hash=mix(init_hash,(const U *)&base,8);
    for(W i=0;i<n;i++,cmd+=word(cmd+4)) {
        W kind=word(cmd),len=word(cmd+4);
        MUST(kind!=0x11 && kind!=0x1a); // LC_ROUTINES and LC_ROUTINES_64
        if(kind!=25) continue;
        MUST(len>=72 && (len-72)%80==0 && word(cmd+64)==(len-72)/80);
        Q start=wide(cmd+24),size=wide(cmd+32);
        MUST(start+size>=start);
        for(W j=0;j<word(cmd+64);j++) {
            const U *s=cmd+72+80*j;
            W type=word(s+64)&255;
            Q addr=wide(s+32),length=wide(s+40);
            MUST(type!=9 && type!=10 && type!=21);
            int code=dsc_same(s,(const U *)"__text",7);
            int cls=dsc_same(s,(const U *)"__objc_nlclslist",16);
            int cat=dsc_same(s,(const U *)"__objc_nlcatlist",16);
            if(!code && !cls && !cat && type!=22) continue;
            MUST(addr>=start && length<=size && addr-start<=size-length);
            if(code) {
                MUST(!text && (word(cmd+60)&4) && type==0);
                text=addr; text_size=length;
                continue;
            }
            MUST(length<=65536 && !(addr%4));
            const U *data=view_at(addr,length);
            MUST(data);
            init_hash=mix(init_hash,s,48);
            init_hash=mix(init_hash,data,length);
            if(type==22) {
                MUST(!table && dsc_same(s,(const U *)"__init_offsets",15) && length && !(length%4));
                MUST((word(cmd+60)&3)==1);
                table=addr; bytes=length;
            } else {
                MUST(!(length%8) && !(addr%8));
                if(cls) objc_classes+=length/8;
                if(cat) objc_categories+=length/8;
            }
        }
    }
    if(!bytes) return 1;
    init_images++;
    const U *offsets=view_at(table,bytes);
    MUST(offsets && text && text_size>=4);
    for(Q off=0;off<bytes;off+=4) {
        Q target=base+word(offsets+off);
        MUST(target>=base && !(target%4) && target>=text && target-text<=text_size-4);
        const U *first=view_at(target,4);
        MUST(first);
        init_hash=mix(init_hash,first,4);
        init_count++;
    }
    return 1;
}
static int parse(struct library *lib,W kind,const char *path) {
    U *b=commands;
    if(path) { MUST(fetch(path,0,b,sizeof(commands))); }
    else {
        MUST(read_vm(lib->address,b,32));
        W bytes=word(b+20);
        MUST(bytes<=sizeof(commands)-32);
        MUST(read_vm(lib->address,b,bytes+32));
    }
    MUST(word(b)==0xfeedfacf && word(b+4)==0x100000c && (word(b+8)&0xffffff)==2 && word(b+12)==kind);
    W n=word(b+16),size=word(b+20),pos=32,export_off=0,export_len=0;
    MUST(size<=sizeof(commands)-32 && n<512);
    Q link=0,fileoff=0,filesize=0;
    int identity=0,chain=0,entry=0;
    for(W i=0;i<n;i++) {
        MUST(pos+8<=size+32);
        U *p=b+pos;
        W cmd=word(p),length=word(p+4);
        MUST(length>=8 && !(length%8) && length<=size+32-pos);
        if(cmd==12 || cmd==0x80000018 || cmd==0x8000001f || cmd==0x80000023) {
            MUST(length>=24 && lib->count<48);
            const char *s=str_at(p,length,word(p+8));
            MUST(s);
            int id=find_lib(s);
            MUST(!failure && (id || cmd==0x80000018));
            if(!id) weak_missing++;
            lib->dep[lib->count]=id;
            lib->mode[lib->count++]=cmd;
        } else if(cmd==13 || cmd==14 || cmd==15) {
            MUST(length>=12);
            const char *s=str_at(p,length,word(p+8));
            MUST(s && equal(s,kind==6?lib->name:"/usr/lib/dyld"));
            identity++;
        } else if(cmd==25 && length>=72 && dsc_same(p+8,(const U *)"__LINKEDIT",11)) {
            link=wide(p+24); fileoff=wide(p+40); filesize=wide(p+48);
        } else if(cmd==0x80000033) {
            MUST(length==16);
            export_off=word(p+8); export_len=word(p+12);
        } else if(cmd==0x80000034 && path) {
            MUST(length==16);
            W total=word(p+12);
            MUST(total>=28 && total<=sizeof(fixups) && fetch(path,word(p+8),fixups,total));
            MUST(!word(fixups) && word(fixups+20)==1 && !word(fixups+24));
            MUST(word(fixups+16)==(kind==2?705:0));
            MUST(sites(path,total));
            if(kind==2) lib->size=total;
            chain++;
        } else if((kind==2 && cmd==0x80000028) || (kind==7 && cmd==5)) entry++;
        pos+=length;
    }
    MUST(pos==32+size && identity==1);
    if(!path) MUST(startup_sections(lib->address,b,n));
    if(path) { MUST(chain==1 && entry==1); }
    else if(export_len) {
        MUST(link && export_off>=fileoff && export_len<=filesize && export_off-fileoff<=filesize-export_len);
        MUST(export_len<=sizeof(trie_pool)-pool_used);
        lib->exports=trie_pool+pool_used;
        lib->size=export_len;
        MUST(read_vm(link+(export_off-fileoff),trie_pool+pool_used,export_len));
        pool_used+=export_len;
    }
    return 1;
}
static int uleb(const U *bytes,W size,W *p,W *value) {
    W sum=0;
    for(W shift=0;shift<=28;shift+=7) {
        MUST(*p<size);
        W x=bytes[(*p)++];
        MUST(shift<28 || x<16);
        sum|=(x&127)<<shift;
        if(x<128) { *value=sum; return 1; }
    }
    MUST(0);
}

// Resolve names only, following explicit aliases and whole-library reexports.
struct route { char steps[33]; int targets[32]; };
static struct route routes[705];
static int provider(int id,const char *name,W depth,struct route *route) {
    MUST(depth<32 && id>0 && (W)id<used);
    struct library *lib=libs+id;
    const U *bytes=lib->exports;
    const char *rest=name;
    W size=lib->size,pos=0;
    while(size) {
        W term;
        MUST(uleb(bytes,size,&pos,&term) && term<=size-pos);
        if(!*rest) {
            if(!term) break;
            W flags,end=pos+term;
            MUST(uleb(bytes,end,&pos,&flags));
            if(!(flags&8)) {
                route->steps[depth]=0;
                return id;
            }
            W ordinal;
            MUST(uleb(bytes,end,&pos,&ordinal) && ordinal && ordinal<=lib->count);
            const char *alias=str_at(bytes,end,pos);
            MUST(alias);
            route->steps[depth]='S';
            route->targets[depth]=lib->dep[ordinal-1];
            return provider(lib->dep[ordinal-1],*alias?alias:name,depth+1,route);
        }
        pos+=term;
        MUST(pos<size);
        W children=bytes[pos++];
        int found=0;
        for(W j=0;j<children;j++) {
            const char *label=str_at(bytes,size,pos);
            MUST(label && label[0]);
            W n=0,child;
            int match=1;
            while(label[n]) {
                if(match && label[n]!=rest[n]) match=0;
                n++;
            }
            pos+=n+1;
            MUST(uleb(bytes,size,&pos,&child));
            if(match) { pos=child; rest+=n; found=1; break; }
        }
        if(!found) break;
    }
    for(W j=0;j<lib->count;j++) if(lib->mode[j]==0x8000001f) {
        route->steps[depth]='L';
        route->targets[depth]=lib->dep[j];
        int found=provider(lib->dep[j],name,depth+1,route);
        if(found || failure) return found;
    }
    return 0;
}
static Q hash=FNV_SEED;
static void record(const char *s) {
    do { hash=(hash^(U)*s)*1099511628211ULL; } while(*s++);
}
// Dependency walk only. Defer upward edges and record back edges rather than
// treating a cyclic graph as a topological order. Never call target functions.
enum { unseen, visiting, complete };
static U state[80];
static W scheduled,cycles,deferred;
static int plan_library(W id) {
    MUST(id<used && state[id]==unseen);
    state[id]=visiting;
    const struct library *lib=libs+id;
    for(W i=0;i<lib->count;i++) {
        W child=lib->dep[i];
        if(lib->mode[i]==0x80000023) { deferred++; continue; }
        if(!child) { MUST(lib->mode[i]==0x80000018); continue; }
        MUST(child<used);
        if(state[child]==visiting) {
            say("DSC back edge "); say(lib->name); say(" -> "); say(libs[child].name); say("\n");
            cycles++;
        } else if(state[child]==unseen) {
            MUST(plan_library(child));
        }
    }
    state[id]=complete;
    if(id) { record(lib->name); scheduled++; }
    return 1;
}
static int plan_startup(void) {
    hash=FNV_SEED;
    MUST(plan_library(0) && scheduled==used-1);
    say("DSC plan "); say_number(scheduled); say(" deferred "); say_number(deferred);
    say(" back edges "); say_number(cycles); say(" digest "); say_number(hash); say("\n");
    return 1;
}
static int resolve_all(void) {
    say("DSC begin\n");
    MUST(index_cache());
    MUST(map_cache());
    say("DSC 78 files 103 mappings\n");
    static struct library interpreter;
    MUST(parse(&interpreter,7,SYSTEM "usr/lib/dyld") && !interpreter.count);
    MUST(parse(libs,2,SYSTEM "sbin/launchd") && libs[0].count==10);
    say("DSC dyld and launchd headers OK\n");
    for(W i=1;i<used;i++) MUST(parse(libs+i,6,0));
    say("DSC closure "); say_number(used-1); say(" weak edges outside "); say_number(weak_missing); say("\n");
    say("DSC init images "); say_number(init_images); say(" offsets "); say_number(init_count);
    say(" objc classes "); say_number(objc_classes); say(" categories "); say_number(objc_categories);
    say(" digest "); say_number(init_hash); say("\n");
    W imports=word(fixups+8),symbols=word(fixups+12),total=libs[0].size,direct=0;
    MUST(symbols<=total && imports<=symbols && symbols-imports>=705*4);
    for(W i=0;i<705;i++) {
        W info=word(fixups+imports+4*i),ordinal=info&255;
        MUST(ordinal && ordinal<=10 && (info>>9)<total-symbols);
        int lib=libs[0].dep[ordinal-1];
        const char *name=str_at(fixups,total,symbols+(info>>9));
        MUST(name && lib);
        int result=provider(lib,name,0,routes+i);
        MUST(result && !failure);
        if(result==lib) direct++;
        record(libs[lib].name); record(name); record(libs[result].name); record(info&256?"weak":"strong");
    }
    say("DSC direct "); say_number(direct); say(" reexport "); say_number(705-direct); say("\n");
    say("DSC ordered digest "); say_number(hash); say("\n");
    MUST(bound==1024);
    hash=FNV_SEED;
    for(W i=0;i<bound;i++) {
        struct binding b=bindings[i];
        MUST(b.index<705);
        const struct route *route=routes+b.index;
        hash=(hash^(b.index&255))*1099511628211ULL;
        hash=(hash^(b.index>>8))*1099511628211ULL;
        hash=(hash^b.auth)*1099511628211ULL;
        record(route->steps);
        for(W j=0;route->steps[j];j++) record(libs[route->targets[j]].name);
    }
    say("DSC binding routes "); say_number(bound); say(" digest "); say_number(hash); say("\n");
    return plan_startup();
}
void check_userspace(void) {
    int ok=resolve_all();
    unmap_cache();
    if(ok && !failure) say("DSC end\n");
    else { say("DSC failed at line "); say_number(failure); say("\n"); }
}
#ifdef LOCAL_AUDIT
int main(void) { check_userspace(); return failure!=0; }
#endif
