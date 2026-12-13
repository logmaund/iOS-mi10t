// The private Test 08 APFS root contains precisely one dynamic executable and
// one leaf library. Only the LLVM classic binding record used by this pair is
// supported. This fixture has no search path, shared cache or plugin interface.
#include "init.h"

typedef unsigned char byte;
typedef struct {
    uint32_t magic,cpu,subtype,type,count,bytes,flags,reserved;
} Header;
typedef struct { uint32_t kind,size; } Cmd;
typedef struct {
    Cmd c;
    char name[16];
    uint64_t address,extent,offset,bytes;
    uint32_t maxprot,prot,sections,flags;
} Segment;
typedef struct {
    Cmd c;
    uint32_t rebase,rebases,bind,binds,weak,weaks,lazy,lazies,exports,export_size;
} Info;
typedef struct {
    const Segment *text,*data,*link;
    const Info *info;
    uint64_t entry;
    unsigned dependencies,identity;
} Layout;

__asm__(".globl _start\n_start:\n\tmov x1, sp\n\tand sp, x1, #-16\n\tldr x0, [x1]\n\tb _link_test\n");

static int equal(const void *a,const void *b,size_t n) {
    const byte *x=a,*y=b;
    for (size_t i=0;i<n;i++) if(x[i]!=y[i]) return 0;
    return 1;
}
static const char path[]="/usr/lib/libBolt.dylib";
static int layout(const Header *h,unsigned type, Layout *l) {
    if(!h || h->magic!=0xfeedfacf || h->cpu!=0x0100000c || h->type!=type ||
       h->bytes>16384-sizeof *h || h->count>32) return 0;
    const byte *p=(const byte *)(h+1);
    size_t left=h->bytes;
    for(unsigned i=0;i<h->count;i++){
        if(left<sizeof(Cmd)) return 0;
        const Cmd *c=(const Cmd *)p;
        if(c->size<8 || c->size>left || (c->size&7)) return 0;
        if(c->kind==0x19 && c->size>=sizeof(Segment)) {
            const Segment *s=(const Segment *)p;
            if(equal(s->name,"__TEXT",7)) l->text=s;
            if(equal(s->name,"__DATA",7)) l->data=s;
            if(equal(s->name,"__LINKEDIT",11)) l->link=s;
        } else if(c->kind==0x80000022 && c->size==sizeof(Info)) {
            l->info=(const Info *)p;
        } else if(c->kind==0x80000028 && c->size==24) {
            l->entry=((const uint64_t *)p)[1];
        } else if(c->kind==12 || c->kind==13) {
            if(c->size<24+sizeof path || ((const uint32_t *)p)[2]!=24 ||
               !equal(p+24,path,sizeof path)) return 0;
            if(c->kind==12) l->dependencies++; else l->identity++;
        }
        left-=c->size;
        p+=c->size;
    }
    return !left && l->text && l->info && l->link &&
           l->text->offset==0 && l->text->bytes==32768 && l->text->prot==5 &&
           !l->info->rebases && !l->info->weaks && !l->info->lazies;
}

static int launch(const Header *image) {
    Layout app={0},lib={0};
    if(!layout(image,2,&app) || app.dependencies!=1 || !app.data ||
       app.text->address!=0x100000000ULL || app.entry!=16384 ||
       app.data->address!=0x100008000ULL || app.data->bytes<8 || app.data->prot!=3 ||
       app.link->address!=0x10000c000ULL || app.link->offset!=49152) return 101;
    // SET_SYMBOL _bolt_calculate, pointer, dylib 1, segment 2 offset 0, DO_BIND, DONE.
    static const byte binding[]="@_bolt_calculate\0\x51\x11\x72\x00\x90\x00";
    if(app.info->bind!=49152 || app.info->binds!=sizeof binding ||
       app.link->bytes<sizeof binding ||
       !equal((const byte *)image+49152,binding,sizeof binding)) return 102;
    long fd=syscall6(SYS_open,(long)path,0,0,0,0,0);
    if(fd<0) return 103;
    // File-backed private read-only mapping for inspection, RX for __TEXT only.
    long ro=syscall6(197,0,32848,1,2,fd,0);
    if(ro<=0) return 104;
    if(!layout((const Header *)ro,6,&lib) || lib.dependencies || lib.identity!=1 ||
       lib.text->address || lib.data || lib.info->binds || lib.link->offset!=32768 ||
       lib.info->exports!=32768 || lib.info->export_size!=32 || lib.link->bytes<32) return 105;
    // Single regular leaf in the export trie. Decode its three-byte ULEB offset.
    const byte *trie=(const byte *)ro+32768;
    static const byte leaf[]="\0\1_bolt_calculate\0\x13\x04";
    if(!equal(trie,leaf,sizeof leaf) || !(trie[21]&128) || !(trie[22]&128) ||
       (trie[23]&128) || trie[24]) return 106;
    unsigned offset=(trie[21]&127)|((trie[22]&127)<<7)|(trie[23]<<14);
    if(offset!=16384) return 107;
    long text=syscall6(197,0,32768,5,2,fd,0);
    syscall6(SYS_close,fd,0,0,0,0,0);
    if(text<=0) return 108;
    // Only this program's single writable function pointer is bound.
    int (**slot)(int)=(int (**)(int))((byte *)image+32768);
    *slot=(int (*)(int))(text+offset);
    int (*run)(void)=(int (*)(void))((const byte *)image+app.entry);
    return run();
}

__attribute__((noreturn)) void link_test(const Header *image) {
    int result=launch(image);
    syscall6(SYS_exit,result,0,0,0,0,0);
    __builtin_unreachable();
}
